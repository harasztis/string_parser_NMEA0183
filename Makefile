.PHONY: build build-run run unit-test cppcheck

build:
	cmake -S . -B build
	cmake --build build

build-run: build
	./build/string_parser_nmea0183

run:
	./build/string_parser_nmea0183

unit-test:
	cmake -S . -B build -DBUILD_TESTING=ON
	cmake --build build --target nmea_unit_tests
	ctest --test-dir build --output-on-failure

cppcheck:
	cppcheck --error-exitcode=1 --enable=warning,style,performance,portability --std=c++20 --language=c++ --suppress=missingIncludeSystem src
