// SPDX-License-Identifier: MIT
// Copyright (C) 2018-present iced project and contributors
#include "iced_x86/block_encoder.hpp"
#include "iced_x86/instruction_info.hpp"
#include <algorithm>
#include <format>
#include <unordered_map>

namespace iced_x86 {
namespace {
using namespace InstructionExtensions;
using namespace BlockEncoderOptions;

enum class Kind { plain, ip_memory, call, jump, conditional, counter, transaction };
enum class Form { original, compact, expanded, indirect };

struct Item {
    Instruction original;
    Kind kind = Kind::plain;
    Form form = Form::original;
    uint64_t ip = 0;
    uint64_t target = 0;
    const Item *owner = nullptr;
    size_t block = 0;
    unsigned size = 0, compact = 0, expanded = 0, native = 0;
    Code native_code = Code::INVALID;
    bool done = false;

    uint64_t address() const { return owner ? owner->ip : target; }
};

struct Layout {
    uint64_t rip;
    std::vector<Item> items;
};

// Each group has two CX, three ECX and two RCX forms. Keep the counter
// width when replacing an operand-size override with a native short branch.
Code native_counter(Code code, unsigned bits) {
    unsigned offset = unsigned(code) - unsigned(Code::LOOPNE_REL8_16_CX);
    unsigned group = unsigned(code) - offset % 7;
    unsigned n = offset % 7;
    if (n < 2)
        return Code(group + (bits == 16 ? 0 : 1));
    if (n < 5)
        return Code(group + (bits == 16 ? 2 : bits == 32 ? 3 : 4));
    return Code(group + (bits == 16 ? 5 : 6));
}

Kind classify(const Instruction &i, unsigned bits) {
    if (bits == 64 && i.is_ip_rel_memory_operand())
        return Kind::ip_memory;
    if (is_call_near(i))
        return Kind::call;
    if (is_jmp_short_or_near(i))
        return Kind::jump;
    if (is_jcc_short_or_near(i) || i.code() == Code::VEX_KNC_JKZD_KR_REL8_64 ||
        i.code() == Code::VEX_KNC_JKNZD_KR_REL8_64 || i.code() == Code::VEX_KNC_JKZD_KR_REL32_64 ||
        i.code() == Code::VEX_KNC_JKNZD_KR_REL32_64)
        return Kind::conditional;
    if (is_loop(i) || is_loopcc(i) || is_jcx_short(i))
        return Kind::counter;
    if (i.code() == Code::XBEGIN_REL16 || i.code() == Code::XBEGIN_REL32)
        return Kind::transaction;
    return Kind::plain;
}

void measure(Item &item, Encoder &encoder, unsigned bits, bool fix) {
    Instruction temp = item.original;
    auto measure_code = [&](Code code) -> unsigned {
        temp.set_code(code);
        encoder.set_buffer({});
        return static_cast<unsigned>(encoder.encode(temp, 0).value_or(15));
    };
    item.kind = classify(temp, bits);
    auto code = temp.code();
    if (item.kind == Kind::plain) {
        item.size = measure_code(code);
        item.done = true;
        return;
    }
    if (item.kind == Kind::ip_memory) {
        item.target = temp.ip_rel_memory_address();
        temp.set_memory_displacement64(0);
        temp.set_memory_base(Register::RIP);
        item.compact = measure_code(code);
        temp.set_memory_base(Register::EIP);
        item.size = item.expanded = measure_code(code);
        return;
    }
    // A temporary target is for sizing only. Retain the real target even
    // when the caller has requested that we preserve the original form.
    item.target = temp.near_branch_target();
    temp.set_near_branch64(0);
    if (!fix) {
        item.size = measure_code(code);
        item.done = true;
        return;
    }
    switch (item.kind) {
    case Kind::call:
        item.expanded = measure_code(code);
        item.size = bits == 64 ? std::max(item.expanded, 6u) : item.expanded;
        break;
    case Kind::conditional:
    case Kind::jump: {
        item.compact = measure_code(to_short_branch(code));
        item.expanded = measure_code(to_near_branch(code));
        unsigned indirect = item.kind == Kind::jump ? 6 : temp.op_count() == 2 ? 11 : 8;
        item.size = bits == 64 ? std::max(item.expanded, indirect) : item.expanded;
        break;
    }
    case Kind::counter:
        item.compact = measure_code(code);
        item.native_code = native_counter(code, bits);
        item.native = measure_code(item.native_code);
        item.expanded = item.native + 2 + (bits == 16 ? 3 : 5);
        item.size = std::max(item.compact, bits == 64 ? item.native + 8 : item.expanded);
        break;
    case Kind::transaction:
        item.compact = measure_code(Code::XBEGIN_REL16);
        item.size = item.expanded = measure_code(Code::XBEGIN_REL32);
        break;
    default:
        break;
    }
}

bool fits32(int64_t d) {
    return d >= INT32_MIN && d <= INT32_MAX;
}

void optimize(Item &item, unsigned bits, uint64_t gained) {
    bool local = item.owner && item.owner->block == item.block;
    auto distance = [&](unsigned size) {
        uint64_t delta = item.address() - (item.ip + size);
        // Forward targets still have their previous offsets in this pass.
        if (local && int64_t(delta) >= 0)
            delta -= gained;
        return int64_t(delta);
    };
    auto select = [&](Form form, unsigned size, bool done) {
        item.form = form;
        item.size = size;
        item.done = done;
    };
    int64_t d = distance(item.compact);
    if (item.kind == Kind::ip_memory) {
        if (local || fits32(d))
            select(Form::compact, item.compact, true);
        else if (item.address() <= UINT32_MAX)
            select(Form::expanded, item.expanded, true);
        else
            item.form = Form::indirect;
        return;
    }
    if (item.kind == Kind::transaction) {
        if (d >= INT16_MIN && d <= INT16_MAX)
            select(Form::compact, item.compact, true);
        else
            select(Form::expanded, item.expanded, false);
        return;
    }
    if (bits == 16)
        d = int16_t(d);
    if (bits == 32)
        d = int32_t(d);
    if (item.kind != Kind::call && d >= INT8_MIN && d <= INT8_MAX) {
        select(Form::compact, item.compact, true);
    } else if (bits != 64 || local || fits32(distance(item.expanded))) {
        select(Form::expanded, item.expanded, item.kind == Kind::call);
    } else {
        item.form = Form::indirect;
    }
}

std::expected<BlockEncoderResult, std::string> emit(const Layout &block, unsigned bits, uint32_t options) {
    BlockEncoderResult result;
    result.rip = block.rip;
    auto &bytes = result.code_buffer;
    auto end = block.rip;
    for (const auto &item : block.items)
        end += item.size;
    const auto pool = (end + 7) & ~uint64_t(7);
    std::vector<uint64_t> targets;
    Encoder encoder(bits);
    for (const auto &item : block.items) {
        const auto start = bytes.size();
        const auto target = item.address();
        Instruction i = item.original;
        ConstantOffsets offsets{};
        const bool indirect = item.form == Form::indirect;
        const bool compact = item.form == Form::compact;
        const bool counter = item.kind == Kind::counter && !compact && item.form != Form::original;
        const bool rewritten = counter || indirect;
        auto append = [&](const Instruction &instr) -> std::expected<void, std::string> {
            auto n = encoder.encode(instr, block.rip + bytes.size());
            if (!n)
                return std::unexpected(n.error().message);
            if (!rewritten)
                offsets = encoder.get_constant_offsets();
            auto data = encoder.take_buffer();
            bytes.insert(bytes.end(), data.begin(), data.end());
            return {};
        };
        if (item.kind == Kind::ip_memory) {
            if (indirect)
                return std::unexpected("IP-relative memory operand is out of range");
            i.set_memory_base(compact ? Register::RIP : Register::EIP);
            i.set_memory_displacement64(target);
        } else if (item.kind != Kind::plain) {
            if (counter) {
                // Take the counter branch to a jump, otherwise skip over it.
                Instruction first{};
                first.set_code(item.native_code);
                first.set_op0_kind(bits == 16   ? OpKind::NEAR_BRANCH16
                                   : bits == 32 ? OpKind::NEAR_BRANCH32
                                                : OpKind::NEAR_BRANCH64);
                first.set_near_branch64(item.ip + item.native + 2);
                if (auto r = append(first); !r)
                    return std::unexpected(r.error());
                bytes.push_back(0xEB);
                bytes.push_back(indirect ? 6 : bits == 16 ? 3 : 5);
                i = first;
                i.set_code(bits == 16   ? Code::JMP_REL16
                           : bits == 32 ? Code::JMP_REL32_32
                                        : Code::JMP_REL32_64);
            } else if (indirect && item.kind == Kind::conditional) {
                Instruction inverse{};
                auto code = to_short_branch(negate_condition_code(i.code()));
                if (i.op_count() == 2) {
                    inverse.set_op0_register(i.op0_register());
                    inverse.set_op1_kind(OpKind::NEAR_BRANCH64);
                } else {
                    unsigned cc = (unsigned(code) - unsigned(Code::JO_REL8_16)) / 3;
                    code = Code(unsigned(Code::JO_REL8_64) + cc * 3);
                    inverse.set_op0_kind(OpKind::NEAR_BRANCH64);
                }
                inverse.set_code(code);
                inverse.set_near_branch64(item.ip + (i.op_count() == 2 ? 11 : 8));
                if (auto r = append(inverse); !r)
                    return std::unexpected(r.error());
            } else if (item.form != Form::original) {
                if (item.kind == Kind::transaction)
                    i.set_code(compact ? Code::XBEGIN_REL16 : Code::XBEGIN_REL32);
                else
                    i.set_code(compact ? to_short_branch(i.code()) : to_near_branch(i.code()));
            }
            i.set_near_branch64(target);
        }
        if (indirect) {
            uint64_t slot = pool + targets.size() * 8;
            targets.push_back(target);
            i = Instruction{};
            i.set_code(item.kind == Kind::call ? Code::CALL_RM64 : Code::JMP_RM64);
            i.set_op0_kind(OpKind::MEMORY);
            i.set_memory_base(Register::RIP);
            i.set_memory_displ_size(8);
            i.set_memory_displacement64(slot);
        }
        if (auto r = append(i); !r)
            return std::unexpected(r.error());
        if (indirect && bytes.size() < start + item.size)
            bytes.resize(start + item.size, 0x90);
        if (bytes.size() - start != item.size)
            return std::unexpected("Inconsistent encoded instruction length");
        if (options & RETURN_NEW_INSTRUCTION_OFFSETS)
            result.new_instruction_offsets.push_back(rewritten ? UINT32_MAX : uint32_t(start));
        if (options & RETURN_CONSTANT_OFFSETS)
            result.constant_offsets.push_back(offsets);
    }
    if (!targets.empty())
        bytes.insert(bytes.end(), size_t(pool - end), 0xCC);
    for (uint64_t address : targets) {
        if (options & RETURN_RELOC_INFOS)
            result.reloc_infos.emplace_back(RelocKind::OFFSET64, block.rip + bytes.size());
        for (unsigned shift = 0; shift < 64; shift += 8)
            bytes.push_back(uint8_t(address >> shift));
    }
    return result;
}
} // namespace

std::expected<BlockEncoderResult, std::string> BlockEncoder::encode(uint32_t bits,
                                                                    std::span<const Instruction> instructions,
                                                                    uint64_t rip, uint32_t options) noexcept {
    return encode(bits, InstructionBlock(instructions, rip), options);
}

std::expected<BlockEncoderResult, std::string>
BlockEncoder::encode(uint32_t bits, const InstructionBlock &block, uint32_t options) noexcept {
    auto results = encode(bits, std::span(&block, 1), options);
    if (!results)
        return std::unexpected(results.error());
    return std::move(results->front());
}

std::expected<std::vector<BlockEncoderResult>, std::string>
BlockEncoder::encode(uint32_t bits, std::span<const InstructionBlock> blocks, uint32_t options) noexcept {
    if (bits != 16 && bits != 32 && bits != 64)
        return std::unexpected("Invalid bitness");
    Encoder encoder(bits);
    std::vector<Layout> layouts;
    for (const auto &block : blocks) {
        auto &layout = layouts.emplace_back(block.rip, std::vector<Item>{});
        uint64_t ip = block.rip;
        layout.items.reserve(block.instructions.size());
        for (auto &instruction : block.instructions) {
            auto &item = layout.items.emplace_back(instruction);
            item.block = layouts.size() - 1;
            measure(item, encoder, bits, !(options & DONT_FIX_BRANCHES));
            item.ip = ip;
            ip += item.size;
        }
    }
    std::stable_sort(layouts.begin(), layouts.end(), [](auto &a, auto &b) { return a.rip < b.rip; });
    // Link by original IP across all input blocks. Multiple instructions
    // without an assigned IP make address zero ambiguous.
    std::unordered_map<uint64_t, const Item *> labels;
    for (auto &layout : layouts)
        for (auto &item : layout.items) {
            auto ip = item.original.ip();
            if (!labels.emplace(ip, &item).second) {
                if (ip)
                    return std::unexpected(std::format("Multiple instructions with the same IP: 0x{:X}", ip));
                labels[0] = nullptr;
            }
        }
    for (auto &layout : layouts)
        for (auto &item : layout.items) {
            if (auto it = labels.find(item.target); it != labels.end())
                item.owner = it->second;
        }
    // Start from the largest encodings. Recompute all addresses after each
    // shrinking pass, including the addresses of cross-block destinations.
    for (unsigned pass = 0; pass < 5; ++pass) {
        bool changed = false;
        for (auto &layout : layouts) {
            uint64_t ip = layout.rip, gained = 0;
            for (auto &item : layout.items) {
                item.ip = ip;
                unsigned previous = item.size;
                if (!item.done)
                    optimize(item, bits, gained);
                if (item.size > previous)
                    return std::unexpected("Branch grew during optimization");
                gained += previous - item.size;
                ip += item.size;
            }
            changed |= gained != 0;
        }
        if (!changed)
            break;
    }
    std::vector<BlockEncoderResult> results;
    for (const auto &layout : layouts) {
        auto result = emit(layout, bits, options);
        if (!result)
            return std::unexpected(result.error());
        results.push_back(std::move(*result));
    }
    return results;
}
} // namespace iced_x86
