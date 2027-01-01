#include "CommandFiles.h"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <iterator>
#include <stdexcept>

#include "sbr/doc/NativeFormat.h"

namespace fs = std::filesystem;

namespace sbr::api {
namespace {
constexpr int kKept = 3;  // as the app's own saves (自動保存とバックアップ)

std::string lower(std::string s) {
  std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
  return s;
}

std::string full(const fs::path& p) {
  std::error_code ec;
  const fs::path whole = fs::weakly_canonical(p, ec);
  return ec ? p.u8string() : whole.u8string();
}

std::string bytesOf(const fs::path& p) {
  std::ifstream in(p, std::ios::binary);
  return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

// A name of its own beside the file: two windows writing the same one do not take each other's.
fs::path placeToKeep(const fs::path& file) {
  for (int i = 1;; ++i) {
    fs::path p = file;
    p += ".keep" + std::to_string(i) + ".tmp";
    std::error_code ec;
    if (!fs::exists(p, ec)) return p;
    if (i > 1000) throw std::runtime_error("「" + file.u8string() + "」の控えを置く名前がありません。まだ何も書いていません");
  }
}
}  // namespace

const std::vector<std::string>& writtenExtensions(const std::string& command) {
  static const std::map<std::string, std::vector<std::string>> all = {
      {"save", {".sbr"}},
      {"save_copy", {".sbr"}},
      {"export_3dm", {".3dm"}},
      {"export_brep", {".brep", ".brp"}},
      {"export_iges", {".igs", ".iges"}},
      {"export_stl", {".stl"}},
      {"export_dae", {".dae"}},
      {"export_skp", {".skp"}},
      {"export_gltf", {".glb", ".gltf"}},
      {"export_drawing", {".dxf", ".jww", ".layout"}},
      {"export_schedule", {".dxf", ".jww"}},
      {"export_ifc", {".ifc"}},
      {"export_step", {".step", ".stp"}},
      {"export_envelope_xml", {".xml"}},
      {"export_house_xml", {".xml"}},
      {"export_permit_form", {".docx"}},
  };
  static const std::vector<std::string> none;
  const auto it = all.find(command);
  return it == all.end() ? none : it->second;
}

void checkWrittenExtension(const std::string& command, const std::string& path) {
  const fs::path target = fs::u8path(path);
  const auto& extensions = writtenExtensions(command);
  if (std::find(extensions.begin(), extensions.end(), lower(target.extension().u8string())) == extensions.end()) {
    std::string names;
    for (const auto& e : extensions) names += (names.empty() ? "" : "・") + e;
    throw std::runtime_error("'path' は " + names + " で終わる名前にします（" + command + "。まだ何も書いていません）：" + path);
  }
}

FileReplaced::FileReplaced(const std::string& command, const std::string& path, bool replace, WrittenFiles* written) : written_(written) {
  const fs::path target = fs::u8path(path);
  checkWrittenExtension(command, path);
  files_.push_back({target, {}, false});
  if (command == "export_gltf" && lower(target.extension().u8string()) == ".gltf") {  // its data in a file beside it
    fs::path data = target;
    files_.push_back({data.replace_extension(".bin"), {}, false});
  }
  std::error_code ec;
  for (One& f : files_) {
    f.was = fs::is_regular_file(f.file, ec);
    if (f.was && !replace)
      throw std::runtime_error("「" + f.file.u8string() + "」は、もうあります。まだ何も書いていません。別の名前にするか、替えてよいと人が言った時だけ replace: true にします（今あるファイルは " +
                               f.file.filename().u8string() + ".bak1 に残します）");
  }
  try {
    for (One& f : files_) {
      if (!f.was) continue;
      f.kept = placeToKeep(f.file);
      if (!fs::copy_file(f.file, f.kept, ec) || ec) {
        const std::string why = fileTrouble(ec);
        fs::remove(f.kept, ec);  // lane codereview20: half a copy (a full disk) is never put back over the whole file
        f.kept.clear();
        throw std::runtime_error("「" + f.file.u8string() + "」の控えを残せないので、替えませんでした：" + why + "。まだ何も書いていません");
      }
    }
  } catch (...) {
    putBack();
    throw;
  }
}

void FileReplaced::putBack() {
  std::error_code ec;
  for (One& f : files_) {
    if (!f.was) continue;
    if (f.kept.empty() || !fs::exists(f.kept, ec)) continue;
    // Most writers leave the old file until the new one is whole: then there is nothing to put back.
    if (fs::exists(f.file, ec) && bytesOf(f.file) == bytesOf(f.kept)) {
      fs::remove(f.kept, ec);
      continue;
    }
    fs::rename(f.kept, f.file, ec);  // (not when that fails too: the copy stays beside it)
  }
}

FileReplaced::~FileReplaced() {
  if (!done_) putBack();
}

std::vector<std::string> FileReplaced::done() {
  done_ = true;
  std::vector<std::string> out;
  std::error_code ec;
  for (One& f : files_) {
    const std::string name = full(f.file);
    if (!f.kept.empty()) {
      const auto own = written_ ? written_->find(name) : WrittenFiles::iterator{};
      if (written_ && own != written_->end() && !changedSince(f.kept.u8string(), own->second)) {
        fs::remove(f.kept, ec);
      } else {
        const std::string path = f.file.u8string();
        fs::remove(fs::u8path(doc::backupPath(path, kKept)), ec);
        for (int k = kKept - 1; k >= 1; --k)
          if (const fs::path from = fs::u8path(doc::backupPath(path, k)); fs::exists(from, ec)) fs::rename(from, fs::u8path(doc::backupPath(path, k + 1)), ec);
        const std::string kept = doc::backupPath(path, 1);
        fs::rename(f.kept, fs::u8path(kept), ec);
        out.push_back(ec ? f.kept.u8string() : kept);
      }
    }
    if (written_ && fs::is_regular_file(f.file, ec)) (*written_)[name] = stampOf(f.file.u8string(), bytesOf(f.file));
  }
  return out;
}

}  // namespace sbr::api
