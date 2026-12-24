// SPDX-License-Identifier: MIT
// Copyright (C) 2018-present iced project and contributors
#include "iced_x86/fast_formatter.hpp"
#include "dialects.hpp"

namespace iced_x86 {
namespace {
struct FastOutput final : FormatterOutput {
    FastStringOutput &buffer;
    explicit FastOutput(FastStringOutput &output) : buffer(output) {}
    void write(std::string_view value, FormatterTextKind) override { buffer.append(value); }
};
} // namespace

void FastFormatter::format(const Instruction &i, FastStringOutput &output) {
    FormatterOptions options;
    options.set_space_after_operand_separator(options_.space_after_operand_separator());
    options.set_rip_relative_addresses(options_.rip_relative_addresses());
    options.set_use_pseudo_ops(options_.use_pseudo_ops());
    options.set_show_symbol_address(options_.show_symbol_address());
    options.set_always_show_segment_register(options_.always_show_segment_register());
    if (options_.always_show_memory_size())
        options.set_show_memory_size(true);
    options.set_uppercase_hex(options_.uppercase_hex());
    options.set_small_hex_numbers_in_decimal(false);
    options.set_branch_leading_zeros(false);
    if (options_.use_hex_prefix()) {
        options.set_hex_prefix("0x");
        options.set_hex_suffix("");
    }
    FastOutput adapter(output);
    internal::write_dialect(internal::Dialect::Fast, i, options, adapter, symbol_resolver_);
}

std::string FastFormatter::format_to_string(const Instruction &i) {
    FastStringOutput output;
    format(i, output);
    return std::string(output.view());
}
} // namespace iced_x86
