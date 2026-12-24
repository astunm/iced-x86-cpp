// SPDX-License-Identifier: MIT
// Regression cases for the upstream iced decoder and instruction-info comparison.
#include "test_utils.hpp"
#include "iced_x86/decoder.hpp"
#include "iced_x86/encoder.hpp"
#include "iced_x86/instruction_info.hpp"
#include "iced_x86/intel_formatter.hpp"
#include "iced_x86/rflags_bits.hpp"

namespace {
using namespace iced_x86;
using namespace iced_x86::InstructionExtensions;
using test::require;
using test::require_eq;
using Bytes = std::vector<uint8_t>;

Instruction read_one(const Bytes& bytes, unsigned bits = 64, unsigned options = 0, uint64_t ip = 0x1000) {
    Decoder decoder(bits, bytes, ip, options);
    DecoderError error{};
    auto i = decoder.decode_out(error);
    require(error == DecoderError::NONE && !i.is_invalid(), test::bytes_to_hex(bytes));
    require_eq(bytes.size(), decoder.position(), "consumed bytes");
    return i;
}

Bytes encode_one(const Instruction& i, unsigned bits = 64) {
    Encoder encoder(bits);
    auto result = encoder.encode(i, 0x1000);
    if (!result) test::fail(result.error().message);
    return encoder.take_buffer();
}

ICED_TEST(evex_signed_compression_and_full_displacement) {
    for (auto bits : {16u, 32u, 64u}) {
        for (auto byte : {0, 1, 127, 128, 255}) {
            Bytes bytes{0x62, 0xF1, 0x7C, 0x48, 0x10, 0x50, uint8_t(byte)};
            auto i = read_one(bytes, bits);
            uint64_t mask = UINT64_MAX >> (64 - bits);
            require_eq((uint64_t(int8_t(byte)) * 64) & mask, i.memory_displacement64(), "disp8*N");
            require_eq(bytes, encode_one(i, bits), "compressed round trip");
        }
    }
    auto i = read_one({0x62, 0xF1, 0x7C, 0x48, 0x10, 0x50, 1});
    i.set_memory_displacement64(6);
    require_eq(Bytes{0x62, 0xF1, 0x7C, 0x48, 0x10, 0x90, 6, 0, 0, 0}, encode_one(i), "disp32 fallback");
    auto b = read_one({0x62, 0xF1, 0x4C, 0xDB, 0x14, 0x50, 1});
    require(b.is_broadcast() && b.memory_displacement64() == 4, "broadcast scale");
    require_eq("vunpcklps zmm2{k3}{z},zmm6,[rax+4]{1to16}", IntelFormatter{}.format_to_string(b), "broadcast text");
}

ICED_TEST(address_size_override_wraps_at_32_bits) {
    Bytes bytes{0x67, 1, 0x35, 0x34, 0x12, 0x5A, 0xA5};
    auto i = read_one(bytes);
    require_eq(Register::EIP, i.memory_base(), "EIP base");
    require_eq(0xA55A223BULL, i.memory_displacement64(), "target");
    require_eq(bytes, encode_one(i), "EIP encoding");
    auto wrap = read_one({0x67, 0x8B, 5, 0, 0, 0, 0}, 64, 0, 0xFFFFFFFEULL);
    require_eq(5ULL, wrap.memory_displacement64(), "EIP wraps");
}

ICED_TEST(displacement_size_hints_are_address_widths) {
    for (auto bytes : {Bytes{0x48, 0x8B, 0x80, 0x12, 0x34, 0x56, 0x78},
                       Bytes{1, 0xB0, 0x34, 0x12, 0x5A, 0xA5}, Bytes{0x67, 0xA0, 0x12, 0x34, 0x56, 0x78}}) {
        auto i = read_one(bytes);
        require_eq(bytes.front() == 0x67 ? 4u : 8u, i.memory_displ_size(), "displacement hint");
        require_eq(bytes, encode_one(i), "address encoding");
    }
}

ICED_TEST(loop_counter_and_branch_target) {
    struct LoopCase { unsigned bits; bool override_address; Code codes[4]; };
    const LoopCase cases[] = {
        {16,false,{Code::LOOPNE_REL8_16_CX, Code::LOOPE_REL8_16_CX, Code::LOOP_REL8_16_CX, Code::JCXZ_REL8_16}},
        {16,true, {Code::LOOPNE_REL8_16_ECX, Code::LOOPE_REL8_16_ECX, Code::LOOP_REL8_16_ECX, Code::JECXZ_REL8_16}},
        {32,false,{Code::LOOPNE_REL8_32_ECX, Code::LOOPE_REL8_32_ECX, Code::LOOP_REL8_32_ECX, Code::JECXZ_REL8_32}},
        {32,true, {Code::LOOPNE_REL8_32_CX, Code::LOOPE_REL8_32_CX, Code::LOOP_REL8_32_CX, Code::JCXZ_REL8_32}},
        {64,false,{Code::LOOPNE_REL8_64_RCX, Code::LOOPE_REL8_64_RCX, Code::LOOP_REL8_64_RCX, Code::JRCXZ_REL8_64}},
        {64,true, {Code::LOOPNE_REL8_64_ECX, Code::LOOPE_REL8_64_ECX, Code::LOOP_REL8_64_ECX, Code::JECXZ_REL8_64}}
    };
    for (const auto& c : cases) {
        for (unsigned n = 0; n < 4; ++n) {
            Bytes bytes{uint8_t(0xE0 + n), 0x5A};
            if (c.override_address) bytes.insert(bytes.begin(), 0x67);
            auto i = read_one(bytes, c.bits);
            require_eq(c.codes[n], i.code(), "loop variant");
            require_eq(0x105A + bytes.size(), i.near_branch_target(), "loop target");
            require_eq(bytes, encode_one(i, c.bits), "loop bytes");
        }
    }
}

ICED_TEST(xop_stream_position_and_truncation) {
    Bytes bytes{0x8F, 0xE8, 0x48, 0x85, 0x10, 0x40, 0x90};
    Decoder d(64, bytes, 0x1000, 0);
    DecoderError error{};
    auto i = d.decode_out(error);
    require_eq(DecoderError::NONE, error, "XOP status");
    require_eq(Code::XOP_VPMACSSWW_XMM_XMM_XMMM128_XMM, i.code(), "XOP code");
    require_eq(6u, d.position(), "XOP boundary");
    require_eq(Code::NOPD, d.decode_out(error).code(), "next instruction");
    Bytes cut{0x8F, 0xE8, 0x48};
    Decoder truncated(64, cut, 0x1000, 0);
    require(truncated.decode_out(error).is_invalid(), "truncated XOP");
    require_eq(DecoderError::NO_MORE_BYTES, error, "truncation status");
    require_eq(cut.size(), truncated.position(), "truncation boundary");
}

ICED_TEST(instruction_info_explicit_and_implicit_effects) {
    InstructionInfoFactory factory;
    auto nop = read_one({0x90});
    require(stack_pointer_increment(nop) == 0 && rflags_read(nop) == 0, "NOP");
    auto ret = read_one({0xC3});
    auto mem = factory.info(ret).used_memory();
    require(stack_pointer_increment(ret) == 8 && mem.size() == 1, "RET stack");
    require(mem[0].base == Register::RSP && mem[0].access == OpAccess::READ, "RET read");
    auto cmp = read_one({0x48, 0x39, 0xD8});
    const auto& info = factory.info(cmp);
    require(info.op_access(0) == OpAccess::READ && info.op_access(1) == OpAccess::READ, "CMP operands");
    require_eq(RflagsBits::OF | RflagsBits::SF | RflagsBits::ZF | RflagsBits::AF | RflagsBits::CF | RflagsBits::PF,
               rflags_written(cmp), "CMP flags");
    require(factory.info(read_one({0x48, 0x8D, 3})).used_memory().empty(), "LEA does not read data");
    require_eq(FlowControl::EXCEPTION, flow_control(read_one({0x0F, 0x0B})), "UD2");
    auto zero = read_one({0xC5, 0xF8, 0x77});
    require_eq(EncodingKind::VEX, encoding(zero), "VZEROUPPER");
    auto features = cpuid_features(zero);
    require(features.size() == 1 && features[0] == CpuidFeature::AVX, "AVX feature");
}

ICED_TEST(prefix_options_legacy_fallback_and_validity) {
    require_eq(Code::LES_R16_M1616, read_one({0xC4, 0x18}, 16).code(), "LES");
    require_eq(Code::LDS_R16_M1616, read_one({0xC5, 0x18}, 16).code(), "LDS");
    require_eq(Code::BOUND_R32_M3232, read_one({0x62, 0x18}, 32).code(), "BOUND");
    require_eq(Code::NOPD, read_one({0xF3, 0x90}, 64, DecoderOptions::NO_PAUSE).code(), "NO_PAUSE");
    require_eq(Code::PAUSE, read_one({0xF3, 0x90}).code(), "PAUSE");
    Bytes mvex{0x62, 0xF1, 0x78, 8, 0x18, 0x40, 1};
    auto i = read_one(mvex, 64, DecoderOptions::KNC);
    require_eq(Code::MVEX_VPREFETCHNTA_M, i.code(), "MVEX");
    require_eq(mvex, encode_one(i), "MVEX encoding");
    Bytes d3{0x0F, 0x0F, 0xC1, 0xBF};
    require_eq(d3, encode_one(read_one(d3)), "3DNow suffix");
    Bytes store{0x62, 0xF1, 0x7C, 0x8B, 0x11, 0x50, 1};
    Decoder d(64, store, 0x1000, 0);
    DecoderError error{};
    require(d.decode_out(error).is_invalid(), "zeroing store");
    require_eq(DecoderError::INVALID_INSTRUCTION, error, "invalid status");
    require_eq(store.size(), d.position(), "invalid length");
    require(read_one(store, 64, DecoderOptions::NO_INVALID_CHECK).zeroing_masking(), "NO_INVALID_CHECK");
}

ICED_TEST(intel_ip_relative_text) {
    IntelFormatter fmt;
    auto i = read_one({0x48, 0x8B, 5, 0, 0, 0, 0});
    require_eq("mov rax,[1007h]", fmt.format_to_string(i), "resolved RIP");
    fmt.options().set_rip_relative_addresses(true);
    require_eq("mov rax,[rip]", fmt.format_to_string(i), "zero displacement");
    auto neg = read_one({0x48, 0x8B, 5, 0xF9, 0xFF, 0xFF, 0xFF});
    require_eq("mov rax,[rip-7]", fmt.format_to_string(neg), "negative RIP displacement");
    fmt.options().set_show_memory_size(true);
    fmt.options().set_space_after_operand_separator(true);
    require_eq("mov rax, qword ptr [rip-7]", fmt.format_to_string(neg), "explicit formatting options");
}
} // namespace
