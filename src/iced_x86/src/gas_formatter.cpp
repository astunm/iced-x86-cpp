// SPDX-License-Identifier: MIT
// Copyright (C) 2018-present iced project and contributors
#include "iced_x86/gas_formatter.hpp"

namespace iced_x86 {
GasFormatter::GasFormatter() : Formatter(internal::Dialect::Gas, FormatterOptions::with_gas()) {}
} // namespace iced_x86
