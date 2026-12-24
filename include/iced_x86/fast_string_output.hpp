// SPDX-License-Identifier: MIT
// Copyright (C) 2018-present iced project and contributors

#pragma once
#ifndef ICED_X86_FAST_STRING_OUTPUT_HPP
#define ICED_X86_FAST_STRING_OUTPUT_HPP

#include <string>
#include <string_view>
#include <cstdint>
#include <cstring>

namespace iced_x86 {

/// @brief Fast string output for the fast formatter
///
/// This class is optimized for appending strings quickly using a fixed-size
/// inline buffer to avoid heap allocations for typical instruction strings.
class FastStringOutput {
public:
  static constexpr std::size_t INLINE_CAPACITY = 128;

  /// @brief Creates an empty output
  FastStringOutput() = default;
  explicit FastStringOutput(std::size_t capacity) { reserve(capacity); }

  void append(std::string_view text) {
    if (text.empty()) return;
    if (overflow_.empty() && text.size() <= INLINE_CAPACITY - size_) {
      std::memmove(buffer_ + size_, text.data(), text.size());
      size_ += text.size();
    } else {
      if (overflow_.empty()) overflow_.assign(buffer_, size_);
      overflow_.append(text);
    }
  }
  void append(char c) { append(std::string_view(&c, 1)); }
  void append_not_null(const char* text) { append(std::string_view(text)); }
  void clear() noexcept { size_ = 0; overflow_.clear(); }
  [[nodiscard]] std::size_t size() const noexcept { return view().size(); }
  [[nodiscard]] bool empty() const noexcept { return view().empty(); }
  [[nodiscard]] std::string_view view() const noexcept {
    return overflow_.empty() ? std::string_view(buffer_, size_) : std::string_view(overflow_);
  }
  [[nodiscard]] std::string str() const { return std::string(view()); }
  [[nodiscard]] const char* c_str() noexcept {
    if (!overflow_.empty()) return overflow_.c_str();
    buffer_[size_] = '\0';
    return buffer_;
  }
  void reserve(std::size_t capacity) {
    if (capacity > INLINE_CAPACITY) overflow_.reserve(capacity);
  }
  [[nodiscard]] std::size_t capacity() const noexcept {
    return overflow_.capacity() > INLINE_CAPACITY ? overflow_.capacity() : INLINE_CAPACITY;
  }

private:
  char buffer_[INLINE_CAPACITY + 1]{};
  std::size_t size_ = 0;
  std::string overflow_;
};

} // namespace iced_x86

#endif // ICED_X86_FAST_STRING_OUTPUT_HPP
