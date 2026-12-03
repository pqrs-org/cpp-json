#include <boost/ut.hpp>
#include <cmath>
#include <cstdint>
#include <limits>
#include <pqrs/json.hpp>

void run_pqrs_formatter_test();

int main() {
  using namespace boost::ut;
  using namespace boost::ut::literals;

  run_pqrs_formatter_test();

  "marshal_error"_test = [] {
    try {
      throw pqrs::json::marshal_error("hello world");
      expect(false);
    } catch (const pqrs::json::marshal_error& ex) {
      expect(std::string("hello world") == ex.what());
    } catch (...) {
      expect(false);
    }
  };

  "unmarshal_error"_test = [] {
    try {
      throw pqrs::json::unmarshal_error("hello world");
      expect(false);
    } catch (const pqrs::json::unmarshal_error& ex) {
      expect(std::string("hello world") == ex.what());
    } catch (...) {
      expect(false);
    }
  };

  "checked integer conversion checks range after truncation"_test = [] {
    expect(pqrs::json::get_checked_integer<int>(nlohmann::json(5.2), "value") == 5);
    expect(pqrs::json::get_checked_integer<unsigned int>(nlohmann::json(5.2), "value") == 5U);
    expect(throws<pqrs::json::unmarshal_error>([] {
      (void)pqrs::json::get_checked_integer<unsigned int>(nlohmann::json(-1), "value");
    }));
    expect(throws<pqrs::json::unmarshal_error>([] {
      (void)pqrs::json::get_checked_integer<uint8_t>(nlohmann::json(256), "value");
    }));
    expect(throws<pqrs::json::unmarshal_error>([] {
      (void)pqrs::json::get_checked_integer<int>(nlohmann::json(true), "value");
    }));
  };

  "checked integer conversion handles 64-bit floating-point bounds"_test = [] {
    constexpr double signed_upper = 0x1p63;
    constexpr double unsigned_upper = 0x1p64;
    constexpr double infinity = std::numeric_limits<double>::infinity();

    expect(pqrs::json::get_checked_integer<int64_t>(nlohmann::json(-signed_upper), "value") ==
           std::numeric_limits<int64_t>::min());
    expect(pqrs::json::get_checked_integer<int64_t>(nlohmann::json(std::nextafter(signed_upper, 0.0)), "value") ==
           std::numeric_limits<int64_t>::max() - 1023);
    expect(pqrs::json::get_checked_integer<uint64_t>(nlohmann::json(std::nextafter(unsigned_upper, 0.0)), "value") ==
           std::numeric_limits<uint64_t>::max() - 2047);

    expect(throws<pqrs::json::unmarshal_error>([&] {
      (void)pqrs::json::get_checked_integer<int64_t>(nlohmann::json(signed_upper), "value");
    }));
    expect(throws<pqrs::json::unmarshal_error>([&] {
      (void)pqrs::json::get_checked_integer<int64_t>(nlohmann::json(std::nextafter(-signed_upper, -infinity)), "value");
    }));
    expect(throws<pqrs::json::unmarshal_error>([&] {
      (void)pqrs::json::get_checked_integer<uint64_t>(nlohmann::json(unsigned_upper), "value");
    }));
    expect(throws<pqrs::json::unmarshal_error>([] {
      (void)pqrs::json::get_checked_integer<uint64_t>(nlohmann::json(std::numeric_limits<double>::quiet_NaN()), "value");
    }));
    expect(throws<pqrs::json::unmarshal_error>([&] {
      (void)pqrs::json::get_checked_integer<uint64_t>(nlohmann::json(infinity), "value");
    }));
  };

  "checked integer conversion supports character types"_test = [] {
    expect(pqrs::json::get_checked_integer<char16_t>(nlohmann::json(42), "value") == u'*');
    expect(pqrs::json::get_checked_integer<char16_t>(nlohmann::json(12.5), "value") == char16_t{12});
    expect(throws<pqrs::json::unmarshal_error>([] {
      (void)pqrs::json::get_checked_integer<char16_t>(nlohmann::json(-1), "value");
    }));
    expect(throws<pqrs::json::unmarshal_error>([] {
      (void)pqrs::json::get_checked_integer<char16_t>(nlohmann::json(65536), "value");
    }));
  };

  "diagnostics preserve ordered JSON keys"_test = [] {
    const nlohmann::ordered_json json = {{"second", 2}, {"first", 1}};
    const std::string preview = R"({"second":2,"first":1})";
    expect(pqrs::json::dump_for_error_message(json) == preview);

    try {
      pqrs::json::requires_array(json, "value");
      expect(false) << "expected an unmarshal_error";
    } catch (const pqrs::json::unmarshal_error& e) {
      expect(std::string(e.what()) == "value must be array, but is `" + preview + "`");
    }

    expect(pqrs::json::get_checked_integer<int>(nlohmann::ordered_json(5.2), "value") == 5);
  };

  "diagnostic byte budget applies to ordered JSON"_test = [] {
    const nlohmann::ordered_json json = {{"value", std::string(1024 * 1024, 'x')}};
    expect(pqrs::json::dump_for_error_message(json) == std::string("object (value omitted)"));
  };

  "diagnostic byte budget combines keys strings and binary data"_test = [] {
    constexpr size_t byte_limit = 1024 * 1024;
    nlohmann::json json = {
        {"binary", nlohmann::json::binary({1, 2, 3})},
        {"text", std::string(byte_limit - 6 - 4 - 3, 'x')},
    };
    auto preview = pqrs::json::dump_for_error_message(json);
    expect(preview.starts_with("{\"binary\""));
    expect(preview.ends_with("..."));
    expect(preview.size() == 256U);

    json["text"].get_ref<std::string&>().push_back('x');
    expect(pqrs::json::dump_for_error_message(json) == std::string("object (value omitted)"));
  };

  "diagnostic value budget includes the root"_test = [] {
    auto json = nlohmann::json::array();
    for (size_t index = 0; index < 1023; ++index) {
      json.push_back(nullptr);
    }
    expect(pqrs::json::dump_for_error_message(json).starts_with("[null"));

    json.push_back(nullptr);
    expect(pqrs::json::dump_for_error_message(json) == std::string("array (value omitted)"));
  };

  "diagnostic depth budget includes the root"_test = [] {
    nlohmann::json json = nullptr;
    for (size_t depth = 1; depth < 64; ++depth) {
      auto parent = nlohmann::json::array();
      parent.push_back(std::move(json));
      json = std::move(parent);
    }
    expect(pqrs::json::dump_for_error_message(json).starts_with("[["));

    auto parent = nlohmann::json::array();
    parent.push_back(std::move(json));
    expect(pqrs::json::dump_for_error_message(parent) == std::string("array (value omitted)"));
  };

  "requires_array"_test = [] {
    auto json = nlohmann::json::array();
    pqrs::json::requires_array(json, "`json`");
  };

  "requires_array throw"_test = [] {
    auto json = nlohmann::json::object({
        {"key1", "Lorem ipsum dolor sit amet, consectetur adipisicing elit, sed do eiusmod tempor incididunt ut labore et dolore magna aliqua."},
        {"key2", "Lorem ipsum dolor sit amet, consectetur adipisicing elit, sed do eiusmod tempor incididunt ut labore et dolore magna aliqua."},
        {"key3", "Lorem ipsum dolor sit amet, consectetur adipisicing elit, sed do eiusmod tempor incididunt ut labore et dolore magna aliqua."},
        {"key4", "Lorem ipsum dolor sit amet, consectetur adipisicing elit, sed do eiusmod tempor incididunt ut labore et dolore magna aliqua."},
    });

    try {
      pqrs::json::requires_array(json, "`json`");
      expect(false);
    } catch (const pqrs::json::unmarshal_error& ex) {
      expect(std::string("`json` must be array, but is `{") +
                 "\"key1\":\"Lorem ipsum dolor sit amet, consectetur adipisicing elit, sed do eiusmod tempor incididunt ut labore et dolore magna aliqua.\"," +
                 "\"key2\":\"Lorem ipsum dolor sit amet, consectetur adipisicing elit, sed do eiusmod tempor incididunt ut labore et dolore...`" ==
             ex.what());
    } catch (...) {
      expect(false);
    }
  };

  "requires_boolean"_test = [] {
    nlohmann::json json = true;
    pqrs::json::requires_boolean(json, "`json`");
  };

  "requires_boolean throw"_test = [] {
    auto json = nlohmann::json::array();

    try {
      pqrs::json::requires_boolean(json, "`json`");
      expect(false);
    } catch (const pqrs::json::unmarshal_error& ex) {
      expect(std::string("`json` must be boolean, but is `[]`") == ex.what());
    } catch (...) {
      expect(false);
    }
  };

  "requires_number"_test = [] {
    nlohmann::json json = 123;
    pqrs::json::requires_number(json, "`json`");
  };

  "requires_number throw"_test = [] {
    auto json = nlohmann::json::array();

    try {
      pqrs::json::requires_number(json, "`json`");
      expect(false);
    } catch (const pqrs::json::unmarshal_error& ex) {
      expect(std::string("`json` must be number, but is `[]`") == ex.what());
    } catch (...) {
      expect(false);
    }
  };

  "requires_object"_test = [] {
    auto json = nlohmann::json::object();
    pqrs::json::requires_object(json, "`json`");
  };

  "requires_object throw"_test = [] {
    auto json = nlohmann::json::array();

    try {
      pqrs::json::requires_object(json, "`json`");
      expect(false);
    } catch (const pqrs::json::unmarshal_error& ex) {
      expect(std::string("`json` must be object, but is `[]`") == ex.what());
    } catch (...) {
      expect(false);
    }
  };

  "requires_string"_test = [] {
    nlohmann::json json = "example";
    pqrs::json::requires_string(json, "`json`");
  };

  "requires_string throw"_test = [] {
    auto json = nlohmann::json::array();

    try {
      pqrs::json::requires_string(json, "`json`");
      expect(false);
    } catch (const pqrs::json::unmarshal_error& ex) {
      expect(std::string("`json` must be string, but is `[]`") == ex.what());
    } catch (...) {
      expect(false);
    }
  };

  return 0;
}
