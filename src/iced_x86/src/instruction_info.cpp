// SPDX-License-Identifier: MIT
// Copyright (C) 2018-present iced project and contributors

#include "iced_x86/instruction_info.hpp"
#include "iced_x86/register_info.hpp"
#include "iced_x86/code.hpp"
#include "iced_x86/op_kind.hpp"
#include "iced_x86/instruction.hpp"

namespace iced_x86 {
	namespace {
#include "instruction_data.inc"

	const InfoEntry& data_for(const Instruction& i) {
		return instructions[static_cast<unsigned>(i.code())];
	}

	const FlagEffects& flag_effects(const Instruction& i) {
		const auto bits = data_for(i).operands;
		const auto implied = (bits >> 20) & 255;
		unsigned id = (bits >> 13) & 127;
		// Rotates through carry use an extra bit. Other shifts mask the count.
		if (implied >= 1 && implied <= 4) {
			unsigned count = i.immediate8() & (implied == 4 ? 63 : 31);
			if (implied <= 2) count %= implied == 1 ? 9 : 17;
			if (!count) id = 0;
			else if (count == 1) {
				if (implied <= 2 || id == flags_R_c_W_c_U_o) id = flags_R_c_W_co;
				else if (id == flags_W_c_U_o) id = flags_W_co;
				else id = flags_W_copsz_U_a;
			}
		} else if (implied == 5 && i.op0_kind() == OpKind::REGISTER &&
		           i.op1_kind() == OpKind::REGISTER && i.op0_register() == i.op1_register()) {
			id = i.mnemonic() == Mnemonic::XOR ? flags_C_cos_S_pz_U_a : flags_C_acos_S_pz;
		}
		return effects[id];
	}
	} // namespace


	// ============================================================================
	// InstructionInfoFactory Implementation
	// ============================================================================

	const InstructionInfo& InstructionInfoFactory::info(const Instruction& instruction) noexcept {
		analyze(instruction, InstructionInfoOptions::NONE);
		return info_;
	}

	const InstructionInfo& InstructionInfoFactory::info(const Instruction& instruction,
		InstructionInfoOptions options) noexcept {
		analyze(instruction, options);
		return info_;
	}

namespace {
using A = OpAccess;
using G = Register;
using CS = CodeSize;
using M = MemorySize;

G plus_reg(G base, unsigned offset) { return static_cast<G>(unsigned(base) + offset); }
G width_reg(unsigned size, G r16, G r32, G r64) { return size == 2 ? r16 : size == 4 ? r32 : r64; }
CS width_code(unsigned size) { return size == 2 ? CS::CODE16 : size == 4 ? CS::CODE32 : CS::CODE64; }
M width_mem(unsigned size) { return size == 2 ? M::UINT16 : size == 4 ? M::UINT32 : M::UINT64; }
uint64_t address_mask(CS size) {
	return size == CS::CODE16 ? UINT16_MAX : size == CS::CODE32 ? UINT32_MAX : UINT64_MAX;
}
CS address_width(G base, G index, unsigned disp_size, CS fallback) {
	const auto reg = base != G::NONE ? base : index;
	if ((reg >= G::RAX && reg <= G::R15) || reg == G::RIP) return CS::CODE64;
	if ((reg >= G::EAX && reg <= G::R15_D) || reg == G::EIP) return CS::CODE32;
	if (reg >= G::AX && reg <= G::R15_W) return CS::CODE16;
	return disp_size >= 2 ? width_code(disp_size) : fallback;
}
unsigned vsib_size(Code code) {
	switch (code) {
#include "vsib.inc"
	default: return 0;
	}
}

// All results and options belong to one instruction. Keep explicit operands
// separate from the generated implicit register and memory operations.
struct Analysis {
	const Instruction& instruction;
	std::vector<UsedRegister>& used;
	std::vector<UsedMemory>& memory;
	OpAccess* access;
	bool regs, mem;
	const uint32_t bits = data_for(instruction).operands;
	const bool long_mode = instruction.code_size() == CS::CODE64 || instruction.code_size() == CS::UNKNOWN;
	const bool vector_zero_extend = (data_for(instruction).properties & 7) != 0;
	const G ds = instruction.segment_prefix() == G::NONE ? G::DS : instruction.segment_prefix();
	const G di = instruction.op0_kind() == OpKind::MEMORY_SEG_DI ? G::DI :
	             instruction.op0_kind() == OpKind::MEMORY_SEG_EDI ? G::EDI : G::RDI;
	const CS stack_width = long_mode ? CS::CODE64 : instruction.code_size();
	const G sp = long_mode ? G::RSP : stack_width == CS::CODE32 ? G::ESP : G::SP;

	void add_reg(G reg, A a) {
		if (!regs || reg == G::NONE) return;
		auto dest = reg;
		if (a >= A::WRITE && a <= A::READ_COND_WRITE) {
			if (long_mode && reg >= G::EAX && reg <= G::R15_D)
				dest = plus_reg(G::RAX, unsigned(reg) - unsigned(G::EAX));
			else if (vector_zero_extend && reg >= G::XMM0 && reg <= G::ZMM31)
				dest = plus_reg(G::ZMM0, (unsigned(reg) - unsigned(G::XMM0)) % 32);
		}
		if (dest != reg && (a == A::READ_WRITE || a == A::READ_COND_WRITE)) {
			used.emplace_back(reg, A::READ);
			a = a == A::READ_WRITE ? A::WRITE : A::COND_WRITE;
		}
		used.emplace_back(dest, a);
	}

	void add_segment(G reg, A a) {
		if (!long_mode || reg >= G::FS) add_reg(reg, a);
	}

	void add_mem(G segment, G base, G index, unsigned scale, uint64_t offset,
	             M size, A a, CS width, unsigned vsib) {
		if (!mem || a == A::NO_MEM_ACCESS) return;
		auto& entry = memory.emplace_back();
		entry.segment = segment;
		entry.base = base;
		entry.index = index;
		entry.scale = scale;
		entry.displacement = offset;
		entry.memory_size = size;
		entry.access = a;
		entry.address_size = width == CS::UNKNOWN ? address_width(base, index, 0, width) : width;
		entry.vsib_size = vsib;
	}

	void explicit_memory(A a) {
		const auto seg = bits & 0x80000000U ? G::NONE : instruction.memory_segment();
		auto base = instruction.memory_base();
		auto index = instruction.memory_index();
		auto scale = instruction.memory_index_scale();
		if (bits & 0x20000000U) {
			add_reg(index, A::READ);
			index = G::NONE;
			scale = 1;
		}
		const auto width = address_width(base, index, instruction.memory_displ_size(), instruction.code_size());
		if (base == G::RIP || base == G::EIP) base = G::NONE;
		const auto disp = width == CS::CODE64 ? instruction.memory_displacement64() : instruction.memory_displacement32();
		add_mem(seg, base, index, scale, disp, instruction.memory_size_enum(), a, width,
		        index >= G::XMM0 && index <= G::ZMM31 ? vsib_size(instruction.code()) : 0);
		add_segment(seg, A::READ);
		add_reg(base, A::READ);
		add_reg(index, A::READ);
	}

	A first_access(unsigned rule) const {
		const bool merge = instruction.op_mask() != G::NONE && instruction.merging_masking();
		const bool reg = instruction.op0_kind() == OpKind::REGISTER;
		switch (rule) {
		case 1: return A::COND_WRITE;
		case 2: return long_mode ? A::READ_WRITE : A::COND_WRITE;
		case 3: return A::NO_MEM_ACCESS;
		case 4: return A::READ;
		case 5: return A::READ_COND_WRITE;
		case 6: return A::READ_WRITE;
		case 7: case 8:
			if (!merge) return A::WRITE;
			if (!reg) return A::COND_WRITE;
			return rule == 7 ? A::READ_WRITE : A::READ_COND_WRITE;
		case 9: return merge ? A::READ_COND_WRITE : A::READ_WRITE;
		case 10: case 12: return A::WRITE;
		case 11: return reg && instruction.op1_kind() == OpKind::REGISTER ? A::READ_WRITE : A::WRITE;
		default: return A::NONE;
		}
	}

	void run() {
		static constexpr A second[] = {A::NONE, A::COND_READ, A::NO_MEM_ACCESS, A::READ, A::READ, A::READ_WRITE, A::WRITE};
		static constexpr A third[] = {A::NONE, A::READ, A::READ_WRITE};
		access[0] = first_access(bits & 15);
		access[1] = second[(bits >> 4) & 7];
		access[2] = third[(bits >> 7) & 3];
		access[3] = bits & 512 ? A::READ : A::NONE;
		access[4] = bits & 1024 ? A::READ : A::NONE;
		for (unsigned j = 0; j < instruction.op_count(); ++j) {
			auto& a = access[j];
			if (a == A::NONE) continue;
			if (instruction.op_kind(j) == OpKind::MEMORY) {
				explicit_memory(a);
			} else if (instruction.op_kind(j) == OpKind::REGISTER) {
				if (a == A::NO_MEM_ACCESS) a = A::READ;
				const auto reg = instruction.op_register(j);
				if (j == 1 && ((bits >> 4) & 7) == 4 && reg >= G::XMM0 && reg <= G::ZMM31) {
					const auto first = (unsigned(reg) - unsigned(G::XMM0)) & ~3U;
					for (unsigned n = 0; n < 4; ++n) add_reg(plus_reg(G::XMM0, first + n), a);
				} else {
					add_reg(reg, a);
					if (j == 0 && (bits & 15) == 12 && reg >= G::K0 && reg <= G::K7)
						add_reg(plus_reg(G::K0, (unsigned(reg) - unsigned(G::K0)) ^ 1), a);
				}
			}
		}
		switch ((bits >> 20) & 255) {
#include "implied_access.inc"
		}
		add_reg(instruction.op_mask(), bits & 0x40000000U ? A::READ_WRITE : A::READ);
	}

	void stack_mem(G base, uint64_t offset, unsigned size, A a) {
		add_mem(G::SS, base, G::NONE, 1, offset & address_mask(stack_width), width_mem(size), a, stack_width, 0);
	}
	void stack_regs(A a = A::READ_WRITE) {
		add_segment(G::SS, A::READ);
		add_reg(sp, a);
	}
	void command_push(unsigned count, unsigned size) {
		stack_regs();
		for (unsigned j = 1; j <= count; ++j) stack_mem(sp, 0ULL - j * size, size, A::WRITE);
	}
	void command_pop(unsigned count, unsigned size) {
		stack_regs();
		for (unsigned j = 0; j < count; ++j) stack_mem(sp, j * size, size, A::READ);
	}
	void command_pop_rm(unsigned size) {
		if (!memory.empty() && (memory[0].base == G::ESP || memory[0].base == G::RSP))
			memory[0].displacement = (memory[0].displacement + size) & address_mask(memory[0].address_size);
		command_pop(1, size);
	}
	void command_pusha(unsigned size) {
		stack_regs();
		for (unsigned j = 0; j < 8; ++j) {
			add_reg(plus_reg(size == 2 ? G::AX : G::EAX, j), A::READ);
			stack_mem(sp, 0ULL - (j+1)*size, size, A::WRITE);
		}
	}
	void command_popa(unsigned size) {
		stack_regs();
		for (unsigned j = 0; j < 8; ++j) {
			if (j == 3) continue;
			add_reg(plus_reg(size == 2 ? G::AX : G::EAX, 7-j), A::WRITE);
			stack_mem(sp, j*size, size, A::READ);
		}
	}
	void command_enter(unsigned size) {
		stack_regs();
		const auto other = width_reg(size, G::SP, G::ESP, G::RSP);
		if (other != sp) add_reg(other, A::READ_WRITE);
		add_reg(plus_reg(other, 1), A::READ_WRITE);
		const unsigned level = instruction.immediate8_2nd() & 31;
		stack_mem(sp, 0ULL - size, size, A::WRITE);
		if (level > 1 && other != sp) add_reg(plus_reg(sp, 1), A::READ_WRITE);
		for (unsigned j = 1; j <= level; ++j) {
			if (j < level) stack_mem(plus_reg(sp, 1), 0ULL - j*size, size, A::READ);
			stack_mem(sp, 0ULL - (j+1)*size, size, A::WRITE);
		}
	}
	void command_leave(unsigned size) {
		stack_regs(A::WRITE);
		const auto bp = plus_reg(sp, 1);
		const auto dest = width_reg(size, G::BP, G::EBP, G::RBP);
		stack_mem(bp, 0, size, A::READ);
		add_reg(bp, bp == dest ? A::READ_WRITE : A::READ);
		if (bp != dest) add_reg(dest, A::WRITE);
	}

	enum class StringOp { ins, outs, movs, cmps, stos, lods, scas, xstore };
	void string_op(StringOp op, unsigned size = 0) {
		using enum StringOp;
		const auto kind = instruction.op0_kind() == OpKind::REGISTER ? instruction.op1_kind() : instruction.op0_kind();
		if (!size) {
			size = kind == OpKind::MEMORY_ESDI || kind == OpKind::MEMORY_SEG_SI ? 2 :
			       kind == OpKind::MEMORY_ESEDI || kind == OpKind::MEMORY_SEG_ESI ? 4 : 8;
		}
		const auto dest = width_reg(size, G::DI, G::EDI, G::RDI);
		const auto src = width_reg(size, G::SI, G::ESI, G::RSI);
		const bool rep = instruction.has_rep_prefix() || instruction.has_repne_prefix();
		const bool write = op == ins || op == movs || op == stos || op == xstore;
		const auto read = rep ? A::COND_READ : A::READ;
		const auto store = rep ? A::COND_WRITE : A::WRITE;
		if (rep) {
			if (op != xstore) {
				access[0] = write || op == lods ? store : read;
				access[1] = read;
			}
			if (!used.empty()) {
				used.front().access = op == lods ? store : read;
			}
			add_reg(width_reg(size, G::CX, G::ECX, G::RCX), A::READ_COND_WRITE);
		}
		auto address = [&](G seg, G base, A a) {
			add_mem(seg, base, G::NONE, 1, 0, rep ? M::UNKNOWN : instruction.memory_size_enum(), a, width_code(size), 0);
			add_segment(seg, read);
			if (rep) {
				add_reg(base, read);
				add_reg(base, store);
			} else add_reg(base, A::READ_WRITE);
		};
		if (op == cmps) address(ds, src, read);
		if (op != outs && op != lods) address(G::ES, dest, write ? store : read);
		if (op == outs || op == movs || op == lods) address(ds, src, read);
		if (op == xstore) {
			add_reg(G::EAX, store);
			add_reg(G::EDX, read);
		}
	}
	void command_xstore(unsigned size) { string_op(StringOp::xstore, size); }
	bool equal_regs(unsigned j) const {
		return instruction.op_kind(j) == OpKind::REGISTER && instruction.op_kind(j+1) == OpKind::REGISTER &&
		       instruction.op_register(j) == instruction.op_register(j+1);
	}
	void command_clear_rflags() {
		if (equal_regs(0)) {
			access[0] = A::WRITE;
			access[1] = A::NONE;
			used.clear();
			add_reg(instruction.op0_register(), A::WRITE);
		}
	}
	void command_clear_reg_regmem() {
		if (equal_regs(0) && instruction.mvex_reg_mem_conv() <= MvexRegMemConv::REG_SWIZZLE_NONE)
			command_clear_rflags();
	}
	void command_clear_reg_reg_regmem() {
		if (equal_regs(1) && instruction.mvex_reg_mem_conv() <= MvexRegMemConv::REG_SWIZZLE_NONE) {
			access[1] = access[2] = A::NONE;
			if (used.size() >= 2) used.resize(used.size() - 2);
		}
	}
	static G subreg(G r, G base) {
		if (r < G::AX || r > G::R15) return r;
		auto n = (unsigned(r) - unsigned(G::AX)) & 15;
		return plus_reg(base, n + (base == G::AL && n >= 4 ? 4 : 0));
	}
	void command_arpl() {
		if (used.empty()) return;
		const auto start = instruction.op0_kind() == OpKind::REGISTER ? 0 : used.size() - 1;
		for (auto j = start; j < used.size(); ++j) used[j].register_ = subreg(used[j].register_, G::AL);
	}
	void command_last_gpr(G base) {
		const auto n = instruction.op_count();
		if (!n || used.empty()) return;
		const auto op = n - 1 - (instruction.op_kind(n-1) == OpKind::IMMEDIATE8);
		if (op < n && instruction.op_kind(op) == OpKind::REGISTER)
			used.back().register_ = subreg(instruction.op_register(op), base);
	}
	void command_lea() {
		const auto dest = instruction.op0_register();
		for (std::size_t j = 1; j < used.size(); ++j) {
			auto& r = used[j].register_;
			if (dest >= G::AX && dest <= G::R15_W && r >= G::EAX) r = subreg(r, G::AX);
			if (dest >= G::EAX && dest <= G::R15_D && r >= G::RAX) r = subreg(r, G::EAX);
		}
	}
	void command_emmi(A a) {
		const auto r = instruction.op0_register();
		if (r >= G::MM0 && r <= G::MM7) add_reg(plus_reg(G::MM0, (unsigned(r)-unsigned(G::MM0)) ^ 1), a);
	}
	void command_mem_displ(int amount) {
		if (!memory.empty()) memory[0].displacement = (memory[0].displacement + amount) & address_mask(memory[0].address_size);
	}
};
} // namespace

void InstructionInfoFactory::analyze(const Instruction& instruction, InstructionInfoOptions options) noexcept {
	info_.used_registers_.clear();
	info_.used_memory_.clear();
	Analysis analysis{instruction, info_.used_registers_, info_.used_memory_, info_.op_accesses_,
	                  (options & InstructionInfoOptions::NO_REGISTER_USAGE) == InstructionInfoOptions::NONE,
	                  (options & InstructionInfoOptions::NO_MEMORY_USAGE) == InstructionInfoOptions::NONE};
	analysis.run();
}

	namespace InstructionExtensions {

		EncodingKind encoding(const Instruction& i) noexcept {
			return static_cast<EncodingKind>(data_for(i).properties & 7);
		}

		std::span<const CpuidFeature> cpuid_features(const Instruction& i) noexcept {
			const auto index = data_for(i).properties >> 24;
			return {features + offsets[index], features + offsets[index + 1]};
		}

		FlowControl flow_control(const Instruction& i) noexcept {
			return static_cast<FlowControl>((data_for(i).properties >> 20) & 15);
		}

		bool is_privileged(const Instruction& i) noexcept {
			return (data_for(i).properties & 0x80000) != 0;
		}

		bool is_stack_instruction(const Instruction& i) noexcept {
			return (data_for(i).properties & 0x40000) != 0;
		}

		bool is_save_restore_instruction(const Instruction& i) noexcept {
			return (data_for(i).properties & 0x20000) != 0;
		}

		int32_t stack_pointer_increment(const Instruction& instruction) noexcept {
			switch (instruction.code()) {
#include "stack_effects.inc"
			default: return 0;
			}
		}

		ConditionCode condition_code(const Instruction& i) noexcept {
			const auto code = i.code();
			auto select = [code](Code first, unsigned stride) {
				return static_cast<ConditionCode>(1 + (static_cast<unsigned>(code) - static_cast<unsigned>(first)) / stride);
			};
			if (is_jcc_short(i)) return select(Code::JO_REL8_16, 3);
			if (is_jcc_near(i)) return select(Code::JO_REL16, 3);
			if (code >= Code::CMOVO_R16_RM16 && code <= Code::CMOVG_R64_RM64) return select(Code::CMOVO_R16_RM16, 3);
			if (code >= Code::SETO_RM8 && code <= Code::SETG_RM8) return select(Code::SETO_RM8, 1);
			if (code >= Code::VEX_CMPOXADD_M32_R32_R32 && code <= Code::VEX_CMPNLEXADD_M64_R64_R64)
				return select(Code::VEX_CMPOXADD_M32_R32_R32, 2);
			if ((code >= Code::LOOPNE_REL8_16_CX && code <= Code::LOOPNE_REL8_64_RCX) ||
			    code == Code::VEX_KNC_JKNZD_KR_REL8_64 || code == Code::VEX_KNC_JKNZD_KR_REL32_64) return ConditionCode::NE;
			if ((code >= Code::LOOPE_REL8_16_CX && code <= Code::LOOPE_REL8_64_RCX) ||
			    code == Code::VEX_KNC_JKZD_KR_REL8_64 || code == Code::VEX_KNC_JKZD_KR_REL32_64) return ConditionCode::E;
			return ConditionCode::NONE;
		}

		bool is_string_instruction(const Instruction& instruction) noexcept {
			Code code = instruction.code();

			// MOVS, CMPS, STOS, LODS, SCAS, INS, OUTS
			if (code >= Code::MOVSB_M8_M8 && code <= Code::MOVSQ_M64_M64) return true;
			if (code >= Code::CMPSB_M8_M8 && code <= Code::CMPSQ_M64_M64) return true;
			if (code >= Code::STOSB_M8_AL && code <= Code::STOSQ_M64_RAX) return true;
			if (code >= Code::LODSB_AL_M8 && code <= Code::LODSQ_RAX_M64) return true;
			if (code >= Code::SCASB_AL_M8 && code <= Code::SCASQ_RAX_M64) return true;
			if (code >= Code::INSB_M8_DX && code <= Code::INSD_M32_DX) return true;
			if (code >= Code::OUTSB_DX_M8 && code <= Code::OUTSD_DX_M32) return true;

			return false;
		}

		// === RFLAGS Analysis ===
		RflagsBits::Value rflags_read(const Instruction& i) noexcept {
			return flag_effects(i).read;
		}

		RflagsBits::Value rflags_written(const Instruction& i) noexcept {
			return flag_effects(i).written;
		}

		RflagsBits::Value rflags_cleared(const Instruction& i) noexcept {
			return flag_effects(i).cleared;
		}

		RflagsBits::Value rflags_set(const Instruction& i) noexcept {
			return flag_effects(i).set;
		}

		RflagsBits::Value rflags_undefined(const Instruction& i) noexcept {
			return flag_effects(i).undefined;
		}

		RflagsBits::Value rflags_modified(const Instruction& i) noexcept {
			return flag_effects(i).modified;
		}

		bool is_jcc_short_or_near(const Instruction& instruction) noexcept {
			return is_jcc_short(instruction) || is_jcc_near(instruction);
		}

		bool is_jcc_near(const Instruction& instruction) noexcept {
			Code code = instruction.code();
			// Jcc NEAR (rel16/rel32)
			return (code >= Code::JO_REL16 && code <= Code::JG_REL32_64);
		}

		bool is_jcc_short(const Instruction& instruction) noexcept {
			Code code = instruction.code();
			// Jcc SHORT (rel8)
			return (code >= Code::JO_REL8_16 && code <= Code::JG_REL8_64);
		}

		bool is_jmp_short(const Instruction& instruction) noexcept {
			Code code = instruction.code();
			return code == Code::JMP_REL8_16 || code == Code::JMP_REL8_32 || code == Code::JMP_REL8_64;
		}

		bool is_jmp_near(const Instruction& instruction) noexcept {
			Code code = instruction.code();
			return code == Code::JMP_REL16 || code == Code::JMP_REL32_32 || code == Code::JMP_REL32_64;
		}

		bool is_jmp_short_or_near(const Instruction& instruction) noexcept {
			return is_jmp_short(instruction) || is_jmp_near(instruction);
		}

		bool is_jmp_far(const Instruction& instruction) noexcept {
			Code code = instruction.code();
			return code == Code::JMP_PTR1616 || code == Code::JMP_PTR1632;
		}

		bool is_call_near(const Instruction& instruction) noexcept {
			Code code = instruction.code();
			return code == Code::CALL_REL16 || code == Code::CALL_REL32_32 || code == Code::CALL_REL32_64;
		}

		bool is_call_far(const Instruction& instruction) noexcept {
			Code code = instruction.code();
			return code == Code::CALL_PTR1616 || code == Code::CALL_PTR1632;
		}

		bool is_jmp_near_indirect(const Instruction& instruction) noexcept {
			Code code = instruction.code();
			return code >= Code::JMP_RM16 && code <= Code::JMP_RM64;
		}

		bool is_jmp_far_indirect(const Instruction& instruction) noexcept {
			Code code = instruction.code();
			return code >= Code::JMP_M1616 && code <= Code::JMP_M1664;
		}

		bool is_call_near_indirect(const Instruction& instruction) noexcept {
			Code code = instruction.code();
			return code >= Code::CALL_RM16 && code <= Code::CALL_RM64;
		}

		bool is_call_far_indirect(const Instruction& instruction) noexcept {
			Code code = instruction.code();
			return code >= Code::CALL_M1616 && code <= Code::CALL_M1664;
		}

		bool is_jcx_short(const Instruction& instruction) noexcept {
			Code code = instruction.code();
			return code == Code::JCXZ_REL8_16 || code == Code::JCXZ_REL8_32 ||
				code == Code::JECXZ_REL8_16 || code == Code::JECXZ_REL8_32 || code == Code::JECXZ_REL8_64 ||
				code == Code::JRCXZ_REL8_16 || code == Code::JRCXZ_REL8_64;
		}

		bool is_loopcc(const Instruction& instruction) noexcept {
			Code code = instruction.code();
			return code >= Code::LOOPNE_REL8_16_CX && code <= Code::LOOPE_REL8_64_RCX;
		}

		bool is_loop(const Instruction& instruction) noexcept {
			Code code = instruction.code();
			return code >= Code::LOOP_REL8_16_CX && code <= Code::LOOP_REL8_64_RCX;
		}

		// === Branch Manipulation ===

		void negate_condition_code(Instruction& instruction) noexcept {
			Code new_code = negate_condition_code(instruction.code());
			instruction.set_code(new_code);
		}

		bool to_short_branch(Instruction& instruction) noexcept {
			Code new_code = to_short_branch(instruction.code());
			if (new_code != instruction.code()) {
				instruction.set_code(new_code);
				return true;
			}
			return false;
		}

		bool to_near_branch(Instruction& instruction) noexcept {
			Code new_code = to_near_branch(instruction.code());
			if (new_code != instruction.code()) {
				instruction.set_code(new_code);
				return true;
			}
			return false;
		}

		Code negate_condition_code(Code code) noexcept {
			// Adjacent conditions are inverses. Preserve the operand width within each group.
			auto invert = [code](Code first, unsigned widths) {
				auto n = unsigned(code) - unsigned(first);
				return Code(unsigned(first) + ((n / widths) ^ 1u) * widths + n % widths);
			};
			if (code >= Code::JO_REL16 && code <= Code::JG_REL32_64) return invert(Code::JO_REL16, 3);
			if (code >= Code::JO_REL8_16 && code <= Code::JG_REL8_64) return invert(Code::JO_REL8_16, 3);
			if (code >= Code::CMOVO_R16_RM16 && code <= Code::CMOVG_R64_RM64) return invert(Code::CMOVO_R16_RM16, 3);
			if (code >= Code::SETO_RM8 && code <= Code::SETG_RM8) return invert(Code::SETO_RM8, 1);
			if (code >= Code::LOOPNE_REL8_16_CX && code <= Code::LOOPE_REL8_64_RCX)
				return invert(Code::LOOPNE_REL8_16_CX, 7);
			if (code >= Code::VEX_CMPOXADD_M32_R32_R32 && code <= Code::VEX_CMPNLEXADD_M64_R64_R64)
				return invert(Code::VEX_CMPOXADD_M32_R32_R32, 2);
			if (code >= Code::VEX_KNC_JKZD_KR_REL8_64 && code <= Code::VEX_KNC_JKNZD_KR_REL8_64)
				return invert(Code::VEX_KNC_JKZD_KR_REL8_64, 1);
			if (code >= Code::VEX_KNC_JKZD_KR_REL32_64 && code <= Code::VEX_KNC_JKNZD_KR_REL32_64)
				return invert(Code::VEX_KNC_JKZD_KR_REL32_64, 1);
			return code;
		}

		Code to_short_branch(Code code) noexcept {
			if (code >= Code::JO_REL16 && code <= Code::JG_REL32_64)
				return Code(unsigned(code) - unsigned(Code::JO_REL16) + unsigned(Code::JO_REL8_16));
			if (code >= Code::JMP_REL16 && code <= Code::JMP_REL32_64)
				return Code(unsigned(code) - unsigned(Code::JMP_REL16) + unsigned(Code::JMP_REL8_16));
			if (code == Code::VEX_KNC_JKZD_KR_REL32_64) return Code::VEX_KNC_JKZD_KR_REL8_64;
			if (code == Code::VEX_KNC_JKNZD_KR_REL32_64) return Code::VEX_KNC_JKNZD_KR_REL8_64;
			return code;
		}

		Code to_near_branch(Code code) noexcept {
			if (code >= Code::JO_REL8_16 && code <= Code::JG_REL8_64)
				return Code(unsigned(code) - unsigned(Code::JO_REL8_16) + unsigned(Code::JO_REL16));
			if (code >= Code::JMP_REL8_16 && code <= Code::JMP_REL8_64)
				return Code(unsigned(code) - unsigned(Code::JMP_REL8_16) + unsigned(Code::JMP_REL16));
			if (code == Code::VEX_KNC_JKZD_KR_REL8_64) return Code::VEX_KNC_JKZD_KR_REL32_64;
			if (code == Code::VEX_KNC_JKNZD_KR_REL8_64) return Code::VEX_KNC_JKNZD_KR_REL32_64;
			return code;
		}

		size_t get_operand_size(Register reg) noexcept {
			switch (reg) {
				// 8-bit registers
			case Register::AL: case Register::BL: case Register::CL: case Register::DL:
			case Register::AH: case Register::BH: case Register::CH: case Register::DH:
			case Register::SIL: case Register::DIL: case Register::BPL: case Register::SPL:
			case Register::R8_L: case Register::R9_L: case Register::R10_L: case Register::R11_L:
			case Register::R12_L: case Register::R13_L: case Register::R14_L: case Register::R15_L:
				return 1;

				// 16-bit registers
			case Register::AX: case Register::BX: case Register::CX: case Register::DX:
			case Register::SI: case Register::DI: case Register::BP: case Register::SP:
			case Register::R8_W: case Register::R9_W: case Register::R10_W: case Register::R11_W:
			case Register::R12_W: case Register::R13_W: case Register::R14_W: case Register::R15_W:
				return 2;

				// 32-bit registers
			case Register::EAX: case Register::EBX: case Register::ECX: case Register::EDX:
			case Register::ESI: case Register::EDI: case Register::EBP: case Register::ESP:
			case Register::R8_D: case Register::R9_D: case Register::R10_D: case Register::R11_D:
			case Register::R12_D: case Register::R13_D: case Register::R14_D: case Register::R15_D:
			case Register::EIP:
				return 4;

				// 64-bit registers
			case Register::RAX: case Register::RBX: case Register::RCX: case Register::RDX:
			case Register::RSI: case Register::RDI: case Register::RBP: case Register::RSP:
			case Register::R8: case Register::R9: case Register::R10: case Register::R11:
			case Register::R12: case Register::R13: case Register::R14: case Register::R15:
			case Register::RIP:
				return 8;

				// XMM registers
			case Register::XMM0: case Register::XMM1: case Register::XMM2: case Register::XMM3:
			case Register::XMM4: case Register::XMM5: case Register::XMM6: case Register::XMM7:
			case Register::XMM8: case Register::XMM9: case Register::XMM10: case Register::XMM11:
			case Register::XMM12: case Register::XMM13: case Register::XMM14: case Register::XMM15:
			case Register::XMM16: case Register::XMM17: case Register::XMM18: case Register::XMM19:
			case Register::XMM20: case Register::XMM21: case Register::XMM22: case Register::XMM23:
			case Register::XMM24: case Register::XMM25: case Register::XMM26: case Register::XMM27:
			case Register::XMM28: case Register::XMM29: case Register::XMM30: case Register::XMM31:
				return 16;

				// Control/debug registers
			case Register::CR0: case Register::CR2: case Register::CR3: case Register::CR4: case Register::CR8:
			case Register::DR0: case Register::DR1: case Register::DR2: case Register::DR3:
			case Register::DR4: case Register::DR5: case Register::DR6: case Register::DR7:
				return 8;

				// Segment registers
			case Register::CS: case Register::DS: case Register::ES: case Register::FS:
			case Register::GS: case Register::SS:
				return 2;

			default:
				return 0;
			}
		}

		size_t get_operand_size_at_index(Instruction* instr, size_t operand_index) noexcept {
			if (!instr || operand_index >= instr->op_count()) return 0;
			switch (instr->op_kind(uint32_t(operand_index))) {
			case OpKind::REGISTER:
				return get_operand_size(instr->op_register(uint32_t(operand_index)));
			case OpKind::MEMORY:
				return static_cast<size_t>(instr->memory_size());
			case OpKind::IMMEDIATE8:
			case OpKind::IMMEDIATE8_2ND:
				return 1;
			case OpKind::IMMEDIATE16:
			case OpKind::IMMEDIATE8TO16:
			case OpKind::NEAR_BRANCH16:
			case OpKind::FAR_BRANCH16:
				return 2;
			case OpKind::IMMEDIATE32:
			case OpKind::IMMEDIATE8TO32:
			case OpKind::NEAR_BRANCH32:
			case OpKind::FAR_BRANCH32:
				return 4;
			case OpKind::IMMEDIATE8TO64:
			case OpKind::IMMEDIATE64:
			case OpKind::NEAR_BRANCH64:
				return 8;
			default:
				return 8;
			}
		}

	} // namespace InstructionExtensions

} // namespace iced_x86

namespace iced_x86 {
std::optional<bool> Instruction::vsib() const noexcept {
    switch(vsib_size(code())) {
    case 4:return false;
    case 8:return true;
    default:return {};
    }
}

std::optional<uint64_t> UsedMemory::virtual_address(size_t element,const RegisterValueProvider& read) const {
    uint64_t offset=displacement;
    if (base!=Register::NONE) {
        auto value=read(base,0,0);
        if (!value) return {};
        offset+=*value;
    }
    if (index!=Register::NONE) {
        auto value=read(index,element,vsib_size);
        if (!value) return {};
        uint64_t lane=vsib_size==4?uint64_t(int32_t(*value)):*value;
        offset+=lane*scale;
    }
    offset&=address_mask(address_size);
    if (segment!=Register::NONE) {
        auto value=read(segment,0,0);
        if (!value) return {};
        offset+=*value;
    }
    return offset;
}

std::optional<uint64_t> Instruction::virtual_address(uint32_t operand,size_t element,const RegisterValueProvider& read) const {
    if (operand>=5) return {};
    auto kind=op_kind(operand);
    if (kind<OpKind::MEMORY_SEG_SI) return 0;
    UsedMemory mem;
    mem.segment=memory_segment();
    if (kind!=OpKind::MEMORY) {
        constexpr Register bases[]={Register::SI,Register::ESI,Register::RSI,Register::DI,Register::EDI,Register::RDI,
                                    Register::DI,Register::EDI,Register::RDI};
        mem.base=bases[unsigned(kind)-unsigned(OpKind::MEMORY_SEG_SI)];
        if (kind>=OpKind::MEMORY_ESDI) mem.segment=Register::ES;
        mem.address_size=address_width(mem.base,Register::NONE,0,code_size());
    } else {
        const auto flags=data_for(*this).operands;
        mem.address_size=address_width(memory_base(),memory_index(),memory_displ_size(),code_size());
        if (flags&0x80000000U) mem.segment=Register::NONE;
        if (memory_base()!=Register::RIP && memory_base()!=Register::EIP) mem.base=memory_base();
        // MIB and AMX use the index as metadata or stride, not as an address term.
        if (code()!=Code::BNDLDX_BND_MIB && code()!=Code::BNDSTX_MIB_BND &&
            !(code()>=Code::VEX_TILELOADDT1_TMM_SIBMEM && code()<=Code::VEX_TILELOADD_TMM_SIBMEM))
            mem.index=memory_index();
        mem.scale=memory_index_scale();
        mem.displacement=memory_displacement64();
        mem.vsib_size=vsib_size(code());
        if (code()>=Code::MVEX_VLOADUNPACKHD_ZMM_K1_MT && code()<=Code::MVEX_VPACKSTOREHPD_MT_K1_ZMM)
            mem.displacement-=0x40;
    }
    return mem.virtual_address(mem.vsib_size?element:0,read);
}
} // namespace iced_x86
