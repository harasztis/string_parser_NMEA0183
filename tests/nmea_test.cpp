#include "nmea.hpp"

#include <gtest/gtest.h>

TEST(NmeaTest, CallsAllFunctions) {
  const auto result = nmea::Nmea::validate_nmea_line("$GPTEST*00");
  const auto hex = nmea::Nmea::hex_value('A');
  const auto checksum_position =
      nmea::Nmea::is_checksum_correct("$GPTEST*00", 7);
  const auto checksum = nmea::Nmea::compute_checksum("GPTEST");

  (void)result;
  (void)hex;
  (void)checksum_position;
  (void)checksum;
}
