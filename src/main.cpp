#include "nmea.hpp"
#include <iostream>

static_assert(
    nmea::Nmea::validate_nmea_line(
        "$GPGGA,123519,4807.038,N,01131.000,E,1,08,0.9,545.4,M,46.9,M,,*47")
        .status == nmea::Status::Valid);
static_assert(nmea::Nmea::validate_nmea_line(
                  "$GPRMC,123519,A,4807.038,N,01131.000,E,022.4,084."
                  "4,230394,003.1,W*6A")
                  .status == nmea::Status::Valid);

int main() { std::cout << "Hello world!\n"; }
