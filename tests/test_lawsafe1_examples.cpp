// Lane lawsafe1 (docs/lanes/lawsafe1.md): the rows of the stages 1 to 10 of the examples E to N as they are saved, against
// tests/data/lawsafe1_examples.json (made before the lane's changes; each row changed since is named in the lane's record).
// Every row is printed, so that the log of a failure is the record.
#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <nlohmann/json.hpp>
#include <string>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
class LawSafe1Examples : public testing::TestWithParam<const char*> {};
}  // namespace

TEST_P(LawSafe1Examples, TheRowsAreAsWritten) {
  const std::string name = GetParam();
  const std::filesystem::path root = SBR_SOURCE_DIR;
  Modeler m;
  api::CommandApi api(m);
  const json opened = json::parse(api.execute(json{{"command", "open"}, {"args", {{"path", (root / "examples" / ("example_" + name + ".sbr")).string()}}}}.dump()));
  ASSERT_TRUE(opened.value("ok", false)) << opened.dump().substr(0, 500);
  json now = json::object();
  for (int stage = 1; stage <= 10; ++stage) {
    std::map<std::string, int> seen;
    for (const PermitCheck& c : permitChecks(m.document(), stage)) {
      const int again = seen[c.item]++;
      const std::string key = std::to_string(stage) + "|" + c.item + (again > 0 ? " #" + std::to_string(again + 1) : std::string());
      now[key] = c.state + (c.attention ? " !" : "");
      std::cout << "LS1 " << name << "|" << key << "|" << c.state << (c.attention ? " !" : "") << "|" << json(c.details).dump() << "\n";
    }
  }
  json before = json::object();
  std::ifstream file(root / "tests" / "data" / "lawsafe1_examples.json", std::ios::binary);
  if (file) before = json::parse(file).value(name, json::object());
  int differ = 0;
  for (const auto& [key, value] : now.items())
    if (!before.contains(key) || before.at(key) != value)
      ++differ, std::cout << "LS1D " << name << "|" << key << "|" << (before.contains(key) ? before.at(key).get<std::string>() : "-") << "|" << value.get<std::string>() << "\n";
  for (const auto& [key, value] : before.items())
    if (!now.contains(key)) ++differ, std::cout << "LS1D " << name << "|" << key << "|" << value.get<std::string>() << "|-\n";
  EXPECT_EQ(differ, 0);
}
INSTANTIATE_TEST_SUITE_P(EtoN, LawSafe1Examples, testing::Values("e", "f", "g", "h", "i", "j", "k", "n"));
