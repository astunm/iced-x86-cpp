// SPDX-License-Identifier: MIT
// Copyright (C) 2018-present iced project and contributors

#include "iced_x86/instruction_create.hpp"
#include "iced_x86/instruction.hpp"
#include "iced_x86/memory_operand.hpp"
#include "iced_x86/code.hpp"
#include "iced_x86/op_kind.hpp"
#include "iced_x86/register.hpp"
#include "iced_x86/rep_prefix_kind.hpp"

#include "iced_x86/op_code_info.hpp"
#include <cstring>
#include <stdexcept>
#include <type_traits>

namespace iced_x86 {

namespace {

// Helper to initialize a memory operand in an instruction
void init_memory_operand(Instruction& instruction, const MemoryOperand& memory) {
	instruction.set_memory_base(memory.base);
	instruction.set_memory_index(memory.index);
	instruction.set_memory_index_scale(memory.scale);
	instruction.set_memory_displacement64(static_cast<uint64_t>(memory.displacement));
	instruction.set_memory_displ_size(memory.displ_size);
	instruction.set_is_broadcast(memory.is_broadcast);
	instruction.set_segment_prefix(memory.segment_prefix);
}

// Use the encoder operand descriptors. Many unrelated instructions share an
// immediate width, and some encode a second immediate in a different field.
template<typename T>
void initialize_immediate(Instruction& instruction, uint32_t operand, T value) {
    using enum OpCodeOperandKind;
    const auto& info = OpCodeInfo::get(instruction.code());
    auto raw = static_cast<uint64_t>(value);
    auto check = [](bool valid) {
        if (!valid) throw std::out_of_range("Invalid immediate");
    };
    auto plain = [&](unsigned width) {
        auto max = (uint64_t(1) << width) - 1;
        if constexpr (std::is_signed_v<T>)
            check(value >= -(int64_t(1) << (width - 1)) && value <= int64_t(max));
        else check(raw <= max);
    };
    auto extended = [&](unsigned width, unsigned dest) {
        const auto half = uint64_t(1) << (width - 1);
        const auto max = UINT64_MAX >> (64 - dest);
        if constexpr (std::is_signed_v<T>) check(value >= -int64_t(half) && value < int64_t(half));
        else check(raw < half || (raw > max - half && raw <= max));
    };
    auto set = [&](OpKind kind) { instruction.set_op_kind(operand, kind); };
    switch (info.op_kind(operand)) {
    case IMM4_M2Z: case IMM8: case IMM8_CONST_1:
        plain(8);
        if (operand && (info.op_kind(operand-1) == IMM8 || info.op_kind(operand-1) == IMM16)) {
            set(OpKind::IMMEDIATE8_2ND);
            instruction.set_immediate8_2nd(uint8_t(raw));
        } else {
            set(OpKind::IMMEDIATE8);
            instruction.set_immediate8(uint8_t(raw));
        }
        return;
    case IMM8SEX16: extended(8,16); set(OpKind::IMMEDIATE8TO16); break;
    case IMM8SEX32: extended(8,32); set(OpKind::IMMEDIATE8TO32); break;
    case IMM8SEX64: extended(8,64); set(OpKind::IMMEDIATE8TO64); break;
    case IMM16:
        plain(16); set(OpKind::IMMEDIATE16); instruction.set_immediate16(uint16_t(raw)); return;
    case IMM32:
        plain(32); set(OpKind::IMMEDIATE32); instruction.set_immediate32(uint32_t(raw)); return;
    case IMM32SEX64:
        extended(32,64); set(OpKind::IMMEDIATE32TO64); instruction.set_immediate32(uint32_t(raw)); return;
    case IMM64:
        set(OpKind::IMMEDIATE64); instruction.set_immediate64(raw); return;
    default: throw std::invalid_argument("Expected an immediate operand");
    }
    instruction.set_immediate8(uint8_t(raw));
}

OpKind get_near_branch_op_kind(Code code) {
    using enum OpCodeOperandKind;
    switch (OpCodeInfo::get(code).op0_kind()) {
    case BR16_1: case BR16_2: case BRDISP_2: return OpKind::NEAR_BRANCH16;
    case BR32_1: case BR32_4: case BRDISP_4: return OpKind::NEAR_BRANCH32;
    case BR64_1: case BR64_4: return OpKind::NEAR_BRANCH64;
    default: throw std::invalid_argument("Expected a near branch");
    }
}

OpKind get_far_branch_op_kind(Code code) {
    switch (OpCodeInfo::get(code).op0_kind()) {
    case OpCodeOperandKind::FARBR2_2: return OpKind::FAR_BRANCH16;
    case OpCodeOperandKind::FARBR4_2: return OpKind::FAR_BRANCH32;
    default: throw std::invalid_argument("Expected a far branch");
    }
}

Instruction create_string_reg_segrsi(Code code, uint32_t address_size, Register reg, Register segment_prefix, RepPrefixKind rep_prefix) {
	if (address_size != 16 && address_size != 32 && address_size != 64)
		throw std::invalid_argument("Invalid address size");
	Instruction instruction{};
	instruction.set_code(code);

	if (rep_prefix == RepPrefixKind::REPE) {
		instruction.set_has_repe_prefix(true);
	} else if (rep_prefix == RepPrefixKind::REPNE) {
		instruction.set_has_repne_prefix(true);
	}

	instruction.set_op0_kind(OpKind::REGISTER);
	instruction.set_op0_register(reg);

	if (address_size == 64) {
		instruction.set_op1_kind(OpKind::MEMORY_SEG_RSI);
	} else if (address_size == 32) {
		instruction.set_op1_kind(OpKind::MEMORY_SEG_ESI);
	} else {
		instruction.set_op1_kind(OpKind::MEMORY_SEG_SI);
	}

	instruction.set_segment_prefix(segment_prefix);
	return instruction;
}

// Helper to create string instruction with Reg, ESRDI pattern (SCAS, INS)
Instruction create_string_reg_esrdi(Code code, uint32_t address_size, Register reg, RepPrefixKind rep_prefix) {
	if (address_size != 16 && address_size != 32 && address_size != 64)
		throw std::invalid_argument("Invalid address size");
	Instruction instruction{};
	instruction.set_code(code);

	if (rep_prefix == RepPrefixKind::REPE) {
		instruction.set_has_repe_prefix(true);
	} else if (rep_prefix == RepPrefixKind::REPNE) {
		instruction.set_has_repne_prefix(true);
	}

	instruction.set_op0_kind(OpKind::REGISTER);
	instruction.set_op0_register(reg);

	if (address_size == 64) {
		instruction.set_op1_kind(OpKind::MEMORY_ESRDI);
	} else if (address_size == 32) {
		instruction.set_op1_kind(OpKind::MEMORY_ESEDI);
	} else {
		instruction.set_op1_kind(OpKind::MEMORY_ESDI);
	}

	return instruction;
}

// Helper to create string instruction with ESRDI, Reg pattern (STOS)
Instruction create_string_esrdi_reg(Code code, uint32_t address_size, Register reg, RepPrefixKind rep_prefix) {
	if (address_size != 16 && address_size != 32 && address_size != 64)
		throw std::invalid_argument("Invalid address size");
	Instruction instruction{};
	instruction.set_code(code);

	if (rep_prefix == RepPrefixKind::REPE) {
		instruction.set_has_repe_prefix(true);
	} else if (rep_prefix == RepPrefixKind::REPNE) {
		instruction.set_has_repne_prefix(true);
	}

	if (address_size == 64) {
		instruction.set_op0_kind(OpKind::MEMORY_ESRDI);
	} else if (address_size == 32) {
		instruction.set_op0_kind(OpKind::MEMORY_ESEDI);
	} else {
		instruction.set_op0_kind(OpKind::MEMORY_ESDI);
	}

	instruction.set_op1_kind(OpKind::REGISTER);
	instruction.set_op1_register(reg);
	return instruction;
}

// Helper to create string instruction with ESRDI, SegRSI pattern (MOVS)
Instruction create_string_esrdi_segrsi(Code code, uint32_t address_size, Register segment_prefix, RepPrefixKind rep_prefix) {
	if (address_size != 16 && address_size != 32 && address_size != 64)
		throw std::invalid_argument("Invalid address size");
	Instruction instruction{};
	instruction.set_code(code);

	if (rep_prefix == RepPrefixKind::REPE) {
		instruction.set_has_repe_prefix(true);
	} else if (rep_prefix == RepPrefixKind::REPNE) {
		instruction.set_has_repne_prefix(true);
	}

	if (address_size == 64) {
		instruction.set_op0_kind(OpKind::MEMORY_ESRDI);
		instruction.set_op1_kind(OpKind::MEMORY_SEG_RSI);
	} else if (address_size == 32) {
		instruction.set_op0_kind(OpKind::MEMORY_ESEDI);
		instruction.set_op1_kind(OpKind::MEMORY_SEG_ESI);
	} else {
		instruction.set_op0_kind(OpKind::MEMORY_ESDI);
		instruction.set_op1_kind(OpKind::MEMORY_SEG_SI);
	}

	instruction.set_segment_prefix(segment_prefix);
	return instruction;
}

// Helper to create string instruction with SegRSI, ESRDI pattern (CMPS)
Instruction create_string_segrsi_esrdi(Code code, uint32_t address_size, Register segment_prefix, RepPrefixKind rep_prefix) {
	if (address_size != 16 && address_size != 32 && address_size != 64)
		throw std::invalid_argument("Invalid address size");
	Instruction instruction{};
	instruction.set_code(code);

	if (rep_prefix == RepPrefixKind::REPE) {
		instruction.set_has_repe_prefix(true);
	} else if (rep_prefix == RepPrefixKind::REPNE) {
		instruction.set_has_repne_prefix(true);
	}

	if (address_size == 64) {
		instruction.set_op0_kind(OpKind::MEMORY_SEG_RSI);
		instruction.set_op1_kind(OpKind::MEMORY_ESRDI);
	} else if (address_size == 32) {
		instruction.set_op0_kind(OpKind::MEMORY_SEG_ESI);
		instruction.set_op1_kind(OpKind::MEMORY_ESEDI);
	} else {
		instruction.set_op0_kind(OpKind::MEMORY_SEG_SI);
		instruction.set_op1_kind(OpKind::MEMORY_ESDI);
	}

	instruction.set_segment_prefix(segment_prefix);
	return instruction;
}

} // anonymous namespace

// ============================================================================
// with() - Zero operand instructions
// ============================================================================

Instruction InstructionFactory::with(Code code) {
	Instruction instruction{};
	instruction.set_code(code);
	return instruction;
}

// ============================================================================
// with1() - Single operand instructions
// ============================================================================

Instruction InstructionFactory::with1(Code code, Register register_) {
	Instruction instruction{};
	instruction.set_code(code);
	// OpKind::Register == 0, so it's already set by default
	instruction.set_op0_register(register_);
	return instruction;
}

Instruction InstructionFactory::with1(Code code, int32_t immediate) {
	Instruction instruction{};
	instruction.set_code(code);
	initialize_immediate(instruction, 0, static_cast<int64_t>(immediate));
	return instruction;
}

Instruction InstructionFactory::with1(Code code, uint32_t immediate) {
	Instruction instruction{};
	instruction.set_code(code);
	initialize_immediate(instruction, 0, static_cast<uint64_t>(immediate));
	return instruction;
}

Instruction InstructionFactory::with1(Code code, const MemoryOperand& memory) {
	Instruction instruction{};
	instruction.set_code(code);
	instruction.set_op0_kind(OpKind::MEMORY);
	init_memory_operand(instruction, memory);
	return instruction;
}

// ============================================================================
// with2() - Two operand instructions
// ============================================================================

Instruction InstructionFactory::with2(Code code, Register register1, Register register2) {
	Instruction instruction{};
	instruction.set_code(code);
	instruction.set_op0_register(register1);
	instruction.set_op1_register(register2);
	return instruction;
}

Instruction InstructionFactory::with2(Code code, Register register_, int32_t immediate) {
	Instruction instruction{};
	instruction.set_code(code);
	instruction.set_op0_register(register_);
	initialize_immediate(instruction, 1, static_cast<int64_t>(immediate));
	return instruction;
}

Instruction InstructionFactory::with2(Code code, Register register_, uint32_t immediate) {
	Instruction instruction{};
	instruction.set_code(code);
	instruction.set_op0_register(register_);
	initialize_immediate(instruction, 1, static_cast<uint64_t>(immediate));
	return instruction;
}

Instruction InstructionFactory::with2(Code code, Register register_, int64_t immediate) {
	Instruction instruction{};
	instruction.set_code(code);
	instruction.set_op0_register(register_);
	initialize_immediate(instruction, 1, immediate);
	return instruction;
}

Instruction InstructionFactory::with2(Code code, Register register_, uint64_t immediate) {
	Instruction instruction{};
	instruction.set_code(code);
	instruction.set_op0_register(register_);
	initialize_immediate(instruction, 1, immediate);
	return instruction;
}

Instruction InstructionFactory::with2(Code code, Register register_, const MemoryOperand& memory) {
	Instruction instruction{};
	instruction.set_code(code);
	instruction.set_op0_register(register_);
	instruction.set_op1_kind(OpKind::MEMORY);
	init_memory_operand(instruction, memory);
	return instruction;
}

Instruction InstructionFactory::with2(Code code, int32_t immediate, Register register_) {
	Instruction instruction{};
	instruction.set_code(code);
	initialize_immediate(instruction, 0, static_cast<int64_t>(immediate));
	instruction.set_op1_register(register_);
	return instruction;
}

Instruction InstructionFactory::with2(Code code, uint32_t immediate, Register register_) {
	Instruction instruction{};
	instruction.set_code(code);
	initialize_immediate(instruction, 0, static_cast<uint64_t>(immediate));
	instruction.set_op1_register(register_);
	return instruction;
}

Instruction InstructionFactory::with2(Code code, int32_t immediate1, int32_t immediate2) {
	Instruction instruction{};
	instruction.set_code(code);
	initialize_immediate(instruction, 0, static_cast<int64_t>(immediate1));
	initialize_immediate(instruction, 1, static_cast<int64_t>(immediate2));
	return instruction;
}

Instruction InstructionFactory::with2(Code code, uint32_t immediate1, uint32_t immediate2) {
	Instruction instruction{};
	instruction.set_code(code);
	initialize_immediate(instruction, 0, static_cast<uint64_t>(immediate1));
	initialize_immediate(instruction, 1, static_cast<uint64_t>(immediate2));
	return instruction;
}

Instruction InstructionFactory::with2(Code code, const MemoryOperand& memory, Register register_) {
	Instruction instruction{};
	instruction.set_code(code);
	instruction.set_op0_kind(OpKind::MEMORY);
	init_memory_operand(instruction, memory);
	instruction.set_op1_register(register_);
	return instruction;
}

Instruction InstructionFactory::with2(Code code, const MemoryOperand& memory, int32_t immediate) {
	Instruction instruction{};
	instruction.set_code(code);
	instruction.set_op0_kind(OpKind::MEMORY);
	init_memory_operand(instruction, memory);
	initialize_immediate(instruction, 1, static_cast<int64_t>(immediate));
	return instruction;
}

Instruction InstructionFactory::with2(Code code, const MemoryOperand& memory, uint32_t immediate) {
	Instruction instruction{};
	instruction.set_code(code);
	instruction.set_op0_kind(OpKind::MEMORY);
	init_memory_operand(instruction, memory);
	initialize_immediate(instruction, 1, static_cast<uint64_t>(immediate));
	return instruction;
}

// ============================================================================
// with3() - Three operand instructions
// ============================================================================

Instruction InstructionFactory::with3(Code code, Register register1, Register register2, Register register3) {
	Instruction instruction{};
	instruction.set_code(code);
	instruction.set_op0_register(register1);
	instruction.set_op1_register(register2);
	instruction.set_op2_register(register3);
	return instruction;
}

Instruction InstructionFactory::with3(Code code, Register register1, Register register2, int32_t immediate) {
	Instruction instruction{};
	instruction.set_code(code);
	instruction.set_op0_register(register1);
	instruction.set_op1_register(register2);
	initialize_immediate(instruction, 2, static_cast<int64_t>(immediate));
	return instruction;
}

Instruction InstructionFactory::with3(Code code, Register register1, Register register2, uint32_t immediate) {
	Instruction instruction{};
	instruction.set_code(code);
	instruction.set_op0_register(register1);
	instruction.set_op1_register(register2);
	initialize_immediate(instruction, 2, static_cast<uint64_t>(immediate));
	return instruction;
}

Instruction InstructionFactory::with3(Code code, Register register1, Register register2, const MemoryOperand& memory) {
	Instruction instruction{};
	instruction.set_code(code);
	instruction.set_op0_register(register1);
	instruction.set_op1_register(register2);
	instruction.set_op2_kind(OpKind::MEMORY);
	init_memory_operand(instruction, memory);
	return instruction;
}

Instruction InstructionFactory::with3(Code code, Register register_, int32_t immediate1, int32_t immediate2) {
	Instruction instruction{};
	instruction.set_code(code);
	instruction.set_op0_register(register_);
	initialize_immediate(instruction, 1, static_cast<int64_t>(immediate1));
	initialize_immediate(instruction, 2, static_cast<int64_t>(immediate2));
	return instruction;
}

Instruction InstructionFactory::with3(Code code, Register register_, uint32_t immediate1, uint32_t immediate2) {
	Instruction instruction{};
	instruction.set_code(code);
	instruction.set_op0_register(register_);
	initialize_immediate(instruction, 1, static_cast<uint64_t>(immediate1));
	initialize_immediate(instruction, 2, static_cast<uint64_t>(immediate2));
	return instruction;
}

Instruction InstructionFactory::with3(Code code, Register register1, const MemoryOperand& memory, Register register2) {
	Instruction instruction{};
	instruction.set_code(code);
	instruction.set_op0_register(register1);
	instruction.set_op1_kind(OpKind::MEMORY);
	init_memory_operand(instruction, memory);
	instruction.set_op2_register(register2);
	return instruction;
}

Instruction InstructionFactory::with3(Code code, Register register_, const MemoryOperand& memory, int32_t immediate) {
	Instruction instruction{};
	instruction.set_code(code);
	instruction.set_op0_register(register_);
	instruction.set_op1_kind(OpKind::MEMORY);
	init_memory_operand(instruction, memory);
	initialize_immediate(instruction, 2, static_cast<int64_t>(immediate));
	return instruction;
}

Instruction InstructionFactory::with3(Code code, Register register_, const MemoryOperand& memory, uint32_t immediate) {
	Instruction instruction{};
	instruction.set_code(code);
	instruction.set_op0_register(register_);
	instruction.set_op1_kind(OpKind::MEMORY);
	init_memory_operand(instruction, memory);
	initialize_immediate(instruction, 2, static_cast<uint64_t>(immediate));
	return instruction;
}

Instruction InstructionFactory::with3(Code code, const MemoryOperand& memory, Register register1, Register register2) {
	Instruction instruction{};
	instruction.set_code(code);
	instruction.set_op0_kind(OpKind::MEMORY);
	init_memory_operand(instruction, memory);
	instruction.set_op1_register(register1);
	instruction.set_op2_register(register2);
	return instruction;
}

Instruction InstructionFactory::with3(Code code, const MemoryOperand& memory, Register register_, int32_t immediate) {
	Instruction instruction{};
	instruction.set_code(code);
	instruction.set_op0_kind(OpKind::MEMORY);
	init_memory_operand(instruction, memory);
	instruction.set_op1_register(register_);
	initialize_immediate(instruction, 2, static_cast<int64_t>(immediate));
	return instruction;
}

Instruction InstructionFactory::with3(Code code, const MemoryOperand& memory, Register register_, uint32_t immediate) {
	Instruction instruction{};
	instruction.set_code(code);
	instruction.set_op0_kind(OpKind::MEMORY);
	init_memory_operand(instruction, memory);
	instruction.set_op1_register(register_);
	initialize_immediate(instruction, 2, static_cast<uint64_t>(immediate));
	return instruction;
}

// ============================================================================
// with4() - Four operand instructions
// ============================================================================

Instruction InstructionFactory::with4(Code code, Register register1, Register register2, Register register3, Register register4) {
	Instruction instruction{};
	instruction.set_code(code);
	instruction.set_op0_register(register1);
	instruction.set_op1_register(register2);
	instruction.set_op2_register(register3);
	instruction.set_op3_register(register4);
	return instruction;
}

Instruction InstructionFactory::with4(Code code, Register register1, Register register2, Register register3, int32_t immediate) {
	Instruction instruction{};
	instruction.set_code(code);
	instruction.set_op0_register(register1);
	instruction.set_op1_register(register2);
	instruction.set_op2_register(register3);
	initialize_immediate(instruction, 3, static_cast<int64_t>(immediate));
	return instruction;
}

Instruction InstructionFactory::with4(Code code, Register register1, Register register2, Register register3, uint32_t immediate) {
	Instruction instruction{};
	instruction.set_code(code);
	instruction.set_op0_register(register1);
	instruction.set_op1_register(register2);
	instruction.set_op2_register(register3);
	initialize_immediate(instruction, 3, static_cast<uint64_t>(immediate));
	return instruction;
}

Instruction InstructionFactory::with4(Code code, Register register1, Register register2, Register register3, const MemoryOperand& memory) {
	Instruction instruction{};
	instruction.set_code(code);
	instruction.set_op0_register(register1);
	instruction.set_op1_register(register2);
	instruction.set_op2_register(register3);
	instruction.set_op3_kind(OpKind::MEMORY);
	init_memory_operand(instruction, memory);
	return instruction;
}

Instruction InstructionFactory::with4(Code code, Register register1, Register register2, int32_t immediate1, int32_t immediate2) {
	Instruction instruction{};
	instruction.set_code(code);
	instruction.set_op0_register(register1);
	instruction.set_op1_register(register2);
	initialize_immediate(instruction, 2, static_cast<int64_t>(immediate1));
	initialize_immediate(instruction, 3, static_cast<int64_t>(immediate2));
	return instruction;
}

Instruction InstructionFactory::with4(Code code, Register register1, Register register2, uint32_t immediate1, uint32_t immediate2) {
	Instruction instruction{};
	instruction.set_code(code);
	instruction.set_op0_register(register1);
	instruction.set_op1_register(register2);
	initialize_immediate(instruction, 2, static_cast<uint64_t>(immediate1));
	initialize_immediate(instruction, 3, static_cast<uint64_t>(immediate2));
	return instruction;
}

Instruction InstructionFactory::with4(Code code, Register register1, Register register2, const MemoryOperand& memory, Register register3) {
	Instruction instruction{};
	instruction.set_code(code);
	instruction.set_op0_register(register1);
	instruction.set_op1_register(register2);
	instruction.set_op2_kind(OpKind::MEMORY);
	init_memory_operand(instruction, memory);
	instruction.set_op3_register(register3);
	return instruction;
}

Instruction InstructionFactory::with4(Code code, Register register1, Register register2, const MemoryOperand& memory, int32_t immediate) {
	Instruction instruction{};
	instruction.set_code(code);
	instruction.set_op0_register(register1);
	instruction.set_op1_register(register2);
	instruction.set_op2_kind(OpKind::MEMORY);
	init_memory_operand(instruction, memory);
	initialize_immediate(instruction, 3, static_cast<int64_t>(immediate));
	return instruction;
}

Instruction InstructionFactory::with4(Code code, Register register1, Register register2, const MemoryOperand& memory, uint32_t immediate) {
	Instruction instruction{};
	instruction.set_code(code);
	instruction.set_op0_register(register1);
	instruction.set_op1_register(register2);
	instruction.set_op2_kind(OpKind::MEMORY);
	init_memory_operand(instruction, memory);
	initialize_immediate(instruction, 3, static_cast<uint64_t>(immediate));
	return instruction;
}

// ============================================================================
// with5() - Five operand instructions
// ============================================================================

Instruction InstructionFactory::with5(Code code, Register register1, Register register2, Register register3, Register register4, int32_t immediate) {
	Instruction instruction{};
	instruction.set_code(code);
	instruction.set_op0_register(register1);
	instruction.set_op1_register(register2);
	instruction.set_op2_register(register3);
	instruction.set_op3_register(register4);
	initialize_immediate(instruction, 4, static_cast<int64_t>(immediate));
	return instruction;
}

Instruction InstructionFactory::with5(Code code, Register register1, Register register2, Register register3, Register register4, uint32_t immediate) {
	Instruction instruction{};
	instruction.set_code(code);
	instruction.set_op0_register(register1);
	instruction.set_op1_register(register2);
	instruction.set_op2_register(register3);
	instruction.set_op3_register(register4);
	initialize_immediate(instruction, 4, static_cast<uint64_t>(immediate));
	return instruction;
}

Instruction InstructionFactory::with5(Code code, Register register1, Register register2, Register register3, const MemoryOperand& memory, int32_t immediate) {
	Instruction instruction{};
	instruction.set_code(code);
	instruction.set_op0_register(register1);
	instruction.set_op1_register(register2);
	instruction.set_op2_register(register3);
	instruction.set_op3_kind(OpKind::MEMORY);
	init_memory_operand(instruction, memory);
	initialize_immediate(instruction, 4, static_cast<int64_t>(immediate));
	return instruction;
}

Instruction InstructionFactory::with5(Code code, Register register1, Register register2, Register register3, const MemoryOperand& memory, uint32_t immediate) {
	Instruction instruction{};
	instruction.set_code(code);
	instruction.set_op0_register(register1);
	instruction.set_op1_register(register2);
	instruction.set_op2_register(register3);
	instruction.set_op3_kind(OpKind::MEMORY);
	init_memory_operand(instruction, memory);
	initialize_immediate(instruction, 4, static_cast<uint64_t>(immediate));
	return instruction;
}

Instruction InstructionFactory::with5(Code code, Register register1, Register register2, const MemoryOperand& memory, Register register3, int32_t immediate) {
	Instruction instruction{};
	instruction.set_code(code);
	instruction.set_op0_register(register1);
	instruction.set_op1_register(register2);
	instruction.set_op2_kind(OpKind::MEMORY);
	init_memory_operand(instruction, memory);
	instruction.set_op3_register(register3);
	initialize_immediate(instruction, 4, static_cast<int64_t>(immediate));
	return instruction;
}

Instruction InstructionFactory::with5(Code code, Register register1, Register register2, const MemoryOperand& memory, Register register3, uint32_t immediate) {
	Instruction instruction{};
	instruction.set_code(code);
	instruction.set_op0_register(register1);
	instruction.set_op1_register(register2);
	instruction.set_op2_kind(OpKind::MEMORY);
	init_memory_operand(instruction, memory);
	instruction.set_op3_register(register3);
	initialize_immediate(instruction, 4, static_cast<uint64_t>(immediate));
	return instruction;
}

// ============================================================================
// Branch instructions
// ============================================================================

Instruction InstructionFactory::with_branch(Code code, uint64_t target) {
	Instruction instruction{};
	instruction.set_code(code);
	auto op_kind = get_near_branch_op_kind(code);
	instruction.set_op0_kind(op_kind);
	instruction.set_near_branch64(target);
	return instruction;
}

Instruction InstructionFactory::with_far_branch(Code code, uint16_t selector, uint32_t offset) {
	Instruction instruction{};
	instruction.set_code(code);
	auto op_kind = get_far_branch_op_kind(code);
	instruction.set_op0_kind(op_kind);
	instruction.set_far_branch_selector(selector);
	instruction.set_far_branch32(offset);
	return instruction;
}

Instruction InstructionFactory::with_xbegin(uint32_t bitness, uint64_t target) {
	Instruction instruction{};
	switch (bitness) {
	case 16:
		instruction.set_code(Code::XBEGIN_REL16);
		instruction.set_op0_kind(OpKind::NEAR_BRANCH32);
		instruction.set_near_branch32(static_cast<uint32_t>(target));
		break;
	case 32:
		instruction.set_code(Code::XBEGIN_REL32);
		instruction.set_op0_kind(OpKind::NEAR_BRANCH32);
		instruction.set_near_branch32(static_cast<uint32_t>(target));
		break;
	case 64:
		instruction.set_code(Code::XBEGIN_REL32);
		instruction.set_op0_kind(OpKind::NEAR_BRANCH64);
		instruction.set_near_branch64(target);
		break;
	default:
		throw std::invalid_argument("Invalid address size");
	}
	return instruction;
}

// ============================================================================
// String instructions
// ============================================================================

// OUTS instructions (DX, [seg:rSI])
Instruction InstructionFactory::with_outsb(uint32_t address_size, Register segment_prefix, RepPrefixKind rep_prefix) {
	return create_string_reg_segrsi(Code::OUTSB_DX_M8, address_size, Register::DX, segment_prefix, rep_prefix);
}

Instruction InstructionFactory::with_rep_outsb(uint32_t address_size) {
	return create_string_reg_segrsi(Code::OUTSB_DX_M8, address_size, Register::DX, Register::NONE, RepPrefixKind::REPE);
}

Instruction InstructionFactory::with_outsw(uint32_t address_size, Register segment_prefix, RepPrefixKind rep_prefix) {
	return create_string_reg_segrsi(Code::OUTSW_DX_M16, address_size, Register::DX, segment_prefix, rep_prefix);
}

Instruction InstructionFactory::with_rep_outsw(uint32_t address_size) {
	return create_string_reg_segrsi(Code::OUTSW_DX_M16, address_size, Register::DX, Register::NONE, RepPrefixKind::REPE);
}

Instruction InstructionFactory::with_outsd(uint32_t address_size, Register segment_prefix, RepPrefixKind rep_prefix) {
	return create_string_reg_segrsi(Code::OUTSD_DX_M32, address_size, Register::DX, segment_prefix, rep_prefix);
}

Instruction InstructionFactory::with_rep_outsd(uint32_t address_size) {
	return create_string_reg_segrsi(Code::OUTSD_DX_M32, address_size, Register::DX, Register::NONE, RepPrefixKind::REPE);
}

// LODS instructions (AL/AX/EAX/RAX, [seg:rSI])
Instruction InstructionFactory::with_lodsb(uint32_t address_size, Register segment_prefix, RepPrefixKind rep_prefix) {
	return create_string_reg_segrsi(Code::LODSB_AL_M8, address_size, Register::AL, segment_prefix, rep_prefix);
}

Instruction InstructionFactory::with_rep_lodsb(uint32_t address_size) {
	return create_string_reg_segrsi(Code::LODSB_AL_M8, address_size, Register::AL, Register::NONE, RepPrefixKind::REPE);
}

Instruction InstructionFactory::with_lodsw(uint32_t address_size, Register segment_prefix, RepPrefixKind rep_prefix) {
	return create_string_reg_segrsi(Code::LODSW_AX_M16, address_size, Register::AX, segment_prefix, rep_prefix);
}

Instruction InstructionFactory::with_rep_lodsw(uint32_t address_size) {
	return create_string_reg_segrsi(Code::LODSW_AX_M16, address_size, Register::AX, Register::NONE, RepPrefixKind::REPE);
}

Instruction InstructionFactory::with_lodsd(uint32_t address_size, Register segment_prefix, RepPrefixKind rep_prefix) {
	return create_string_reg_segrsi(Code::LODSD_EAX_M32, address_size, Register::EAX, segment_prefix, rep_prefix);
}

Instruction InstructionFactory::with_rep_lodsd(uint32_t address_size) {
	return create_string_reg_segrsi(Code::LODSD_EAX_M32, address_size, Register::EAX, Register::NONE, RepPrefixKind::REPE);
}

Instruction InstructionFactory::with_lodsq(uint32_t address_size, Register segment_prefix, RepPrefixKind rep_prefix) {
	return create_string_reg_segrsi(Code::LODSQ_RAX_M64, address_size, Register::RAX, segment_prefix, rep_prefix);
}

Instruction InstructionFactory::with_rep_lodsq(uint32_t address_size) {
	return create_string_reg_segrsi(Code::LODSQ_RAX_M64, address_size, Register::RAX, Register::NONE, RepPrefixKind::REPE);
}

// SCAS instructions (AL/AX/EAX/RAX, [ES:rDI])
Instruction InstructionFactory::with_scasb(uint32_t address_size, RepPrefixKind rep_prefix) {
	return create_string_reg_esrdi(Code::SCASB_AL_M8, address_size, Register::AL, rep_prefix);
}

Instruction InstructionFactory::with_repe_scasb(uint32_t address_size) {
	return create_string_reg_esrdi(Code::SCASB_AL_M8, address_size, Register::AL, RepPrefixKind::REPE);
}

Instruction InstructionFactory::with_repne_scasb(uint32_t address_size) {
	return create_string_reg_esrdi(Code::SCASB_AL_M8, address_size, Register::AL, RepPrefixKind::REPNE);
}

Instruction InstructionFactory::with_scasw(uint32_t address_size, RepPrefixKind rep_prefix) {
	return create_string_reg_esrdi(Code::SCASW_AX_M16, address_size, Register::AX, rep_prefix);
}

Instruction InstructionFactory::with_repe_scasw(uint32_t address_size) {
	return create_string_reg_esrdi(Code::SCASW_AX_M16, address_size, Register::AX, RepPrefixKind::REPE);
}

Instruction InstructionFactory::with_repne_scasw(uint32_t address_size) {
	return create_string_reg_esrdi(Code::SCASW_AX_M16, address_size, Register::AX, RepPrefixKind::REPNE);
}

Instruction InstructionFactory::with_scasd(uint32_t address_size, RepPrefixKind rep_prefix) {
	return create_string_reg_esrdi(Code::SCASD_EAX_M32, address_size, Register::EAX, rep_prefix);
}

Instruction InstructionFactory::with_repe_scasd(uint32_t address_size) {
	return create_string_reg_esrdi(Code::SCASD_EAX_M32, address_size, Register::EAX, RepPrefixKind::REPE);
}

Instruction InstructionFactory::with_repne_scasd(uint32_t address_size) {
	return create_string_reg_esrdi(Code::SCASD_EAX_M32, address_size, Register::EAX, RepPrefixKind::REPNE);
}

Instruction InstructionFactory::with_scasq(uint32_t address_size, RepPrefixKind rep_prefix) {
	return create_string_reg_esrdi(Code::SCASQ_RAX_M64, address_size, Register::RAX, rep_prefix);
}

Instruction InstructionFactory::with_repe_scasq(uint32_t address_size) {
	return create_string_reg_esrdi(Code::SCASQ_RAX_M64, address_size, Register::RAX, RepPrefixKind::REPE);
}

Instruction InstructionFactory::with_repne_scasq(uint32_t address_size) {
	return create_string_reg_esrdi(Code::SCASQ_RAX_M64, address_size, Register::RAX, RepPrefixKind::REPNE);
}

// INS instructions ([ES:rDI], DX)
Instruction InstructionFactory::with_insb(uint32_t address_size, RepPrefixKind rep_prefix) {
	return create_string_esrdi_reg(Code::INSB_M8_DX, address_size, Register::DX, rep_prefix);
}

Instruction InstructionFactory::with_rep_insb(uint32_t address_size) {
	return create_string_esrdi_reg(Code::INSB_M8_DX, address_size, Register::DX, RepPrefixKind::REPE);
}

Instruction InstructionFactory::with_insw(uint32_t address_size, RepPrefixKind rep_prefix) {
	return create_string_esrdi_reg(Code::INSW_M16_DX, address_size, Register::DX, rep_prefix);
}

Instruction InstructionFactory::with_rep_insw(uint32_t address_size) {
	return create_string_esrdi_reg(Code::INSW_M16_DX, address_size, Register::DX, RepPrefixKind::REPE);
}

Instruction InstructionFactory::with_insd(uint32_t address_size, RepPrefixKind rep_prefix) {
	return create_string_esrdi_reg(Code::INSD_M32_DX, address_size, Register::DX, rep_prefix);
}

Instruction InstructionFactory::with_rep_insd(uint32_t address_size) {
	return create_string_esrdi_reg(Code::INSD_M32_DX, address_size, Register::DX, RepPrefixKind::REPE);
}

// STOS instructions ([ES:rDI], AL/AX/EAX/RAX)
Instruction InstructionFactory::with_stosb(uint32_t address_size, RepPrefixKind rep_prefix) {
	return create_string_esrdi_reg(Code::STOSB_M8_AL, address_size, Register::AL, rep_prefix);
}

Instruction InstructionFactory::with_rep_stosb(uint32_t address_size) {
	return create_string_esrdi_reg(Code::STOSB_M8_AL, address_size, Register::AL, RepPrefixKind::REPE);
}

Instruction InstructionFactory::with_stosw(uint32_t address_size, RepPrefixKind rep_prefix) {
	return create_string_esrdi_reg(Code::STOSW_M16_AX, address_size, Register::AX, rep_prefix);
}

Instruction InstructionFactory::with_rep_stosw(uint32_t address_size) {
	return create_string_esrdi_reg(Code::STOSW_M16_AX, address_size, Register::AX, RepPrefixKind::REPE);
}

Instruction InstructionFactory::with_stosd(uint32_t address_size, RepPrefixKind rep_prefix) {
	return create_string_esrdi_reg(Code::STOSD_M32_EAX, address_size, Register::EAX, rep_prefix);
}

Instruction InstructionFactory::with_rep_stosd(uint32_t address_size) {
	return create_string_esrdi_reg(Code::STOSD_M32_EAX, address_size, Register::EAX, RepPrefixKind::REPE);
}

Instruction InstructionFactory::with_stosq(uint32_t address_size, RepPrefixKind rep_prefix) {
	return create_string_esrdi_reg(Code::STOSQ_M64_RAX, address_size, Register::RAX, rep_prefix);
}

Instruction InstructionFactory::with_rep_stosq(uint32_t address_size) {
	return create_string_esrdi_reg(Code::STOSQ_M64_RAX, address_size, Register::RAX, RepPrefixKind::REPE);
}

// CMPS instructions ([seg:rSI], [ES:rDI])
Instruction InstructionFactory::with_cmpsb(uint32_t address_size, Register segment_prefix, RepPrefixKind rep_prefix) {
	return create_string_segrsi_esrdi(Code::CMPSB_M8_M8, address_size, segment_prefix, rep_prefix);
}

Instruction InstructionFactory::with_repe_cmpsb(uint32_t address_size) {
	return create_string_segrsi_esrdi(Code::CMPSB_M8_M8, address_size, Register::NONE, RepPrefixKind::REPE);
}

Instruction InstructionFactory::with_repne_cmpsb(uint32_t address_size) {
	return create_string_segrsi_esrdi(Code::CMPSB_M8_M8, address_size, Register::NONE, RepPrefixKind::REPNE);
}

Instruction InstructionFactory::with_cmpsw(uint32_t address_size, Register segment_prefix, RepPrefixKind rep_prefix) {
	return create_string_segrsi_esrdi(Code::CMPSW_M16_M16, address_size, segment_prefix, rep_prefix);
}

Instruction InstructionFactory::with_repe_cmpsw(uint32_t address_size) {
	return create_string_segrsi_esrdi(Code::CMPSW_M16_M16, address_size, Register::NONE, RepPrefixKind::REPE);
}

Instruction InstructionFactory::with_repne_cmpsw(uint32_t address_size) {
	return create_string_segrsi_esrdi(Code::CMPSW_M16_M16, address_size, Register::NONE, RepPrefixKind::REPNE);
}

Instruction InstructionFactory::with_cmpsd(uint32_t address_size, Register segment_prefix, RepPrefixKind rep_prefix) {
	return create_string_segrsi_esrdi(Code::CMPSD_M32_M32, address_size, segment_prefix, rep_prefix);
}

Instruction InstructionFactory::with_repe_cmpsd(uint32_t address_size) {
	return create_string_segrsi_esrdi(Code::CMPSD_M32_M32, address_size, Register::NONE, RepPrefixKind::REPE);
}

Instruction InstructionFactory::with_repne_cmpsd(uint32_t address_size) {
	return create_string_segrsi_esrdi(Code::CMPSD_M32_M32, address_size, Register::NONE, RepPrefixKind::REPNE);
}

Instruction InstructionFactory::with_cmpsq(uint32_t address_size, Register segment_prefix, RepPrefixKind rep_prefix) {
	return create_string_segrsi_esrdi(Code::CMPSQ_M64_M64, address_size, segment_prefix, rep_prefix);
}

Instruction InstructionFactory::with_repe_cmpsq(uint32_t address_size) {
	return create_string_segrsi_esrdi(Code::CMPSQ_M64_M64, address_size, Register::NONE, RepPrefixKind::REPE);
}

Instruction InstructionFactory::with_repne_cmpsq(uint32_t address_size) {
	return create_string_segrsi_esrdi(Code::CMPSQ_M64_M64, address_size, Register::NONE, RepPrefixKind::REPNE);
}

// MOVS instructions ([ES:rDI], [seg:rSI])
Instruction InstructionFactory::with_movsb(uint32_t address_size, Register segment_prefix, RepPrefixKind rep_prefix) {
	return create_string_esrdi_segrsi(Code::MOVSB_M8_M8, address_size, segment_prefix, rep_prefix);
}

Instruction InstructionFactory::with_rep_movsb(uint32_t address_size) {
	return create_string_esrdi_segrsi(Code::MOVSB_M8_M8, address_size, Register::NONE, RepPrefixKind::REPE);
}

Instruction InstructionFactory::with_movsw(uint32_t address_size, Register segment_prefix, RepPrefixKind rep_prefix) {
	return create_string_esrdi_segrsi(Code::MOVSW_M16_M16, address_size, segment_prefix, rep_prefix);
}

Instruction InstructionFactory::with_rep_movsw(uint32_t address_size) {
	return create_string_esrdi_segrsi(Code::MOVSW_M16_M16, address_size, Register::NONE, RepPrefixKind::REPE);
}

Instruction InstructionFactory::with_movsd(uint32_t address_size, Register segment_prefix, RepPrefixKind rep_prefix) {
	return create_string_esrdi_segrsi(Code::MOVSD_M32_M32, address_size, segment_prefix, rep_prefix);
}

Instruction InstructionFactory::with_rep_movsd(uint32_t address_size) {
	return create_string_esrdi_segrsi(Code::MOVSD_M32_M32, address_size, Register::NONE, RepPrefixKind::REPE);
}

Instruction InstructionFactory::with_movsq(uint32_t address_size, Register segment_prefix, RepPrefixKind rep_prefix) {
	return create_string_esrdi_segrsi(Code::MOVSQ_M64_M64, address_size, segment_prefix, rep_prefix);
}

Instruction InstructionFactory::with_rep_movsq(uint32_t address_size) {
	return create_string_esrdi_segrsi(Code::MOVSQ_M64_M64, address_size, Register::NONE, RepPrefixKind::REPE);
}

Instruction InstructionFactory::with_maskmovq(uint32_t address_size, Register register1, Register register2, Register segment_prefix) {
    Instruction i{};
    i.set_code(Code::MASKMOVQ_R_DI_MM_MM);
    switch (address_size) {
    case 16: i.set_op0_kind(OpKind::MEMORY_SEG_DI); break;
    case 32: i.set_op0_kind(OpKind::MEMORY_SEG_EDI); break;
    case 64: i.set_op0_kind(OpKind::MEMORY_SEG_RDI); break;
    default: throw std::invalid_argument("Invalid address size");
    }
    i.set_segment_prefix(segment_prefix);
    i.set_op1_register(register1);
    i.set_op2_register(register2);
    return i;
}

Instruction InstructionFactory::with_maskmovdqu(uint32_t address_size, Register register1, Register register2, Register segment_prefix) {
    Instruction i{};
    i.set_code(Code::MASKMOVDQU_R_DI_XMM_XMM);
    switch (address_size) {
    case 16: i.set_op0_kind(OpKind::MEMORY_SEG_DI); break;
    case 32: i.set_op0_kind(OpKind::MEMORY_SEG_EDI); break;
    case 64: i.set_op0_kind(OpKind::MEMORY_SEG_RDI); break;
    default: throw std::invalid_argument("Invalid address size");
    }
    i.set_segment_prefix(segment_prefix);
    i.set_op1_register(register1);
    i.set_op2_register(register2);
    return i;
}

Instruction InstructionFactory::with_vmaskmovdqu(uint32_t address_size, Register register1, Register register2, Register segment_prefix) {
    Instruction i{};
    i.set_code(Code::VEX_VMASKMOVDQU_R_DI_XMM_XMM);
    switch (address_size) {
    case 16: i.set_op0_kind(OpKind::MEMORY_SEG_DI); break;
    case 32: i.set_op0_kind(OpKind::MEMORY_SEG_EDI); break;
    case 64: i.set_op0_kind(OpKind::MEMORY_SEG_RDI); break;
    default: throw std::invalid_argument("Invalid address size");
    }
    i.set_segment_prefix(segment_prefix);
    i.set_op1_register(register1);
    i.set_op2_register(register2);
    return i;
}

// ============================================================================
// Declare data instructions
// ============================================================================

// Helper to set declare data length


namespace {
template<class T>
Instruction declare_data(Code code, unsigned width, std::span<const T> data) {
    if (data.empty() || data.size() > 16 / sizeof(T) || data.size_bytes() % width)
        throw std::invalid_argument("Invalid declare data length");
    Instruction i{};
    i.set_code(code);
    i.set_declare_data_len(uint32_t(data.size_bytes() / width));
    unsigned n = 0;
    for (auto value : data) {
        for (unsigned shift = 0; shift < 8 * sizeof(T); shift += 8)
            i.set_declare_byte_value(n++, uint8_t(value >> shift));
    }
    return i;
}
} // namespace

Instruction InstructionFactory::with_declare_byte_1(uint8_t b0) {
    const uint8_t data[] = {b0};
    return declare_data(Code::DECLARE_BYTE, 1, std::span<const uint8_t>(data));
}

Instruction InstructionFactory::with_declare_byte_2(uint8_t b0, uint8_t b1) {
    const uint8_t data[] = {b0, b1};
    return declare_data(Code::DECLARE_BYTE, 1, std::span<const uint8_t>(data));
}

Instruction InstructionFactory::with_declare_byte_3(uint8_t b0, uint8_t b1, uint8_t b2) {
    const uint8_t data[] = {b0, b1, b2};
    return declare_data(Code::DECLARE_BYTE, 1, std::span<const uint8_t>(data));
}

Instruction InstructionFactory::with_declare_byte_4(uint8_t b0, uint8_t b1, uint8_t b2, uint8_t b3) {
    const uint8_t data[] = {b0, b1, b2, b3};
    return declare_data(Code::DECLARE_BYTE, 1, std::span<const uint8_t>(data));
}

Instruction InstructionFactory::with_declare_byte_5(uint8_t b0, uint8_t b1, uint8_t b2, uint8_t b3, uint8_t b4) {
    const uint8_t data[] = {b0, b1, b2, b3, b4};
    return declare_data(Code::DECLARE_BYTE, 1, std::span<const uint8_t>(data));
}

Instruction InstructionFactory::with_declare_byte_6(uint8_t b0, uint8_t b1, uint8_t b2, uint8_t b3, uint8_t b4, uint8_t b5) {
    const uint8_t data[] = {b0, b1, b2, b3, b4, b5};
    return declare_data(Code::DECLARE_BYTE, 1, std::span<const uint8_t>(data));
}

Instruction InstructionFactory::with_declare_byte_7(uint8_t b0, uint8_t b1, uint8_t b2, uint8_t b3, uint8_t b4, uint8_t b5, uint8_t b6) {
    const uint8_t data[] = {b0, b1, b2, b3, b4, b5, b6};
    return declare_data(Code::DECLARE_BYTE, 1, std::span<const uint8_t>(data));
}

Instruction InstructionFactory::with_declare_byte_8(uint8_t b0, uint8_t b1, uint8_t b2, uint8_t b3, uint8_t b4, uint8_t b5, uint8_t b6, uint8_t b7) {
    const uint8_t data[] = {b0, b1, b2, b3, b4, b5, b6, b7};
    return declare_data(Code::DECLARE_BYTE, 1, std::span<const uint8_t>(data));
}

Instruction InstructionFactory::with_declare_byte_9(uint8_t b0, uint8_t b1, uint8_t b2, uint8_t b3, uint8_t b4, uint8_t b5, uint8_t b6, uint8_t b7, uint8_t b8) {
    const uint8_t data[] = {b0, b1, b2, b3, b4, b5, b6, b7, b8};
    return declare_data(Code::DECLARE_BYTE, 1, std::span<const uint8_t>(data));
}

Instruction InstructionFactory::with_declare_byte_10(uint8_t b0, uint8_t b1, uint8_t b2, uint8_t b3, uint8_t b4, uint8_t b5, uint8_t b6, uint8_t b7, uint8_t b8, uint8_t b9) {
    const uint8_t data[] = {b0, b1, b2, b3, b4, b5, b6, b7, b8, b9};
    return declare_data(Code::DECLARE_BYTE, 1, std::span<const uint8_t>(data));
}

Instruction InstructionFactory::with_declare_byte_11(uint8_t b0, uint8_t b1, uint8_t b2, uint8_t b3, uint8_t b4, uint8_t b5, uint8_t b6, uint8_t b7, uint8_t b8, uint8_t b9, uint8_t b10) {
    const uint8_t data[] = {b0, b1, b2, b3, b4, b5, b6, b7, b8, b9, b10};
    return declare_data(Code::DECLARE_BYTE, 1, std::span<const uint8_t>(data));
}

Instruction InstructionFactory::with_declare_byte_12(uint8_t b0, uint8_t b1, uint8_t b2, uint8_t b3, uint8_t b4, uint8_t b5, uint8_t b6, uint8_t b7, uint8_t b8, uint8_t b9, uint8_t b10, uint8_t b11) {
    const uint8_t data[] = {b0, b1, b2, b3, b4, b5, b6, b7, b8, b9, b10, b11};
    return declare_data(Code::DECLARE_BYTE, 1, std::span<const uint8_t>(data));
}

Instruction InstructionFactory::with_declare_byte_13(uint8_t b0, uint8_t b1, uint8_t b2, uint8_t b3, uint8_t b4, uint8_t b5, uint8_t b6, uint8_t b7, uint8_t b8, uint8_t b9, uint8_t b10, uint8_t b11, uint8_t b12) {
    const uint8_t data[] = {b0, b1, b2, b3, b4, b5, b6, b7, b8, b9, b10, b11, b12};
    return declare_data(Code::DECLARE_BYTE, 1, std::span<const uint8_t>(data));
}

Instruction InstructionFactory::with_declare_byte_14(uint8_t b0, uint8_t b1, uint8_t b2, uint8_t b3, uint8_t b4, uint8_t b5, uint8_t b6, uint8_t b7, uint8_t b8, uint8_t b9, uint8_t b10, uint8_t b11, uint8_t b12, uint8_t b13) {
    const uint8_t data[] = {b0, b1, b2, b3, b4, b5, b6, b7, b8, b9, b10, b11, b12, b13};
    return declare_data(Code::DECLARE_BYTE, 1, std::span<const uint8_t>(data));
}

Instruction InstructionFactory::with_declare_byte_15(uint8_t b0, uint8_t b1, uint8_t b2, uint8_t b3, uint8_t b4, uint8_t b5, uint8_t b6, uint8_t b7, uint8_t b8, uint8_t b9, uint8_t b10, uint8_t b11, uint8_t b12, uint8_t b13, uint8_t b14) {
    const uint8_t data[] = {b0, b1, b2, b3, b4, b5, b6, b7, b8, b9, b10, b11, b12, b13, b14};
    return declare_data(Code::DECLARE_BYTE, 1, std::span<const uint8_t>(data));
}

Instruction InstructionFactory::with_declare_byte_16(uint8_t b0, uint8_t b1, uint8_t b2, uint8_t b3, uint8_t b4, uint8_t b5, uint8_t b6, uint8_t b7, uint8_t b8, uint8_t b9, uint8_t b10, uint8_t b11, uint8_t b12, uint8_t b13, uint8_t b14, uint8_t b15) {
    const uint8_t data[] = {b0, b1, b2, b3, b4, b5, b6, b7, b8, b9, b10, b11, b12, b13, b14, b15};
    return declare_data(Code::DECLARE_BYTE, 1, std::span<const uint8_t>(data));
}

Instruction InstructionFactory::with_declare_byte(const uint8_t* data, size_t length) {
    if (!data) throw std::invalid_argument("Missing declare data");
    return declare_data(Code::DECLARE_BYTE, 1, std::span(data, length));
}

Instruction InstructionFactory::with_declare_byte_span(std::span<const uint8_t> data) {
    return declare_data(Code::DECLARE_BYTE, 1, data);
}

Instruction InstructionFactory::with_declare_word_1(uint16_t w0) {
    const uint16_t data[] = {w0};
    return declare_data(Code::DECLARE_WORD, 2, std::span<const uint16_t>(data));
}

Instruction InstructionFactory::with_declare_word_2(uint16_t w0, uint16_t w1) {
    const uint16_t data[] = {w0, w1};
    return declare_data(Code::DECLARE_WORD, 2, std::span<const uint16_t>(data));
}

Instruction InstructionFactory::with_declare_word_3(uint16_t w0, uint16_t w1, uint16_t w2) {
    const uint16_t data[] = {w0, w1, w2};
    return declare_data(Code::DECLARE_WORD, 2, std::span<const uint16_t>(data));
}

Instruction InstructionFactory::with_declare_word_4(uint16_t w0, uint16_t w1, uint16_t w2, uint16_t w3) {
    const uint16_t data[] = {w0, w1, w2, w3};
    return declare_data(Code::DECLARE_WORD, 2, std::span<const uint16_t>(data));
}

Instruction InstructionFactory::with_declare_word_5(uint16_t w0, uint16_t w1, uint16_t w2, uint16_t w3, uint16_t w4) {
    const uint16_t data[] = {w0, w1, w2, w3, w4};
    return declare_data(Code::DECLARE_WORD, 2, std::span<const uint16_t>(data));
}

Instruction InstructionFactory::with_declare_word_6(uint16_t w0, uint16_t w1, uint16_t w2, uint16_t w3, uint16_t w4, uint16_t w5) {
    const uint16_t data[] = {w0, w1, w2, w3, w4, w5};
    return declare_data(Code::DECLARE_WORD, 2, std::span<const uint16_t>(data));
}

Instruction InstructionFactory::with_declare_word_7(uint16_t w0, uint16_t w1, uint16_t w2, uint16_t w3, uint16_t w4, uint16_t w5, uint16_t w6) {
    const uint16_t data[] = {w0, w1, w2, w3, w4, w5, w6};
    return declare_data(Code::DECLARE_WORD, 2, std::span<const uint16_t>(data));
}

Instruction InstructionFactory::with_declare_word_8(uint16_t w0, uint16_t w1, uint16_t w2, uint16_t w3, uint16_t w4, uint16_t w5, uint16_t w6, uint16_t w7) {
    const uint16_t data[] = {w0, w1, w2, w3, w4, w5, w6, w7};
    return declare_data(Code::DECLARE_WORD, 2, std::span<const uint16_t>(data));
}

Instruction InstructionFactory::with_declare_word(const uint8_t* data, size_t length) {
    if (!data) throw std::invalid_argument("Missing declare data");
    return declare_data(Code::DECLARE_WORD, 2, std::span(data, length));
}

Instruction InstructionFactory::with_declare_word_span(std::span<const uint8_t> data) {
    return declare_data(Code::DECLARE_WORD, 2, data);
}

Instruction InstructionFactory::with_declare_word(const uint16_t* data, size_t length) {
    if (!data) throw std::invalid_argument("Missing declare data");
    return declare_data(Code::DECLARE_WORD, 2, std::span(data, length));
}

Instruction InstructionFactory::with_declare_word_span(std::span<const uint16_t> data) {
    return declare_data(Code::DECLARE_WORD, 2, data);
}

Instruction InstructionFactory::with_declare_dword_1(uint32_t d0) {
    const uint32_t data[] = {d0};
    return declare_data(Code::DECLARE_DWORD, 4, std::span<const uint32_t>(data));
}

Instruction InstructionFactory::with_declare_dword_2(uint32_t d0, uint32_t d1) {
    const uint32_t data[] = {d0, d1};
    return declare_data(Code::DECLARE_DWORD, 4, std::span<const uint32_t>(data));
}

Instruction InstructionFactory::with_declare_dword_3(uint32_t d0, uint32_t d1, uint32_t d2) {
    const uint32_t data[] = {d0, d1, d2};
    return declare_data(Code::DECLARE_DWORD, 4, std::span<const uint32_t>(data));
}

Instruction InstructionFactory::with_declare_dword_4(uint32_t d0, uint32_t d1, uint32_t d2, uint32_t d3) {
    const uint32_t data[] = {d0, d1, d2, d3};
    return declare_data(Code::DECLARE_DWORD, 4, std::span<const uint32_t>(data));
}

Instruction InstructionFactory::with_declare_dword(const uint8_t* data, size_t length) {
    if (!data) throw std::invalid_argument("Missing declare data");
    return declare_data(Code::DECLARE_DWORD, 4, std::span(data, length));
}

Instruction InstructionFactory::with_declare_dword_span(std::span<const uint8_t> data) {
    return declare_data(Code::DECLARE_DWORD, 4, data);
}

Instruction InstructionFactory::with_declare_dword(const uint32_t* data, size_t length) {
    if (!data) throw std::invalid_argument("Missing declare data");
    return declare_data(Code::DECLARE_DWORD, 4, std::span(data, length));
}

Instruction InstructionFactory::with_declare_dword_span(std::span<const uint32_t> data) {
    return declare_data(Code::DECLARE_DWORD, 4, data);
}

Instruction InstructionFactory::with_declare_qword_1(uint64_t q0) {
    const uint64_t data[] = {q0};
    return declare_data(Code::DECLARE_QWORD, 8, std::span<const uint64_t>(data));
}

Instruction InstructionFactory::with_declare_qword_2(uint64_t q0, uint64_t q1) {
    const uint64_t data[] = {q0, q1};
    return declare_data(Code::DECLARE_QWORD, 8, std::span<const uint64_t>(data));
}

Instruction InstructionFactory::with_declare_qword(const uint8_t* data, size_t length) {
    if (!data) throw std::invalid_argument("Missing declare data");
    return declare_data(Code::DECLARE_QWORD, 8, std::span(data, length));
}

Instruction InstructionFactory::with_declare_qword_span(std::span<const uint8_t> data) {
    return declare_data(Code::DECLARE_QWORD, 8, data);
}

Instruction InstructionFactory::with_declare_qword(const uint64_t* data, size_t length) {
    if (!data) throw std::invalid_argument("Missing declare data");
    return declare_data(Code::DECLARE_QWORD, 8, std::span(data, length));
}

Instruction InstructionFactory::with_declare_qword_span(std::span<const uint64_t> data) {
    return declare_data(Code::DECLARE_QWORD, 8, data);
}

} // namespace iced_x86
