#pragma once
#include "nmea.hpp"
#include <cstdint>
#include <numeric>
#include <string_view>

namespace nmea {

enum class Status { Valid, Invalid, Malformed };

struct Result {
  Status status;
  std::string_view payload;
  std::uint8_t expected;
  std::uint8_t computed;
};

struct Nmea {
  static constexpr Result validate_nmea_line(std::string_view line) noexcept {
    while (!line.empty() && (line.back() == '\r' || line.back() == '\n')) {
      line.remove_suffix(1);
    }

    const auto star = line.rfind('*');
    if (line.empty() || line.front() != '$' ||
        !is_checksum_correct(line, star)) {
      return {Status::Malformed, {}, 0, 0};
    }

    const int hi = hex_value(line[star + 1]);
    const int lo = hex_value(line[star + 2]);
    if (hi < 0 || lo < 0)
      return {Status::Malformed, {}, 0, 0};

    const auto payload = line.substr(1, star - 1);
    const auto expected = static_cast<std::uint8_t>((hi << 4) | lo);
    const auto computed = compute_checksum(payload);

    return {expected == computed ? Status::Valid : Status::Invalid, payload,
            expected, computed};
  }

  static constexpr int hex_value(char character) noexcept {
    if (character >= '0' && character <= '9') {
      return character - '0';
    }
    if (character >= 'A' && character <= 'F') {
      return character - 'A' + 10;
    }
    if (character >= 'a' && character <= 'f') {
      return character - 'a' + 10;
    }
    return -1;
  }

  static constexpr bool is_checksum_correct(std::string_view line,
                                            std::size_t star) {
    if (star == std::string_view::npos || star + 3 != line.size()) {
      return false;
    }
    return true;
  }

  static constexpr std::uint8_t
  compute_checksum(std::string_view payload) noexcept {
    return std::accumulate(payload.begin(), payload.end(), std::uint8_t{0},
                           [](std::uint8_t checksum, char character) {
                             return static_cast<std::uint8_t>(
                                 checksum ^
                                 static_cast<std::uint8_t>(character));
                           });
  }
};
} // namespace nmea