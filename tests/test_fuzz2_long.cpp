// Lane fuzz2, for one CI run only (this branch is not merged): long runs of tools/fuzz/Sequence.h with other numbers.
#include <gtest/gtest.h>

#include <filesystem>
#include <iostream>
#include <string>
#include <vector>

#include "../tools/fuzz/Sequence.h"

namespace {
const std::string kRoot = SBR_SOURCE_DIR;

class Fuzz2Long : public testing::TestWithParam<int> {};

TEST_P(Fuzz2Long, Run) {
  const int n = GetParam();
  auto corpus = sbr::fuzz::readSteps(kRoot + "/tools/fuzz/corpus.jsonl");
  for (const auto& s : sbr::fuzz::readSteps(kRoot + "/tools/fuzz/extra.jsonl")) corpus.push_back(s);
  const auto place = std::filesystem::temp_directory_path() / ("sbr_fuzz2_" + std::to_string(n));
  std::filesystem::remove_all(place);
  std::filesystem::create_directories(place);
  sbr::fuzz::Run run(place.u8string());
  int steps = 400;
  if (n >= 200) {  // an example house, copied
    const std::string name = std::string("example_") + "efghijkn"[n % 8] + ".sbr";
    std::filesystem::copy_file(std::filesystem::path(kRoot) / "examples" / name, place / name);
    ASSERT_TRUE(run.open((place / name).u8string()).ok());
    run.setSaveEvery(20);
    steps = 60;
  } else if (n >= 100) {
    for (const auto& s : sbr::fuzz::readSteps(kRoot + "/tools/fuzz/small_house.jsonl")) run.take(s);
    run.setSaveEvery(5);
    steps = 300;
  }
  sbr::fuzz::Chooser chooser(2000u + n, corpus);
  std::vector<std::string> done;
  std::size_t told = 0;
  for (int i = 0; i < steps; ++i) {
    const auto step = chooser.next();
    done.push_back(sbr::fuzz::stepLine(step));
    std::cout << "F2 " << n << " " << i << " " << done.back().substr(0, 300) << std::endl;  // (the last one, if it crashes)
    run.take(step);
    for (; told < run.finds().size(); ++told) std::cout << "FIND " << n << " " << sbr::fuzz::findLine(run.finds()[told]) << "\nSTEP " << done.back() << std::endl;
  }
  run.finish(false);
  for (; told < run.finds().size(); ++told) std::cout << "FIND " << n << " " << sbr::fuzz::findLine(run.finds()[told]) << std::endl;
  std::cout << "DONE " << n << " accepted " << run.accepted() << std::endl;
  EXPECT_EQ(run.finds().size(), 0u);
}
INSTANTIATE_TEST_SUITE_P(Empty, Fuzz2Long, testing::Range(1, 17));
INSTANTIATE_TEST_SUITE_P(House, Fuzz2Long, testing::Range(101, 125));
INSTANTIATE_TEST_SUITE_P(Example, Fuzz2Long, testing::Range(200, 216));
}  // namespace
