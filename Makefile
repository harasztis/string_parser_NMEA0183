.PHONY: build build-run run unit-test cppcheck windows-demo

WINDOWS_CXX ?= x86_64-w64-mingw32-g++
WINDOWS_CXXFLAGS ?= -std=c++20 -O2 -Wall -Wextra -pedantic -static -mwindows
WINDOWS_LDLIBS ?= -lgdi32 -luser32
WINDOWS_APP := build/windows-demo/NMEA_Race_Demo.exe
WINDOWS_README := build/windows-demo/README.txt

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

windows-demo: $(WINDOWS_APP) $(WINDOWS_README)

$(WINDOWS_APP): Tools/windows_demo/windows_race_demo.cpp src/nmea.hpp
	mkdir -p "$(@D)"
	@command -v $(firstword $(WINDOWS_CXX)) >/dev/null 2>&1 || { echo "Missing $(firstword $(WINDOWS_CXX)); rebuild the dev container to install g++-mingw-w64-x86-64."; exit 127; }
	$(WINDOWS_CXX) $(WINDOWS_CXXFLAGS) -Isrc "$<" -o "$@" $(WINDOWS_LDLIBS)

$(WINDOWS_README): Tools/windows_demo/WINDOWS_README.txt
	mkdir -p "$(@D)"
	cp "$<" "$@"
