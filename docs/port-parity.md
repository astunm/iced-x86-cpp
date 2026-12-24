# C++ port of iced-x86

This branch targets the [Rust iced-x86 core at fd8230c](https://github.com/icedland/iced/tree/fd8230c05488ea55e41a3432be0d40c1dc8b3353/src/rust/iced-x86). The C++23 library builds from the checked-in sources. Rust and Python are used for development and verification only.

## Choosing an interface

Include `iced_x86/iced_x86.hpp` for the codec, block encoder, instruction information, opcode and register metadata, and formatters. Include `iced_x86/code_assembler.hpp` for the assembler. Its generated overloads are kept separate to reduce compile time.

- `Decoder` borrows the byte span. Use `decode()` for an expected result or iterate with a range-for loop to retain invalid instructions. Each iteration advances the decoder. Changing the position and changing the instruction pointer are independent operations.
- `Encoder` and `Decoder` throw `std::invalid_argument` when constructed with bitness other than 16, 32 or 64. Encoding returns `std::expected`. The instruction factory and assembler report invalid operands with exceptions.
- `BlockEncoder::encode` accepts a single block or a span of blocks. Multi-block results are sorted by start address. Request relocation entries, new instruction offsets or constant offsets with the corresponding `BlockEncoderOptions` flags. A rewritten branch can have an offset of `UINT32_MAX`.
- Use `CodeAssembler` with typed register constants, memory expressions and labels. C++ keywords such as `xor` use a trailing underscore. Request `RETURN_NEW_INSTRUCTION_OFFSETS` when using `label_ip()`. Calling `assemble()` retains the instruction list. Calling `take_instructions()` transfers it and resets pending state.
- `IntelFormatter`, `GasFormatter`, `MasmFormatter` and `NasmFormatter` implement `Formatter`. Operand mapping accounts for hidden, implicit and reordered operands. The formatter borrows its `SymbolResolver` and `FormatterOptionsProvider`. Keep them alive until detached. Override `FormatterOutput` for classified text.
- `FastFormatter` and `SpecializedFormatter<Traits>` use the shared syntax implementation. The specialized wrapper applies the trait defaults and feature switches. No performance equivalence with the Rust implementation is assumed.
- `InstructionInfoFactory::info(instruction, options)`, `InstructionExtensions`, `OpCodeInfo::get`, `get_register_info` and `memory_size_ext` provide access analysis and metadata. Some Rust accessors correspond to C++ public fields or overloaded methods.

Recompile consumers after updating. The formatter interfaces, decoder state and result structures have changed.

## Example

```cpp
#include <iced_x86/iced_x86.hpp>
#include <iced_x86/code_assembler.hpp>
#include <vector>

int main() {
    using namespace iced_x86;
    static_assert(IcedFeatures::has_block_encoder());
    CodeAssembler a(64);
    a.mov(rax, rbx);
    a.add(rax, 7);
    const auto bytes = a.assemble(0x1000);
    Decoder decoder(64, bytes, 0x1000);
    std::vector<Instruction> instructions;
    for (const auto& i : decoder) instructions.push_back(i);
    if (instructions.size() != 2) return 1;
    if (IntelFormatter().format_to_string(instructions[0]) != "mov rax,rbx") return 2;
    if (GasFormatter().format_to_string(instructions[1]) != "add $7,%rax") return 3;
    auto result = BlockEncoder::encode(64, instructions, 0x2000);
    if (!result || result->code_buffer != bytes) return 4;
    return 0;
}
```

## Regenerating the tables

Use the pinned upstream checkout in a sibling directory called `iced`. The importers consume the source tables and instruction definitions. The opcode description exporter uses Cargo to query the upstream API.

```powershell
py tools/import_tables.py ../iced
py tools/import_assembler.py ../iced
py tools/import_formatters.py ../iced
py tools/import_opcodes.py ../iced
```

## Verification scope

The native test executable includes block relocation, assembler, metadata, encoder, decoder and formatter regressions. The separate Windows verification kit compares output with the pinned Rust library, including its generated assembler tests, block encoder cases and formatter fixtures. Seeded inputs exercise additional byte sequences. These comparisons check specific behavior. They do not establish equivalence for every possible input or cover third-party language bindings, optional Rust serialization, compiler-specific optimizations or binary compatibility.
