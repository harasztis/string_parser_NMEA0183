#include "nmea.hpp"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <exception>
#include <iomanip>
#include <random>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace {

constexpr double kWorldWidth = 110.0;
constexpr double kWorldHeight = 75.0;
constexpr double kOriginLat = 47.0;
constexpr double kOriginLon = 8.0;
constexpr double kMetersPerDegree = 111320.0;
constexpr UINT_PTR kTimerId = 1;
constexpr UINT kFrameIntervalMs = 50;
constexpr UINT kGpsIntervalMs = 200;

struct GpsPoint {
  double x;
  double y;
  bool valid;
};

struct DemoState {
  HWND window = nullptr;
  double x = 12.0;
  double y = 37.5;
  double heading = 1.5707963267948966;
  double speed = 0.0;
  bool noise_enabled = true;
  bool interference_enabled = false;
  bool bad_cable_enabled = false;
  std::array<bool, 256> keys_down{};
  std::vector<GpsPoint> gps_points;
  std::string result = "WAITING";
  std::string capture = "Waiting for first GPS frame...";
  std::string sentence;
  double last_sent_x = 12.0;
  double last_sent_y = 37.5;
  std::chrono::steady_clock::time_point last_tick;
  std::chrono::steady_clock::time_point last_gps;
  std::mt19937 random{std::random_device{}()};
};

DemoState g_state;

std::string make_sentence(double x, double y, double noise_sigma,
                          double &measured_x, double &measured_y) {
  std::normal_distribution<double> noise(0.0, noise_sigma);
  measured_x = x + noise(g_state.random);
  measured_y = y + noise(g_state.random);
  const double latitude = kOriginLat + measured_y / kMetersPerDegree;
  const double longitude =
      kOriginLon + measured_x / (kMetersPerDegree *
                                 std::cos(kOriginLat * 0.017453292519943295));

  const int lat_degrees = static_cast<int>(std::abs(latitude));
  const int lon_degrees = static_cast<int>(std::abs(longitude));
  const double lat_minutes = (std::abs(latitude) - lat_degrees) * 60.0;
  const double lon_minutes = (std::abs(longitude) - lon_degrees) * 60.0;

  std::ostringstream payload;
  payload << "GPRMC,120000.00,A," << std::setfill('0') << std::setw(2)
          << lat_degrees << std::fixed << std::setw(8) << std::setprecision(5)
          << lat_minutes << ',' << (latitude >= 0.0 ? 'N' : 'S') << ','
          << std::setw(3) << lon_degrees << std::setw(8) << lon_minutes << ','
          << (longitude >= 0.0 ? 'E' : 'W') << ",0.0,0.0,281126,,,A";

  const std::string body = payload.str();
  unsigned char checksum = 0;
  for (const char character : body) {
    checksum ^= static_cast<unsigned char>(character);
  }

  std::ostringstream sentence;
  sentence << '$' << body << '*' << std::uppercase << std::hex << std::setw(2)
           << std::setfill('0') << static_cast<unsigned int>(checksum);
  return sentence.str();
}

std::vector<std::string_view> split_fields(std::string_view payload) {
  std::vector<std::string_view> fields;
  while (true) {
    const auto comma = payload.find(',');
    fields.push_back(payload.substr(0, comma));
    if (comma == std::string_view::npos) {
      return fields;
    }
    payload.remove_prefix(comma + 1);
  }
}

bool parse_coordinate(std::string_view value, std::size_t degree_digits,
                      double &coordinate) {
  if (value.size() <= degree_digits) {
    return false;
  }
  try {
    const double degrees =
        std::stod(std::string(value.substr(0, degree_digits)));
    const double minutes = std::stod(std::string(value.substr(degree_digits)));
    coordinate = degrees + minutes / 60.0;
    return true;
  } catch (const std::exception &) {
    return false;
  }
}

bool decode_position(std::string_view payload, double &x, double &y) {
  const auto fields = split_fields(payload);
  if (fields.size() < 7 || fields[2] != "A") {
    return false;
  }

  double latitude = 0.0;
  double longitude = 0.0;
  if (!parse_coordinate(fields[3], 2, latitude) ||
      !parse_coordinate(fields[5], 3, longitude)) {
    return false;
  }
  if (fields[4] == "S") {
    latitude = -latitude;
  }
  if (fields[6] == "W") {
    longitude = -longitude;
  }

  x = (longitude - kOriginLon) * kMetersPerDegree *
      std::cos(kOriginLat * 0.017453292519943295);
  y = (latitude - kOriginLat) * kMetersPerDegree;
  return true;
}

void send_gps_frame() {
  const double noise_sigma = g_state.noise_enabled ? 1.5 : 0.15;
  g_state.sentence = make_sentence(g_state.x, g_state.y, noise_sigma,
                                   g_state.last_sent_x, g_state.last_sent_y);

  if (g_state.interference_enabled) {
    const std::size_t checksum_start = g_state.sentence.size() - 2;
    const std::string replacement =
        g_state.sentence.substr(checksum_start) == "00" ? "01" : "00";
    g_state.sentence.replace(checksum_start, 2, replacement);
  }
  if (g_state.bad_cable_enabled) {
    g_state.sentence.erase(0, 1);
    g_state.sentence.resize(g_state.sentence.rfind('*'));
  }

  const auto result = nmea::Nmea::validate_nmea_line(g_state.sentence);
  if (result.status == nmea::Status::Valid) {
    g_state.result = "VALID";
    double x = 0.0;
    double y = 0.0;
    if (decode_position(result.payload, x, y)) {
      g_state.capture =
          "x=" + std::to_string(x) + " m   y=" + std::to_string(y) + " m";
      g_state.gps_points.push_back({x, y, true});
    } else {
      g_state.capture = "Valid NMEA frame (no readable position)";
    }
  } else if (result.status == nmea::Status::Invalid) {
    g_state.result = "INVALID";
    g_state.capture = "Checksum failed; position not trusted";
    double x = g_state.last_sent_x;
    double y = g_state.last_sent_y;
    if (decode_position(result.payload, x, y)) {
      g_state.gps_points.push_back({x, y, false});
    }
  } else {
    g_state.result = "MALFORMED";
    g_state.capture = "No position captured (malformed frame)";
  }
  if (g_state.gps_points.size() > 400) {
    g_state.gps_points.erase(g_state.gps_points.begin(),
                             g_state.gps_points.end() - 400);
  }
}

void draw_text(HDC dc, int x, int y, const std::string &text, COLORREF color) {
  SetTextColor(dc, color);
  TextOutA(dc, x, y, text.c_str(), static_cast<int>(text.size()));
}

void draw_demo(HDC dc, const RECT &client) {
  const int width = client.right - client.left;
  const int height = client.bottom - client.top;
  RECT background = client;
  HBRUSH field_brush = CreateSolidBrush(RGB(184, 215, 162));
  FillRect(dc, &background, field_brush);
  DeleteObject(field_brush);
  SetBkMode(dc, TRANSPARENT);

  const int left = 64;
  const int top = 48;
  const int available_width = width - left - 36;
  const int available_height = height - top - 160;
  if (available_width <= 0 || available_height <= 0) {
    draw_text(dc, 16, 16, "Enlarge the window to see the race track.",
              RGB(30, 30, 30));
    return;
  }

  const double scale =
      std::min(available_width / kWorldWidth, available_height / kWorldHeight);
  const int plot_width = static_cast<int>(kWorldWidth * scale);
  const int plot_height = static_cast<int>(kWorldHeight * scale);
  const int right = left + plot_width;
  const int bottom = top + plot_height;

  auto point = [=](double x, double y) {
    return POINT{left + static_cast<LONG>(x * scale),
                 bottom - static_cast<LONG>(y * scale)};
  };

  HPEN border_pen = CreatePen(PS_SOLID, 1, RGB(82, 107, 72));
  HGDIOBJ old_pen = SelectObject(dc, border_pen);
  HBRUSH null_brush = reinterpret_cast<HBRUSH>(GetStockObject(NULL_BRUSH));
  HGDIOBJ old_brush = SelectObject(dc, null_brush);
  Rectangle(dc, left, top, right, bottom);

  const POINT center = point(55.0, 37.5);
  const int outer_rx = static_cast<int>(44.0 * scale);
  const int outer_ry = static_cast<int>(27.0 * scale);
  const int road_width = std::max(2, static_cast<int>(9.0 * scale));
  HBRUSH road_brush = CreateSolidBrush(RGB(102, 107, 112));
  HPEN road_pen = CreatePen(PS_SOLID, 2, RGB(65, 70, 74));
  SelectObject(dc, road_brush);
  SelectObject(dc, road_pen);
  Ellipse(dc, center.x - outer_rx, center.y - outer_ry, center.x + outer_rx,
          center.y + outer_ry);

  HBRUSH inner_brush = CreateSolidBrush(RGB(184, 215, 162));
  SelectObject(dc, inner_brush);
  Ellipse(dc, center.x - outer_rx + road_width,
          center.y - outer_ry + road_width, center.x + outer_rx - road_width,
          center.y + outer_ry - road_width);

  HPEN dashed_pen = CreatePen(PS_DASH, 2, RGB(229, 229, 229));
  SelectObject(dc, dashed_pen);
  SelectObject(dc, null_brush);
  const int half_road = road_width / 2;
  Ellipse(dc, center.x - outer_rx + half_road, center.y - outer_ry + half_road,
          center.x + outer_rx - half_road, center.y + outer_ry - half_road);

  SelectObject(dc, old_brush);
  SelectObject(dc, old_pen);
  DeleteObject(road_brush);
  DeleteObject(inner_brush);
  DeleteObject(road_pen);
  DeleteObject(dashed_pen);
  DeleteObject(border_pen);

  HPEN axis_pen = CreatePen(PS_SOLID, 2, RGB(35, 45, 35));
  old_pen = SelectObject(dc, axis_pen);
  MoveToEx(dc, left, bottom, nullptr);
  LineTo(dc, right, bottom);
  MoveToEx(dc, left, bottom, nullptr);
  LineTo(dc, left, top);
  SelectObject(dc, old_pen);
  DeleteObject(axis_pen);

  draw_text(dc, right - 28, bottom + 12, "x (m)", RGB(25, 25, 25));
  draw_text(dc, left - 35, top - 8, "y (m)", RGB(25, 25, 25));
  for (int tick = 0; tick <= 100; tick += 20) {
    const POINT p = point(tick, 0.0);
    MoveToEx(dc, p.x, p.y, nullptr);
    LineTo(dc, p.x, p.y - 6);
    draw_text(dc, p.x - 8, p.y + 5, std::to_string(tick), RGB(40, 40, 40));
  }
  for (int tick = 0; tick <= 70; tick += 10) {
    const POINT p = point(0.0, tick);
    MoveToEx(dc, p.x, p.y, nullptr);
    LineTo(dc, p.x + 6, p.y);
    draw_text(dc, p.x - 32, p.y - 8, std::to_string(tick), RGB(40, 40, 40));
  }

  for (const GpsPoint &gps : g_state.gps_points) {
    const POINT p = point(gps.x, gps.y);
    const COLORREF color = gps.valid ? RGB(23, 130, 59) : RGB(198, 40, 40);
    HBRUSH brush = CreateSolidBrush(color);
    HPEN pen = CreatePen(PS_SOLID, 1, color);
    old_brush = SelectObject(dc, brush);
    old_pen = SelectObject(dc, pen);
    Ellipse(dc, p.x - 4, p.y - 4, p.x + 4, p.y + 4);
    SelectObject(dc, old_brush);
    SelectObject(dc, old_pen);
    DeleteObject(brush);
    DeleteObject(pen);
  }

  const POINT car = point(g_state.x, g_state.y);
  const double forward_x = std::cos(g_state.heading);
  const double forward_y = -std::sin(g_state.heading);
  const double side_x = -forward_y;
  const double side_y = forward_x;
  POINT car_shape[3] = {{car.x + static_cast<LONG>(forward_x * 14.0),
                         car.y + static_cast<LONG>(forward_y * 14.0)},
                        {car.x - static_cast<LONG>(forward_x * 10.0) +
                             static_cast<LONG>(side_x * 8.0),
                         car.y - static_cast<LONG>(forward_y * 10.0) +
                             static_cast<LONG>(side_y * 8.0)},
                        {car.x - static_cast<LONG>(forward_x * 10.0) -
                             static_cast<LONG>(side_x * 8.0),
                         car.y - static_cast<LONG>(forward_y * 10.0) -
                             static_cast<LONG>(side_y * 8.0)}};
  HBRUSH car_brush = CreateSolidBrush(RGB(39, 104, 197));
  HPEN car_pen = CreatePen(PS_SOLID, 2, RGB(255, 255, 255));
  old_brush = SelectObject(dc, car_brush);
  old_pen = SelectObject(dc, car_pen);
  Polygon(dc, car_shape, 3);
  SelectObject(dc, old_brush);
  SelectObject(dc, old_pen);
  DeleteObject(car_brush);
  DeleteObject(car_pen);

  draw_text(dc, 18, 14, "NMEA GPS RACE DEMO", RGB(25, 40, 55));
  std::string status =
      "Parser: " + g_state.result + "    Captured GPS: " + g_state.capture;
  draw_text(dc, 64, bottom + 42, status,
            g_state.result == "VALID"     ? RGB(23, 130, 59)
            : g_state.result == "WAITING" ? RGB(85, 85, 85)
                                          : RGB(198, 40, 40));

  std::ostringstream details;
  details << std::fixed << std::setprecision(1) << "Speed: " << g_state.speed
          << " m/s    Noise: " << (g_state.noise_enabled ? "ON (1.5 m)" : "OFF")
          << "    Interference: "
          << (g_state.interference_enabled ? "ON" : "OFF")
          << "    Bad cable: " << (g_state.bad_cable_enabled ? "ON" : "OFF");
  draw_text(dc, 64, bottom + 64, details.str(), RGB(35, 35, 35));

  RECT sentence_rect{64, bottom + 84, width - 18, bottom + 106};
  const std::string sentence = "NMEA: " + g_state.sentence;
  DrawTextA(dc, sentence.c_str(), static_cast<int>(sentence.size()),
            &sentence_rect, DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS);
  draw_text(dc, 64, bottom + 112,
            "Drive: WASD / arrows    Noise: G    Interference: H    "
            "Bad cable: J    Reset: Space",
            RGB(35, 35, 35));
}

void update_simulation() {
  const auto now = std::chrono::steady_clock::now();
  double dt = 0.05;
  if (g_state.last_tick.time_since_epoch().count() != 0) {
    dt = std::chrono::duration<double>(now - g_state.last_tick).count();
    dt = std::min(dt, 0.1);
  }
  g_state.last_tick = now;

  const auto held = [](int key) {
    return g_state.keys_down[static_cast<std::size_t>(key)];
  };
  if (held('A') || held(VK_LEFT)) {
    g_state.heading += 2.4 * dt;
  }
  if (held('D') || held(VK_RIGHT)) {
    g_state.heading -= 2.4 * dt;
  }
  if (held('W') || held(VK_UP)) {
    g_state.speed = std::min(12.0, g_state.speed + 7.0 * dt);
  } else if (held('S') || held(VK_DOWN)) {
    g_state.speed = std::max(-3.0, g_state.speed - 7.0 * dt);
  } else {
    g_state.speed *= std::max(0.0, 1.0 - 0.8 * dt);
  }

  g_state.x =
      std::clamp(g_state.x + std::cos(g_state.heading) * g_state.speed * dt,
                 1.0, kWorldWidth - 1.0);
  g_state.y =
      std::clamp(g_state.y + std::sin(g_state.heading) * g_state.speed * dt,
                 1.0, kWorldHeight - 1.0);

  if (now - g_state.last_gps >= std::chrono::milliseconds(kGpsIntervalMs)) {
    send_gps_frame();
    g_state.last_gps = now;
  }
}

LRESULT CALLBACK window_proc(HWND window, UINT message, WPARAM wparam,
                             LPARAM lparam) {
  switch (message) {
  case WM_CREATE:
    g_state.window = window;
    g_state.last_gps = std::chrono::steady_clock::now() -
                       std::chrono::milliseconds(kGpsIntervalMs);
    SetTimer(window, kTimerId, kFrameIntervalMs, nullptr);
    return 0;
  case WM_TIMER:
    update_simulation();
    InvalidateRect(window, nullptr, FALSE);
    return 0;
  case WM_KEYDOWN: {
    const auto key = static_cast<std::size_t>(wparam);
    if (key >= g_state.keys_down.size()) {
      return 0;
    }
    const bool was_down = g_state.keys_down[key];
    g_state.keys_down[key] = true;
    if (was_down) {
      return 0;
    }
    switch (wparam) {
    case 'G':
      g_state.noise_enabled = !g_state.noise_enabled;
      break;
    case 'H':
      g_state.interference_enabled = !g_state.interference_enabled;
      break;
    case 'J':
      g_state.bad_cable_enabled = !g_state.bad_cable_enabled;
      break;
    case VK_SPACE:
      g_state.x = 12.0;
      g_state.y = 37.5;
      g_state.heading = 1.5707963267948966;
      g_state.speed = 0.0;
      break;
    case 'Q':
    case VK_ESCAPE:
      PostMessage(window, WM_CLOSE, 0, 0);
      break;
    default:
      break;
    }
    InvalidateRect(window, nullptr, FALSE);
    return 0;
  }
  case WM_KEYUP: {
    const auto key = static_cast<std::size_t>(wparam);
    if (key < g_state.keys_down.size()) {
      g_state.keys_down[key] = false;
    }
    return 0;
  }
  case WM_ERASEBKGND:
    return 1;
  case WM_PAINT: {
    PAINTSTRUCT paint{};
    HDC dc = BeginPaint(window, &paint);
    RECT client{};
    GetClientRect(window, &client);
    const int width = client.right - client.left;
    const int height = client.bottom - client.top;
    HDC backbuffer = CreateCompatibleDC(dc);
    HBITMAP bitmap = CreateCompatibleBitmap(dc, width, height);
    HGDIOBJ old_bitmap = SelectObject(backbuffer, bitmap);
    draw_demo(backbuffer, client);
    BitBlt(dc, 0, 0, width, height, backbuffer, 0, 0, SRCCOPY);
    SelectObject(backbuffer, old_bitmap);
    DeleteObject(bitmap);
    DeleteDC(backbuffer);
    EndPaint(window, &paint);
    return 0;
  }
  case WM_DESTROY:
    KillTimer(window, kTimerId);
    PostQuitMessage(0);
    return 0;
  default:
    return DefWindowProc(window, message, wparam, lparam);
  }
}

} // namespace

int WINAPI WinMain(HINSTANCE instance, HINSTANCE, LPSTR, int show_command) {
  const char *class_name = "NmeaGpsRaceDemoWindow";
  WNDCLASSA window_class{};
  window_class.lpfnWndProc = window_proc;
  window_class.hInstance = instance;
  window_class.hCursor = LoadCursor(nullptr, IDC_ARROW);
  window_class.hbrBackground =
      reinterpret_cast<HBRUSH>(static_cast<INT_PTR>(COLOR_WINDOW + 1));
  window_class.lpszClassName = class_name;
  if (!RegisterClassA(&window_class)) {
    MessageBoxA(nullptr, "Could not register the demo window.", "NMEA GPS Race",
                MB_ICONERROR | MB_OK);
    return 1;
  }

  RECT bounds{0, 0, 1120, 820};
  AdjustWindowRect(&bounds, WS_OVERLAPPEDWINDOW, FALSE);
  HWND window = CreateWindowExA(
      0, class_name, "NMEA GPS Race Demo", WS_OVERLAPPEDWINDOW, CW_USEDEFAULT,
      CW_USEDEFAULT, bounds.right - bounds.left, bounds.bottom - bounds.top,
      nullptr, nullptr, instance, nullptr);
  if (!window) {
    MessageBoxA(nullptr, "Could not create the demo window.", "NMEA GPS Race",
                MB_ICONERROR | MB_OK);
    return 1;
  }

  ShowWindow(window, show_command);
  UpdateWindow(window);
  MSG message{};
  while (GetMessageA(&message, nullptr, 0, 0) > 0) {
    TranslateMessage(&message);
    DispatchMessageA(&message);
  }
  return static_cast<int>(message.wParam);
}
