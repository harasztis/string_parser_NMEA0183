.PHONY: build build-run run

build:
	cmake -S . -B build
	cmake --build build

build-run: build
	./build/string_parser_nmea0183

run:
	./build/string_parser_nmea0183
