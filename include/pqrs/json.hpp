#pragma once

// pqrs::json v1.8.0

// (C) Copyright Takayama Fumihiko 2019.
// Distributed under the Boost Software License, Version 1.0.
// (See https://www.boost.org/LICENSE_1_0.txt)

#include "json/formatter.hpp"
#include "json/marshal_error.hpp"
#include "json/pqrs_formatter.hpp"
#include "json/unmarshal_error.hpp"
#include <cmath>
#include <cstdint>
#include <limits>
#include <nlohmann/json.hpp>
#include <optional>
#include <pqrs/string.hpp>
#include <type_traits>
#include <utility>

namespace pqrs::json {
[[nodiscard]] inline std::optional<nlohmann::json::const_iterator> find_array(const nlohmann::json& json,
                                                                              const std::string& key) {
  auto it = json.find(key);
  if (it != std::end(json)) {
    if (it->is_array()) {
      return it;
    }
  }
  return std::nullopt;
}

[[nodiscard]] inline std::optional<nlohmann::json::const_iterator> find_object(const nlohmann::json& json,
                                                                               const std::string& key) {
  auto it = json.find(key);
  if (it != std::end(json)) {
    if (it->is_object()) {
      return it;
    }
  }
  return std::nullopt;
}

[[nodiscard]] inline std::optional<nlohmann::json::const_iterator> find_json(const nlohmann::json& json,
                                                                             const std::string& key) {
  auto it = json.find(key);
  if (it != std::end(json)) {
    return it;
  }
  return std::nullopt;
}

[[nodiscard]] inline nlohmann::json find_copy(const nlohmann::json& json,
                                              const std::string& key,
                                              const nlohmann::json& fallback_value) {
  auto it = json.find(key);
  if (it != std::end(json)) {
    return it.value();
  }
  return fallback_value;
}

//
// type checks
//

[[nodiscard]] inline std::string dump_for_error_message(const nlohmann::json& json) {
  // Count JSON values separately from the bytes in keys, strings, and binary
  // data. Bound the nesting depth independently before calling dump.
  size_t values_left = 1024;
  size_t bytes_left = 1024 * 1024;

  // All keys and payloads share one byte budget. Check before subtracting.
  const auto consume_bytes = [&](size_t size) {
    if (size > bytes_left) {
      return false;
    }
    bytes_left -= size;
    return true;
  };

  // Count the current value, including containers. Depth is per branch.
  const auto fits = [&](auto&& visit, const nlohmann::json& value, size_t depth_left) -> bool {
    if (values_left == 0 || depth_left == 0) {
      return false;
    }
    --values_left;

    // Charge leaf payloads by their stored byte length.
    if (auto string = value.get_ptr<const nlohmann::json::string_t*>()) {
      return consume_bytes(string->size());
    }
    if (auto binary = value.get_ptr<const nlohmann::json::binary_t*>()) {
      return consume_bytes(binary->size());
    }

    // Charge object keys separately and visit each child one level deeper.
    if (value.is_object() || value.is_array()) {
      for (auto it = value.begin(); it != value.end(); ++it) {
        if (value.is_object() && !consume_bytes(it.key().size())) {
          return false;
        }
        if (!visit(visit, *it, depth_left - 1)) {
          return false;
        }
      }
    }

    return true;
  };

  // Skip serialization if any limit is exceeded. The root counts as level one.
  if (!fits(fits, json, 64)) {
    return std::string(json.type_name()) + " (value omitted)";
  }

  return string::truncate(json.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace), 256);
}

inline void requires_array(const nlohmann::json& json, const std::string& error_message_name) {
  using namespace std::string_literals;

  if (!json.is_array()) {
    throw unmarshal_error(error_message_name + " must be array, but is `"s + dump_for_error_message(json) + "`"s);
  }
}

inline void requires_boolean(const nlohmann::json& json, const std::string& error_message_name) {
  using namespace std::string_literals;

  if (!json.is_boolean()) {
    throw unmarshal_error(error_message_name + " must be boolean, but is `"s + dump_for_error_message(json) + "`"s);
  }
}

inline void requires_number(const nlohmann::json& json, const std::string& error_message_name) {
  using namespace std::string_literals;

  if (!json.is_number()) {
    throw unmarshal_error(error_message_name + " must be number, but is `"s + dump_for_error_message(json) + "`"s);
  }
}

// nlohmann::json::get<T>() can throw on a type mismatch, but it casts numbers
// without checking the target range. For example, converting -1 to unsigned
// wraps, and converting an out-of-range float to an integer is undefined.
// Require a JSON number and throw unmarshal_error on a type or range error.
// Floating-point values are truncated toward zero before the range check (5.2 -> 5).
template <typename T>
  requires(std::is_integral_v<T> && !std::is_same_v<T, bool>)
[[nodiscard]] inline T get_checked_integer(const nlohmann::json& json, const std::string& error_message_name) {
  requires_number(json, error_message_name);

  // Compare against signed or unsigned integer bounds even when T is a
  // character type, which the standard comparison helpers do not accept.
  using bound_type = std::conditional_t<std::is_signed_v<T>, std::intmax_t, std::uintmax_t>;
  constexpr auto minimum = static_cast<bound_type>(std::numeric_limits<T>::lowest());
  constexpr auto maximum = static_cast<bound_type>(std::numeric_limits<T>::max());
  const auto in_range = [](auto value) {
    return !std::cmp_less(value, minimum) && !std::cmp_greater(value, maximum);
  };

  if (auto value = json.get_ptr<const nlohmann::json::number_unsigned_t*>()) {
    if (in_range(*value)) {
      return static_cast<T>(*value);
    }
  } else if (auto value = json.get_ptr<const nlohmann::json::number_integer_t*>()) {
    if (in_range(*value)) {
      return static_cast<T>(*value);
    }
  } else if (auto value = json.get_ptr<const nlohmann::json::number_float_t*>()) {
    // Compare with the exact exclusive upper bound. Converting INT64_MAX
    // or UINT64_MAX to double rounds to a value outside the integer range.
    const auto upper = std::ldexp(1.0, std::numeric_limits<T>::digits);
    const auto lower = std::numeric_limits<T>::is_signed ? -upper : 0.0;
    const auto truncated = std::trunc(*value);
    if (truncated >= lower && truncated < upper) {
      return static_cast<T>(truncated);
    }
  }

  throw unmarshal_error(error_message_name + " must be an integer in range");
}

inline void requires_object(const nlohmann::json& json, const std::string& error_message_name) {
  using namespace std::string_literals;

  if (!json.is_object()) {
    throw unmarshal_error(error_message_name + " must be object, but is `"s + dump_for_error_message(json) + "`"s);
  }
}

inline void requires_string(const nlohmann::json& json, const std::string& error_message_name) {
  using namespace std::string_literals;

  if (!json.is_string()) {
    throw unmarshal_error(error_message_name + " must be string, but is `"s + dump_for_error_message(json) + "`"s);
  }
}

template <typename T>
[[nodiscard]] inline std::optional<T> find(const nlohmann::json& json,
                                           const std::string& key) {
  auto it = json.find(key);
  if (it != std::end(json)) {
    try {
      const auto& value = it.value();
      if constexpr (std::is_integral_v<T> && !std::is_same_v<std::remove_cv_t<T>, bool>) {
        if (value.is_number()) {
          return get_checked_integer<std::remove_cv_t<T>>(value, key);
        }
      }
      return value.get<T>();
    } catch (const std::exception&) {
    }
  }

  return std::nullopt;
}
} // namespace pqrs::json
