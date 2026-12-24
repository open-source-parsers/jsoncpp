// Copyright 2026 Google LLC and The JsonCpp Authors
// Distributed under MIT license, or public domain if desired and
// recognized in your jurisdiction.
// See file LICENSE for detail or copy at http://jsoncpp.sourceforge.net/LICENSE
//
// Component-API harness for the Json::Value data model.
//
// Rationale: per-target coverage from 2026-12-23 shows the Value
// manipulation surface almost entirely dark under the two production
// fuzzers: json_value.cpp 363/1350 (jsoncpp_fuzzer) and 321/1350
// (jsoncpp_proto_fuzzer), json_valueiterator.inl 20/80 and 0/80, and the
// inline helpers in include/json/value.h 12/172 and 7/172. Both existing
// targets only parse documents; nothing drives resize/remove/swap/compare/
// conversion/comment/copy behaviour of the resulting trees.
//
// The harness interprets the input as a bounded op-sequence over one tree
// (`cur`) plus one scratch tree, covering: insertion (append, object
// assignment, get-with-default), lookup (operator[] by index and key, type
// queries), mutation (resize, removeIndex/removeMember, swap, clear),
// comparison (==, !=, <, isConvertibleTo over the full ValueType set),
// conversion (asInt/asUInt/asInt64/asUInt64/asDouble/asFloat/asBool/
// asString — each call is gated on the value types its implementation
// accepts, so no Json::LogicError is raised and no call starves another),
// comments (setComment with every placement, getComment), iteration
// (begin/end, key(), deep copies) and serialization.
//
// Every index is taken modulo the container size, strings are capped, and
// the op count is bounded, so the harness itself cannot loop or allocate
// unboundedly. Container ops are guarded by the root type (append/resize/
// indexing need an array, keyed assignment and get() need an object, and
// null converts to either), so a wrong root type neither aborts the fuzzer
// nor discards the rest of the replay; the remaining documented
// Json::Exception throw paths (e.g. conversions) are caught.

#include <cstdint>
#include <string>

#include <json/config.h>
#include <json/json.h>

namespace {
constexpr int kMaxOps = 96;
constexpr size_t kMaxString = 24;

struct Reader {
  const uint8_t* data;
  size_t size;
  uint8_t next() {
    if (size == 0) {
      return 0;
    }
    const uint8_t b = *data;
    ++data;
    --size;
    return b;
  }
  std::string str() {
    const size_t n = next() % (kMaxString + 1);
    std::string s;
    s.reserve(n);
    for (size_t i = 0; i < n && size > 0; ++i) {
      s.push_back(static_cast<char>(next()));
    }
    return s;
  }
};

Json::Value NextValue(Reader& r) {
  switch (r.next() % 8) {
  case 0:
    return Json::Value(Json::nullValue);
  case 1:
    return Json::Value((r.next() & 1) != 0);
  case 2:
    return Json::Value(static_cast<Json::Int>(r.next()));
  case 3:
    return Json::Value(static_cast<Json::UInt>(r.next()));
  case 4:
    return Json::Value(static_cast<double>(r.next()) / 8.0);
  case 5: {
    Json::Value v(r.str());
    return v;
  }
  case 6: {
    Json::Value arr(Json::arrayValue);
    arr.append(Json::Value(static_cast<Json::Int>(r.next())));
    return arr;
  }
  default: {
    Json::Value obj(Json::objectValue);
    obj[r.str()] = Json::Value(static_cast<Json::Int>(r.next()));
    return obj;
  }
  }
}
} // namespace

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
  Reader r{data, size};
  Json::Value cur(Json::objectValue);
  Json::Value scratch;

  for (int op = 0; op < kMaxOps && r.size > 0; ++op) {
#if JSON_USE_EXCEPTION
    try {
#endif // JSON_USE_EXCEPTION
      switch (r.next() % 16) {
      case 0:
        if (cur.isArray() || cur.isNull()) {
          cur.append(NextValue(r));
        }
        break;
      case 1: {
        if (cur.isObject() || cur.isNull()) {
          const std::string key = r.str();
          cur[key] = NextValue(r);
        }
        break;
      }
      case 2: {
        if (cur.isArray()) {
          const Json::ArrayIndex n = cur.size();
          if (n > 0) {
            const Json::Value& v = cur[r.next() % n];
            (void)v.type();
          }
        }
        break;
      }
      case 3:
        cur.swap(scratch);
        break;
      case 4:
        if (cur.isArray() || cur.isNull()) {
          cur.resize(static_cast<Json::ArrayIndex>(r.next() % 8));
        }
        break;
      case 5:
        if (cur.isArray() && cur.size() > 0) {
          Json::Value removed;
          cur.removeIndex(r.next() % cur.size(), &removed);
        } else if (cur.isObject()) {
          Json::Value removed;
          cur.removeMember(r.str(), &removed);
        }
        break;
      case 6:
        (void)(cur == scratch);
        (void)(cur != scratch);
        (void)(cur < scratch);
        break;
      case 7: {
        Json::Value v = NextValue(r);
        (void)v.isConvertibleTo(Json::nullValue);
        (void)v.isConvertibleTo(Json::intValue);
        (void)v.isConvertibleTo(Json::uintValue);
        (void)v.isConvertibleTo(Json::realValue);
        (void)v.isConvertibleTo(Json::stringValue);
        (void)v.isConvertibleTo(Json::booleanValue);
        (void)v.isConvertibleTo(Json::arrayValue);
        (void)v.isConvertibleTo(Json::objectValue);
        break;
      }
      case 8: {
        // Conversion probes over the as*() surface. Every call is gated on
        // the value types its implementation accepts, so no documented
        // Json::LogicError is raised: with JSON_USE_EXCEPTION=0 an
        // exception path is an abort, and with exceptions on an early
        // throw would end the replay and starve the later calls (a string
        // value would die in asInt() and never reach asString()).
        Json::Value v = NextValue(r);
        if (v.isInt() || v.isNull() || v.isBool()) {
          (void)v.asInt();
        }
        if (v.isUInt() || v.isNull() || v.isBool()) {
          (void)v.asUInt();
        }
#if JSON_HAS_INT64
        if (v.isInt64() || v.isNull() || v.isBool()) {
          (void)v.asInt64();
        }
        if (v.isUInt64() || v.isNull() || v.isBool()) {
          (void)v.asUInt64();
        }
#endif // JSON_HAS_INT64
        if (v.isNumeric() || v.isNull() || v.isBool()) {
          (void)v.asDouble();
          (void)v.asFloat();
          (void)v.asBool();
        }
        if (v.isNumeric() || v.isNull() || v.isString() || v.isBool()) {
          (void)v.asString();
        }
        break;
      }
      case 9: {
        if (cur.isObject() || cur.isNull()) {
          const std::string key = r.str();
          const Json::Value& got = cur.get(key, NextValue(r));
          (void)got.type();
        }
        break;
      }
      case 10: {
        const std::string comment = "// " + r.str();
        const Json::CommentPlacement placement =
            static_cast<Json::CommentPlacement>(r.next() %
                                                Json::numberOfCommentPlacement);
        cur.setComment(Json::String(comment), placement);
        (void)cur.getComment(placement);
        break;
      }
      case 11: {
        int steps = 0;
        for (Json::ValueIterator it = cur.begin(); it != cur.end() && steps < 8;
             ++it, ++steps) {
          (void)it.key();
          (void)it->type();
          (void)it->size();
        }
        break;
      }
      case 12:
        (void)cur.isNull();
        (void)cur.isBool();
        (void)cur.isInt();
        (void)cur.isInt64();
        (void)cur.isUInt();
        (void)cur.isUInt64();
        (void)cur.isIntegral();
        (void)cur.isDouble();
        (void)cur.isNumeric();
        (void)cur.isString();
        (void)cur.isArray();
        (void)cur.isObject();
        (void)cur.empty();
        break;
      case 13: {
        Json::Value copy(cur);
        scratch = copy;
        (void)(scratch.size() == cur.size());
        break;
      }
      case 14:
        (void)cur.toStyledString();
        break;
      default:
        cur.clear();
        break;
      }
#if JSON_USE_EXCEPTION
    } catch (const Json::Exception&) {
      // Documented Json::LogicError paths (e.g. asString on an object);
      // stop this input's replay.
      break;
    }
#endif // JSON_USE_EXCEPTION
    (void)cur.size();
  }
  return 0;
}
