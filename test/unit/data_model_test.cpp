// Copyright 2026 The a2ui-lvgl Authors
// SPDX-License-Identifier: Apache-2.0
//
// DataModel writes that fail: the model and its observers must be untouched.
// The conformance suites check only the error, not the state left behind
// (upstream a2ui #4628, fixed in the TypeScript and Dart cores by #4631 and
// #4703; these are their cases).

#include <string>

#include "a2ui/data_model.h"
#include "test_main.h"

using a2ui::DataModel;
using a2ui::Json;

namespace {

Json parse(const char* text) { return Json::parse(text).value; }

const std::string kOver = std::to_string(DataModel::kMaxArrayIndex + 1);

struct Case {
  const char* name;
  const char* initial;
  std::string path;
};

}  // namespace

TEST(data_model_failed_set_leaves_model_and_observers_untouched) {
  const Case cases[] = {
      {"empty root auto-vivified list", "{}", "/newArray/" + kOver},
      {"deep auto-vivified list", "{}", "/a/newArray/" + kOver},
      {"deep auto-vivified list with trailing segment", "{}", "/a/newArray/" + kOver + "/field"},
      {"null intermediate object slot", R"({"user":null})", "/user/items/" + kOver},
      {"existing list padded before out-of-range child", R"({"items":["a"]})",
       "/items/5/nested/" + kOver},
      {"existing list padded before out-of-range index", R"({"items":["a"]})",
       "/items/5/" + kOver},
      {"null element inside existing list", R"({"items":[null]})", "/items/0/nested/" + kOver},
      {"multi-dimensional auto-vivified lists", "{}", "/a/0/" + kOver},
      {"list root padded before out-of-range child", R"(["a"])", "/5/nested/" + kOver},
      {"non-numeric segment on nested list", R"({"items":[["a"]]})", "/items/0/bad"},
      {"primitive intermediate segment", R"({"a":"primitive"})", "/a/b/" + kOver},
  };
  for (const auto& c : cases) {
    const Json initial = parse(c.initial);
    DataModel model(initial);
    int notified = 0;
    auto root_sub = model.subscribe("/", [&](const Json&) { ++notified; });
    auto changed_sub = model.on_changed().subscribe([&](const std::string&) { ++notified; });

    const auto status = model.set(c.path, Json("x"));
    if (status.ok()) std::printf("  case: %s\n", c.name);
    EXPECT_TRUE(!status.ok());
    if (!(model.root() == initial)) std::printf("  case: %s\n", c.name);
    EXPECT_TRUE(model.root() == initial);
    EXPECT_EQ(notified, 0);
  }
}

TEST(data_model_large_numeric_keys_stay_allowed_where_no_list_is_made) {
  // An index above the limit is only refused when it would create or grow a
  // list; on an object it is an ordinary key.
  DataModel model(parse(R"({"obj":{}})"));
  EXPECT_TRUE(model.set("/obj/" + kOver, Json("x")).ok());
  EXPECT_TRUE(model.value_at("/obj/" + kOver) == Json("x"));

  DataModel at_limit(parse(R"({"items":[]})"));
  const std::string max = std::to_string(DataModel::kMaxArrayIndex);
  EXPECT_TRUE(at_limit.set("/items/" + max, Json("x")).ok());
  EXPECT_EQ(at_limit.value_at("/items").size(), static_cast<size_t>(DataModel::kMaxArrayIndex + 1));
}
