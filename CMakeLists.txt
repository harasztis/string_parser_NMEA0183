cmake_minimum_required(VERSION 3.20)

project(string_parser_nmea0183 VERSION 1.0.0 LANGUAGES CXX)

option(BUILD_TESTING "Build the unit tests" OFF)
include(CTest)

add_executable(string_parser_nmea0183 src/main.cpp)
set_target_properties(string_parser_nmea0183 PROPERTIES
    CXX_STANDARD 20
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF
)

if(BUILD_TESTING)
    find_package(GTest REQUIRED)

    add_executable(nmea_unit_tests tests/nmea_test.cpp)
    target_include_directories(nmea_unit_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(nmea_unit_tests PRIVATE GTest::gtest_main)
    set_target_properties(nmea_unit_tests PROPERTIES
        CXX_STANDARD 20
        CXX_STANDARD_REQUIRED ON
        CXX_EXTENSIONS OFF
    )

    add_test(NAME nmea_unit_tests COMMAND nmea_unit_tests)
endif()
