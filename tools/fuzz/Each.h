// docs/lanes/importfuzz1.md: a right file broken in one place, each in a process of its own (Linux).
#pragma once

#include <string>

namespace sbr::fuzz {

// Right files of every kind that is read, made here (nobody else's drawing): a.sbr, a.dxf, a.jww, ...
int makeSeeds(const std::string& folder);

// Cases first..first+count of a kind: the seed broken in one place, read as the app reads it. What came of each is a line of
// JSON in `out`: how it ended, seconds, MB at most, and how what was read differs from the right file's.
int fuzzEach(const std::string& kind, const std::string& seedPath, int first, int count, int seconds, int megabytes,
             const std::string& out);

// One file read the same way: the line on stdout. For the files too big to make by breaking.
int readOne(const std::string& kind, const std::string& path, int seconds, int megabytes);

}  // namespace sbr::fuzz
