#pragma once
// A file put in its place whole or not at all (docs/lanes/exchange2.md, second round): written beside it under a name of
// its own, on the disk, then renamed. Whatever goes wrong before (a full disk, a program ended, a file open elsewhere), the
// file that was there stays as it was. Also: whether a file is still the one last read or written here.

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <system_error>

#include "sbr/Types.h"

namespace sbr {

// Why a file could not be written, in words for the person: the disk full, no such folder, not allowed, ...
std::string fileTrouble(const std::error_code& why);

class NewFile {
 public:
  explicit NewFile(const std::string& path);  // UTF-8
  ~NewFile();                                 // what was not put in its place goes
  NewFile(const NewFile&) = delete;
  NewFile& operator=(const NewFile&) = delete;

  // Before writing: a file marked read-only, a folder in its place or no folder at all is refused here.
  Status ready() const;
  // Where to write (UTF-8), in the same folder. A link stays a link: the file it names is written.
  std::string temp() const { return temp_.u8string(); }
  const std::filesystem::path& target() const { return target_; }
  // On the disk, then in its place. `ending`: what the file's last bytes must hold (writers that do not tell a full disk).
  Status commit(std::string_view ending = {});
  // The same bytes read back? A writer's own words when not: `needed` bytes and the room there is.
  Status write(std::string_view bytes);
  // Why the last writing failed: the system's reason, or the room left beside `needed`.
  Status failed(std::uintmax_t needed = 0) const;

 private:
  std::string path_;
  std::filesystem::path target_, temp_;
  bool direct_ = false;  // a device or a pipe: written as it is
};

// The bytes as the file at `path`, whole or not at all.
Status writeWholeFile(const std::string& path, std::string_view bytes);

// A file as it was when read or written: told apart by its bytes, not only its time (a copy service touches the time).
struct FileStamp {
  std::uintmax_t size = 0;
  std::int64_t time = 0;   // of this computer's file system
  std::uint64_t hash = 0;  // of the bytes
};
FileStamp stampOf(const std::string& path, std::string_view bytes);
// A file is there and holds something else than then. No file: nothing to lose, false.
bool changedSince(const std::string& path, const FileStamp& then);

}  // namespace sbr
