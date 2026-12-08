// Copyright 2026 The a2ui-lvgl Authors
// SPDX-License-Identifier: Apache-2.0
//
// ValidationConfig (blueprint section C): how strictly the message processor
// checks component payloads and the component graph. Supplying no config
// (std::nullopt) skips schema, composition and topology checks entirely.

#pragma once

#include <optional>

namespace a2ui {

struct ValidationConfig {
  bool allow_orphan_components = false;
  bool allow_dangling_references = false;
  bool allow_missing_root = false;
  /** Unknown component types, undeclared properties and undeclared functions. */
  bool allow_unknown_elements = false;
  /**
   * Accept reference cycles (A -> B -> A) instead of rejecting the message.
   * A rendering client sets this so a NodeResolver shows the cycle as a
   * `cyclic` placeholder and reports CYCLIC_REFERENCE on the surface, as the
   * adapter conformance suite expects. Self-references are still rejected.
   * Not part of relaxed().
   */
  bool allow_cyclic_references = false;
  /** Component tree depth limit; unset means the global limit (50). */
  std::optional<int> max_depth;
  /**
   * How deeply function calls may nest in one message. Unset (the default)
   * leaves only the message nesting limit (50), which allows about 21 calls
   * in one check, as upstream does since A2UI #4296. Each nested call costs
   * stack when it is evaluated (about 1.1 KB on an x86-64 host), so a device
   * that takes messages from an agent it does not control can set 5, the
   * limit this library had before, to keep the stack figures of
   * docs/porting.md. Not part of strict() or relaxed().
   */
  std::optional<int> max_call_depth;

  static ValidationConfig strict() { return {}; }
  static ValidationConfig relaxed() {
    ValidationConfig c;
    c.allow_orphan_components = true;
    c.allow_dangling_references = true;
    c.allow_missing_root = true;
    c.allow_unknown_elements = true;
    return c;
  }

  friend bool operator==(const ValidationConfig& a, const ValidationConfig& b) {
    return a.allow_orphan_components == b.allow_orphan_components &&
           a.allow_dangling_references == b.allow_dangling_references &&
           a.allow_missing_root == b.allow_missing_root &&
           a.allow_unknown_elements == b.allow_unknown_elements &&
           a.allow_cyclic_references == b.allow_cyclic_references && a.max_depth == b.max_depth &&
           a.max_call_depth == b.max_call_depth;
  }
  friend bool operator!=(const ValidationConfig& a, const ValidationConfig& b) { return !(a == b); }
};

/** Nesting limit shared by the adapter and the graph checks. */
constexpr int kMaxGlobalDepth = 50;

}  // namespace a2ui
