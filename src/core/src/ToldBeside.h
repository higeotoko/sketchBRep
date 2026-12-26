// Lane fuzz1 (docs/lanes/fuzz1.md): what an edit took away on purpose and the one who asked did not name, for the notes beside
// the command's answer (CommandApi::execute). Said nowhere, a value given by hand was gone without a word.
#pragma once

#include <algorithm>
#include <string>
#include <vector>

namespace sbr {
inline std::vector<std::string>& toldBeside() {
  thread_local std::vector<std::string> told;
  return told;
}
inline void tellBeside(const std::string& text) {
  auto& told = toldBeside();
  if (told.size() < 20 && std::find(told.begin(), told.end(), text) == told.end()) told.push_back(text);
}
}  // namespace sbr
