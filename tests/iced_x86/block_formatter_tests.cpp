// SPDX-License-Identifier: MIT
// Copyright (C) 2018-present iced project and contributors
// Includes cases from block_enc/tests/misc.rs and the upstream formatter fixtures.
#include "test_utils.hpp"
#include "iced_x86/block_encoder.hpp"
#include "iced_x86/decoder.hpp"
#include "iced_x86/instruction_create.hpp"
#include "iced_x86/fast_formatter.hpp"
#include "iced_x86/gas_formatter.hpp"
#include "iced_x86/intel_formatter.hpp"
#include "iced_x86/masm_formatter.hpp"
#include "iced_x86/nasm_formatter.hpp"
#include <array>
#include "iced_x86/encoder.hpp"
#include "iced_x86/op_code_info.hpp"

namespace {
using namespace iced_x86;
using namespace iced_x86::BlockEncoderOptions;
using test::require;
using test::require_eq;
using Bytes = std::vector<uint8_t>;
using Instructions = std::vector<Instruction>;
Instructions decode(const Bytes &bytes, uint64_t ip = 0x1000) {
    Decoder decoder(64, bytes, ip, 0);
    Instructions result;
    while (decoder.position() < bytes.size()) {
        DecoderError error{};
        result.push_back(decoder.decode_out(error));
        require(error == DecoderError::NONE, "invalid instruction");
    }
    return result;
}

ICED_TEST(block_empty_and_invalid_bitness) {
    for (auto bits : {16u, 32u, 64u}) {
        auto many = BlockEncoder::encode(bits, std::span<const InstructionBlock>{});
        require(many && many->empty(), "empty block list");
        auto result = BlockEncoder::encode(bits, InstructionBlock{{}, 0});
        require(result && !result->rip && result->code_buffer.empty() && result->reloc_infos.empty() &&
                    result->new_instruction_offsets.empty() && result->constant_offsets.empty(),
                "empty instructions");
    }
    for (auto bits : {0u, 128u}) {
        const Instructions invalid(1);
        const std::array blocks{InstructionBlock{invalid, 0}};
        require(!BlockEncoder::encode(bits, blocks), "invalid bitness for blocks");
        require(!BlockEncoder::encode(bits, blocks[0]), "invalid bitness");
    }
}

ICED_TEST(block_default_options_and_output_vectors) {
    constexpr uint64_t from = 0x123456789ABCDE00, to = 0x8000000000000000;
    auto src = decode({0xB0, 0, 0xEB, 9, 0xB0, 1, 0xE9, 3, 0, 0, 0, 0xB0, 2}, from);
    auto r = BlockEncoder::encode(64, src, to);
    require(r && r->rip == to && r->code_buffer.size() == 0x28 && r->reloc_infos.empty() &&
                r->new_instruction_offsets.empty() && r->constant_offsets.empty(),
            "default options");
    auto first = decode({0xE9, 0x56, 0x78, 0xA5, 0x5A}, from);
    auto second = decode({0x90, 0xE9, 0x56, 0x78, 0xA5, 0x5A}, from + (1ULL << 60));
    const std::array blocks{InstructionBlock{second, to + (1ULL << 60)}, InstructionBlock{first, to}};
    for (auto flags : {RETURN_RELOC_INFOS, RETURN_NEW_INSTRUCTION_OFFSETS, RETURN_CONSTANT_OFFSETS, 14u}) {
        auto results = BlockEncoder::encode(64, blocks, flags);
        require(results && results->size() == 2 && results->front().rip == to, "sorted blocks");
        for (size_t j = 0; j < 2; ++j) {
            auto &result = (*results)[j];
            require_eq((flags & RETURN_RELOC_INFOS) ? 1u : 0u, result.reloc_infos.size(), "relocations");
            require_eq((flags & RETURN_NEW_INSTRUCTION_OFFSETS) ? j + 1 : 0,
                       result.new_instruction_offsets.size(), "offsets");
            require_eq((flags & RETURN_CONSTANT_OFFSETS) ? j + 1 : 0, result.constant_offsets.size(),
                       "constants");
            if (flags & RETURN_NEW_INSTRUCTION_OFFSETS)
                require_eq(UINT32_MAX, result.new_instruction_offsets.back(), "replaced jump");
            if (flags & RETURN_RELOC_INFOS)
                require_eq(result.rip + 8, result.reloc_infos.front().address, "aligned pointer pool");
        }
    }
}
ICED_TEST(block_linked_targets_and_duplicate_ips) {
    auto src = decode({0xE9, 0xFB, 0x0F, 0, 0}, 0x1000);
    auto dst = decode({0x90}, 0x2000);
    std::array blocks{InstructionBlock{src, 0x4000}, InstructionBlock{dst, 0x4010}};
    auto result = BlockEncoder::encode(64, blocks, RETURN_CONSTANT_OFFSETS);
    require(result && result->size() == 2, "linked blocks");
    require_eq(Bytes{0xEB, 0x0E}, result->front().code_buffer, "cross-block branch");
    auto c = result->front().constant_offsets.front();
    require(c.immediate_offset == 1 && c.immediate_size == 1, "relocated constant offsets");
    dst[0].set_ip(0x1000);
    require(!BlockEncoder::encode(64, blocks), "duplicate IP");
}
ICED_TEST(block_declarations_and_ip_relative_memory) {
    for (size_t n = 1; n <= 16; ++n) {
        Bytes b(n, 0xCC);
        auto nop = InstructionFactory::with(Code::NOPD);
        Instructions src{nop, InstructionFactory::with_declare_byte_span(b), nop};
        auto result = BlockEncoder::encode(64, src, 0x123456789ABCDEF0);
        b.insert(b.begin(), 0x90);
        b.push_back(0x90);
        require(result && result->code_buffer == b, "declaration length");
    }
    Instructions src{InstructionFactory::with2(
        Code::ADD_R32_RM32, Register::ECX,
        MemoryOperand(Register::RIP, Register::NONE, 1, 0x123456789ABCDEF1, 8, false, Register::NONE))};
    auto result = BlockEncoder::encode(64, src, 0x12345678ABCDEF02);
    require(result && result->code_buffer == Bytes{3, 13, 0xE9, 0xEF, 0xEE, 0xEE}, "RIP-relative target");
}

ICED_TEST(formatter_dialects_and_operands) {
    auto i = decode({0x2E, 0x70, 0})[0];
    require_eq("hint-not-taken jo short 0000000000001003h", IntelFormatter().format_to_string(i), "Intel");
    require_eq("hnt jo short 0000000000001003h", MasmFormatter().format_to_string(i), "MASM");
    require_eq("cs jo short 0000000000001003h", NasmFormatter().format_to_string(i), "NASM");
    require_eq("jo,pn 0x0000000000001003", GasFormatter().format_to_string(i), "GAS");
    require_eq("cs jo 1003h", FastFormatter().format_to_string(i), "Fast");
    GasFormatter gas;
    i = decode({0x48, 0x8B, 0x0C, 0x90})[0];
    require_eq(2u, gas.operand_count(i), "GAS operands");
    require_eq(1u, gas.get_instruction_operand(i, 0).value(), "GAS source");
    std::string text;
    StringFormatterOutput out(text);
    gas.format_operand(i, out, 0);
    require_eq("(%rax,%rdx,4)", text, "GAS memory");
    out.clear();
    gas.format_mnemonic(i, out);
    require_eq("mov", text, "GAS mnemonic");
    gas.options().set_number_base(NumberBase::BINARY);
    gas.options().set_digit_separator("_");
    require_eq("-0b1000_0000", gas.format_i8(INT8_MIN), "signed binary");
}
ICED_TEST(formatter_large_symbol_and_reuse) {
    struct Resolver final : SymbolResolver {
        std::optional<SymbolResult> try_get_symbol(const Instruction &, int, int, uint64_t address,
                                                   int) override {
            return SymbolResult(address, std::string(1024, 'x'));
        }
    } resolver;
    FastFormatter fmt(&resolver);
    FastStringOutput output;
    fmt.format(decode({0xEB, 0})[0], output);
    require_eq("jmp " + std::string(1024, 'x'), output.str(), "long symbol");
    output.clear();
    fmt.format(decode({0x90})[0], output);
    require_eq("nop", output.view(), "reuse");
}
ICED_TEST(decoder_range_and_error_recovery) {
    const Bytes bytes{0x90, 0x62, 0xF1, 0x74, 0x08, 0x13, 0x50, 0x01, 0x90, 0x0F};
    Decoder decoder(64, bytes, 0x1000);
    Instructions list;
    for (const auto &i : decoder.iter())
        list.push_back(i);
    require_eq(4u, list.size(), "range includes invalid and truncated forms");
    require_eq(Code::INVALID, list[1].code(), "reserved vvvv");
    require_eq(0x1008ULL, list[2].ip(), "displacement consumed");
    require_eq(DecoderError::NO_MORE_BYTES, decoder.last_error(), "truncation");
    const auto ip = decoder.ip();
    require(!decoder.try_set_position(bytes.size() + 1), "seek beyond input");
    require_eq(bytes.size(), decoder.position(), "failed seek leaves position");
    require(decoder.try_set_position(0), "rewind");
    require_eq(ip, decoder.ip(), "IP independent of position");
    require(decoder.decode().has_value(), "decode after rewind");
    require_eq(DecoderError::NONE, decoder.last_error(), "error cleared");
    for (auto invalid : {0u, 8u, 48u, 128u}) {
        bool rejected = false;
        try {
            Decoder bad(invalid, bytes);
        } catch (const std::invalid_argument &) {
            rejected = true;
        }
        require(rejected, "invalid decoder bitness");
        rejected = false;
        try {
            Encoder bad(invalid);
        } catch (const std::invalid_argument &) {
            rejected = true;
        }
        require(rejected, "invalid encoder bitness");
    }
}

ICED_TEST(decoder_prefix_rules_and_metadata) {
    const Bytes reserved{0x62, 0xF1, 0xFE, 0x18, 0x7E, 0x50, 0x01};
    require(!Decoder(64, reserved).decode(), "reserved broadcast");
    auto allowed = Decoder(64, reserved, 0, DecoderOptions::NO_INVALID_CHECK).decode().value();
    require(!allowed.is_broadcast(), "ignored B bit");
    const Bytes reg_only{0x62, 0xF2, 0x7D, 0x08, 0x7A, 0x13};
    require(!Decoder(64, reg_only, 0, DecoderOptions::NO_INVALID_CHECK).decode(), "register form only");
    const auto i = decode({0x62, 0xF1, 0x7C, 0x1B, 0x51, 0x50, 0x01})[0];
    require(i.is_broadcast(), "broadcast allowed");
    require_eq(4ULL, i.memory_displacement64(), "scaled disp8");
    require(OpCodeInfo::get(i.code()).can_broadcast(), "opcode broadcast");
    auto address = i.virtual_address(1, 0, [](Register r, size_t, size_t) -> std::optional<uint64_t> {
        if (r == Register::RAX)
            return 0x1000;
        if (r == Register::DS)
            return 0;
        return {};
    });
    require_eq(0x1004ULL, address.value(), "virtual address");
    require_eq(-1, decode({0xD9, 0xE8})[0].fpu_stack_increment_info().increment, "fld1 stack");
}

ICED_TEST(formatter_per_operand_options) {
    struct Provider final : FormatterOptionsProvider {
        unsigned calls = 0;
        void operand_options(const Instruction &, uint32_t op, std::optional<uint32_t> index,
                             FormatterOperandOptions &opts, NumberFormattingOptions &number) override {
            ++calls;
            opts.set_branch_size(false);
            opts.set_rip_relative_addresses(true);
            number.leading_zeros = false;
            if (index || op == 0) {
                number.number_base = NumberBase::DECIMAL;
                number.prefix.clear();
                number.suffix.clear();
            }
        }
    } provider;
    IntelFormatter formatter(nullptr, &provider);
    require_eq("jmp 4098", formatter.format_to_string(decode({0xEB, 0})[0]), "branch options");
    const auto data = InstructionFactory::with_declare_byte_2(42, 42);
    require_eq("db 42,2Ah", formatter.format_to_string(data), "operand isolation");
    require_eq(3u, provider.calls, "one call per value");
    require_eq(2u, formatter.operand_count(data), "mapping");
    require_eq(3u, provider.calls, "mapping is side effect free");
    formatter.set_options_provider(nullptr);
    require_eq("db 2Ah,2Ah", formatter.format_to_string(data), "unchanged defaults");
    SpecializedFormatter<> fast;
    require_eq("db", fast.format_to_string(data), "declarations disabled");
    require_eq("jmp 0x1002", fast.format_to_string(decode({0xEB, 0})[0]), "specialized default");
}
ICED_TEST(formatter_callback_metadata) {
    struct Output final : FormatterOutput {
        std::vector<std::pair<uint32_t, uint32_t>> registers;
        uint64_t address{};
        void write(std::string_view, FormatterTextKind) override {}
        void write_register(const Instruction &, uint32_t op, std::optional<uint32_t> source,
                            std::string_view, Register) override {
            registers.emplace_back(op, source.value());
        }
        void write_number(const Instruction &, uint32_t op, std::optional<uint32_t> source, std::string_view,
                          uint64_t value, NumberKind kind, FormatterTextKind text) override {
            require(op == 0 && source == 0u && kind == NumberKind::UINT64 &&
                        text == FormatterTextKind::FUNCTION_ADDRESS,
                    "call metadata");
            address = value;
        }
    } output;
    GasFormatter().format(decode({0x48, 0x89, 0xD8})[0], output);
    require(output.registers == decltype(output.registers){{0, 1}, {1, 0}}, "GAS register mapping");
    IntelFormatter().format(decode({0xE8, 0, 0, 0, 0})[0], output);
    require_eq(0x1005ULL, output.address, "call target");
}
} // namespace
