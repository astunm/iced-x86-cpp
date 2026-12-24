// SPDX-License-Identifier: MIT
// Copyright (C) 2018-present iced project and contributors
#pragma once

#include "formatter_options.hpp"
#include "formatter_output.hpp"
#include "op_access.hpp"
#include "symbol_resolver.hpp"
#include <optional>

namespace iced_x86 {
namespace internal {
enum class Dialect { Intel, Gas, Masm, Nasm, Fast };
}
namespace FormatMnemonicOptions {
using Value = uint32_t;
constexpr Value NONE = 0, NO_PREFIXES = 1, NO_MNEMONIC = 2;
} // namespace FormatMnemonicOptions

struct NumberFormattingOptions {
    std::string prefix, suffix, digit_separator;
    uint8_t digit_group_size = 0;
    NumberBase number_base = NumberBase::HEXADECIMAL;
    bool uppercase_hex = true, small_hex_numbers_in_decimal = true, add_leading_zero_to_hex_numbers = true;
    bool leading_zeros = false, signed_number = false, displacement_leading_zeros = false;

    static NumberFormattingOptions with_immediate(const FormatterOptions &);
    static NumberFormattingOptions with_displacement(const FormatterOptions &);
    static NumberFormattingOptions with_branch(const FormatterOptions &);
    void apply(FormatterOptions &) const;
};

class FormatterOperandOptions {
  public:
    explicit FormatterOperandOptions(const FormatterOptions &options)
        : branch_(options.show_branch_size()), relative_(options.rip_relative_addresses()),
          memory_(options.memory_size_options()) {}
    bool branch_size() const noexcept { return branch_; }
    void set_branch_size(bool value) noexcept { branch_ = value; }
    bool rip_relative_addresses() const noexcept { return relative_; }
    void set_rip_relative_addresses(bool value) noexcept { relative_ = value; }
    MemorySizeOptions memory_size_options() const noexcept { return memory_; }
    void set_memory_size_options(MemorySizeOptions value) noexcept { memory_ = value; }

  private:
    bool branch_, relative_;
    MemorySizeOptions memory_;
};

/// Overrides apply only to the current numeric or memory operand.
/// The formatter borrows the provider for as long as it is installed.
struct FormatterOptionsProvider {
    virtual ~FormatterOptionsProvider() = default;
    virtual void operand_options(const Instruction &, uint32_t operand,
                                 std::optional<uint32_t> instruction_operand, FormatterOperandOptions &,
                                 NumberFormattingOptions &) = 0;
};

/// Shared interface of the Intel, GAS, MASM and NASM formatters.
/// An absent mapping denotes an implicit operand or a hidden instruction operand.
/// Invalid operand indices throw std::out_of_range.
class Formatter {
  public:
    virtual ~Formatter() = default;
    FormatterOptions &options() noexcept { return options_; }
    const FormatterOptions &options() const noexcept { return options_; }
    SymbolResolver *symbol_resolver() const noexcept { return symbol_resolver_; }
    void set_symbol_resolver(SymbolResolver *resolver) noexcept { symbol_resolver_ = resolver; }

    FormatterOptionsProvider *options_provider() const noexcept { return provider_; }
    void set_options_provider(FormatterOptionsProvider *value) noexcept { provider_ = value; }

    void format(const Instruction &, FormatterOutput &);
    [[nodiscard]] std::string format_to_string(const Instruction &);
    [[nodiscard]] std::string_view format_register(Register) const;
    void format_mnemonic(const Instruction &, FormatterOutput &);
    void format_mnemonic_options(const Instruction &, FormatterOutput &, FormatMnemonicOptions::Value);
    [[nodiscard]] uint32_t operand_count(const Instruction &) const;
    [[nodiscard]] std::optional<OpAccess> op_access(const Instruction &, uint32_t operand) const;
    [[nodiscard]] std::optional<uint32_t> get_instruction_operand(const Instruction &,
                                                                  uint32_t operand) const;
    [[nodiscard]] std::optional<uint32_t> get_formatter_operand(const Instruction &,
                                                                uint32_t instruction_operand) const;
    void format_operand(const Instruction &, FormatterOutput &, uint32_t operand);
    void format_operand_separator(const Instruction &, FormatterOutput &);
    void format_all_operands(const Instruction &, FormatterOutput &);
    [[nodiscard]] std::string format_i8(int8_t v) const {
        return format_integer(v < 0 ? 0 - uint64_t(v) : uint64_t(v), 8, v < 0, nullptr);
    }
    [[nodiscard]] std::string format_i8_options(int8_t v, const NumberFormattingOptions &o) const {
        return format_integer(v < 0 ? 0 - uint64_t(v) : uint64_t(v), 8, v < 0, &o);
    }
    [[nodiscard]] std::string format_i16(int16_t v) const {
        return format_integer(v < 0 ? 0 - uint64_t(v) : uint64_t(v), 16, v < 0, nullptr);
    }
    [[nodiscard]] std::string format_i16_options(int16_t v, const NumberFormattingOptions &o) const {
        return format_integer(v < 0 ? 0 - uint64_t(v) : uint64_t(v), 16, v < 0, &o);
    }
    [[nodiscard]] std::string format_i32(int32_t v) const {
        return format_integer(v < 0 ? 0 - uint64_t(v) : uint64_t(v), 32, v < 0, nullptr);
    }
    [[nodiscard]] std::string format_i32_options(int32_t v, const NumberFormattingOptions &o) const {
        return format_integer(v < 0 ? 0 - uint64_t(v) : uint64_t(v), 32, v < 0, &o);
    }
    [[nodiscard]] std::string format_i64(int64_t v) const {
        return format_integer(v < 0 ? 0 - uint64_t(v) : uint64_t(v), 64, v < 0, nullptr);
    }
    [[nodiscard]] std::string format_i64_options(int64_t v, const NumberFormattingOptions &o) const {
        return format_integer(v < 0 ? 0 - uint64_t(v) : uint64_t(v), 64, v < 0, &o);
    }
    [[nodiscard]] std::string format_u8(uint8_t v) const { return format_integer(v, 8, false, nullptr); }
    [[nodiscard]] std::string format_u8_options(uint8_t v, const NumberFormattingOptions &o) const {
        return format_integer(v, 8, false, &o);
    }
    [[nodiscard]] std::string format_u16(uint16_t v) const { return format_integer(v, 16, false, nullptr); }
    [[nodiscard]] std::string format_u16_options(uint16_t v, const NumberFormattingOptions &o) const {
        return format_integer(v, 16, false, &o);
    }
    [[nodiscard]] std::string format_u32(uint32_t v) const { return format_integer(v, 32, false, nullptr); }
    [[nodiscard]] std::string format_u32_options(uint32_t v, const NumberFormattingOptions &o) const {
        return format_integer(v, 32, false, &o);
    }
    [[nodiscard]] std::string format_u64(uint64_t v) const { return format_integer(v, 64, false, nullptr); }
    [[nodiscard]] std::string format_u64_options(uint64_t v, const NumberFormattingOptions &o) const {
        return format_integer(v, 64, false, &o);
    }

  protected:
    explicit Formatter(internal::Dialect syntax, const FormatterOptions &options = {},
                       SymbolResolver *resolver = nullptr)
        : syntax_(syntax), options_(options), symbol_resolver_(resolver) {}
    internal::Dialect syntax_;
    FormatterOptions options_;
    SymbolResolver *symbol_resolver_;
    FormatterOptionsProvider *provider_ = nullptr;

  private:
    std::string format_integer(uint64_t magnitude, unsigned bits, bool negative,
                               const NumberFormattingOptions *) const;
};
} // namespace iced_x86
