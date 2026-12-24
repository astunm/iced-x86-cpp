// SPDX-License-Identifier: MIT
// Copyright (C) 2018-present iced project and contributors
#pragma once
#include "iced_x86/formatter.hpp"
#include "iced_x86/formatter_output.hpp"
#include "iced_x86/symbol_resolver.hpp"
namespace iced_x86::internal {
std::string_view dialect_register(Dialect, Register, bool);
void write_dialect(Dialect, const Instruction &, const FormatterOptions &, FormatterOutput &,
                   SymbolResolver *);
} // namespace iced_x86::internal
