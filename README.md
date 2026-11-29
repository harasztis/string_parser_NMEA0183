# string_parser_NMEA0183
The foundation of real-time data processing is handling text-based data received from various sensors.  - What it is: A C++ library and CLI tool that reads and validates data from NMEA GPS or other sensor protocols from a data stream (e.g., a binary or text log file), including checksum verification, string parsing, and timestamp handling.

# AI (LLM) usage
This repository is created by using AI as well, however I focusd these activities on the infrastructure, visualization and documentaion. All the C++ codes are written by plain old method: by hand.

# Build
```sh
make build-run  # Build and run
```

# Windows GPS race demo

Run `make windows-demo` from the dev container to cross-compile the standalone
Windows GUI. Copy the generated `build/windows-demo` folder to Windows and run
`NMEA_Race_Demo.exe`. The dev container includes the MinGW-w64 cross-compiler;
the Windows executable does not require Python or a separate runtime.

Controls: **WASD** or **arrow keys** to drive, **G** to toggle GPS noise,
**H** to introduce checksum interference, **J** to simulate a bad cable, and
**Space** to reset the car. Valid fixes are green; checksum failures are red.

Or just download the already existing demo from Tools/windows_demo/NMEA_Race_Demo.exe
