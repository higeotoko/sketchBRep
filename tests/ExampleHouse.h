// Lane perf4 (docs/lanes/perf4.md): the example houses F, G, H, N (tools/examples/example_*_calls.json through the command
// API) for the tests that look at one: made once for a run of the suite, not once for each test.
//
// Making a house takes the better part of a minute, and ctest runs every test in a process of its own. The house is
// therefore made by the first test that needs it, saved beside the test program and opened by each. Every test opens the
// file (the one that made it too) into a document of its own, so no test sees another's changes and their order is
// nothing to them. The file's name holds the test program's size and time and the calls themselves: another program (the
// product was built again) or another script is another file. Without the file (one test run alone) it is made then.
#pragma once

#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "sbr/doc/Modeler.h"

namespace sbr::test {
// Example house `name` ("f", "g", "h", "n") in `m`, as opened from its file (made first when there is none).
void exampleHouse(doc::Modeler& m, const std::string& name);
// The house a test made itself, step by step (test_bugfix1_examples.cpp makes the four each time it runs), given to the
// tests after it when there is no file yet. `m` is not changed.
void keepExampleHouse(doc::Modeler& m, const std::string& name);
// The errors a check_drawing_set answer has on 例題H besides the one its own inputs earn: the foundation is 50 mm in the ground
// where the ground is lowest (GL−400), outside 告示1347号 第1 第3項四号 (docs/lanes/review10.md §3: the example's, not the
// program's). That one not told, or errors counted that no list has, are among them too, so: empty = as it should be.
std::vector<std::string> otherErrorsOfHouseH(const nlohmann::json& check);
}  // namespace sbr::test
