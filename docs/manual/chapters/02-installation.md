# Installation and build

## Use a release archive

Choose the archive for the operating system and architecture on which you will run OSASM. The release workflow builds x86-64 and ARM64 archives for Windows, Linux, and macOS. The archive architecture describes the host executable. The x86 plugin generates x86 machine code on either host architecture.

Extract the full archive and keep OSASM and its shared libraries together. OSASM also needs the x86 CPU plugin for the examples in this manual. Windows uses `osasm.exe` and `x86_cpu.dll`. Linux and macOS use `osasm` and `x86_cpu.so`. If you need to build the plugin, use the source instructions below. The release also offers this manual as a standalone PDF.

## Build from source

Install CMake 3.24 or newer and a toolchain supporting C11 and C++17. On Windows, run CMake with a Visual Studio C++ toolchain for the desired host architecture. From the repository root:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

The commands work with single- and multi-configuration generators. Single-configuration builds put the executable and plugin in `bin/`. Multi-configuration builds put them in `bin/Release/` for the commands above.

To stage an install from this build, run the following from the same directory:

```sh
cmake --install build --config Release --prefix install/local
```

The installed executable and runtime libraries are directly under `install/local/`. The build's `bin/` directory also contains the CPU plugin, under the configuration subdirectory when applicable. The source checkout includes KASM fixtures under `examples/`.
