NMEA GPS Race Demo
==================

Run NMEA_Race_Demo.exe on 64-bit Windows 10 or later. This is a standalone
graphical executable; Python and additional runtime packages are not required.

Controls:
  WASD or arrow keys  Drive
  G                   Toggle GPS noise
  H                   Introduce checksum interference
  J                   Simulate a bad cable
  Space               Reset the car
  Q or Escape         Quit

Green GPS markers are valid parser results. Red markers indicate a checksum
failure. The demo validates generated NMEA sentences using the same parser
implementation as the project stream parser.
