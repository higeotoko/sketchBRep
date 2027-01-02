// Lane windbeam1 (docs/lanes/structurecalc.md): see sbr/doc/WindBeamCheck.h.
#include "sbr/Probe.h"
#include "sbr/FrameLine.h"  // lane outerface1: by the line a timber belongs to
#include "sbr/doc/WindBeamCheck.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <optional>
#include <set>

#include <BRepClass3d_SolidClassifier.hxx>
#include <Bnd_Box.hxx>
#include <nlohmann/json.hpp>

#include "sbr/doc/BeamCheck.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/MemberCheck.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "PublicSources.h"

namespace sbr::doc {
namespace {
using nlohmann::json;
constexpr const char* kKey = "wind_beam";
constexpr double kNear = 150;       // mm: a holding point this near an end is at it
constexpr double kOnLine = 100;     // mm: on the same line
constexpr double kNothing = 0.005;  // kN: no force to speak of

std::string num(double v, int decimals) {
  char text[64];
  std::snprintf(text, sizeof text, "%.*f", decimals, v);
  return text;
}
double cut(double v, int decimals) {
  const double k = std::pow(10.0, decimals);
  return std::round(v * k) / k;
}
void once(std::vector<std::string>& list, const std::string& text) {
  if (!text.empty() && std::find(list.begin(), list.end(), text) == list.end()) list.push_back(text);
}
std::string joined(const std::vector<std::string>& list) {
  std::string out;
  for (const auto& t : list) out += (out.empty() ? "" : "／") + t;
  return out;
}
std::optional<double> numberIn(const json& j, const char* key) {
  if (!j.is_object() || !j.contains(key) || !j.at(key).is_number()) return std::nullopt;
  return j.at(key).get<double>();
}
std::string stringIn(const json& j, const char* key) { return j.is_object() && j.contains(key) && j.at(key).is_string() ? j.at(key).get<std::string>() : std::string(); }
// Lane structview1: by reference: these answers are hundreds of KB, and were copied at every look. Of a temporary: a copy, as before.
const json& listIn(const json& j, const char* key) {
  static const json none = json::array();
  return j.is_object() && j.contains(key) && j.at(key).is_array() ? j.at(key) : none;
}
const json& groupIn(const json& j, const char* key) {
  static const json none = json::object();
  return j.is_object() && j.contains(key) && j.at(key).is_object() ? j.at(key) : none;
}
json listIn(json&& j, const char* key) { return listIn(static_cast<const json&>(j), key); }
json groupIn(json&& j, const char* key) { return groupIn(static_cast<const json&>(j), key); }
json objectOf(const std::string& text) {
  json j = json::parse(text, nullptr, false);
  return j.is_object() ? j : json::object();
}
void takeAll(std::vector<std::string>& to, const json& list) {
  for (const auto& m : list)
    if (m.is_string()) once(to, m.get<std::string>());
}
json inputOf(const Document& d) { return groupIn(objectOf(d.settings().projectOutline), kKey); }
std::string attr(const Object& o, const Document& d, const char* key) {
  if (const auto it = o.attributes.find(key); it != o.attributes.end()) return it->second;
  const auto* ref = std::get_if<ComponentInstance>(&o.recipe.base);
  const auto* def = ref ? d.findDefinition(ref->definitionId) : nullptr;
  if (def && def->objects.size() == 1)
    if (const auto it = def->objects[0].attributes.find(key); it != def->objects[0].attributes.end()) return it->second;
  return {};
}
bool isBeamKind(const std::string& k) {
  static const std::set<std::string> kinds = {"rim_beam", "floor_beam", "eave_beam", "roof_beam", "beam", "girder", "purlin", "ridge"};
  return kinds.count(k) > 0;
}
std::vector<std::string> keysOf(const Document& d, const std::vector<std::string>& pieces) {
  std::vector<std::string> names;
  for (const auto& id : pieces)
    if (const Object* o = d.find(id))
      if (const auto it = o->attributes.find("frame_key"); it != o->attributes.end() && !it->second.empty()) names.push_back("member:" + it->second);
  for (const auto& id : pieces) names.push_back("member:" + id);
  return names;
}
struct Given {
  double value = 0;
  std::string source;
};
std::optional<Given> givenFor(const json& input, const char* group, const std::vector<std::string>& who) {
  const json all = groupIn(input, group);
  for (const auto& k : who)
    if (all.contains(k))
      if (const auto v = numberIn(all.at(k), "value")) return Given{*v, stringIn(all.at(k), "source")};
  return std::nullopt;
}
std::vector<std::string> withAll(std::vector<std::string> keys) {
  keys.push_back("all");
  return keys;
}
struct Run {  // one beam (its pieces joined), with its spans
  const BeamSpanForces* first = nullptr;
  std::vector<const BeamSpanForces*> spans;
};
std::vector<Run> runsOf(const std::vector<BeamSpanForces>& spans) {
  std::vector<Run> out;
  for (const auto& s : spans) {
    if (out.empty() || out.back().first->id != s.id) out.push_back({&s, {}});
    out.back().spans.push_back(&s);
  }
  return out;
}
std::string placeWords(const BeamSpanForces& b, double from, double to) {
  return std::string(b.alongX ? "Y " : "X ") + num(b.lineMm, 0) + (b.alongX ? "（X " : "（Y ") + num(from, 0) + "〜" + num(to, 0) + "）";
}
bool holdsAny(const std::vector<std::string>& pieces, const json& row) {
  const json& ids = listIn(row, "ids");
  return std::any_of(pieces.begin(), pieces.end(), [&](const auto& id) { return std::find(ids.begin(), ids.end(), json(id)) != ids.end() || stringIn(row, "id") == id; });
}

// structaudit2: where a storey's rooms and floors are, to find the beams under an upper storey's outer wall that a 下屋 hides: rooms on both
// sides below, so 屋根ふき材・軒先の検定 (which looks for the outer beams of both storeys together) does not name them.
class RoomsAndFloors {
 public:
  explicit RoomsAndFloors(const Document& d) : d_(d) {
    for (const auto& l : d.settings().levels)
      if (l.basement != "yes" && isFloorLevelName(l.name)) levels_.push_back(l.elevation);
    std::sort(levels_.begin(), levels_.end());
    for (const auto& o : d.objects()) {
      const std::string kind = attr(o, d, "kind");
      if ((kind != "floor_sheathing" && kind != "slab") || o.shape.IsNull()) continue;
      const Bnd_Box box = construction::lineBounds(d, o);
      if (box.IsVoid()) continue;
      Floor f;
      box.Get(f.x0, f.y0, f.z0, f.x1, f.y1, f.z1);
      if (kind == "slab") f.shape = d.worldShape(o);
      floors_.push_back(f);
    }
  }
  // Inside the storey over a beam with this top, with the storey under it in on both sides: 1 the side of smaller across, 2 the other, 0 neither.
  int upperSide(double top, double x0, double y0, double x1, double y1) {
    std::size_t s = 0;
    for (std::size_t i = 1; i < levels_.size(); ++i)
      if (std::abs(levels_[i] - top) <= 400) s = i;
    if (!s || !inside(s - 1, x0, y0) || !inside(s - 1, x1, y1)) return 0;
    const bool a = inside(s, x0, y0), b = inside(s, x1, y1);
    return a == b ? 0 : a ? 1 : 2;
  }
  std::optional<bool> floorAt(double z, double x, double y) const {  // nothing: no floor in the model at this height
    bool boards = false, any = false;
    for (const Floor& f : floors_)
      if (std::abs(f.z1 - z) <= 300) any = true, boards = boards || f.shape.IsNull();
    if (!any) return std::nullopt;
    for (const Floor& f : floors_) {
      if (std::abs(f.z1 - z) > 300 || (boards && !f.shape.IsNull()) || x < f.x0 || x > f.x1 || y < f.y0 || y > f.y1) continue;
      if (f.shape.IsNull()) return true;
      if (BRepClass3d_SolidClassifier in(f.shape, gp_Pnt(x, y, f.z1 - std::min(5.0, (f.z1 - f.z0) / 2)), 1e-3); in.State() == TopAbs_IN) return true;
    }
    return false;
  }

 private:
  struct Floor {
    double x0 = 0, y0 = 0, z0 = 0, x1 = 0, y1 = 0, z1 = 0;
    TopoDS_Shape shape;  // a slab's; a board is its box
  };
  bool inside(std::size_t storey, double x, double y) {
    auto it = rooms_.find(storey);
    if (it == rooms_.end()) it = rooms_.emplace(storey, Modeler::enclosedOutlines(d_, levels_[storey])).first;
    for (const auto& loop : it->second) {
      bool in = false;
      for (std::size_t i = 0, j = loop.size() - 1; i < loop.size(); j = i++)
        if ((loop[i].Y() > y) != (loop[j].Y() > y) && x < (loop[j].X() - loop[i].X()) * (y - loop[i].Y()) / (loop[j].Y() - loop[i].Y()) + loop[i].X()) in = !in;
      if (in) return true;
    }
    return false;
  }
  const Document& d_;
  std::vector<double> levels_;
  std::vector<Floor> floors_;
  std::map<std::size_t, std::vector<std::vector<gp_Pnt>>> rooms_;
};

// The checks of one member, and what they say together.
struct Sheet {
  json row;
  std::vector<std::string> missing;
  bool over = false;
  double worst = -1;
  // ratio: nothing is known enough to tell one. `lacks`: it stays open though a part of it is told.
  void take(const std::string& what, const std::string& label, const std::string& where, std::optional<double> ratio, const std::vector<std::string>& lacks, std::string text, bool reference = false) {
    const bool bad = ratio && *ratio > 1 + 1e-9;
    const std::string status = bad ? "over" : ratio && lacks.empty() ? "within" : "not_evaluated";
    if (!lacks.empty()) text += (bad ? "。分かっている分だけで 1 を超えます。無い物：" : "。未評価：") + joined(lacks);
    row["checks"].push_back({{"what", what}, {"label", label}, {"where", where}, {"ratio", ratio ? json(cut(*ratio, 3)) : json(nullptr)}, {"status", status}, {"reference", reference}, {"missing", lacks}, {"text", text}});
    for (const auto& m : lacks) once(missing, m);
    over = over || bad;
    if (ratio && *ratio > worst) worst = *ratio, row["worst"] = label + "・" + where;
  }
  json done() {
    if (!row.contains("checks")) row["checks"] = json::array();
    if (!row.contains("worst")) row["worst"] = nullptr;
    row["ratio"] = worst >= 0 ? json(cut(worst, 3)) : json(nullptr);
    row["status"] = over ? "over" : missing.empty() && worst >= 0 ? "within" : "not_evaluated";
    row["missing"] = missing;
    return row;
  }
};
}  // namespace

double evenLoadMomentKnm(double w, double a, double b, double x) { return x <= a || x >= b ? 0 : w * (x - a) * (b - x) / 2 / 1e9; }
double evenLoadSagMm(double w, double length, double youngs, double inertia) {
  return youngs > 0 && inertia > 0 ? 5 * (w / 1000) * std::pow(length, 4) / (384 * youngs * inertia) : 0;
}
double lineAxialKn(std::pair<double, double> span, const std::vector<LineWall>& lower, const std::vector<LineWall>& upper, double x) {
  const auto part = [&](double a, double b) { return b - a > 1e-9 ? std::clamp((x - a) / (b - a), 0.0, 1.0) : x >= a ? 1.0 : 0.0; };
  double even = 0, n = 0;
  for (const auto& w : lower) even += w.kn, n -= w.kn * part(w.fromMm, w.toMm);
  for (const auto& w : upper) even -= w.kn, n += w.kn * part(w.fromMm, w.toMm);
  return n + even * part(span.first, span.second);
}

// ---- the inputs

Status setWindBeam(Modeler& modeler, const std::string& text) { return modeler.setProjectOutlineData(kKey, text, "", "", "耐風梁・柱の面外の風・梁の軸力の入力"); }

Result<std::string> windBeamText(const Document& document, const std::string& edit) {
  using R = Result<std::string>;
  const json e = json::parse(edit, nullptr, false);
  if (!e.is_object()) return R::failure("耐風梁・軸力の入力は object です（held・splice・end・sag・strength・axial・buckling）");
  struct Kind {
    const char *key, *name;
    double low, high;
    bool all, member;
    std::vector<std::string> words;
  };
  static const std::vector<Kind> kinds = {{"held", "横に留まる所（X か Y、mm）", -1e7, 1e7, false, true, {}},
                                          {"splice", "継手の横の曲げの短期耐力 kN·m", 0.001, 1000, true, true, {}},
                                          {"end", "端の仕口の横の力の短期耐力 kN", 0.01, 1000, true, true, {}},
                                          {"sag", "横のたわみの限度（長さ ÷ この数）", 1, 10000, false, false, {"beam", "column"}},
                                          {"strength", "材の値 N/mm²", 0.01, 50000, false, false, {"beam_ft", "beam_fc", "beam_e", "column_fs", "column_e"}},
                                          {"axial", "横架材の軸力 kN", 0, 1000, false, true, {}},
                                          {"buckling", "座屈長さ mm", 1, 20000, false, true, {}}};
  std::set<std::string> members;
  for (const auto& o : document.objects()) {
    if (!isBeamKind(attr(o, document, "kind"))) continue;
    members.insert("member:" + o.id);
    if (const auto it = o.attributes.find("frame_key"); it != o.attributes.end() && !it->second.empty()) members.insert("member:" + it->second);
  }
  json all = inputOf(document);
  for (const auto& [group, edits] : e.items()) {
    const auto kind = std::find_if(kinds.begin(), kinds.end(), [&, g = group](const Kind& k) { return g == k.key; });
    if (kind == kinds.end()) return R::failure("耐風梁・軸力の入力に「" + group + "」という項目はありません（held・splice・end・sag・strength・axial・buckling）");
    if (edits.is_null()) {
      all.erase(group);
      continue;
    }
    if (!edits.is_object()) return R::failure(std::string(kind->name) + "は {どれ: 値} の object です");
    json kept = groupIn(all, group.c_str());
    for (const auto& [who, value] : edits.items()) {
      const std::string where = std::string(kind->name) + "「" + who + "」";
      if (value.is_null() || value.empty()) {
        kept.erase(who);
        continue;
      }
      const bool known = std::find(kind->words.begin(), kind->words.end(), who) != kind->words.end() || (kind->all && who == "all") || (kind->member && (members.count(who) || kept.contains(who)));
      if (!known) {
        std::string choices;
        for (const auto& w : kind->words) choices += (choices.empty() ? "" : "・") + w;
        if (kind->all) choices += "all";
        if (kind->member) choices += (choices.empty() ? "" : "・") + std::string("member:<梁の id か frame_key>");
        return R::failure(where + "：" + choices + " のどれかで書きます");
      }
      const auto check = [&](const json& one) -> std::string {
        if (!one.is_object()) return where + "は {value, source} です";
        for (const auto& [k, v] : one.items()) {
          (void)v;
          if (k != "value" && k != "source") return where + "に「" + k + "」という項目はありません";
        }
        const auto v = numberIn(one, "value");
        if (!v || !std::isfinite(*v) || *v < kind->low || *v > kind->high) return where + "の value は " + num(kind->low, kind->low > 0 && kind->low < 1 ? 3 : 0) + "〜" + num(kind->high, 0) + " の数です";
        const std::string s = stringIn(one, "source");
        if (s.empty() || s.size() > 300 || s.find('\n') != std::string::npos) return where + "の値の出典が要ります（1行、100 字まで。どの図・どの計算・だれの判断か）";
        return {};
      };
      if (std::string(kind->key) == "held") {
        if (!value.is_array()) return R::failure(where + "は、場所の並びです");
        for (const auto& one : value)
          if (const auto bad = check(one); !bad.empty()) return R::failure(bad);
      } else if (const auto bad = check(value); !bad.empty()) return R::failure(bad);
      kept[who] = value;
    }
    if (kept.empty()) all.erase(group);
    else all[group] = kept;
  }
  return R(all.dump());
}

// ---- the sideways spans

std::string windBeamSpans(const Document& d, const std::string& eavesText) {
  const json eaves = objectOf(eavesText), input = inputOf(d);
  const std::vector<BeamSpanForces> spans = beamSpanForces(d, std::nullopt);
  const std::vector<Run> runs = runsOf(spans);
  struct Post {
    std::string key;
    double x, y, z0, z1;
    ObjectId id;
  };
  std::vector<Post> through;
  for (const auto& o : d.objects()) {
    if (attr(o, d, "kind") != "through_column" || o.shape.IsNull()) continue;
    const Bnd_Box box = construction::lineBounds(d, o);
    if (box.IsVoid()) continue;
    double x0, y0, z0, x1, y1, z1;
    box.Get(x0, y0, z0, x1, y1, z1);
    const auto key = o.attributes.find("frame_key");
    through.push_back({"member:" + (key != o.attributes.end() && !key->second.empty() ? key->second : o.id), (x0 + x1) / 2, (y0 + y1) / 2, z0, z1, o.id});
  }
  struct Hold {
    double at = 0;
    std::string kind, text, column;
    std::vector<ObjectId> beam;  // lane structfig1: the beam across, which takes the force along itself
  };
  json out = {{"spans", json::array()}, {"columns", json::object()}, {"untold", listIn(eaves, "untold_wind_beams")}};
  std::vector<std::string> missing;
  // Lane structfig1: what is said of one beam only: the text -> its pieces, and the beams across and the 通し柱 it leans on (from..to): their own
  // forces are not known either.
  json missingOf = json::object();
  const auto saidOf = [&](const std::string& text, const BeamSpanForces& b, double from, double to) {
    once(missing, text);
    std::vector<std::string> whose;
    for (const auto& id : listIn(missingOf, text.c_str())) once(whose, id.get<std::string>());
    for (const auto& id : b.pieces) once(whose, id);
    const auto within = [&](double at) { return at >= from - kNear && at <= to + kNear; };
    for (const Run& other : runs) {
      const BeamSpanForces& o = *other.first;
      if (o.alongX == b.alongX || !within(o.lineMm) || o.topMm < b.topMm - b.depthMm + 10 || o.topMm - o.depthMm > b.topMm - 10) continue;
      if (o.runStartMm > b.lineMm + b.widthMm / 2 + 60 || o.runEndMm < b.lineMm - b.widthMm / 2 - 60) continue;
      for (const auto& id : o.pieces) once(whose, id);
    }
    for (const Post& p : through)
      if (within(b.alongX ? p.x : p.y) && std::abs((b.alongX ? p.y : p.x) - b.lineMm) <= kOnLine && p.z0 < b.topMm && p.z1 > b.topMm) once(whose, p.id);
    missingOf[text] = whose;
  };
  std::map<std::string, std::pair<double, double>> widths;
  RoomsAndFloors rooms(d);
  const json said = groupIn(groupIn(objectOf(d.settings().projectOutline), "eave_check"), "wind_beams");  // the person's word on a beam (true / false)
  const auto told = [&](const BeamSpanForces& b) {
    return std::any_of(b.pieces.begin(), b.pieces.end(), [&](const std::string& id) {
      const Object* o = d.find(id);
      const std::string key = o ? attr(*o, d, "frame_key") : std::string();
      return said.contains(id) || (!key.empty() && said.contains(key));
    });
  };
  // Lane structfig1: whether a floor lies along the beam across, to take the force on (nothing: no floor in the model at its height).
  const auto floorBeside = [&](const std::vector<ObjectId>& pieces) -> json {
    json out = nullptr;
    for (const Run& r : runs) {
      const BeamSpanForces& o = *r.first;
      if (o.pieces != pieces) continue;
      for (int k = 1; k < 10; ++k)
        for (const double side : {-400.0, 400.0}) {
          const double at = o.runStartMm + (o.runEndMm - o.runStartMm) * k / 10, line = o.lineMm + side;
          if (const auto there = rooms.floorAt(o.topMm, o.alongX ? at : line, o.alongX ? line : at)) {
            if (*there) return true;
            out = false;
          }
        }
    }
    return out;
  };
  for (const Run& run : runs) {
    const BeamSpanForces& b = *run.first;
    if ((b.kind == "rim_beam" || b.kind == "floor_beam" || b.kind == "beam" || b.kind == "girder") && !told(b)) {
      double from = 1e300, to = -1e300;
      for (const BeamSpanForces* s : run.spans)
        for (const double part : {0.25, 0.5, 0.75}) {
          const double at = s->fromMm + (s->toMm - s->fromMm) * part, x0 = b.alongX ? at : b.lineMm - 400, y0 = b.alongX ? b.lineMm - 400 : at, x1 = b.alongX ? at : b.lineMm + 400, y1 = b.alongX ? b.lineMm + 400 : at;
          const int side = rooms.upperSide(b.topMm, x0, y0, x1, y1);
          if (!side) continue;
          const auto one = rooms.floorAt(b.topMm, x0, y0), two = rooms.floorAt(b.topMm, x1, y1);  // a floor on either side holds it
          if (one && two && !*one && !*two) from = std::min(from, s->fromMm), to = std::max(to, s->toMm);
        }
      if (to > from) saidOf("耐風梁：" + b.name + "（" + placeWords(b, from, to) + "）は、上の階の外壁の下で、内側が吹抜け・階段、外側が下屋です。外壁の風で横に曲がりますが、検定に入っていません。「軒先・けらば・屋根ふき材の風」の入力の「耐風梁」で、この梁を「検定する」か、下屋の屋根などの水平構面が横に留めるので「しない」かを選びます（AI は set_eave_check の wind_beams に true / false）", b, from, to);
    }
    struct Open {
      double from, to;
      json row;
    };
    std::vector<Open> open;
    for (const auto& r : listIn(eaves, "wind_beams"))
      if (holdsAny(b.pieces, r) && numberIn(r, "from_mm") && numberIn(r, "to_mm")) {
        const double from = *numberIn(r, "from_mm"), to = *numberIn(r, "to_mm");
        // (two beams of one line have their own rows)
        if (!open.empty() && std::abs(open.back().to - from) < kNear) open.back().to = to;
        else open.push_back({from, to, r});
      }
    if (open.empty()) continue;
    const double foot = b.topMm - b.depthMm, half = b.widthMm / 2, runFrom = b.runStartMm, runTo = b.runEndMm;
    const auto keys = keysOf(d, b.pieces);
    std::vector<Hold> holds;
    for (const Run& other : runs) {
      const BeamSpanForces& o = *other.first;
      if (o.alongX == b.alongX || o.topMm < foot + 10 || o.topMm - o.depthMm > b.topMm - 10) continue;
      if (o.runStartMm > b.lineMm + half + 60 || o.runEndMm < b.lineMm - half - 60) continue;
      holds.push_back({o.lineMm, "beam", "直交する梁（" + o.name + " " + num(o.widthMm, 0) + "×" + num(o.depthMm, 0) + "）", "", o.pieces});
    }
    for (const Post& p : through)
      if (std::abs((b.alongX ? p.y : p.x) - b.lineMm) <= kOnLine && p.z0 < foot - 20 && p.z1 > b.topMm + 20) holds.push_back({b.alongX ? p.x : p.y, "through_column", "通し柱", p.key});
    for (const auto& key : keys)
      if (const json own = groupIn(input, "held"); own.contains(key)) {
        for (const auto& g : own.at(key)) holds.push_back({g.at("value").get<double>(), "given", "入力（" + stringIn(g, "source") + "）", ""});
        break;
      }
    std::vector<double> joints;  // the 継手
    for (const auto& id : b.pieces)
      if (const Object* o = d.find(id)) {
        const Bnd_Box box = construction::lineBounds(d, *o);
        if (box.IsVoid()) continue;
        double x0, y0, z0, x1, y1, z1;
        box.Get(x0, y0, z0, x1, y1, z1);
        if (const double to = b.alongX ? x1 : y1; to < b.runEndMm - 20) joints.push_back(to);
      }
    for (const Open& o : open) {
      std::vector<Hold> on;  // the two ends, and what is between
      const auto best = [&](double at, double reach) -> std::optional<Hold> {
        std::optional<Hold> found;
        for (const Hold& h : holds) {
          if (std::abs(h.at - at) > reach) continue;
          if (!found || (found->kind == "through_column" && h.kind == "beam")) found = h;  // a beam across takes it before the column bends
        }
        return found;
      };
      const auto end = [&](double at, bool start) {
        if (const auto h = best(at, kNear)) return Hold{at, h->kind, h->text, h->column, h->beam};
        if (start ? runFrom < at - kNear : runTo > at + kNear) return Hold{at, "floor", "ここから先は、内側に床が付く", ""};
        return Hold{at, "none", "横に留まる物がモデルから読めません", ""};
      };
      on.push_back(end(o.from, true));
      for (const Hold& h : holds) {
        if (h.at <= o.from + kNear || h.at >= o.to - kNear) continue;
        if (std::any_of(on.begin(), on.end(), [&](const Hold& x) { return std::abs(x.at - h.at) <= kOnLine; })) continue;
        const Hold one = best(h.at, kOnLine).value_or(h);
        on.push_back({h.at, one.kind, one.text, one.column, one.beam});
      }
      on.push_back(end(o.to, false));
      std::sort(on.begin(), on.end(), [](const Hold& x, const Hold& y) { return x.at < y.at; });
      for (std::size_t i = 0; i + 1 < on.size(); ++i) {
        const double from = on[i].at, to = on[i + 1].at;
        std::vector<std::string> lacks;
        json held = json::array(), splices = json::array();
        for (const Hold* h : {&on[i], &on[i + 1]}) {
          held.push_back({{"at_mm", cut(h->at, 1)}, {"kind", h->kind}, {"text", h->text}});
          if (h->kind == "beam") held.back()["beams"] = h->beam, held.back()["floor"] = floorBeside(h->beam);
          if (h->kind == "none") once(lacks, "耐風梁の横の支え：" + b.name + "（" + placeWords(b, o.from, o.to) + "）の端 " + num(h->at, 0) + " を横に留める物（直交する梁・通し柱・床）がモデルから読めません。留まるなら、場所と根拠を入れます（held）");
          if (h->kind == "through_column")
            for (int storey = 1; storey <= 9; ++storey) {
              auto& w = widths[h->column + "@" + std::to_string(storey)];
              (b.alongX ? w.second : w.first) += (to - from) / 2;  // the wind along Y bends a beam along X
            }
        }
        for (const double j : joints)
          if (j > from + kNear && j < to - kNear) splices.push_back(cut(j, 1));
        const auto load = numberIn(o.row, "load_n_m");
        json lackingLoad = json::array();
        if (!load) lackingLoad = listIn(o.row, "load_missing");
        out["spans"].push_back({{"id", b.id}, {"ids", b.pieces}, {"key", keys.front()}, {"kind", b.kind}, {"name", b.name}, {"storey", b.storey}, {"along_x", b.alongX}, {"line_mm", cut(b.lineMm, 1)}, {"from_mm", cut(from, 1)}, {"to_mm", cut(to, 1)},
                                {"span_mm", cut(to - from, 1)}, {"chosen", o.row.value("chosen", false)}, {"load_n_m", load ? json(*load) : json(nullptr)}, {"load_text", stringIn(o.row, "load_text")}, {"load_missing", lackingLoad}, {"held", held}, {"splices", splices},
                                {"missing", lacks}});
        for (const auto& m : lacks) saidOf(m, b, o.from, o.to);
      }
    }
  }
  for (const auto& [key, w] : widths) out["columns"][key] = {{"x_mm", cut(w.first, 1)}, {"y_mm", cut(w.second, 1)}};
  if (!out["untold"].empty()) {
    std::vector<std::string> storeys;
    for (const auto& u : out["untold"]) once(storeys, stringIn(u, "storey"));
    once(missing, "耐風梁：" + joined(storeys) + "の床板・床がモデルに無いので、吹抜け・階段に面する梁が拾えません（床を入れるか、屋根ふき材・軒先の検定の「耐風梁」で梁を選びます）");
  }
  out["missing"] = missing, out["missing_of"] = missingOf;
  return out.dump();
}

std::map<std::string, std::pair<double, double>> windBeamColumnWidths(const std::string& spans) {
  std::map<std::string, std::pair<double, double>> out;
  const json columns = groupIn(objectOf(spans), "columns");
  for (const auto& [key, w] : columns.items()) out[key] = {numberIn(w, "x_mm").value_or(0), numberIn(w, "y_mm").value_or(0)};
  return out;
}

// ---- the checks

namespace {
class WindBeams {
 public:
  WindBeams(const Document& document, const WindBeamSources& sources)
      : d_(document), sources_(sources), in_(inputOf(document)), forces_(beamSpanForces(document, memberSnow(document).load)), runs_(runsOf(forces_)), wind_(objectOf(sources.spans)), details_(objectOf(sources.beamDetails)),
        posts_(objectOf(sources.posts)), floors_(objectOf(sources.diaphragm)), walls_(objectOf(sources.wallLines)) {
    for (int n = 1; n <= 9; ++n)
      for (const auto& l : d_.settings().levels)
        if (l.basement != "yes" && levelNameOfFloor(l.name, std::to_string(n))) {
          levels_.push_back(l.elevation);
          break;
        }
  }
  std::string report() {
    probe::Laps laps("wind_beams");  // lane structview1 (SBR_PROBE)
    beams(), laps("beams");
    columns(), laps("columns");
    axial(), laps("axial");
    return done();
  }

 private:
  // ---- what the checks of a beam share
  struct Stuff {
    BeamStrength s;
    double ft = 0, fc = 0, e = 0;
    std::string ftText, fcText, eText;
  };
  Stuff stuffOf(const std::string& kind) const {
    Stuff out;
    out.s = beamStrengthOf(d_, kind);
    out.ft = out.s.ft, out.fc = out.s.fc, out.e = out.s.youngs;
    out.ftText = out.fcText = "告示の行";
    const auto own = [&](const char* who, double& v, std::string& text) {
      if (const auto g = givenFor(in_, "strength", {who}); g && v <= 0) v = g->value, text = "入力。出典：" + g->source;
    };
    own("beam_ft", out.ft, out.ftText), own("beam_fc", out.fc, out.fcText), own("beam_e", out.e, out.eText);
    return out;
  }
  json detailOf(const std::vector<std::string>& pieces, double from) const {  // beam2's answer for the span that starts there
    for (const auto& b : listIn(details_, "beams"))
      if (holdsAny(pieces, b))
        for (const auto& s : listIn(b, "spans"))
          if (std::abs(numberIn(s, "from_mm").value_or(1e12) - from) < 1) return s;
    return json::object();
  }
  struct Force {
    std::string label, text;
    double kn = 0;
    std::vector<std::string> missing;
  };
  static double effectiveLength(const std::optional<Given>& own, double length) { return own ? own->value : length; }

  // N with the bending about both axes at one place; the worse of the pull and the push.
  struct Together {
    std::optional<double> ratio;
    std::string text;
    std::vector<std::string> missing;
  };
  Together together(const BeamSpanForces& b, const Stuff& stuff, const json& level, const json& place, double windKnm, const Force& n, double sideLength, double spanLength) const {
    Together out;
    takeAll(out.missing, listIn(level, "missing")), takeAll(out.missing, listIn(place, "missing"));
    for (const auto& m : n.missing) once(out.missing, m);
    once(out.missing, stuff.s.missing);
    if (stuff.s.fb <= 0 || !listIn(place, "missing").empty()) return out;
    const double w = b.widthMm, h = b.depthMm, f = allowableFactor(true, false, level.value("wet", false)), parallel = level.value("parallel", 1.0), size = glulamSizeFactor(stuff.s.sizeTable, h);
    // Lane structmerge1 (struct1's rule): a wall's pair, or an end past its support, can bend the beam upward: the lower Fb of 負の曲げ.
    const double wall = numberIn(place, "wall_moment_knm").value_or(level.value("wall_moment_knm", 0.0)), own = wall > 0 || place.value("upward", false) || b.fb <= b.fbUpward + 1e-9 ? stuff.s.fbUpward : stuff.s.fb;
    const double fb = f * own * size * parallel, side = f * stuff.s.fbSide, mv = place.value("moment_knm", 0.0) + wall;
    const double zx = w * h * h / 6 * place.value("factor", 1.0), down = mv * 1e6 / zx / fb;
    out.text = "鉛直 " + stringIn(level, "formula") + "：Mv＝" + (wall > 0 ? num(mv - wall, 3) + "＋梁に載る耐力壁 " + num(wall, 3) + "＝" : std::string()) + num(mv, 3) + " kN·m、σ＝Mv/Zx " + num(zx, 0) + "＝" + num(mv * 1e6 / zx, 2) + "、fb " + num(fb, 2) +
               (parallel != 1 ? "（" + stringIn(level, "parallel_text") + "）" : "") + "、比 " + num(down, 3);
    double sum = down;
    if (windKnm > 0) {
      const auto weak = numberIn(place, "weak_factor");
      if (!weak) once(out.missing, "欠き取りの割合（loss）に、横の曲げの断面係数がどれだけ減るか（weak_loss）が未入力です");
      const double zy = h * w * w / 6 * weak.value_or(1), across = windKnm * 1e6 / zy / side;
      sum += across;
      out.text += "。風：Mw＝" + num(windKnm, 3) + " kN·m、σ＝Mw/Zy " + num(zy, 0) + "＝" + num(windKnm * 1e6 / zy, 2) + "、fb " + num(side, 2) + (stuff.s.fbSide != stuff.s.fb ? "（幅方向）" : "") + "、比 " + num(across, 3);
    }
    if (n.kn > kNothing) {
      const auto area = numberIn(place, "area_factor");
      if (!area) once(out.missing, "欠き取りの割合（loss）に、断面積がどれだけ減るか（area_loss）が未入力です");
      const double a = w * h * area.value_or(1), stress = n.kn * 1000 / a, slender = std::max(sideLength / (w / std::sqrt(12.0)), spanLength / (h / std::sqrt(12.0))), eta = bucklingFactor(slender);
      double pull = 0, push = 0;
      out.text += "。軸力 N＝" + num(n.kn, 2) + " kN（" + n.text + "）、σ＝N/A " + num(a, 0) + "＝" + num(stress, 2);
      if (stuff.ft > 0) pull = stress / (f * stuff.ft), out.text += "、引張り ft " + num(f * stuff.ft, 2) + " で比 " + num(pull, 3);
      else once(out.missing, "梁の材の引張りの基準強度 Ft（strength の beam_ft）");
      if (stuff.fc > 0) push = stress / (eta * f * stuff.fc), out.text += "、圧縮 fk＝η " + num(eta, 3) + "（λ " + num(slender, 1) + "）×" + num(f * stuff.fc, 2) + "＝" + num(eta * f * stuff.fc, 2) + " で比 " + num(push, 3);
      else once(out.missing, "梁の材の圧縮の基準強度 Fc（strength の beam_fc）");
      sum += std::max(pull, push);
    }
    out.ratio = sum;
    out.text += "。合わせて " + num(sum, 3);
    return out;
  }

  // ---- the axial forces
  int planeOf(double top) const {  // 1: over the first storey
    int n = 0;
    for (const double z : levels_) n += z + 1000 < top;
    return n;
  }
  // From the 水平構面 seen as a beam: the wind or the earthquake across this one.
  Force chord(const BeamSpanForces& b, bool wind) const {
    Force out;
    out.label = wind ? "水平構面の縁・暴風時" : "水平構面の縁・地震時";
    const std::string dir = b.alongX ? "Y" : "X", key = wind ? "w" : "k";
    const int plane = planeOf(b.topMm);
    if (!sources_.diaphragmWhy.empty()) {
      bool solved = false;
      const json storeys = listIn(floors_, "storeys");
      if (plane >= 1 && static_cast<std::size_t>(plane) <= storeys.size())
        for (const auto& one : listIn(storeys[static_cast<std::size_t>(plane - 1)], "directions"))
          if (stringIn(one, "direction") == dir) solved = !groupIn(one, ("sum_" + key).c_str()).empty();
      if (!solved) {
        out.missing.push_back(sources_.diaphragmWhy + "ので、水平構面から梁に入る軸力がありません");
        return out;
      }
    }
    for (const auto& c : listIn(floors_, "chords")) {
      if (stringIn(c, "direction") != dir || std::find(b.pieces.begin(), b.pieces.end(), stringIn(c, "beam")) == b.pieces.end()) continue;
      const auto t = numberIn(c, ("t_" + key + "_kn").c_str());
      if (!t) once(out.missing, "水平構面から梁に入る軸力（" + dir + " 方向。" + stringIn(c, "text") + "）");
      else if (*t > out.kn) out.kn = *t, out.text = "水平構面：" + stringIn(c, "text");
    }
    return out;
  }
  // Along a line of 耐力壁: what the floor gathers into the walls under it, on the way there.
  Force line(const BeamSpanForces& b, bool wind) const {
    Force out;
    out.label = wind ? "耐力壁の通り・暴風時" : "耐力壁の通り・地震時";
    const std::string dir = b.alongX ? "X" : "Y";
    const char* key = wind ? "qw_kn" : "qe_kn";
    const int plane = planeOf(b.topMm);
    const auto lineOf = [&](int storey, bool& there, double& kn) {
      for (const auto& s : listIn(walls_, "storeys")) {
        if (stringIn(s, "floor") != std::to_string(storey)) continue;
        for (const auto& one : listIn(s, "directions"))
          if (stringIn(one, "direction") == dir)
            for (const auto& l : listIn(one, "lines"))
              if (std::abs(numberIn(l, "at_mm").value_or(1e12) - b.lineMm) <= kOnLine) {
                there = true;
                if (const auto q = numberIn(l, key)) kn += std::abs(*q);
                else once(out.missing, sources_.wallLinesWhy.empty() ? "通りの耐力壁が負担する力（" + dir + " 方向 " + num(b.lineMm, 0) + "）" : sources_.wallLinesWhy + "ので、通りの耐力壁が負担する力がありません");
              }
      }
    };
    bool lower = false, upper = false;
    double p = 0, q = 0;
    if (listIn(walls_, "storeys").empty()) {
      out.missing.push_back((sources_.wallLinesWhy.empty() ? std::string("耐力壁線の答えが無い") : sources_.wallLinesWhy) + "ので、通りの耐力壁が負担する力がありません");
      return out;
    }
    lineOf(plane, lower, p), lineOf(plane + 1, upper, q);
    if ((!lower && !upper) || !out.missing.empty()) return out;
    const auto shares = [&](int storey, double kn) {
      std::vector<LineWall> list;
      double sum = 0;
      for (const auto& w : listIn(walls_, "walls")) {
        if (stringIn(w, "floor") != std::to_string(storey) || stringIn(w, "direction") != dir || std::abs(numberIn(w, "line_mm").value_or(1e12) - b.lineMm) > kOnLine) continue;
        const json qa = listIn(w, "qa_kn");
        if (qa.size() != 2 || !qa[0].is_number() || !qa[1].is_number()) {
          once(out.missing, "壁 " + stringIn(w, "id") + "の短期許容せん断耐力（鉛直構面の検討）が未評価なので、通りの力を壁に分けられません");
          continue;
        }
        const double from = numberIn(w, "from_mm").value_or(0), to = numberIn(w, "to_mm").value_or(0), one = (qa[0].get<double>() + qa[1].get<double>()) / 2;
        list.push_back({std::min(from, to), std::max(from, to), one});
        sum += one;
      }
      if (sum <= 1e-9 && kn > kNothing) once(out.missing, "通り（" + dir + " 方向 " + num(b.lineMm, 0) + "）の力を受ける耐力壁の位置");
      for (auto& w : list) w.kn = sum > 0 ? kn * w.kn / sum : 0;
      return list;
    };
    const auto below = shares(plane, p), above = shares(plane + 1, q);
    if (!out.missing.empty()) return out;
    double from = 1e300, to = -1e300;
    for (const Run& r : runs_)
      if (r.first->alongX == b.alongX && std::abs(r.first->lineMm - b.lineMm) <= kOnLine && planeOf(r.first->topMm) == plane) from = std::min(from, r.first->runStartMm), to = std::max(to, r.first->runEndMm);
    double at = b.fromMm, signedKn = 0;
    std::vector<double> xs = {b.fromMm, b.toMm};
    for (const auto* list : {&below, &above})
      for (const auto& w : *list)
        for (const double x : {w.fromMm, w.toMm})
          if (x > b.fromMm && x < b.toMm) xs.push_back(x);
    for (const double x : xs)  // straight between the walls' ends
      if (const double n = lineAxialKn({from, to}, below, above, x); std::abs(n) > std::abs(signedKn)) signedKn = n, at = x;
    out.kn = std::abs(signedKn);
    out.text = "耐力壁の通り：下の階の壁が受ける " + num(p, 2) + " kN" + (upper ? "、上の階の壁から来る " + num(q, 2) + " kN" : std::string()) + "。床から通りの長さ " + num((to - from) / 1000, 3) + " m に均しく " + num(p - q, 2) + " kN。" + (b.alongX ? "X " : "Y ") + num(at, 0) +
               " で |N|＝" + num(out.kn, 2) + " kN";
    return out;
  }
  // Lane structfig1: the ends of the 耐風梁 it holds sideways: their w l / 2 along this beam, until a floor takes it. The wind is along this
  // beam then, as it is for the walls on its line: the two together.
  Force prop(const BeamSpanForces& b) const {
    Force out;
    out.label = "耐風梁の横の支え・暴風時";
    std::string parts;
    for (const auto& h : listIn(wind_, "spans"))
      for (const auto& end : listIn(h, "held")) {
        const json beams = listIn(end, "beams");
        if (std::none_of(beams.begin(), beams.end(), [&](const json& id) { return std::find(b.pieces.begin(), b.pieces.end(), id.get<std::string>()) != b.pieces.end(); })) continue;
        const std::string where = std::string(h.value("along_x", false) ? "Y " : "X ") + num(h.at("line_mm").get<double>(), 0);
        if (const auto w = numberIn(h, "load_n_m")) {
          const double kn = *w * h.at("span_mm").get<double>() / 1000 / 2 / 1000;
          out.kn += kn;
          parts += (parts.empty() ? "" : "＋") + num(kn, 2) + "（" + where + " の耐風梁 " + num(h.at("span_mm").get<double>(), 0) + " mm の半分）";
        } else once(out.missing, "耐風梁（" + where + "）に掛かる風の力が無いので、それを横に支える梁に入る軸力がありません");
        const json floor = end.contains("floor") ? end.at("floor") : json(nullptr);
        if (floor.is_null()) once(out.missing, "耐風梁を横に支える梁（" + where + " の耐風梁）の高さに、床板・床がモデルに無いので、受けた力を渡す先が読めません");
        else if (floor == json(false)) once(out.missing, "耐風梁を横に支える梁（" + where + " の耐風梁）のどちら側にも床が付いていないので、受けた力をその先のどこへ渡すかが読めません");
      }
    if (out.kn <= kNothing) return out;
    out.text = "耐風梁の横の支え：" + parts + "＝" + num(out.kn, 2) + " kN（床へ渡すまで減らさない）";
    const Force along = line(b, true);
    for (const auto& m : along.missing) once(out.missing, m);
    if (along.kn > kNothing) out.kn += along.kn, out.text += "。同じ向きの風の " + along.text + "。足して " + num(out.kn, 2) + " kN";
    return out;
  }
  Force pick(const BeamSpanForces& b, const std::vector<std::string>& keys, const Force& worked) const {
    if (const auto own = givenFor(in_, "axial", keys)) return {worked.label, "入力。出典：" + own->source, own->value, {}};
    (void)b;
    return worked;
  }

  // ---- 耐風梁
  void beams() {
    takeAll(missing_, listIn(wind_, "missing"));
    for (const auto& h : listIn(wind_, "spans")) {
      const Run* run = nullptr;
      for (const Run& r : runs_)
        if (holdsAny(r.first->pieces, h)) run = &r;
      if (!run) continue;
      const BeamSpanForces& b = *run->first;
      const double from = h.at("from_mm"), to = h.at("to_mm"), length = to - from;
      const auto keys = keysOf(d_, b.pieces);
      const Stuff stuff = stuffOf(b.kind);
      Sheet t;
      t.row = {{"id", b.id}, {"ids", b.pieces}, {"key", keys.front()}, {"kind", b.kind}, {"name", b.name}, {"storey", b.storey}, {"place", placeWords(b, from, to)}, {"section", num(b.widthMm, 0) + "×" + num(b.depthMm, 0)}, {"span_mm", cut(length, 1)},
               {"held", h.at("held")}, {"timber", stuff.s.text}, {"load_n_m", h.at("load_n_m")}, {"checks", json::array()}};
      t.row["text"] = std::string(h.value("chosen", false) ? "人が選んだ梁。" : "外周で、内側に床の無い所に面する梁。") + "横の支えの間 " + num(length, 0) + " mm（" + num(from, 0) + "：" + stringIn(h.at("held")[0], "text") + "、" + num(to, 0) + "：" +
                      stringIn(h.at("held")[1], "text") + "）。" + stringIn(h, "load_text") + "。Zy＝せい×幅²/6＝" + num(b.depthMm * b.widthMm * b.widthMm / 6, 0) + " mm³";
      takeAll(t.missing, listIn(h, "missing"));
      once(t.missing, stuff.s.missing);
      const auto load = numberIn(h, "load_n_m");
      if (!load) {
        takeAll(t.missing, listIn(h, "load_missing"));
        if (t.missing.empty()) t.missing.push_back("耐風梁に掛かる風の力（屋根ふき材・軒先の検定の「耐風梁」）");
        beams_.push_back(t.done());
        continue;
      }
      const double w = *load, middle = (from + to) / 2, reaction = w * length / 1000 / 2 / 1000;
      const auto windMost = [&](double a, double z) { return evenLoadMomentKnm(w, from, to, std::clamp(middle, std::max(a, from), std::min(z, to))); };
      const Force n = pick(b, keys, chord(b, true));
      const auto own = givenFor(in_, "buckling", keys);
      const double side = effectiveLength(own, length);
      double inertia = 1, qv = 0;
      std::vector<std::string> sagLacks, shearLacks;
      bool any = false, wet = false;
      for (const BeamSpanForces* s : run->spans) {
        if (s->toMm <= from + 1 || s->fromMm >= to - 1) continue;
        any = true;
        const json level = groupIn(detailOf(b.pieces, cut(s->fromMm, 0)), "level_time");
        if (level.empty()) {
          std::vector<std::string> lacks = s->missing;
          if (lacks.empty()) lacks.push_back("鉛直の荷重による曲げ（梁の欠き取り・仕口・たわみの検定の答え）");
          t.take("bending", "鉛直＋面外の風", placeWords(b, s->fromMm, s->toMm), std::nullopt, lacks, "支えの間の鉛直の荷重が出せません");
          for (const auto& m : lacks) once(shearLacks, m);
          continue;
        }
        wet = wet || level.value("wet", false);
        qv = std::max(qv, level.value("shear_kn", 0.0));
        takeAll(shearLacks, listIn(level, "missing"));
        const json* worst = nullptr;
        Together most;
        std::vector<std::string> lacks;
        const json places = listIn(level, "places");
        for (const auto& p : places) {
          const double a = p.at("from_mm"), z = p.at("to_mm");
          if (z < from || a > to) continue;
          const Together c = together(*s, stuff, level, p, windMost(a, z), n, side, effectiveLength(own, s->toMm - s->fromMm));
          for (const auto& m : c.missing) once(lacks, m);
          if (const auto v = numberIn(p, "weak_inertia")) inertia = std::min(inertia, *v);
          else once(sagLacks, "欠き取りの割合（loss）では、横の断面二次モーメントの残りが分かりません（寸法で入れます）");
          if (!worst || c.ratio.value_or(-1) > most.ratio.value_or(-1)) worst = &p, most = c;
        }
        if (worst) t.take("bending", "鉛直＋面外の風", (b.alongX ? "X " : "Y ") + num(s->fromMm, 0) + "〜" + num(s->toMm, 0) + "・" + stringIn(*worst, "where"), most.ratio, lacks, most.text);
      }
      if (!any) once(t.missing, "鉛直の支えの間が読めません");
      const double f = allowableFactor(true, false, wet);
      if (stuff.s.fs > 0) {
        const double area = b.widthMm * b.depthMm, tv = 1.5 * qv * 1000 / area, tw = 1.5 * reaction * 1000 / area, both = std::hypot(tv, tw), fs = f * stuff.s.fs;
        t.take("shear", "梁のせん断（鉛直と風の 2 方向）", "支え", both / fs, shearLacks,
               "鉛直 Qv＝" + num(qv, 3) + " kN で τ " + num(tv, 3) + "、風 Qw＝w·L/2＝" + num(reaction, 3) + " kN で τ " + num(tw, 3) + "、√(τv²＋τw²)＝" + num(both, 3) + " / fs " + num(fs, 3) + "＝" + num(both / fs, 3));
      } else if (stuff.s.missing.empty()) t.take("shear", "梁のせん断（鉛直と風の 2 方向）", "支え", std::nullopt, {"梁の材のせん断の基準強度 Fs"}, "");
      for (const auto& j : listIn(h, "splices")) {
        const double at = j, m = evenLoadMomentKnm(w, from, to, at);
        const auto cap = givenFor(in_, "splice", withAll(keys));
        std::vector<std::string> lacks;
        if (!cap) lacks.push_back("継手が耐風梁の横の支えの間の途中にあります。継手の横の曲げの短期耐力 kN·m と出典（splice）、または、横に留まる所（held）");
        t.take("splice", "継手の横の曲げ", (b.alongX ? "X " : "Y ") + num(at, 0), cap ? std::optional<double>(m / cap->value) : std::nullopt, lacks, "Mw＝" + num(m, 3) + " kN·m" + (cap ? " / " + num(cap->value, 3) + "（出典：" + cap->source + "）" : std::string()));
      }
      if (const auto cap = givenFor(in_, "end", withAll(keys)))
        t.take("end", "端の仕口の横の力", "支え", reaction / cap->value, {}, "w·L/2＝" + num(reaction, 3) + " kN / " + num(cap->value, 2) + "（出典：" + cap->source + "）");
      else t.row["notes"] = json::array({"横の支えに掛かる力は " + num(reaction, 2) + " kN（短期・暴風時）。端の仕口・金物がこの力を渡せるかは比べていません（end に耐力と出典を入れると比べます）"});
      sag(t, "beam", w, length, stuff.e, b.depthMm * std::pow(b.widthMm, 3) / 12 * inertia, "I＝せい×幅³/12" + (inertia < 1 ? "×" + num(inertia, 3) + "（いちばん欠けた所が全長に続くと見る）" : std::string()), "beam_e", sagLacks);
      beams_.push_back(t.done());
    }
  }

  void sag(Sheet& t, const char* who, double w, double length, double youngs, double inertia, const std::string& how, const char* eKey, std::vector<std::string> lacks) const {
    const auto limit = givenFor(in_, "sag", {who});
    if (youngs <= 0) once(lacks, std::string(std::string(who) == "beam" ? "梁" : "柱") + "の材のヤング係数（strength の " + eKey + "）");
    if (!limit) once(lacks, std::string(std::string(who) == "beam" ? "耐風梁" : "外周の柱") + "の横のたわみの限度（法令の本文に値が無いので、人が決めて根拠と入れます：sag の " + who + "）");
    if (youngs <= 0) {
      t.take("deflection", "横のたわみ", "中央", std::nullopt, lacks, "ヤング係数が無いので出せません");
      return;
    }
    const double d = evenLoadSagMm(w, length, youngs, inertia);
    t.row["deflection_mm"] = cut(d, 3);
    t.take("deflection", "横のたわみ", "中央", limit ? std::optional<double>(d / (length / limit->value)) : std::nullopt, lacks,
           "δ＝5wL⁴/(384EI)＝" + num(d, 2) + " mm＝長さの 1/" + (d > 0 ? num(length / d, 0) : std::string("∞")) + "（E " + num(youngs, 0) + "、I " + num(inertia, 0) + "。" + how + "）" +
               (limit ? "、限度 1/" + num(limit->value, 0) + "＝" + num(length / limit->value, 2) + " mm（出典：" + limit->source + "）" : std::string()));
  }

  // ---- 外周の柱
  void columns() {
    json timber = groupIn(groupIn(objectOf(d_.settings().projectOutline), "post_check"), "column_timber");  // as PostCheck.cpp reads it
    if (timber.empty()) timber = groupIn(objectOf(d_.settings().memberCheck), "column_timber");
    double fs = numberIn(timber, "fs").value_or(0), youngs = 0;
    if (const auto* row = timberStrengthRow(stringIn(timber, "row"))) {
      fs = row->fs, youngs = row->eLow;
      for (const auto& l : laminaSpecies())
        if (fs <= 0 && l.id == stringIn(timber, "lamina")) fs = std::min(l.fs, l.fsWidth);  // as columnTimberFrom: the way it bends is not known
      if (fs <= 0) fs = lvlShearStrength(*row, stringIn(timber, "shear_class")).value_or(0);  // lane structfig1
    }
    std::string fsText, eText;
    if (const auto g = givenFor(in_, "strength", {"column_fs"}); g && fs <= 0) fs = g->value, fsText = "（出典：" + g->source + "）";
    if (const auto g = givenFor(in_, "strength", {"column_e"}); g && youngs <= 0) youngs = g->value, eText = "（出典：" + g->source + "）";
    for (const auto& c : listIn(posts_, "columns")) {
      const json faces = listIn(c, "face");
      if (faces.empty()) continue;
      Sheet t;
      t.row = {{"id", c.at("id")}, {"ids", json::array({c.at("id")})}, {"key", c.at("key")}, {"kind", c.at("kind")}, {"name", c.at("name")}, {"storey", std::to_string(c.value("storey", 1)) + "階"}, {"place", c.at("place")}, {"section", c.at("section")},
               {"checks", json::array()}};
      std::string words;
      for (const auto& f : faces) {
        const std::string dir = stringIn(f, "wind");
        const bool alongX = dir == "X";
        const double length = f.value("length_mm", 0.0), wide = f.value("width_mm", 0.0), depth = c.value(alongX ? "width_x_mm" : "width_y_mm", 0.0), other = c.value(alongX ? "width_y_mm" : "width_x_mm", 0.0);
        words += (words.empty() ? "" : "。") + dir + " 方向の風：受ける幅 " + num(wide, 0) + " mm" + (stringIn(f, "from") == "wind_beams" ? "（両側の耐風梁の横の支えの間の半分ずつ）" : stringIn(f, "from") == "given" ? "（入力）" : "（隣の柱との間の半分ずつ）") + "、長さ " + num(length, 0) + " mm";
        std::vector<std::string> lacks;
        json bent;
        for (const auto& k : listIn(c, "cases"))
          if (stringIn(k, "case") == (alongX ? "face_wind_x" : "face_wind_y")) bent = k;
        const auto m = numberIn(f, "m_knm");
        const std::string where = dir + " 方向の風";
        if (bent.is_object()) {
          std::vector<std::string> theirs;
          takeAll(theirs, listIn(bent, "missing"));
          t.take("bending", "軸力＋面外の風の曲げ", where, numberIn(bent, "ratio"), theirs, "「柱の軸力・面外の風・めり込み」の検定から：" + stringIn(bent, "text"), true);
        }
        if (!m || length <= 0 || wide <= 0) {
          if (!m) lacks.push_back("速度圧 q（風圧力の計算）");
          else lacks.push_back("柱が風を受ける幅（柱の軸力と座屈の入力の wind_width_mm）");
          t.take("shear", "面外の風のせん断", where, std::nullopt, lacks, "");
          continue;
        }
        // an even load on a simple beam: M = w l² / 8
        const double w = *m * 8 / std::pow(length / 1000, 2) * 1000, q = 4 * *m / (length / 1000), area = depth * other * c.value("section_factor", 1.0), f2 = allowableFactor(true, false, c.value("wet", false));
        if (fs <= 0) t.take("shear", "面外の風のせん断", where, std::nullopt, {"柱の材のせん断の基準強度 Fs（strength の column_fs）"}, "Q＝w·l/2＝" + num(q, 3) + " kN");
        else
          t.take("shear", "面外の風のせん断", where, 1.5 * q * 1000 / area / (f2 * fs), {},
                 "Q＝w·l/2＝" + num(w, 1) + " N/m×" + num(length / 1000, 3) + "/2＝" + num(q, 3) + " kN、τ＝1.5Q/A " + num(area, 0) + "＝" + num(1.5 * q * 1000 / area, 3) + " / fs " + num(f2 * fs, 3) + fsText + "＝" + num(1.5 * q * 1000 / area / (f2 * fs), 3));
        sag(t, "column", w, length, youngs, other * std::pow(depth, 3) / 12 * c.value("section_factor", 1.0), "I＝幅×せい³/12" + (c.value("section_factor", 1.0) < 1 ? "×断面の残り " + num(c.value("section_factor", 1.0), 2) : std::string()) + eText, "column_e", {});
      }
      t.row["text"] = words;
      columns_.push_back(t.done());
    }
  }

  // ---- 横架材の軸力と曲げ
  void axial() {
    for (const Run& run : runs_) {
      const BeamSpanForces& b = *run.first;
      if (b.kind == "purlin" || b.kind == "ridge" || planeOf(b.topMm) < 1) continue;
      const auto keys = keysOf(d_, b.pieces);
      const Stuff stuff = stuffOf(b.kind);
      const auto own = givenFor(in_, "axial", keys);
      const auto length = givenFor(in_, "buckling", keys);
      Sheet t;
      t.row = {{"id", b.id}, {"ids", b.pieces}, {"key", keys.front()}, {"kind", b.kind}, {"name", b.name}, {"storey", b.storey}, {"place", placeWords(b, run.spans.front()->fromMm, run.spans.back()->toMm)}, {"section", num(b.widthMm, 0) + "×" + num(b.depthMm, 0)},
               {"timber", stuff.s.text}, {"checks", json::array()}};
      double most = 0;
      bool open = false;
      struct Worst {
        Together all;
        std::string where;
        std::vector<std::string> missing;
        double kn = 0;
        bool open = false;  // lane structfig1: the force itself waits for something (not only its check)
      };
      std::vector<std::pair<std::string, Worst>> causes;
      // structaudit2: what the chapters before come to, told beside the person's own (StructuralChain.cpp puts the two side by side)
      std::optional<double> worked;
      std::string workedFrom;
      if (own)
        for (const BeamSpanForces* s : run.spans)
          for (const bool wind : {false, true})
            for (const auto& [from, n] : {std::pair<const char*, Force>{"diaphragm", chord(*s, wind)}, {"wall_lines", line(*s, wind)}})
              if (n.missing.empty() && n.kn > worked.value_or(-1)) worked = n.kn, workedFrom = from;
      if (own)
        if (const Force n = prop(b); n.missing.empty() && n.kn > worked.value_or(0)) worked = n.kn, workedFrom = "eaves";
      for (const BeamSpanForces* s : run.spans) {
        std::vector<Force> forces;
        if (own) forces = {Force{"入力の軸力", "入力。出典：" + own->source, own->value, {}}};
        else forces = {chord(*s, false), chord(*s, true), line(*s, false), line(*s, true), prop(*s)};
        const json level = groupIn(detailOf(b.pieces, cut(s->fromMm, 0)), "level_time");
        for (const Force& n : forces) {
          if (n.kn <= kNothing && n.missing.empty() && !(own && worked.value_or(0) > kNothing)) continue;  // (a 0 typed over a force is told)
          open = open || !n.missing.empty();
          most = std::max(most, n.kn);
          auto at = std::find_if(causes.begin(), causes.end(), [&](const auto& c) { return c.first == n.label; });
          if (at == causes.end()) causes.push_back({n.label, {}}), at = causes.end() - 1;
          Worst& w = at->second;
          w.kn = std::max(w.kn, n.kn), w.open = w.open || !n.missing.empty();
          for (const auto& m : n.missing) once(w.missing, m);
          if (level.empty()) {
            for (const auto& m : s->missing) once(w.missing, m);
            if (s->missing.empty()) once(w.missing, "鉛直の荷重による曲げ（梁の欠き取り・仕口・たわみの検定の答え）");
            continue;
          }
          if (!n.missing.empty()) continue;  // no force: no ratio to tell
          const double l = effectiveLength(length, s->toMm - s->fromMm);
          for (const auto& p : listIn(level, "places")) {
            const Together c = together(*s, stuff, level, p, 0, n, l, l);
            for (const auto& m : c.missing) once(w.missing, m);
            if (c.ratio.value_or(-1) > w.all.ratio.value_or(-1)) w.all = c, w.where = (b.alongX ? "X " : "Y ") + num(s->fromMm, 0) + "〜" + num(s->toMm, 0) + "・" + stringIn(p, "where");
          }
        }
      }
      if (causes.empty()) {
        ++without_;
        continue;
      }
      for (const auto& [label, w] : causes) t.take("axial", "軸力＋鉛直の曲げ（" + label + "）", w.where.empty() ? "全長" : w.where, w.all.ratio, w.missing, w.all.text);
      t.row["forces"] = json::array();  // lane structfig1: each cause's own force, for the 応力図
      for (const auto& [label, w] : causes) t.row["forces"].push_back({{"label", label}, {"n_kn", w.open && w.kn <= 0 ? json(nullptr) : json(cut(w.kn, 3))}, {"open", w.open}});
      t.row["n_kn"] = open && most <= 0 ? json(nullptr) : json(cut(most, 3));
      if (own) {
        t.row["n_given_kn"] = cut(own->value, 3), t.row["n_worked_kn"] = worked ? json(cut(*worked, 3)) : json(nullptr);
        if (worked) t.row["n_worked_from"] = workedFrom;
      }
      t.row["text"] = "座屈の長さは" + std::string(length ? "入力の " + num(length->value, 0) + " mm（出典：" + length->source + "）" : "支えの間の長さ（横も縦も、途中の留めを数えない＝小さく見ない側）");
      axial_.push_back(t.done());
    }
  }

  std::string done() {
    json out = {{"beams", beams_}, {"columns", columns_}, {"axial", axial_}, {"input", in_}, {"without_axial", without_}, {"notice", "参考値です（構造計算書ではありません。適合の判定ではありません）。入力が足りない所は「未評価」のままです"}};
    json report = {{"text", "吹抜け・階段に面する耐風梁の、鉛直の荷重と面外の風による 2 方向の曲げ・せん断・たわみ、外周の柱の面外の風によるせん断・たわみ、水平構面・耐力壁の通り・耐風梁の横の支えから横架材に入る軸力と曲げの組合せを確かめる（令第82条第二号・第三号、令第89条）。"},
                   {"tables", json::array()}, {"ratios", json::array()}, {"notes", json::array()}};
    bool over = false, open = !missing_.empty();
    int rows = 0;
    static const std::map<std::string, std::string> words = {{"within", "以内"}, {"over", "超える"}, {"not_evaluated", "未評価"}};
    for (const auto& [key, title, part] : {std::array<const char*, 3>{"beams", "耐風梁（鉛直の荷重と面外の風）", "耐風梁"}, {"columns", "外周の柱（面外の風）", "外周の柱"}, {"axial", "横架材の軸力と曲げ", "横架材"}}) {
      json table = {{"title", title}, {"headers", {"部材", "所", "見た事", "検定比", "状態", "計算"}}, {"rows", json::array()}, {"notes", json::array()}};
      std::map<std::string, int> count;
      for (const auto& r : out.at(key)) {
        ++rows;
        const std::string status = r.at("status");
        ++count[status];
        over = over || status == "over", open = open || status == "not_evaluated";
        // (a column's name is in its place already: 「1 階 柱（X …）」)
        const std::string name = std::string(key) == "columns" ? stringIn(r, "section") : stringIn(r, "storey") + " " + stringIn(r, "name") + " " + stringIn(r, "section"), place = stringIn(r, "place");
        table["rows"].push_back({name, place, "条件", "", words.at(status), stringIn(r, "text")});
        const bool none = r.at("checks").empty();
        if (none) {
          std::vector<std::string> lacks;
          takeAll(lacks, r.at("missing"));
          table["rows"].back()[5] = stringIn(r, "text") + "。足りない物：" + joined(lacks);
          report["ratios"].push_back({{"part", part}, {"place", name + " " + place}, {"what", "検定"}, {"load", "短期"}, {"ratio", nullptr}, {"status", "not_evaluated"}});
        }
        for (const auto& c : r.at("checks")) {
          table["rows"].push_back({"", stringIn(c, "where"), stringIn(c, "label"), c.at("ratio").is_number() ? json(num(c.at("ratio"), 2)) : json("―"), words.at(stringIn(c, "status")), stringIn(c, "text")});
          // (the columns' bending is counted where it is worked out)
          if (!c.value("reference", false))
            report["ratios"].push_back({{"part", part}, {"place", name + " " + place + "・" + stringIn(c, "where")}, {"what", c.at("label")}, {"load", "短期"}, {"ratio", c.at("ratio")}, {"status", c.at("status")}});
        }
        for (const auto& n : listIn(r, "notes")) table["notes"].push_back(place + "：" + n.get<std::string>());
        takeAll(missing_, r.at("missing"));
      }
      out["counts"][key] = {{"within", count["within"]}, {"over", count["over"]}, {"not_evaluated", count["not_evaluated"]}};
      if (!table["rows"].empty()) report["tables"].push_back(table);
    }
    if (without_) report["notes"].push_back("水平構面の縁でも、耐力壁の通りでも、耐風梁の横の支えでもなく、軸力が出ない横架材 " + std::to_string(without_) + " 本は、軸力の表に出していません");
    out["missing"] = missing_, out["missing_of"] = groupIn(wind_, "missing_of");
    out["status"] = over ? "over" : open || rows == 0 ? "not_evaluated" : "within";
    if (rows == 0 && missing_.empty()) out["status"] = "none";
    out["report"] = report;
    out["assumptions"] = {
        "耐風梁は、屋根ふき材・軒先の検定と同じ梁・同じ風の力です：外周で内側に床の無い所に面する梁、w＝q×割増し×Cf（閉鎖型 1.0、開放型は「風圧力」で選んだ型の値）×上下の階の高さの半分ずつ。梁の入り切り・割増しは、そちらの入力を使います（同じ値を 2 度は聞きません）",
        "横の支えの間：直交する梁（高さが重なる物）・通し柱・内側に床が付く所・人が入れた所の間を、両端を支えた単純梁と見ます。途中の管柱は、上下で切れて横に留まらないので支えと見ません。間柱・壁の面材・火打の助けは入れていません。直交する梁は、受けた力を軸力として見ます（下の「軸力その 3」）。その先の釘・仕口は見ていません",
        "2 方向の曲げ：Mv/(Zx·fb)＋Mw/(Zy·fb)（＋軸力の比）。鉛直の曲げと風の曲げは、欠き取りの場所ごとに、その範囲の大きい方どうしを足します（同じ点でなくても足す＝大きめ）。Zy は残った断面をそのまま横に倒した断面係数です",
        "梁に載る耐力壁の曲げは、どの向きの水平力でも同時に働くと見て足します（大きめ）。多雪区域の暴風時・地震時は 0.35S を足します",
        "せん断は、欠き取りの無い断面で、鉛直と風の τ を 2 乗して足した平方根で見ます。鉛直のせん断は「柱と梁の検定」と同じ、支えの左右それぞれの大きい方です。端の「仕口が受ける力」は「梁の欠き取り・仕口・たわみ」の表です",
        "通し柱が耐風梁を横に支える時、柱が受ける幅は両側の横の支えの間の半分ずつと見て、「柱の軸力・面外の風・めり込み」と「柱・梁の断面」にも同じ幅を渡します。長さの全部に均しく載ると見るので、梁が柱の中ほどに付く時の点の力と同じ曲げです（中央から外れる時は大きめ）",
        "横架材の軸力その 1（水平構面の縁）：床・屋根を梁と見た曲げを、その所の奥行で割った |M|/h。水平構面の検定の継手・仕口の引張力と同じ計算です。縁から離れた梁と、吹抜けの縁の梁には入れていません（吹抜けの角に寄る力は見ていません）",
        "横架材の軸力その 2（耐力壁の通り）：下の階の壁が受ける力と上の階の壁から来る力の差が、通りの横架材の端から端まで均しく床から入り、壁の長さに均しく下へ抜けると見ます。通りの力は、壁の短期許容せん断耐力の比で壁に分けます。途中の継手・仕口が引張力を渡せる事が前提です（水平構面の検定で比べます）",
        "軸力は、押す向きで引張りにも圧縮にもなるので、N/(A·ft) と N/(A·fk) の大きい方を鉛直の曲げの比に足します。X 方向と Y 方向の水平力は同時には足しません。地震時・暴風時の力は、鉛直構面・水平構面の答えのままです",
        "横架材の軸力その 3（耐風梁の横の支え）：耐風梁の横の支えの間の両端の力（w·l/2）を、そこで直交する梁の軸力にします。梁の片側にでも床が付いていれば、そこで床へ渡ると見て、軸力は梁の全長で減らしません（大きめ）。向かい合う 2 本の耐風梁を支える時は両方を足し、同じ向きの風で耐力壁の通りから入る軸力も足します。床に渡す釘・仕口は見ていません",
        "軒桁が横から受ける風（片流れの高い側や妻で、桁の上に高い壁が立つ所）は見ていません。母屋・棟木の軸力、小屋筋かい、筋かいの上端が梁を押し上げる力、床・屋根が斜めの時の力の向きは見ていません"};
    out["basis"] = {"力の組合せ：建築基準法施行令 第82条第二号の表。許容応力度：同 第89条（短期 2F/3、常時湿潤 0.7 倍）。風圧力：同 第87条・平成12年建設省告示第1454号（e-Gov https://laws.e-gov.go.jp/law/325CO0000000338 、2026-12-24 に確認）",
                    "基準強度 Fb・Ft・Fc・Fs：平成12年建設省告示第1452号（https://www.mlit.go.jp/notice/noticedata/pdf/201703/00006531.pdf 、2026-12-24 に確認）。圧縮材の座屈の低減：平成13年国土交通省告示第1024号（「柱・梁の断面」の検定と同じ）",
                    std::string("2 方向の曲げの比を足す式と、軸力と曲げの比を足す式は、法令の本文に無い物で、応力度を許容応力度に対する割合で足します（軸力と曲げは公の計算例 7.4 と同じ形：") + kSchoolCalc1 + "）。横のたわみの限度は人の入力です。曲げ・たわみ・軸力の式は材料力学です"};
    return out.dump();
  }

  const Document& d_;
  const WindBeamSources& sources_;
  json in_;
  std::vector<BeamSpanForces> forces_;
  std::vector<Run> runs_;
  json wind_, details_, posts_, floors_, walls_;
  std::vector<double> levels_;
  json beams_ = json::array(), columns_ = json::array(), axial_ = json::array();
  std::vector<std::string> missing_;
  int without_ = 0;
};
}  // namespace

std::string windBeamChecks(const Document& document, const WindBeamSources& sources) { return WindBeams(document, sources).report(); }

}  // namespace sbr::doc
