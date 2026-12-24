# iced-x86-cpp

Decode, inspect, assemble and relocate 16-, 32- and 64-bit x86 instructions in **C++23**. The library builds from native C++ sources and generated tables. You can build and use it without Rust, Cargo or Python.

[Build from source](#build-from-source) · [Examples](examples/) · [Port guide](docs/port-parity.md) · [Verification](docs/verification.md) · [Releases](https://github.com/astunm/iced-x86-cpp/releases)

## Decode one instruction

```cpp
#include <iced_x86/iced_x86.hpp>
#include <cstdint>
#include <iostream>
#include <vector>

int main() {
    const std::vector<std::uint8_t> bytes{0x48, 0x89, 0xD8};
    iced_x86::Decoder decoder(64, bytes, 0x1000);
    auto instruction = decoder.decode();
    if (!instruction) return 1;

    std::cout << iced_x86::IntelFormatter().format_to_string(*instruction) << '\n';
    std::cout << iced_x86::GasFormatter().format_to_string(*instruction) << '\n';
}
```

```asm
mov rax,rbx
mov %rbx,%rax
```

## What you can do

| Task | API | Example |
| --- | --- | --- |
| Decode a stream of bytes | `Decoder` | [Instruction boundaries](examples/decoder_stream.cpp) |
| Inspect registers, flags and memory | `InstructionInfoFactory` | [Instruction analysis](examples/instruction_info.cpp) |
| Print Intel, GAS, MASM, NASM or Fast syntax | `Formatter`, `FastFormatter` | [Formatter styles](examples/formatter_styles.cpp) |
| Encode an instruction | `Encoder` | [Round trip](examples/encoder_roundtrip.cpp) |
| Relocate a sequence and adjust branches | `BlockEncoder` | [Relocation](examples/block_encoder_relocate.cpp) |
| Assemble with typed operands and labels | `CodeAssembler` | [Labels](examples/code_assembler_labels.cpp) |

## Build from source

The tested configuration uses Visual Studio 2026, Windows x64 and CMake 4.4. Install the **Desktop development with C++** workload, including the x64 MSVC toolset and Windows SDK. The library requires C++23 with `std::expected`. A source ZIP contains all the tables you need. Extract it, then run these commands from the repository root.

```powershell
cmake -S . -B build -G "Visual Studio 18 2026" -A x64 -DICEDCPP_BUILD_SHARED=OFF
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
cmake --install build --config Release --prefix install
```

Use `-DICEDCPP_BUILD_SHARED=ON` in a separate build directory for the DLL. Set `ICEDCPP_BUILD_TESTS` or `ICEDCPP_BUILD_EXAMPLES` to `OFF` to skip those targets.

### Use the installed library

Set `ICED_ROOT` to the install directory, or the `static` or `shared` directory in the Windows release. Add these lines after defining your executable.

```cmake
include("${ICED_ROOT}/lib/cmake/icedcpp/icedcppTargets.cmake")
target_link_libraries(my_app PRIVATE iced_x86::iced_x86)
```

For a shared build, put `bin/iced_x86.dll` beside your executable. Include `<iced_x86/code_assembler.hpp>` separately for the assembler. Rebuild existing applications when migrating from the original C++ port because public types and formatter interfaces changed.

## How it compares with Rust iced

The recorded comparisons against [iced-x86 at fd8230c](https://github.com/icedland/iced/tree/fd8230c05488ea55e41a3432be0d40c1dc8b3353/src/rust/iced-x86) found **zero differences** across 101,398 decoder fixtures, 35,665 assembler cases and 127 block relocation cases. These checks cover specific inputs and settings. See [test scope and changes from the original port](docs/verification.md) for details.

## Credits and license

This independent project builds on [binsnake/iced-cpp at 81c2830](https://github.com/binsnake/iced-cpp/tree/81c2830ae55cd9d49bd78a31e4660c9a201a93e7) and uses instruction definitions and tables derived from [icedland/iced](https://github.com/icedland/iced).

Distributed under the MIT license. See the [C++ port license](LICENSE) and [iced project license](licenses/iced-MIT.txt).
