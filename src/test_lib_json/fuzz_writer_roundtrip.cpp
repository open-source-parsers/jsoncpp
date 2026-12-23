// Copyright 2026 Google LLC and The JsonCpp Authors
// Distributed under MIT license, or public domain if desired and
// recognized in your jurisdiction.
// See file LICENSE for detail or copy at http://jsoncpp.sourceforge.net/LICENSE
//
// Fuzz harness for the write direction of jsoncpp (redesigned after review
// of the first revision).
//
// Why the first revision was replaced: it parsed a fuzzed document, wrote
// the tree, re-parsed what was written and compared — i.e. (a) every writer
// line sat behind a successful-parse gate, so mutations that failed to
// produce valid JSON never reached the code under test, (b) its parse stage
// duplicated the existing jsoncpp_fuzzer byte-for-byte, and (c) the second
// stage fed the parser derived, always-near-valid writer output and threw
// the comparison away — a unit-test fixture, not fuzzing.
//
// This revision feeds random data to both parts directly:
//   Part 1 — fuzzer bytes are decoded straight into a Json::Value tree
//   (typed construction; no parsing). Raw fuzz bytes become string payloads
//   (control characters, quotes, backslashes, invalid UTF-8: the writer's
//   escaping surface), integer leaves cover the full 64-bit range with the
//   sign bit forced (decoded from a fixed byte order), and numeric leaves
//   come from an extremes table (0.0/-0.0, 2^24+1, 2^53+1, 1e17, 1e-17,
//   NaN/±Infinity: the precision and special-float surface), so writers
//   receive arbitrary structures as first-class input under a
//   fuzz-selected configuration.
//   Part 2 — only the primary StreamWriter document is re-parsed, on its
//   own (writer output is not newline-terminated, so joining documents
//   could merge adjacent tokens) and under a second independent
//   fuzz-selected reader configuration; the re-serialization stage runs
//   only when that parse actually succeeded (write/parse/write
//   composition), so a malformed writer output meets a real parser and
//   post-parse normalizations re-enter the writers as new tree states.
//
// No property is asserted: jsoncpp documents lossy round trips (precision,
// dropped null placeholders, comment styles), so strict equality would
// produce false positives. Any crash or sanitizer report on any stage is a
// real finding.
//
// Input layout: 4 config bytes + construction stream; all fuzz-controlled.
//   byte 0 — writer configuration 1; byte 3 — writer configuration 2.
//   Encoding (bits overlap by design — every byte is a deterministic config):
//     bits 0-1  extra legacy writer: 1 StyledWriter, 2 FastWriter,
//               3 StyledStreamWriter (the StreamWriter path always runs)
//     0x04      commentStyle "All" (else "None")
//     0x08      enableYAMLCompatibility
//     0x10      dropNullPlaceholders (also precisionType on toStyledString)
//     0x20      useSpecialFloats
//     0x40      emitUTF8
//     0x80      indentation "  " (else "\t")
//     bits 0-3  also encode StreamWriter precision 0-15 (0 = default) — the
//     dual use is deliberate: one byte selects a correlated config point.
//   byte 1 — construction control: bits 0-2 max width (1-8), bits 3-5 max
//   depth, bit 6 attach a comment to the root.
//   byte 2 — re-parse reader config: 0x01 collectComments, 0x02 failIfExtra,
//   0x04 strict mode, 0x08 allowNumericKeys, 0x10 allowSingleQuotes, 0x20
//   allowTrailingCommas.

#include <cstdint>
#include <cstring>
#include <limits>
#include <memory>
#include <sstream>
#include <string>

#include <json/config.h>
#include <json/json.h>

namespace {
constexpr int kMaxLeaves = 80;
constexpr size_t kMaxString = 24;

struct Reader {
  const uint8_t* data;
  size_t size;
  int leaves;
  uint8_t next() {
    if (size == 0) {
      return 0;
    }
    const uint8_t b = *data;
    ++data;
    --size;
    return b;
  }
  // Json::String (not std::string): tree payloads and keys must use
  // jsoncpp's allocator, or the harness fails to build with
  // JSONCPP_USE_SECURE_MEMORY=1 (SecureAllocator-backed Json::String has no
  // conversion to or from std::string).
  Json::String str() {
    const size_t n = next() % (kMaxString + 1);
    Json::String s;
    s.reserve(n);
    for (size_t i = 0; i < n && size > 0; ++i) {
      s.push_back(static_cast<char>(next()));
    }
    return s;
  }
};

double SpecialDouble(uint8_t sel) {
  switch (sel % 14) {
  case 0:
    return 0.0;
  case 1:
    return -0.0;
  case 2:
    return 1.0;
  case 3:
    return -1.0;
  case 4:
    return 0.5;
  case 5:
    return 1e17;
  case 6:
    return 1e-17;
  case 7:
    return 1.0 / 3.0;
  case 8:
    return 16777217.0; // 2^24+1: not exactly representable in float
  case 9:
    return 9007199254740993.0; // 2^53+1
  case 10:
    return 1e300;
  case 11:
    return std::numeric_limits<double>::infinity();
  case 12:
    return -std::numeric_limits<double>::infinity();
  default: {
    // Quiet NaN with a fuzz-selected payload bit. The previous bit-pattern
    // trick (sel * 0x0101...01) could never reach NaN/Inf: only sel == 0xff
    // sets the exponent bits, and 0xff % 12 == 3 selected -1.0 instead, so
    // useSpecialFloats never exercised the writer's special-value paths.
    const uint64_t bits = 0x7ff8000000000000ULL | static_cast<uint64_t>(sel);
    double d;
    memcpy(&d, &bits, sizeof(d));
    return d;
  }
  }
}

// Reads 8 bytes in a fixed order into a full 64-bit pattern (a shorter
// read would leave the low bits zero and make most 64-bit values — e.g.
// UINT64_MAX or INT64_MIN + 1 — unreachable). Chaining r.next() inside one
// | expression leaves the operand evaluation order unspecified, so
// identical input could decode differently across compilers/builds.
uint64_t WideBits(Reader& r) {
  const uint64_t b0 = r.next();
  const uint64_t b1 = r.next();
  const uint64_t b2 = r.next();
  const uint64_t b3 = r.next();
  const uint64_t b4 = r.next();
  const uint64_t b5 = r.next();
  const uint64_t b6 = r.next();
  const uint64_t b7 = r.next();
  return (b0 << 56) | (b1 << 48) | (b2 << 40) | (b3 << 32) | (b4 << 24) |
         (b5 << 16) | (b6 << 8) | b7;
}

Json::Value BuildValue(Reader& r, int depth, int max_width, int max_depth) {
  const bool leaf_only = depth >= max_depth || r.leaves <= 0;
  const uint8_t kind = r.next();
  if (!leaf_only && (kind & 0x7) == 0x7) {
    // Container: array or object, bounded width, recursively built.
    const bool is_array = (kind & 0x8) != 0;
    Json::Value node(is_array ? Json::arrayValue : Json::objectValue);
    const int width = 1 + static_cast<int>(r.next() % max_width);
    for (int i = 0; i < width && r.leaves > 0; ++i) {
      --r.leaves;
      if (is_array) {
        node.append(BuildValue(r, depth + 1, max_width, max_depth));
      } else {
        const Json::String key = r.str();
        node[key] = BuildValue(r, depth + 1, max_width, max_depth);
      }
    }
    return node;
  }
  // Leaf kinds (string payload is raw fuzz bytes: the escaping surface).
  switch (kind % 8) {
  case 0:
    return Json::Value(r.str());
  case 1:
    return Json::Value(r.str() + "\x01\x1f\x7f");
  case 2: {
#if JSON_HAS_INT64
    // Negative Int64 covering the full range (INT64_MIN and INT64_MIN + 1
    // both reachable): the sign bit is forced and every other bit comes
    // from WideBits; the pattern is copied via memcpy, so there is no
    // signed-overflow UB and no out-of-range integer cast. (The earlier
    // magnitude trick turned positive for patterns >= 2^63.)
    const uint64_t bits = 0x8000000000000000ULL | WideBits(r);
    Json::Int64 value;
    static_assert(sizeof(value) == sizeof(bits), "Int64 must be 64 bits");
    memcpy(&value, &bits, sizeof(value));
    return Json::Value(value);
#else
    // JSON_NO_INT64 build: deterministic negative Int without overflow UB.
    return Json::Value(-static_cast<Json::Int>(r.next()) - 1);
#endif
  }
  case 3:
    return Json::Value(SpecialDouble(r.next()));
  case 4:
    return Json::Value(Json::nullValue);
  case 5:
    return Json::Value(true);
  case 6: {
#if JSON_HAS_INT64
    return Json::Value(static_cast<Json::UInt64>(WideBits(r)));
#else
    const uint32_t b0 = r.next();
    const uint32_t b1 = r.next();
    const uint32_t b2 = r.next();
    const uint32_t b3 = r.next();
    return Json::Value(
        static_cast<Json::UInt>((b0 << 24) | (b1 << 16) | (b2 << 8) | b3));
#endif
  }
  default:
    return Json::Value(static_cast<double>(r.next()) / 8.0);
  }
}

void ConfigureWriter(Json::StreamWriterBuilder& builder, uint8_t conf) {
  builder["commentStyle"] = (conf & 0x04) ? "All" : "None";
  builder["enableYAMLCompatibility"] = (conf & 0x08) != 0;
  builder["dropNullPlaceholders"] = (conf & 0x10) != 0;
  builder["useSpecialFloats"] = (conf & 0x20) != 0;
  builder["emitUTF8"] = (conf & 0x40) != 0;
  builder["indentation"] = (conf & 0x80) ? "  " : "\t";
  const unsigned precision = conf & 0x0F;
  if (precision != 0) {
    builder["precision"] = precision;
    builder["precisionType"] = "significant";
  }
}
} // namespace

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
  if (size < 4) {
    return 0;
  }
  const uint8_t writer1 = data[0];
  const uint8_t construct = data[1];
  const uint8_t reader_conf = data[2];
  const uint8_t writer2 = data[3];
  data += 4;
  size -= 4;

  Reader r{data, size, kMaxLeaves};
  const int max_width = 1 + static_cast<int>(construct & 0x07);
  const int max_depth = 2 + static_cast<int>((construct >> 3) & 0x07);

  // Part 1: fuzz bytes -> tree (no parsing) -> writers.
  Json::Value root = BuildValue(r, 0, max_width, max_depth);
  if ((construct & 0x40) != 0) {
    root.setComment(Json::String("// generated"), Json::commentBefore);
  }

  Json::StreamWriterBuilder builder1;
  ConfigureWriter(builder1, writer1);

  // The primary document (re-parsed below) is kept separate from the other
  // writer outputs: writer output is not newline-terminated, so a joined
  // blob would merge adjacent tokens (e.g. "1" + "2" -> "12") and only its
  // first value could ever parse. The remaining outputs are still written —
  // for coverage — but never re-parsed. Json::String (not std::string) so
  // the harness compiles with JSONCPP_USE_SECURE_MEMORY=1.
  Json::String doc;
  Json::String written;
#if JSON_USE_EXCEPTION
  try {
#endif // JSON_USE_EXCEPTION
    doc = Json::writeString(builder1, root);
    written += root.toStyledString();
    written += root.toStyledString(builder1);
    written += root.toStyledString(
        (writer1 & 0x0F) + 1, (writer1 & 0x10)
                                  ? Json::PrecisionType::decimalPlaces
                                  : Json::PrecisionType::significantDigits);
    switch (writer1 & 0x03) {
    case 1: {
      Json::StyledWriter styled;
      written += styled.write(root);
      break;
    }
    case 2: {
      Json::FastWriter fast;
      if (writer1 & 0x08) {
        fast.enableYAMLCompatibility();
      }
      if (writer1 & 0x10) {
        fast.dropNullPlaceholders();
      }
      fast.omitEndingLineFeed();
      written += fast.write(root);
      break;
    }
    case 3: {
      Json::StyledStreamWriter stream_writer((writer1 & 0x80) ? "  " : "\t");
      std::ostringstream out;
      stream_writer.write(out, root);
      // std::string -> Json::String has no implicit conversion (different
      // allocators under JSONCPP_USE_SECURE_MEMORY), so copy by range.
      const std::string piece = out.str();
      written.append(piece.begin(), piece.end());
      break;
    }
    default:
      break;
    }
#if JSON_USE_EXCEPTION
  } catch (const Json::Exception&) {
  }
#endif // JSON_USE_EXCEPTION

  if (doc.empty()) {
    return 0;
  }

  // Part 2: round trip — re-parse the primary document on its own (never
  // the joined blob) under an independent fuzz-selected reader
  // configuration, then — only if the parse actually succeeded —
  // re-serialize under a second fuzz-selected writer configuration.
  // Post-parse trees (nullified non-finite floats, decoded escapes,
  // deduplicated members) re-enter the writers as new states.
  Json::CharReaderBuilder reader_builder;
  reader_builder["collectComments"] = (reader_conf & 0x01) != 0;
  reader_builder["failIfExtra"] = (reader_conf & 0x02) != 0;
  if ((reader_conf & 0x04) != 0) {
    Json::CharReaderBuilder::strictMode(&reader_builder.settings_);
  }
  reader_builder["allowNumericKeys"] = (reader_conf & 0x08) != 0;
  reader_builder["allowSingleQuotes"] = (reader_conf & 0x10) != 0;
  reader_builder["allowTrailingCommas"] = (reader_conf & 0x20) != 0;

  Json::Value reparsed;
  bool parsed_ok = false;
#if JSON_USE_EXCEPTION
  try {
#endif // JSON_USE_EXCEPTION
    std::unique_ptr<Json::CharReader> reader(reader_builder.newCharReader());
    Json::String errors;
    parsed_ok =
        reader->parse(doc.data(), doc.data() + doc.size(), &reparsed, &errors);
#if JSON_USE_EXCEPTION
  } catch (const Json::Exception&) {
    return 0;
  }
#endif // JSON_USE_EXCEPTION
  if (!parsed_ok) {
    // Rejected or partial parses must not seed the re-serialization stage
    // with a half-built tree; counting them as round trips was misleading.
    return 0;
  }

  Json::StreamWriterBuilder builder2;
  ConfigureWriter(builder2, writer2);
#if JSON_USE_EXCEPTION
  try {
#endif // JSON_USE_EXCEPTION
    (void)Json::writeString(builder2, reparsed);
    switch (writer2 & 0x03) {
    case 1: {
      Json::StyledWriter styled;
      (void)styled.write(reparsed);
      break;
    }
    case 2: {
      Json::FastWriter fast;
      (void)fast.write(reparsed);
      break;
    }
    case 3: {
      Json::StyledStreamWriter stream_writer("\t");
      std::ostringstream out;
      stream_writer.write(out, reparsed);
      break;
    }
    default:
      break;
    }
#if JSON_USE_EXCEPTION
  } catch (const Json::Exception&) {
  }
#endif // JSON_USE_EXCEPTION
  return 0;
}
