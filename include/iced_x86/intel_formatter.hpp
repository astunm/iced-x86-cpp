// SPDX-License-Identifier: MIT
// Copyright (C) 2018-present iced project and contributors
#pragma once
#include "formatter.hpp"

namespace iced_x86 {
class IntelFormatter : public Formatter {
public:
  IntelFormatter();
  explicit IntelFormatter(const FormatterOptions& options)
      : Formatter(internal::Dialect::Intel,options) {}
  IntelFormatter(SymbolResolver* resolver, FormatterOptionsProvider* provider)
      : IntelFormatter(resolver) { set_options_provider(provider); }
  explicit IntelFormatter(SymbolResolver* resolver) : IntelFormatter() { set_symbol_resolver(resolver); }
  IntelFormatter(const FormatterOptions& options, SymbolResolver* resolver)
      : Formatter(internal::Dialect::Intel,options,resolver) {}
};
} // namespace iced_x86
