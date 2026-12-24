// SPDX-License-Identifier: MIT
// Copyright (C) 2018-present iced project and contributors

#pragma once
#ifndef ICED_X86_CODE_ASSEMBLER_HPP
#define ICED_X86_CODE_ASSEMBLER_HPP

#include "instruction.hpp"
#include "instruction_create.hpp"
#include "block_encoder.hpp"
#include "code_label.hpp"
#include "asm_memory_operand.hpp"
#include "asm_registers.hpp"
#include "asm_register_constants.hpp"
#include "code.hpp"
#include "memory_size.hpp"
#include "rounding_control.hpp"

#include <cstdint>
#include <algorithm>
#include <bit>
#include <vector>
#include <span>
#include <string>
#include <expected>
#include <stdexcept>

namespace iced_x86 {

/// @brief Prefix flags for CodeAssembler
struct AsmPrefixFlags {
  static constexpr uint8_t NONE = 0;
  static constexpr uint8_t LOCK = 1u << 0;
  static constexpr uint8_t REPE = 1u << 1;
  static constexpr uint8_t REPNE = 1u << 2;
  static constexpr uint8_t NOTRACK = 1u << 3;
  static constexpr uint8_t PREFER_VEX = 1u << 4;
  static constexpr uint8_t PREFER_EVEX = 1u << 5;
};

/// @brief Options for CodeAssembler
struct AsmOptions {
  static constexpr uint8_t PREFER_VEX = 1u << 0;
  static constexpr uint8_t PREFER_SHORT_BRANCH = 1u << 1;
};

/// @brief Result from assembling instructions
struct CodeAssemblerResult {
  /// @brief The encoded bytes
  std::vector<uint8_t> code;
  /// @brief The base RIP/EIP
  uint64_t rip = 0;
  /// @brief New instruction offsets (if BlockEncoderOptions::RETURN_NEW_INSTRUCTION_OFFSETS was used)
  std::vector<uint32_t> new_instruction_offsets;
  /// @brief Relocation info (if BlockEncoderOptions::RETURN_RELOC_INFOS was used)
  std::vector<RelocInfo> reloc_infos;
  std::vector<ConstantOffsets> constant_offsets;

  [[nodiscard]] uint64_t label_ip(const CodeLabel& label) const {
    const auto index = label.instruction_index();
    if (label.is_empty() || index >= new_instruction_offsets.size() || new_instruction_offsets[index] == UINT32_MAX)
      throw std::invalid_argument("Label requires a valid instruction offset");
    return rip + new_instruction_offsets[index];
  }
};

/// @brief High-level assembler for creating x86/x64 machine code.
///
/// CodeAssembler provides a fluent API for building machine code, similar to
/// writing assembly language. It handles instruction encoding, label resolution,
/// and jump optimizations automatically.
///
/// @example Creating a simple function:
/// @code
/// CodeAssembler a(64);
/// a.push(rbp);
/// a.mov(rbp, rsp);
/// a.xor_(eax, eax);  // Note: xor_ because xor is a C++ keyword
/// auto loop = a.create_label();
/// a.set_label(loop);
/// a.inc(eax);
/// a.cmp(eax, 10);
/// a.jl(loop);
/// a.pop(rbp);
/// a.ret();
/// auto bytes = a.assemble(0x401000);
/// @endcode
class CodeAssembler {
public:
  /// @brief Creates a new CodeAssembler for the specified bitness
  /// @param bitness 16, 32, or 64
  /// @throws std::invalid_argument if bitness is invalid
  explicit CodeAssembler( uint32_t bitness )
    : bitness_( bitness )
    , options_( AsmOptions::PREFER_VEX | AsmOptions::PREFER_SHORT_BRANCH )
  {
    if ( bitness != 16 && bitness != 32 && bitness != 64 ) {
      throw std::invalid_argument( "Invalid bitness: must be 16, 32, or 64" );
    }
  }

  /// @brief Gets the bitness (16, 32, or 64)
  [[nodiscard]] uint32_t bitness() const noexcept { return bitness_; }

  /// @brief Gets all added instructions
  [[nodiscard]] const std::vector<Instruction>& instructions() const noexcept {
    return instructions_;
  }

  /// @brief Gets whether to prefer VEX encoding over EVEX when both are available
  [[nodiscard]] bool prefer_vex() const noexcept {
    return ( options_ & AsmOptions::PREFER_VEX ) != 0;
  }

  /// @brief Sets whether to prefer VEX encoding over EVEX when both are available
  void set_prefer_vex( bool value ) noexcept {
    if ( value ) {
      options_ |= AsmOptions::PREFER_VEX;
    } else {
      options_ &= ~AsmOptions::PREFER_VEX;
    }
  }

  /// @brief Gets whether to prefer short branch encoding
  [[nodiscard]] bool prefer_short_branch() const noexcept {
    return ( options_ & AsmOptions::PREFER_SHORT_BRANCH ) != 0;
  }

  /// @brief Sets whether to prefer short branch encoding
  void set_prefer_short_branch( bool value ) noexcept {
    if ( value ) {
      options_ |= AsmOptions::PREFER_SHORT_BRANCH;
    } else {
      options_ &= ~AsmOptions::PREFER_SHORT_BRANCH;
    }
  }

  /// @brief Resets the assembler, clearing all instructions and labels
  void reset() noexcept {
    instructions_.clear();
    current_label_id_ = 0;
    current_label_ = CodeLabel{};
    current_anon_label_ = CodeLabel{};
    next_anon_label_ = CodeLabel{};
    defined_anon_label_ = false;
    prefix_flags_ = AsmPrefixFlags::NONE;
  }

  /// @brief Creates a label that can be used as a jump target
  [[nodiscard]] CodeLabel create_label() noexcept {
    ++current_label_id_;
    return CodeLabel{ current_label_id_ };
  }

  /// @brief Sets the label's position to the next instruction
  /// @param label The label to set
  /// @throws std::invalid_argument if label is invalid or already set
  void set_label( CodeLabel& label ) {
    if ( label.is_empty() ) {
      throw std::invalid_argument( "Invalid label. Must be created via create_label()" );
    }
    if ( label.has_instruction_index() ) {
      throw std::invalid_argument( "Labels can't be re-used and can only be set once" );
    }
    if ( !current_label_.is_empty() ) {
      throw std::invalid_argument( "Only one label per instruction is allowed" );
    }
    label.set_instruction_index( instructions_.size() );
    current_label_ = label;
  }

  /// @brief Creates an anonymous label for the next instruction
  /// @throws std::runtime_error if an anonymous label was already defined for the next instruction
  void anonymous_label() {
    if ( defined_anon_label_ ) {
      throw std::runtime_error( "At most one anonymous label per instruction is allowed" );
    }
    current_anon_label_ = next_anon_label_.is_empty() ? create_label() : next_anon_label_;
    next_anon_label_ = CodeLabel{};
    defined_anon_label_ = true;
  }

  /// @brief Gets the backward anonymous label (most recently defined)
  /// @throws std::runtime_error if no anonymous label has been created yet
  [[nodiscard]] CodeLabel bwd() const {
    if ( current_anon_label_.is_empty() ) {
      throw std::runtime_error( "No anonymous label has been created yet" );
    }
    return current_anon_label_;
  }

  /// @brief Gets the forward anonymous label (will be defined later)
  [[nodiscard]] CodeLabel fwd() {
    if ( next_anon_label_.is_empty() ) {
      next_anon_label_ = create_label();
    }
    return next_anon_label_;
  }

  // ============================================================================
  // Prefix methods (return *this for chaining)
  // ============================================================================

  /// @brief Adds a LOCK prefix to the next instruction
  CodeAssembler& lock() noexcept {
    prefix_flags_ |= AsmPrefixFlags::LOCK;
    return *this;
  }

  /// @brief Adds a REP prefix to the next instruction
  CodeAssembler& rep() noexcept {
    prefix_flags_ |= AsmPrefixFlags::REPE;
    return *this;
  }

  /// @brief Adds a REPE/REPZ prefix to the next instruction
  CodeAssembler& repe() noexcept {
    prefix_flags_ |= AsmPrefixFlags::REPE;
    return *this;
  }

  /// @brief Adds a REPE/REPZ prefix to the next instruction
  CodeAssembler& repz() noexcept {
    return repe();
  }

  /// @brief Adds a REPNE/REPNZ prefix to the next instruction
  CodeAssembler& repne() noexcept {
    prefix_flags_ |= AsmPrefixFlags::REPNE;
    return *this;
  }

  /// @brief Adds a REPNE/REPNZ prefix to the next instruction
  CodeAssembler& repnz() noexcept {
    return repne();
  }

  /// @brief Adds an XACQUIRE prefix to the next instruction
  CodeAssembler& xacquire() noexcept {
    prefix_flags_ |= AsmPrefixFlags::REPNE;
    return *this;
  }

  /// @brief Adds an XRELEASE prefix to the next instruction
  CodeAssembler& xrelease() noexcept {
    prefix_flags_ |= AsmPrefixFlags::REPE;
    return *this;
  }

  /// @brief Adds a BND prefix to the next instruction
  CodeAssembler& bnd() noexcept {
    prefix_flags_ |= AsmPrefixFlags::REPNE;
    return *this;
  }

  /// @brief Adds a NOTRACK prefix to the next instruction
  CodeAssembler& notrack() noexcept {
    prefix_flags_ |= AsmPrefixFlags::NOTRACK;
    return *this;
  }

  /// @brief Prefer VEX encoding for the next instruction
  CodeAssembler& vex() noexcept {
    prefix_flags_ |= AsmPrefixFlags::PREFER_VEX;
    return *this;
  }

  /// @brief Prefer EVEX encoding for the next instruction
  CodeAssembler& evex() noexcept {
    prefix_flags_ |= AsmPrefixFlags::PREFER_EVEX;
    return *this;
  }

  // ============================================================================
  // Data declaration methods
  // ============================================================================

  /// @brief Adds raw bytes
  void db( std::span<const uint8_t> data ) {
    verify_no_prefixes( "db" );
    constexpr size_t MAX_DB_COUNT = 16;
    for ( size_t i = 0; i < data.size(); i += MAX_DB_COUNT ) {
      size_t count = std::min( MAX_DB_COUNT, data.size() - i );
      auto instr = InstructionFactory::with_declare_byte_span( data.subspan( i, count ) );
      add_instruction( instr );
    }
  }

  /// @brief Adds 16-bit words
  void dw( std::span<const uint16_t> data ) {
    verify_no_prefixes( "dw" );
    constexpr size_t MAX_DW_COUNT = 8;
    for ( size_t i = 0; i < data.size(); i += MAX_DW_COUNT ) {
      size_t count = std::min( MAX_DW_COUNT, data.size() - i );
      auto instr = InstructionFactory::with_declare_word_span( data.subspan( i, count ) );
      add_instruction( instr );
    }
  }

  /// @brief Adds 32-bit dwords
  void dd( std::span<const uint32_t> data ) {
    verify_no_prefixes( "dd" );
    constexpr size_t MAX_DD_COUNT = 4;
    for ( size_t i = 0; i < data.size(); i += MAX_DD_COUNT ) {
      size_t count = std::min( MAX_DD_COUNT, data.size() - i );
      auto instr = InstructionFactory::with_declare_dword_span( data.subspan( i, count ) );
      add_instruction( instr );
    }
  }

  /// @brief Adds 64-bit qwords
  void dq( std::span<const uint64_t> data ) {
    verify_no_prefixes( "dq" );
    constexpr size_t MAX_DQ_COUNT = 2;
    for ( size_t i = 0; i < data.size(); i += MAX_DQ_COUNT ) {
      size_t count = std::min( MAX_DQ_COUNT, data.size() - i );
      auto instr = InstructionFactory::with_declare_qword_span( data.subspan( i, count ) );
      add_instruction( instr );
    }
  }

  /// @brief Adds a single byte
  void db( uint8_t value ) {
    verify_no_prefixes( "db" );
    auto instr = InstructionFactory::with_declare_byte_1( value );
    add_instruction( instr );
  }

  /// @brief Adds a single 16-bit word
  void dw( uint16_t value ) {
    verify_no_prefixes( "dw" );
    auto instr = InstructionFactory::with_declare_word_1( value );
    add_instruction( instr );
  }

  /// @brief Adds a single 32-bit dword
  void dd( uint32_t value ) {
    verify_no_prefixes( "dd" );
    auto instr = InstructionFactory::with_declare_dword_1( value );
    add_instruction( instr );
  }

  /// @brief Adds a single 64-bit qword
  void dq( uint64_t value ) {
    verify_no_prefixes( "dq" );
    auto instr = InstructionFactory::with_declare_qword_1( value );
    add_instruction( instr );
  }

  // ============================================================================
  // Add instruction method
  // ============================================================================

  /// @brief Adds an instruction directly
  void add_instruction( Instruction instr ) {
    if ( !current_label_.is_empty() && defined_anon_label_ ) {
      throw std::runtime_error( "Cannot have both normal and anonymous label on same instruction" );
    }

    // Set label IP
    if ( !current_label_.is_empty() ) {
      instr.set_ip( current_label_.id() );
    } else if ( defined_anon_label_ ) {
      instr.set_ip( current_anon_label_.id() );
    }

    // Apply prefix flags
    if ( prefix_flags_ != AsmPrefixFlags::NONE ) {
      if ( prefix_flags_ & AsmPrefixFlags::LOCK ) {
        instr.set_has_lock_prefix( true );
      }
      if ( prefix_flags_ & AsmPrefixFlags::REPE ) {
        instr.set_has_rep_prefix( true );
      } else if ( prefix_flags_ & AsmPrefixFlags::REPNE ) {
        instr.set_has_repne_prefix( true );
      }
      if ( prefix_flags_ & AsmPrefixFlags::NOTRACK ) {
        instr.set_segment_prefix( Register::DS );
      }
    }

    instructions_.push_back( instr );

    // Reset per-instruction state
    current_label_ = CodeLabel{};
    defined_anon_label_ = false;
    prefix_flags_ = AsmPrefixFlags::NONE;
  }

  /// @brief Adds an instruction with operand flags
  void add_instruction_with_flags( Instruction& instr, uint32_t flags ) {
    if ( flags != AsmOperandFlags::NONE ) {
      if ( flags & AsmOperandFlags::BROADCAST ) {
        instr.set_is_broadcast( true );
      }
      if ( flags & AsmOperandFlags::ZEROING ) {
        instr.set_zeroing_masking( true );
      }
      if ( flags & AsmOperandFlags::SUPPRESS_ALL_EXCEPTIONS ) {
        instr.set_suppress_all_exceptions( true );
      }
      uint32_t mask_bits = ( flags & AsmOperandFlags::REGISTER_MASK ) >> 6;
      if ( mask_bits != 0 ) {
        instr.set_op_mask( static_cast<Register>( static_cast<uint32_t>( Register::K0 ) + mask_bits ) );
      }
      uint32_t rc_bits = ( flags & AsmOperandFlags::ROUNDING_CONTROL_MASK ) >> 3;
      if ( rc_bits != 0 ) {
        instr.set_rounding_control( static_cast<RoundingControl>( rc_bits ) );
      }
    }
    add_instruction( instr );
  }

  // ============================================================================
  // Assemble methods
  // ============================================================================

  /// @brief Assembles all instructions and returns the encoded bytes
  /// @param ip Base address for the code
  /// @return Encoded bytes
  /// @throws std::runtime_error if assembling fails
  [[nodiscard]] std::vector<uint8_t> assemble( uint64_t ip ) {
    return assemble_options( ip, BlockEncoderOptions::NONE ).code;
  }

  /// @brief Assembles all instructions with options
  /// @param ip Base address for the code
  /// @param options BlockEncoder options
  /// @return Assembly result with code and metadata
  /// @throws std::runtime_error if assembling fails
  [[nodiscard]] CodeAssemblerResult assemble_options( uint64_t ip, uint32_t options ) {
    // Validate state
    if ( prefix_flags_ != AsmPrefixFlags::NONE ) {
      throw std::runtime_error( "Unused prefix. Did you forget to add an instruction?" );
    }
    if ( !current_label_.is_empty() ) {
      throw std::runtime_error( "Unused label. Did you forget to add an instruction?" );
    }
    if ( defined_anon_label_ ) {
      throw std::runtime_error( "Unused anonymous label. Did you forget to add an instruction?" );
    }
    if ( !next_anon_label_.is_empty() ) {
      throw std::runtime_error( "Unused forward anonymous label. Did you forget to call anonymous_label()?" );
    }

    // Use BlockEncoder to encode
    auto encode_result = BlockEncoder::encode( bitness_, instructions_, ip, options );
    if ( !encode_result ) {
      throw std::runtime_error( encode_result.error() );
    }
    BlockEncoderResult result = std::move( encode_result.value() );

    CodeAssemblerResult asm_result;
    asm_result.code = std::move( result.code_buffer );
    asm_result.rip = result.rip;
    asm_result.new_instruction_offsets = std::move( result.new_instruction_offsets );
    asm_result.reloc_infos = std::move( result.reloc_infos );
    asm_result.constant_offsets = std::move(result.constant_offsets);
    return asm_result;
  }

  [[nodiscard]] std::vector<Instruction> take_instructions() {
    auto result = std::move(instructions_);
    reset();
    return result;
  }

  void call_far(uint16_t selector, uint32_t offset) {
    auto i = InstructionFactory::with_far_branch(bitness_ == 16 ? Code::CALL_PTR1616 : Code::CALL_PTR1632, selector, offset);
    add_instruction(i);
  }
  void jmp_far(uint16_t selector, uint32_t offset) {
    auto i = InstructionFactory::with_far_branch(bitness_ == 16 ? Code::JMP_PTR1616 : Code::JMP_PTR1632, selector, offset);
    add_instruction(i);
  }
  void xlatb() {
    auto base = bitness_ == 64 ? Register::RBX : bitness_ == 32 ? Register::EBX : Register::BX;
    auto i = InstructionFactory::with1(Code::XLAT_M8, MemoryOperand::with_base_index(base, Register::AL));
    add_instruction(i);
  }
  void nops_with_size(size_t size) {
    verify_no_prefixes("nops");
    static constexpr uint8_t common[10][9] = {
      {}, {0x90}, {0x66,0x90}, {0x0F,0x1F,0}, {0x0F,0x1F,0x40,0},
      {0x0F,0x1F,0x44}, {0x66,0x0F,0x1F,0x44}, {0x0F,0x1F,0x80},
      {0x0F,0x1F,0x84}, {0x66,0x0F,0x1F,0x84}
    };
    static constexpr uint8_t word[5][9] = {
      {0x0F,0x1F,0x80}, {0x66,0x0F,0x1F,0x80}, {0x67,0x66,0x0F,0x1F,0x44},
      {0x67,0x0F,0x1F,0x80}, {0x67,0x0F,0x1F,0x84}
    };
    while (size) {
      const auto n = std::min(size, size_t(9));
      db(std::span<const uint8_t>(bitness_ == 16 && n >= 5 ? word[n-5] : common[n], n));
      size -= n;
    }
  }

  void db_i(std::span<const int8_t> data) { declare_bits<uint8_t>(data); }
  void dw_i(std::span<const int16_t> data) { declare_bits<uint16_t>(data); }
  void dd_i(std::span<const int32_t> data) { declare_bits<uint32_t>(data); }
  void dd_f32(std::span<const float> data) { declare_bits<uint32_t>(data); }
  void dq_i(std::span<const int64_t> data) { declare_bits<uint64_t>(data); }
  void dq_f64(std::span<const double> data) { declare_bits<uint64_t>(data); }

#include "internal/assembler_methods.inc"

  void loop(CodeLabel label) { loop_(label); }
  void loop(uint64_t address) { loop_(address); }
  void movsd_string() { movsd(); }
  void cmpsd_string() { cmpsd(); }

private:
  template<typename U,typename T> void declare_bits(std::span<const T> data) {
    verify_no_prefixes("data");
    std::vector<U> values;
    values.reserve(data.size());
    for (auto value : data) values.push_back(std::bit_cast<U>(value));
    if constexpr (sizeof(U) == 1) db(values);
    if constexpr (sizeof(U) == 2) dw(values);
    if constexpr (sizeof(U) == 4) dd(values);
    if constexpr (sizeof(U) == 8) dq(values);
  }

  void verify_no_prefixes( const char* mnemonic ) {
    if ( prefix_flags_ != AsmPrefixFlags::NONE ) {
      throw std::runtime_error( std::string( mnemonic ) + ": No prefixes are allowed" );
    }
  }

  [[nodiscard]] bool instruction_prefer_vex() const noexcept {
    if ( ( prefix_flags_ & ( AsmPrefixFlags::PREFER_VEX | AsmPrefixFlags::PREFER_EVEX ) ) != 0 ) {
      return ( prefix_flags_ & AsmPrefixFlags::PREFER_VEX ) != 0;
    }
    return ( options_ & AsmOptions::PREFER_VEX ) != 0;
  }

  uint32_t bitness_;
  uint8_t options_;
  uint8_t prefix_flags_ = AsmPrefixFlags::NONE;
  uint64_t current_label_id_ = 0;
  CodeLabel current_label_;
  CodeLabel current_anon_label_;
  CodeLabel next_anon_label_;
  bool defined_anon_label_ = false;
  std::vector<Instruction> instructions_;
};

} // namespace iced_x86

#endif // ICED_X86_CODE_ASSEMBLER_HPP
