// sbr_cli — headless SketchBRep for scripts and AI agents.
//
//   sbr_cli [--open in.sbr] [--save out.sbr] [script.jsonl]   run commands (stdin if no script)
//   sbr_cli --schema                                           print the command schema
//   sbr_cli --schema-app                                       the same with the commands only the running app has
//   sbr_cli --mcp [--open in.sbr]                              MCP server over stdio (headless)
//
// Script: one CommandApi request per line ({"command": ..., "args": {...}}).
// Blank lines and lines starting with '#' are skipped. One response is
// printed per request; the exit code is 1 if any request failed.

#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shellapi.h>
#endif

#include <nlohmann/json.hpp>

#include "sbr/InputGuard.h"
#include "sbr/ReadWorker.h"
#include "sbr/api/CommandApi.h"
#include "sbr/api/McpServer.h"
#include "sbr/doc/Modeler.h"
#include "sbr/draw/Drawing.h"

namespace {

int usage() {
  std::cerr << "usage: sbr_cli [--open in.sbr] [--save out.sbr] [script.jsonl]\n"
               "       sbr_cli --schema | --schema-app\n"
               "       sbr_cli --mcp [--open in.sbr]\n";
  return 2;
}

// The arguments as UTF-8, which the core expects for every path. On Windows argv
// is in the ANSI code page (CP932), so a Japanese path such as 例題E_通し確認.sbr
// reached the core as bytes that are not UTF-8 and the CLI crashed (0xC0000409).
std::vector<std::string> utf8Arguments(int argc, char** argv) {
  std::vector<std::string> out;
#ifdef _WIN32
  int count = 0;
  if (LPWSTR* wide = CommandLineToArgvW(GetCommandLineW(), &count)) {
    for (int i = 0; i < count; ++i) {
      const int n = WideCharToMultiByte(CP_UTF8, 0, wide[i], -1, nullptr, 0, nullptr, nullptr);
      std::string s(n > 0 ? n - 1 : 0, '\0');
      if (n > 1) WideCharToMultiByte(CP_UTF8, 0, wide[i], -1, s.data(), n, nullptr, nullptr);
      out.push_back(std::move(s));
    }
    LocalFree(wide);
    if (static_cast<int>(out.size()) == argc) return out;
    out.clear();
  }
#endif
  for (int i = 0; i < argc; ++i) out.emplace_back(argv[i]);
  return out;
}

}  // namespace

int main(int argc, char** argv) {
#ifdef _WIN32
  _setmode(_fileno(stdin), _O_BINARY);
  _setmode(_fileno(stdout), _O_BINARY);
#endif
  const std::vector<std::string> args = utf8Arguments(argc, argv);
  // Lane perfdrawings3: a worker of the drawing set (one view's hidden lines, in a process of its own). Not for people.
  if (argc == 4 && args[1] == "--hlr-job") return sbr::draw::runHiddenLineJob(args[2], args[3]);
  if (argc == 2 && args[1] == "--hlr-worker") return sbr::draw::runHiddenLineWorkerLoop();
  // Lane importfuzz1: a file from outside read in a process of its own. Not for people either.
  if (argc == 4 && args[1] == "--read-file") return sbr::runReadJob(args[2], args[3]);
  std::string openPath, savePath, scriptPath;
  bool schema = false, app = false, mcp = false;
  for (int i = 1; i < argc; ++i) {
    const std::string& a = args[i];
    if (a == "--open" && i + 1 < argc) {
      openPath = args[++i];
    } else if (a == "--save" && i + 1 < argc) {
      savePath = args[++i];
    } else if (a == "--schema") {
      schema = true;
    } else if (a == "--schema-app") {  // lane mcpgap1: with the commands only the running app has
      schema = app = true;
    } else if (a == "--mcp") {
      mcp = true;
    } else if (!a.empty() && a[0] != '-' && scriptPath.empty()) {
      scriptPath = a;
    } else {
      return usage();
    }
  }

  sbr::doc::Modeler modeler;
  sbr::api::CommandApi api(modeler);
  if (app)
    for (auto& spec : sbr::api::CommandApi::appCommandSpecs()) api.addExtension(std::move(spec));
  if (schema) {
    std::cout << nlohmann::json::parse(api.schemaJson()).dump(2) << "\n";
    return 0;
  }
  if (!openPath.empty()) {
    if (const auto status = modeler.load(openPath); !status) {
      std::cerr << "cannot open " << openPath << ": " << status.message() << "\n";
      return 1;
    }
  }

  // Lane sashmodel1: stdout carries the answers only. What the kernel says of its own (the STEP writer: 「Statistics on
  // Transfer」) went out between them, and a client that reads a line of JSON lost the connection: to stderr with all else.
  std::ostream answers(std::cout.rdbuf());
  struct Kept {
    std::streambuf* was = std::cout.rdbuf(std::cerr.rdbuf());
    ~Kept() { std::cout.rdbuf(was); }
  } kept;

  if (mcp) {
    sbr::api::McpServer server([&api](const std::string& request) { return api.execute(request); },
                               "sketchbrep-headless");
    std::string line;
    for (bool tooLong = false; sbr::lineWithin(std::cin, line, sbr::kMostRequestBytes, tooLong);) {
      if (tooLong) answers << sbr::api::tooLongRequest() << "\n" << std::flush;
      if (line.find_first_not_of(" \t\r") == std::string::npos) continue;
      if (const auto response = server.handle(line)) answers << *response << "\n" << std::flush;
    }
    return 0;
  }

  std::ifstream file;
  if (!scriptPath.empty()) {
    file.open(std::filesystem::u8path(scriptPath));
    if (!file) {
      std::cerr << "cannot read " << scriptPath << "\n";
      return 1;
    }
  }
  std::istream& in = scriptPath.empty() ? std::cin : file;
  bool failed = false;
  std::string line;
  for (bool tooLong = false; sbr::lineWithin(in, line, sbr::kMostRequestBytes, tooLong);) {
    if (tooLong) {
      answers << nlohmann::json{{"ok", false}, {"error", "a request is at most " + std::to_string(sbr::kMostRequestBytes >> 20) + " MB"}}.dump() << "\n" << std::flush;
      failed = true;
    }
    const auto first = line.find_first_not_of(" \t\r");
    if (first == std::string::npos || line[first] == '#') continue;
    const std::string response = api.execute(line);
    failed = failed || !nlohmann::json::parse(response).value("ok", false);
    answers << response << "\n" << std::flush;
  }
  if (!savePath.empty()) {
    if (const auto status = modeler.save(savePath); !status) {
      std::cerr << "cannot save " << savePath << ": " << status.message() << "\n";
      return 1;
    }
  }
  return failed ? 1 : 0;
}
