// SPDX-License-Identifier: MIT
// Copyright (C) 2018-present iced project and contributors
#pragma once
#include "formatter.hpp"

namespace iced_x86 {
class MasmFormatter : public Formatter {
public:
  MasmFormatter();
  explicit MasmFormatter(const FormatterOptions& options)
      : Formatter(internal::Dialect::Masm,options) {}
  MasmFormatter(SymbolResolver* resolver, FormatterOptionsProvider* provider)
      : MasmFormatter(resolver) { set_options_provider(provider); }
  explicit MasmFormatter(SymbolResolver* resolver) : MasmFormatter() { set_symbol_resolver(resolver); }
  MasmFormatter(const FormatterOptions& options, SymbolResolver* resolver)
      : Formatter(internal::Dialect::Masm,options,resolver) {}
};
} // namespace iced_x86
