// SPDX-License-Identifier: MIT
// Copyright (C) 2018-present iced project and contributors

#pragma once
#ifndef ICED_X86_FAST_FORMATTER_HPP
#define ICED_X86_FAST_FORMATTER_HPP

#include "instruction.hpp"
#include <stdexcept>
#include "fast_formatter_options.hpp"
#include "fast_string_output.hpp"
#include "symbol_resolver.hpp"
#include "code.hpp"
#include "code_size.hpp"
#include "register.hpp"
#include "op_kind.hpp"
#include "mnemonic.hpp"
#include "memory_size.hpp"
#include "rounding_control.hpp"
#include "internal/formatter_regs.hpp"
#include "internal/formatter_mnemonics.hpp"
#include "internal/formatter_memory_size.hpp"
#include <string>
#include <string_view>
#include <cstdint>
#include <optional>

namespace iced_x86 {

// Forward declaration
struct Instruction;

/// @brief Fast formatter with less formatting options and with a masm-like syntax.
///
/// Use it if formatting speed is more important than being able to re-assemble
/// formatted instructions.
///
/// This formatter is optimized for speed by:
/// - Using simpler code paths
/// - Pre-computed lookup tables
/// - Minimal virtual calls
/// - Direct string operations
///
/// Example:
/// @code
/// FastFormatter formatter;
/// FastStringOutput output;
/// formatter.format(instruction, output);
/// std::cout << output.view() << std::endl;
/// @endcode
class FastFormatter {
public:
  /// @brief Creates a new fast formatter with default options
  FastFormatter() = default;

  /// @brief Creates a new fast formatter with the specified options
  /// @param options Formatter options
  explicit FastFormatter( const FastFormatterOptions& options ) : options_( options ) {}

  /// @brief Creates a new fast formatter with a symbol resolver
  /// @param symbol_resolver Symbol resolver (can be nullptr)
  explicit FastFormatter( SymbolResolver* symbol_resolver )
      : symbol_resolver_( symbol_resolver ) {}

  /// @brief Creates a new fast formatter with options and symbol resolver
  /// @param options Formatter options
  /// @param symbol_resolver Symbol resolver (can be nullptr)
  FastFormatter( const FastFormatterOptions& options, SymbolResolver* symbol_resolver )
      : options_( options ), symbol_resolver_( symbol_resolver ) {}

  /// @brief Gets the formatter options (mutable)
  /// @return Formatter options
  FastFormatterOptions& options() noexcept { return options_; }

  /// @brief Gets the formatter options (const)
  /// @return Formatter options
  [[nodiscard]] const FastFormatterOptions& options() const noexcept { return options_; }

  /// @brief Gets the symbol resolver
  /// @return Symbol resolver or nullptr
  [[nodiscard]] SymbolResolver* symbol_resolver() const noexcept { return symbol_resolver_; }

  /// @brief Sets the symbol resolver
  /// @param resolver Symbol resolver (can be nullptr)
  void set_symbol_resolver( SymbolResolver* resolver ) noexcept { symbol_resolver_ = resolver; }

  /// @brief Formats the whole instruction: prefixes, mnemonic, operands
  /// @param instruction Instruction to format
  /// @param output Output buffer
  void format( const Instruction& instruction, FastStringOutput& output );

  /// @brief Formats the instruction and returns it as a string
  /// @param instruction Instruction to format
  /// @return Formatted instruction string
  [[nodiscard]] std::string format_to_string( const Instruction& instruction );

private:
  FastFormatterOptions options_;
  SymbolResolver* symbol_resolver_ = nullptr;
};

/// Derive from these defaults to customize SpecializedFormatter at compile time.
struct SpecializedFormatterTraitOptions {
    static constexpr bool ENABLE_SYMBOL_RESOLVER = false;
    static constexpr bool ENABLE_DB_DW_DD_DQ = false;
    static constexpr bool space_after_operand_separator(const FastFormatterOptions&) { return false; }
    static constexpr bool rip_relative_addresses(const FastFormatterOptions&) { return true; }
    static constexpr bool use_pseudo_ops(const FastFormatterOptions&) { return false; }
    static constexpr bool show_symbol_address(const FastFormatterOptions&) { return false; }
    static constexpr bool always_show_segment_register(const FastFormatterOptions&) { return false; }
    static constexpr bool always_show_memory_size(const FastFormatterOptions&) { return false; }
    static constexpr bool uppercase_hex(const FastFormatterOptions&) { return true; }
    static constexpr bool use_hex_prefix(const FastFormatterOptions&) { return true; }
};

template<class Traits = SpecializedFormatterTraitOptions>
class SpecializedFormatter {
public:
    explicit SpecializedFormatter(SymbolResolver* resolver = nullptr) : resolver_(resolver) {
        if (!Traits::ENABLE_SYMBOL_RESOLVER && resolver)
            throw std::invalid_argument("Symbol resolution is disabled by formatter traits");
    }
    FastFormatterOptions& options() noexcept { return options_; }
    const FastFormatterOptions& options() const noexcept { return options_; }
    void format(const Instruction& instruction, FastStringOutput& output) const {
        if constexpr (!Traits::ENABLE_DB_DW_DD_DQ) {
            const auto code = instruction.code();
            if (code >= Code::DECLARE_BYTE && code <= Code::DECLARE_QWORD) {
                constexpr std::string_view names[]{"db", "dw", "dd", "dq"};
                output.append(names[unsigned(code) - unsigned(Code::DECLARE_BYTE)]);
                return;
            }
        }
        FastFormatterOptions effective;
        effective.set_space_after_operand_separator(Traits::space_after_operand_separator(options_));
        effective.set_rip_relative_addresses(Traits::rip_relative_addresses(options_));
        effective.set_use_pseudo_ops(Traits::use_pseudo_ops(options_));
        effective.set_show_symbol_address(Traits::show_symbol_address(options_));
        effective.set_always_show_segment_register(Traits::always_show_segment_register(options_));
        effective.set_always_show_memory_size(Traits::always_show_memory_size(options_));
        effective.set_uppercase_hex(Traits::uppercase_hex(options_));
        effective.set_use_hex_prefix(Traits::use_hex_prefix(options_));
        FastFormatter(effective, resolver_).format(instruction, output);
    }
    [[nodiscard]] std::string format_to_string(const Instruction& instruction) const {
        FastStringOutput output;
        format(instruction, output);
        return output.str();
    }
private:
    FastFormatterOptions options_;
    SymbolResolver* resolver_;
};

} // namespace iced_x86

#endif // ICED_X86_FAST_FORMATTER_HPP
