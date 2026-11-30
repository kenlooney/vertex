# Add a CPU runtime plugin

## Choose a plugin interface

- `Cpu` supplies the register file, default endianness, reset behavior, and optional encoder, decoder, and configuration hooks. Use `CpuLoader` and `VERTEX_REGISTER_CPU` (ABI 8).
- `Language` is the named language interface. Use `LanguageLoader` and `VERTEX_REGISTER_LANGUAGE` (ABI 1).
- `Grammar` creates a lexer and parser and provides statement parsing, semantic analysis, and byte collection. The CPU-aware collection overload can fill a `DebugMap`. Use `GrammarLoader` and `VERTEX_REGISTER_GRAMMAR` (ABI 7).

These types live under `targets/vertex/include/vertex/`. OSASM uses `CpuLoader` at runtime and constructs `KasmGrammar` directly. There is no CLI switch for a language or grammar plugin.

## Create the plugin in the source tree

Copy `targets/cpus/example/` to `targets/cpus/sample/`. The copied C++ source already defines an `ExampleRegisterFile` with registers `a` and `b`, and an `ExampleEncoder` that rejects every instruction. Keep these types for the first build. The CPU class hands the register file, default byte order, and encoder to `Cpu`, and supplies the required `reset()` method.

```cpp
class ExampleCpu : public Cpu {
public:
    ExampleCpu()
        : Cpu("example", std::make_unique<ExampleRegisterFile>(),
              Endianness::Little, std::make_unique<ExampleEncoder>()) {}

    void reset() override {}
};

VERTEX_REGISTER_CPU(ExampleCpu)
```

The source includes `vertex/plugins/cpuplugin.h`. Call `VERTEX_REGISTER_CPU` once in the plugin to export the ABI version, factory, and destroy function for the default-constructible CPU class.

---

## Register and build the CMake target

In `targets/cpus/sample/CMakeLists.txt`, replace the existing target declaration with `vertex_add_plugin(sample_cpu example_cpu.cpp)`. Add `add_subdirectory(sample)` to `targets/cpus/CMakeLists.txt`. The helper builds a module linked to Vertex. Reconfigure and build from the repository root:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target osasm sample_cpu
```

Find `sample_cpu.dll` on Windows or `sample_cpu.so` on Linux and macOS in `bin/`, or in `bin/Release/` for a multi-configuration build. Build the host and plugin with compatible C++ tools, runtime, and Vertex headers. The loader checks the ABI version and destroys the plugin object before unloading the library.

## Load the plugin and check its output

In the directory containing the assembler and module, create `data.asm`:

```asm
db 42
dw 0x1234
```

On Windows, run:

```powershell
.\osasm.exe -i data.asm -o data.bin .\sample_cpu.dll
Format-Hex -Path data.bin
```

On Linux or macOS, run:

```sh
./osasm -i data.asm -o data.bin ./sample_cpu.so
od -An -tx1 -v data.bin
```

OSASM prints `CPU name: example` and emits `2A 34 12`. The last two bytes confirm the CPU's little-endian data order.

## Add instruction support

Replace `ExampleEncoder::encode()` with an encoder for your target. Match the mnemonic and operand types, validate registers and value ranges, and append bytes only for a supported form. Return `false` with the output unchanged for unsupported forms. Extend the register file and set the data byte order to match the target. Add byte-level tests for each form you implement.
