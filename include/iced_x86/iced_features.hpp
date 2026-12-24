// SPDX-License-Identifier: MIT
// Copyright (C) 2018-present iced project and contributors
#pragma once

namespace iced_x86 {
/// Features compiled into the CMake library.
struct IcedFeatures {
    static constexpr bool has_gas() noexcept { return true; }
    static constexpr bool has_intel() noexcept { return true; }
    static constexpr bool has_masm() noexcept { return true; }
    static constexpr bool has_nasm() noexcept { return true; }
    static constexpr bool has_fast_fmt() noexcept { return true; }
    static constexpr bool has_decoder() noexcept { return true; }
    static constexpr bool has_encoder() noexcept { return true; }
    static constexpr bool has_block_encoder() noexcept { return true; }
    static constexpr bool has_op_code_info() noexcept { return true; }
    static constexpr bool has_instruction_info() noexcept { return true; }
};
} // namespace iced_x86
