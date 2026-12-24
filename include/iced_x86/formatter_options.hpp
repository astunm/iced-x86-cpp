// SPDX-License-Identifier: MIT
// Copyright (C) 2018-present iced project and contributors

#pragma once
#ifndef ICED_X86_FORMATTER_OPTIONS_HPP
#define ICED_X86_FORMATTER_OPTIONS_HPP

#include <cstdint>
#include <string>
#include <string_view>

namespace iced_x86 {

enum class NumberBase : uint8_t { HEXADECIMAL, DECIMAL, OCTAL, BINARY };
enum class CC_b : uint8_t { B, C, NAE };
enum class CC_ae : uint8_t { AE, NB, NC };
enum class CC_e : uint8_t { E, Z };
enum class CC_ne : uint8_t { NE, NZ };
enum class CC_be : uint8_t { BE, NA };
enum class CC_a : uint8_t { A, NBE };
enum class CC_p : uint8_t { P, PE };
enum class CC_np : uint8_t { NP, PO };
enum class CC_l : uint8_t { L, NGE };
enum class CC_ge : uint8_t { GE, NL };
enum class CC_le : uint8_t { LE, NG };
enum class CC_g : uint8_t { G, NLE };
enum class MemorySizeOptions : uint8_t { DEFAULT, ALWAYS, MINIMAL, NEVER };

/// @brief Formatter options
class FormatterOptions {
public:
  FormatterOptions() = default;

  static FormatterOptions with_intel() { return {}; }
  static FormatterOptions with_masm() { return {}; }
  static FormatterOptions with_nasm() { return {}; }
  static FormatterOptions with_gas() {
    FormatterOptions options;
    options.set_hex_prefix("0x");
    options.set_hex_suffix("");
    options.set_octal_prefix("0");
    options.set_octal_suffix("");
    options.set_binary_prefix("0b");
    options.set_binary_suffix("");
    return options;
  }

  NumberBase number_base() const noexcept { return number_base_; }
  void set_number_base(NumberBase value) noexcept { number_base_ = value; }
  CC_b cc_b() const noexcept { return cc_b_; }
  void set_cc_b(CC_b value) noexcept { cc_b_ = value; }
  CC_ae cc_ae() const noexcept { return cc_ae_; }
  void set_cc_ae(CC_ae value) noexcept { cc_ae_ = value; }
  CC_e cc_e() const noexcept { return cc_e_; }
  void set_cc_e(CC_e value) noexcept { cc_e_ = value; }
  CC_ne cc_ne() const noexcept { return cc_ne_; }
  void set_cc_ne(CC_ne value) noexcept { cc_ne_ = value; }
  CC_be cc_be() const noexcept { return cc_be_; }
  void set_cc_be(CC_be value) noexcept { cc_be_ = value; }
  CC_a cc_a() const noexcept { return cc_a_; }
  void set_cc_a(CC_a value) noexcept { cc_a_ = value; }
  CC_p cc_p() const noexcept { return cc_p_; }
  void set_cc_p(CC_p value) noexcept { cc_p_ = value; }
  CC_np cc_np() const noexcept { return cc_np_; }
  void set_cc_np(CC_np value) noexcept { cc_np_ = value; }
  CC_l cc_l() const noexcept { return cc_l_; }
  void set_cc_l(CC_l value) noexcept { cc_l_ = value; }
  CC_ge cc_ge() const noexcept { return cc_ge_; }
  void set_cc_ge(CC_ge value) noexcept { cc_ge_ = value; }
  CC_le cc_le() const noexcept { return cc_le_; }
  void set_cc_le(CC_le value) noexcept { cc_le_ = value; }
  CC_g cc_g() const noexcept { return cc_g_; }
  void set_cc_g(CC_g value) noexcept { cc_g_ = value; }
  MemorySizeOptions memory_size_options() const noexcept { return memory_size_options_; }
  void set_memory_size_options(MemorySizeOptions value) noexcept { memory_size_options_ = value; }
  uint32_t first_operand_char_index() const noexcept { return first_operand_char_index_; }
  void set_first_operand_char_index(uint32_t value) noexcept { first_operand_char_index_ = value; }
  uint32_t tab_size() const noexcept { return tab_size_; }
  void set_tab_size(uint32_t value) noexcept { tab_size_ = value; }


  /// @brief Use uppercase hex digits
  /// @details Default: @c true
  bool uppercase_hex() const noexcept { return uppercase_hex_; }
  void set_uppercase_hex( bool value ) noexcept { uppercase_hex_ = value; }

  /// @brief Use uppercase prefixes (@c REP, @c LOCK, etc.)
  /// @details Default: @c false
  bool uppercase_prefixes() const noexcept { return uppercase_prefixes_; }
  void set_uppercase_prefixes( bool value ) noexcept { uppercase_prefixes_ = value; }

  /// @brief Use uppercase mnemonics (@c MOV, @c ADD, etc.)
  /// @details Default: @c false
  bool uppercase_mnemonics() const noexcept { return uppercase_mnemonics_; }
  void set_uppercase_mnemonics( bool value ) noexcept { uppercase_mnemonics_ = value; }

  /// @brief Use uppercase registers (@c EAX, @c RAX, etc.)
  /// @details Default: @c false
  bool uppercase_registers() const noexcept { return uppercase_registers_; }
  void set_uppercase_registers( bool value ) noexcept { uppercase_registers_ = value; }

  /// @brief Use uppercase keywords (@c BYTE PTR, @c DWORD PTR, etc.)
  /// @details Default: @c false
  bool uppercase_keywords() const noexcept { return uppercase_keywords_; }
  void set_uppercase_keywords( bool value ) noexcept { uppercase_keywords_ = value; }

  /// @brief Use uppercase decorators (@c {Z}, @c {SAE}, etc.)
  /// @details Default: @c false
  bool uppercase_decorators() const noexcept { return uppercase_decorators_; }
  void set_uppercase_decorators( bool value ) noexcept { uppercase_decorators_ = value; }

  /// @brief Use uppercase everything
  /// @details Default: @c false
  bool uppercase_all() const noexcept { return uppercase_all_; }
  void set_uppercase_all( bool value ) noexcept { uppercase_all_ = value; }

  /// @brief Digit separator or empty string to not use one
  /// @details Default: empty string
  std::string_view digit_separator() const noexcept { return digit_separator_; }
  void set_digit_separator( std::string_view value ) { digit_separator_ = value; }

  /// @brief Hex prefix or empty string
  /// @details Default: empty string
  std::string_view hex_prefix() const noexcept { return hex_prefix_; }
  void set_hex_prefix( std::string_view value ) { hex_prefix_ = value; }

  /// @brief Hex suffix or empty string
  /// @details Default: "h"
  std::string_view hex_suffix() const noexcept { return hex_suffix_; }
  void set_hex_suffix( std::string_view value ) { hex_suffix_ = value; }

  /// @brief Size of a digit group. 0 to not group digits.
  /// @details Default: 4
  uint8_t hex_digit_group_size() const noexcept { return hex_digit_group_size_; }
  void set_hex_digit_group_size( uint8_t value ) noexcept { hex_digit_group_size_ = value; }

  /// @brief Decimal prefix or empty string
  /// @details Default: empty string
  std::string_view decimal_prefix() const noexcept { return decimal_prefix_; }
  void set_decimal_prefix( std::string_view value ) { decimal_prefix_ = value; }

  /// @brief Decimal suffix or empty string
  /// @details Default: empty string
  std::string_view decimal_suffix() const noexcept { return decimal_suffix_; }
  void set_decimal_suffix( std::string_view value ) { decimal_suffix_ = value; }

  /// @brief Size of a digit group. 0 to not group digits.
  /// @details Default: 3
  uint8_t decimal_digit_group_size() const noexcept { return decimal_digit_group_size_; }
  void set_decimal_digit_group_size( uint8_t value ) noexcept { decimal_digit_group_size_ = value; }

  /// @brief Octal prefix or empty string
  /// @details Default: empty string
  std::string_view octal_prefix() const noexcept { return octal_prefix_; }
  void set_octal_prefix( std::string_view value ) { octal_prefix_ = value; }

  /// @brief Octal suffix or empty string
  /// @details Default: "o"
  std::string_view octal_suffix() const noexcept { return octal_suffix_; }
  void set_octal_suffix( std::string_view value ) { octal_suffix_ = value; }

  /// @brief Size of a digit group. 0 to not group digits.
  /// @details Default: 4
  uint8_t octal_digit_group_size() const noexcept { return octal_digit_group_size_; }
  void set_octal_digit_group_size( uint8_t value ) noexcept { octal_digit_group_size_ = value; }

  /// @brief Binary prefix or empty string
  /// @details Default: empty string
  std::string_view binary_prefix() const noexcept { return binary_prefix_; }
  void set_binary_prefix( std::string_view value ) { binary_prefix_ = value; }

  /// @brief Binary suffix or empty string
  /// @details Default: "b"
  std::string_view binary_suffix() const noexcept { return binary_suffix_; }
  void set_binary_suffix( std::string_view value ) { binary_suffix_ = value; }

  /// @brief Size of a digit group. 0 to not group digits.
  /// @details Default: 4
  uint8_t binary_digit_group_size() const noexcept { return binary_digit_group_size_; }
  void set_binary_digit_group_size( uint8_t value ) noexcept { binary_digit_group_size_ = value; }

  /// @brief Add leading zeros to displacements
  /// @details Default: @c false
  bool leading_zeros() const noexcept { return leading_zeros_; }
  void set_leading_zeros( bool value ) noexcept { leading_zeros_ = value; }

  /// @brief Small hex numbers in decimal (0-9)
  /// @details Default: @c true
  bool small_hex_numbers_in_decimal() const noexcept { return small_hex_numbers_in_decimal_; }
  void set_small_hex_numbers_in_decimal( bool value ) noexcept { small_hex_numbers_in_decimal_ = value; }

  /// @brief Add a leading zero to hex numbers if there's no prefix and the number starts with hex digits A-F
  /// @details Default: @c true
  bool add_leading_zero_to_hex_numbers() const noexcept { return add_leading_zero_to_hex_numbers_; }
  void set_add_leading_zero_to_hex_numbers( bool value ) noexcept { add_leading_zero_to_hex_numbers_ = value; }

  /// @brief Use @c st(0) instead of @c st for FPU instructions
  /// @details Default: @c false
  bool always_show_scale() const noexcept { return always_show_scale_; }
  void set_always_show_scale( bool value ) noexcept { always_show_scale_ = value; }

  /// @brief Always show the segment register prefix
  /// @details Default: @c false
  bool always_show_segment_register() const noexcept { return always_show_segment_register_; }
  void set_always_show_segment_register( bool value ) noexcept { always_show_segment_register_ = value; }

  /// @brief Show memory size (eg. @c dword ptr)
  /// Intel defaults to showing sizes only where required. An explicit setting overrides it.
  bool show_memory_size() const noexcept { return memory_size_options_ != MemorySizeOptions::NEVER; }
  void set_show_memory_size( bool value ) noexcept { memory_size_options_ = value ? MemorySizeOptions::ALWAYS : MemorySizeOptions::NEVER; }
  bool automatic_memory_size() const noexcept { return memory_size_options_ == MemorySizeOptions::DEFAULT; }

  /// @brief Add a space after the operand separator
  /// @details Default: @c false
  bool space_after_operand_separator() const noexcept { return space_after_operand_separator_; }
  void set_space_after_operand_separator( bool value ) noexcept { space_after_operand_separator_ = value; }

  /// @brief Add a space between the memory bracket and the expression
  /// @details Default: @c false
  bool space_after_memory_bracket() const noexcept { return space_after_memory_bracket_; }
  void set_space_after_memory_bracket( bool value ) noexcept { space_after_memory_bracket_ = value; }

  /// @brief Add a space between the memory bracket and the expression
  /// @details Default: @c false
  bool space_between_memory_add_operators() const noexcept { return space_between_memory_add_operators_; }
  void set_space_between_memory_add_operators( bool value ) noexcept { space_between_memory_add_operators_ = value; }

  /// @brief Use RIP-relative addresses
  /// @details Default: @c false
  bool rip_relative_addresses() const noexcept { return rip_relative_addresses_; }
  void set_rip_relative_addresses( bool value ) noexcept { rip_relative_addresses_ = value; }

  /// @brief Show branch size (eg. @c short, @c near ptr)
  /// @details Default: @c true
  bool show_branch_size() const noexcept { return show_branch_size_; }
  void set_show_branch_size( bool value ) noexcept { show_branch_size_ = value; }

  /// @brief Use pseudo instructions (eg. vcmpps instead of vcmpeqps)
  /// @details Default: @c true
  bool use_pseudo_ops() const noexcept { return use_pseudo_ops_; }
  void set_use_pseudo_ops( bool value ) noexcept { use_pseudo_ops_ = value; }

  /// @brief Show symbol addresses
  /// @details Default: @c false
  bool show_symbol_address() const noexcept { return show_symbol_address_; }
  void set_show_symbol_address( bool value ) noexcept { show_symbol_address_ = value; }

  bool gas_show_mnemonic_size_suffix() const noexcept { return gas_show_mnemonic_size_suffix_; }
  void set_gas_show_mnemonic_size_suffix(bool value) noexcept { gas_show_mnemonic_size_suffix_ = value; }
  bool gas_naked_registers() const noexcept { return gas_naked_registers_; }
  void set_gas_naked_registers(bool value) noexcept { gas_naked_registers_ = value; }
  bool gas_space_after_memory_operand_comma() const noexcept { return gas_space_after_memory_operand_comma_; }
  void set_gas_space_after_memory_operand_comma(bool value) noexcept { gas_space_after_memory_operand_comma_ = value; }
  bool show_useless_prefixes() const noexcept { return show_useless_prefixes_; }
  void set_show_useless_prefixes(bool value) noexcept { show_useless_prefixes_ = value; }
  bool show_zero_displacements() const noexcept { return show_zero_displacements_; }
  void set_show_zero_displacements(bool value) noexcept { show_zero_displacements_ = value; }
  bool scale_before_index() const noexcept { return scale_before_index_; }
  void set_scale_before_index(bool value) noexcept { scale_before_index_ = value; }
  bool space_between_memory_mul_operators() const noexcept { return space_between_memory_mul_operators_; }
  void set_space_between_memory_mul_operators(bool value) noexcept { space_between_memory_mul_operators_ = value; }
  bool signed_immediate_operands() const noexcept { return signed_immediate_operands_; }
  void set_signed_immediate_operands(bool value) noexcept { signed_immediate_operands_ = value; }
  bool signed_memory_displacements() const noexcept { return signed_memory_displacements_; }
  void set_signed_memory_displacements(bool value) noexcept { signed_memory_displacements_ = value; }
  bool branch_leading_zeros() const noexcept { return branch_leading_zeros_; }
  void set_branch_leading_zeros(bool value) noexcept { branch_leading_zeros_ = value; }
  bool displacement_leading_zeros() const noexcept { return displacement_leading_zeros_; }
  void set_displacement_leading_zeros(bool value) noexcept { displacement_leading_zeros_ = value; }
  bool prefer_st0() const noexcept { return prefer_st0_; }
  void set_prefer_st0(bool value) noexcept { prefer_st0_ = value; }
  bool masm_add_ds_prefix32() const noexcept { return masm_add_ds_prefix32_; }
  void set_masm_add_ds_prefix32(bool value) noexcept { masm_add_ds_prefix32_ = value; }
  bool masm_symbol_displ_in_brackets() const noexcept { return masm_symbol_displ_in_brackets_; }
  void set_masm_symbol_displ_in_brackets(bool value) noexcept { masm_symbol_displ_in_brackets_ = value; }
  bool masm_displ_in_brackets() const noexcept { return masm_displ_in_brackets_; }
  void set_masm_displ_in_brackets(bool value) noexcept { masm_displ_in_brackets_ = value; }
  bool nasm_show_sign_extended_immediate_size() const noexcept { return nasm_show_sign_extended_immediate_size_; }
  void set_nasm_show_sign_extended_immediate_size(bool value) noexcept { nasm_show_sign_extended_immediate_size_ = value; }

private:
  NumberBase number_base_ = NumberBase::HEXADECIMAL;
  CC_b cc_b_ = CC_b::B;
  CC_ae cc_ae_ = CC_ae::AE;
  CC_e cc_e_ = CC_e::E;
  CC_ne cc_ne_ = CC_ne::NE;
  CC_be cc_be_ = CC_be::BE;
  CC_a cc_a_ = CC_a::A;
  CC_p cc_p_ = CC_p::P;
  CC_np cc_np_ = CC_np::NP;
  CC_l cc_l_ = CC_l::L;
  CC_ge cc_ge_ = CC_ge::GE;
  CC_le cc_le_ = CC_le::LE;
  CC_g cc_g_ = CC_g::G;
  MemorySizeOptions memory_size_options_ = MemorySizeOptions::DEFAULT;
  uint32_t first_operand_char_index_ = 0;
  uint32_t tab_size_ = 0;
  bool gas_show_mnemonic_size_suffix_ = false;
  bool gas_naked_registers_ = false;
  bool gas_space_after_memory_operand_comma_ = false;
  bool show_useless_prefixes_ = false;
  bool show_zero_displacements_ = false;
  bool scale_before_index_ = false;
  bool space_between_memory_mul_operators_ = false;
  bool signed_immediate_operands_ = false;
  bool signed_memory_displacements_ = true;
  bool branch_leading_zeros_ = true;
  bool displacement_leading_zeros_ = false;
  bool prefer_st0_ = false;
  bool masm_add_ds_prefix32_ = true;
  bool masm_symbol_displ_in_brackets_ = true;
  bool masm_displ_in_brackets_ = true;
  bool nasm_show_sign_extended_immediate_size_ = false;
  bool uppercase_hex_ = true;
  bool uppercase_prefixes_ = false;
  bool uppercase_mnemonics_ = false;
  bool uppercase_registers_ = false;
  bool uppercase_keywords_ = false;
  bool uppercase_decorators_ = false;
  bool uppercase_all_ = false;
  bool leading_zeros_ = false;
  bool small_hex_numbers_in_decimal_ = true;
  bool add_leading_zero_to_hex_numbers_ = true;
  bool always_show_scale_ = false;
  bool always_show_segment_register_ = false;
  bool space_after_operand_separator_ = false;
  bool space_after_memory_bracket_ = false;
  bool space_between_memory_add_operators_ = false;
  bool rip_relative_addresses_ = false;
  bool show_branch_size_ = true;
  bool use_pseudo_ops_ = true;
  bool show_symbol_address_ = false;

  std::string digit_separator_;
  std::string hex_prefix_;
  std::string hex_suffix_ = "h";
  std::string decimal_prefix_;
  std::string decimal_suffix_;
  std::string octal_prefix_;
  std::string octal_suffix_ = "o";
  std::string binary_prefix_;
  std::string binary_suffix_ = "b";

  uint8_t hex_digit_group_size_ = 4;
  uint8_t decimal_digit_group_size_ = 3;
  uint8_t octal_digit_group_size_ = 4;
  uint8_t binary_digit_group_size_ = 4;
};

} // namespace iced_x86

#endif // ICED_X86_FORMATTER_OPTIONS_HPP
