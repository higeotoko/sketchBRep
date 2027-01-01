#include "sbr/InputGuard.h"

#include <algorithm>
#include <array>
#include <filesystem>
#include <fstream>
#include <istream>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <fcntl.h>
#include <unistd.h>
#endif

namespace sbr {
namespace {
// The length of the UTF-8 character at `at`; 0 when it is not one (cut off, overlong, a surrogate, past U+10FFFF).
std::size_t characterAt(std::string_view s, std::size_t at) {
  const auto byte = [&](std::size_t i) { return static_cast<unsigned char>(s[i]); };
  const unsigned char c = byte(at);
  if (c < 0x80) return 1;
  const std::size_t n = c >= 0xC2 && c <= 0xDF ? 2 : (c & 0xF0) == 0xE0 ? 3 : c >= 0xF0 && c <= 0xF4 ? 4 : 0;
  if (n == 0 || n > s.size() - at) return 0;
  for (std::size_t k = 1; k < n; ++k)
    if ((byte(at + k) & 0xC0) != 0x80) return 0;
  const unsigned char d = byte(at + 1);
  if ((c == 0xE0 && d < 0xA0) || (c == 0xED && d > 0x9F) || (c == 0xF0 && d < 0x90) || (c == 0xF4 && d > 0x8F)) return 0;
  return n;
}
}  // namespace

bool validUtf8(std::string_view text) {
  for (std::size_t i = 0; i < text.size();) {
    const std::size_t n = characterAt(text, i);
    if (n == 0) return false;
    i += n;
  }
  return true;
}

std::string cleanUtf8(const std::string& text) {
  if (validUtf8(text)) return text;
  std::string out;
  for (std::size_t i = 0; i < text.size();) {
    const std::size_t n = characterAt(text, i);
    if (n == 0) {
      out += "\xEF\xBF\xBD";
      ++i;
    } else {
      out.append(text, i, n);
      i += n;
    }
  }
  return out;
}

bool jsonNestingWithin(std::string_view json, std::size_t most) {
  std::size_t depth = 0;
  bool inText = false;
  for (std::size_t i = 0; i < json.size(); ++i) {
    const char c = json[i];
    if (inText) {
      if (c == '\\') ++i;
      else if (c == '"') inText = false;
    } else if (c == '"') {
      inText = true;
    } else if (c == '[' || c == '{') {
      if (++depth > most) return false;
    } else if ((c == ']' || c == '}') && depth > 0) {
      --depth;
    }
  }
  return true;
}

std::string refusedFile(const std::string& path, const std::string& why) {
  return "「" + path + "」は読めません：" + why + "。開いているモデルはそのままです";
}

std::string whyNotRead(const std::string& path) {
  namespace fs = std::filesystem;
  std::error_code ec;
  const fs::path file = fs::u8path(path);
  const fs::file_status what = fs::status(file, ec);
  if (!fs::exists(what)) return refusedFile(path, "ファイルがありません");
  if (fs::is_directory(what)) return refusedFile(path, "フォルダです");
  if (!fs::is_regular_file(what)) return refusedFile(path, "ふつうのファイルではありません");
  const std::uintmax_t size = fs::file_size(file, ec);
  if (ec) return refusedFile(path, "大きさが分かりません");
  if (size == 0) return refusedFile(path, "中身が空です");
  if (size > kMostFileBytes)
    return refusedFile(path, std::to_string(size >> 20) + " MB あります（読めるのは " + std::to_string(kMostFileBytes >> 20) + " MB まで）");
  return {};
}

Result<std::string> wholeFile(const std::string& path) {
  using R = Result<std::string>;
  if (const std::string why = whyNotRead(path); !why.empty()) return R::failure(why);
  std::ifstream in(std::filesystem::u8path(path), std::ios::binary | std::ios::ate);
  const std::streamoff size = in ? static_cast<std::streamoff>(in.tellg()) : -1;
  if (size < 0) return R::failure(refusedFile(path, "ほかのアプリが使っているか、読む許可がありません"));
  std::string bytes(static_cast<std::size_t>(size), '\0');
  in.seekg(0);
  if (size > 0 && !in.read(bytes.data(), size)) return R::failure(refusedFile(path, "終わりまで読めませんでした"));
  return bytes;
}

Result<std::string> wholeJson(const std::string& path) {
  auto bytes = wholeFile(path);
  if (bytes && !jsonNestingWithin(*bytes, kMostCommandNesting)) return Result<std::string>::failure(refusedFile(path, "かっこの入れ子が深すぎます"));
  return bytes;
}

bool lineWithin(std::istream& in, std::string& line, std::size_t most, bool& tooLong) {
  line.clear();
  tooLong = false;
  bool any = false;
  std::streambuf* from = in.rdbuf();
  for (int c = from->sbumpc();; c = from->sbumpc()) {
    if (c == std::char_traits<char>::eof()) {
      in.setstate(any ? std::ios::eofbit : std::ios::eofbit | std::ios::failbit);
      return any;
    }
    any = true;
    if (c == '\n') return true;
    if (tooLong) continue;
    if (line.size() >= most) {
      tooLong = true;
      std::string().swap(line);
    } else {
      line += static_cast<char>(c);
    }
  }
}

namespace {
std::uint32_t crcOf(std::string_view bytes) {
  static const std::array<std::uint32_t, 256> table = [] {
    std::array<std::uint32_t, 256> t{};
    for (std::uint32_t n = 0; n < 256; ++n) {
      std::uint32_t c = n;
      for (int k = 0; k < 8; ++k) c = c & 1 ? 0xEDB88320u ^ (c >> 1) : c >> 1;
      t[n] = c;
    }
    return t;
  }();
  std::uint32_t c = 0xFFFFFFFFu;
  for (const char b : bytes) c = table[(c ^ static_cast<unsigned char>(b)) & 0xFF] ^ (c >> 8);
  return c ^ 0xFFFFFFFFu;
}
const char* const kCut = "画像が途中で切れています";
const char* const kChanged = "画像の中身が壊れています";
}  // namespace

PictureHead pictureHead(const std::string& b) {
  PictureHead out;
  const auto at = [&](std::size_t i) { return i < b.size() ? static_cast<std::uint32_t>(static_cast<unsigned char>(b[i])) : 0u; };
  const auto big16 = [&](std::size_t i) { return static_cast<int>(at(i) << 8 | at(i + 1)); };
  const auto big32 = [&](std::size_t i) { return at(i) << 24 | at(i + 1) << 16 | at(i + 2) << 8 | at(i + 3); };
  const auto small16 = [&](std::size_t i) { return static_cast<int>(at(i) | at(i + 1) << 8); };
  const auto small32 = [&](std::size_t i) { return at(i) | at(i + 1) << 8 | at(i + 2) << 16 | at(i + 3) << 24; };
  const auto size = [&](std::uint32_t w, std::uint32_t h) {
    if (w == 0 || h == 0 || w > 0x7FFFFFFFu || h > 0x7FFFFFFFu) return false;
    out.width = static_cast<int>(w), out.height = static_cast<int>(h);
    if (std::uint64_t{w} * h > kMostPicturePoints)
      out.broken = "画像が大きすぎます（" + std::to_string(w) + " × " + std::to_string(h) + " 点。" + std::to_string(kMostPicturePoints / 1000000) + " 百万点まで）";
    return true;
  };
  if (b.compare(0, 8, "\x89PNG\r\n\x1a\n") == 0) {  // parts, each with its length, its name and a sum of its bytes
    bool ended = false, data = false;
    for (std::size_t i = 8; !ended && out.broken.empty();) {
      const std::uint64_t length = big32(i);
      if (i + 12 > b.size() || length > b.size() - i - 12) {
        out.broken = kCut;
        break;
      }
      const std::size_t n = static_cast<std::size_t>(length);
      if (crcOf(std::string_view(b).substr(i + 4, n + 4)) != big32(i + 8 + n)) {
        // (a part that is not needed to draw it, a date or a remark: its name begins small)
        if (!(at(i + 4) & 0x20)) out.broken = kChanged;
      } else if (b.compare(i + 4, 4, "IHDR") == 0 && n == 13) {
        if (!size(big32(i + 8), big32(i + 12))) return {};
      }
      data = data || b.compare(i + 4, 4, "IDAT") == 0;
      ended = b.compare(i + 4, 4, "IEND") == 0;
      i += 12 + n;
    }
    if (out.broken.empty() && (out.width == 0 || !data)) out.broken = kChanged;
    return out;
  }
  if (b.compare(0, 4, "GIF8") == 0 && b.size() >= 13) {
    if (!size(static_cast<std::uint32_t>(small16(6)), static_cast<std::uint32_t>(small16(8)))) return {};
    std::size_t i = 13 + (at(10) & 0x80 ? std::size_t{3} << ((at(10) & 7) + 1) : 0);
    const auto pieces = [&] {  // small pieces, each with its length, to one of none
      while (i < b.size() && at(i) != 0) i += 1 + at(i);
      ++i;
    };
    bool picture = false;
    while (out.broken.empty()) {
      if (i >= b.size()) out.broken = kCut;
      else if (at(i) == 0x3B) break;
      else if (at(i) == 0x21) i += 2, pieces();
      else if (at(i) == 0x2C) {
        if (small16(i + 1) + small16(i + 5) > 65535 || small16(i + 3) + small16(i + 7) > 65535) out.broken = kChanged;
        i += 10 + (at(i + 9) & 0x80 ? std::size_t{3} << ((at(i + 9) & 7) + 1) : 0) + 1;
        pieces();
        picture = true;
      } else out.broken = kChanged;
    }
    if (out.broken.empty() && !picture) out.broken = kChanged;
    return out;
  }
  if (b.compare(0, 2, "BM") == 0 && b.size() >= 26) {
    const bool old = small32(14) == 12;
    const std::uint32_t tall = old ? static_cast<std::uint32_t>(small16(20)) : small32(22);
    if (!size(old ? static_cast<std::uint32_t>(small16(18)) : small32(18), tall > 0x7FFFFFFFu ? 0u - tall : tall)) return {};  // negative: stored from the top
    const std::uint32_t bits = static_cast<std::uint32_t>(small16(old ? 24 : 28)), packed = old ? 0 : small32(30);
    if (bits != 1 && bits != 4 && bits != 8 && bits != 16 && bits != 24 && bits != 32) out.broken = kChanged;
    const std::uint64_t row = (std::uint64_t{bits} * static_cast<std::uint64_t>(out.width) + 31) / 32 * 4;
    if (out.broken.empty() && (small32(10) >= b.size() || ((packed == 0 || packed == 3) && row * static_cast<std::uint64_t>(out.height) > b.size() - small32(10)))) out.broken = kCut;
    return out;
  }
  if (at(0) == 0xFF && at(1) == 0xD8) {
    std::size_t i = 2;
    while (i + 3 < b.size()) {
      const std::uint32_t marker = at(i + 1);
      if (at(i) != 0xFF) break;
      if (marker == 0xFF) {  // fill byte
        ++i;
        continue;
      }
      if (marker == 0x01 || (marker >= 0xD0 && marker <= 0xD8)) {  // no length follows
        i += 2;
        continue;
      }
      const int length = big16(i + 2);
      if (marker == 0xD9 || length < 2) break;
      if (marker >= 0xC0 && marker <= 0xCF && marker != 0xC4 && marker != 0xC8 && marker != 0xCC && i + 9 < b.size())
        if (!size(static_cast<std::uint32_t>(big16(i + 7)), static_cast<std::uint32_t>(big16(i + 5)))) return {};
      if (marker == 0xDA) {  // the picture itself, to the end's own mark (a camera may write more behind it)
        if (out.width > 0 && out.broken.empty() && b.find("\xFF\xD9", i) == std::string::npos) out.broken = kCut;
        return out;
      }
      i += 2 + static_cast<std::size_t>(length);
    }
    if (out.width > 0 && out.broken.empty()) out.broken = i >= b.size() ? kCut : kChanged;
  }
  return out;
}

bool flushToDisk(const std::string& path) {
#ifdef _WIN32
  const HANDLE file = CreateFileW(std::filesystem::u8path(path).c_str(), GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                  nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
  if (file == INVALID_HANDLE_VALUE) return false;
  const bool done = FlushFileBuffers(file) != 0;
  CloseHandle(file);
  return done;
#else
  const int file = ::open(path.c_str(), O_RDONLY | O_CLOEXEC);
  if (file < 0) return false;
  const bool done = ::fsync(file) == 0;
  ::close(file);
  return done;
#endif
}

}  // namespace sbr
