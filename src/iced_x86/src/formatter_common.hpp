// SPDX-License-Identifier: MIT
// Copyright (C) 2018-present iced project and contributors

#include "iced_x86/intel_formatter.hpp"
#include "iced_x86/instruction.hpp"
#include "iced_x86/register.hpp"
#include "iced_x86/op_kind.hpp"
#include "iced_x86/mnemonic.hpp"
#include "iced_x86/code.hpp"
#include "iced_x86/memory_size.hpp"
#include "iced_x86/internal/formatter_regs.hpp"
#include "iced_x86/internal/formatter_mnemonics.hpp"
#include <string>
#include <string_view>
#include <cstdint>

#include "iced_x86/encoding_kind.hpp"
#include "iced_x86/internal/mvex_info.hpp"
#include "iced_x86/internal/encoder_data.hpp"
#include "iced_x86/internal/encoder_EncFlags3.hpp"

namespace iced_x86 {
namespace {
#include "intel_data.inc"
static_assert(std::size(intel_entries) == CODE_COUNT);

// The low bits are the upstream Intel InstrOpInfoFlags. The importer supplies
// the two high bits for repeat prefixes and reduced compare predicates.
constexpr unsigned no_size = 1, force_size = 2, short_branch = 8;
constexpr unsigned operand_size_mask = 0x30, far_mnemonic = 0x200, ignore_index = 0x2000;
constexpr unsigned reduced_predicates = 0x4000, repeat_prefix = 0x8000;

inline const IntelEntry &entry(const Instruction &i) {
    return intel_entries[static_cast<unsigned>(i.code())];
}

inline unsigned bitness(const Instruction &i) {
    switch (i.code_size()) {
    case CodeSize::CODE16:
        return 16;
    case CodeSize::CODE32:
        return 32;
    case CodeSize::CODE64:
        return 64;
    default:
        return 0;
    }
}

inline std::string with_case(std::string_view text, bool upper) {
    std::string result(text);
    if (upper)
        for (auto &c : result)
            if (c >= 'a' && c <= 'z')
                c -= 'a' - 'A';
    return result;
}

inline bool show_rounding(Code c) {
    switch (c) {
    case Code::EVEX_VCVTSI2SD_XMM_XMM_RM32_ER:
    case Code::EVEX_VCVTUSI2SD_XMM_XMM_RM32_ER:
    case Code::EVEX_VCVTDQ2PD_ZMM_K1Z_YMMM256B32_ER:
    case Code::EVEX_VCVTUDQ2PD_ZMM_K1Z_YMMM256B32_ER:
        return false;
    default:
        return true;
    }
}
inline bool show_segment(const Instruction &i, Register default_seg) {
    auto seg = i.segment_prefix();
    if (bitness(i) == 64)
        return seg == Register::FS || seg == Register::GS;
    return seg != Register::NONE && seg != default_seg;
}

inline bool use_xchg(const Instruction &i) {
    return entry(i).kind == Syntax::nop && bitness(i) && !(entry(i).bits & bitness(i));
}

inline std::string pseudo(const Instruction &i, const FormatterOptions &options) {
    const auto &info = entry(i);
    if (!options.use_pseudo_ops())
        return {};
    if (info.kind != Syntax::pops && info.kind != Syntax::pclmulqdq)
        return {};
    std::string name(intel_names[info.mnemonic]);
    const unsigned imm = i.immediate8();
    if (info.kind == Syntax::pclmulqdq) {
        if (imm & ~0x11u)
            return {};
        constexpr std::string_view pairs[] = {"lqlq", "hqlq", "lqhq", "hqhq"};
        name.replace(name.size() - 3, 1, pairs[(imm & 1) | ((imm & 16) >> 3)]);
        return name;
    }
    if (name.starts_with("vpcmp")) {
        if (imm >= 8)
            return {};
        name.insert(5, (info.flags & reduced_predicates) ? cc6[imm] : pcmpcc[imm]);
    } else if (name.starts_with("vpcom")) {
        if (imm >= 8)
            return {};
        name.insert(5, xopcc[imm]);
    } else {
        if (imm >= (name.starts_with("v") && !(info.flags & reduced_predicates) ? 32u : 8u))
            return {};
        name.insert(name.size() - 2, cc[imm]);
    }
    return name;
}
} // namespace

} // namespace iced_x86
