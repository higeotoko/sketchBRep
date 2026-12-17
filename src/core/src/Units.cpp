#include "sbr/Units.h"

#include <cctype>
#include <cmath>
#include <locale>
#include <sstream>

namespace sbr::units {
namespace {

std::string_view trim(std::string_view s) {
  while (!s.empty() && std::isspace(static_cast<unsigned char>(s.front()))) s.remove_prefix(1);
  while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back()))) s.remove_suffix(1);
  return s;
}

std::string lower(std::string_view s) {
  std::string out(s);
  for (char& c : out) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  return out;
}

}  // namespace

std::optional<double> parseLength(std::string_view text) {
  text = trim(text);
  if (text.empty()) return std::nullopt;
  // Feet and inches together (SketchUp): 3'6", 3' 6", 3'6, -3'6.5" (3' alone
  // is feet below).
  if (const std::size_t foot = text.find('\''); foot != std::string_view::npos && foot + 1 < text.size()) {
    const auto feet = parseLength(std::string(text.substr(0, foot)) + "ft");
    std::string inches(trim(text.substr(foot + 1)));
    if (!feet || inches.empty() || inches.front() == '-' || inches.front() == '+') return std::nullopt;
    if (inches.back() != '"') inches += "in";
    const auto more = parseLength(inches);
    if (!more) return std::nullopt;
    return text.front() == '-' ? *feet - *more : *feet + *more;
  }

  std::size_t numberEnd = 0;
  while (numberEnd < text.size()) {
    const char c = text[numberEnd];
    if (std::isdigit(static_cast<unsigned char>(c)) || c == '.' || c == '-' || c == '+' ||
        ((c == 'e' || c == 'E') && numberEnd > 0 && numberEnd + 1 < text.size() &&
         (std::isdigit(static_cast<unsigned char>(text[numberEnd + 1])) ||
          text[numberEnd + 1] == '-' || text[numberEnd + 1] == '+'))) {
      ++numberEnd;
    } else {
      break;
    }
  }
  if (numberEnd == 0) return std::nullopt;

  // Locale independent number parsing ("." is always the decimal separator).
  std::istringstream stream{std::string(text.substr(0, numberEnd))};
  stream.imbue(std::locale::classic());
  double value = 0.0;
  stream >> value;
  if (stream.fail() || !stream.eof() || !std::isfinite(value)) return std::nullopt;

  const std::string suffix = lower(trim(text.substr(numberEnd)));
  double scale = 1.0;
  if (suffix.empty() || suffix == "mm") {
    scale = 1.0;
  } else if (suffix == "cm") {
    scale = 10.0;
  } else if (suffix == "m") {
    scale = 1000.0;
  } else if (suffix == "in" || suffix == "\"") {
    scale = 25.4;
  } else if (suffix == "ft" || suffix == "'") {
    scale = 304.8;
  } else {
    return std::nullopt;
  }
  return value * scale;
}

std::optional<std::vector<double>> parseLengthList(std::string_view text) {
  std::vector<double> values;
  std::size_t start = 0;
  while (start <= text.size()) {
    std::size_t end = text.find_first_of(",;", start);
    if (end == std::string_view::npos) end = text.size();
    const auto value = parseLength(text.substr(start, end - start));
    if (!value) return std::nullopt;
    values.push_back(*value);
    start = end + 1;
  }
  return values;
}

std::optional<std::vector<std::optional<double>>> parseLengthSlots(std::string_view text) {
  std::vector<std::optional<double>> values;
  bool any = false;
  std::size_t start = 0;
  while (start <= text.size()) {
    std::size_t end = text.find_first_of(",;", start);
    if (end == std::string_view::npos) end = text.size();
    const std::string_view item = trim(text.substr(start, end - start));
    if (item.empty()) {
      values.emplace_back();
    } else {
      const auto value = parseLength(item);
      if (!value) return std::nullopt;
      values.emplace_back(*value);
      any = true;
    }
    start = end + 1;
  }
  if (!any) return std::nullopt;
  return values;
}

std::optional<std::vector<double>> parseSpacingList(std::string_view text) {
  std::vector<double> values;
  if (text.find_first_not_of(" \t") == std::string_view::npos) return values;
  std::size_t start = 0;
  while (start <= text.size()) {
    std::size_t end = text.find_first_of(",;", start);
    if (end == std::string_view::npos) end = text.size();
    std::string_view item = text.substr(start, end - start);
    int repeat = 1;
    const std::size_t times = item.find_first_of("*x");
    if (times != std::string_view::npos) {
      const std::string count(item.substr(times + 1));
      std::size_t used = 0;
      int n = 0;
      try {
        n = std::stoi(count, &used);
      } catch (...) {
        return std::nullopt;
      }
      if (count.find_first_not_of(" \t", used) != std::string::npos || n < 1 || n > 1000) return std::nullopt;
      repeat = n;
      item = item.substr(0, times);
    }
    const auto value = parseLength(item);
    if (!value) return std::nullopt;
    values.insert(values.end(), static_cast<std::size_t>(repeat), *value);
    start = end + 1;
  }
  return values;
}

std::string formatLength(double mm, int decimals) {
  std::ostringstream stream;
  stream.imbue(std::locale::classic());
  stream.setf(std::ios::fixed);
  stream.precision(decimals);
  stream << mm << " mm";
  return stream.str();
}

std::optional<double> parseBearing(std::string_view text) {
  std::string s(trim(text));
  double side = 1.0;
  bool sided = false;
  for (const auto& [word, sign] : {std::pair<std::string_view, double>{"東へ", 1.0}, {"西へ", -1.0}, {"東", 1.0}, {"西", -1.0}})
    if (s.compare(0, word.size(), word) == 0) {
      side = sign;
      sided = true;
      s.erase(0, word.size());
      break;
    }
  std::string_view rest = trim(s);
  double sign = 1.0;
  if (!rest.empty() && (rest.front() == '-' || rest.front() == '+')) {
    if (sided) return std::nullopt;  // 「西へ -5」: one way of saying the side
    sign = rest.front() == '-' ? -1.0 : 1.0;
    rest.remove_prefix(1);
  }
  // Up to three numbers, each with its unit or (without one) degrees, minutes, seconds in turn.
  double parts[3] = {0.0, 0.0, 0.0};
  bool given[3] = {false, false, false};
  int next = 0;
  auto startsWith = [&rest](std::string_view w) { return rest.substr(0, w.size()) == w; };
  while (true) {
    rest = trim(rest);
    if (rest.empty()) break;
    std::size_t n = 0;
    while (n < rest.size() && (std::isdigit(static_cast<unsigned char>(rest[n])) || rest[n] == '.')) ++n;
    if (n == 0) return std::nullopt;
    std::istringstream number{std::string(rest.substr(0, n))};
    number.imbue(std::locale::classic());
    double v = 0.0;
    if (!(number >> v) || !number.eof()) return std::nullopt;
    rest.remove_prefix(n);
    rest = trim(rest);
    int slot = next;
    for (const auto& [unit, which] :
         {std::pair<std::string_view, int>{"°", 0}, {"度", 0}, {"″", 2}, {"′′", 2}, {"''", 2}, {"\"", 2}, {"秒", 2},
          {"′", 1}, {"'", 1}, {"分", 1}})
      if (startsWith(unit)) {
        slot = which;
        rest.remove_prefix(unit.size());
        break;
      }
    if (slot > 2 || slot < next || given[slot]) return std::nullopt;
    parts[slot] = v;
    given[slot] = true;
    next = slot + 1;
  }
  if (!given[0] && !given[1] && !given[2]) return std::nullopt;
  if (parts[1] >= 60.0 || parts[2] >= 60.0) return std::nullopt;
  if ((given[1] || given[2]) && parts[0] != std::floor(parts[0])) return std::nullopt;  // 5.5°30′
  return side * sign * (parts[0] + parts[1] / 60.0 + parts[2] / 3600.0);
}

std::string formatDegreesDms(double degrees) {
  long long seconds = std::llround(std::abs(degrees) * 3600.0);
  const long long d = seconds / 3600, m = seconds / 60 % 60, s = seconds % 60;
  std::string out = std::to_string(d) + "°";
  if (m || s) out += std::to_string(m) + "′";
  if (s) out += std::to_string(s) + "″";
  return out;
}

std::string formatBearing(double degrees) {
  const double a = std::remainder(degrees, 360.0);
  if (std::llround(std::abs(a) * 3600.0) == 0) return "0°";
  return (a > 0 ? "東へ " : "西へ ") + formatDegreesDms(a);
}

}  // namespace sbr::units
