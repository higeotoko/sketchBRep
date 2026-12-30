#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "sbr/geom/Measure.h"

namespace sbr::test {

inline std::string tempPath(const std::string& name) {
  return (std::filesystem::temp_directory_path() / ("sbr_test_" + name)).string();
}

// What a save writes beside the file before it takes its place ("a.sbr.1a2b3c4d-1.tmp": each save its own name).
inline std::vector<std::filesystem::path> halfWritten(const std::string& path) {
  const std::filesystem::path target = std::filesystem::u8path(path);
  const std::string name = target.filename().u8string() + ".";
  std::vector<std::filesystem::path> found;
  std::error_code ec;
  for (std::filesystem::directory_iterator it(target.parent_path(), ec), end; !ec && it != end; it.increment(ec)) {
    const std::string file = it->path().filename().u8string();
    if (file.size() > name.size() + 3 && file.compare(0, name.size(), name) == 0 && file.compare(file.size() - 4, 4, ".tmp") == 0) found.push_back(it->path());
  }
  return found;
}

inline void expectBounds(const TopoDS_Shape& shape, double x0, double y0, double z0, double x1,
                         double y1, double z1, double tol = 1e-6) {
  const Bnd_Box box = geom::exactBounds(shape);
  ASSERT_FALSE(box.IsVoid());
  EXPECT_NEAR(box.CornerMin().X(), x0, tol);
  EXPECT_NEAR(box.CornerMin().Y(), y0, tol);
  EXPECT_NEAR(box.CornerMin().Z(), z0, tol);
  EXPECT_NEAR(box.CornerMax().X(), x1, tol);
  EXPECT_NEAR(box.CornerMax().Y(), y1, tol);
  EXPECT_NEAR(box.CornerMax().Z(), z1, tol);
}

}  // namespace sbr::test
