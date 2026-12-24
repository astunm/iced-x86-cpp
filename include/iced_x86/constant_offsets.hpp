// SPDX-License-Identifier: MIT
// Copyright (C) 2018-present iced project and contributors
#pragma once
#include <cstdint>

namespace iced_x86 {
/// @brief Constant offsets in an encoded or decoded instruction.
struct ConstantOffsets {
    uint8_t displacement_offset = 0;
    uint8_t displacement_size = 0;
    uint8_t immediate_offset = 0;
    uint8_t immediate_size = 0;
    uint8_t immediate_offset2 = 0;
    uint8_t immediate_size2 = 0;

    /// @brief Checks if there's a displacement.
    [[nodiscard]] constexpr bool has_displacement() const noexcept { return displacement_size != 0; }

    /// @brief Checks if there's an immediate.
    [[nodiscard]] constexpr bool has_immediate() const noexcept { return immediate_size != 0; }

    /// @brief Checks if there's a second immediate.
    [[nodiscard]] constexpr bool has_immediate2() const noexcept { return immediate_size2 != 0; }
};

} // namespace iced_x86
