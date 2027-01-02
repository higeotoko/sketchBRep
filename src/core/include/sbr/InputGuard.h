#pragma once
// Input from outside (files, commands) made safe to read (docs/lanes/robust1.md): text that is not UTF-8, JSON nested
// past what the program's stack holds, and a file put on the disk before it takes another's place.

#include <cstddef>
#include <cstdint>
#include <iosfwd>
#include <string>
#include <string_view>

#include "sbr/Types.h"

namespace sbr {

bool validUtf8(std::string_view text);
// The text with every broken byte as U+FFFD; the same text when nothing is broken. A name with broken bytes cannot be
// written in a project file, so names from other programs' files go through this.
std::string cleanUtf8(const std::string& text);

// Whether the arrays and objects of a JSON text are at most `most` deep (brackets inside strings do not count).
// Reading a value deeper than the stack holds ends the program, so this is asked before.
bool jsonNestingWithin(std::string_view json, std::size_t most);
constexpr std::size_t kMostCommandNesting = 200;  // a command's arguments (the deepest of today's: under 12)

// Coordinates and sizes past this (mm; a million km, past any survey's coordinates) are a broken file or a slip.
constexpr double kMostCoordinate = 1e12;
// The same for a command's numbers (mm; over 2000 km). Counts, sides and years are read as int: 2^32 + 6 would be 6.
constexpr double kMostArgument = 2147483647.0;

// --- lane importfuzz1 (docs/lanes/importfuzz1.md): one door for every file from outside ------------------------------------
//
// The largest file that is read at all. A house with its photos is under 100 MB, the largest drawings seen about 20 MB, a
// plant's STEP about 200 MB; past this it is another kind of file with that ending.
constexpr std::uintmax_t kMostFileBytes = std::uintmax_t{512} << 20;
// One request of a client, a line of JSON (as the app's own socket: AiBridge).
constexpr std::size_t kMostRequestBytes = std::size_t{64} << 20;
// The lines of a drawing that become objects of their own; of more, each layer is one object (the lines stay as they are, and
// it is said). 200000 objects, read, saved and read back, take over 3 GB and a minute.
constexpr std::size_t kMostSeparate = 100000;
// The corners of one outline in a command. To find where its sides cross, each is looked at with each other: 4000 take 3 s,
// 8000 take 10. A town's contour from a survey has hundreds.
constexpr std::size_t kMostCorners = 5000;
// A picture's points: an A1 sheet scanned at 400 dpi is 124 million. Each takes four bytes once it is shown.
constexpr std::uint64_t kMostPicturePoints = 150000000;

// Why the file is not read at all, in words; empty: it may be. Not there, a folder, a device or a pipe (which would be
// waited for without end), no bytes, or too many.
std::string whyNotRead(const std::string& path);
// All of its bytes, after whyNotRead.
Result<std::string> wholeFile(const std::string& path);
// The same for a file of JSON: refused too when it is nested deeper than the program's stack holds (jsonNestingWithin).
Result<std::string> wholeJson(const std::string& path);
// The words every refusal ends with: why, and that nothing changed.
std::string refusedFile(const std::string& path, const std::string& why);

// A line of at most `most` bytes. false: the end. A longer one is passed over to its end and comes back empty, `tooLong` set.
bool lineWithin(std::istream& in, std::string& line, std::size_t most, bool& tooLong);

// A picture as its file says it is, looked at before anything makes room for it: PNG, JPEG, BMP, GIF.
struct PictureHead {
  int width = 0, height = 0;
  std::string broken;  // why it is not whole (cut off, a part changed on its way, more points than are shown); empty: whole
};
PictureHead pictureHead(const std::string& bytes);

// The file's bytes on the disk itself, not only with the system: false when that cannot be done.
bool flushToDisk(const std::string& path);

}  // namespace sbr
