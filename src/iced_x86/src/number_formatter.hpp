// SPDX-License-Identifier: MIT
// Copyright (C) 2018-present iced project and contributors
#pragma once
#include "iced_x86/formatter_options.hpp"
#include <charconv>

namespace iced_x86::internal {
inline std::string format_unsigned(const FormatterOptions &o, uint64_t value, unsigned pad_bits) {
    std::string_view prefix, suffix;
    unsigned radix, group, width;
    switch (o.number_base()) {
    case NumberBase::BINARY:
        radix = 2;
        group = o.binary_digit_group_size();
        width = pad_bits;
        prefix = o.binary_prefix();
        suffix = o.binary_suffix();
        break;
    case NumberBase::OCTAL:
        radix = 8;
        group = o.octal_digit_group_size();
        width = (pad_bits + 2) / 3;
        prefix = o.octal_prefix();
        suffix = o.octal_suffix();
        break;
    case NumberBase::HEXADECIMAL:
        if (value >= 10 || !o.small_hex_numbers_in_decimal()) {
            radix = 16;
            group = o.hex_digit_group_size();
            width = (pad_bits + 3) / 4;
            prefix = o.hex_prefix();
            suffix = o.hex_suffix();
            break;
        }
        [[fallthrough]];
    default:
        radix = 10;
        group = o.decimal_digit_group_size();
        width = 0;
        prefix = o.decimal_prefix();
        suffix = o.decimal_suffix();
        break;
    }
    char buffer[64];
    auto result = std::to_chars(buffer, buffer + sizeof(buffer), value, radix);
    std::string text(buffer, result.ptr);
    if (radix == 16 && o.uppercase_hex())
        for (auto &c : text)
            if (c >= 'a' && c <= 'f')
                c -= 32;
    if (width > text.size())
        text.insert(0, width - text.size(), '0');
    if (radix == 16 && o.add_leading_zero_to_hex_numbers() && prefix.empty() && text.front() > '9')
        text.insert(0, 1, '0');
    if (radix == 8 && prefix == "0") {
        prefix = {};
        if (text.front() != '0')
            text.insert(0, 1, '0');
    }
    if (group && !o.digit_separator().empty())
        for (auto n = text.size(); n > group; n -= group)
            text.insert(n - group, o.digit_separator());
    return std::string(prefix) + text + std::string(suffix);
}
} // namespace iced_x86::internal
