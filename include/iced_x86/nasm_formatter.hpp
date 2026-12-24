// SPDX-License-Identifier: MIT
// Copyright (C) 2018-present iced project and contributors
#pragma once
#include "formatter.hpp"

namespace iced_x86 {
class NasmFormatter : public Formatter {
public:
  NasmFormatter();
  explicit NasmFormatter(const FormatterOptions& options)
      : Formatter(internal::Dialect::Nasm,options) {}
  NasmFormatter(SymbolResolver* resolver, FormatterOptionsProvider* provider)
      : NasmFormatter(resolver) { set_options_provider(provider); }
  explicit NasmFormatter(SymbolResolver* resolver) : NasmFormatter() { set_symbol_resolver(resolver); }
  NasmFormatter(const FormatterOptions& options, SymbolResolver* resolver)
      : Formatter(internal::Dialect::Nasm,options,resolver) {}
};
} // namespace iced_x86
