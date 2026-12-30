// CTest runs every test in a process of its own, several at once. Tests that write a file of a fixed
// name into the temporary directory would read one another's; so each process gets a directory of its own.
#include <gtest/gtest.h>
#include <cstdlib>
#include <filesystem>
#include <random>
#include <string>
#include <system_error>

namespace {
void setVariable(const char* name, const std::string& value) {
#ifdef _WIN32
  _putenv_s(name, value.c_str());
#else
  setenv(name, value.c_str(), 1);
#endif
}
class OwnTempDir : public ::testing::Environment {
 public:
  void SetUp() override {  // not when the tests are only listed
    std::error_code ec;
    const auto shared = std::filesystem::temp_directory_path(ec);
    if (ec) return;
    std::random_device random;
    for (int tries = 0; tries < 20 && dir_.empty(); ++tries) {
      const auto candidate = shared / ("sbr_tests_" + std::to_string(random()));
      if (std::filesystem::create_directory(candidate, ec)) dir_ = candidate;
    }
    if (dir_.empty()) return;
    for (const char* name : {"TMPDIR", "TMP", "TEMP"}) setVariable(name, dir_.string());
  }
  void TearDown() override {
    std::error_code ec;
    if (!dir_.empty()) std::filesystem::remove_all(dir_, ec);
  }

 private:
  std::filesystem::path dir_;
};
const ::testing::Environment* const kOwnTempDir = ::testing::AddGlobalTestEnvironment(new OwnTempDir);
}  // namespace

TEST(OwnTempDir, EachProcessHasOne) {
  ASSERT_NE(kOwnTempDir, nullptr);
  const auto dir = std::filesystem::temp_directory_path();
  EXPECT_TRUE(std::filesystem::is_directory(dir));
  EXPECT_NE(dir.string().find("sbr_tests_"), std::string::npos) << dir.string();
}
