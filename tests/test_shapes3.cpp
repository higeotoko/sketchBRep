// Lane shapes3 (docs/lanes/shapes3.md): six made-up houses of shapes no example has, made by the commands alone
// (tools/examples/shapes3/house_*_calls.json, written by house_*.py --record), and what was wrong in them.
#include <gtest/gtest.h>

#include <cmath>
#include <fstream>
#include <map>
#include <memory>
#include <nlohmann/json.hpp>
#include <sstream>
#include <string>
#include <vector>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
struct House {
  Modeler m;
  api::CommandApi api{m};
  std::vector<json> answers;
  std::string failed;  // every call that did not go through

  json run(const std::string& command, const json& args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, const json& args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 1500);
    return r.value("result", json::object());
  }
  // "$revision", or "$<call>.<path>": the answer of an earlier call.
  json filled(const json& v) const {
    if (v.is_string() && v.get_ref<const std::string&>().rfind("$", 0) == 0) {
      const std::string s = v.get<std::string>().substr(1);
      if (s == "revision") return m.history().revision();
      std::stringstream in(s);
      std::string part;
      std::getline(in, part, '.');
      json at = answers.at(std::stoul(part));
      while (std::getline(in, part, '.')) at = at.is_array() ? json(at.at(std::stoul(part))) : json(at.at(part));
      return at;
    }
    if (!v.is_structured()) return v;
    json out = v;
    for (auto& x : out) x = filled(x);
    return out;
  }
  void make(const std::string& name) {
    std::ifstream in(std::string(SBR_SOURCE_DIR) + "/tools/examples/shapes3/house_" + name + "_calls.json", std::ios::binary);
    if (!in) {
      failed = "no calls";
      return;
    }
    const json calls = json::parse(in);
    for (const auto& c : calls) {
      const std::string which = "call " + std::to_string(answers.size()) + " " + c.at("tool").get<std::string>() + ": ";
      json r;
      try {
        r = run(c.at("tool"), filled(c.at("args")));
        if (!r.value("ok", false)) failed += which + r.value("error", std::string()).substr(0, 400) + "\n";
      } catch (const std::exception& e) {
        failed += which + "an earlier answer has no " + e.what() + "\n";
      }
      answers.push_back(r.value("result", json::object()));
    }
  }
};
}  // namespace
