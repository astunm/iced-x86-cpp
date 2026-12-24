// SPDX-License-Identifier: MIT
// Copyright (C) 2018-present iced project and contributors

#pragma once
#ifndef ICED_X86_ASM_REGISTERS_HPP
#define ICED_X86_ASM_REGISTERS_HPP

#include "register.hpp"
#include "asm_memory_operand.hpp"
#include <cstdint>
#include <type_traits>
#include "code_label.hpp"

namespace iced_x86 {

// ============================================================================
// AsmRegister8 - 8-bit general purpose registers (AL-R15L)
// ============================================================================

/// @brief An 8-bit assembler register (AL-R15L)
struct AsmRegister8 {
  Register value = Register::NONE;

  constexpr AsmRegister8() noexcept = default;
  explicit constexpr AsmRegister8( Register reg ) noexcept : value( reg ) {}

  /// @brief Implicit conversion to Register
  [[nodiscard]] constexpr operator Register() const noexcept { return value; }

  [[nodiscard]] constexpr bool operator==( const AsmRegister8& other ) const noexcept {
    return value == other.value;
  }
  [[nodiscard]] constexpr bool operator!=( const AsmRegister8& other ) const noexcept {
    return value != other.value;
  }
};

// ============================================================================
// AsmRegister16 - 16-bit general purpose registers (AX-R15W)
// ============================================================================

/// @brief A 16-bit assembler register (AX-R15W)
struct AsmRegister16 {
  Register value = Register::NONE;

  constexpr AsmRegister16() noexcept = default;
  explicit constexpr AsmRegister16( Register reg ) noexcept : value( reg ) {}

  /// @brief Implicit conversion to Register
  [[nodiscard]] constexpr operator Register() const noexcept { return value; }

  // Operator overloads for memory operand creation

  /// @brief reg + reg -> memory operand with base and index
  [[nodiscard]] constexpr AsmMemoryOperand operator+( const AsmRegister16& other ) const noexcept {
    return AsmMemoryOperand( AsmMemoryOperandSize::NONE, Register::NONE, value, other.value, 1, 0 );
  }

  /// @brief reg + displacement -> memory operand
  [[nodiscard]] constexpr AsmMemoryOperand operator+( int64_t displacement ) const noexcept {
    return AsmMemoryOperand( AsmMemoryOperandSize::NONE, Register::NONE, value, Register::NONE, 1, displacement );
  }

  /// @brief reg - displacement -> memory operand
  [[nodiscard]] constexpr AsmMemoryOperand operator-( int64_t displacement ) const noexcept {
    return AsmMemoryOperand( AsmMemoryOperandSize::NONE, Register::NONE, value, Register::NONE, 1, static_cast<int64_t>(0-uint64_t(displacement)) );
  }

  /// @brief reg * scale -> memory operand (index with scale)
  [[nodiscard]] constexpr AsmMemoryOperand operator*( int32_t scale ) const noexcept {
    return AsmMemoryOperand( AsmMemoryOperandSize::NONE, Register::NONE, Register::NONE, value, scale, 0 );
  }

  [[nodiscard]] constexpr bool operator==( const AsmRegister16& other ) const noexcept {
    return value == other.value;
  }
  [[nodiscard]] constexpr bool operator!=( const AsmRegister16& other ) const noexcept {
    return value != other.value;
  }
};

// ============================================================================
// AsmRegister32 - 32-bit general purpose registers (EAX-R15D)
// ============================================================================

/// @brief A 32-bit assembler register (EAX-R15D)
struct AsmRegister32 {
  Register value = Register::NONE;
  uint32_t flags = AsmOperandFlags::NONE;

  constexpr AsmRegister32() noexcept = default;
  explicit constexpr AsmRegister32( Register reg, uint32_t flags_ = AsmOperandFlags::NONE ) noexcept
    : value( reg ), flags( flags_ ) {}

  /// @brief Implicit conversion to Register
  [[nodiscard]] constexpr operator Register() const noexcept { return value; }

  // Operator overloads for memory operand creation

  /// @brief reg + reg -> memory operand with base and index
  [[nodiscard]] constexpr AsmMemoryOperand operator+( const AsmRegister32& other ) const noexcept {
    return AsmMemoryOperand( AsmMemoryOperandSize::NONE, Register::NONE, value, other.value, 1, 0 );
  }

  /// @brief reg + memory -> add base to existing memory operand
  [[nodiscard]] constexpr AsmMemoryOperand operator+( const AsmMemoryOperand& mem ) const noexcept {
    bool has_base = mem.base != Register::NONE;
    return AsmMemoryOperand( mem.size, mem.segment,
                             has_base ? mem.base : value,
                             has_base ? value : mem.index,
                             mem.scale, mem.displacement, mem.flags );
  }

  /// @brief reg + displacement -> memory operand
  [[nodiscard]] constexpr AsmMemoryOperand operator+( int64_t displacement ) const noexcept {
    return AsmMemoryOperand( AsmMemoryOperandSize::NONE, Register::NONE, value, Register::NONE, 1, displacement );
  }

  /// @brief reg - displacement -> memory operand
  [[nodiscard]] constexpr AsmMemoryOperand operator-( int64_t displacement ) const noexcept {
    return AsmMemoryOperand( AsmMemoryOperandSize::NONE, Register::NONE, value, Register::NONE, 1, static_cast<int64_t>(0-uint64_t(displacement)) );
  }

  /// @brief reg * scale -> memory operand (index with scale)
  [[nodiscard]] constexpr AsmMemoryOperand operator*( int32_t scale ) const noexcept {
    return AsmMemoryOperand( AsmMemoryOperandSize::NONE, Register::NONE, Register::NONE, value, scale, 0 );
  }

  // Mask register methods (for AVX-512)
  [[nodiscard]] constexpr AsmRegister32 k1() const noexcept {
    return AsmRegister32( value, ( flags & ~AsmOperandFlags::REGISTER_MASK ) | AsmOperandFlags::K1 );
  }
  [[nodiscard]] constexpr AsmRegister32 k2() const noexcept {
    return AsmRegister32( value, ( flags & ~AsmOperandFlags::REGISTER_MASK ) | AsmOperandFlags::K2 );
  }
  [[nodiscard]] constexpr AsmRegister32 k3() const noexcept {
    return AsmRegister32( value, ( flags & ~AsmOperandFlags::REGISTER_MASK ) | AsmOperandFlags::K3 );
  }
  [[nodiscard]] constexpr AsmRegister32 k4() const noexcept {
    return AsmRegister32( value, ( flags & ~AsmOperandFlags::REGISTER_MASK ) | AsmOperandFlags::K4 );
  }
  [[nodiscard]] constexpr AsmRegister32 k5() const noexcept {
    return AsmRegister32( value, ( flags & ~AsmOperandFlags::REGISTER_MASK ) | AsmOperandFlags::K5 );
  }
  [[nodiscard]] constexpr AsmRegister32 k6() const noexcept {
    return AsmRegister32( value, ( flags & ~AsmOperandFlags::REGISTER_MASK ) | AsmOperandFlags::K6 );
  }
  [[nodiscard]] constexpr AsmRegister32 k7() const noexcept {
    return AsmRegister32( value, ( flags & ~AsmOperandFlags::REGISTER_MASK ) | AsmOperandFlags::K7 );
  }

  [[nodiscard]] constexpr AsmRegister32 z() const noexcept {
    return AsmRegister32( value, flags | AsmOperandFlags::ZEROING );
  }
  [[nodiscard]] constexpr AsmRegister32 sae() const noexcept {
    return AsmRegister32( value, flags | AsmOperandFlags::SUPPRESS_ALL_EXCEPTIONS );
  }
  [[nodiscard]] constexpr AsmRegister32 rn_sae() const noexcept {
    return AsmRegister32( value, ( flags & ~AsmOperandFlags::ROUNDING_CONTROL_MASK ) | AsmOperandFlags::RN_SAE );
  }
  [[nodiscard]] constexpr AsmRegister32 rd_sae() const noexcept {
    return AsmRegister32( value, ( flags & ~AsmOperandFlags::ROUNDING_CONTROL_MASK ) | AsmOperandFlags::RD_SAE );
  }
  [[nodiscard]] constexpr AsmRegister32 ru_sae() const noexcept {
    return AsmRegister32( value, ( flags & ~AsmOperandFlags::ROUNDING_CONTROL_MASK ) | AsmOperandFlags::RU_SAE );
  }
  [[nodiscard]] constexpr AsmRegister32 rz_sae() const noexcept {
    return AsmRegister32( value, ( flags & ~AsmOperandFlags::ROUNDING_CONTROL_MASK ) | AsmOperandFlags::RZ_SAE );
  }

  [[nodiscard]] constexpr bool operator==( const AsmRegister32& other ) const noexcept {
    return value == other.value;
  }
  [[nodiscard]] constexpr bool operator!=( const AsmRegister32& other ) const noexcept {
    return value != other.value;
  }
};

// ============================================================================
// AsmRegister64 - 64-bit general purpose registers (RAX-R15)
// ============================================================================

/// @brief A 64-bit assembler register (RAX-R15)
struct AsmRegister64 {
  Register value = Register::NONE;
  uint32_t flags = AsmOperandFlags::NONE;

  constexpr AsmRegister64() noexcept = default;
  explicit constexpr AsmRegister64( Register reg, uint32_t flags_ = AsmOperandFlags::NONE ) noexcept
    : value( reg ), flags( flags_ ) {}

  /// @brief Implicit conversion to Register
  [[nodiscard]] constexpr operator Register() const noexcept { return value; }

  // Operator overloads for memory operand creation

  /// @brief reg + reg -> memory operand with base and index
  [[nodiscard]] constexpr AsmMemoryOperand operator+( const AsmRegister64& other ) const noexcept {
    return AsmMemoryOperand( AsmMemoryOperandSize::NONE, Register::NONE, value, other.value, 1, 0 );
  }

  /// @brief reg + memory -> add base to existing memory operand
  [[nodiscard]] constexpr AsmMemoryOperand operator+( const AsmMemoryOperand& mem ) const noexcept {
    bool has_base = mem.base != Register::NONE;
    return AsmMemoryOperand( mem.size, mem.segment,
                             has_base ? mem.base : value,
                             has_base ? value : mem.index,
                             mem.scale, mem.displacement, mem.flags );
  }

  /// @brief reg + displacement -> memory operand
  [[nodiscard]] constexpr AsmMemoryOperand operator+( int64_t displacement ) const noexcept {
    return AsmMemoryOperand( AsmMemoryOperandSize::NONE, Register::NONE, value, Register::NONE, 1, displacement );
  }

  /// @brief reg - displacement -> memory operand
  [[nodiscard]] constexpr AsmMemoryOperand operator-( int64_t displacement ) const noexcept {
    return AsmMemoryOperand( AsmMemoryOperandSize::NONE, Register::NONE, value, Register::NONE, 1, static_cast<int64_t>(0-uint64_t(displacement)) );
  }

  /// @brief reg * scale -> memory operand (index with scale)
  [[nodiscard]] constexpr AsmMemoryOperand operator*( int32_t scale ) const noexcept {
    return AsmMemoryOperand( AsmMemoryOperandSize::NONE, Register::NONE, Register::NONE, value, scale, 0 );
  }

  // Mask register methods (for AVX-512)
  [[nodiscard]] constexpr AsmRegister64 k1() const noexcept {
    return AsmRegister64( value, ( flags & ~AsmOperandFlags::REGISTER_MASK ) | AsmOperandFlags::K1 );
  }
  [[nodiscard]] constexpr AsmRegister64 k2() const noexcept {
    return AsmRegister64( value, ( flags & ~AsmOperandFlags::REGISTER_MASK ) | AsmOperandFlags::K2 );
  }
  [[nodiscard]] constexpr AsmRegister64 k3() const noexcept {
    return AsmRegister64( value, ( flags & ~AsmOperandFlags::REGISTER_MASK ) | AsmOperandFlags::K3 );
  }
  [[nodiscard]] constexpr AsmRegister64 k4() const noexcept {
    return AsmRegister64( value, ( flags & ~AsmOperandFlags::REGISTER_MASK ) | AsmOperandFlags::K4 );
  }
  [[nodiscard]] constexpr AsmRegister64 k5() const noexcept {
    return AsmRegister64( value, ( flags & ~AsmOperandFlags::REGISTER_MASK ) | AsmOperandFlags::K5 );
  }
  [[nodiscard]] constexpr AsmRegister64 k6() const noexcept {
    return AsmRegister64( value, ( flags & ~AsmOperandFlags::REGISTER_MASK ) | AsmOperandFlags::K6 );
  }
  [[nodiscard]] constexpr AsmRegister64 k7() const noexcept {
    return AsmRegister64( value, ( flags & ~AsmOperandFlags::REGISTER_MASK ) | AsmOperandFlags::K7 );
  }

  [[nodiscard]] constexpr AsmRegister64 z() const noexcept {
    return AsmRegister64( value, flags | AsmOperandFlags::ZEROING );
  }
  [[nodiscard]] constexpr AsmRegister64 sae() const noexcept {
    return AsmRegister64( value, flags | AsmOperandFlags::SUPPRESS_ALL_EXCEPTIONS );
  }
  [[nodiscard]] constexpr AsmRegister64 rn_sae() const noexcept {
    return AsmRegister64( value, ( flags & ~AsmOperandFlags::ROUNDING_CONTROL_MASK ) | AsmOperandFlags::RN_SAE );
  }
  [[nodiscard]] constexpr AsmRegister64 rd_sae() const noexcept {
    return AsmRegister64( value, ( flags & ~AsmOperandFlags::ROUNDING_CONTROL_MASK ) | AsmOperandFlags::RD_SAE );
  }
  [[nodiscard]] constexpr AsmRegister64 ru_sae() const noexcept {
    return AsmRegister64( value, ( flags & ~AsmOperandFlags::ROUNDING_CONTROL_MASK ) | AsmOperandFlags::RU_SAE );
  }
  [[nodiscard]] constexpr AsmRegister64 rz_sae() const noexcept {
    return AsmRegister64( value, ( flags & ~AsmOperandFlags::ROUNDING_CONTROL_MASK ) | AsmOperandFlags::RZ_SAE );
  }

  [[nodiscard]] constexpr bool operator==( const AsmRegister64& other ) const noexcept {
    return value == other.value;
  }
  [[nodiscard]] constexpr bool operator!=( const AsmRegister64& other ) const noexcept {
    return value != other.value;
  }
};

// ============================================================================
// AsmRegisterXmm - XMM registers (XMM0-XMM31)
// ============================================================================

/// @brief An XMM assembler register (XMM0-XMM31)
struct AsmRegisterXmm {
  Register value = Register::NONE;
  uint32_t flags = AsmOperandFlags::NONE;

  constexpr AsmRegisterXmm() noexcept = default;
  explicit constexpr AsmRegisterXmm( Register reg, uint32_t flags_ = AsmOperandFlags::NONE ) noexcept
    : value( reg ), flags( flags_ ) {}

  /// @brief Implicit conversion to Register
  [[nodiscard]] constexpr operator Register() const noexcept { return value; }

  // VSIB addressing support
  [[nodiscard]] constexpr AsmMemoryOperand operator*( int32_t scale ) const noexcept {
    return AsmMemoryOperand( AsmMemoryOperandSize::NONE, Register::NONE, Register::NONE, value, scale, 0 );
  }

  // Mask and zeroing methods
  [[nodiscard]] constexpr AsmRegisterXmm k1() const noexcept {
    return AsmRegisterXmm( value, ( flags & ~AsmOperandFlags::REGISTER_MASK ) | AsmOperandFlags::K1 );
  }
  [[nodiscard]] constexpr AsmRegisterXmm k2() const noexcept {
    return AsmRegisterXmm( value, ( flags & ~AsmOperandFlags::REGISTER_MASK ) | AsmOperandFlags::K2 );
  }
  [[nodiscard]] constexpr AsmRegisterXmm k3() const noexcept {
    return AsmRegisterXmm( value, ( flags & ~AsmOperandFlags::REGISTER_MASK ) | AsmOperandFlags::K3 );
  }
  [[nodiscard]] constexpr AsmRegisterXmm k4() const noexcept {
    return AsmRegisterXmm( value, ( flags & ~AsmOperandFlags::REGISTER_MASK ) | AsmOperandFlags::K4 );
  }
  [[nodiscard]] constexpr AsmRegisterXmm k5() const noexcept {
    return AsmRegisterXmm( value, ( flags & ~AsmOperandFlags::REGISTER_MASK ) | AsmOperandFlags::K5 );
  }
  [[nodiscard]] constexpr AsmRegisterXmm k6() const noexcept {
    return AsmRegisterXmm( value, ( flags & ~AsmOperandFlags::REGISTER_MASK ) | AsmOperandFlags::K6 );
  }
  [[nodiscard]] constexpr AsmRegisterXmm k7() const noexcept {
    return AsmRegisterXmm( value, ( flags & ~AsmOperandFlags::REGISTER_MASK ) | AsmOperandFlags::K7 );
  }
  [[nodiscard]] constexpr AsmRegisterXmm z() const noexcept {
    return AsmRegisterXmm( value, flags | AsmOperandFlags::ZEROING );
  }
  [[nodiscard]] constexpr AsmRegisterXmm sae() const noexcept {
    return AsmRegisterXmm( value, flags | AsmOperandFlags::SUPPRESS_ALL_EXCEPTIONS );
  }
  [[nodiscard]] constexpr AsmRegisterXmm rn_sae() const noexcept {
    return AsmRegisterXmm( value, ( flags & ~AsmOperandFlags::ROUNDING_CONTROL_MASK ) | AsmOperandFlags::RN_SAE );
  }
  [[nodiscard]] constexpr AsmRegisterXmm rd_sae() const noexcept {
    return AsmRegisterXmm( value, ( flags & ~AsmOperandFlags::ROUNDING_CONTROL_MASK ) | AsmOperandFlags::RD_SAE );
  }
  [[nodiscard]] constexpr AsmRegisterXmm ru_sae() const noexcept {
    return AsmRegisterXmm( value, ( flags & ~AsmOperandFlags::ROUNDING_CONTROL_MASK ) | AsmOperandFlags::RU_SAE );
  }
  [[nodiscard]] constexpr AsmRegisterXmm rz_sae() const noexcept {
    return AsmRegisterXmm( value, ( flags & ~AsmOperandFlags::ROUNDING_CONTROL_MASK ) | AsmOperandFlags::RZ_SAE );
  }

  [[nodiscard]] constexpr bool operator==( const AsmRegisterXmm& other ) const noexcept {
    return value == other.value;
  }
  [[nodiscard]] constexpr bool operator!=( const AsmRegisterXmm& other ) const noexcept {
    return value != other.value;
  }
};

// ============================================================================
// AsmRegisterYmm - YMM registers (YMM0-YMM31)
// ============================================================================

/// @brief A YMM assembler register (YMM0-YMM31)
struct AsmRegisterYmm {
  Register value = Register::NONE;
  uint32_t flags = AsmOperandFlags::NONE;

  constexpr AsmRegisterYmm() noexcept = default;
  explicit constexpr AsmRegisterYmm( Register reg, uint32_t flags_ = AsmOperandFlags::NONE ) noexcept
    : value( reg ), flags( flags_ ) {}

  /// @brief Implicit conversion to Register
  [[nodiscard]] constexpr operator Register() const noexcept { return value; }

  // VSIB addressing support
  [[nodiscard]] constexpr AsmMemoryOperand operator*( int32_t scale ) const noexcept {
    return AsmMemoryOperand( AsmMemoryOperandSize::NONE, Register::NONE, Register::NONE, value, scale, 0 );
  }

  // Mask and zeroing methods
  [[nodiscard]] constexpr AsmRegisterYmm k1() const noexcept {
    return AsmRegisterYmm( value, ( flags & ~AsmOperandFlags::REGISTER_MASK ) | AsmOperandFlags::K1 );
  }
  [[nodiscard]] constexpr AsmRegisterYmm k2() const noexcept {
    return AsmRegisterYmm( value, ( flags & ~AsmOperandFlags::REGISTER_MASK ) | AsmOperandFlags::K2 );
  }
  [[nodiscard]] constexpr AsmRegisterYmm k3() const noexcept {
    return AsmRegisterYmm( value, ( flags & ~AsmOperandFlags::REGISTER_MASK ) | AsmOperandFlags::K3 );
  }
  [[nodiscard]] constexpr AsmRegisterYmm k4() const noexcept {
    return AsmRegisterYmm( value, ( flags & ~AsmOperandFlags::REGISTER_MASK ) | AsmOperandFlags::K4 );
  }
  [[nodiscard]] constexpr AsmRegisterYmm k5() const noexcept {
    return AsmRegisterYmm( value, ( flags & ~AsmOperandFlags::REGISTER_MASK ) | AsmOperandFlags::K5 );
  }
  [[nodiscard]] constexpr AsmRegisterYmm k6() const noexcept {
    return AsmRegisterYmm( value, ( flags & ~AsmOperandFlags::REGISTER_MASK ) | AsmOperandFlags::K6 );
  }
  [[nodiscard]] constexpr AsmRegisterYmm k7() const noexcept {
    return AsmRegisterYmm( value, ( flags & ~AsmOperandFlags::REGISTER_MASK ) | AsmOperandFlags::K7 );
  }
  [[nodiscard]] constexpr AsmRegisterYmm z() const noexcept {
    return AsmRegisterYmm( value, flags | AsmOperandFlags::ZEROING );
  }
  [[nodiscard]] constexpr AsmRegisterYmm sae() const noexcept {
    return AsmRegisterYmm( value, flags | AsmOperandFlags::SUPPRESS_ALL_EXCEPTIONS );
  }
  [[nodiscard]] constexpr AsmRegisterYmm rn_sae() const noexcept {
    return AsmRegisterYmm( value, ( flags & ~AsmOperandFlags::ROUNDING_CONTROL_MASK ) | AsmOperandFlags::RN_SAE );
  }
  [[nodiscard]] constexpr AsmRegisterYmm rd_sae() const noexcept {
    return AsmRegisterYmm( value, ( flags & ~AsmOperandFlags::ROUNDING_CONTROL_MASK ) | AsmOperandFlags::RD_SAE );
  }
  [[nodiscard]] constexpr AsmRegisterYmm ru_sae() const noexcept {
    return AsmRegisterYmm( value, ( flags & ~AsmOperandFlags::ROUNDING_CONTROL_MASK ) | AsmOperandFlags::RU_SAE );
  }
  [[nodiscard]] constexpr AsmRegisterYmm rz_sae() const noexcept {
    return AsmRegisterYmm( value, ( flags & ~AsmOperandFlags::ROUNDING_CONTROL_MASK ) | AsmOperandFlags::RZ_SAE );
  }

  [[nodiscard]] constexpr bool operator==( const AsmRegisterYmm& other ) const noexcept {
    return value == other.value;
  }
  [[nodiscard]] constexpr bool operator!=( const AsmRegisterYmm& other ) const noexcept {
    return value != other.value;
  }
};

// ============================================================================
// AsmRegisterZmm - ZMM registers (ZMM0-ZMM31)
// ============================================================================

/// @brief A ZMM assembler register (ZMM0-ZMM31)
struct AsmRegisterZmm {
  Register value = Register::NONE;
  uint32_t flags = AsmOperandFlags::NONE;

  constexpr AsmRegisterZmm() noexcept = default;
  explicit constexpr AsmRegisterZmm( Register reg, uint32_t flags_ = AsmOperandFlags::NONE ) noexcept
    : value( reg ), flags( flags_ ) {}

  /// @brief Implicit conversion to Register
  [[nodiscard]] constexpr operator Register() const noexcept { return value; }

  // VSIB addressing support
  [[nodiscard]] constexpr AsmMemoryOperand operator*( int32_t scale ) const noexcept {
    return AsmMemoryOperand( AsmMemoryOperandSize::NONE, Register::NONE, Register::NONE, value, scale, 0 );
  }

  // Mask and zeroing methods
  [[nodiscard]] constexpr AsmRegisterZmm k1() const noexcept {
    return AsmRegisterZmm( value, ( flags & ~AsmOperandFlags::REGISTER_MASK ) | AsmOperandFlags::K1 );
  }
  [[nodiscard]] constexpr AsmRegisterZmm k2() const noexcept {
    return AsmRegisterZmm( value, ( flags & ~AsmOperandFlags::REGISTER_MASK ) | AsmOperandFlags::K2 );
  }
  [[nodiscard]] constexpr AsmRegisterZmm k3() const noexcept {
    return AsmRegisterZmm( value, ( flags & ~AsmOperandFlags::REGISTER_MASK ) | AsmOperandFlags::K3 );
  }
  [[nodiscard]] constexpr AsmRegisterZmm k4() const noexcept {
    return AsmRegisterZmm( value, ( flags & ~AsmOperandFlags::REGISTER_MASK ) | AsmOperandFlags::K4 );
  }
  [[nodiscard]] constexpr AsmRegisterZmm k5() const noexcept {
    return AsmRegisterZmm( value, ( flags & ~AsmOperandFlags::REGISTER_MASK ) | AsmOperandFlags::K5 );
  }
  [[nodiscard]] constexpr AsmRegisterZmm k6() const noexcept {
    return AsmRegisterZmm( value, ( flags & ~AsmOperandFlags::REGISTER_MASK ) | AsmOperandFlags::K6 );
  }
  [[nodiscard]] constexpr AsmRegisterZmm k7() const noexcept {
    return AsmRegisterZmm( value, ( flags & ~AsmOperandFlags::REGISTER_MASK ) | AsmOperandFlags::K7 );
  }
  [[nodiscard]] constexpr AsmRegisterZmm z() const noexcept {
    return AsmRegisterZmm( value, flags | AsmOperandFlags::ZEROING );
  }
  [[nodiscard]] constexpr AsmRegisterZmm sae() const noexcept {
    return AsmRegisterZmm( value, flags | AsmOperandFlags::SUPPRESS_ALL_EXCEPTIONS );
  }
  [[nodiscard]] constexpr AsmRegisterZmm rn_sae() const noexcept {
    return AsmRegisterZmm( value, ( flags & ~AsmOperandFlags::ROUNDING_CONTROL_MASK ) | AsmOperandFlags::RN_SAE );
  }
  [[nodiscard]] constexpr AsmRegisterZmm rd_sae() const noexcept {
    return AsmRegisterZmm( value, ( flags & ~AsmOperandFlags::ROUNDING_CONTROL_MASK ) | AsmOperandFlags::RD_SAE );
  }
  [[nodiscard]] constexpr AsmRegisterZmm ru_sae() const noexcept {
    return AsmRegisterZmm( value, ( flags & ~AsmOperandFlags::ROUNDING_CONTROL_MASK ) | AsmOperandFlags::RU_SAE );
  }
  [[nodiscard]] constexpr AsmRegisterZmm rz_sae() const noexcept {
    return AsmRegisterZmm( value, ( flags & ~AsmOperandFlags::ROUNDING_CONTROL_MASK ) | AsmOperandFlags::RZ_SAE );
  }

  [[nodiscard]] constexpr bool operator==( const AsmRegisterZmm& other ) const noexcept {
    return value == other.value;
  }
  [[nodiscard]] constexpr bool operator!=( const AsmRegisterZmm& other ) const noexcept {
    return value != other.value;
  }
};

// ============================================================================
// AsmRegisterK - Opmask registers (K0-K7)
// ============================================================================

/// @brief An opmask assembler register (K0-K7)
struct AsmRegisterK {
  uint32_t flags = AsmOperandFlags::NONE;
  Register value = Register::NONE;

  constexpr AsmRegisterK k1() const noexcept { auto r = *this; r.flags = AsmOperandFlags::K1; return r; }
  constexpr AsmRegisterK k2() const noexcept { auto r = *this; r.flags = AsmOperandFlags::K2; return r; }
  constexpr AsmRegisterK k3() const noexcept { auto r = *this; r.flags = AsmOperandFlags::K3; return r; }
  constexpr AsmRegisterK k4() const noexcept { auto r = *this; r.flags = AsmOperandFlags::K4; return r; }
  constexpr AsmRegisterK k5() const noexcept { auto r = *this; r.flags = AsmOperandFlags::K5; return r; }
  constexpr AsmRegisterK k6() const noexcept { auto r = *this; r.flags = AsmOperandFlags::K6; return r; }
  constexpr AsmRegisterK k7() const noexcept { auto r = *this; r.flags = AsmOperandFlags::K7; return r; }
  constexpr AsmRegisterK() noexcept = default;
  explicit constexpr AsmRegisterK( Register reg ) noexcept : value( reg ) {}

  /// @brief Implicit conversion to Register
  [[nodiscard]] constexpr operator Register() const noexcept { return value; }

  [[nodiscard]] constexpr bool operator==( const AsmRegisterK& other ) const noexcept {
    return value == other.value;
  }
  [[nodiscard]] constexpr bool operator!=( const AsmRegisterK& other ) const noexcept {
    return value != other.value;
  }
};

// ============================================================================
// AsmRegisterSt - FPU registers (ST0-ST7)
// ============================================================================

/// @brief An FPU assembler register (ST0-ST7)
struct AsmRegisterSt {
  Register value = Register::NONE;

  constexpr AsmRegisterSt() noexcept = default;
  explicit constexpr AsmRegisterSt( Register reg ) noexcept : value( reg ) {}

  /// @brief Implicit conversion to Register
  [[nodiscard]] constexpr operator Register() const noexcept { return value; }

  [[nodiscard]] constexpr bool operator==( const AsmRegisterSt& other ) const noexcept {
    return value == other.value;
  }
  [[nodiscard]] constexpr bool operator!=( const AsmRegisterSt& other ) const noexcept {
    return value != other.value;
  }
};

// ============================================================================
// AsmRegisterMm - MMX registers (MM0-MM7)
// ============================================================================

/// @brief An MMX assembler register (MM0-MM7)
struct AsmRegisterMm {
  Register value = Register::NONE;

  constexpr AsmRegisterMm() noexcept = default;
  explicit constexpr AsmRegisterMm( Register reg ) noexcept : value( reg ) {}

  /// @brief Implicit conversion to Register
  [[nodiscard]] constexpr operator Register() const noexcept { return value; }

  [[nodiscard]] constexpr bool operator==( const AsmRegisterMm& other ) const noexcept {
    return value == other.value;
  }
  [[nodiscard]] constexpr bool operator!=( const AsmRegisterMm& other ) const noexcept {
    return value != other.value;
  }
};

// ============================================================================
// AsmRegisterSegment - Segment registers
// ============================================================================

/// @brief A segment assembler register (ES, CS, SS, DS, FS, GS)
struct AsmRegisterSegment {
  Register value = Register::NONE;

  constexpr AsmRegisterSegment() noexcept = default;
  explicit constexpr AsmRegisterSegment( Register reg ) noexcept : value( reg ) {}

  /// @brief Implicit conversion to Register
  [[nodiscard]] constexpr operator Register() const noexcept { return value; }

  [[nodiscard]] constexpr bool operator==( const AsmRegisterSegment& other ) const noexcept {
    return value == other.value;
  }
  [[nodiscard]] constexpr bool operator!=( const AsmRegisterSegment& other ) const noexcept {
    return value != other.value;
  }
};

// ============================================================================
// AsmRegisterCr - Control registers (CR0-CR15)
// ============================================================================

/// @brief A control assembler register (CR0-CR15)
struct AsmRegisterCr {
  Register value = Register::NONE;

  constexpr AsmRegisterCr() noexcept = default;
  explicit constexpr AsmRegisterCr( Register reg ) noexcept : value( reg ) {}

  /// @brief Implicit conversion to Register
  [[nodiscard]] constexpr operator Register() const noexcept { return value; }

  [[nodiscard]] constexpr bool operator==( const AsmRegisterCr& other ) const noexcept {
    return value == other.value;
  }
  [[nodiscard]] constexpr bool operator!=( const AsmRegisterCr& other ) const noexcept {
    return value != other.value;
  }
};

// ============================================================================
// AsmRegisterDr - Debug registers (DR0-DR15)
// ============================================================================

/// @brief A debug assembler register (DR0-DR15)
struct AsmRegisterDr {
  Register value = Register::NONE;

  constexpr AsmRegisterDr() noexcept = default;
  explicit constexpr AsmRegisterDr( Register reg ) noexcept : value( reg ) {}

  /// @brief Implicit conversion to Register
  [[nodiscard]] constexpr operator Register() const noexcept { return value; }

  [[nodiscard]] constexpr bool operator==( const AsmRegisterDr& other ) const noexcept {
    return value == other.value;
  }
  [[nodiscard]] constexpr bool operator!=( const AsmRegisterDr& other ) const noexcept {
    return value != other.value;
  }
};

// ============================================================================
// AsmRegisterBnd - Bound registers (BND0-BND3)
// ============================================================================

/// @brief A bound assembler register (BND0-BND3)
struct AsmRegisterBnd {
  Register value = Register::NONE;

  constexpr AsmRegisterBnd() noexcept = default;
  explicit constexpr AsmRegisterBnd( Register reg ) noexcept : value( reg ) {}

  /// @brief Implicit conversion to Register
  [[nodiscard]] constexpr operator Register() const noexcept { return value; }

  [[nodiscard]] constexpr bool operator==( const AsmRegisterBnd& other ) const noexcept {
    return value == other.value;
  }
  [[nodiscard]] constexpr bool operator!=( const AsmRegisterBnd& other ) const noexcept {
    return value != other.value;
  }
};

// ============================================================================
// Memory operand creation from typed registers with ptr functions
// ============================================================================

[[nodiscard]] inline constexpr AsmMemoryOperand ptr( AsmRegister16 reg ) noexcept {
  return AsmMemoryOperand( AsmMemoryOperandSize::NONE, Register::NONE, reg.value, Register::NONE, 1, 0 );
}
[[nodiscard]] inline constexpr AsmMemoryOperand ptr( AsmRegister32 reg ) noexcept {
  return AsmMemoryOperand( AsmMemoryOperandSize::NONE, Register::NONE, reg.value, Register::NONE, 1, 0 );
}
[[nodiscard]] inline constexpr AsmMemoryOperand ptr( AsmRegister64 reg ) noexcept {
  return AsmMemoryOperand( AsmMemoryOperandSize::NONE, Register::NONE, reg.value, Register::NONE, 1, 0 );
}

[[nodiscard]] inline constexpr AsmMemoryOperand byte_ptr( AsmRegister16 reg ) noexcept {
  return AsmMemoryOperand( AsmMemoryOperandSize::BYTE, Register::NONE, reg.value, Register::NONE, 1, 0 );
}
[[nodiscard]] inline constexpr AsmMemoryOperand byte_ptr( AsmRegister32 reg ) noexcept {
  return AsmMemoryOperand( AsmMemoryOperandSize::BYTE, Register::NONE, reg.value, Register::NONE, 1, 0 );
}
[[nodiscard]] inline constexpr AsmMemoryOperand byte_ptr( AsmRegister64 reg ) noexcept {
  return AsmMemoryOperand( AsmMemoryOperandSize::BYTE, Register::NONE, reg.value, Register::NONE, 1, 0 );
}

[[nodiscard]] inline constexpr AsmMemoryOperand word_ptr( AsmRegister16 reg ) noexcept {
  return AsmMemoryOperand( AsmMemoryOperandSize::WORD, Register::NONE, reg.value, Register::NONE, 1, 0 );
}
[[nodiscard]] inline constexpr AsmMemoryOperand word_ptr( AsmRegister32 reg ) noexcept {
  return AsmMemoryOperand( AsmMemoryOperandSize::WORD, Register::NONE, reg.value, Register::NONE, 1, 0 );
}
[[nodiscard]] inline constexpr AsmMemoryOperand word_ptr( AsmRegister64 reg ) noexcept {
  return AsmMemoryOperand( AsmMemoryOperandSize::WORD, Register::NONE, reg.value, Register::NONE, 1, 0 );
}

[[nodiscard]] inline constexpr AsmMemoryOperand dword_ptr( AsmRegister16 reg ) noexcept {
  return AsmMemoryOperand( AsmMemoryOperandSize::DWORD, Register::NONE, reg.value, Register::NONE, 1, 0 );
}
[[nodiscard]] inline constexpr AsmMemoryOperand dword_ptr( AsmRegister32 reg ) noexcept {
  return AsmMemoryOperand( AsmMemoryOperandSize::DWORD, Register::NONE, reg.value, Register::NONE, 1, 0 );
}
[[nodiscard]] inline constexpr AsmMemoryOperand dword_ptr( AsmRegister64 reg ) noexcept {
  return AsmMemoryOperand( AsmMemoryOperandSize::DWORD, Register::NONE, reg.value, Register::NONE, 1, 0 );
}

[[nodiscard]] inline constexpr AsmMemoryOperand qword_ptr( AsmRegister16 reg ) noexcept {
  return AsmMemoryOperand( AsmMemoryOperandSize::QWORD, Register::NONE, reg.value, Register::NONE, 1, 0 );
}
[[nodiscard]] inline constexpr AsmMemoryOperand qword_ptr( AsmRegister32 reg ) noexcept {
  return AsmMemoryOperand( AsmMemoryOperandSize::QWORD, Register::NONE, reg.value, Register::NONE, 1, 0 );
}
[[nodiscard]] inline constexpr AsmMemoryOperand qword_ptr( AsmRegister64 reg ) noexcept {
  return AsmMemoryOperand( AsmMemoryOperandSize::QWORD, Register::NONE, reg.value, Register::NONE, 1, 0 );
}

[[nodiscard]] inline constexpr AsmMemoryOperand xmmword_ptr( AsmRegister32 reg ) noexcept {
  return AsmMemoryOperand( AsmMemoryOperandSize::XWORD, Register::NONE, reg.value, Register::NONE, 1, 0 );
}
[[nodiscard]] inline constexpr AsmMemoryOperand xmmword_ptr( AsmRegister64 reg ) noexcept {
  return AsmMemoryOperand( AsmMemoryOperandSize::XWORD, Register::NONE, reg.value, Register::NONE, 1, 0 );
}

[[nodiscard]] inline constexpr AsmMemoryOperand ymmword_ptr( AsmRegister32 reg ) noexcept {
  return AsmMemoryOperand( AsmMemoryOperandSize::YWORD, Register::NONE, reg.value, Register::NONE, 1, 0 );
}
[[nodiscard]] inline constexpr AsmMemoryOperand ymmword_ptr( AsmRegister64 reg ) noexcept {
  return AsmMemoryOperand( AsmMemoryOperandSize::YWORD, Register::NONE, reg.value, Register::NONE, 1, 0 );
}

[[nodiscard]] inline constexpr AsmMemoryOperand zmmword_ptr( AsmRegister32 reg ) noexcept {
  return AsmMemoryOperand( AsmMemoryOperandSize::ZWORD, Register::NONE, reg.value, Register::NONE, 1, 0 );
}
[[nodiscard]] inline constexpr AsmMemoryOperand zmmword_ptr( AsmRegister64 reg ) noexcept {
  return AsmMemoryOperand( AsmMemoryOperandSize::ZWORD, Register::NONE, reg.value, Register::NONE, 1, 0 );
}

// Broadcast ptr functions from registers
[[nodiscard]] inline constexpr AsmMemoryOperand dword_bcst( AsmRegister32 reg ) noexcept {
  return AsmMemoryOperand( AsmMemoryOperandSize::DWORD, Register::NONE, reg.value, Register::NONE, 1, 0, AsmOperandFlags::BROADCAST );
}
[[nodiscard]] inline constexpr AsmMemoryOperand dword_bcst( AsmRegister64 reg ) noexcept {
  return AsmMemoryOperand( AsmMemoryOperandSize::DWORD, Register::NONE, reg.value, Register::NONE, 1, 0, AsmOperandFlags::BROADCAST );
}
[[nodiscard]] inline constexpr AsmMemoryOperand qword_bcst( AsmRegister32 reg ) noexcept {
  return AsmMemoryOperand( AsmMemoryOperandSize::QWORD, Register::NONE, reg.value, Register::NONE, 1, 0, AsmOperandFlags::BROADCAST );
}
[[nodiscard]] inline constexpr AsmMemoryOperand qword_bcst( AsmRegister64 reg ) noexcept {
  return AsmMemoryOperand( AsmMemoryOperandSize::QWORD, Register::NONE, reg.value, Register::NONE, 1, 0, AsmOperandFlags::BROADCAST );
}

struct AsmRegisterTr {
  Register value = Register::NONE;
  constexpr operator Register() const noexcept { return value; }
  constexpr bool operator==(const AsmRegisterTr&) const noexcept = default;
};

struct AsmRegisterTmm {
  Register value = Register::NONE;
  constexpr operator Register() const noexcept { return value; }
  constexpr bool operator==(const AsmRegisterTmm&) const noexcept = default;
};

constexpr AsmMemoryOperand operator+(AsmRegister32 base, AsmRegisterXmm index) noexcept {
  return AsmMemoryOperand(AsmMemoryOperandSize::NONE, Register::NONE, base.value, index.value, 1, 0);
}
constexpr AsmMemoryOperand operator+(AsmRegister32 base, AsmRegisterYmm index) noexcept {
  return AsmMemoryOperand(AsmMemoryOperandSize::NONE, Register::NONE, base.value, index.value, 1, 0);
}
constexpr AsmMemoryOperand operator+(AsmRegister32 base, AsmRegisterZmm index) noexcept {
  return AsmMemoryOperand(AsmMemoryOperandSize::NONE, Register::NONE, base.value, index.value, 1, 0);
}
constexpr AsmMemoryOperand operator+(AsmRegister64 base, AsmRegisterXmm index) noexcept {
  return AsmMemoryOperand(AsmMemoryOperandSize::NONE, Register::NONE, base.value, index.value, 1, 0);
}
constexpr AsmMemoryOperand operator+(AsmRegister64 base, AsmRegisterYmm index) noexcept {
  return AsmMemoryOperand(AsmMemoryOperandSize::NONE, Register::NONE, base.value, index.value, 1, 0);
}
constexpr AsmMemoryOperand operator+(AsmRegister64 base, AsmRegisterZmm index) noexcept {
  return AsmMemoryOperand(AsmMemoryOperandSize::NONE, Register::NONE, base.value, index.value, 1, 0);
}
constexpr AsmMemoryOperand tbyte_ptr(AsmRegister16 reg) noexcept { return tbyte_ptr(ptr(reg)); }
constexpr AsmMemoryOperand tbyte_ptr(AsmRegister32 reg) noexcept { return tbyte_ptr(ptr(reg)); }
constexpr AsmMemoryOperand tbyte_ptr(AsmRegister64 reg) noexcept { return tbyte_ptr(ptr(reg)); }
constexpr AsmMemoryOperand fword_ptr(AsmRegister16 reg) noexcept { return fword_ptr(ptr(reg)); }
constexpr AsmMemoryOperand fword_ptr(AsmRegister32 reg) noexcept { return fword_ptr(ptr(reg)); }
constexpr AsmMemoryOperand fword_ptr(AsmRegister64 reg) noexcept { return fword_ptr(ptr(reg)); }
constexpr AsmMemoryOperand xmmword_ptr(AsmRegister16 reg) noexcept { return xmmword_ptr(ptr(reg)); }
constexpr AsmMemoryOperand ymmword_ptr(AsmRegister16 reg) noexcept { return ymmword_ptr(ptr(reg)); }
constexpr AsmMemoryOperand zmmword_ptr(AsmRegister16 reg) noexcept { return zmmword_ptr(ptr(reg)); }
constexpr AsmMemoryOperand dword_bcst(AsmRegister16 reg) noexcept { return dword_bcst(ptr(reg)); }
constexpr AsmMemoryOperand qword_bcst(AsmRegister16 reg) noexcept { return qword_bcst(ptr(reg)); }


// Preserve register roles for commuted address expressions.
template<class R>
concept AsmBaseRegister = std::is_same_v<R,AsmRegister16> || std::is_same_v<R,AsmRegister32> ||
                          std::is_same_v<R,AsmRegister64>;
template<class R>
concept AsmVectorIndex = std::is_same_v<R,AsmRegisterXmm> || std::is_same_v<R,AsmRegisterYmm> ||
                         std::is_same_v<R,AsmRegisterZmm>;

template<AsmVectorIndex R>
constexpr AsmMemoryOperand operator+(R index, int64_t d) noexcept { return (index*1)+d; }
template<AsmVectorIndex R>
constexpr AsmMemoryOperand operator-(R index, int64_t d) noexcept { return (index*1)-d; }
template<AsmVectorIndex R>
constexpr AsmMemoryOperand ptr(R index) noexcept { return index*1; }
template<AsmVectorIndex R, AsmBaseRegister B>
constexpr AsmMemoryOperand operator+(R index,B base) noexcept { return base+index; }
template<class R> requires (AsmBaseRegister<R> || AsmVectorIndex<R>)
constexpr AsmMemoryOperand operator*(int32_t scale,R reg) noexcept { return reg*scale; }
template<class R> requires (AsmBaseRegister<R> || AsmVectorIndex<R>)
constexpr AsmMemoryOperand operator+(int64_t d,R reg) noexcept { return reg+d; }
constexpr AsmMemoryOperand operator+(int64_t d,AsmMemoryOperand m) noexcept { return m+d; }
constexpr AsmMemoryOperand operator+(AsmMemoryOperand m,AsmMemoryOperand other) noexcept {
    if (m.base==Register::NONE) m.base=other.base;
    if (m.index==Register::NONE) {
        m.index=other.index;
        m.scale=other.scale;
    }
    return m+other.displacement;
}
template<AsmBaseRegister R>
constexpr AsmMemoryOperand operator+(AsmMemoryOperand m,R r) noexcept {
    if (m.base==Register::NONE) m.base=r.value;
    else m.index=r.value;
    return m;
}
constexpr AsmMemoryOperand operator+(AsmRegister16 r,AsmMemoryOperand m) noexcept {return m+r;}
template<AsmVectorIndex R>
constexpr AsmMemoryOperand operator+(AsmMemoryOperand m,R r) noexcept {m.index=r.value;return m;}
template<AsmVectorIndex R>
constexpr AsmMemoryOperand operator+(R r,AsmMemoryOperand m) noexcept {return m+r;}

constexpr AsmMemoryOperand ptr(CodeLabel label) noexcept {
    return AsmMemoryOperand(AsmMemoryOperandSize::NONE, Register::NONE, Register::RIP,
                            Register::NONE, 1, static_cast<int64_t>(label.id()));
}
constexpr AsmMemoryOperand byte_ptr(CodeLabel label) noexcept {return byte_ptr(ptr(label));}
template<AsmVectorIndex R> constexpr AsmMemoryOperand byte_ptr(R r) noexcept {return byte_ptr(ptr(r));}
constexpr AsmMemoryOperand word_ptr(CodeLabel label) noexcept {return word_ptr(ptr(label));}
template<AsmVectorIndex R> constexpr AsmMemoryOperand word_ptr(R r) noexcept {return word_ptr(ptr(r));}
constexpr AsmMemoryOperand dword_ptr(CodeLabel label) noexcept {return dword_ptr(ptr(label));}
template<AsmVectorIndex R> constexpr AsmMemoryOperand dword_ptr(R r) noexcept {return dword_ptr(ptr(r));}
constexpr AsmMemoryOperand qword_ptr(CodeLabel label) noexcept {return qword_ptr(ptr(label));}
template<AsmVectorIndex R> constexpr AsmMemoryOperand qword_ptr(R r) noexcept {return qword_ptr(ptr(r));}
constexpr AsmMemoryOperand tbyte_ptr(CodeLabel label) noexcept {return tbyte_ptr(ptr(label));}
template<AsmVectorIndex R> constexpr AsmMemoryOperand tbyte_ptr(R r) noexcept {return tbyte_ptr(ptr(r));}
constexpr AsmMemoryOperand fword_ptr(CodeLabel label) noexcept {return fword_ptr(ptr(label));}
template<AsmVectorIndex R> constexpr AsmMemoryOperand fword_ptr(R r) noexcept {return fword_ptr(ptr(r));}
constexpr AsmMemoryOperand xmmword_ptr(CodeLabel label) noexcept {return xmmword_ptr(ptr(label));}
template<AsmVectorIndex R> constexpr AsmMemoryOperand xmmword_ptr(R r) noexcept {return xmmword_ptr(ptr(r));}
constexpr AsmMemoryOperand ymmword_ptr(CodeLabel label) noexcept {return ymmword_ptr(ptr(label));}
template<AsmVectorIndex R> constexpr AsmMemoryOperand ymmword_ptr(R r) noexcept {return ymmword_ptr(ptr(r));}
constexpr AsmMemoryOperand zmmword_ptr(CodeLabel label) noexcept {return zmmword_ptr(ptr(label));}
template<AsmVectorIndex R> constexpr AsmMemoryOperand zmmword_ptr(R r) noexcept {return zmmword_ptr(ptr(r));}
constexpr AsmMemoryOperand dword_bcst(CodeLabel label) noexcept {return dword_bcst(ptr(label));}
template<AsmVectorIndex R> constexpr AsmMemoryOperand dword_bcst(R r) noexcept {return dword_bcst(ptr(r));}
constexpr AsmMemoryOperand qword_bcst(CodeLabel label) noexcept {return qword_bcst(ptr(label));}
template<AsmVectorIndex R> constexpr AsmMemoryOperand qword_bcst(R r) noexcept {return qword_bcst(ptr(r));}
template<class T> constexpr AsmMemoryOperand mmword_ptr(T v) noexcept {return qword_ptr(v);}
template<class T> constexpr AsmMemoryOperand oword_ptr(T v) noexcept {return xmmword_ptr(v);}
template<class T> constexpr AsmMemoryOperand bcst(T v) noexcept {
    auto m=ptr(v);
    m.flags|=AsmOperandFlags::BROADCAST;
    return m;
}
template<class T> constexpr AsmMemoryOperand word_bcst(T v) noexcept {return word_ptr(bcst(v));}

template<class T> constexpr AsmMemoryOperand tword_ptr(T value) noexcept { return tbyte_ptr(value); }

} // namespace iced_x86

#endif // ICED_X86_ASM_REGISTERS_HPP
