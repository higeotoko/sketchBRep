#pragma once
// Lane worksafe1 (docs/lanes/worksafe1.md): the files a command writes. One rule for every command that writes a file at
// 'path', the drawing set's: another extension than its own is refused, a file that is there is refused, and with
// 'replace': true it is replaced and kept beside it as <path>.bak1 (three at most).

#include <filesystem>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "sbr/FileWrite.h"

namespace sbr::api {

// What this session wrote itself, by the path in full: written again, unchanged since, it is nobody's work to keep.
using WrittenFiles = std::map<std::string, FileStamp>;

// The extensions of a command that writes a file at 'path' (".step", ...); empty: no such command.
const std::vector<std::string>& writtenExtensions(const std::string& command);

// Refuses (std::runtime_error) a path of another extension.
void checkWrittenExtension(const std::string& command, const std::string& path);

class FileReplaced {
 public:
  // Refuses (std::runtime_error, in words) before anything is written. `written`: null, nothing is known of earlier writes.
  FileReplaced(const std::string& command, const std::string& path, bool replace, WrittenFiles* written);
  ~FileReplaced();  // not done(): what was there is there again
  FileReplaced(const FileReplaced&) = delete;
  FileReplaced& operator=(const FileReplaced&) = delete;
  // The file is written: the one before becomes .bak1. Returns where it is kept (none: there was none to keep).
  std::vector<std::string> done();

 private:
  struct One {
    std::filesystem::path file, kept;  // kept empty: nothing there before, or this session's own
    bool was = false;
  };
  void putBack();
  std::vector<One> files_;
  WrittenFiles* written_;
  bool done_ = false;
};

}  // namespace sbr::api
