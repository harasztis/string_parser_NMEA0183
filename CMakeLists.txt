cmake_minimum_required(VERSION 3.20)

project(string_parser_nmea0183 VERSION 1.0.0 LANGUAGES CXX)

add_executable(string_parser_nmea0183 src/main.cpp)
set_target_properties(string_parser_nmea0183 PROPERTIES
    CXX_STANDARD 20
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF
)
