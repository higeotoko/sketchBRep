#include "sbr/WallSupport.h"
#include "sbr/FrameLine.h"  // lane outerface1: by the line a timber belongs to

#include <algorithm>
#include <cmath>
#include <gp_Ax1.hxx>

#include "sbr/ConstructionFrame.h"
#include "sbr/ConstructionWall.h"

namespace sbr::construction {
namespace {
constexpr double kPostHalf = 45;     // most of a 105 column stands in its wall: its faces reach this far each side of the line
constexpr double kEndGap = 160;      // a wall stops at the face, or the middle, of the one it meets
constexpr double kHeightPart = 0.6;  // of its storey: a wall lower than this is a 腰壁
std::string mm(double v) {
  std::string digits = std::to_string(std::llround(std::abs(v)));
  for (int k = static_cast<int>(digits.size()) - 3; k > 0; k -= 3) digits.insert(static_cast<std::size_t>(k), ",");
  return digits;
}
}  // namespace

std::vector<DrawnWall> drawnWalls(const doc::Document& d) {
  std::vector<DrawnWall> out;
  for (const auto& o : d.objects()) {
    const auto kind = o.attributes.find("kind");
    if (kind == o.attributes.end() || kind->second != "wall" || o.isContainer()) continue;
    const Bnd_Box box = construction::lineBounds(d, o);
    if (box.IsVoid()) continue;
    double x0, y0, z0, x1, y1, z1;
    box.Get(x0, y0, z0, x1, y1, z1);
    DrawnWall w;
    w.id = o.id, w.name = o.name.empty() ? o.id : o.name, w.z0 = z0, w.z1 = z1;
    const auto line = wallReferenceLine(o, d);
    if (line) {
      const gp_Dir dir = line->Direction();
      if (std::abs(dir.X()) < 0.9999 && std::abs(dir.Y()) < 0.9999) continue;  // askew: holds no wall of the calculation
      w.alongX = std::abs(dir.X()) > std::abs(dir.Y());
    } else {
      w.alongX = x1 - x0 >= y1 - y0;
    }
    w.across0 = w.alongX ? y0 : x0, w.across1 = w.alongX ? y1 : x1;
    w.a = w.alongX ? x0 : y0, w.b = w.alongX ? x1 : y1;
    w.line = line ? (w.alongX ? line->Location().Y() : line->Location().X()) : (w.across0 + w.across1) / 2;
    out.push_back(w);
  }
  return out;
}

std::vector<std::string> bearingWallsOff(const doc::Document& d) {
  std::vector<std::string> out;
  const std::string& saved = d.settings().wallCalculation;
  if (saved.empty() || saved == "{}" || drawnWalls(d).empty()) return out;
  const auto made = checkWallQuantity(d, R"({"support_only":true})");
  const nlohmann::json report = made ? nlohmann::json::parse(*made, nullptr, false) : nlohmann::json();
  if (!report.is_object() || !report.contains("walls_off")) return out;
  for (const auto& w : report.at("walls_off")) out.push_back(w.at("text").get<std::string>());
  return out;
}

std::vector<BearingBand> bearingBands(const doc::Document& d) {
  std::vector<BearingBand> out;
  const std::string& saved = d.settings().wallCalculation;
  if (saved.empty() || saved == "{}" || drawnWalls(d).empty()) return out;
  const auto made = checkWallQuantity(d, R"({"support_only":true})");
  const nlohmann::json report = made ? nlohmann::json::parse(*made, nullptr, false) : nlohmann::json();
  if (!report.is_object() || !report.contains("bands")) return out;
  for (const auto& w : report.at("bands")) {
    BearingBand band;
    band.alongX = w.at("along_x").get<bool>(), band.line = w.at("line").get<double>();
    band.a = w.at("a").get<double>(), band.b = w.at("b").get<double>();
    band.z0 = w.at("z0").get<double>(), band.z1 = w.at("z1").get<double>(), band.off = w.at("off").get<bool>();
    out.push_back(band);
  }
  return out;
}

std::vector<doc::ObjectId> membersOutsideWalls(const doc::Document& d) {
  struct Box {
    double x0 = 0, y0 = 0, z0 = 0, x1 = 0, y1 = 0, z1 = 0;
  };
  const auto boxOf = [&](const doc::Object& o) -> std::optional<Box> {
    const Bnd_Box b = construction::lineBounds(d, o);
    if (b.IsVoid()) return std::nullopt;
    Box r;
    b.Get(r.x0, r.y0, r.z0, r.x1, r.y1, r.z1);
    return r;
  };
  // A wall askew is read by the box round it: rather a member too few than one told wrongly.
  std::vector<Box> walls;
  for (const auto& o : d.objects()) {
    const auto kind = o.attributes.find("kind");
    if (kind == o.attributes.end() || kind->second != "wall" || o.isContainer()) continue;
    if (const auto b = boxOf(o)) walls.push_back(*b);
  }
  std::vector<doc::ObjectId> out;
  if (walls.empty()) return out;
  struct Loose {
    doc::ObjectId id;
    double x = 0, y = 0, z = 0;
  };
  std::vector<Loose> off, columns;
  for (const auto& o : d.objects()) {
    const auto kind = o.attributes.find("kind");
    if (kind == o.attributes.end() || !o.attributes.count("frame_key")) continue;
    const std::string& k = kind->second;
    const bool column = k == "column" || k == "through_column";
    if (!column && k != "stud" && k != "opening_stud" && k != "brace" && k != "lintel" && k != "window_sill") continue;
    const auto b = boxOf(o);
    if (!b) continue;
    const Loose at{o.id, (b->x0 + b->x1) / 2, (b->y0 + b->y1) / 2, (b->z0 + b->z1) / 2};
    bool storey = false, held = false;  // a storey with no wall drawn is a frame alone
    for (const Box& w : walls) {
      if (at.z < w.z0 - 1 || at.z > w.z1 + 1) continue;
      storey = true;
      if (at.x > w.x0 - kEndGap && at.x < w.x1 + kEndGap && at.y > w.y0 - 1 && at.y < w.y1 + 1) held = true;
      if (at.y > w.y0 - kEndGap && at.y < w.y1 + kEndGap && at.x > w.x0 - 1 && at.x < w.x1 + 1) held = true;
      if (held) break;
    }
    if (!storey || held) continue;
    (column ? columns : off).push_back(at);
  }
  for (const Loose& m : off) out.push_back(m.id);
  for (const Loose& c : columns)
    for (const Loose& m : off) {
      if (std::abs(c.z - m.z) > 1500) continue;
      const double dx = std::abs(c.x - m.x), dy = std::abs(c.y - m.y);
      if ((dx > 60 || dy > 1000) && (dy > 60 || dx > 1000)) continue;
      out.push_back(c.id);
      break;
    }
  return out;
}

std::string wallMissing(const std::vector<DrawnWall>& walls, const WallInterval& at) {
  const double height = at.z1 ? *at.z1 - at.z0 : 2400;
  std::vector<std::pair<double, double>> spans, low;
  const DrawnWall* beside = nullptr;  // the nearest one along it: where the wall went, likely
  double nearest = 1e300;
  for (const auto& w : walls) {
    if (w.alongX != at.alongX) continue;
    if (w.z1 < at.z0 + 300 || w.z0 > at.z0 + height / 2) continue;  // another storey's
    const double overlap = std::min(w.b, at.b) - std::max(w.a, at.a);
    if (overlap <= 1) continue;
    // A wall thinner than the column (or off its middle): the column's line in it is enough.
    const double reach = std::min(kPostHalf, std::max(0.0, (w.across1 - w.across0) / 2 - 1));
    if (w.across0 > at.line - reach || w.across1 < at.line + reach) {
      const double away = std::max(w.across0 - at.line, at.line - w.across1);
      if (away < nearest) nearest = away, beside = &w;
      continue;
    }
    if (!at.partial && w.z1 < at.z0 + height * kHeightPart) {
      low.push_back({w.a, w.b});
      continue;
    }
    spans.push_back({w.a, w.b});
  }
  const auto open = [&](std::vector<std::pair<double, double>> list) {  // the longest stretch with no wall
    std::sort(list.begin(), list.end());
    double to = at.a, most = 0;
    for (const auto& [s0, s1] : list) most = std::max(most, std::min(s0, at.b) - to), to = std::max(to, s1);
    return std::max(most, at.b - to);
  };
  if (open(spans) <= kEndGap) return {};
  if (!low.empty()) {
    std::vector<std::pair<double, double>> both = spans;
    both.insert(both.end(), low.begin(), low.end());
    if (open(both) <= kEndGap) return "描いた壁の高さが、この階の横架材まで届いていません";
  }
  if (!spans.empty()) return "描いた壁が短くなっていて、この区間のうち " + mm(open(spans)) + " mm に壁がありません";
  std::string text = "この区間に、描いた壁がありません（壁が動いたか、消えています）";
  if (beside && nearest < 1000)
    text += "。平行な壁「" + beside->name + "」が " + mm(std::abs(beside->line - at.line)) + " mm 離れた所にあります";
  return text;
}
}  // namespace sbr::construction
