#include <boost/ut.hpp>
#include <limits>
#include <pqrs/json.hpp>

void run_pqrs_formatter_test() {
  using namespace boost::ut;
  using namespace boost::ut::literals;

  "format"_test = [] {
    std::string json_string = R"(

{
    "bool": true,
    "double": 123.456,
    "force_multi_line_array1": [
        "Lorem ipsum dolor sit amet, consectetur adipiscing elit, sed do eiusmod tempor incididunt ut labore et dolore magna aliqua.",
        "Ut enim ad minim veniam, quis nostrud exercitation ullamco laboris nisi ut aliquip ex ea commodo consequat.",
        "Duis aute irure dolor in reprehenderit in voluptate velit esse cillum dolore eu fugiat nulla pariatur.",
        "Excepteur sint occaecat cupidatat non proident, sunt in culpa qui officia deserunt mollit anim id est laborum."
    ],
    "force_multi_line_array2": {
        "force_multi_line_array3": [
            1
        ]
    },
    "int": 42,
    "multi_line_array1": [
        [1, 2, 3, 4],
        [5, 6, 7, 8]
    ],
    "multi_line_array2": [
        { "key": 1 },
        { "key": 2 }
    ],
    "multi_line_object1": {
        "key1": 1,
        "key2": 2
    },
    "multi_line_object2": {
        "key": {
            "key1": 1,
            "key2": 2
        }
    },
    "null": null,
    "single_line_array1": [],
    "single_line_array2": [1, 2, 3, 4],
    "single_line_array3": [[1, 2, 3, 4]],
    "single_line_array4": [{ "key": "value" }],
    "single_line_object1": {},
    "single_line_object2": { "key": "value" },
    "single_line_object3": { "key": [1, 2, 3, 4] },
    "single_line_object4": { "key1": { "key2": { "key3": "value3" } } }
}

)";

    pqrs::string::trim(json_string);
    auto json = nlohmann::json::parse(json_string);
    auto actual = pqrs::json::pqrs_formatter::format(
        json,
        {
            .indent_size = 4,
            .force_multi_line_array_object_keys = {
                "force_multi_line_array1",
                // This test does not specify `force_multi_line_array2`.
                // By specifying `force_multi_line_array3`, it ensures that force_multi_line_array2 becomes multi-line without being explicitly specified.
                "force_multi_line_array3",
            },
        });
    expect(json_string == actual);

    expect(json == nlohmann::json::parse(actual));
  };

  "ordered_json"_test = [] {
    std::string json_string = R"(

{
  "one": 1,
  "two": 2,
  "three": 3
}

)";

    pqrs::string::trim(json_string);
    auto json = nlohmann::ordered_json::parse(json_string);
    auto actual = pqrs::json::pqrs_formatter::format(json, {.indent_size = 2});
    expect(json_string == actual);

    expect(json == nlohmann::ordered_json::parse(actual));
  };

  "object keys containing control characters round-trip"_test = [] {
    const std::string key = "line\nbreak\twith a tab";
    const nlohmann::json single_line = {{key, 1}};
    const nlohmann::json multi_line = {{key, 1}, {"another key", 2}};

    expect(nlohmann::json::parse(pqrs::json::pqrs_formatter::format(single_line, {})) == single_line);
    expect(nlohmann::json::parse(pqrs::json::pqrs_formatter::format(multi_line, {})) == multi_line);
  };

  "formatter rejects invalid UTF-8 in object keys"_test = [] {
    const std::string invalid_key = "key\xff";
    const nlohmann::json single_line = {{invalid_key, 1}};
    const nlohmann::json multi_line = {{"key", 1}, {invalid_key, 2}};

    using error_handler = nlohmann::json::error_handler_t;
    for (const auto handler : {error_handler::ignore, error_handler::replace}) {
      expect(throws<nlohmann::json::type_error>([&] {
        (void)pqrs::json::pqrs_formatter::format(single_line, {.string_value_error_handler = handler});
      }));
      expect(throws<nlohmann::json::type_error>([&] {
        (void)pqrs::json::pqrs_formatter::format(multi_line, {.string_value_error_handler = handler});
      }));
    }
  };

  "formatter depth limit includes the root"_test = [] {
    nlohmann::json json = nullptr;
    for (size_t depth = 1; depth < 128; ++depth) {
      auto parent = nlohmann::json::array();
      parent.push_back(std::move(json));
      json = std::move(parent);
    }
    expect(nlohmann::json::parse(pqrs::json::pqrs_formatter::format(json, {})) == json);

    auto parent = nlohmann::json::array();
    parent.push_back(std::move(json));
    expect(throws<std::length_error>([&] {
      (void)pqrs::json::pqrs_formatter::format(parent, {});
    }));
  };

  "formatter limits indentation width per line"_test = [] {
    const nlohmann::json json = {{"outer", {{"first", 1}, {"second", 2}}}};

    const auto actual = pqrs::json::pqrs_formatter::format(json, {.indent_size = 512});
    expect(nlohmann::json::parse(actual) == json);
    expect(throws<std::length_error>([&] {
      (void)pqrs::json::pqrs_formatter::format(json, {.indent_size = 513});
    }));
  };

  "formatter supports large configurations with ordinary indentation"_test = [] {
    using json_type = nlohmann::ordered_json;
    // Every bundle identifier adds 16 indentation bytes.
    json_type bundle_identifiers = json_type::array_t(65537, "com.example.app");
    const json_type json = {
        {"profiles", json_type::array({{{"bundle_identifiers", std::move(bundle_identifiers)}}})},
    };
    const auto actual = pqrs::json::pqrs_formatter::format(
        json,
        {.indent_size = 4, .force_multi_line_array_object_keys = {"bundle_identifiers"}});

    expect(json_type::parse(actual) == json);
  };

  "formatter handles extreme indentation sizes"_test = [] {
    const nlohmann::json json = {{"first", 1}, {"second", 2}};

    expect(pqrs::json::pqrs_formatter::format(json, {.indent_size = std::numeric_limits<int>::min()}) ==
           pqrs::json::pqrs_formatter::format(json, {.indent_size = 0}));
    expect(throws<std::length_error>([&] {
      (void)pqrs::json::pqrs_formatter::format(json, {.indent_size = std::numeric_limits<int>::max() / 2});
    }));
  };

  "corrupted_string"_test = [] {
    auto json = nlohmann::json::object();
    json["string"] = "hello\xe6world";

    expect(throws([json] {
      auto actual = pqrs::json::pqrs_formatter::format(json, {});
      expect(actual.empty());
    })) << "expected exception is not thrown";

    std::string expected = R"({ "string": "helloworld" })";
    auto actual = pqrs::json::pqrs_formatter::format(json, {.string_value_error_handler = nlohmann::json::error_handler_t::ignore});
    expect(expected == actual);
  };
}
