#include "sbr/FileWrite.h"

#include <atomic>
#include <cerrno>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <random>

#include "sbr/InputGuard.h"

namespace sbr {
namespace fs = std::filesystem;
namespace {

// A name no other program (nor another save of this one) writes at the same time.
std::string freshSuffix() {
  static std::atomic<unsigned> count{0};
  static const unsigned run = std::random_device{}();
  char text[32];
  std::snprintf(text, sizeof text, ".%08x-%u.tmp", run, ++count);
  return text;
}

std::uint64_t hashOf(std::string_view bytes) {  // FNV-1a: the same in every build
  std::uint64_t h = 14695981039346656037ull;
  for (const char c : bytes) h = (h ^ static_cast<unsigned char>(c)) * 1099511628211ull;
  return h;
}

std::int64_t timeOf(const fs::path& p) {
  std::error_code ec;
  const auto t = fs::last_write_time(p, ec);
  return ec ? 0 : static_cast<std::int64_t>(t.time_since_epoch().count());
}

std::error_code lastSystemError() {
  return errno ? std::error_code(errno, std::generic_category()) : std::error_code();
}

}  // namespace

std::string fileTrouble(const std::error_code& why) {
  if (why == std::errc::no_space_on_device || why == std::errc::file_too_large)
    return "ディスクがいっぱいです。空きを作るか、別の場所に保存します";
  if (why == std::errc::no_such_file_or_directory || why == std::errc::not_a_directory)
    return "保存先のフォルダがありません（外したドライブや、消したフォルダでないか確かめます）";
  if (why == std::errc::read_only_file_system) return "書き込みのできないディスクです。別の場所に保存します";
  if (why == std::errc::filename_too_long) return "ファイルの名前か、フォルダの道のりが長すぎます";
#ifdef _WIN32
  if (why.value() == 32 || why.value() == 33) return "ほかのアプリがこのファイルを開いています。そちらを閉じてから、もう一度書きます";
#endif
  if (why == std::errc::permission_denied || why == std::errc::operation_not_permitted)
    return "書き込みが許されていません。ほかのアプリで開いていれば閉じます。フォルダの許可が無い時は、別の場所に保存します";
  if (why == std::errc::device_or_resource_busy || why == std::errc::text_file_busy)
    return "ほかのアプリがこのファイルを使っています。そちらを閉じてから、もう一度書きます";
  // Not the system's own sentence: on Windows it comes in the code page of the PC, not in UTF-8.
  return "ディスクに書けませんでした" + (why ? "（番号 " + std::to_string(why.value()) + "）" : std::string());
}

NewFile::NewFile(const std::string& path) : path_(path), target_(fs::u8path(path)) {
  std::error_code ec;
  if (fs::is_symlink(target_, ec)) {
    const fs::path real = fs::weakly_canonical(target_, ec);
    if (!ec) target_ = real;
  }
  const auto kind = fs::status(target_, ec).type();
  direct_ = kind == fs::file_type::character || kind == fs::file_type::fifo;
  temp_ = target_;
  if (direct_) return;
  const std::string suffix = freshSuffix();
  temp_ += suffix;
#ifdef _WIN32
  // Lane codereview20: a file whose own path is within Windows' 260, opened as any other: the name of the new one beside it is
  // longer and went over it, and the file could never be saved (「フォルダがありません」). Both by their long form.
  if (const fs::path whole = fs::absolute(temp_, ec).lexically_normal().make_preferred(); !ec && whole.native().size() >= 260) {
    const std::wstring& full = whole.native();
    if (full.rfind(L"\\\\?\\", 0) != 0) {
      const std::wstring longForm = full.rfind(L"\\\\", 0) == 0 ? L"\\\\?\\UNC\\" + full.substr(2) : L"\\\\?\\" + full;
      temp_ = fs::path(longForm);
      target_ = fs::path(longForm.substr(0, longForm.size() - suffix.size()));
    }
  }
#endif
}

NewFile::~NewFile() {
  std::error_code ignored;
  if (!direct_) fs::remove(temp_, ignored);
}

Status NewFile::ready() const {
  std::error_code ec;
  const fs::path folder = target_.has_parent_path() ? target_.parent_path() : fs::path(".");
  if (!fs::is_directory(folder, ec))
    return Status::failure("「" + path_ + "」に書けません：" + fileTrouble(std::make_error_code(std::errc::no_such_file_or_directory)));
  if (temp_.filename().native().size() > 255)  // one name's own limit, with what the new file's name adds
    return Status::failure("「" + path_ + "」に書けません：" + fileTrouble(std::make_error_code(std::errc::filename_too_long)));
#ifdef _WIN32
  // (the file itself over the 260: it could be written by its long form, and not opened again)
  if (const std::wstring& full = target_.native(); full.rfind(L"\\\\?\\", 0) == 0 && full.size() >= 264)
    return Status::failure("「" + path_ + "」に書けません：" + fileTrouble(std::make_error_code(std::errc::filename_too_long)));
#endif
  const auto there = fs::status(target_, ec);
  if (there.type() == fs::file_type::directory) return Status::failure("「" + path_ + "」に書けません：同じ名前のフォルダがあります");
  if (there.type() == fs::file_type::regular && (there.permissions() & fs::perms::owner_write) == fs::perms::none)
    return Status::failure("「" + path_ + "」は読み取り専用です。元のファイルはそのままです。別の名前で保存するか、ファイルのプロパティで読み取り専用を外します");
  return Status::success();
}

Status NewFile::failed(std::uintmax_t needed) const {
  std::error_code why = lastSystemError();
  std::error_code ec;
  if (const auto room = fs::space(temp_.has_parent_path() ? temp_.parent_path() : fs::path("."), ec); !ec && room.available < needed)
    why = std::make_error_code(std::errc::no_space_on_device);
  return Status::failure("「" + path_ + "」に書けません：" + fileTrouble(why));
}

Status NewFile::write(std::string_view bytes) {
  errno = 0;
  std::ofstream out(temp_, std::ios::binary | std::ios::trunc);
  if (out) out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
  if (out) out.close();  // the last of it reaches the disk here: a full one is only known now
  return out ? Status::success() : failed(bytes.size());
}

Status NewFile::commit(std::string_view ending) {
  if (direct_) return Status::success();
  std::error_code ec;
  const std::uintmax_t size = fs::file_size(temp_, ec);
  if (ec || size == 0) return failed(1);
  if (!ending.empty()) {
    std::ifstream in(temp_, std::ios::binary);
    const std::uintmax_t part = size < 1024 ? size : 1024;
    in.seekg(static_cast<std::streamoff>(size - part));
    const std::string last{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
    if (last.find(ending) == std::string::npos) return failed(size);
  }
  errno = 0;
  if (!flushToDisk(temp_.u8string())) return failed(1);
#ifndef _WIN32
  if (const auto there = fs::status(target_, ec); there.type() == fs::file_type::regular) fs::permissions(temp_, there.permissions(), ec);
#endif
  fs::rename(temp_, target_, ec);
  if (ec) return Status::failure("「" + path_ + "」を新しい物に替えられません。元のファイルはそのままです：" + fileTrouble(ec));
#ifndef _WIN32
  if (target_.has_parent_path()) (void)flushToDisk(target_.parent_path().u8string());  // the new name itself
#endif
  return Status::success();
}

Status writeWholeFile(const std::string& path, std::string_view bytes) {
  NewFile file(path);
  if (const Status s = file.ready(); !s) return s;
  if (const Status s = file.write(bytes); !s) return s;
  return file.commit();
}

FileStamp stampOf(const std::string& path, std::string_view bytes) {
  return {bytes.size(), timeOf(fs::u8path(path)), hashOf(bytes)};
}

bool changedSince(const std::string& path, const FileStamp& then) {
  const fs::path p = fs::u8path(path);
  std::error_code ec;
  if (!fs::is_regular_file(p, ec)) return false;
  const std::uintmax_t size = fs::file_size(p, ec);
  if (ec) return false;
  if (size != then.size) return true;
  if (timeOf(p) == then.time) return false;
  std::ifstream in(p, std::ios::binary);
  const std::string bytes{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
  return hashOf(bytes) != then.hash;
}

}  // namespace sbr
