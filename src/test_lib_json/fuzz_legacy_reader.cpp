// Copyright 2026 Google LLC and The JsonCpp Authors
// Distributed under MIT license, or public domain if desired and
// recognized in your jurisdiction.
// See file LICENSE for detail or copy at http://jsoncpp.sourceforge.net/LICENSE
//
// Fuzz harness for the deprecated-but-shipped legacy Json::Reader parser.
//
// Rationale: the two production fuzzers (jsoncpp_fuzzer, jsoncpp_proto_fuzzer)
// only construct CharReaderBuilder/OurReader paths. Per-target coverage from
// 2026-12-23 shows the legacy Reader implementation block in
// src/lib_json/json_reader.cpp (Reader::parse/readToken/readObject/readArray/
// decodeString/decodeNumber/comment handling and the error-accumulation API)
// is effectively dark: 690 of 691 code lines uncovered, because no harness
// ever instantiates Json::Reader. This harness makes that shipped,
// untrusted-input parser reachable.
//
// Input layout (2 header bytes + payload):
//   byte 0: Json::Features flags
//           0x01 allowComments_  0x02 strictRoot_
//           0x04 allowDroppedNullPlaceholders_  0x08 allowNumericKeys_
//           (a superset of Features::all()/strictMode() so every feature
//           combination is reachable independently)
//   byte 1: mode flags
//           0x01 collectComments=true on the parse call
//           0x02 drive the std::istream overload of Reader::parse instead of
//                the begin/end overload (separate dark function)
//   rest:   the JSON document under test.
//
// The legacy Reader throws Json::RuntimeError (a Json::Exception) on its
// stack-limit guard (JSONCPP_DEPRECATED_STACK_LIMIT, json_reader.cpp), so
// deep nesting is bounded and the throw path itself is exercised; the harness
// catches Json::Exception like fuzz.cpp does.

#include <cstdint>
#include <cstdio>
#include <sstream>
#include <string>

#include <json/config.h>
#include <json/json.h>
#include <json/json_features.h>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
  if (size < 2) {
    return 0;
  }

  const uint8_t feature_bits = data[0];
  const uint8_t mode_bits = data[1];
  data += 2;
  size -= 2;

  Json::Features features;
  features.allowComments_ = (feature_bits & 0x01) != 0;
  features.strictRoot_ = (feature_bits & 0x02) != 0;
  features.allowDroppedNullPlaceholders_ = (feature_bits & 0x04) != 0;
  features.allowNumericKeys_ = (feature_bits & 0x08) != 0;

  const bool collect_comments = (mode_bits & 0x01) != 0;
  const bool use_istream = (mode_bits & 0x02) != 0;

  Json::Reader reader(features);
  Json::Value root;
  const auto* begin = reinterpret_cast<const char*>(data);
  const auto* end = begin + size;

#if JSON_USE_EXCEPTION
  try {
#endif // JSON_USE_EXCEPTION
    if (use_istream) {
      const std::string document(begin, end);
      std::istringstream stream(document);
      reader.parse(stream, root, collect_comments);
    } else {
      reader.parse(begin, end, root, collect_comments);
    }
#if JSON_USE_EXCEPTION
  } catch (const Json::Exception&) {
    // Documented failure mode (e.g. the stackLimit guard in readValue()).
  }
#endif // JSON_USE_EXCEPTION

  // Exercise the error-reporting API on both success and failure paths;
  // the structured/formatted error builders are part of the dark region.
  (void)reader.getFormattedErrorMessages();
  (void)reader.getStructuredErrors();

  if (root.isObject()) {
    (void)root.size();
  }
  return 0;
}
