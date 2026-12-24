// SPDX-License-Identifier: MIT
// Copyright (C) 2018-present iced project and contributors
#pragma once
#include "formatter.hpp"

namespace iced_x86 {
class GasFormatter : public Formatter {
public:
  GasFormatter();
  explicit GasFormatter(const FormatterOptions& options)
      : Formatter(internal::Dialect::Gas,options) {}
  GasFormatter(SymbolResolver* resolver, FormatterOptionsProvider* provider)
      : GasFormatter(resolver) { set_options_provider(provider); }
  explicit GasFormatter(SymbolResolver* resolver) : GasFormatter() { set_symbol_resolver(resolver); }
  GasFormatter(const FormatterOptions& options, SymbolResolver* resolver)
      : Formatter(internal::Dialect::Gas,options,resolver) {}

  bool naked_registers() const noexcept { return options_.gas_naked_registers(); }
  void set_naked_registers(bool value) noexcept { options_.set_gas_naked_registers(value); }
  std::string format_register(Register r) const { return std::string(Formatter::format_register(r)); }
};
} // namespace iced_x86
