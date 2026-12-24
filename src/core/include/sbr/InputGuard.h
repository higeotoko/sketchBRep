#pragma once
// Input from outside (files, commands) made safe to read (docs/lanes/robust1.md): text that is not UTF-8, JSON nested
// past what the program's stack holds, and a file put on the disk before it takes another's place.

#include <cstddef>
#include <string>
#include <string_view>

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

// The file's bytes on the disk itself, not only with the system: false when that cannot be done.
bool flushToDisk(const std::string& path);

}  // namespace sbr
