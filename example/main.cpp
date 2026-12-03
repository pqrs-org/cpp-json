#include <fstream>
#include <iostream>
#include <pqrs/json.hpp>

int main() {
  const nlohmann::json json = {{"number", 123}, {"string", "abc"}};

  if (auto it = json.find("number"); it != json.end() && it->is_number()) {
    std::cout << "number " << pqrs::json::get_checked_integer<int>(*it, "number") << std::endl;
  }

  if (auto it = json.find("string"); it != json.end() && it->is_string()) {
    std::cout << "string " << it->get_ref<const std::string&>() << std::endl;
  }

  auto j = nlohmann::ordered_json::parse(std::ifstream("data/personal_tekezo_simple_vi_mode.json"));
  std::cout << pqrs::json::pqrs_formatter::format(j, {.indent_size = 4}) << std::endl;

  return 0;
}
