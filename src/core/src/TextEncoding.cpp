#include "sbr/TextEncoding.h"

#include <algorithm>
#include <cstdint>
#include <map>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#else
#include <cerrno>
#include <iconv.h>
#endif

namespace sbr {

namespace {
std::u32string decode(const std::string& utf8) {
  std::u32string out;
  for (std::size_t i = 0; i < utf8.size();) {
    const unsigned char c = static_cast<unsigned char>(utf8[i]);
    const std::size_t n = c < 0x80 ? 1 : (c & 0xE0) == 0xC0 ? 2 : (c & 0xF0) == 0xE0 ? 3 : (c & 0xF8) == 0xF0 ? 4 : 0;
    char32_t v = n == 1 ? c : n == 2 ? c & 0x1F : n == 3 ? c & 0x0F : c & 0x07;
    bool good = n > 0 && i + n <= utf8.size();
    for (std::size_t k = 1; good && k < n; ++k) {
      const unsigned char d = static_cast<unsigned char>(utf8[i + k]);
      good = (d & 0xC0) == 0x80;
      v = (v << 6) | (d & 0x3F);
    }
    out.push_back(good ? v : U'\uFFFD');
    i += good ? n : 1;
  }
  return out;
}
void encode(std::string& out, char32_t v) {
  if (v < 0x80) {
    out.push_back(static_cast<char>(v));
  } else if (v < 0x800) {
    out.push_back(static_cast<char>(0xC0 | (v >> 6)));
    out.push_back(static_cast<char>(0x80 | (v & 0x3F)));
  } else if (v < 0x10000) {
    out.push_back(static_cast<char>(0xE0 | (v >> 12)));
    out.push_back(static_cast<char>(0x80 | ((v >> 6) & 0x3F)));
    out.push_back(static_cast<char>(0x80 | (v & 0x3F)));
  } else {
    out.push_back(static_cast<char>(0xF0 | (v >> 18)));
    out.push_back(static_cast<char>(0x80 | ((v >> 12) & 0x3F)));
    out.push_back(static_cast<char>(0x80 | ((v >> 6) & 0x3F)));
    out.push_back(static_cast<char>(0x80 | (v & 0x3F)));
  }
}
std::string encode(const std::u32string& s) {
  std::string out;
  for (char32_t v : s) encode(out, v);
  return out;
}

// Characters with no code in Shift_JIS and what is written for them. The first group are the ones the two converters
// (Windows, iconv) treat differently: settled here, so a file is the same from every computer.
const std::map<char32_t, const char32_t*>& written() {
  static const std::map<char32_t, const char32_t*> table = {
      // The code points of the same sign that Shift_JIS has.
      {0x2014, U"\u2015"}, {0x2212, U"\uFF0D"}, {0x301C, U"\uFF5E"}, {0x2016, U"\u2225"}, {0x00A2, U"\uFFE0"},
      {0x00A3, U"\uFFE1"}, {0x00AC, U"\uFFE2"}, {0x00A6, U"\uFFE4"}, {0x00A5, U"\uFFE5"}, {0x203E, U"\uFFE3"},
      {0x00AF, U"\uFFE3"}, {0x00B5, U"\u03BC"}, {0x00B7, U"\u30FB"}, {0x2022, U"\u30FB"}, {0x22C5, U"\u30FB"},
      // Dashes and spaces.
      {0x2010, U"-"}, {0x2011, U"-"}, {0x2012, U"\uFF0D"}, {0x2013, U"\uFF0D"}, {0x00A0, U" "}, {0x2002, U" "},
      {0x2003, U"\u3000"}, {0x2009, U" "}, {0x202F, U" "}, {0x00AD, U""}, {0x200B, U""}, {0x200C, U""}, {0x200D, U""},
      {0x2060, U""}, {0xFEFF, U""}, {0xFE0E, U""}, {0xFE0F, U""},
      // Mathematics. (\uFF3E: the half-width ^ is a command inside a word of Jw_cad and an escape in a DXF.)
      {0x2264, U"\u2266"}, {0x2265, U"\u2267"}, {0x2A7D, U"\u2266"}, {0x2A7E, U"\u2267"}, {0x2248, U"\u2252"},
      {0x2245, U"\u2252"}, {0x2205, U"\u03C6"}, {0x2300, U"\u03C6"}, {0x00D8, U"\u03C6"}, {0x00F8, U"\u03C6"},
      {0x03D5, U"\u03C6"}, {0x2295, U"(+)"}, {0x00BD, U"1/2"}, {0x00BC, U"1/4"}, {0x00BE, U"3/4"}, {0x2044, U"/"},
      {0x2215, U"/"}, {0x2032, U"'"}, {0x2033, U"\""}, {U'^', U"\uFF3E"},
      // Units.
      {0x33A0, U"cm2"}, {0x339F, U"mm2"}, {0x33A2, U"km2"}, {0x33A3, U"mm3"}, {0x33A4, U"cm3"}, {0x33A5, U"m3"},
      {0x33A6, U"km3"}, {0x2113, U"L"}, {0x3397, U"dL"}, {0x3398, U"kL"}, {0x33BE, U"kW"}, {0x33B8, U"kV"},
      {0x3390, U"Hz"}, {0x33A9, U"Pa"}, {0x33AA, U"kPa"}, {0x33AB, U"MPa"}, {0x33C8, U"dB"}, {0x2126, U"\u03A9"},
      // Arrows and marks.
      {0x203A, U"\uFF1E"}, {0x2039, U"\uFF1C"}, {0x00BB, U"\u300B"}, {0x00AB, U"\u300A"}, {0x25B8, U"\uFF1E"},
      {0x25B6, U"\uFF1E"}, {0x25C0, U"\uFF1C"}, {0x25BE, U"\u25BC"}, {0x25B4, U"\u25B2"}, {0x21C4, U"\u21D4"},
      {0x2194, U"\u21D4"}, {0x21C6, U"\u21D4"}, {0x2195, U"\u2191\u2193"}, {0x2611, U"\u25A0"}, {0x2612, U"\u25A0"},
      {0x2610, U"\u25A1"}, {0x2713, U"\u30EC"}, {0x2714, U"\u30EC"}, {0x26A0, U"(!)"}, {0x25AA, U"\u25A0"}, {0x25AB, U"\u25A1"},
      {0x25E6, U"\u25CB"}, {0x26AB, U"\u25CF"}, {0x26AA, U"\u25CB"},
      {0x00A9, U"(C)"}, {0x00AE, U"(R)"}, {0x2122, U"(TM)"}, {0x32FF, U"\u4EE4\u548C"}, {0x00C6, U"AE"}, {0x00E6, U"ae"},
      {0x00DF, U"ss"}, {0x00D0, U"D"}, {0x00F0, U"d"}, {0x0152, U"OE"}, {0x0153, U"oe"}};
  return table;
}
// Letters with accents, by their base letters (U+00C0 - U+00FF; '.' : not a letter of this row).
constexpr char kLatin[] = "AAAAAA.CEEEEIIII.NOOOOO..UUUUY..aaaaaa.ceeeeiiii.nooooo..uuuuy.y";

int superscript(char32_t c) {
  if (c == 0x00B9) return 1;
  if (c == 0x00B2) return 2;
  if (c == 0x00B3) return 3;
  if (c == 0x2070 || (c >= 0x2074 && c <= 0x2079)) return static_cast<int>(c - 0x2070);
  return -1;
}
bool letter(char32_t c) { return (c >= U'a' && c <= U'z') || (c >= U'A' && c <= U'Z'); }
// The dakuten a computer (macOS) writes as a character of its own, put back on its kana; 0: none such.
char32_t voiced(char32_t kana, bool half) {
  const char32_t row = kana >= 0x30A1 && kana <= 0x30FE ? 0x60 : 0;
  const char32_t c = kana - row;
  if (half) return c >= 0x306F && c <= 0x307B && (c - 0x306F) % 3 == 0 ? kana + 2 : 0;
  if (kana == 0x30A6) return 0x30F4;
  if (c >= 0x304B && c <= 0x3061 && (c - 0x304B) % 2 == 0) return kana + 1;
  if (c == 0x3064 || c == 0x3066 || c == 0x3068) return kana + 1;
  return c >= 0x306F && c <= 0x307B && (c - 0x306F) % 3 == 0 ? kana + 1 : 0;
}

// The bytes of a text all of whose characters have a code (the table above done first); nothing when one has none.
std::optional<std::string> shiftJisBytes(const std::string& utf8) {
  if (std::all_of(utf8.begin(), utf8.end(), [](unsigned char c) { return c < 0x80; })) return utf8;
#ifdef _WIN32
  const int wide = MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), nullptr, 0);
  if (wide <= 0) return std::nullopt;
  std::wstring w(static_cast<std::size_t>(wide), L'\0');
  MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), w.data(), wide);
  // No look-alikes (bh² came out as bh2): what has no code is told.
  BOOL lost = FALSE;
  const int bytes = WideCharToMultiByte(932, WC_NO_BEST_FIT_CHARS, w.data(), wide, nullptr, 0, nullptr, &lost);
  if (bytes <= 0 || lost) return std::nullopt;
  std::string out(static_cast<std::size_t>(bytes), '\0');
  WideCharToMultiByte(932, WC_NO_BEST_FIT_CHARS, w.data(), wide, out.data(), bytes, nullptr, nullptr);
  return out;
#else
  iconv_t cd = iconv_open("CP932", "UTF-8");
  if (cd == reinterpret_cast<iconv_t>(-1)) return std::nullopt;
  std::string out(utf8.size() * 2 + 8, '\0');
  char* in = const_cast<char*>(utf8.data());
  std::size_t left = utf8.size(), room = out.size();
  char* o = out.data();
  const std::size_t r = iconv(cd, &in, &left, &o, &room);
  iconv_close(cd);
  if (r == static_cast<std::size_t>(-1)) return std::nullopt;
  out.resize(out.size() - room);
  return out;
#endif
}
bool hasCode(char32_t c) {
  std::string one;
  encode(one, c);
  return shiftJisBytes(one).has_value();
}
}  // namespace

std::string cadText(const std::string& utf8, std::vector<std::string>* without) {
  if (std::all_of(utf8.begin(), utf8.end(), [](unsigned char c) { return c >= 0x20 && c < 0x7F && c != '^'; })) return utf8;
  const std::u32string s = decode(utf8);
  std::u32string out;
  for (std::size_t i = 0; i < s.size(); ++i) {
    const char32_t c = s[i];
    if (c < 0x20 || c == 0x7F) {  // a line feed would end the value in a DXF
      if (c != U'\r') out.push_back(U' ');
      continue;
    }
    if (superscript(c) >= 0 || (c == 0x207B && i + 1 < s.size() && superscript(s[i + 1]) >= 0)) {
      std::u32string digits;
      std::size_t k = i;
      if (c == 0x207B) digits.push_back(U'-'), ++k;  // 10⁻³
      for (; k < s.size() && superscript(s[k]) >= 0; ++k) digits.push_back(U'0' + static_cast<char32_t>(superscript(s[k])));
      std::size_t from = out.size();
      while (from > 0 && letter(out[from - 1])) --from;
      const std::u32string unit = out.substr(from);
      if (k < s.size() && s[k] == U'√') {
        out += digits + U"乗根";  // ⁴√(...): the fourth root
        ++k;
      } else if (unit == U"m" && digits == U"2") {
        out.back() = U'㎡';
      } else if (digits[0] != U'-' && (unit == U"m" || unit == U"mm" || unit == U"cm" || unit == U"km" || unit == U"s")) {
        out += digits;  // mm2, m3: the usual way to write a unit
      } else {
        out += U"＾" + digits;  // bh² is not bh2
      }
      i = k - 1;
      continue;
    }
    if (c == 0x3099 || c == 0x309A) {
      const char32_t v = out.empty() ? 0 : voiced(out.back(), c == 0x309A);
      if (v) out.back() = v;
      else out.push_back(c == 0x3099 ? U'゛' : U'゜');
      continue;
    }
    if (const auto it = written().find(c); it != written().end()) {
      out += it->second;
      continue;
    }
    if (c >= 0x2080 && c <= 0x2089) { out.push_back(U'0' + (c - 0x2080)); continue; }  // subscripts
    if (c >= 0x24B6 && c <= 0x24CF) { out += {U'(', U'A' + (c - 0x24B6), U')'}; continue; }
    if (c >= 0x24D0 && c <= 0x24E9) { out += {U'(', U'a' + (c - 0x24D0), U')'}; continue; }
    if ((c >= 0x3251 && c <= 0x325F) || (c >= 0x32B1 && c <= 0x32BF) || c == 0x24EA) {  // ㉑ - ㊿, ⓪
      const int n = c == 0x24EA ? 0 : static_cast<int>(c >= 0x32B1 ? c - 0x32B1 + 36 : c - 0x3251 + 21);
      out.push_back(U'(');
      for (char d : std::to_string(n)) out.push_back(static_cast<char32_t>(d));
      out.push_back(U')');
      continue;
    }
    if (c >= 0x00C0 && c <= 0x00FF && kLatin[c - 0x00C0] != '.') {
      out.push_back(static_cast<char32_t>(kLatin[c - 0x00C0]));
      continue;
    }
    out.push_back(c);
  }
  std::string text = encode(out);
  if (shiftJisBytes(text)) return text;
  for (char32_t& c : out) {
    if (c < 0x80 || hasCode(c)) continue;
    if (without) {
      std::string one;
      encode(one, c);
      if (std::find(without->begin(), without->end(), one) == without->end()) without->push_back(one);
    }
    c = U'〓';
  }
  return encode(out);
}

std::string toShiftJis(const std::string& utf8) {
  const std::string text = cadText(utf8);
  return shiftJisBytes(text).value_or(std::string(text.size(), '?'));
}

std::optional<std::string> fromShiftJis(const std::string& sjis) {
  bool ascii = true;
  for (unsigned char c : sjis) ascii = ascii && c < 0x80;
  if (ascii) return sjis;
#ifdef _WIN32
  const int wide = MultiByteToWideChar(932, MB_ERR_INVALID_CHARS, sjis.data(), static_cast<int>(sjis.size()), nullptr, 0);
  if (wide <= 0) return std::nullopt;
  std::wstring w(static_cast<std::size_t>(wide), L'\0');
  MultiByteToWideChar(932, MB_ERR_INVALID_CHARS, sjis.data(), static_cast<int>(sjis.size()), w.data(), wide);
  const int bytes = WideCharToMultiByte(CP_UTF8, 0, w.data(), wide, nullptr, 0, nullptr, nullptr);
  if (bytes <= 0) return std::nullopt;
  std::string out(static_cast<std::size_t>(bytes), '\0');
  WideCharToMultiByte(CP_UTF8, 0, w.data(), wide, out.data(), bytes, nullptr, nullptr);
  return out;
#else
  iconv_t cd = iconv_open("UTF-8", "CP932");
  if (cd == reinterpret_cast<iconv_t>(-1)) return std::nullopt;
  std::string out;
  char buffer[256];
  char* in = const_cast<char*>(sjis.data());
  std::size_t left = sjis.size();
  bool ok = true;
  while (left > 0) {
    char* o = buffer;
    std::size_t room = sizeof buffer;
    const std::size_t r = iconv(cd, &in, &left, &o, &room);
    out.append(buffer, static_cast<std::size_t>(o - buffer));
    if (r == static_cast<std::size_t>(-1)) {
      if (errno == E2BIG) continue;
      ok = false;
      break;
    }
  }
  iconv_close(cd);
  if (!ok) return std::nullopt;
  return out;
#endif
}

}  // namespace sbr
