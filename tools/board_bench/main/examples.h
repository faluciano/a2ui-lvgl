// Copyright 2026 The a2ui-lvgl Authors
// SPDX-License-Identifier: Apache-2.0

#pragma once
#include <cstddef>

struct Example {
  const char* name;  // file name without .json
  const char* text;  // NUL-terminated JSON
};
extern const Example kExamples[];
extern const size_t kExampleCount;
