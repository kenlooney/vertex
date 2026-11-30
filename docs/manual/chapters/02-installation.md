# Get Vertex

## Choose a release archive

Find the release archives at https://github.com/kenlooney/vertex/releases. Pick the archive for the computer running OSASM. The project provides Windows, Linux, and macOS builds for x86-64 and ARM64. For example, choose an ARM64 archive for an Apple silicon Mac.

Your computer's architecture determines which archive to download. The CPU plugin determines which kind of code OSASM assembles. An ARM64 build of OSASM can use an ARM64 build of the x86 plugin to assemble x86 code.

## Get ready to run OSASM

Extract the entire archive into one folder. Keep OSASM and its accompanying libraries together.

For the quick start, obtain a compatible x86 CPU plugin for your platform and architecture separately. The file is named `x86_cpu.dll` on Windows and `x86_cpu.so` on Linux and macOS. If you need to build the plugin, follow the Build and test section of the project README.

Open a terminal in the folder containing OSASM. The quick start assumes the x86 plugin is in that folder too. If you keep it elsewhere, use its path in the command.
