// Lane fuzz1 (docs/lanes/fuzz1.md): commands one after another, chosen by a random number (the same number, the same steps),
// and what must hold after each: a refused command leaves the model byte for byte as it was, one undo and one redo of an
// accepted one give the states before and after it, and the saved file opened again is the same file. Used by sbr_fuzz
// (long runs) and by tests/test_fuzz1.cpp (a short one, and the steps of what was found).
#pragma once

#include <map>
#include <memory>
#include <random>
#include <string>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>

#include "sbr/api/CommandApi.h"
#include "sbr/api/McpServer.h"
#include "sbr/doc/Modeler.h"

namespace sbr::fuzz {
using json = nlohmann::json;

struct Step {
  std::string command;
  json args = json::object();  // ids as symbols (Symbols.h)
};
std::vector<Step> readSteps(const std::string& path);  // a JSON object {command, args} per line
std::string stepLine(const Step& step);

struct Find {
  int step = 0;
  std::string kind;  // REFUSED_CHANGED, READ_CHANGED, UNDO, REDO, NO_UNDO, MANY_UNDO, SAVE, CHECK, WORDS, SLOW, ANSWER
  std::string command;
  std::string what;
};
std::string findLine(const Find& find);

class Run {
 public:
  // `folder`: an existing folder for the files the commands write.
  explicit Run(std::string folder);
  Status open(const std::string& path);  // a house to start from; else the empty model
  // One command through the MCP server, then everything looked at. True when it was accepted.
  bool take(const Step& step);
  // The checks answer, the drawings are made (when asked), every step undone gives the start and redone the end.
  void finish(bool drawings);

  doc::Modeler& modeler() { return m_; }
  const std::vector<Find>& finds() const { return finds_; }
  const std::string& lastAnswer() const { return answer_; }
  int accepted() const { return accepted_; }
  // The file is read back after every n-th change (a whole house takes a second each time).
  void setSaveEvery(int n) { saveEvery_ = n; }

 private:
  bool ask(const std::string& command, const json& args);
  void found(const std::string& kind, const std::string& command, const std::string& what);
  void readBack(const std::string& command, bool rebuilt);

  std::string folder_;
  doc::Modeler m_;
  api::CommandApi api_;
  api::McpServer server_;
  std::string start_, now_, answer_;
  int step_ = 0, accepted_ = 0, saveEvery_ = 1, changes_ = 0;
  std::size_t startUndo_ = 0;
  std::vector<Find> finds_;
};

// What to do next: mostly a call that worked somewhere (the corpus) at a target of its own, often with something in it made
// wrong (a border value, another type, an id that is not there, a key left out); else arguments made from the schema.
class Chooser {
 public:
  Chooser(unsigned seed, const std::vector<Step>& corpus);
  Step next();

 private:
  std::size_t pick(std::size_t n) { return n == 0 ? 0 : random_() % n; }  // (the same on every compiler)
  Step one();
  Step any();
  json fromSchema(const json& schema, const std::string& key, int depth);
  void retarget(json& v);
  void spoil(json& v);
  json oddNumber(const json& was);
  json oddValue();
  std::string anyId();

  std::mt19937 random_;
  std::map<std::string, std::vector<const Step*>> known_;  // by command
  std::vector<std::string> knownNames_;
  std::vector<std::pair<std::string, json>> schemas_;
};
}  // namespace sbr::fuzz
