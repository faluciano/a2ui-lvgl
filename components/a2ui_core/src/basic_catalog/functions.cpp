// Copyright 2026 The a2ui-lvgl Authors
// SPDX-License-Identifier: Apache-2.0
//
// Basic catalog function implementations (v1.0). Validation functions return
// ValidationResult objects ({"valid": bool}); see the basic catalog guide.

#include <cctype>
#include <cmath>
#include <map>

#include "a2ui/basic_catalog.h"
#include "a2ui/coerce.h"
#include "a2ui/expressions.h"
#include "a2ui/identifier.h"
#include "a2ui/locale.h"
#include "a2ui/regex.h"
#include "a2ui/spec_documents.h"

namespace a2ui {
namespace basic_catalog {

namespace {

Json validation_result(bool valid) { return Json::object({{"valid", valid}}); }

bool is_ascii_digit(char c) { return c >= '0' && c <= '9'; }

/**
 * The number `value` holds, as the reference SDKs read the `value` of
 * numeric, formatNumber, formatCurrency and pluralize (upstream #4577): a
 * number, or a string that is a plain decimal after trimming whitespace
 * ([+-]digits[.digits][e[+-]digits]). Empty strings, "Infinity", "NaN",
 * hex and digit separators are not numbers. False when there is no finite
 * number. A bound TextField writes its text as a string, so these strings
 * reach the functions from the data model.
 */
bool finite_number(const Json& value, double* out) {
  double n;
  if (value.is_number()) {
    n = value.as_number();
  } else if (value.is_string()) {
    const std::string& s = value.as_string();
    size_t b = 0, e = s.size();
    while (b < e && std::isspace(static_cast<unsigned char>(s[b]))) ++b;
    while (e > b && std::isspace(static_cast<unsigned char>(s[e - 1]))) --e;
    size_t i = b;
    if (i < e && (s[i] == '+' || s[i] == '-')) ++i;
    size_t int_digits = 0, frac_digits = 0;
    while (i < e && is_ascii_digit(s[i])) ++i, ++int_digits;
    if (i < e && s[i] == '.') {
      ++i;
      while (i < e && is_ascii_digit(s[i])) ++i, ++frac_digits;
    }
    if (int_digits + frac_digits == 0) return false;
    if (i < e && (s[i] == 'e' || s[i] == 'E')) {
      ++i;
      if (i < e && (s[i] == '+' || s[i] == '-')) ++i;
      size_t exp_digits = 0;
      while (i < e && is_ascii_digit(s[i])) ++i, ++exp_digits;
      if (exp_digits == 0) return false;
    }
    if (i != e) return false;
    n = std::strtod(s.substr(b, e - b).c_str(), nullptr);
  } else {
    return false;
  }
  if (!std::isfinite(n)) return false;
  *out = n;
  return true;
}

Error expression_error(const std::string& msg) { return make_error(ErrorKind::Expression, msg); }

Result<Json> fn_required(const Json& args, FunctionContext&) {
  const Json& v = args["value"];
  bool ok = !v.is_nullish();
  if (v.is_string() && v.as_string().empty()) ok = false;
  if (v.is_array() && v.empty()) ok = false;
  return validation_result(ok);
}

Result<Json> fn_regex(const Json& args, FunctionContext&) {
  const std::string value = coerce_string(args["value"]);
  if (utf8_length(value) > regex::kMaxValueCodePoints) return validation_result(false);
  auto pattern = regex::Pattern::compile(args["pattern"].as_string());
  if (!pattern.ok()) return pattern.take_error();
  return validation_result(pattern.value().search(value));
}

Result<Json> fn_length(const Json& args, FunctionContext&) {
  const Json& v = args["value"];
  double len;
  if (v.is_array()) {
    len = static_cast<double>(v.size());
  } else {
    len = static_cast<double>(utf8_length(coerce_string(v)));
  }
  bool ok = true;
  if (args["min"].is_number() && len < args["min"].as_number()) ok = false;
  if (args["max"].is_number() && len > args["max"].as_number()) ok = false;
  return validation_result(ok);
}

Result<Json> fn_numeric(const Json& args, FunctionContext&) {
  double n;
  if (!finite_number(args["value"], &n)) return validation_result(false);
  bool ok = true;
  if (args["min"].is_number() && n < args["min"].as_number()) ok = false;
  if (args["max"].is_number() && n > args["max"].as_number()) ok = false;
  return validation_result(ok);
}

/** ^[^\s@]+@[^\s@]+\.[^\s@]{2,}$ style check, matching the reference SDKs. */
// A failed email check names its finding, as the other SDKs do.
Json invalid_email() {
  return Json::object({{"valid", Json(false)},
                       {"code", Json("INVALID_EMAIL")},
                       {"message", Json("Please enter a valid email address (e.g. user@example.com).")},
                       {"severity", Json("error")}});
}

Result<Json> fn_email(const Json& args, FunctionContext&) {
  const std::string s = coerce_string(args["value"]);
  auto bad = [](char c) { return c == '@' || std::isspace(static_cast<unsigned char>(c)); };
  const size_t at = s.find('@');
  if (at == std::string::npos || at == 0 || s.find('@', at + 1) != std::string::npos) {
    return invalid_email();
  }
  for (char c : s) {
    if (c != '@' && bad(c)) return invalid_email();
  }
  const std::string domain = s.substr(at + 1);
  const size_t dot = domain.rfind('.');
  if (dot == std::string::npos || dot == 0 || domain.size() - dot - 1 < 2) return invalid_email();
  return validation_result(true);
}

Result<Json> logical(const Json& args, bool is_and) {
  const auto& values = args["values"].as_array();
  if (values.size() < 2) {
    return expression_error(std::string(is_and ? "and" : "or") + " requires at least two values");
  }
  for (const auto& v : values) {
    const bool b = coerce_bool(v);
    if (is_and && !b) return Json(false);
    if (!is_and && b) return Json(true);
  }
  return Json(is_and);
}

Result<Json> fn_and(const Json& args, FunctionContext&) { return logical(args, true); }
Result<Json> fn_or(const Json& args, FunctionContext&) { return logical(args, false); }
Result<Json> fn_not(const Json& args, FunctionContext&) { return Json(!coerce_bool(args["value"])); }

Result<Json> fn_open_url(const Json& args, FunctionContext& ctx) {
  const std::string url = coerce_string(args["url"]);
  if (!is_allowed_open_url(url)) {
    return expression_error("openUrl only opens absolute http or https URLs");
  }
  auto s = ctx.open_url(url);
  if (!s.ok()) return s.take_error();
  return Json(nullptr);
}

locale::NumberOptions number_options(const Json& args) {
  locale::NumberOptions o;
  if (args["decimals"].is_number()) o.decimals = static_cast<int>(args["decimals"].as_number());
  if (!args["grouping"].is_nullish()) {
    o.grouping = coerce_bool(args["grouping"]);
    o.locale_min_grouping = false;  // Intl: an explicit grouping means "always".
  }
  return o;
}

// Formatting failures render as "" in every reference SDK (see locale.h).
Json text_or_empty(const Result<std::string>& r) { return Json(r.ok() ? r.value() : std::string()); }

Result<Json> fn_format_number(const Json& args, FunctionContext&) {
  double n;
  if (!finite_number(args["value"], &n)) return Json("");
  return text_or_empty(locale::format_number(n, number_options(args), args["locale"].as_string()));
}

Result<Json> fn_format_currency(const Json& args, FunctionContext&) {
  double n;
  if (!finite_number(args["value"], &n)) return Json("");
  return text_or_empty(locale::format_currency(n,
                                               args["currency"].as_string(), number_options(args),
                                               args["locale"].as_string()));
}

Result<Json> fn_format_date(const Json& args, FunctionContext&) {
  const Json& v = args["value"];
  if (v.is_nullish()) return Json("");
  const std::string fmt = args["format"].as_string();
  return text_or_empty(v.is_number()
                           ? locale::format_date_millis(v.as_number(), fmt, args["locale"].as_string())
                           : locale::format_date(coerce_string(v), fmt, args["locale"].as_string()));
}

Result<Json> fn_pluralize(const Json& args, FunctionContext&) {
  static const struct {
    const char* key;
    unsigned bit;
  } kForms[] = {{"zero", locale::kPluralZero}, {"one", locale::kPluralOne},
                {"two", locale::kPluralTwo},   {"few", locale::kPluralFew},
                {"many", locale::kPluralMany}, {"other", locale::kPluralOther}};
  unsigned present = 0;
  for (const auto& f : kForms) {
    if (!args[f.key].is_nullish()) present |= f.bit;
  }
  // A value that is no finite number (empty, unparseable, null) takes "other".
  double n;
  if (!finite_number(args["value"], &n)) return Json(coerce_string(args["other"]));
  const char* key = locale::pluralize_key(n, present, args["locale"].as_string());
  return Json(coerce_string(args[key]));
}

/** Converts a version-neutral template part into a v1.0 dynamic value. */
Json to_v10_dynamic(const Json& part, const std::string& catalog_id) {
  if (!part.is_object()) return part;
  if (const Json* p = part.find("path")) return Json::object({{"@path", *p}});
  if (const Json* c = part.find("call")) {
    Json out = Json::object({{"@call", *c}});
    Json args = Json::object();
    for (const auto& m : part["args"].as_object()) args.set(m.first, to_v10_dynamic(m.second, catalog_id));
    out.set("args", std::move(args));
    const std::string& name = c->as_string();
    if (!catalog_id.empty() && !(name.size() > 0 && name[0] == '@')) out.set("catalogId", catalog_id);
    return out;
  }
  return part;
}

Result<Json> fn_format_string(const Json& args, FunctionContext& ctx) {
  const Json& value = args["value"];
  if (!value.is_string()) return Json(coerce_string(value));
  auto parts = expressions::parse_template(value.as_string());
  if (!parts.ok()) return parts.take_error();
  std::string out;
  const std::string catalog = ctx.active_catalog_id();
  for (const auto& part : parts.value().as_array()) {
    if (part.is_string()) {
      out += part.as_string();
      continue;
    }
    auto r = ctx.resolve(to_v10_dynamic(part, catalog));
    if (!r.ok()) return r.take_error();
    out += coerce_string(r.value());
  }
  return Json(std::move(out));
}

const std::map<std::string, FunctionFn>& table() {
  static const std::map<std::string, FunctionFn> t = {
      {"required", fn_required},         {"regex", fn_regex},
      {"length", fn_length},             {"numeric", fn_numeric},
      {"email", fn_email},               {"formatString", fn_format_string},
      {"formatNumber", fn_format_number}, {"formatCurrency", fn_format_currency},
      {"formatDate", fn_format_date},    {"pluralize", fn_pluralize},
      {"openUrl", fn_open_url},          {"and", fn_and},
      {"or", fn_or},                     {"not", fn_not},
  };
  return t;
}

bool starts_with_ci(const std::string& s, const char* prefix) {
  size_t i = 0;
  for (; prefix[i]; ++i) {
    if (i >= s.size() || std::tolower(static_cast<unsigned char>(s[i])) != prefix[i]) return false;
  }
  return true;
}

}  // namespace

FunctionFn function_impl(const std::string& name) {
  auto it = table().find(name);
  return it == table().end() ? FunctionFn() : it->second;
}

void bind_functions(Catalog& catalog) {
  for (const auto& entry : table()) {
    if (!catalog.find_function(entry.first)) continue;
    const std::string& name = entry.first;
    const bool numeric_string_value =
        name == "numeric" || name == "formatNumber" || name == "formatCurrency" || name == "pluralize";
    (void)catalog.bind_function(name, entry.second, numeric_string_value);
  }
}

namespace {

// Separate functions, so that a firmware calling only the JSON path links no
// packed tables (about 27 KB of flash), and the reverse.
Result<CatalogPtr> load_json() {
  Result<CatalogPtr> r = Catalog::from_json(Json::parse(spec::text(spec::Document::BasicCatalogV1)).value);
  if (r.ok()) bind_functions(*r.value());
  return r;
}

Result<CatalogPtr> load_packed() {
  Result<CatalogPtr> r = Catalog::from_packed(*spec::packed(spec::Document::BasicCatalogV1));
  if (r.ok()) bind_functions(*r.value());
  return r;
}

}  // namespace

Result<CatalogPtr> load(bool compact) { return compact ? load_packed() : load_json(); }

// A2UI_COMPACT_CATALOG comes from the build: CMakeLists.txt defines it for
// CONFIG_A2UI_COMPACT_CATALOG (ESP-IDF) or the A2UI_COMPACT_CATALOG option.
// load() picks its path at compile time, so it links only that path.
#if defined(A2UI_COMPACT_CATALOG) && A2UI_COMPACT_CATALOG
bool compact_by_default() { return true; }
Result<CatalogPtr> load() { return load_packed(); }
#else
bool compact_by_default() { return false; }
Result<CatalogPtr> load() { return load_json(); }
#endif

bool is_allowed_open_url(const std::string& raw) {
  std::string url = raw;
  while (!url.empty() && static_cast<unsigned char>(url.front()) <= 0x20) url.erase(0, 1);
  while (!url.empty() && static_cast<unsigned char>(url.back()) <= 0x20) url.pop_back();
  size_t prefix;
  if (starts_with_ci(url, "https://")) {
    prefix = 8;
  } else if (starts_with_ci(url, "http://")) {
    prefix = 7;
  } else {
    return false;
  }
  return url.size() > prefix && url[prefix] != '/';
}

bool is_allowed_media_url(const std::string& raw) {
  // 1. Trim whitespace and control characters.
  size_t b = 0, e = raw.size();
  while (b < e && static_cast<unsigned char>(raw[b]) <= 0x20) ++b;
  while (e > b && static_cast<unsigned char>(raw[e - 1]) <= 0x20) --e;
  if (b == e) return false;
  // Inspect only a bounded prefix (data: URLs can be huge), dropping tab/CR/LF as browsers do.
  std::string head;
  for (size_t i = b; i < e && head.size() < 64; ++i) {
    const char c = raw[i];
    if (c == '\t' || c == '\n' || c == '\r') continue;
    head.push_back(c == '\\' ? '/' : c);
  }
  // 2. Find a scheme: letters followed by ':' before any '/', '?' or '#'.
  size_t colon = std::string::npos;
  for (size_t i = 0; i < head.size(); ++i) {
    const char c = head[i];
    if (c == ':') {
      colon = i;
      break;
    }
    if (c == '/' || c == '?' || c == '#') break;
  }
  if (colon == std::string::npos) {
    // 4. Relative path: reject protocol-relative "//host".
    return !(head.size() >= 2 && head[0] == '/' && head[1] == '/');
  }
  std::string scheme = head.substr(0, colon);
  for (auto& c : scheme) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  if (scheme == "data") return true;
  if (scheme != "http" && scheme != "https") return false;
  // 3. Require "//" and a non-empty host.
  return head.size() > colon + 3 && head[colon + 1] == '/' && head[colon + 2] == '/' &&
         head[colon + 3] != '/';
}

}  // namespace basic_catalog
}  // namespace a2ui
