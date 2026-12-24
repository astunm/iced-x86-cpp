// SPDX-License-Identifier: MIT
// Copyright (C) 2018-present iced project and contributors
#include "iced_x86/masm_formatter.hpp"

namespace iced_x86 {
MasmFormatter::MasmFormatter() : Formatter(internal::Dialect::Masm) {}
} // namespace iced_x86
