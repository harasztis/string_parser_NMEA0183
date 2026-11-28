.PHONY: build build-run run cppcheck

build:
	cmake -S . -B build
	cmake --build build

build-run: build
	./build/string_parser_nmea0183

run:
	./build/string_parser_nmea0183

cppcheck:
	cppcheck --error-exitcode=1 --enable=warning,style,performance,portability --std=c++20 --language=c++ --suppress=missingIncludeSystem src
