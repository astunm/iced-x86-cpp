// SPDX-License-Identifier: MIT
// Copyright (C) 2018-present iced project and contributors
#include "formatter_common.hpp"
#include "dialects.hpp"
#include "number_formatter.hpp"
#include "iced_x86/op_code_info.hpp"
#include "iced_x86/instruction_info.hpp"
#include <algorithm>
#include <array>
#include <stdexcept>

namespace iced_x86::internal {
namespace {
#include "dialect_data.inc"
using K = RuleKind;
using T = FormatterTextKind;
using namespace InstructionExtensions;

const Rule &get_rule(Dialect syntax, Code code) {
    auto id = unsigned(code);
    switch (syntax) {
    case Dialect::Intel:
        return dialect_rules[fast_rules[id]];
    case Dialect::Gas:
        return dialect_rules[gas_rules[id]];
    case Dialect::Masm:
        return dialect_rules[masm_rules[id]];
    case Dialect::Nasm:
        return dialect_rules[nasm_rules[id]];
    default:
        return dialect_rules[fast_rules[id]];
    }
}

unsigned address_bits(const Instruction &i, OpKind kind) {
    if (kind >= OpKind::MEMORY_SEG_SI && kind < OpKind::MEMORY)
        return 16u << ((unsigned(kind) - unsigned(OpKind::MEMORY_SEG_SI)) % 3);
    auto r = i.memory_base();
    if (r == Register::NONE)
        r = i.memory_index();
    if (r >= Register::AX && r <= Register::R15_W)
        return 16;
    if ((r >= Register::EAX && r <= Register::R15_D) || r == Register::EIP)
        return 32;
    if ((r >= Register::RAX && r <= Register::R15) || r == Register::RIP)
        return 64;
    if (i.memory_displ_size() >= 2)
        return i.memory_displ_size() * 8;
    return bitness(i);
}

uint64_t immediate(const Instruction &i, OpKind kind) {
    switch (kind) {
    case OpKind::IMMEDIATE8:
        return i.immediate8();
    case OpKind::IMMEDIATE8_2ND:
        return i.immediate8_2nd();
    case OpKind::IMMEDIATE16:
        return i.immediate16();
    case OpKind::IMMEDIATE32:
        return i.immediate32();
    case OpKind::IMMEDIATE8TO16:
        return uint16_t(i.immediate8to16());
    case OpKind::IMMEDIATE8TO32:
        return uint32_t(i.immediate8to32());
    case OpKind::IMMEDIATE8TO64:
        return uint64_t(i.immediate8to64());
    case OpKind::IMMEDIATE32TO64:
        return uint64_t(i.immediate32to64());
    default:
        return i.immediate64();
    }
}

enum class OutputMode { All, Operands, One };
struct Discard final : FormatterOutput {
    void write(std::string_view, FormatterTextKind) override {}
};
struct OperandMap {
    unsigned count = 0;
    std::array<std::optional<uint32_t>, 16> index{};
    std::array<OpAccess, 16> access{};
};

struct Writer {
    const Instruction &i;
    const FormatterOptions &defaults;
    FormatterOutput &target;
    SymbolResolver *resolver;
    Dialect syntax;
    FormatterOptionsProvider *provider = nullptr;
    std::optional<FormatterOptions> local = provider ? std::optional(defaults) : std::nullopt;
    const FormatterOptions &o = provider ? *local : defaults;
    OutputMode mode = OutputMode::All;
    unsigned selected = 0, mnemonic_flags = 0;
    OperandMap *mapping = nullptr;
    Discard discard{};
    bool active() const {
        return mode == OutputMode::All ||
               (printed && (mode == OutputMode::Operands || printed == selected + 1));
    }
    FormatterOutput &out() { return active() ? target : discard; }
    const Rule &rule = get_rule(syntax, i.code());
    const bool intel = syntax == Dialect::Intel;
    const IntelEntry &meta = entry(i);
    K rule_kind() const {
        if (!intel)
            return rule.kind;
        switch (meta.kind) {
        case Syntax::nop:
            return K::nop;
        case Syntax::Reg16:
            return K::Reg16;
        case Syntax::Reg32:
            return K::Reg32;
        case Syntax::ST_STi:
            return K::ST_STi;
        case Syntax::STi_ST:
            return K::STi_ST;
        case Syntax::maskmovq:
            return K::maskmovq;
        case Syntax::reg:
            return K::reg;
        case Syntax::invlpga:
            return K::invlpga;
        case Syntax::jcc:
            return K::Jcc;
        case Syntax::bcst:
            return K::bcst;
        default:
            return K::Normal;
        }
    }
    const K kind = rule_kind();
    const unsigned flags = intel ? meta.flags : rule.flags;
    const unsigned bits = bitness(i);
    const unsigned ms = unsigned(i.memory_size_enum());
    const bool gas = syntax == Dialect::Gas, masm = syntax == Dialect::Masm;
    const bool nasm = syntax == Dialect::Nasm, fast = syntax == Dialect::Fast;
    const bool upper = o.uppercase_all();
    bool display_segment(Register default_seg) const {
        return i.segment_prefix() != Register::NONE &&
               (o.show_useless_prefixes() ||
                (show_segment(i, default_seg) && !OpCodeInfo::get(i.code()).ignores_segment()));
    }
    const bool explicit_segment = display_segment(Register::DS);
    const bool broadcast = (intel_memory[ms] >> 5) != 0;
    const bool string_op = kind == K::YD || kind == K::DX || kind == K::YX || kind == K::XY ||
                           kind == K::YA || kind == K::AX || kind == K::AY;
    const bool short_masm = !masm || (!explicit_segment && (!bits || address_bits(i, i.op0_kind()) == bits));
    const bool implicit_string =
        string_op && (!explicit_segment || kind == K::YD || kind == K::YA) &&
        address_bits(i, i.op0_kind() == OpKind::REGISTER ? i.op1_kind() : i.op0_kind()) == bits;
    unsigned count = i.op_count(), printed = 0, column = 0;
    std::string mnemonic{intel ? intel_names[meta.mnemonic] : dialect_names[rule.name]};

    void write(std::string_view s, T type = T::PUNCTUATION) { out().write(s, type); }
    void keyword(std::string_view s) {
        out().write_keyword(i, with_case(s, upper || o.uppercase_keywords()));
    }
    static PrefixKind prefix_kind(std::string_view s) {
        constexpr std::string_view names[]{"es",
                                           "cs",
                                           "ss",
                                           "ds",
                                           "fs",
                                           "gs",
                                           "lock",
                                           "rep",
                                           "repe",
                                           "repne",
                                           "",
                                           "",
                                           "hint-not-taken",
                                           "hint-taken",
                                           "bnd",
                                           "notrack",
                                           "xacquire",
                                           "xrelease"};
        for (unsigned n = 0; n < std::size(names); ++n)
            if (s == names[n])
                return PrefixKind(n);
        if (s == "ht")
            return PrefixKind::HINT_TAKEN;
        if (s == "hnt")
            return PrefixKind::HINT_NOT_TAKEN;
        if (s == "repz")
            return PrefixKind::REPE;
        if (s == "repnz")
            return PrefixKind::REPNE;
        return s.starts_with("a") ? PrefixKind::ADDRESS_SIZE : PrefixKind::OPERAND_SIZE;
    }
    std::optional<uint32_t> source_operand{};
    void decorator(std::string_view value, DecoratorKind type = DecoratorKind::ROUNDING_CONTROL) {
        if (value.empty())
            return;
        if (value == "sae")
            type = DecoratorKind::SUPPRESS_ALL_EXCEPTIONS;
        write("{");
        out().write_decorator(i, printed - 1, source_operand,
                              with_case(value, upper || o.uppercase_decorators()), type);
        write("}");
    }
    void prefix(std::string_view s) {
        if (mnemonic_flags & FormatMnemonicOptions::NO_PREFIXES)
            return;
        if (column)
            write(" ", T::TEXT);
        column += unsigned(s.size()) + 1;
        out().write_prefix(i, with_case(s, upper || o.uppercase_prefixes()), prefix_kind(s));
    }
    void apply_options(std::optional<uint32_t> index) {
        if (!provider || !active())
            return;
        *local = defaults;
        const bool data = i.code() >= Code::DECLARE_BYTE && i.code() <= Code::DECLARE_QWORD;
        if (!index && !data)
            return;
        const auto k = data ? OpKind::IMMEDIATE8 : i.op_kind(*index);
        if (k == OpKind::REGISTER)
            return;
        const bool branch = k <= OpKind::FAR_BRANCH32;
        const bool memory = k >= OpKind::MEMORY_SEG_SI;
        FormatterOperandOptions operand(defaults);
        auto number = memory   ? NumberFormattingOptions::with_displacement(defaults)
                      : branch ? NumberFormattingOptions::with_branch(defaults)
                               : NumberFormattingOptions::with_immediate(defaults);
        provider->operand_options(i, printed - 1, index, operand, number);
        number.apply(*local);
        local->set_show_branch_size(operand.branch_size());
        local->set_memory_size_options(operand.memory_size_options());
        local->set_rip_relative_addresses(operand.rip_relative_addresses());
        if (branch)
            local->set_branch_leading_zeros(number.leading_zeros);
        else if (memory)
            local->set_signed_memory_displacements(number.signed_number);
        else
            local->set_signed_immediate_operands(number.signed_number);
    }
    void sep(std::optional<uint32_t> index = {}, OpAccess access = OpAccess::READ) {
        if (mapping) {
            mapping->index[printed] = index;
            mapping->access[printed] = access;
        }
        if (printed++ && mode != OutputMode::One) {
            write(",");
            if (o.space_after_operand_separator())
                write(" ", T::TEXT);
        } else if (mode == OutputMode::All) {
            const auto first = (std::min)(256u, o.first_operand_char_index());
            const auto end = (std::max)(first, column + 1);
            unsigned tabs = 0, tab = o.tab_size();
            if (tab && end / tab > column / tab) {
                tabs = end / tab - column / tab;
                column = end / tab * tab;
            }
            write(std::string(tabs, '\t') + std::string(end - column, ' '), T::TEXT);
        }
        source_operand = index;
        apply_options(index);
    }
    void reg(Register r, unsigned /*op*/ = 0, bool implicit_st = false) {
        bool cap = upper || o.uppercase_registers();
        if (gas && !o.gas_naked_registers())
            write("%", T::REGISTER);
        auto name = dialect_register(syntax, r, cap);
        if (!o.prefer_st0() && (implicit_st))
            name = cap ? "ST" : "st";
        out().write_register(i, printed - 1, source_operand, name, r);
    }
    void number(uint64_t value, unsigned pad_bits = 0, unsigned width = 0, T text = T::NUMBER,
                bool is_signed = false, bool negative = false) {
        if (!width)
            width = value <= UINT8_MAX ? 8 : value <= UINT16_MAX ? 16 : value <= UINT32_MAX ? 32 : 64;
        auto index = width == 8 ? 0 : width == 16 ? 2 : width == 32 ? 4 : 6;
        auto nk = NumberKind(index + !is_signed);
        out().write_number(i, printed ? printed - 1 : 0, source_operand, format_unsigned(o, value, pad_bits),
                           negative ? 0 - value : value, nk, text);
    }
    T target_kind() const {
        return flow_control(i) == FlowControl::CALL ? T::FUNCTION_ADDRESS : T::LABEL_ADDRESS;
    }
    std::optional<SymbolResult> resolve(unsigned op, uint64_t value, unsigned size) {
        if (!resolver || !active())
            return {};
        return resolver->try_get_symbol(i, int(printed) - 1, int(op), value, int(size));
    }
    void write_symbol(const SymbolResult &sym, uint64_t value, bool addition = false, bool memory = false) {
        bool negative = has_flag(sym.flags, SymbolFlags::SIGNED);
        bool spaces = memory && !gas && o.space_between_memory_add_operators();
        auto sign = [&](bool neg) { write(spaces ? (neg ? " - " : " + ") : (neg ? "-" : "+"), T::OPERATOR); };
        if (addition)
            sign(negative);
        else if (negative)
            write("-", T::OPERATOR);
        out().write_symbol(i, printed - 1, source_operand, value, sym);
        auto delta = negative ? sym.address - value : value - sym.address;
        if (delta) {
            sign(int64_t(delta) < 0);
            number(int64_t(delta) < 0 ? 0 - delta : delta);
        }
        if (o.show_symbol_address()) {
            write(" (");
            number(value, fast ? 0 : value <= UINT16_MAX ? 16 : value <= UINT32_MAX ? 32 : 64);
            write(")");
        }
    }
    bool symbol(unsigned op, uint64_t value, unsigned size, bool imm = false) {
        auto sym = resolve(op, value, size);
        if (!sym)
            return false;
        if (imm && (masm || fast) && !has_flag(sym->flags, SymbolFlags::RELATIVE))
            keyword("offset ");
        write_symbol(*sym, value);
        return true;
    }
    void select_condition() {
        for (std::string_view start : {"cmov", "set", "loop", "j", "cmp"}) {
            if (!mnemonic.starts_with(start))
                continue;
            std::string_view condition = std::string_view(mnemonic).substr(start.size());
            if (start == "loop" &&
                (condition.ends_with("d") || condition.ends_with("w") || condition.ends_with("q")))
                condition.remove_suffix(1);
            if (start == "cmp") {
                if (!condition.ends_with("xadd"))
                    return;
                condition.remove_suffix(4);
            }
            if (condition == "b") {
                constexpr std::string_view values[] = {"b", "c", "nae"};
                auto idx = unsigned(o.cc_b());
                if (idx < std::size(values))
                    mnemonic.replace(start.size(), condition.size(), values[idx]);
                return;
            }
            if (condition == "ae") {
                constexpr std::string_view values[] = {"ae", "nb", "nc"};
                auto idx = unsigned(o.cc_ae());
                if (idx < std::size(values))
                    mnemonic.replace(start.size(), condition.size(), values[idx]);
                return;
            }
            if (condition == "e") {
                constexpr std::string_view values[] = {"e", "z"};
                auto idx = unsigned(o.cc_e());
                if (idx < std::size(values))
                    mnemonic.replace(start.size(), condition.size(), values[idx]);
                return;
            }
            if (condition == "ne") {
                constexpr std::string_view values[] = {"ne", "nz"};
                auto idx = unsigned(o.cc_ne());
                if (idx < std::size(values))
                    mnemonic.replace(start.size(), condition.size(), values[idx]);
                return;
            }
            if (condition == "be") {
                constexpr std::string_view values[] = {"be", "na"};
                auto idx = unsigned(o.cc_be());
                if (idx < std::size(values))
                    mnemonic.replace(start.size(), condition.size(), values[idx]);
                return;
            }
            if (condition == "a") {
                constexpr std::string_view values[] = {"a", "nbe"};
                auto idx = unsigned(o.cc_a());
                if (idx < std::size(values))
                    mnemonic.replace(start.size(), condition.size(), values[idx]);
                return;
            }
            if (condition == "p") {
                constexpr std::string_view values[] = {"p", "pe"};
                auto idx = unsigned(o.cc_p());
                if (idx < std::size(values))
                    mnemonic.replace(start.size(), condition.size(), values[idx]);
                return;
            }
            if (condition == "np") {
                constexpr std::string_view values[] = {"np", "po"};
                auto idx = unsigned(o.cc_np());
                if (idx < std::size(values))
                    mnemonic.replace(start.size(), condition.size(), values[idx]);
                return;
            }
            if (condition == "l") {
                constexpr std::string_view values[] = {"l", "nge"};
                auto idx = unsigned(o.cc_l());
                if (idx < std::size(values))
                    mnemonic.replace(start.size(), condition.size(), values[idx]);
                return;
            }
            if (condition == "ge") {
                constexpr std::string_view values[] = {"ge", "nl"};
                auto idx = unsigned(o.cc_ge());
                if (idx < std::size(values))
                    mnemonic.replace(start.size(), condition.size(), values[idx]);
                return;
            }
            if (condition == "le") {
                constexpr std::string_view values[] = {"le", "ng"};
                auto idx = unsigned(o.cc_le());
                if (idx < std::size(values))
                    mnemonic.replace(start.size(), condition.size(), values[idx]);
                return;
            }
            if (condition == "g") {
                constexpr std::string_view values[] = {"g", "nle"};
                auto idx = unsigned(o.cc_g());
                if (idx < std::size(values))
                    mnemonic.replace(start.size(), condition.size(), values[idx]);
                return;
            }
            return;
        }
    }
    void prepare() {
        bool memory = false;
        for (unsigned n = 0; n < count; ++n)
            memory |= i.op_kind(n) == OpKind::MEMORY;
        const bool mismatch = bits && rule.bits && bits != rule.bits;
        if (auto alias = pseudo(i, o); !alias.empty() && count) {
            mnemonic = alias;
            --count;
        }
        if (kind == K::nop && use_xchg(i))
            mnemonic = "xchg";
        if (kind == K::AamAad && i.immediate8() == 10)
            count = 0;
        if (kind == K::String || (kind == K::XLAT && short_masm) || implicit_string)
            count = 0;
        bool suffix = implicit_string;
        if (masm && kind == K::XLAT)
            mnemonic = short_masm ? "xlatb" : "xlat";
        if (kind == K::OpSize || kind == K::OpSize_1 || kind == K::OpSize_2 || kind == K::OpSize3 ||
            kind == K::Loopcc2 || kind == K::fword)
            suffix = mismatch;
        if (kind == K::OpSize3)
            suffix = bits && !(bits & rule.bits);
        if (kind == K::OpSize2_bnd || kind == K::OpSize2) {
            const unsigned slot = gas && o.gas_show_mnemonic_size_suffix() ? 3
                                  : bits == 16                             ? 1
                                  : bits == 32                             ? 2
                                  : bits == 64                             ? 3
                                                                           : 0;
            mnemonic = dialect_names[return_names[rule.reg][slot]];
        }
        if (gas && kind == K::far)
            suffix = mismatch;
        if (gas) {
            if (kind == K::movabs && i.memory_displ_size() == 8)
                mnemonic = "movabs";
            if ((memory && (flags & 1) && !broadcast) || o.gas_show_mnemonic_size_suffix())
                suffix = true;
            if (kind == K::os2_3 || kind == K::os2_4)
                suffix |= mismatch;
            if (kind == K::os_mem2)
                suffix |= !(bits & rule.bits);
            if (kind == K::Loop)
                suffix |= rule.reg != bits;
        }
        select_condition();
        if (gas && o.gas_show_mnemonic_size_suffix() && (kind == K::Reg16 || (kind == K::mem16 && memory)))
            mnemonic.push_back('w');
        else if (gas && o.gas_show_mnemonic_size_suffix() && kind == K::nop && use_xchg(i))
            mnemonic.push_back(rule.reg == unsigned(Register::AX)    ? 'w'
                               : rule.reg == unsigned(Register::EAX) ? 'l'
                                                                     : 'q');
        else if (suffix && rule.suffix)
            mnemonic.push_back(char(rule.suffix));
        unsigned addr = 0, data = 0;
        if (kind == K::asz)
            addr = rule.bits;
        if (kind == K::XLAT)
            addr = address_bits(i, i.op0_kind());
        if ((gas || (nasm && bits == 64)) && kind == K::movabs)
            addr = i.memory_displ_size() * 8;
        if (kind == K::maskmovq || kind == K::String)
            addr = address_bits(i, i.op0_kind() == OpKind::REGISTER ? i.op1_kind() : i.op0_kind());
        if (kind == K::Jcc || kind == K::os || kind == K::os_2 || kind == K::os_3 || kind == K::Loop)
            data = rule.bits;
        if (nasm && kind == K::Jcc && !flags)
            data = 0;
        if (nasm && kind == K::os_mem2 && !(bits & rule.bits))
            data = bits == 16 ? 32 : 16;
        if (kind == K::push_imm8 || (kind == K::push_imm && bits == 64))
            data = rule.bits;
        if ((kind == K::os_mem && memory) || kind == K::os_mem_reg16) {
            if (rule.bits != (bits == 64 ? 32 : bits))
                data = rule.bits;
        }
        if (gas && (flags & 6) == 6)
            data = 64;
        if (nasm && (flags & 0x18) == 0x18)
            data = 64;
        if (gas && kind == K::far && rule.bits == 64)
            data = 64;
        if (intel) {
            if ((flags & operand_size_mask) == operand_size_mask)
                prefix("data64");
            if (meta.kind == Syntax::movabs)
                addr = i.memory_displ_size() * 8;
            if (meta.kind == Syntax::asz)
                addr = meta.bits;
            if (meta.kind == Syntax::loop)
                addr = meta.reg == unsigned(Register::CX)    ? 16
                       : meta.reg == unsigned(Register::ECX) ? 32
                                                             : 64;
            if (bits && meta.bits && bits != meta.bits &&
                (meta.kind == Syntax::jcc || meta.kind == Syntax::os_bnd || meta.kind == Syntax::loop ||
                 (meta.kind == Syntax::os && !(bits == 64 && meta.bits == 32))))
                prefix("data" + std::to_string(meta.bits));
            if (bits && addr && addr != bits)
                prefix("addr" + std::to_string(addr));
            addr = data = 0;
        }
        if (data && bits &&
            (data != bits || (data == 64 && (kind == K::os_mem || kind == K::os_mem_reg16 ||
                                             kind == K::Normal || kind == K::far))) &&
            !masm && !fast) {
            if (gas && (kind == K::Loop || (flags & 0x40))) {
                if (!(mnemonic_flags & FormatMnemonicOptions::NO_PREFIXES)) {
                    keyword(".byte");
                    write(" 0x66;");
                    column += 12;
                }
            } else if (gas && data == 64)
                prefix("rex.w");
            else
                prefix((gas ? "data" : "o") + std::to_string(data));
        }
        if (addr && bits && addr != bits && !masm && !fast)
            prefix((gas ? "addr" : "a") + std::to_string(addr));
        const bool hint =
            kind == K::Jcc && (i.segment_prefix() == Register::CS || i.segment_prefix() == Register::DS);
        if (hint && nasm)
            prefix(i.segment_prefix() == Register::DS ? "ds" : "cs");
        const auto mem_kind = i.op0_kind() == OpKind::REGISTER ? i.op1_kind() : i.op0_kind();
        const bool es_only = mem_kind >= OpKind::MEMORY_ESDI && mem_kind <= OpKind::MEMORY_ESRDI &&
                             i.op1_kind() < OpKind::MEMORY_SEG_SI;
        const bool fixed_es =
            es_only || (i.op0_kind() == OpKind::REGISTER && i.op1_kind() >= OpKind::MEMORY_ESDI &&
                        i.op1_kind() <= OpKind::MEMORY_ESRDI);
        bool has_mem = memory;
        for (unsigned n = 0; n < count; ++n)
            has_mem |= i.op_kind(n) >= OpKind::MEMORY_SEG_SI;
        if (((fast || (o.show_useless_prefixes() && !hint)) && i.segment_prefix() != Register::NONE &&
             (!has_mem || fixed_es) &&
             !(i.segment_prefix() == Register::DS &&
               (ENC_FLAGS3[unsigned(i.code())] & EncFlags3::NOTRACK))) ||
            (explicit_segment && ((!masm && !intel && !fixed_es &&
                                   (kind == K::String || kind == K::maskmovq || kind == K::XLAT)) ||
                                  i.mnemonic() == Mnemonic::MONITOR || i.mnemonic() == Mnemonic::MONITORX ||
                                  i.mnemonic() == Mnemonic::CLZERO || i.mnemonic() == Mnemonic::UMONITOR)))
            prefix(get_register_name(unsigned(i.segment_prefix()), false));
        const auto f = ENC_FLAGS3[unsigned(i.code())];
        const bool acquire = i.has_xacquire_prefix();
        const bool release = i.has_xrelease_prefix();
        if (acquire)
            prefix("xacquire");
        if (release)
            prefix("xrelease");
        if (i.has_lock_prefix())
            prefix("lock");
        if (hint && intel)
            prefix(i.segment_prefix() == Register::DS ? "hint-taken" : "hint-not-taken");
        if (hint && masm)
            prefix(i.segment_prefix() == Register::DS ? "ht" : "hnt");
        if ((f & EncFlags3::NOTRACK) && i.segment_prefix() == Register::DS)
            prefix("notrack");
        bool repeated = fast || (entry(i).flags & repeat_prefix) || o.show_useless_prefixes();
        bool ret = i.code() == Code::RETNW || i.code() == Code::RETND || i.code() == Code::RETNQ;
        if (i.has_rep_prefix() && !release && (repeated || ret))
            prefix((f & EncFlags3::REPNE) ? (o.cc_e() == CC_e::Z ? "repz" : "repe") : "rep");
        if (i.has_repne_prefix() && !acquire) {
            if (f & EncFlags3::BND)
                prefix("bnd");
            else if (repeated)
                prefix(o.cc_ne() == CC_ne::NZ ? "repnz" : "repne");
        }
        if (!(mnemonic_flags & FormatMnemonicOptions::NO_MNEMONIC)) {
            if (column)
                write(" ", T::TEXT);
            const auto text = with_case(mnemonic, upper || o.uppercase_mnemonics());
            if (i.code() >= Code::DECLARE_BYTE && i.code() <= Code::DECLARE_QWORD)
                write(text, T::DIRECTIVE);
            else
                out().write_mnemonic(i, text);
            column += unsigned(mnemonic.size());
            if (intel && (flags & far_mnemonic)) {
                keyword(" far");
                column += 4;
            }
        }
        if (gas && hint && !(mnemonic_flags & FormatMnemonicOptions::NO_PREFIXES)) {
            out().write_prefix(i,
                               with_case(i.segment_prefix() == Register::DS ? ",pt" : ",pn",
                                         upper || o.uppercase_prefixes()),
                               i.segment_prefix() == Register::DS ? PrefixKind::HINT_TAKEN
                                                                  : PrefixKind::HINT_NOT_TAKEN);
            column += 3;
        }
    }
    void mem_size(const std::optional<SymbolResult> &sym) {
        if (gas || !o.show_memory_size())
            return;
        bool show = o.memory_size_options() == MemorySizeOptions::ALWAYS;
        bool minimal = o.memory_size_options() == MemorySizeOptions::MINIMAL;
        if (masm)
            show |= (flags & (minimal ? 16 : 8)) || broadcast || string_op || (kind == K::XLAT && !minimal);
        if (nasm || intel)
            show |= (flags & (minimal ? 4 : 2)) && !(kind == K::bcst && broadcast);
        if (fast)
            show |= (flags & 1) || broadcast;
        if (kind == K::memsize || (intel && meta.kind == Syntax::memsize)) {
            if (!bits || (bits & (intel ? meta.bits : rule.bits)))
                return;
            show = true;
        }
        if (nasm && (kind == K::far_mem || (kind == K::pblendvb && i.mnemonic() != Mnemonic::SHA256RNDS2)))
            return;
        if ((intel || masm) && sym && has_flag(sym->flags, SymbolFlags::HAS_SYMBOL_SIZE) &&
            o.memory_size_options() != MemorySizeOptions::ALWAYS) {
            auto other = unsigned(sym->symbol_size);
            bool same = other < std::size(intel_memory) && (intel ? intel_memory[ms] == intel_memory[other]
                                                                  : masm_sizes[ms] == masm_sizes[other]);
            if (same)
                return;
            if (!minimal)
                show = true;
        }
        if (!show || ((nasm || intel) && (flags & 1)))
            return;
        auto name = intel  ? intel_keywords[intel_memory[ms] & 31][0]
                    : fast ? fast_sizes[ms]
                    : masm ? masm_sizes[ms]
                           : nasm_sizes[ms];
        if (masm) {
            if ((flags & 7) == 1 && name == "qword ptr")
                name = "mmword ptr";
            if ((flags & 7) == 2 && name == "xmmword ptr")
                name = "oword ptr";
            if ((flags & 7) == 4)
                name = "xmmword ptr";
            if ((flags & 7) == 5)
                name = (bits == 16 || bits == 32) ? "dword ptr" : "qword ptr";
        }
        if (!name.empty()) {
            keyword(name);
            write(" ");
        }
    }
    void memory(unsigned op) {
        auto k = i.op_kind(op);
        Register base = i.memory_base(), index = i.memory_index(), segment = i.memory_segment();
        uint64_t disp = i.memory_displacement64();
        bool implicit = k != OpKind::MEMORY;
        unsigned width = address_bits(i, k);
        if (implicit) {
            constexpr Register regs[] = {Register::SI, Register::ESI, Register::RSI,
                                         Register::DI, Register::EDI, Register::RDI,
                                         Register::DI, Register::EDI, Register::RDI};
            base = regs[unsigned(k) - unsigned(OpKind::MEMORY_SEG_SI)];
            if (k >= OpKind::MEMORY_ESDI)
                segment = Register::ES;
            index = Register::NONE;
            disp = 0;
        }
        if (i.mnemonic() == Mnemonic::XLATB)
            index = Register::NONE;
        bool iprel = base == Register::RIP || base == Register::EIP;
        if (iprel) {
            if (o.rip_relative_addresses())
                disp -= i.next_ip();
            else
                base = Register::NONE;
        }
        bool has_regs = base != Register::NONE || index != Register::NONE;
        if (has_regs && width == 16)
            disp = int16_t(disp);
        if (has_regs && width == 32)
            disp = int32_t(disp);
        uint64_t address = implicit ? 0 : i.memory_displacement64();
        if (width == 16)
            address = uint16_t(address);
        if (width == 32)
            address = uint32_t(address);
        auto sym = resolve(op, address, width / 8);
        mem_size(sym);
        bool segment_visible =
            o.always_show_segment_register() ||
            (fast && i.segment_prefix() != Register::NONE &&
             !((ENC_FLAGS3[unsigned(i.code())] & EncFlags3::NOTRACK) &&
               i.segment_prefix() == Register::DS)) ||
            (implicit
                 ? explicit_segment
                 : display_segment(base == Register::BP || base == Register::EBP || base == Register::RBP ||
                                           base == Register::ESP || base == Register::RSP
                                       ? Register::SS
                                       : Register::DS));
        if (masm && !has_regs && !sym && bits != 64 && o.masm_add_ds_prefix32())
            segment_visible = true;
        bool outside =
            masm && (sym ? !o.masm_symbol_displ_in_brackets()
                         : !o.masm_displ_in_brackets() && (has_regs || (segment_visible && bits != 64)));
        if (nasm)
            write(o.space_after_memory_bracket() ? "[ " : "[");
        if (nasm && iprel && width == 32 && !o.rip_relative_addresses())
            keyword("dword ");
        if (nasm && kind == K::movabs && (width == 64 || (bits != 64 && width != bits)))
            keyword(width == 64 ? "qword " : width == 32 ? "dword " : "word ");
        if (nasm && iprel && !o.rip_relative_addresses())
            keyword("rel ");
        if (segment_visible) {
            reg(segment, op);
            write(":");
        }
        auto plus = [&](bool negative = false) {
            write(o.space_between_memory_add_operators() ? (negative ? " - " : " + ")
                                                         : (negative ? "-" : "+"),
                  T::OPERATOR);
        };
        auto displacement = [&] {
            if (sym) {
                write_symbol(*sym, address, has_regs && !gas && !outside, true);
                return;
            }
            if (!disp && has_regs && !(o.show_zero_displacements() && i.memory_displ_size()))
                return;
            bool negative = has_regs && int64_t(disp) < 0 && o.signed_memory_displacements();
            if (has_regs && !gas && !outside)
                plus(negative);
            else if (negative)
                write("-", T::OPERATOR);
            {
                auto value = negative ? 0 - disp : disp;
                if (width == 16)
                    value = uint16_t(value);
                if (width == 32)
                    value = uint32_t(value);
                unsigned pad = o.displacement_leading_zeros() ? (has_regs && width == 64 ? 32 : width) : 0;
                const unsigned size = i.memory_displ_size();
                unsigned field = size <= 1 && value <= UINT8_MAX    ? 8
                                 : size <= 2 && value <= UINT16_MAX ? 16
                                 : size <= 4 && value <= UINT32_MAX ? 32
                                                                    : 64;
                number(value, pad, field, T::NUMBER, has_regs && o.signed_memory_displacements(), negative);
            }
        };
        if (outside) {
            displacement();
            if (!has_regs)
                return;
        }
        if (!gas && !nasm)
            write(o.space_after_memory_bracket() ? "[ " : "[");
        const bool hide_scale = !fast && !o.show_useless_prefixes() &&
                                (i.mnemonic() == Mnemonic::BNDLDX || i.mnemonic() == Mnemonic::BNDSTX);
        auto scale = hide_scale ? 1 : i.memory_index_scale();
        if (gas) {
            displacement();
            if (!has_regs)
                return;
            write(o.space_after_memory_bracket() ? "( " : "(");
            if (base != Register::NONE)
                reg(base, op);
            if (index == Register::NONE && width != 16 && (scale != 1 || o.always_show_scale()))
                write(",");
            if (index != Register::NONE) {
                auto comma = o.gas_space_after_memory_operand_comma() ? ", " : ",";
                write(comma);
                reg(index, op);
                if (scale != 1 || o.always_show_scale()) {
                    write(comma);
                    number(scale);
                }
            }
            write(o.space_after_memory_bracket() ? " )" : ")");
        } else {
            if (base != Register::NONE)
                reg(base, op);
            if (index != Register::NONE) {
                if (base != Register::NONE)
                    plus();
                bool show_scale =
                    width != 16 && (scale != 1 || o.always_show_scale() || base == Register::NONE);
                auto mul = o.space_between_memory_mul_operators() ? " * " : "*";
                if (show_scale && o.scale_before_index()) {
                    write(std::to_string(scale), T::NUMBER);
                    write(mul, T::OPERATOR);
                }
                reg(index, op);
                if (show_scale && !o.scale_before_index()) {
                    write(mul, T::OPERATOR);
                    write(std::to_string(scale), T::NUMBER);
                }
            }
            if (!outside)
                displacement();
            write(o.space_after_memory_bracket() ? " ]" : "]");
        }
        constexpr std::string_view bcast[] = {"", "1to2", "1to4", "1to8", "1to16", "1to32"};
        if (gas || nasm || intel)
            decorator(bcast[intel_memory[ms] >> 5], DecoratorKind::BROADCAST);
        if (i.is_mvex_eviction_hint())
            decorator("eh", DecoratorKind::EVICTION_HINT);
    }
    void near_branch(unsigned op) {
        auto k = i.op_kind(op);
        unsigned width = k == OpKind::NEAR_BRANCH16 ? 16 : k == OpKind::NEAR_BRANCH32 ? 32 : 64;
        if (!gas && !fast && o.show_branch_size()) {
            const bool near = i.mnemonic() == Mnemonic::JMPE || is_jmp_near(i) || is_jcc_near(i) ||
                              i.code() == Code::VEX_KNC_JKZD_KR_REL32_64 ||
                              i.code() == Code::VEX_KNC_JKNZD_KR_REL32_64;
            if ((intel && (meta.flags & short_branch)) ||
                (!intel && ((masm && (i.code() == Code::VEX_KNC_JKZD_KR_REL8_64 ||
                                      i.code() == Code::VEX_KNC_JKNZD_KR_REL8_64)) ||
                            is_jmp_short(i) || is_jcc_short(i) || (entry(i).flags & short_branch))))
                keyword("short ");
            else if (masm && near)
                keyword("near ptr ");
            else if (nasm) {
                if (kind == K::Jcc)
                    keyword("near ");
                if (width != bits && (near || kind == K::os_call))
                    keyword(width == 16 ? "word " : "dword ");
            }
        }
        if (!symbol(op, i.near_branch_target(), width / 8))
            number(i.near_branch_target(), o.branch_leading_zeros() ? width : 0, width, target_kind());
    }

    void operand(unsigned n) {
        auto k = i.op_kind(n);
        if (nasm && ((kind == K::far_mem && (o.memory_size_options() == MemorySizeOptions::DEFAULT ||
                                             o.memory_size_options() == MemorySizeOptions::ALWAYS)) ||
                     (kind == K::far && o.show_branch_size()))) {
            if (bits && bits != rule.bits)
                keyword(rule.bits == 16 ? "word " : "dword ");
            if (kind == K::far_mem)
                keyword("far ");
        }
        if (gas && ((flags & 0x20) || kind == K::far))
            write("*", T::OPERATOR);
        if (k == OpKind::REGISTER) {
            auto r = i.op_register(n);
            if (kind == K::Reg16 || kind == K::os_mem_reg16) {
                if (r >= Register::EAX && r <= Register::R15_D)
                    r = Register(unsigned(Register::AX) + unsigned(r) - unsigned(Register::EAX));
                if (r >= Register::RAX && r <= Register::R15)
                    r = Register(unsigned(Register::AX) + unsigned(r) - unsigned(Register::RAX));
            }
            if (kind == K::Reg32 && r >= Register::RAX && r <= Register::R15)
                r = Register(unsigned(Register::EAX) + unsigned(r) - unsigned(Register::RAX));
            if (kind == K::STIG2_2b)
                keyword("to ");
            reg(r, n, (kind == K::ST_STi && n == 0) || (kind == K::STi_ST && n == 1));
        } else if (k >= OpKind::MEMORY_SEG_SI)
            memory(n);
        else if (k <= OpKind::NEAR_BRANCH64)
            near_branch(n);
        else if (k == OpKind::FAR_BRANCH16 || k == OpKind::FAR_BRANCH32) {
            auto offset = k == OpKind::FAR_BRANCH16 ? i.far_branch16() : i.far_branch32();
            auto show_offset = [&] {
                if (!symbol(n, offset, k == OpKind::FAR_BRANCH16 ? 2 : 4))
                    number(offset, o.branch_leading_zeros() ? (k == OpKind::FAR_BRANCH16 ? 16 : 32) : 0,
                           k == OpKind::FAR_BRANCH16 ? 16 : 32, target_kind());
            };
            auto show_selector = [&] {
                if (!symbol(n, i.far_branch_selector(), 2))
                    number(i.far_branch_selector(), o.branch_leading_zeros() ? 16 : 0, 16, T::SELECTOR_VALUE);
            };
            if (intel) {
                show_offset();
                write(o.space_after_operand_separator() ? ", " : ",");
                show_selector();
            } else {
                if (gas)
                    write("$", T::OPERATOR);
                if (masm && o.show_branch_size())
                    keyword("far ptr ");
                show_selector();
                if (gas) {
                    write(o.space_after_operand_separator() ? ", " : ",");
                    write("$", T::OPERATOR);
                } else
                    write(":");
                show_offset();
            }
        } else {
            auto value = immediate(i, k);
            if (gas)
                write("$", T::OPERATOR);
            unsigned width = 8;
            switch (k) {
            case OpKind::IMMEDIATE16:
            case OpKind::IMMEDIATE8TO16:
                width = 16;
                break;
            case OpKind::IMMEDIATE32:
            case OpKind::IMMEDIATE8TO32:
                width = 32;
                break;
            case OpKind::IMMEDIATE64:
            case OpKind::IMMEDIATE8TO64:
            case OpKind::IMMEDIATE32TO64:
                width = 64;
                break;
            default:
                break;
            }
            if (nasm && o.nasm_show_sign_extended_immediate_size() && i.mnemonic() != Mnemonic::TEST &&
                (kind == K::SignExt_3 || kind == K::SignExt_4 || kind == K::imul || kind == K::push_imm8 ||
                 (kind == K::push_imm && !(rule.bits == 16 && bits == 16)))) {
                if (k == OpKind::IMMEDIATE8TO16 || k == OpKind::IMMEDIATE8TO32 || k == OpKind::IMMEDIATE8TO64)
                    keyword("byte ");
                else if (width == 16)
                    keyword("word ");
                else if (width == 32 || (kind == K::SignExt_4 && i.op0_kind() == OpKind::REGISTER))
                    keyword("dword ");
                else
                    keyword("qword ");
            }
            if (!symbol(n, value, width / 8, true)) {
                const bool negative = o.signed_immediate_operands() && ((value >> (width - 1)) & 1);
                if (negative) {
                    write("-", T::OPERATOR);
                    value = (0 - value) & (~uint64_t{0} >> (64 - width));
                }
                number(value, o.leading_zeros() ? width : 0, width, T::NUMBER, o.signed_immediate_operands(),
                       negative);
            }
        }
        if (!n) {
            if (i.op_mask() != Register::NONE && !(intel && meta.kind == Syntax::opmask_op)) {
                write("{");
                reg(i.op_mask());
                write("}");
            }
            if (i.zeroing_masking())
                decorator("z", DecoratorKind::ZEROING_MASKING);
            if (intel)
                decorator(rounding());
            if (intel && meta.kind == Syntax::opmask_op && i.op_mask() != Register::NONE) {
                sep();
                reg(i.op_mask());
            }
        }
        unsigned conv = unsigned(i.mvex_reg_mem_conv());
        if (conv && n + (i.op_kind(i.op_count() - 1) == OpKind::IMMEDIATE8 ? 2 : 1) == i.op_count()) {
            const auto &mvex = get_mvex_info(i.code());
            if (mvex.conv_fn != MvexConvFn::NONE) {
                constexpr std::string_view names[] = {"",        "",      "cdab",  "badc",   "dacb",  "aaaa",
                                                      "bbbb",    "cccc",  "dddd",  "",       "1to16", "4to16",
                                                      "float16", "uint8", "sint8", "uint16", "sint16"};
                if ((conv == 10 || conv == 11) && !(mvex.flags2 & MvexInfoFlags2::CONV_FN32))
                    decorator(conv == 10 ? "1to8" : "4to8", DecoratorKind::SWIZZLE_MEM_CONV);
                else if (conv < std::size(names))
                    decorator(names[conv], DecoratorKind::SWIZZLE_MEM_CONV);
            }
        }
    }

    std::string_view rounding() const {
        const unsigned rc = unsigned(i.rounding_control());
        if (rc && rc <= 4 && (fast || show_rounding(i.code()) || o.show_useless_prefixes())) {
            constexpr std::string_view rc_names[] = {"", "rn", "rd", "ru", "rz"};
            constexpr std::string_view sae_names[] = {"", "rn-sae", "rd-sae", "ru-sae", "rz-sae"};
            bool plain = (ENC_FLAGS3[unsigned(i.code())] & EncFlags3::ENCODING_MASK) ==
                             unsigned(iced_x86::EncodingKind::MVEX) &&
                         !i.suppress_all_exceptions();
            if (intel && rc == 1)
                return plain ? "rne" : "rne-sae";
            return plain ? rc_names[rc] : sae_names[rc];
        }
        return i.suppress_all_exceptions() ? "sae" : "";
    }

    void format() {
        prepare();
        if (i.code() >= Code::DECLARE_BYTE && i.code() <= Code::DECLARE_QWORD) {
            for (unsigned n = 0; n < i.declare_data_len(); ++n) {
                sep();
                unsigned width = 8u << (unsigned(i.code()) - unsigned(Code::DECLARE_BYTE));
                uint64_t value = i.code() == Code::DECLARE_BYTE    ? i.get_declare_byte_value(n)
                                 : i.code() == Code::DECLARE_WORD  ? i.get_declare_word_value(n)
                                 : i.code() == Code::DECLARE_DWORD ? i.get_declare_dword_value(n)
                                                                   : i.get_declare_qword_value(n);
                if (symbol(n, value, width / 8, true))
                    continue;
                const bool negative = o.signed_immediate_operands() && (value >> (width - 1));
                if (negative) {
                    write("-", T::OPERATOR);
                    value = (0 - value) & (~uint64_t{0} >> (64 - width));
                }
                number(value, o.leading_zeros() ? width : 0, width, T::NUMBER, o.signed_immediate_operands(),
                       negative);
            }
            return;
        }
        if (!fast && o.use_pseudo_ops() &&
            (i.op0_register() == Register::ST1 || i.op1_register() == Register::ST1)) {
            switch (i.mnemonic()) {
            case Mnemonic::FADDP:
            case Mnemonic::FCOM:
            case Mnemonic::FCOMP:
            case Mnemonic::FDIVP:
            case Mnemonic::FDIVRP:
            case Mnemonic::FMULP:
            case Mnemonic::FSUBP:
            case Mnemonic::FSUBRP:
            case Mnemonic::FUCOM:
            case Mnemonic::FUCOMP:
            case Mnemonic::FXCH:
                return;
            default:
                break;
            }
        }
        auto extra = [&](Register r) {
            sep();
            reg(r);
        };
        if (intel && meta.kind == Syntax::ST1) {
            sep();
            reg(Register::ST0, 0, true);
        }
        if (kind == K::nop && use_xchg(i)) {
            auto r = Register(intel ? meta.reg : rule.reg);
            for (int j = 0; j < 2; ++j) {
                sep({}, OpAccess::NONE);
                reg(r);
            }
            return;
        }
        if (kind == K::reg)
            extra(Register(intel ? meta.reg : rule.reg));
        if (kind == K::Int3) {
            sep();
            if (!symbol(0, 3, 1, true))
                number(3);
        }
        if (kind == K::invlpga) {
            auto width = intel ? meta.bits : rule.bits;
            extra(width == 16 ? Register::AX : width == 32 ? Register::EAX : Register::RAX);
            extra(Register::ECX);
        }
        if (kind == K::monitor) {
            extra(Register(rule.reg));
            extra(bits == 64 ? Register::RCX : Register::ECX);
            extra(bits == 64 ? Register::RDX : Register::EDX);
        }
        if (kind == K::mwait || kind == K::mwaitx) {
            extra(bits == 16 ? Register::AX : bits == 32 ? Register::EAX : Register::RAX);
            extra(bits == 64 ? Register::RCX : Register::ECX);
            if (kind == K::mwaitx) {
                sep({}, OpAccess::COND_READ);
                reg(bits == 64 ? Register::RBX : Register::EBX);
            }
        }
        unsigned first = (kind == K::STIG1 || (kind == K::maskmovq && short_masm)) ? 1 : 0;
        if (kind == K::STIG2_2a || kind == K::STIG2_2b || (string_op && kind == K::YA))
            count = 1;
        if (kind == K::YA && implicit_string)
            count = 0;
        if (string_op && (kind == K::AX || kind == K::AY))
            first = 1;
        if (intel && meta.kind == Syntax::StringIg0)
            first = 1;
        if (intel && meta.kind == Syntax::StringIg1)
            count = 1;
        std::array<unsigned, 5> indices{0, 1, 2, 3, 4};
        auto total = count > first ? count - first : 0;
        for (unsigned j = 0; j < total; ++j)
            indices[j] = j + first;
        if (!fast && o.use_pseudo_ops() && i.mnemonic() == Mnemonic::IMUL && total == 3 &&
            i.op1_kind() == OpKind::REGISTER && i.op0_register() == i.op1_register()) {
            indices[1] = 2;
            total = 2;
        }
        if ((gas && !(flags & 0x80)) || kind == K::reverse)
            std::reverse(indices.begin(), indices.begin() + total);
        auto rc = rounding();
        bool rc_operand = !rc.empty() && (gas || nasm);
        unsigned rc_index = rule.bits;
        if (kind == K::pops && total) {
            bool imm = i.op_kind(indices[gas ? 0 : total - 1]) == OpKind::IMMEDIATE8;
            rc_index = gas ? unsigned(imm) : total - unsigned(imm);
        }
        if (gas && kind == K::pblendvb)
            extra(Register::XMM0);
        for (unsigned j = 0; j <= total; ++j) {
            if (rc_operand && j == rc_index) {
                sep({}, OpAccess::NONE);
                decorator(rc);
            }
            if (j < total) {
                auto op = indices[j];
                if (i.mnemonic() == Mnemonic::IMUL && total == 2 && count == 3 && op == 0)
                    sep({}, OpAccess::READ_WRITE);
                else
                    sep(op);
                operand(op);
            }
        }
        if (!rc_operand && !intel)
            decorator(rc);
        if (intel && meta.kind == Syntax::ST2) {
            sep();
            reg(Register::ST0, 0, true);
        }
        if (intel && kind == K::maskmovq && explicit_segment)
            extra(i.segment_prefix());
        if (nasm && kind == K::Loop && rule.reg &&
            bits != (rule.reg == unsigned(Register::CX)    ? 16u
                     : rule.reg == unsigned(Register::ECX) ? 32u
                                                           : 64u))
            extra(Register(rule.reg));
        if (!gas && kind == K::pblendvb)
            extra(Register::XMM0);
    }
};
} // namespace

std::string_view dialect_register(Dialect syntax, Register reg, bool upper) {
    if (unsigned(reg) == 249)
        return upper ? "ST" : "st";
    if (reg == Register::NONE || unsigned(reg) > 249)
        return "???";
    if (reg >= Register::R8_L && reg <= Register::R15_L) {
        constexpr std::string_view lower[] = {"r8b", "r9b", "r10b", "r11b", "r12b", "r13b", "r14b", "r15b"};
        constexpr std::string_view caps[] = {"R8B", "R9B", "R10B", "R11B", "R12B", "R13B", "R14B", "R15B"};
        return (upper ? caps : lower)[unsigned(reg) - unsigned(Register::R8_L)];
    }
    if (syntax != Dialect::Nasm && reg >= Register::ST0 && reg <= Register::ST7) {
        constexpr std::string_view lower[] = {"st(0)", "st(1)", "st(2)", "st(3)",
                                              "st(4)", "st(5)", "st(6)", "st(7)"};
        constexpr std::string_view caps[] = {"ST(0)", "ST(1)", "ST(2)", "ST(3)",
                                             "ST(4)", "ST(5)", "ST(6)", "ST(7)"};
        return (upper ? caps : lower)[unsigned(reg) - unsigned(Register::ST0)];
    }
    return get_register_name(unsigned(reg), upper);
}

void write_dialect(Dialect syntax, const Instruction &i, const FormatterOptions &options,
                   FormatterOutput &out, SymbolResolver *resolver) {
    Writer{i, options, out, resolver, syntax}.format();
}
} // namespace iced_x86::internal

namespace iced_x86 {
NumberFormattingOptions NumberFormattingOptions::with_immediate(const FormatterOptions &o) {
    NumberFormattingOptions n;
    n.number_base = o.number_base();
    n.uppercase_hex = o.uppercase_hex();
    n.small_hex_numbers_in_decimal = o.small_hex_numbers_in_decimal();
    n.add_leading_zero_to_hex_numbers = o.add_leading_zero_to_hex_numbers();
    n.digit_separator = o.digit_separator();
    n.signed_number = o.signed_immediate_operands();
    n.leading_zeros = o.leading_zeros();
    switch (n.number_base) {
    case NumberBase::HEXADECIMAL:
        n.prefix = o.hex_prefix();
        n.suffix = o.hex_suffix();
        n.digit_group_size = o.hex_digit_group_size();
        break;
    case NumberBase::DECIMAL:
        n.prefix = o.decimal_prefix();
        n.suffix = o.decimal_suffix();
        n.digit_group_size = o.decimal_digit_group_size();
        break;
    case NumberBase::OCTAL:
        n.prefix = o.octal_prefix();
        n.suffix = o.octal_suffix();
        n.digit_group_size = o.octal_digit_group_size();
        break;
    case NumberBase::BINARY:
        n.prefix = o.binary_prefix();
        n.suffix = o.binary_suffix();
        n.digit_group_size = o.binary_digit_group_size();
        break;
    }
    return n;
}
NumberFormattingOptions NumberFormattingOptions::with_branch(const FormatterOptions &o) {
    auto n = with_immediate(o);
    n.signed_number = false;
    n.leading_zeros = o.branch_leading_zeros();
    return n;
}
NumberFormattingOptions NumberFormattingOptions::with_displacement(const FormatterOptions &o) {
    auto n = with_immediate(o);
    n.signed_number = o.signed_memory_displacements();
    n.displacement_leading_zeros = o.displacement_leading_zeros();
    return n;
}
void NumberFormattingOptions::apply(FormatterOptions &o) const {
    o.set_number_base(number_base);
    o.set_uppercase_hex(uppercase_hex);
    o.set_digit_separator(digit_separator);
    o.set_small_hex_numbers_in_decimal(small_hex_numbers_in_decimal);
    o.set_add_leading_zero_to_hex_numbers(add_leading_zero_to_hex_numbers);
    o.set_leading_zeros(leading_zeros);
    o.set_displacement_leading_zeros(displacement_leading_zeros);
    switch (number_base) {
    case NumberBase::HEXADECIMAL:
        o.set_hex_prefix(prefix);
        o.set_hex_suffix(suffix);
        o.set_hex_digit_group_size(digit_group_size);
        break;
    case NumberBase::DECIMAL:
        o.set_decimal_prefix(prefix);
        o.set_decimal_suffix(suffix);
        o.set_decimal_digit_group_size(digit_group_size);
        break;
    case NumberBase::OCTAL:
        o.set_octal_prefix(prefix);
        o.set_octal_suffix(suffix);
        o.set_octal_digit_group_size(digit_group_size);
        break;
    case NumberBase::BINARY:
        o.set_binary_prefix(prefix);
        o.set_binary_suffix(suffix);
        o.set_binary_digit_group_size(digit_group_size);
        break;
    }
}
std::string Formatter::format_integer(uint64_t value, unsigned bits, bool negative,
                                      const NumberFormattingOptions *n) const {
    auto opts = options_;
    if (n)
        n->apply(opts);
    return (negative ? "-" : "") + internal::format_unsigned(opts, value, opts.leading_zeros() ? bits : 0);
}
std::string_view Formatter::format_register(Register r) const {
    auto cap = options_.uppercase_registers() || options_.uppercase_all();
    if (syntax_ == internal::Dialect::Gas && !options_.gas_naked_registers()) {
        static const auto names = [] {
            std::array<std::array<std::string, 256>, 2> result;
            for (unsigned u = 0; u < 2; ++u)
                for (unsigned j = 0; j < 256; ++j)
                    result[u][j] = "%" + std::string(internal::dialect_register(internal::Dialect::Gas,
                                                                                Register(j), bool(u)));
            return result;
        }();
        return names[cap][unsigned(r)];
    }
    return internal::dialect_register(syntax_, r, cap);
}
void Formatter::format(const Instruction &i, FormatterOutput &output) {
    internal::Writer{i, options_, output, symbol_resolver_, syntax_, provider_}.format();
}
std::string Formatter::format_to_string(const Instruction &i) {
    std::string s;
    StringFormatterOutput output(s);
    format(i, output);
    return s;
}
void Formatter::format_mnemonic(const Instruction &i, FormatterOutput &output) {
    format_mnemonic_options(i, output, FormatMnemonicOptions::NONE);
}
void Formatter::format_mnemonic_options(const Instruction &i, FormatterOutput &output, uint32_t flags) {
    internal::Writer writer{i, options_, output, nullptr, syntax_};
    writer.mnemonic_flags = flags;
    writer.prepare();
}
void Formatter::format_operand_separator(const Instruction &, FormatterOutput &output) {
    output.write(",", FormatterTextKind::PUNCTUATION);
    if (options_.space_after_operand_separator())
        output.write(" ", FormatterTextKind::TEXT);
}
void Formatter::format_all_operands(const Instruction &i, FormatterOutput &output) {
    internal::Writer writer{i, options_, output, symbol_resolver_, syntax_, provider_};
    writer.mode = internal::OutputMode::Operands;
    writer.format();
}
void Formatter::format_operand(const Instruction &i, FormatterOutput &output, uint32_t operand) {
    internal::Writer writer{i, options_, output, symbol_resolver_, syntax_, provider_};
    writer.mode = internal::OutputMode::One;
    writer.selected = operand;
    writer.format();
    if (operand >= writer.printed)
        throw std::out_of_range("Invalid formatter operand");
}
namespace {
internal::OperandMap map_operands(const Formatter &f, internal::Dialect d, const Instruction &i) {
    internal::Discard sink;
    internal::Writer writer{i, f.options(), sink, nullptr, d};
    internal::OperandMap map;
    writer.mapping = &map;
    writer.format();
    map.count = writer.printed;
    return map;
}
} // namespace
uint32_t Formatter::operand_count(const Instruction &i) const {
    return map_operands(*this, syntax_, i).count;
}
std::optional<uint32_t> Formatter::get_instruction_operand(const Instruction &i, uint32_t n) const {
    auto map = map_operands(*this, syntax_, i);
    if (n >= map.count)
        throw std::out_of_range("Invalid formatter operand");
    return map.index[n];
}
std::optional<OpAccess> Formatter::op_access(const Instruction &i, uint32_t n) const {
    auto map = map_operands(*this, syntax_, i);
    if (n >= map.count)
        throw std::out_of_range("Invalid formatter operand");
    if (map.index[n])
        return std::nullopt;
    return map.access[n];
}
std::optional<uint32_t> Formatter::get_formatter_operand(const Instruction &i, uint32_t n) const {
    if (n >= i.op_count())
        throw std::out_of_range("Invalid instruction operand");
    auto map = map_operands(*this, syntax_, i);
    for (unsigned j = 0; j < map.count; ++j)
        if (map.index[j] == n)
            return j;
    return std::nullopt;
}
} // namespace iced_x86
