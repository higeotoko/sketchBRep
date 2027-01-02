// Lane sill1: see sbr/doc/SillCheck.h.
#include "sbr/doc/SillCheck.h"
#include "sbr/FrameLine.h"  // lane outerface1: by the line a timber belongs to

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <set>
#include <tuple>

#include <Bnd_Box.hxx>
#include <gp_Trsf.hxx>
#include <gp_Vec.hxx>
#include <nlohmann/json.hpp>

#include "sbr/ConstructionFrame.h"
#include "sbr/ConstructionWall.h"
#include "sbr/doc/MemberCheck.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/PostCheck.h"

namespace sbr::doc {
namespace {
using nlohmann::json;
constexpr double kHair = 1e-9, kPi = 3.14159265358979323846;
const std::vector<std::string> kSizes = {"M12", "M16"};

std::string num(double v, int decimals) {
  char text[64];
  std::snprintf(text, sizeof text, "%.*f", decimals, v == 0 ? 0.0 : v);
  return text;
}
double cut(double v, int decimals) {
  const double k = std::pow(10.0, decimals);
  return std::round(v * k) / k;
}
json maybe(const std::optional<double>& v, int decimals) { return v ? json(cut(*v, decimals)) : json(nullptr); }
std::string attr(const Object& o, const char* key) {
  const auto it = o.attributes.find(key);
  return it == o.attributes.end() ? std::string() : it->second;
}
void add(std::vector<std::string>& list, const std::string& text) {
  if (!text.empty() && std::find(list.begin(), list.end(), text) == list.end()) list.push_back(text);
}
std::string joined(const std::vector<std::string>& list) {
  std::string out;
  for (const auto& t : list) out += (out.empty() ? "" : "／") + t;
  return out;
}
json object(const std::string& text) {
  json all = json::parse(text, nullptr, false);
  return all.is_object() ? all : json::object();
}
json part(const json& j, const char* key) { return j.is_object() && j.contains(key) && j.at(key).is_object() ? j.at(key) : json::object(); }
std::optional<double> numberIn(const json& j, const char* key) {
  if (!j.is_object() || !j.contains(key) || !j.at(key).is_number()) return std::nullopt;
  return j.at(key).get<double>();
}
std::string stringIn(const json& j, const char* key) {
  return j.is_object() && j.contains(key) && j.at(key).is_string() ? j.at(key).get<std::string>() : std::string();
}
bool boolIn(const json& j, const char* key) { return j.is_object() && j.contains(key) && j.at(key).is_boolean() && j.at(key).get<bool>(); }
std::string statusName(const std::string& s) {
  return s == "within" ? "参考値内" : s == "over" ? "参考値を外れる" : s == "not_needed" ? "対象外" : "未評価";
}
bool holdDownMark(const std::string& mark) {
  for (const char* m : {"(へ)", "(と)", "(ち)", "(り)", "(ぬ)"})
    if (mark == m) return true;
  return false;
}

// ---- the model
struct SillPiece {
  ObjectId id;
  gp_Pnt a;
  gp_Dir u;
  double len = 0, width = 0, depth = 0, top = 0;
  double lo = 0, hi = 0;  // the straight run it is part of (pieces end to end), along u from a
  std::string line;
  double at(const gp_Pnt& p) const { return gp_Vec(a, p).Dot(gp_Vec(u)); }
  double off(const gp_Pnt& p) const { return gp_Vec(a, p).Dot(gp_Vec(-u.Y(), u.X(), 0)); }
};
struct Bolt {
  ObjectId id;
  std::string key, size, line;
  gp_Pnt p;
  int sill = -1;
};
struct GroundColumn {
  ObjectId id;
  std::string frameKey, footKey, mark, markFrom;
  std::vector<std::string> names;
  gp_Pnt p;
  double half = 0;  // of its thinner side
  int sill = -1;
  bool wall = true;  // a bearing wall stands at it, or it is not known
  std::set<std::string> pushes;  // structaudit2: the pushes that can pull it up ("X+" "X-" "Y+" "Y-"); empty: not known
};
struct Line {
  std::string key, direction;
  double offset = 0;
  bool wall = true, sill = false;
  std::map<std::string, int> bolts;
  std::vector<std::pair<double, double>> walls = {};  // structaudit2: from, to along it
};
struct Stem {
  double width = 0, fc = 0;
};
struct Site {
  std::vector<SillPiece> sills;
  std::vector<Bolt> bolts;
  std::vector<GroundColumn> columns;
  std::vector<Line> lines;
  std::map<ObjectId, Stem> stems;  // by the sill's id
  int offSill = 0;
  std::vector<std::string> wallOffSill;  // the places of the columns with a bearing wall and no 土台 under them
};

Line* lineAt(std::vector<Line>& lines, const std::string& direction, double offset) {
  for (auto& l : lines)
    if (l.direction == direction && std::abs(l.offset - offset) <= 5) return &l;
  return nullptr;
}
std::string lineKey(const std::string& direction, double offset) { return direction + "@" + std::to_string(std::llround(offset)); }
std::string lineName(const Line& l) {
  return l.direction == "X" ? "Y " + num(l.offset, 0) + " の通り（X方向）" : l.direction == "Y" ? "X " + num(l.offset, 0) + " の通り（Y方向）"
                                                                          : "斜めの通り " + l.key;
}
std::string placeOf(const gp_Pnt& p) { return "X " + num(p.X(), 0) + "・Y " + num(p.Y(), 0); }
// The pushes that can pull a column up, one at a time; not known: any of the four. The two ends of one wall share none.
std::set<std::string> pushesOf(const GroundColumn& c) { return c.pushes.empty() ? std::set<std::string>{"X+", "X-", "Y+", "Y-"} : c.pushes; }

Site siteOf(const Document& d, const json& setting) {
  Site s;
  const auto centre = [&](const Object& o, double& bottom, double& top, double& thin) -> std::optional<gp_Pnt> {
    if (o.shape.IsNull()) return std::nullopt;
    const Bnd_Box b = construction::lineBounds(d, o);
    if (b.IsVoid()) return std::nullopt;
    double x0, y0, z0, x1, y1, z1;
    b.Get(x0, y0, z0, x1, y1, z1);
    bottom = z0, top = z1, thin = std::min(x1 - x0, y1 - y0);
    return gp_Pnt((x0 + x1) / 2, (y0 + y1) / 2, 0);
  };
  double bottom = 0, top = 0, thin = 0;
  for (const Object& o : d.objects()) {
    if (attr(o, "kind") != "sill" || attr(o, "display_only") == "true" || !centre(o, bottom, top, thin)) continue;
    const auto member = construction::frameMemberObject(d, o);
    const Object& own = member ? *member : o;
    const auto* linear = std::get_if<LinearMember>(&own.recipe.base);
    if (!linear) continue;
    const gp_Trsf w = d.worldTransform(own);
    gp_Pnt a = linear->start.Transformed(w), b = linear->end.Transformed(w);
    a.SetZ(0), b.SetZ(0);
    if (a.Distance(b) < 1) continue;
    gp_Dir u(gp_Vec(a, b));
    if (u.X() < -1e-6 || (std::abs(u.X()) <= 1e-6 && u.Y() < 0)) std::swap(a, b), u.Reverse();
    SillPiece piece;
    piece.id = o.id, piece.a = a, piece.u = u, piece.len = a.Distance(b);
    piece.width = linear->section.width, piece.depth = linear->section.depth, piece.top = top;
    const std::string direction = std::abs(u.Y()) < 1e-3 ? "X" : std::abs(u.X()) < 1e-3 ? "Y" : "A" + num(std::atan2(u.Y(), u.X()) * 180 / kPi, 1);
    const double offset = direction == "X" ? a.Y() : direction == "Y" ? a.X() : gp_Vec(gp_Pnt(0, 0, 0), a).Dot(gp_Vec(-u.Y(), u.X(), 0));
    Line* line = lineAt(s.lines, direction, offset);
    if (!line) {
      s.lines.push_back({lineKey(direction, offset), direction, offset, true, true, {}});
      line = &s.lines.back();
    }
    piece.line = line->key;
    s.sills.push_back(piece);
  }
  for (auto& p : s.sills) {
    p.lo = 0, p.hi = p.len;
    for (bool more = true; more;) {
      more = false;
      for (const auto& o : s.sills) {
        if (o.line != p.line || std::abs(o.top - p.top) > 5) continue;
        const double t0 = p.at(o.a), t1 = t0 + o.len;
        if (t0 > p.hi + 5 || t1 < p.lo - 5 || (t0 >= p.lo - 1e-6 && t1 <= p.hi + 1e-6)) continue;
        p.lo = std::min(p.lo, t0), p.hi = std::max(p.hi, t1), more = true;
      }
    }
  }
  const auto sillUnder = [&](const gp_Pnt& p, double z, double reach) {
    int found = -1;
    double best = 1e300;
    for (std::size_t i = 0; i < s.sills.size(); ++i) {
      const auto& k = s.sills[i];
      const double t = k.at(p), off = std::abs(k.off(p));
      if (std::abs(k.top - z) > reach || off > k.width / 2 + 1 || t < -1 || t > k.len + 1) continue;
      if (off < best - 1e-6) best = off, found = static_cast<int>(i);
    }
    return found;
  };
  const json types = part(setting, "bolt_types");
  // The bearing walls: the columns that have one (the N value's rows) and the lines (the wall calculation's first storey).
  const json walls = object(d.settings().wallCalculation);
  std::string first;
  if (walls.contains("floors") && walls.at("floors").is_array() && !walls.at("floors").empty()) first = stringIn(walls.at("floors").at(0), "id");
  json nRows = json::array();
  bool everyWall = false;
  if (!first.empty())
    if (const auto made = construction::columnNValues(d)) {
      const json n = object(*made);
      if (n.contains("columns") && n.at("columns").is_array())
        for (const auto& c : n.at("columns"))
          if (stringIn(c, "floor_id") == first && c.contains("at")) nRows.push_back(c);
      everyWall = !nRows.empty() && n.value("reasons", json::array()).empty();
    }
  std::vector<gp_Pnt> offAny;  // structaudit2: the columns on no 土台, however far it is
  for (const Object& o : d.objects()) {
    const std::string kind = attr(o, "kind");
    if (kind == "anchor_bolt") {
      const auto p = centre(o, bottom, top, thin);
      if (!p) continue;
      Bolt b;
      b.id = o.id, b.key = attr(o, "frame_key"), b.p = *p;
      b.size = thin > 14 ? "M16" : "M12";
      for (const auto& name : {b.key, b.id})
        if (!name.empty() && types.contains(name)) b.size = stringIn(types, name.c_str());
      b.sill = sillUnder(b.p, (bottom + top) / 2, 1000);
      if (b.sill >= 0) {
        b.line = s.sills[static_cast<std::size_t>(b.sill)].line;
        for (auto& l : s.lines)
          if (l.key == b.line) ++l.bolts[b.size];
      }
      s.bolts.push_back(b);
    } else if (kind == "column" || kind == "through_column") {
      const auto p = centre(o, bottom, top, thin);
      if (!p) continue;
      GroundColumn c;
      c.id = o.id, c.frameKey = attr(o, "frame_key"), c.p = *p, c.half = thin / 2;
      c.sill = sillUnder(c.p, bottom, 50);
      if (c.sill < 0) {
        offAny.push_back(c.p);
        for (const auto& k : s.sills)
          if (std::abs(k.top - bottom) < 300) {
            ++s.offSill;
            for (const auto& r : nRows)
              if (std::hypot(r.at("at").at(0).get<double>() - c.p.X(), r.at("at").at(1).get<double>() - c.p.Y()) < 5) add(s.wallOffSill, placeOf(c.p));
            break;
          }
        continue;
      }
      if (const auto slash = c.frameKey.rfind('/'); slash != std::string::npos) c.footKey = c.frameKey.substr(0, slash) + "/foot";
      const json* row = nullptr;
      for (const auto& r : nRows)
        if (std::hypot(r.at("at").at(0).get<double>() - c.p.X(), r.at("at").at(1).get<double>() - c.p.Y()) < 5) row = &r;
      c.wall = row || !everyWall;
      if (row) {
        if (const std::string k = stringIn(*row, "foot_key"); !k.empty()) c.footKey = k;
        const json put = part(*row, "installed");
        if (const std::string mark = stringIn(put, "foot"); !mark.empty()) c.mark = mark, c.markFrom = "付けた金物";
        else if (const std::string need = stringIn(*row, "foot"); need.rfind("(", 0) == 0) c.mark = need, c.markFrom = "N値で要る接合方法。付けた金物は未入力";
      }
      if (!c.footKey.empty() && c.mark.empty()) {
        const auto all = Modeler::columnJointsOf(d);
        if (const auto it = all.find(c.footKey); it != all.end()) c.mark = it->second, c.markFrom = "付けた金物";
      }
      for (const auto& name : {c.frameKey, c.footKey, c.id})
        if (!name.empty()) c.names.push_back(name);
      s.columns.push_back(c);
    }
  }
  for (const auto& r : nRows) {  // structaudit2: a bearing wall's column that no 土台 near its foot tells of (counted nowhere before)
    const gp_Pnt at(r.at("at").at(0).get<double>(), r.at("at").at(1).get<double>(), 0);
    if (std::none_of(s.columns.begin(), s.columns.end(), [&](const GroundColumn& c) { return std::hypot(c.p.X() - at.X(), c.p.Y() - at.Y()) < 5; })) add(s.wallOffSill, placeOf(at));
  }
  std::sort(s.columns.begin(), s.columns.end(), [](const auto& l, const auto& r) {
    const long long ly = std::llround(l.p.Y()), ry = std::llround(r.p.Y());
    return ly != ry ? ly < ry : l.p.X() < r.p.X();
  });
  if (!first.empty() && walls.contains("walls") && walls.at("walls").is_array() && !walls.at("walls").empty()) {
    std::set<std::string> has;
    for (const auto& w : walls.at("walls")) {
      if (stringIn(w, "floor") != first || !w.contains("start") || !w.at("start").is_array() || w.at("start").size() != 2) continue;
      const std::string direction = stringIn(w, "direction");
      if (direction != "X" && direction != "Y") continue;
      if (!w.at("start").at(0).is_number() || !w.at("start").at(1).is_number()) continue;
      const double offset = w.at("start").at(direction == "X" ? 1 : 0).get<double>();
      Line* line = lineAt(s.lines, direction, offset);
      if (!line) {
        s.lines.push_back({lineKey(direction, offset), direction, offset, true, false, {}});
        line = &s.lines.back();
      }
      has.insert(line->key);
      if (w.contains("end") && w.at("end").is_array() && w.at("end").size() == 2 && w.at("end").at(0).is_number() && w.at("end").at(1).is_number()) {
        const std::size_t k = direction == "X" ? 0 : 1;
        const double a = w.at("start").at(k).get<double>(), b = w.at("end").at(k).get<double>();
        line->walls.push_back({std::min(a, b), std::max(a, b)});
      }
    }
    for (auto& l : s.lines) l.wall = has.count(l.key) > 0;
    // structaudit2: which push pulls a column up: a wall of any storey lifts its end the push comes from.
    for (const auto& w : walls.at("walls")) {
      const std::string direction = stringIn(w, "direction");
      if ((direction != "X" && direction != "Y") || !w.contains("start") || !w.contains("end")) continue;
      double at[2][2] = {{0, 0}, {0, 0}};
      bool read = true;
      for (int e = 0; e < 2; ++e) {
        const json& point = w.at(e ? "end" : "start");
        read = read && point.is_array() && point.size() == 2 && point.at(0).is_number() && point.at(1).is_number();
        if (read) at[e][0] = point.at(0).get<double>(), at[e][1] = point.at(1).get<double>();
      }
      if (!read) continue;
      const int k = direction == "X" ? 0 : 1;
      for (int e = 0; e < 2; ++e) {
        const std::string push = direction + (at[e][k] <= at[1 - e][k] ? "+" : "-");
        bool found = false;
        for (auto& c : s.columns)
          if (std::hypot(c.p.X() - at[e][0], c.p.Y() - at[e][1]) <= 60) c.pushes.insert(push), found = true;
        if (!found && stringIn(w, "floor") == first)  // a column placed by hand has no row of the N value: told by the wall's end
          for (const gp_Pnt& p : offAny)
            if (std::hypot(p.X() - at[e][0], p.Y() - at[e][1]) <= 60) add(s.wallOffSill, placeOf(p));
        if (!found)  // it stands on a beam: any column of the line may take it
          for (auto& c : s.columns)
            if (std::abs((k ? c.p.X() : c.p.Y()) - at[e][1 - k]) <= 60) c.pushes.insert(push);
      }
    }
  }
  std::sort(s.lines.begin(), s.lines.end(), [](const Line& l, const Line& r) { return l.direction != r.direction ? l.direction < r.direction : l.offset < r.offset; });
  // The stem under each sill: its width and Fc from the foundation made from it.
  for (const Object& root : d.objects()) {
    const std::string stored = attr(root, "foundation_plan");
    if (stored.empty()) continue;
    const json manifest = object(stored), in = part(manifest, "inputs");
    if (stringIn(in, "type") == "pads") continue;
    std::set<std::string> from, inner;
    if (in.contains("sources") && in.at("sources").is_array())
      for (const auto& id : in.at("sources"))
        if (id.is_string()) from.insert(id.get<std::string>());
    if (manifest.contains("inner_runs") && manifest.at("inner_runs").is_array())
      for (const auto& id : manifest.at("inner_runs"))
        if (id.is_string()) inner.insert(id.get<std::string>());
    const std::string frame = stringIn(in, "frame");
    for (const auto& k : s.sills) {
      bool here = from.count(k.id) > 0;
      for (const Object* o = d.find(k.id); !here && !frame.empty() && o && !o->parent.empty();) {
        here = o->parent == frame;
        o = d.find(o->parent);
      }
      if (!here) continue;
      Stem stem;
      stem.width = numberIn(in, "stem_width").value_or(0);
      if (inner.count(k.id)) stem.width = numberIn(in, "inner_stem_width").value_or(stem.width);
      stem.fc = numberIn(part(in, "rebar"), "concrete_fc").value_or(0);
      s.stems[k.id] = stem;
    }
  }
  return s;
}

// ---- the inputs
struct Timber {
  double fb = 0, fs = 0, fcv = 0;
  int sizeTable = 0;
  std::string text;
  std::vector<std::string> missing;
};
Timber timberOf(const json& sill) {
  Timber t;
  const json given = part(sill, "timber");
  if (const auto* row = timberStrengthRow(stringIn(given, "row"))) {
    const std::string lamina = stringIn(given, "lamina");
    t.fb = lowerFb(*row), t.fs = row->fs, t.sizeTable = row->sizeTable;
    t.text = std::string(row->source.empty() ? "告示第1452号 " : "告示第1024号 ") + row->kind + " " + row->species + (row->grade.empty() ? "" : " " + row->grade);
    for (const auto& l : laminaSpecies())
      if (l.id == lamina) t.fs = std::min(l.fs, l.fsWidth), t.text += "（ラミナ：" + l.species + "）";
    if (const auto fs = lvlShearStrength(*row, stringIn(given, "shear_class"))) t.fs = *fs, t.text += "（" + lvlShearText(stringIn(given, "shear_class")) + "）";
    const std::string mark = stringIn(given, "bearing_class");
    t.fcv = bearingStrengthFcv(*row, lamina, mark).value_or(0);
    if (!mark.empty() && t.fcv > 0) t.text += "（めりこみ性能の表示 " + mark + "）";
  } else if (numberIn(given, "fb")) {
    t.fb = *numberIn(given, "fb"), t.fs = numberIn(given, "fs").value_or(0), t.fcv = numberIn(given, "fcv").value_or(0);
    t.text = "入力の値（出典：" + stringIn(given, "source") + "）";
  }
  if (const auto own = numberIn(sill, "fcv")) t.fcv = *own, t.text += "・Fcv は入力の値（出典：" + stringIn(sill, "fcv_source") + "）";
  if (t.text.empty()) t.text = "未入力";
  else t.text += "：Fb " + (t.fb > 0 ? num(t.fb, 1) : std::string("未入力")) + "・Fs " + (t.fs > 0 ? num(t.fs, 2) : std::string("未入力")) + "・Fcv " +
                 (t.fcv > 0 ? num(t.fcv, 1) : std::string("未入力")) + " N/mm²";
  return t;
}

struct Tension {  // an anchor bolt's 短期許容引張耐力 at its place
  std::optional<double> bond, steel, cone, area;
  std::optional<double> steelLong;  // 令第90条: the long term
  bool bondOff = false;
  std::vector<std::string> missing, words;
  std::optional<double> least() const {
    std::optional<double> v;
    for (const auto& x : {bond, steel, cone})
      if (x && (!v || *x < *v)) v = x;
    return v;
  }
  std::string governs() const {
    const auto v = least();
    return !v ? "" : steel && *steel == *v ? "鋼材" : cone && *cone == *v ? "コーン状破壊" : "付着";
  }
};
Tension tensionOf(const json& setting, const std::string& size, double width, double fc, double endA, double endB, double off) {
  Tension t;
  const json bolt = part(part(setting, "bolts"), size.c_str());
  const double ae = threadStressArea(size);
  double f = 0;
  bool deformed = boolIn(bolt, "deformed");
  const std::string steel = stringIn(bolt, "steel");
  for (const auto& s : anchorSteels())
    if (s.id == steel) f = s.f, deformed = s.deformed;
  if (steel == "own") f = numberIn(bolt, "f").value_or(0);
  if (f > 0) {
    t.steel = ae * f / 1000;
    // 令第90条 表一 (a bolt, 構造用鋼材: F/1.5), 表二 (丸鋼: 155 at most, 異形鉄筋 of 28 mm or less: 215 at most)
    t.steelLong = ae * std::min(f / 1.5, deformed ? 215.0 : steel == "sr235" ? 155.0 : 1e300) / 1000;
    t.words.push_back("鋼材 Ae・F＝" + num(ae, 1) + "×" + num(f, 0) + "＝" + num(*t.steel, 2) + " kN");
  } else add(t.missing, size + " アンカーボルトの鋼材（基準強度 F）が未入力です");
  const auto embed = numberIn(bolt, "embed_mm");
  if (!embed) add(t.missing, size + " アンカーボルトの定着長さが未入力です");
  if (fc <= 0) add(t.missing, "基礎のコンクリートの設計基準強度 Fc が未入力です");
  if (boolIn(bolt, "hook")) {
    t.bondOff = true;
    t.words.push_back("付着：先端にフック・定着板があるので見ない");
  } else if (!bolt.contains("hook")) add(t.missing, size + " アンカーボルトの先端（フック・定着板の有無）が未入力です");
  else if (embed && (f > 0 || deformed) && fc > 0) {
    const double shank = numberIn(bolt, "shank_mm").value_or(std::sqrt(4 * ae / kPi)), fa = shortTermBond(fc, deformed);
    t.bond = kPi * shank * *embed * fa / 1000;
    t.words.push_back("付着 π・d・ℓ・fa＝π×" + num(shank, 2) + "×" + num(*embed, 0) + "×" + num(fa, 2) + "＝" + num(*t.bond, 2) + " kN");
  }
  const auto factor = numberIn(part(setting, "cone"), "per_root_fc");
  if (!factor) add(t.missing, "コーン状破壊の式の係数が未入力です（法令の本文に無い値。出典つきで入れます）");
  if (width <= 0) add(t.missing, "基礎の立上りがモデルにありません（コーン状破壊の投影面積を出せません）");
  if (embed && width > 0) t.area = coneAreaInStem(*embed, width, endA, endB, off);
  if (t.area && factor && fc > 0) {
    t.cone = *factor * *t.area * std::sqrt(fc) / 1000;
    t.words.push_back("コーン k・Ac・√Fc＝" + num(*factor, 3) + "×" + num(*t.area, 0) + "×√" + num(fc, 1) + "＝" + num(*t.cone, 2) + " kN");
  }
  return t;
}

struct Demand {
  std::optional<double> pull, joint;
  std::string source, jointSource;
  std::optional<bool> holdDown;
  std::vector<VerticalPull> vertical = {};  // over 0 only
};
Demand demandOf(const json& setting, const SillForces& computed, const GroundColumn& c) {
  Demand out;
  const json all = part(setting, "columns");
  for (const auto& name : c.names) {
    if (!all.contains(name)) continue;
    const json& j = all.at(name);
    if (!out.pull && (out.pull = numberIn(j, "pull_kn"))) out.source = stringIn(j, "source");
    if (!out.joint && (out.joint = numberIn(j, "joint_kn"))) out.jointSource = stringIn(j, "source");
    if (!out.holdDown && j.contains("hold_down") && j.at("hold_down").is_boolean()) out.holdDown = j.at("hold_down").get<bool>();
  }
  if (!out.joint && !c.mark.empty()) {  // the person's, before another calculation's
    const json row = part(part(setting, "joints"), c.mark.c_str());
    if ((out.joint = numberIn(row, "kn"))) out.jointSource = c.mark + "（" + c.markFrom + "）の耐力：" + stringIn(row, "source");
  }
  for (const auto& name : c.names) {
    const auto it = computed.columns.find(name);
    if (it == computed.columns.end()) continue;
    if (out.vertical.empty())
      for (const auto& v : it->second.vertical)
        if (v.kn > kHair) out.vertical.push_back(v);
    if (!out.pull && (out.pull = it->second.pullKn)) out.source = it->second.source;
    if (!out.joint && (out.joint = it->second.jointKn)) out.jointSource = it->second.source;
  }
  return out;
}
std::string word(bool over, const std::vector<std::string>& missing) { return over ? "over" : missing.empty() ? "within" : "not_evaluated"; }
}  // namespace

const std::vector<AnchorSteel>& anchorSteels() {
  // 平成12年建設省告示第2464号 第一第一号の表 (https://www.mlit.go.jp/notice/noticedata/pdf/201703/00006510.pdf, amended up to 平成19年国土交通省
  // 告示第623号), read on 2026-12-24: 構造用鋼材 (40 mm 以下), ボルト, 丸鋼, 異形鉄筋.
  static const std::vector<AnchorSteel> rows = {
      {"ss400", "構造用鋼材 SS400・SNR400（厚さ40以下）", 235, false}, {"snr490", "構造用鋼材 SNR490B（厚さ40以下）", 325, false},
      {"bolt_black", "ボルト 黒皮", 185, false},         {"bolt_4_6", "ボルト 仕上げ 強度区分 4.6・4.8", 240, false},
      {"bolt_5_6", "ボルト 仕上げ 強度区分 5.6・5.8", 300, false}, {"sr235", "丸鋼 SR235", 235, false},
      {"sd295", "異形鉄筋 SD295", 295, true},          {"sd345", "異形鉄筋 SD345", 345, true}};
  return rows;
}

std::optional<SillBearing> sillBearing(const Document& document) {
  const Timber t = timberOf(part(object(document.settings().sillCheck), "sill"));
  if (t.fcv <= 0) return std::nullopt;
  return SillBearing{t.fcv, "「土台とアンカーボルトの検定」の土台の材：" + t.text};
}
std::optional<double> anchorShearShort(const std::string& steel, double f) {
  if (f <= 0 || steel == "bolt_black") return std::nullopt;
  if (steel == "bolt_4_6" || steel == "bolt_5_6") return 1.5 * (f <= 240 ? f / 2 : f <= 180 * std::sqrt(3.0) ? 120 : f / (1.5 * std::sqrt(3.0)));
  return f / std::sqrt(3.0);
}

std::optional<double> bearingStrengthFcv(const TimberStrengthRow& row, const std::string& lamina, const std::string& bearingClass) {
  if (row.kind == "単板積層材") {  // lane structfig1: by its own mark (表二; the veneers' species, which 表一 goes by, is not in the row)
    if (row.id.rfind("lvl/a/", 0) == 0 && !bearingClass.empty())
      for (const auto& r : bearingStrengthRows())
        if (r.id == "bearing/lvl/" + bearingClass) return r.fcv;
    return std::nullopt;
  }
  // 平成13年国土交通省告示第1024号 第三第一号イ 表一 (製材・無等級材) and 第二号ロ 表一 (集成材等), read on 2026-12-24 (docs/lanes/structurecalc.md).
  // Lane structfig1: the values are bearingStrengthRows()' (one table for the app), each species by its name.
  static const std::map<std::string, double> sawn = [] {
    std::map<std::string, double> out;
    for (const auto& r : bearingStrengthRows()) {
      if (r.id.rfind("bearing/sawn/", 0) != 0) continue;
      std::string names = r.species;
      const std::string and_ = "及び", comma = "、";
      for (std::size_t at; (at = names.find(and_)) != std::string::npos;) names.replace(at, and_.size(), comma);
      for (std::size_t from = 0, at; from <= names.size(); from = at + comma.size()) {
        at = names.find(comma, from);
        out[names.substr(from, at == std::string::npos ? at : at - from)] = r.fcv;
        if (at == std::string::npos) break;
      }
    }
    return out;
  }();
  // by the lamina's group of the せん断 table: the lowest of the species it joins
  static const std::map<std::string, double> glulam = {{"kaba", 10.8}, {"tamo", 10.8}, {"hinoki", 7.8}, {"tsuga", 6.0}, {"spruce", 6.0}, {"sugi", 6.0}};
  if (row.kind == "集成材") {
    const auto it = glulam.find(lamina);
    return it == glulam.end() ? std::nullopt : std::optional<double>(it->second);
  }
  std::string rest = row.species;
  for (std::size_t at; (at = rest.find("及び")) != std::string::npos;) rest.replace(at, std::string("及び").size(), "、");
  std::optional<double> least;
  const std::string comma = "、";
  for (std::size_t from = 0;;) {
    const std::size_t at = rest.find(comma, from);
    const std::string name = rest.substr(from, at == std::string::npos ? std::string::npos : at - from);
    if (!name.empty()) {
      const auto it = sawn.find(name);
      if (it == sawn.end()) return std::nullopt;
      least = std::min(least.value_or(1e300), it->second);
    }
    if (at == std::string::npos) return least;
    from = at + comma.size();
  }
}

double threadStressArea(const std::string& size) {
  const double d = size == "M12" ? 12 : size == "M16" ? 16 : 0, pitch = size == "M12" ? 1.75 : 2.0;
  return d <= 0 ? 0 : kPi / 4 * (d - 0.9382 * pitch) * (d - 0.9382 * pitch);
}

double shortTermBond(double fc, bool deformed) { return 2 * (!deformed ? 0.7 : fc <= 22.5 ? fc / 10 : 1.35 + fc / 25); }

double coneAreaInStem(double embed, double width, double endA, double endB, double off) {
  if (embed <= 0 || width <= 0) return 0;
  const double reach = width / 2 + std::abs(off);
  double half = embed, across = width;
  if (embed > reach * std::sqrt(2.0)) half = std::sqrt(embed * embed - reach * reach);
  else half = embed / std::sqrt(2.0), across = std::min(width, half + std::min(half, std::max(0.0, width / 2 - std::abs(off))));
  return across * (std::clamp(endA, 0.0, half) + std::clamp(endB, 0.0, half));
}

Result<std::string> sillCheckText(const Document& document, const std::string& edit) {
  using R = Result<std::string>;
  json e = json::parse(edit, nullptr, false);
  if (!e.is_object()) return R::failure("土台とアンカーボルトの検定の入力は object です");
  json all = object(document.settings().sillCheck);
  std::string bad;
  const auto fail = [&](const std::string& why) {
    if (bad.empty()) bad = why;
  };
  const auto known = [&](const json& j, const std::vector<std::string>& keys, const std::string& what) {
    if (!j.is_object()) return fail(what + "は object です");
    for (const auto& [k, v] : j.items()) {
      (void)v;
      if (std::find(keys.begin(), keys.end(), k) == keys.end()) fail(what + "に、知らない項目「" + k + "」があります");
    }
  };
  const auto number = [&](const json& j, const char* key, double low, double high, const std::string& what) {
    if (!j.is_object() || !j.contains(key)) return false;
    const auto v = numberIn(j, key);
    if (!v || !std::isfinite(*v) || *v < low || *v > high) fail(what + "は " + num(low, low == std::floor(low) ? 0 : 2) + "〜" + num(high, 0) + " の数です");
    return true;
  };
  const auto source = [&](const json& j, const char* key, const std::string& what) {
    const std::string s = stringIn(j, key);
    if (s.empty()) fail(what + "の出典が要ります（書名と章、計算書の名前など）");
    else if (s.size() > 300 || s.find('\n') != std::string::npos) fail(what + "の出典は 1 行、100 字までです");
  };
  const auto flag = [&](const json& j, const char* key, const std::string& what) {
    if (j.is_object() && j.contains(key) && !j.at(key).is_boolean()) fail(what + "は true / false です");
  };
  const auto put = [&](const char* key, const json& value) {
    if (value.is_null() || (value.is_object() && value.empty())) all.erase(key);
    else all[key] = value;
  };
  known(e, {"sill", "concrete", "bolts", "cone", "joints", "columns", "lines", "bolt_types", "demand"}, "入力");
  if (!bad.empty()) return R::failure(bad);

  if (e.contains("sill")) {
    const json& j = e.at("sill");
    if (!j.is_null()) {
      known(j, {"timber", "fcv", "fcv_source", "counterbore", "counterbore_source", "hole_mm", "wet"}, "土台");
      if (j.is_object() && j.contains("timber")) {
        const json& t = j.at("timber");
        known(t, {"row", "lamina", "shear_class", "bearing_class", "fb", "fs", "fcv", "source"}, "土台の材");
        if (t.is_object() && t.contains("row")) {
          const auto* row = timberStrengthRow(stringIn(t, "row"));
          if (!row) fail("土台の材：基準強度の行「" + stringIn(t, "row") + "」がありません（beam_timber の table にある id）");
          if (t.contains("fb") || t.contains("fs") || t.contains("fcv")) fail("土台の材：表の行か、自分の値と出典か、どちらか一方を入れます");
          if (const std::string lamina = stringIn(t, "lamina"); !lamina.empty() && row) {
            const auto& list = laminaSpecies();
            if (row->kind != "集成材" || std::none_of(list.begin(), list.end(), [&](const auto& l) { return l.id == lamina; }))
              fail("土台の材：ラミナの樹種（lamina）は、集成材の行と一緒に、beam_timber の laminae にある id で入れます");
          }
          if (const std::string mark = stringIn(t, "shear_class"); !mark.empty() && row && !lvlShearStrength(*row, mark))
            fail("土台の材：水平せん断区分（shear_class）は、単板積層材の行と一緒に、beam_timber の lvl_shear_classes にある id で入れます");
          if (const std::string mark = stringIn(t, "bearing_class"); !mark.empty() && row && !bearingStrengthFcv(*row, {}, mark))
            fail("土台の材：めりこみ性能の表示（bearing_class）は、A種構造用単板積層材の行と一緒に、180B・160B・135B・90B のどれかで入れます");
        } else if (t.is_object()) {
          if (t.contains("lamina")) fail("土台の材：ラミナの樹種は、集成材の行と一緒に入れます");
          if (t.contains("shear_class") || t.contains("bearing_class")) fail("土台の材：水平せん断区分とめりこみ性能の表示は、単板積層材の行と一緒に入れます");
          for (const char* k : {"fb", "fs", "fcv"})
            if (!number(t, k, 0.1, 200, std::string("土台の材の ") + k)) fail("土台の材：自分の値は Fb・Fs・Fcv（N/mm²）を 3 つとも入れます");
          source(t, "source", "土台の材の基準強度");
        }
      }
      if (number(j, "fcv", 0.1, 50, "めり込みの基準強度 Fcv")) source(j, "fcv_source", "めり込みの基準強度 Fcv");
      if (number(j, "counterbore", 0.05, 1, "座彫りの欠損低減") && numberIn(j, "counterbore").value_or(1) < 1) source(j, "counterbore_source", "座彫りの欠損低減");
      if (j.is_object() && j.contains("hole_mm")) {
        known(j.at("hole_mm"), kSizes, "断面から引く穴の幅");
        for (const auto& s : kSizes) number(j.at("hole_mm"), s.c_str(), s == "M12" ? 12 : 16, 60, s + " の穴の幅 mm ");
      }
      flag(j, "wet", "常時湿潤");
    }
    put("sill", j);
  }
  if (e.contains("concrete")) {
    const json& j = e.at("concrete");
    if (!j.is_null()) {
      known(j, {"fc", "source"}, "コンクリート");
      if (!number(j, "fc", 12, 60, "コンクリートの設計基準強度 Fc ")) fail("コンクリートの設計基準強度 fc が要ります");
      source(j, "source", "コンクリートの設計基準強度");
    }
    put("concrete", j);
  }
  if (e.contains("cone")) {
    const json& j = e.at("cone");
    if (!j.is_null()) {
      known(j, {"per_root_fc", "source"}, "コーン状破壊");
      if (!number(j, "per_root_fc", 0.01, 1, "コーン状破壊の式の係数")) fail("コーン状破壊の式の係数 per_root_fc が要ります");
      source(j, "source", "コーン状破壊の式の係数");
    }
    put("cone", j);
  }
  if (e.contains("demand")) {
    const json& j = e.at("demand");
    if (!j.is_null() && j != "joint" && j != "pull") fail("demand は joint（柱脚接合部の耐力で見る）か pull（引抜き力で見る）です");
    put("demand", j);
  }
  // The parts kept by key: each key of the edit replaces that key's.
  const auto merge = [&](const char* name, const auto& check) {
    if (!e.contains(name)) return;
    if (e.at(name).is_null()) {
      all.erase(name);
      return;
    }
    if (!e.at(name).is_object()) return fail(std::string(name) + " は object です");
    json kept = part(all, name);
    for (const auto& [key, j] : e.at(name).items()) {
      if (j.is_null()) {
        kept.erase(key);
        continue;
      }
      check(key, j);
      kept[key] = j;
    }
    put(name, kept);
  };
  merge("bolts", [&](const std::string& size, const json& j) {
    if (std::find(kSizes.begin(), kSizes.end(), size) == kSizes.end()) return fail("アンカーボルトの呼びは M12 か M16 です");
    known(j, {"steel", "f", "f_source", "deformed", "embed_mm", "hook", "shank_mm", "shear_kn", "shear_source", "washer"}, size + " アンカーボルト");
    if (j.is_object() && j.contains("steel")) {
      const std::string id = stringIn(j, "steel");
      const auto& list = anchorSteels();
      if (id == "own") {
        if (!number(j, "f", 100, 1000, size + " の鋼材の基準強度 F ")) fail(size + "：鋼材を own にした時は、基準強度 f が要ります");
        source(j, "f_source", size + " の鋼材の基準強度");
      } else if (std::none_of(list.begin(), list.end(), [&](const auto& s) { return s.id == id; }))
        fail(size + "：鋼材「" + id + "」がありません（ss400・snr490・bolt_black・bolt_4_6・bolt_5_6・sr235・sd295・sd345・own）");
    }
    flag(j, "deformed", size + " の異形"), flag(j, "hook", size + " のフック・定着板");
    number(j, "embed_mm", 50, 1500, size + " の定着長さ mm "), number(j, "shank_mm", 8, 20, size + " の胴部径 mm ");
    if (number(j, "shear_kn", 0.1, 200, size + " の短期許容せん断耐力 kN ")) source(j, "shear_source", size + " の短期許容せん断耐力");
    if (j.is_object() && j.contains("washer")) {
      const json& w = j.at("washer");
      known(w, {"shape", "size_mm", "area_mm2", "source"}, size + " の座金");
      if (number(w, "area_mm2", 100, 40000, size + " の座金のめり込み面積 mm² ")) source(w, "source", size + " の座金のめり込み面積");
      else {
        if (const std::string shape = stringIn(w, "shape"); shape != "round" && shape != "square") fail(size + " の座金の形 shape は round（丸）か square（角）です");
        if (!number(w, "size_mm", 20, 200, size + " の座金の径・辺 mm ")) fail(size + " の座金の径・辺 size_mm が要ります");
      }
    }
  });
  merge("joints", [&](const std::string& mark, const json& j) {
    const auto& methods = construction::jointMethods();
    if (std::none_of(methods.begin(), methods.end(), [&](const auto& m) { return m.mark == mark; })) fail("「" + mark + "」は告示1460号 表三の (い)〜(ぬ) ではありません");
    known(j, {"kn", "source"}, mark + " の耐力");
    if (!number(j, "kn", 0, 200, mark + " の短期許容引張耐力 kN ")) fail(mark + " の短期許容引張耐力 kn が要ります");
    source(j, "source", mark + " の短期許容引張耐力");
  });
  Site site;
  if (e.contains("columns") || e.contains("lines") || e.contains("bolt_types")) site = siteOf(document, all);
  if (part(e, "columns").size() > 0) {  // kept under one name of the column, whichever it was given by
    json named = json::object();
    for (const auto& [key, j] : e.at("columns").items()) {
      std::string name = key;
      for (const auto& c : site.columns)
        if (std::find(c.names.begin(), c.names.end(), key) != c.names.end()) name = c.names.front();
      if (named.contains(name)) fail("柱「" + name + "」が 2 回あります");
      named[name] = j;
    }
    e["columns"] = named;
  }
  merge("columns", [&](const std::string& key, const json& j) {
    if (std::none_of(site.columns.begin(), site.columns.end(), [&](const auto& c) { return std::find(c.names.begin(), c.names.end(), key) != c.names.end(); }))
      fail("柱「" + key + "」は、土台に載る柱にありません（sill_checks の columns にある key）");
    known(j, {"pull_kn", "joint_kn", "hold_down", "source"}, "柱「" + key + "」");
    const bool pull = number(j, "pull_kn", -1000, 1000, "柱「" + key + "」の引抜き力 kN "), joint = number(j, "joint_kn", 0, 200, "柱「" + key + "」の柱脚の耐力 kN ");
    if (pull || joint) source(j, "source", "柱「" + key + "」の値");
    flag(j, "hold_down", "柱「" + key + "」の引き寄せ金物");
  });
  merge("lines", [&](const std::string& key, const json& j) {
    if (std::none_of(site.lines.begin(), site.lines.end(), [&](const auto& l) { return l.key == key; })) fail("通り「" + key + "」がありません（sill_checks の lines にある key）");
    known(j, {"q_kn", "extra_m16", "source"}, "通り「" + key + "」");
    if (number(j, "q_kn", 0, 10000, "通り「" + key + "」の短期許容せん断耐力 kN ")) source(j, "source", "通り「" + key + "」の値");
    if (number(j, "extra_m16", 0, 200, "通り「" + key + "」の足す M16 の本数 ") && !j.at("extra_m16").is_number_integer()) fail("通り「" + key + "」の足す M16 の本数は整数です");
  });
  merge("bolt_types", [&](const std::string& key, const json& j) {
    if (std::none_of(site.bolts.begin(), site.bolts.end(), [&](const auto& b) { return b.key == key || b.id == key; })) fail("アンカーボルト「" + key + "」がありません");
    if (j != "M12" && j != "M16") fail("アンカーボルト「" + key + "」の呼びは M12 か M16 です");
  });
  if (!bad.empty()) return R::failure(bad);
  return all.empty() ? std::string("{}") : all.dump();
}

std::string sillChecks(const Document& document, const SillForces& computed) {
  const json setting = object(document.settings().sillCheck), sillIn = part(setting, "sill");
  const Site site = siteOf(document, setting);
  const Timber timber = timberOf(sillIn);
  const bool wet = boolIn(sillIn, "wet"), byPull = stringIn(setting, "demand") == "pull";
  const double shortTerm = 2.0 / 3 * (wet ? 0.7 : 1.0);
  const auto counterbore = numberIn(sillIn, "counterbore");
  const auto ownFc = numberIn(part(setting, "concrete"), "fc");
  std::map<std::string, std::map<std::string, int>> counts;
  json columnRows = json::array(), anchorRows = json::array(), lineRows = json::array();
  const auto finish = [&](json& rows, const char* table, json row, const std::string& status, const std::vector<std::string>& missing, const std::string& head,
                          const std::string& told) {
    row["status"] = status, row["missing"] = missing, row["reason"] = joined(missing), row["formula"] = told;
    row["text"] = head + "：" + statusName(status) + (told.empty() ? "" : "。" + told) + (missing.empty() ? "" : "。足りない物：" + joined(missing));
    ++counts[table][status];
    rows.push_back(std::move(row));
  };
  // structaudit2: every column's pull and bolts first: two columns may hang on one bolt, or stand between the same two.
  struct Pulled {
    Demand need;
    bool hold = false;
    const Bolt *left = nullptr, *right = nullptr;  // the nearest either side on the same piece: a joint of the 土台 carries no bending
    double l1 = 0, l2 = 0;
    std::optional<double> force;                                   // against the bolts
    std::vector<std::tuple<const Bolt*, double, double>> holds;  // the bolt, its share, and the 土台's lever on it (1: none)
  };
  std::vector<Pulled> pulled;
  for (const GroundColumn& c : site.columns) {
    Pulled p;
    p.need = demandOf(setting, computed, c);
    p.hold = p.need.holdDown.value_or(holdDownMark(c.mark));
    const SillPiece& s = site.sills[static_cast<std::size_t>(c.sill)];
    const double here = s.at(c.p);
    for (const Bolt& b : site.bolts) {
      if (b.sill != c.sill) continue;
      const double t = s.at(b.p) - here;
      if (t <= 0 && (!p.left || -t < p.l1)) p.left = &b, p.l1 = -t;
      if (t > 0 && (!p.right || t < p.l2)) p.right = &b, p.l2 = t;
    }
    p.force = byPull ? p.need.pull : p.need.joint;
    if (!byPull && p.need.pull) p.force = std::max(p.force.value_or(0), *p.need.pull);  // the known one can still tell that it is over
    if (p.hold) p.holds.push_back({nullptr, 1.0, 1.0});
    else if (p.left && p.right && std::abs(p.l1 - p.l2) <= 1) p.holds = {{p.left, 0.5, 1.0}, {p.right, 0.5, 1.0}};
    else if (p.left && p.right) p.holds.push_back({p.l1 < p.l2 ? p.left : p.right, 1.0, 1.0});
    else if (p.left || p.right) {
      // Held on one side only, the 土台 turns on the bolt: it bears on the foundation at its far end at best, and the bolt has that too.
      const Bolt* only = p.left ? p.left : p.right;
      const double at = s.at(only->p), back = p.left ? at : s.len - at;
      p.holds.push_back({only, 1.0, 1 + (p.left ? p.l1 : p.l2) / std::max(back, 1.0)});
    }
    pulled.push_back(std::move(p));
  }
  // The line's shear on one of its bolts, by the bolts' own strengths (kN); none when it is not known.
  const auto shearOn = [&](const std::string& key, const std::string& size) -> std::optional<double> {
    const json own = part(part(setting, "lines"), key.c_str());
    std::optional<double> q = numberIn(own, "q_kn");
    if (const auto it = computed.lines.find(key); !q && it != computed.lines.end()) q = it->second.first;
    double sum = 0;
    for (const Line& l : site.lines) {
      if (l.key != key) continue;
      for (const auto& each : kSizes) {
        const auto it = l.bolts.find(each);
        const double n = (it == l.bolts.end() ? 0 : it->second) + (each == "M16" ? numberIn(own, "extra_m16").value_or(0) : 0);
        if (n <= 0) continue;
        const auto pa = numberIn(part(part(setting, "bolts"), each.c_str()), "shear_kn");
        if (!pa) return std::nullopt;
        sum += n * *pa;
      }
    }
    const auto pa = numberIn(part(part(setting, "bolts"), size.c_str()), "shear_kn");
    return q && pa && sum > 0 ? std::optional<double>(*q * *pa / sum) : std::nullopt;
  };
  // ---- lane structfig1: the vertical loads that lift a column by themselves. They are all there at once: the columns' pulls are added.
  const auto pullOf = [&](std::size_t j, const std::string& id) {
    for (const auto& v : pulled[j].need.vertical)
      if (v.id == id) return v.kn;
    return 0.0;
  };
  const auto begun = [](const VerticalPull& v) { return json{{"case", v.id}, {"label", v.label}, {"lift_kn", cut(v.kn, 3)}, {"demand_kn", nullptr}, {"ratio", nullptr}}; };
  const auto closed = [](json one, const std::optional<double>& ratio, bool over, const std::vector<std::string>& lacks, const std::string& told) {
    one["ratio"] = ratio ? json(cut(*ratio, 4)) : json(nullptr);
    one["status"] = word(over, lacks), one["missing"] = lacks, one["text"] = told;
    return one;
  };
  const auto liftedSill = [&](std::size_t self) {
    json rows = json::array();
    const Pulled& p = pulled[self];
    const SillPiece& s = site.sills[static_cast<std::size_t>(site.columns[self].sill)];
    const double half = site.columns[self].half, sum = p.l1 + p.l2;
    const bool both = p.left && p.right;
    for (const VerticalPull& v : p.need.vertical) {
      std::vector<std::string> lacks;
      std::string told = v.label + "に柱を引き上げる力 " + num(v.kn, 2) + " kN（「柱の軸力と座屈」から）";
      if (!p.left && !p.right) {
        rows.push_back(closed(begun(v), std::nullopt, true, lacks, told + "。この土台の材（継手から継手まで）にアンカーボルトがありません"));
        continue;
      }
      double m = 0, qLeft = 0, qRight = 0;
      for (std::size_t j = 0; j < site.columns.size(); ++j) {
        const Pulled& o = pulled[j];
        const double t = pullOf(j, v.id);
        if (t <= 0 || site.columns[j].sill != site.columns[self].sill || o.hold || o.left != p.left || o.right != p.right) continue;
        if (both && sum > 0) m += t * std::min(p.l1, o.l1) * std::min(p.l2, o.l2) / sum / 1000, qLeft += t * o.l2 / sum, qRight += t * o.l1 / sum;
        else m += t * (p.left ? o.l1 : o.l2) / 1000, qLeft += t;
      }
      const double q = std::max(qLeft, qRight), factor = allowableFactor(v.shortTerm, v.snowTime, wet);
      told += "：M＝" + num(m, 3) + " kN·m、Q＝" + num(q, 2) + " kN";
      if ((p.left && p.l1 < half) || (p.right && p.l2 < half)) add(lacks, "アンカーボルトが柱の下にあります（柱心から " + num(p.left && p.l1 < half ? p.l1 : p.l2, 0) + " mm。土台の曲げが出ないので、ボルトの位置を確かめます）");
      const std::string size = (p.left && p.left->size == "M16") || (p.right && p.right->size == "M16") ? "M16" : "M12";
      const auto hole = numberIn(part(sillIn, "hole_mm"), size.c_str());
      if (!counterbore) add(lacks, "座彫りの欠損低減が未入力です（座彫りが無ければ 1）");
      if (!hole) add(lacks, size + " の穴の幅（土台の断面から引く幅）が未入力です");
      if (timber.fb <= 0) add(lacks, "土台の材の曲げの基準強度 Fb が未入力です");
      if (timber.fs <= 0) add(lacks, "土台の材のせん断の基準強度 Fs が未入力です（集成材はラミナの樹種で決まります）");
      std::optional<double> ratio;
      bool over = false;
      if (hole && counterbore && timber.fb > 0) {
        const double z = std::max(0.0, s.width - *hole) * s.depth * s.depth / 6 * *counterbore, allow = factor * timber.fb * glulamSizeFactor(timber.sizeTable, s.depth);
        if (z <= 0) over = true, told += "。穴の幅が土台の幅以上で、断面が残りません";
        else ratio = m * 1e6 / z / allow, told += "、σ＝M/Z＝" + num(m * 1e6 / z, 2) + " ／ fb " + num(allow, 2) + "＝" + num(*ratio, 2);
      }
      if (counterbore && timber.fs > 0) {
        const double capacity = factor * timber.fs * s.width * s.depth * *counterbore / 1.5 / 1000;
        ratio = std::max(ratio.value_or(0), q / capacity), told += "、Q/Qa＝" + num(q, 2) + "/" + num(capacity, 2) + "＝" + num(q / capacity, 2);
      }
      rows.push_back(closed(begun(v), ratio, over || (ratio && *ratio > 1 + 1e-9), lacks, told));
    }
    return rows;
  };
  // `washer`: its めり込み area, where there is one.
  const auto liftedBolt = [&](std::size_t self, const Bolt* bolt, double share, double lever, const Tension& cap, const std::optional<double>& washer) {
    json rows = json::array();
    for (const VerticalPull& v : pulled[self].need.vertical) {
      std::vector<std::string> lacks = cap.missing;
      double n = v.kn * share * lever;
      for (std::size_t j = 0; bolt && j < site.columns.size(); ++j) {
        if (j == self || pulled[j].hold) continue;
        for (const auto& [same, part2, lever2] : pulled[j].holds)
          if (same == bolt) n += pullOf(j, v.id) * part2 * lever2;
      }
      json one = begun(v);
      one["demand_kn"] = cut(n, 3);
      std::string told = v.label + "に柱を引き上げる力で、ボルトの引張り " + num(n, 2) + " kN" + (lever > 1 + 1e-9 ? "（土台が片側だけで持ち上がるてこ ×" + num(lever, 2) + " を含む）" : "");
      std::optional<double> least;
      const auto take = [&](const char* key, const std::string& name, const std::optional<double>& kn) {
        if (!kn) return;
        one[key] = cut(*kn, 3), told += "、" + name + " " + num(*kn, 2);
        if (!least || *kn < *least) least = kn;
      };
      take("steel_kn", "鋼材", v.shortTerm ? cap.steel : cap.steelLong);
      take("bond_kn", "付着", cap.bond && !v.shortTerm ? std::optional<double>(*cap.bond / 2) : cap.bond);
      if (v.shortTerm) take("cone_kn", "コーン", cap.cone);
      else add(lacks, "コーン状破壊の長期の耐力（法令の本文に式も値も無く、入力の係数は短期の式の物です）");
      if (bolt) {
        if (washer && timber.fcv > 0) take("washer_kn", "座金のめり込み", *washer * bearingFactor(false, v.shortTerm, v.snowTime, wet) * timber.fcv / 1000);
        else add(lacks, "座金のめり込みの面積と、土台の材の Fcv");
      }
      std::optional<double> ratio;
      if (least && *least > 0) ratio = n / *least, told += " kN、いちばん小さい物との比 " + num(*ratio, 2);
      rows.push_back(closed(one, ratio, ratio && *ratio > 1 + 1e-9, lacks, told));
    }
    return rows;
  };
  // The row of the walls' push and these, as one row.
  const auto together = [&](json& row, std::string& status, std::vector<std::string>& missing, std::string& told, const json& rows) {
    if (rows.empty()) return;
    row["short_status"] = status, row["vertical"] = rows;
    const auto rank = [](const std::string& t) { return t == "over" ? 3 : t == "not_evaluated" ? 2 : t == "within" ? 1 : 0; };
    for (const auto& v : rows) {
      const std::string one = v.at("status").get<std::string>();
      if (rank(one) > rank(status)) status = one;
      told += (told.empty() ? "" : "。") + v.at("text").get<std::string>();
      for (const auto& m : v.at("missing")) add(missing, m.get<std::string>());
    }
  };
  int noWall = 0;
  for (std::size_t self = 0; self < site.columns.size(); ++self) {
    const GroundColumn& c = site.columns[self];
    const Demand& need = pulled[self].need;
    if (!c.wall && !need.pull && !need.joint && need.vertical.empty()) {
      ++noWall;
      continue;
    }
    const SillPiece& s = site.sills[static_cast<std::size_t>(c.sill)];
    const Bolt *left = pulled[self].left, *right = pulled[self].right;
    const double l1 = pulled[self].l1, l2 = pulled[self].l2;
    const bool hold = pulled[self].hold;
    const std::string holdFrom = need.holdDown ? "入力" : c.mark + "、" + c.markFrom;
    const std::string key = c.names.front(), place = placeOf(c.p);
    const auto boltRow = [&](const Bolt* b, double l) { return b ? json{{"id", b->id}, {"key", b->key}, {"size", b->size}, {"distance_mm", cut(l, 1)}} : json(nullptr); };
    json row = {{"key", key},   {"id", c.id},          {"at", {cut(c.p.X(), 1), cut(c.p.Y(), 1)}}, {"place", place}, {"line", s.line}, {"sill", s.id},
                {"mark", c.mark.empty() ? json(nullptr) : json(c.mark)}, {"hold_down", hold}, {"pull_kn", maybe(need.pull, 3)}, {"joint_kn", maybe(need.joint, 3)},
                {"pull_source", need.source}, {"joint_source", need.jointSource}, {"section", {{"width_mm", s.width}, {"depth_mm", s.depth}}},
                {"bolt1", boltRow(left, l1)}, {"bolt2", boltRow(right, l2)}, {"bending", nullptr}, {"shear", nullptr}};
    const std::string head = "柱（" + place + "）の下の土台 " + num(s.width, 0) + "×" + num(s.depth, 0);
    std::vector<std::string> lacks;
    const std::string noPull = "柱脚の引抜き力（耐力壁の許容耐力の時）が未入力です";
    if (hold) {
      finish(columnRows, "columns", row, "not_needed", {}, head, "引き寄せ金物（" + holdFrom + "）で基礎へ直接つなぐので、土台の曲げ・せん断には引抜き力がかからない");
    } else if (need.pull && *need.pull <= 0) {
      std::string status = "not_needed", told = "壁の引抜き力が出ない（" + num(*need.pull, 2) + " kN）";
      if (need.vertical.empty()) told = "引抜き力が出ない（" + num(*need.pull, 2) + " kN）";
      together(row, status, lacks, told, liftedSill(self));
      finish(columnRows, "columns", row, status, lacks, head, told);
    } else if (!left && !right) {
      if (!need.pull) add(lacks, noPull);
      std::string status = need.pull ? "over" : "not_evaluated", told = "この土台の材（継手から継手まで）にアンカーボルトがありません";
      together(row, status, lacks, told, liftedSill(self));
      finish(columnRows, "columns", row, status, lacks, head, told);
    } else {
      if (!need.pull) add(lacks, noPull);
      if (!counterbore) add(lacks, "座彫りの欠損低減が未入力です（座彫りが無ければ 1）");
      const bool both = left && right, large = (left && left->size == "M16") || (right && right->size == "M16");
      const std::string size = large ? "M16" : "M12";
      const auto hole = numberIn(part(sillIn, "hole_mm"), size.c_str());
      if (!hole) add(lacks, size + " の穴の幅（土台の断面から引く幅）が未入力です");
      if (timber.fb <= 0) add(lacks, "土台の材の曲げの基準強度 Fb が未入力です");
      if (timber.fs <= 0) add(lacks, "土台の材のせん断の基準強度 Fs が未入力です（集成材はラミナの樹種で決まります）");
      const double single = left ? l1 : l2, sum = l1 + l2;
      if ((left && l1 < c.half) || (right && l2 < c.half)) add(lacks, "アンカーボルトが柱の下にあります（柱心から " + num(left && l1 < c.half ? l1 : l2, 0) + " mm。土台の曲げが出ないので、ボルトの位置を確かめます）");
      std::string told;
      bool over = false;
      if (need.pull) {
        const double arm = both ? (sum > 0 ? l1 * l2 / sum : 0) : single, T = *need.pull;
        const double m = T * arm / 1000, q = both && sum > 0 ? T * std::max(l1, l2) / sum : T;
        told = (both ? "M＝T・L1・L2/(L1＋L2)＝" + num(T, 2) + "×" + num(l1, 0) + "×" + num(l2, 0) + "/" + num(sum, 0) : "M＝T・L＝" + num(T, 2) + "×" + num(single, 0)) + "＝" + num(m, 3) +
               " kN·m、Q＝" + (both ? "T・max(L1, L2)/(L1＋L2)＝" : "T＝") + num(q, 2) + " kN";
        row["bending"] = {{"m_knm", cut(m, 4)}, {"z_mm3", nullptr}, {"stress", nullptr}, {"allowable", nullptr}, {"ratio", nullptr}};
        row["shear"] = {{"q_kn", cut(q, 3)}, {"area_mm2", nullptr}, {"capacity_kn", nullptr}, {"ratio", nullptr}};
        if (hole && counterbore) {
          const double z = std::max(0.0, s.width - *hole) * s.depth * s.depth / 6 * *counterbore;
          row["bending"]["z_mm3"] = cut(z, 0);
          if (z <= 0) over = true, told += "。穴の幅が土台の幅以上で、断面が残りません";
          told += "。Z＝(b−穴)・h²/6×座彫り＝(" + num(s.width, 0) + "−" + num(*hole, 1) + ")×" + num(s.depth, 0) + "²/6×" + num(*counterbore, 2) + "＝" + num(z, 0) + " mm³";
          if (timber.fb > 0 && z > 0) {
            const double stress = m * 1e6 / z, allow = shortTerm * timber.fb * glulamSizeFactor(timber.sizeTable, s.depth);
            row["bending"]["stress"] = cut(stress, 3), row["bending"]["allowable"] = cut(allow, 3), row["bending"]["ratio"] = cut(stress / allow, 4);
            over = over || stress > allow + kHair;
            told += "、σ＝M/Z＝" + num(stress, 2) + " ／ sfb " + num(allow, 2) + " N/mm²＝" + num(stress / allow, 2);
          }
        }
        if (counterbore) {
          const double area = s.width * s.depth * *counterbore;
          row["shear"]["area_mm2"] = cut(area, 0);
          if (timber.fs > 0) {
            const double capacity = shortTerm * timber.fs * area / 1.5 / 1000;
            row["shear"]["capacity_kn"] = cut(capacity, 3), row["shear"]["ratio"] = cut(q / capacity, 4);
            over = over || q > capacity + kHair;
            told += "。Qa＝sfs・b・h×座彫り/1.5＝" + num(capacity, 2) + " kN、Q/Qa＝" + num(q / capacity, 2);
          }
        }
        // structaudit2: other columns between the same bolts, pulled up by the same push: their moments and shears are added.
        double mAll = m, qAll = q;
        std::vector<std::string> beside;
        for (const std::string& push : pushesOf(c)) {  // one push at a time, the worst of them
          double mHere = m, qLeft = both && sum > 0 ? T * l2 / sum : T, qRight = both && sum > 0 ? T * l1 / sum : 0;
          std::vector<std::string> here;
          for (std::size_t j = 0; j < site.columns.size(); ++j) {
            const Pulled& o = pulled[j];
            if (j == self || site.columns[j].sill != c.sill || o.hold || o.left != left || o.right != right || !o.need.pull || *o.need.pull <= 0 || !pushesOf(site.columns[j]).count(push)) continue;
            const double t2 = *o.need.pull;
            if (both && sum > 0) mHere += t2 * std::min(l1, o.l1) * std::min(l2, o.l2) / sum / 1000, qLeft += t2 * o.l2 / sum, qRight += t2 * o.l1 / sum;
            else mHere += t2 * (left ? o.l1 : o.l2) / 1000, qLeft += t2;
            here.push_back(placeOf(site.columns[j].p));
          }
          mAll = std::max(mAll, mHere), qAll = std::max({qAll, qLeft, qRight});
          if (here.size() > beside.size()) beside = here;
        }
        if (!beside.empty()) {
          const double byM = m > 0 && row["bending"]["ratio"].is_number() ? row["bending"]["ratio"].get<double>() * mAll / m : 0, byQ = row["shear"]["ratio"].is_number() ? row["shear"]["ratio"].get<double>() * qAll / q : 0;
          row["together"] = {{"columns", beside}, {"m_knm", cut(mAll, 4)}, {"q_kn", cut(qAll, 3)}, {"ratio", cut(std::max(byM, byQ), 4)}};
          told += "。同じボルトの間の柱（" + joined(beside) + "）の引抜き力も足すと、M＝" + num(mAll, 3) + " kN·m、Q＝" + num(qAll, 2) + " kN、比 " + num(std::max(byM, byQ), 2);
          if (!over && std::max(byM, byQ) > 1 + 1e-6)
            add(lacks, "同じアンカーボルトの間に、同時に引き上がる向きのある柱（" + joined(beside) + "）があり、足し合わせると土台の耐力を超えます（比 " + num(std::max(byM, byQ), 2) + "。同時に出る力を確かめるか、ボルトを足します）");
        }
      }
      std::string status = word(over, lacks);
      together(row, status, lacks, told, liftedSill(self));
      finish(columnRows, "columns", row, status, lacks, head, told);
    }

    // ---- the anchor bolts that hold this column
    const bool idle = need.pull && *need.pull <= 0;  // the walls do not pull it
    if (idle && need.vertical.empty()) continue;
    const auto stemIt = site.stems.find(s.id);
    const Stem stem = stemIt == site.stems.end() ? Stem{} : stemIt->second;
    const double fc = ownFc.value_or(stem.fc);
    const std::optional<double> force = idle ? std::nullopt : pulled[self].force;
    std::vector<std::string> open;
    if (byPull && !need.pull) add(open, noPull);
    if (!byPull && !need.joint) add(open, "柱脚接合部の短期許容引張耐力が未入力です" + (c.mark.empty() ? std::string() : "（" + c.mark + " の耐力を入れるか、柱ごとに入れます）"));
    if (!byPull && !need.pull && need.joint && *need.joint <= 0) add(open, noPull);  // a joint of 0 kN: nothing to compare, not nothing that pulls
    for (const auto& [bolt, share, lever] : pulled[self].holds) {
      std::vector<std::string> missing = open;
      const std::string size = bolt ? bolt->size : "M16";
      const gp_Pnt at = bolt ? bolt->p : c.p;
      const double t = s.at(at), endA = t - s.lo, endB = s.hi - t;
      const Tension cap = tensionOf(setting, size, stem.width, fc, endA, endB, s.off(at));
      for (const auto& m : cap.missing) add(missing, m);
      const auto least = cap.least();
      const json boltIn = part(part(setting, "bolts"), size.c_str()), washer = part(boltIn, "washer");
      const bool end = std::min(endA, endB) < numberIn(boltIn, "embed_mm").value_or(0);
      json out = {{"id", bolt ? json(bolt->id) : json(nullptr)}, {"key", bolt ? json(bolt->key) : json(nullptr)}, {"size", size}, {"hold_down", hold},
                  {"at", {cut(at.X(), 1), cut(at.Y(), 1)}}, {"place", placeOf(at)}, {"position", end ? "端部" : "中間部"}, {"column", key}, {"column_place", place},
                  {"distance_mm", bolt ? json(cut(bolt == left ? l1 : l2, 1)) : json(nullptr)}, {"pull_kn", maybe(need.pull, 3)}, {"joint_kn", maybe(need.joint, 3)},
                  {"share", share}, {"demand_kn", nullptr}, {"embed_mm", maybe(numberIn(boltIn, "embed_mm"), 1)}, {"stem_mm", stem.width > 0 ? json(stem.width) : json(nullptr)},
                  {"fc", fc > 0 ? json(fc) : json(nullptr)}, {"cone_area_mm2", maybe(cap.area, 0)}, {"bond_kn", maybe(cap.bond, 3)}, {"bond_checked", !cap.bondOff}, {"steel_kn", maybe(cap.steel, 3)},
                  {"cone_kn", maybe(cap.cone, 3)}, {"capacity_kn", maybe(least, 3)}, {"capacity_known", cap.missing.empty()}, {"governs", cap.governs()}, {"ratio", nullptr}, {"washer", nullptr}};
      std::string told;
      for (const auto& w : cap.words) told += (told.empty() ? "" : "、") + w;
      bool over = false;
      if (force) {
        const double f = *force * share;
        out["demand_kn"] = cut(f, 3);
        const bool joint = need.joint && (!need.pull || *need.joint >= *need.pull) && !byPull;
        told = std::string(joint ? "柱脚接合部の耐力 " : "引抜き力 ") + num(*force, 2) + (share < 1 ? " kN を左右の 2 本で半分ずつ＝" + num(f, 2) + " kN" : " kN") + (told.empty() ? "" : "。" + told);
        if (least) {
          over = f > *least + kHair;
          out["ratio"] = cut(f / *least, 4);
          told += std::string("。") + (cap.missing.empty() ? "TA＝最小（" + cap.governs() + "）" : "計算できた中の最小（" + cap.governs() + "）") + num(*least, 2) + " kN、検定比 " + num(f / *least, 2);
        }
      }
      std::optional<double> washerArea;
      if (hold) told += "。引き寄せ金物用の M16 が柱のきわにあると見た（モデルにボルトは無い）。土台の座金のめり込みは対象外";
      else {
        std::optional<double> area = numberIn(washer, "area_mm2");
        std::string areaText = area ? "入力 " + num(*area, 0) : "";
        const auto hole = numberIn(part(sillIn, "hole_mm"), size.c_str());
        if (!area)
          if (const auto side = numberIn(washer, "size_mm")) {
            if (!hole) add(missing, size + " の穴の幅（座金の面積から引く）が未入力です");
            else {
              const bool round = stringIn(washer, "shape") == "round";
              area = std::max(0.0, (round ? kPi / 4 : 1.0) * *side * *side - kPi / 4 * *hole * *hole);
              areaText = (round ? "丸 φ" : "角 ") + num(*side, 0) + " の面積−穴 φ" + num(*hole, 1) + "＝" + num(*area, 0);
            }
          }
        if (!numberIn(washer, "area_mm2") && numberIn(washer, "size_mm").value_or(0) > s.width) add(missing, size + " の座金が土台の幅 " + num(s.width, 0) + " mm より大きい（めり込みの面積が出せません）");
        if (washer.empty()) add(missing, size + " の座金の大きさが未入力です");
        if (timber.fcv <= 0) add(missing, "土台の材のめり込みの基準強度 Fcv が未入力です（集成材はラミナの樹種、A種の単板積層材はめりこみ性能の表示で決まります）");
        washerArea = area;
        if (area && timber.fcv > 0) {
          const double sfcv = shortTerm * timber.fcv, ncv = *area * sfcv / 1000;
          out["washer"] = {{"area_mm2", cut(*area, 1)}, {"allowable", cut(sfcv, 3)}, {"capacity_kn", cut(ncv, 3)}, {"ratio", nullptr}};
          told += "。座金（" + areaText + " mm²）Ncv＝A・sfcv＝" + num(*area, 0) + "×" + num(sfcv, 2) + "＝" + num(ncv, 2) + " kN";
          if (force) {
            const double f = *force * share;
            out["washer"]["ratio"] = ncv > 0 ? json(cut(f / ncv, 4)) : json(nullptr);
            over = over || f > ncv + kHair;
            if (ncv > 0) told += "、検定比 " + num(f / ncv, 2);
          }
        }
      }
      if (force) {  // structaudit2: what the bolt has at the same time: another column's pull, the 土台's lever, the line's shear
        const double alone = *force * share * lever;
        double all = alone;
        std::vector<std::string> beside;
        for (const std::string& push : pushesOf(c)) {  // one push at a time, the worst of them
          double sum = alone;
          std::vector<std::string> here;
          for (std::size_t j = 0; bolt && j < site.columns.size(); ++j) {
            const Pulled& o = pulled[j];
            if (j == self || o.hold || !o.force || *o.force <= 0 || (o.need.pull && *o.need.pull <= 0) || !pushesOf(site.columns[j]).count(push)) continue;
            for (const auto& [same, part2, lever2] : o.holds)
              if (same == bolt) sum += *o.force * part2 * lever2, here.push_back(placeOf(site.columns[j].p));
          }
          if (sum > all) all = sum, beside = here;
        }
        std::string why = beside.empty() ? std::string() : "このボルトがいちばん近い柱がほかにもあり（" + joined(beside) + "）、同時に引き上がる向きがあるので足す";
        if (lever > 1 + 1e-9) why += std::string(why.empty() ? "" : "、") + "土台がボルトの片側だけで持ち上がるので、てこの分 ×" + num(lever, 2);
        const double capacity = std::min(least.value_or(1e300), out["washer"].is_object() ? out["washer"].at("capacity_kn").get<double>() : 1e300);
        json with = {{"demand_kn", cut(all, 3)}, {"columns", beside}, {"lever", cut(lever, 4)}, {"ratio", capacity > 0 && capacity < 1e299 ? json(cut(all / capacity, 4)) : json(nullptr)}, {"shear_kn", nullptr}, {"steel_ratio", nullptr}};
        if (!why.empty() && capacity < 1e299) {
          told += "。" + why + "と " + num(all, 2) + " kN（耐力 " + num(capacity, 2) + " kN）";
          if (!over && all > capacity + kHair) add(missing, "アンカーボルトの引張りを足し合わせると " + num(all, 2) + " kN で、耐力 " + num(capacity, 2) + " kN を超えます（" + why + "。同時に出る力を確かめるか、ボルトを足します）");
        }
        // 引張りとせん断の同時: no formula in the law's text for a plain bolt; (T/Ta)² + (Q/Qa)² <= 1 on the thread's section, Qa = Ae·fs (anchorShearShort).
        const std::string along = s.line.substr(0, 1);
        const bool same = c.pushes.empty() || c.pushes.count(along + "+") > 0 || c.pushes.count(along + "-") > 0;
        const bool counted = bolt || numberIn(part(part(setting, "lines"), s.line.c_str()), "extra_m16").value_or(0) > 0;
        if (const auto v = same && counted ? shearOn(s.line, size) : std::nullopt; v && cap.steel && *cap.steel > 0) {
          const json bolted = part(part(setting, "bolts"), size.c_str());
          const double ae = threadStressArea(size);
          const auto fs = anchorShearShort(stringIn(bolted, "steel"), *cap.steel * 1000 / ae);
          with["shear_kn"] = cut(*v, 3), with["steel_shear_kn"] = fs ? json(cut(ae * *fs / 1000, 3)) : json(nullptr);
          if (!fs) {  // lane structfig1
            told += "。引張りとせん断の同時（鋼材）：1 本のせん断 " + num(*v, 2) + " kN、黒皮ボルトのせん断の許容応力度は令第90条に値が無いので出せません";
            if (!over) add(missing, "黒皮ボルトは、せん断の許容応力度が令第90条 表一で「―」（値なし）です。引張りとせん断を同時に受けるので、鋼材の検定ができません（仕上げボルトか構造用鋼材なら出せます）");
          }
          const double qa = fs ? ae * *fs / 1000 : 0, both = fs ? std::sqrt(all / *cap.steel * all / *cap.steel + *v / qa * *v / qa) : 0;
          if (fs) with["steel_ratio"] = cut(both, 4);
          if (fs) told += "。引張りとせん断の同時（鋼材）：1 本のせん断 " + num(*v, 2) + " kN、Qa＝Ae・fs＝" + num(ae, 1) + "×" + num(*fs, 1) + "＝" + num(qa, 2) + " kN、√((T/Ta)²＋(Q/Qa)²)＝" + num(both, 2);
          if (!over && both > 1 + kHair)
            add(missing, "引張りとせん断を同時に受けるアンカーボルトの鋼材が √((T/Ta)²＋(Q/Qa)²)＝" + num(both, 2) + " で 1 を超えます（法令の本文に式が無いので、同時に受ける時の耐力を確かめます）");
        }
        out["together"] = with;
      }
      std::string status = idle ? "not_needed" : word(over, missing);
      if (idle) missing.clear();
      together(out, status, missing, told, liftedBolt(self, bolt, share, lever, cap, washerArea));
      finish(anchorRows, "anchors", out, status, missing, size + " アンカーボルト（" + placeOf(at) + "、" + (end ? "端部" : "中間部") + "、柱 " + place + "）", told);
    }
  }

  // ---- the lines
  int lineNoWall = 0;
  const json linesIn = part(setting, "lines");
  for (const Line& l : site.lines) {
    const json own = part(linesIn, l.key.c_str());
    std::optional<double> q = numberIn(own, "q_kn");
    std::string source = stringIn(own, "source");
    if (!q)
      if (const auto it = computed.lines.find(l.key); it != computed.lines.end()) q = it->second.first, source = it->second.second;
    if (!l.wall && !q) {
      ++lineNoWall;
      continue;
    }
    const auto count = [&](const char* size) { const auto it = l.bolts.find(size); return it == l.bolts.end() ? 0 : it->second; };
    const int m12 = count("M12"), m16 = count("M16") + static_cast<int>(numberIn(own, "extra_m16").value_or(0));
    std::vector<std::string> missing;
    if (!q) add(missing, "通りの鉛直構面の短期許容せん断耐力が未入力です");
    double sum = 0;
    std::string told;
    for (const auto& [size, n] : {std::pair<std::string, int>{"M12", m12}, {"M16", m16}}) {
      if (n == 0) continue;
      const auto pa = numberIn(part(part(setting, "bolts"), size.c_str()), "shear_kn");
      if (!pa) add(missing, size + " アンカーボルトの短期許容せん断耐力が未入力です（法令の本文に無い値。出典つきで入れます）");
      else sum += n * *pa, told += (told.empty() ? "" : "＋") + size + " " + num(*pa, 2) + "×" + std::to_string(n) + " 本";
    }
    const bool none = m12 + m16 == 0, known = std::none_of(missing.begin(), missing.end(), [](const auto& t) { return t.rfind("M", 0) == 0; });
    json row = {{"key", l.key}, {"direction", l.direction}, {"offset_mm", cut(l.offset, 1)}, {"name", lineName(l)}, {"m12", m12}, {"m16", m16}, {"q_kn", maybe(q, 3)}, {"source", source},
                {"capacity_kn", known ? json(cut(sum, 3)) : json(nullptr)}, {"ratio", nullptr}};
    bool over = false;
    // structaudit2: a wall on a stretch of 土台 of its own with no bolt in it: the bolts farther along the line do not hold it.
    for (const auto& reach : l.walls) {
      const double from = reach.first, to = reach.second;  // named: a lambda cannot take a structured binding
      if (none || !l.sill) break;
      bool under = false, held = false;
      for (const SillPiece& p : site.sills) {
        if (p.line != l.key) continue;
        const auto along = [&](double v) { return p.at(l.direction == "X" ? gp_Pnt(v, p.a.Y(), p.a.Z()) : gp_Pnt(p.a.X(), v, p.a.Z())); };
        const double start = along(from), stop = along(to);
        if (std::min(p.len, std::max(start, stop)) - std::max(0.0, std::min(start, stop)) < 60) continue;
        under = true;
        for (const Bolt& b : site.bolts) held = held || (b.line == l.key && p.at(b.p) > p.lo - 5 && p.at(b.p) < p.hi + 5);
      }
      const std::string where = "耐力壁（" + std::string(l.direction) + " " + num(from, 0) + "〜" + num(to, 0) + "）の下の土台";
      if (!under) add(missing, where + "がありません（同じ通りの離れた土台のアンカーボルトでは受けられません）");
      else if (!held) add(missing, where + "に、続いた範囲でアンカーボルトがありません（同じ通りの離れた土台のボルトでは受けられません）");
    }
    if (none) told = l.sill ? "この通りの土台にアンカーボルトがありません" : "この通りに土台がありません（耐力壁の足元のせん断を渡す所が見つかりません）", over = q && *q > 0;
    else if (known) {
      told = "ΣPa＝" + told + "＝" + num(sum, 2) + " kN";
      if (q) {
        row["ratio"] = cut(*q / sum, 4), over = *q > sum + kHair;
        told += "、Qa " + num(*q, 2) + " kN ／ ΣPa＝" + num(*q / sum, 2);
      }
    }
    finish(lineRows, "lines", row, word(over, missing), missing, lineName(l), told);
  }

  json countRows = json::object();
  for (const char* t : {"columns", "anchors", "lines"})
    for (const char* st : {"within", "over", "not_evaluated", "not_needed"}) countRows[t][st] = counts[t][st];
  json bolts = json::object();
  for (const auto& size : kSizes) {
    int n = 0;
    for (const auto& b : site.bolts) n += b.size == size;
    bolts[size] = {{"in_model", n}, {"stress_area_mm2", cut(threadStressArea(size), 2)}};
  }
  json outside = json::array();  // what no row stands for
  if (!site.wallOffSill.empty()) outside.push_back("耐力壁の付く柱の下に土台がありません（" + joined(site.wallOffSill) + "）。土台とアンカーボルトの検定に入っていません");
  if (!outside.empty())  // a list on the top hides the rows' own from the chapters' list (StructuralChain missingOf): they stand here too
    for (const json* rows : {&columnRows, &anchorRows, &lineRows})
      for (const auto& row : *rows)
        for (const auto& m : row.value("missing", json::array()))
          if (std::find(outside.begin(), outside.end(), m) == outside.end()) outside.push_back(m);
  json steels = json::array();
  for (const auto& s : anchorSteels()) steels.push_back({{"id", s.id}, {"name", s.name}, {"f", s.f}, {"deformed", s.deformed}});
  json out{{"columns", columnRows},
              {"anchors", anchorRows},
              {"lines", lineRows},
              {"counts", countRows},
              {"sill", {{"text", timber.text}, {"fb", timber.fb > 0 ? json(timber.fb) : json(nullptr)}, {"fs", timber.fs > 0 ? json(timber.fs) : json(nullptr)}, {"fcv", timber.fcv > 0 ? json(timber.fcv) : json(nullptr)}, {"short_factor", cut(shortTerm, 5)}}},
              {"bolts", bolts},
              {"steels", steels},
              {"input", setting},
              {"skipped", {{"columns_without_wall", noWall}, {"columns_off_sill", site.offSill}, {"walls_off_sill", site.wallOffSill.size()}, {"lines_without_wall", lineNoWall}}},
              {"assumptions", json::array({
                   "土台の曲げ・せん断は、耐力壁が短期許容せん断耐力まで働いた時の柱脚の引抜き力で見ます（地震・風で実際に出る力ではない）。引抜き力はこの計算では求めず、入力か、ほかの計算の値を使います",
                   "土台は、柱の両わきのアンカーボルトで支えた単純梁、片側にしか無い時は片持ち梁と見ます。土台の継手の向こうのボルトは数えません",
                   "アンカーボルトの引張りは、初めの設定では柱脚接合部の短期許容引張耐力で見ます（引抜き力の方が大きい時は引抜き力）。引抜き力で見る事も選べます",
                   "引抜きは、いちばん近い 1 本が全部受けると見ます。両わきが同じ距離（差 1 mm 以下）の時だけ半分ずつです。1 本に柱が 2 本つく時は、柱ごとに別の行です。同じ向きの力で同時に引き上がる柱どうしは足した力も出し、耐力を超えたら未評価にします（1 枚の壁の両端は同時に引き上がらないと見ます。どの壁か読めない柱は同時と見ます）。同じボルトの間に立つ柱の、土台の曲げ・せん断も同じです",
                   "ボルトが片側にしか無い柱は、土台の反対の端が基礎に当たって回るのを止めると見て、てこの分を増やした引張りも比べます（ボルトから反対の端までをてこの長さと見る、いちばん小さい見方。超えたら未評価）",
                   "引張りとせん断を同時に受けるアンカーボルトは、法令の本文に式が無いので、ねじの断面の鋼材を √((T/Ta)²＋(Q/Qa)²)、Qa＝Ae・fs（令第90条 表一の短期のせん断：仕上げボルトは F/2 など × 1.5、構造用鋼材は F/√3。黒皮ボルトは値が無いので未評価）で見て、1 を超えたら未評価にします。せん断は、通りの耐力を各ボルトの耐力の割合で分けます。コンクリートと土台の、引張りとせん断の同時は見ていません",
                   "引き寄せ金物（(へ)〜(ぬ)、または入力）の柱は、M16 が柱の位置で基礎に直接つなぐと見て、土台の曲げ・せん断・座金を対象外にします。その M16 はモデルに無いので、せん断の本数には入れていません（通りごとに足す本数を入れられます）",
                   "コーン状破壊の投影面積は、45 度の円を立上りの幅で切り取り、その中に入る長方形（小さい側）です。端は、同じ通りで続く土台の端までです",
                   "付着の径は、胴部径の入力が無ければ、ねじの有効断面積と同じ面積の丸の径（小さい側）です",
                   "耐力壁の無い柱と通りは、壁量の計算の入力から見分けて、表に出していません",
                   "見ていない物：コーンどうしの重なり、人通口・換気口の欠け、立上りの配筋、立上りの高さと定着長さの関係、摩擦、継手の上の土台の曲げ、土台の軸力（通りのせん断の流れ）。柱から土台へのめり込みは「柱の軸力と座屈」が長期・短期とも見ています",
                   "壁の力が無くても柱を引き上げる力（長期・積雪時、張り出した梁のてこ）がある柱は、同じ式で、材は令第89条の長期（1.1F/3。積雪時 × 1.3、短期の積雪時は 2F/3 × 0.8）、ボルトの鋼材は令第90条の長期（F/1.5。丸鋼は 155、異形鉄筋は 215 まで）、付着は短期の 1/2、座金は告示第1024号 第一の長期（1.1Fcv/3）で見ます。コーン状破壊の長期の耐力は無いので、ボルトは未評価のままです。同時に働く力なので、隣の柱の分も足します"})},
              {"basis",
               "許容応力度：建築基準法施行令 第89条（木材、短期 2F/3、常時湿潤は × 0.7）・第90条（鋼材等、短期の引張り F）・第91条（コンクリートの付着、短期 0.7×2）。e-Gov 法令検索（325CO0000000338）、2026-12-24 に確認（第89条・第90条は 2026-12-30 にも。2026-11-24 施行の版）。"
               "異形鉄筋の付着：平成12年建設省告示第1450号 第一。鋼材の F：平成12年建設省告示第2464号 第一。めり込み：平成13年国土交通省告示第1024号 第一第一号イ・第三第一号・第二号ロ（短期 2Fcv/3）。"
               "木材の Fb・Fs：平成12年建設省告示第1452号・平成13年国土交通省告示第1024号 第三。ねじの有効断面積：JIS B 1082 の式。"
               "アンカーボルトのせん断耐力・コーン状破壊の係数・座彫りの低減は法令の本文に無いので、入力の値と出典を使います"},
              {"notice", "参考値です（構造計算書ではありません。適合の判定ではありません）。入力が足りない所は「未評価」のままです"}};
  if (!outside.empty()) out["missing"] = outside;
  return out.dump();
}

}  // namespace sbr::doc
