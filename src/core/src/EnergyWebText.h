// docs/lanes/energy5.md: the small text tools of the national web programs' XML (energy4's envelope, energy5's house),
// kept in one place. Internal to the core.
#pragma once

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <map>
#include <optional>
#include <string>

namespace sbr::doc::web_text {

inline std::string fixed(double v, int decimals) {
  char buffer[64];
  std::snprintf(buffer, sizeof buffer, "%.*f", decimals, v);
  std::string s = buffer;
  if (s == "-0" || s.rfind("-0.", 0) == 0) {  // no "-0.000"
    bool zero = true;
    for (char c : s)
      if (c >= '1' && c <= '9') zero = false;
    if (zero) s.erase(0, 1);
  }
  return s;
}

inline std::string escape(const std::string& s) {
  std::string out;
  for (char c : s) {
    switch (c) {
      case '&': out += "&amp;"; break;
      case '<': out += "&lt;"; break;
      case '>': out += "&gt;"; break;
      case '"': out += "&quot;"; break;
      case '\'': out += "&apos;"; break;
      default: out += c;
    }
  }
  return out;
}

inline std::string unescape(const std::string& s) {
  std::string out;
  for (std::size_t i = 0; i < s.size(); ++i) {
    if (s[i] != '&') {
      out += s[i];
      continue;
    }
    const std::size_t end = s.find(';', i);
    if (end == std::string::npos) {
      out += s[i];
      continue;
    }
    const std::string name = s.substr(i + 1, end - i - 1);
    if (name == "amp") out += '&';
    else if (name == "lt") out += '<';
    else if (name == "gt") out += '>';
    else if (name == "quot") out += '"';
    else if (name == "apos") out += '\'';
    else out += s.substr(i, end - i + 1);
    i = end;
  }
  return out;
}

inline std::string fnv(const std::string& s) {
  std::uint64_t h = 1469598103934665603ULL;
  for (unsigned char c : s) {
    h ^= c;
    h *= 1099511628211ULL;
  }
  char buffer[17];
  std::snprintf(buffer, sizeof buffer, "%016llx", static_cast<unsigned long long>(h));
  return buffer;
}


inline std::optional<double> number(const std::map<std::string, std::string>& attrs, const char* key) {
  const auto it = attrs.find(key);
  if (it == attrs.end() || it->second.empty()) return std::nullopt;
  char* end = nullptr;
  const double v = std::strtod(it->second.c_str(), &end);
  if (end == it->second.c_str()) return std::nullopt;
  return v;
}

// The attributes of the first element `tag` at or after `from` (a plain reading: name="value" pairs).
inline std::map<std::string, std::string> attributesOf(const std::string& xml, const std::string& tag, std::size_t& from) {
  std::map<std::string, std::string> out;
  std::size_t at = from;
  for (;;) {
    at = xml.find("<" + tag, at);
    if (at == std::string::npos) {
      from = std::string::npos;
      return out;
    }
    const char next = at + 1 + tag.size() < xml.size() ? xml[at + 1 + tag.size()] : '>';
    if (next == ' ' || next == '>' || next == '/' || next == '\n' || next == '\r' || next == '\t') break;
    at += 1;
  }
  const std::size_t end = xml.find('>', at);
  if (end == std::string::npos) {
    from = std::string::npos;
    return out;
  }
  std::size_t i = at + 1 + tag.size();
  while (i < end) {
    while (i < end && (xml[i] == ' ' || xml[i] == '\n' || xml[i] == '\r' || xml[i] == '\t' || xml[i] == '/')) ++i;
    const std::size_t eq = xml.find('=', i);
    if (eq == std::string::npos || eq >= end) break;
    std::string name = xml.substr(i, eq - i);
    while (!name.empty() && name.back() == ' ') name.pop_back();
    std::size_t q = eq + 1;
    while (q < end && xml[q] == ' ') ++q;
    if (q >= end || (xml[q] != '"' && xml[q] != '\'')) break;
    const char quote = xml[q];
    const std::size_t close = xml.find(quote, q + 1);
    if (close == std::string::npos || close > end) break;
    out[name] = unescape(xml.substr(q + 1, close - q - 1));
    i = close + 1;
  }
  from = end + 1;
  return out;
}

// The words of the error elements (<Message>…</Message>) or the body's start, without the tags.
inline std::string errorWords(const std::string& body) {
  std::string words;
  for (std::size_t at = body.find("<Message>"); at != std::string::npos; at = body.find("<Message>", at + 1)) {
    const std::size_t end = body.find("</Message>", at);
    if (end == std::string::npos) break;
    words += (words.empty() ? "" : "\n") + unescape(body.substr(at + 9, end - at - 9));
  }
  if (!words.empty()) return words;
  std::string plain;
  bool inTag = false;
  for (char c : body) {
    if (c == '<') inTag = true;
    else if (c == '>') {
      inTag = false;
      plain += ' ';
    } else if (!inTag) plain += c;
  }
  std::string squeezed;
  for (char c : plain) {
    if ((c == ' ' || c == '\n' || c == '\r' || c == '\t') && (squeezed.empty() || squeezed.back() == ' ')) continue;
    squeezed += (c == '\n' || c == '\r' || c == '\t') ? ' ' : c;
  }
  if (squeezed.size() > 600) {
    std::size_t cut = 600;
    while (cut > 0 && (static_cast<unsigned char>(squeezed[cut]) & 0xC0) == 0x80) --cut;  // not inside a UTF-8 letter
    squeezed = squeezed.substr(0, cut) + "…";
  }
  return squeezed;
}


}  // namespace sbr::doc::web_text
