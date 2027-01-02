// Lane link1 (docs/lanes/structurecalc.md): see StructuralChain.h.
#include "sbr/Probe.h"
#include "sbr/doc/StructuralChain.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <tuple>
#include <utility>

#include <nlohmann/json.hpp>

#include "sbr/ConstructionWall.h"
#include "sbr/doc/BeamDetailCheck.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/EaveCheck.h"
#include "sbr/doc/FloorDiaphragm.h"
#include "sbr/doc/FoundationBeam.h"
#include "sbr/doc/FoundationPressure.h"
#include "sbr/doc/GroundStress.h"
#include "sbr/doc/JointCheck.h"
#include "sbr/doc/MemberCheck.h"
#include "sbr/doc/PostCheck.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SeismicLoad.h"
#include "sbr/doc/SillCheck.h"
#include "sbr/doc/StructuralReport.h"
#include "sbr/doc/StructuralRoute.h"
#include "sbr/doc/WallLineCheck.h"
#include "sbr/doc/WindBeamCheck.h"
#include "sbr/doc/WindLoad.h"

namespace sbr::doc {
namespace {
using nlohmann::json;

const std::string kBefore = "前の章";  // every source the chain hands over begins with it
constexpr double kSameLineMm = 50.0;

std::optional<double> numberIn(const json& j, const char* key) {
  if (!j.is_object() || !j.contains(key) || !j.at(key).is_number()) return std::nullopt;
  return j.at(key).get<double>();
}
std::string wordsIn(const json& j, const char* key) {
  return j.is_object() && j.contains(key) && j.at(key).is_string() ? j.at(key).get<std::string>() : std::string();
}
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
bool flagIn(const json& j, const char* key) { return j.is_object() && j.contains(key) && j.at(key).is_boolean() && j.at(key).get<bool>(); }
json parsedObject(const std::string& text) {
  json j = json::parse(text, nullptr, false);
  return j.is_object() ? j : json::object();
}
bool begins(const std::string& s, const std::string& head) { return s.rfind(head, 0) == 0; }

struct Chapter {
  const char* id;
  const char* title;
};
const std::vector<Chapter>& chapters() {
  static const std::vector<Chapter> all = {{"route", "構造計算の要否"},      {"seismic", "重さと地震力"},        {"wind", "風圧力"},
                                           {"wall_lines", "鉛直構面と偏心"}, {"diaphragm", "水平構面"},          {"joints", "柱頭・柱脚と筋かい端部"},
                                           {"sill", "土台とアンカー"},       {"posts", "柱の軸力と座屈"},        {"members", "柱・梁の断面"}, {"beam_details", "梁の欠き取り・仕口・たわみ"}, {"wind_beams", "耐風梁・外周の柱・梁の軸力"},
                                           {"eaves", "屋根ふき材と軒先"},    {"ground", "地盤と材料の許容応力度"}, {"pressure", "接地圧と転倒"},
                                           {"foundation_beams", "基礎梁と底盤"}};
  return all;
}

// A missing thing in short, for a reason: its first sentence, what is in brackets left out (the chapter itself has it in full); one that is
// itself about a chapter before it: only which one.
std::string headOf(const std::string& text) {
  const std::string open = "（", shut = "）";
  std::string out;
  int depth = 0;
  for (std::size_t i = 0; i < text.size();) {
    const auto is = [&](const std::string& mark) { return text.compare(i, mark.size(), mark) == 0; };
    if (is(open)) {
      ++depth, i += open.size();
      if (begins(text, kBefore)) break;
    } else if (is(shut)) --depth, i += shut.size();
    else if (depth <= 0 && is("。")) break;
    else {
      if (depth <= 0) out += text[i];
      ++i;
    }
  }
  return out;
}
std::vector<std::string> missingOf(const json& j) {
  std::vector<std::string> out;
  const auto take = [&](const json& list) {
    for (const auto& m : list) {
      const std::string s = m.is_string() ? m.get<std::string>() : wordsIn(m, "text");
      if (!s.empty() && std::find(out.begin(), out.end(), s) == out.end()) out.push_back(s);
    }
  };
  take(listIn(j, "missing"));
  if (out.empty())  // the chapters that tell it row by row
    for (const auto& m : missingWithin(j.dump())) take(json::array({m}));
  return out;
}

// {over, the greatest ratio anywhere in it}: which of two answers of one chapter is the worse.
std::pair<bool, double> severityOf(const json& j) {
  std::pair<bool, double> out{j.is_object() && wordsIn(j, "status") == "over", 0.0};
  const std::function<void(const json&)> look = [&](const json& v) {
    if (v.is_object())
      if (const auto r = numberIn(v, "ratio")) out.second = std::max(out.second, *r);
    if (v.is_structured())
      for (const auto& x : v) look(x);
  };
  look(j);
  return out;
}

struct Link {
  std::string from, what;
  int given = 0, worked = 0, none = 0;
  // Lane structfig1: `whose`: the objects that go without when nobody gave it (empty: everyone may). One that is not known is one member's, not
  // the whole house's.
  std::vector<std::string> without{};
  bool everyone = false;
  void count(bool theirs, bool chain, const std::vector<std::string>& whose = {}) {
    ++(theirs ? given : chain ? worked : none);
    if (theirs || chain) return;
    everyone = everyone || whose.empty();
    for (const auto& id : whose)
      if (std::find(without.begin(), without.end(), id) == without.end()) without.push_back(id);
  }
};

// Audit structaudit2: a value the person typed in a chapter where a chapter before has worked the same one out. Theirs still goes first; one
// that parts from it on the unsafe side (Smaller: a force typed smaller; Greater: what holds a column down typed greater; Either) is kept, the
// worst place of each kind, in the answer's "differs", and stands in the 照合 (StructuralAgreement.cpp): two values, not one house.
enum class Unsafe { Smaller, Greater, Either };
struct Differs {
  struct One {
    std::string from, what, unit, place;
    double before = 0, theirs = 0, gap = 0;
    int count = 0;
  };
  std::vector<One> all;
  // `least`: under this the two are the same (a person writes them rounded; 1 % too).
  void look(const std::string& from, const std::string& what, const std::string& unit, const std::string& place, std::optional<double> before, std::optional<double> theirs, Unsafe side,
            double least = 0.05) {
    if (!before || !theirs) return;
    const double off = side == Unsafe::Smaller ? *before - *theirs : side == Unsafe::Greater ? *theirs - *before : std::abs(*theirs - *before);
    if (!(off > std::max(least, 0.01 * std::abs(*before)))) return;
    auto it = std::find_if(all.begin(), all.end(), [&](const One& o) { return o.from == from && o.what == what; });
    if (it == all.end()) it = all.insert(all.end(), One{from, what, unit, place, *before, *theirs, off, 0});
    ++it->count;
    if (off > it->gap) it->place = place, it->before = *before, it->theirs = *theirs, it->gap = off;
  }
};

std::vector<std::string> keysFor(const std::string& id, const std::string& key, const std::string& kind, int storey) {
  const std::string at = "@" + std::to_string(storey);
  std::vector<std::string> out;
  for (const auto& name : {key, id})
    if (!name.empty()) out.push_back("member:" + name + at), out.push_back("member:" + name);
  out.push_back("role:" + kind + at), out.push_back("role:" + kind);
  return out;
}
bool hasGiven(const json& map, const std::vector<std::string>& keys, const char* what) {
  return std::any_of(keys.begin(), keys.end(), [&](const auto& k) { return map.contains(k) && map.at(k).is_object() && map.at(k).contains(what); });
}
// The person's own value of `what` for a member: the nearest key that has it (as the chapters read it).
json givenAt(const json& map, const std::vector<std::string>& keys, const char* what) {
  for (const auto& k : keys)
    if (map.contains(k) && map.at(k).is_object() && map.at(k).contains(what)) return map.at(k).at(what);
  return json();
}
std::optional<double> numberOf(const json& v) { return v.is_number() ? std::optional<double>(v.get<double>()) : std::nullopt; }
// "member:<name>@<storey>" -> the name
std::string nameOfKey(const std::string& key) {
  const std::string head = "member:";
  const std::string s = begins(key, head) ? key.substr(head.size()) : key;
  return s.substr(0, s.rfind('@'));
}
// The objects of the model a row is about.
std::vector<std::string> whoseIs(const json& row) {
  std::vector<std::string> out;
  for (const auto& id : listIn(row, "ids"))
    if (id.is_string()) out.push_back(id.get<std::string>());
  if (const std::string id = wordsIn(row, "id"); out.empty() && !id.empty()) out.push_back(id);
  return out;
}
}  // namespace

struct StructuralChain::Impl {
  const Document& d;
  std::map<std::string, std::string> texts;
  std::map<std::string, json> kept;
  std::map<std::string, std::string> whys;
  json outline;

  explicit Impl(const Document& document) : d(document), outline(parsedObject(document.settings().projectOutline)) {}

  static std::string title(const std::string& id) {
    for (const auto& c : chapters())
      if (id == c.id) return c.title;
    return id == "posts_alone" ? title("posts") : id == "ground_alone" ? title("ground") : id == "wind_spans" ? title("wind_beams") : id;
  }
  static std::string source(const std::string& id, const std::string& more = {}) { return kBefore + "「" + title(id) + "」の計算" + (more.empty() ? "" : "（" + more + "）"); }

  const std::string& text(const std::string& id) {
    if (const auto it = texts.find(id); it != texts.end()) return it->second;
    std::string made;
    const probe::Scope timed(id.c_str());  // lane structview1 (SBR_PROBE): each chapter, the ones it asks for inside it
    try {
      made = work(id);
    } catch (const std::exception& e) {
      made = json{{"status", "not_evaluated"}, {"missing", json::array({title(id) + "：計算が止まりました（" + e.what() + "）"})}, {"links", json::array()}}.dump();
    } catch (...) {  // (an exception of OCCT is not always a std::exception)
      made = json{{"status", "not_evaluated"}, {"missing", json::array({title(id) + "：計算が止まりました"})}, {"links", json::array()}}.dump();
    }
    return texts[id] = made;
  }
  const json& of(const std::string& id) {
    if (const auto it = kept.find(id); it != kept.end()) return it->second;
    return kept[id] = parsedObject(text(id));
  }
  const std::string& why(const std::string& id) {
    if (const auto it = whys.find(id); it != whys.end()) return it->second;
    const auto missing = missingOf(of(id));
    std::string list;
    for (std::size_t i = 0; i < missing.size() && i < 2; ++i) list += (i ? "、" : "") + headOf(missing[i]);
    if (missing.size() > 2) list += "、ほか " + std::to_string(missing.size() - 2) + " 件";
    return whys[id] = list.empty() ? std::string() : kBefore + "「" + title(id) + "」が未評価（足りない物：" + list + "）";
  }
  // What the chapter took, beside its answer; what nobody gave: a line in its missing, unless the answer says so already.
  std::string joined(const std::string& answer, const std::vector<Link>& links, const Differs& differs = {}) {
    json j = json::parse(answer);
    for (const auto& o : differs.all)
      j["differs"].push_back({{"from", o.from == "posts_alone" ? "posts" : o.from}, {"what", o.what}, {"unit", o.unit}, {"place", o.place}, {"before", o.before}, {"theirs", o.theirs}, {"count", o.count}});
    j["links"] = json::array();
    json lines = json::array(), of = groupIn(j, "missing_of");  // lane structfig1: a missing text -> whose it is (none there: everyone's)
    for (const Link& l : links) {
      if (l.given + l.worked + l.none == 0) continue;
      const std::string reason = l.none ? why(l.from) : std::string();
      j["links"].push_back({{"from", l.from == "posts_alone" ? "posts" : l.from == "ground_alone" ? "ground" : l.from}, {"from_title", title(l.from)}, {"what", l.what}, {"given", l.given}, {"worked", l.worked}, {"none", l.none}, {"why", reason}});
      if (l.none == 0) continue;
      bool told = false;
      for (const auto& m : missingOf(j)) told = told || (!reason.empty() && m.find(reason) != std::string::npos);
      if (!told && !l.everyone && !l.without.empty()) of[reason.empty() ? l.what + "（" + title(l.from) + "の計算に、対応する値がありません）" : reason + "ので、" + l.what + "がありません"] = l.without;
      if (!told) lines.push_back(reason.empty() ? l.what + "（" + title(l.from) + "の計算に、対応する値がありません）" : reason + "ので、" + l.what + "がありません");
    }
    if (!of.empty()) j["missing_of"] = of;
    if (!lines.empty()) {
      json all = lines;
      for (const auto& m : listIn(j, "missing")) all.push_back(m);
      j["missing"] = all;
    }
    // (a chapter that tells it only row by row: the reason stands at the top too)
    if (!j.contains("missing") && std::any_of(links.begin(), links.end(), [](const Link& l) { return l.none > 0; })) j["missing"] = missingOf(j);
    return j.dump();
  }
  json settingOf(const char* key) const { return groupIn(outline, key); }

  // ---- the wall calculation's storeys, bottom to top
  struct Floor {
    std::string id, name;
  };
  std::vector<Floor> floors() {
    std::vector<Floor> out;
    for (const auto& s : listIn(of("wall_lines"), "storeys")) out.push_back({wordsIn(s, "floor"), wordsIn(s, "name")});
    return out;
  }

  // ---- 鉛直構面: the forces and the 重心
  std::string walls() {
    std::vector<StoreyForce> given;
    std::vector<Link> links = {{"seismic", "地震層せん断力"}, {"wind", "壁が受ける風圧力"}, {"posts_alone", "重心を出す柱の軸力"}};
    json floorList = json::array();
    try {
      floorList = json::parse(construction::normalizeWallInputs(d.settings().wallCalculation)).value("floors", json::array());
    } catch (const std::exception&) {  // the chapter says itself that there is no wall calculation
    }
    const json own = groupIn(parsedObject(d.settings().wallLineInputs), "storeys");
    const json earthquake = listIn(of("seismic"), "storeys"), wind = of("wind"), posts = of("posts_alone");
    // "rows" are of one way of the wind (the greater at the lowest storey); an upper storey may have the greater from the other: both ways.
    json windRows = listIn(wind, "rows");
    const json windStoreys = listIn(wind, "storeys");
    for (const auto& side : listIn(wind, "sides"))
      for (const auto& r : listIn(side, "storeys")) windRows.push_back(r);
    const bool sameCount = earthquake.size() == floorList.size(), sameWind = windStoreys.size() == floorList.size();
    for (std::size_t i = 0; i < floorList.size(); ++i) {
      StoreyForce f;
      f.floor = wordsIn(floorList[i], "id");
      f.source = kBefore + "「" + title("seismic") + "」「" + title("wind") + "」の計算";
      // the storey of the model that is this one: by its level's name, else by its place when the two have as many
      for (std::size_t s = 0; s < earthquake.size() && !f.qeKn; ++s)
        if (levelNameOfFloor(wordsIn(earthquake[s], "name"), f.floor)) f.qeKn = numberIn(earthquake[s], "qi_kn");
      if (!f.qeKn && sameCount) f.qeKn = numberIn(earthquake[i], "qi_kn");
      std::string windFloor;
      for (const auto& s : windStoreys)
        if (levelNameOfFloor(wordsIn(s, "floor"), f.floor) || wordsIn(s, "floor") == f.floor) windFloor = wordsIn(s, "floor");
      if (windFloor.empty() && sameWind) {
        std::vector<std::pair<double, std::string>> order;
        for (const auto& s : windStoreys) order.emplace_back(numberIn(s, "fl").value_or(0), wordsIn(s, "floor"));
        std::sort(order.begin(), order.end());
        windFloor = order[i].second;
      }
      if (!windFloor.empty())
        for (const auto& r : windRows) {
          if (wordsIn(r, "floor") != windFloor) continue;
          const auto q = numberIn(r, "shear_kn");
          if (!q) continue;
          auto& to = wordsIn(r, "direction") == "X" ? f.qwxKn : f.qwyKn;
          to = std::max(to.value_or(0), *q);
        }
      f.qeWhy = why("seismic"), f.qwWhy = why("wind"), f.weightsWhy = why("posts_alone");
      bool whole = true;
      for (const auto& c : listIn(posts, "columns")) {
        if (numberIn(c, "storey").value_or(0) != static_cast<double>(i + 1)) continue;
        const json axial = groupIn(c, "axial"), at = listIn(c, "at");
        const auto n = numberIn(axial, "gp_kn");
        if (!n || at.size() != 2 || !listIn(axial, "missing").empty()) {
          whole = false;
          continue;
        }
        f.weights.push_back({at[0].get<double>(), at[1].get<double>(), *n});
      }
      if (!whole) f.weights.clear();
      f.weightsSource = source("posts", "固定荷重＋積載荷重");
      const json mine = groupIn(own, f.floor.c_str());
      const auto theirs = [&](const char* key) { return mine.contains(key) && !mine.at(key).is_null(); };
      links[0].count(theirs("qe_kn"), f.qeKn.has_value());
      links[1].count(theirs("qwx_kn"), f.qwxKn.has_value()), links[1].count(theirs("qwy_kn"), f.qwyKn.has_value());
      links[2].count(theirs("center"), !f.weights.empty());
      given.push_back(std::move(f));
    }
    // The wall calculation must have the model's storeys, lowest first: a storey it leaves out is a storey nobody has checked.
    std::vector<std::string> odd;
    if (!floorList.empty() && earthquake.size() > floorList.size())
      odd.push_back("壁量計算の階（" + std::to_string(floorList.size()) + " つ）が、モデルの地上の階（" + std::to_string(earthquake.size()) + " つ）より少ないので、残りの階の耐力壁を見ていません");
    for (std::size_t i = 0; i < floorList.size() && sameCount; ++i)
      for (std::size_t s = 0; s < earthquake.size(); ++s)
        if (s != i && levelNameOfFloor(wordsIn(earthquake[s], "name"), wordsIn(floorList[i], "id")))
          odd.push_back("壁量計算の階の並び（下の階から順に）：「" + wordsIn(floorList[i], "id") + "」が " + std::to_string(i + 1) + " 番目にあります");
    std::string text = wallLineChecks(d, given);
    Differs differs;
    const json checked = listIn(parsedObject(text), "storeys");
    for (std::size_t i = 0; i < given.size() && i < checked.size(); ++i) {
      const json center = groupIn(groupIn(own, given[i].floor.c_str()), "center");
      if (given[i].weights.empty() || !(center.contains("x_mm") || center.contains("columns"))) continue;  // (the plan's middle is a choice, not a value)
      double sum = 0, x = 0, y = 0;
      for (const auto& w : given[i].weights) sum += w.kn, x += w.kn * w.xMm, y += w.kn * w.yMm;
      if (sum <= 0) continue;
      const std::string name = wordsIn(checked[i], "name");
      differs.look("posts_alone", "重心の位置 X", "m", name, x / sum / 1000, numberIn(groupIn(checked[i], "center"), "x_m"), Unsafe::Either, 0.1);
      differs.look("posts_alone", "重心の位置 Y", "m", name, y / sum / 1000, numberIn(groupIn(checked[i], "center"), "y_m"), Unsafe::Either, 0.1);
    }
    if (!odd.empty()) {
      json j = json::parse(text);
      json all = odd;
      for (const auto& m : listIn(j, "missing")) all.push_back(m);
      j["missing"] = all;
      if (wordsIn(j, "status") == "within") j["status"] = "not_evaluated";
      text = j.dump();
    }
    return joined(text, links, differs);
  }
  // The wall calculation's storeys whose walls are not said to be all in (walls_complete): what a wall takes, or the sum of a line, is not sure there.
  std::set<std::string> openFloors() {
    std::set<std::string> out;
    try {
      const json calc = json::parse(construction::normalizeWallInputs(d.settings().wallCalculation));
      for (const auto& f : listIn(calc, "floors"))
        if (!flagIn(f, "walls_complete")) out.insert(wordsIn(f, "id"));
    } catch (const std::exception&) {
    }
    return out;
  }

  // ---- 水平構面: each wall line's share of the storey's force
  std::string plane() {
    // Pushed to + and to −, the lines share the force otherwise where a 筋かい leans one way only: each push by itself (each line's worse
    // of the two together would be no push at all), and the worse answer of the two.
    const auto planeOf = [&](std::size_t push, bool& differs) {
      std::vector<DiaphragmLineForce> given;
      for (const auto& s : listIn(of("wall_lines"), "storeys"))
        for (const auto& dir : listIn(s, "directions"))
          for (const auto& l : listIn(dir, "lines")) {
            DiaphragmLineForce f;
            f.storey = wordsIn(s, "floor"), f.direction = wordsIn(dir, "direction"), f.atMm = numberIn(l, "at_mm").value_or(0);
            f.kKn = numberIn(l, "qe_kn"), f.wKn = numberIn(l, "qw_kn"), f.source = source("wall_lines", "通りごとの負担の力");
            for (const auto& [key, to] : {std::pair<const char*, std::optional<double>*>{"qe_by_push_kn", &f.kKn}, {"qw_by_push_kn", &f.wKn}}) {
              const json both = listIn(l, key);
              if (both.size() != 2 || !both[0].is_number() || !both[1].is_number()) continue;
              *to = both[push].get<double>();
              differs = differs || std::abs(both[0].get<double>() - both[1].get<double>()) > 1e-9;
            }
            given.push_back(std::move(f));
          }
      return floorDiaphragmReport(d, given);
    };
    bool differs = false;
    std::string text = planeOf(0, differs);
    if (differs) {
      const std::string other = planeOf(1, differs);
      if (severityOf(json::parse(other)) > severityOf(json::parse(text))) text = other;
    }
    Link link{"wall_lines", "耐力壁線の負担の力"};
    for (const auto& s : listIn(parsedObject(text), "storeys"))
      for (const auto& dir : listIn(s, "directions"))
        for (const auto& l : listIn(dir, "lines"))
          for (const char* side : {"lower", "upper"}) {
            const json force = groupIn(l, side);
            if (force.empty()) continue;
            const bool chain = begins(wordsIn(force, "source"), kBefore);
            for (const char* load : {"k_kn", "w_kn"}) link.count(numberIn(force, load) && !chain, numberIn(force, load) && chain);
          }
    Differs parted;
    const json planes = listIn(parsedObject(text), "storeys"), from = listIn(of("wall_lines"), "storeys");
    for (std::size_t i = 0; planes.size() == from.size() && i < from.size(); ++i)
      for (const auto& dir : listIn(planes[i], "directions"))
        for (const auto& l : listIn(dir, "lines"))
          for (const auto& before : listIn(from[i], "directions")) {
            if (wordsIn(before, "direction") != wordsIn(dir, "direction")) continue;
            for (const auto& b : listIn(before, "lines")) {
              if (std::abs(numberIn(b, "at_mm").value_or(1e12) - numberIn(l, "at_mm").value_or(-1e12)) > kSameLineMm) continue;
              const std::string place = wordsIn(from[i], "name") + " " + wordsIn(dir, "direction") + " 方向 " + wordsIn(b, "name") + " 通り";
              for (const auto& [load, one, both, what] : {std::tuple<const char*, const char*, const char*, const char*>{"k_kn", "qe_kn", "qe_by_push_kn", "壁線の負担の力（地震時）"}, {"w_kn", "qw_kn", "qw_by_push_kn", "壁線の負担の力（暴風時）"}}) {
                std::optional<double> force = numberIn(b, one);  // of the two pushes the lesser: the answer may be of either
                for (const auto& p : listIn(b, both))
                  if (p.is_number()) force = std::min(force.value_or(p.get<double>()), p.get<double>());
                parted.look("wall_lines", what, "kN", place, force, numberIn(groupIn(l, "lower"), load), Unsafe::Smaller);
              }
            }
          }
    return joined(text, {link}, parted);
  }

  // Lane structfig1: what the vertical loads alone (long term, snow) lift a column of 「柱の軸力と座屈」 by: no wall is in it.
  static std::vector<VerticalPull> liftsOf(const json& column) {
    std::vector<VerticalPull> lifts;
    for (const auto& k : listIn(column, "cases")) {
      const std::string id = wordsIn(k, "case");
      const auto kn = numberIn(k, "lift_kn");
      if (kn && (id == "long_always" || id == "long_snow" || id == "short_snow")) lifts.push_back({id, wordsIn(k, "label"), *kn, id == "short_snow", id != "long_always"});
    }
    return lifts;
  }

  // ---- 柱頭・柱脚: the walls' shear, the storeys' 検定比 and the long-term axial force (the fixed load only: the live load may not be there
  // when the column is pulled)
  std::string joints() {
    JointCheckSources from;
    from.linked = true;
    // The wall's own capacity, before Ck (a wall on a beam is less stiff, not less strong): the greater pull, on the safe side.
    from.source = source("wall_lines", "短期許容せん断耐力（梁の上の壁の低減をかける前）・階の検定比");
    from.axialSource = source("posts", "固定荷重だけ（てこで柱を引き上げる積載は引く）。壁の重さは窓・戸の分を引いた値");
    from.wallsWhy = why("wall_lines"), from.axialWhy = why("posts_alone");
    const std::set<std::string> unfinished = openFloors();
    for (const auto& w : listIn(of("wall_lines"), "walls")) {
      if (unfinished.count(wordsIn(w, "floor"))) continue;  // the wall on the column's other side may not be in yet
      // The 倍率 as it is, not cut at 7: what the wall can put on its joints (国住指第147号 第4 2(2): the joints only by the actual one).
      const json qa = listIn(w, "pa_full_kn"), brace = listIn(w, "brace_full_kn");
      const double metres = std::abs(numberIn(w, "to_mm").value_or(0) - numberIn(w, "from_mm").value_or(0)) / 1000;
      if (qa.size() != 2 || brace.size() != 2 || !qa[0].is_number() || !qa[1].is_number() || !brace[0].is_number() || !brace[1].is_number() || metres <= 0) continue;
      from.walls[wordsIn(w, "id")] = {qa[0].get<double>() / metres, qa[1].get<double>() / metres, brace[0].get<double>() / metres, brace[1].get<double>() / metres};
    }
    int noRatio = 0;
    const json ownRatio = groupIn(settingOf("joint_check"), "storey_ratio");
    Link ratios{"wall_lines", "階の検定比"};
    for (const auto& s : listIn(of("wall_lines"), "storeys"))
      for (const auto& dir : listIn(s, "directions")) {
        const json total = groupIn(dir, "total");
        const auto e = numberIn(total, "earthquake_ratio"), w = numberIn(total, "wind_ratio");
        const std::string floor = wordsIn(s, "floor"), axis = wordsIn(dir, "direction");
        if (e && w)  // both, or the greater is not known
          from.storeyRatio[floor + "/" + axis] = std::max(*e, *w), from.quakeRatio[floor + "/" + axis] = *e, from.windRatio[floor + "/" + axis] = *w;
        else ++noRatio;
        ratios.count(groupIn(ownRatio, floor.c_str()).contains(axis), e && w);
      }
    const RoofWind wind = roofWind(d);  // lane structaudit3
    const ColumnAxials lifted = columnAxials(d);
    from.liftWhy = lifted.liftKnown ? from.axialWhy : lifted.liftWhy.empty() ? wind.why : lifted.liftWhy;
    for (const auto& c : listIn(of("posts_alone"), "columns")) {
      const json axial = groupIn(c, "axial");
      if (const json m2 = listIn(axial, "lift_cf_m2"); wind.known && m2.size() == 4 && listIn(axial, "missing").empty()) {
        auto& kn = from.liftKn[wordsIn(c, "key")];
        for (std::size_t way = 0; way < 4; ++way) kn[way] = m2[way].get<double>() * wind.qNm2 / 1000;
      }
      if (!listIn(axial, "missing").empty()) continue;
      // Lane structfig1: a live load that lifts by a beam's lever is taken with the fixed load, and a column that is lifted keeps its sign: T grows by it.
      const double lifts = std::min(0.0, numberIn(axial, "p_kn").value_or(0));
      std::optional<double> g = numberIn(axial, "g_kn");
      if (g) *g += lifts - std::max(0.0, numberIn(axial, "open_kn").value_or(0));  // docs/406 その 41: no wall over a window holds it down
      if (const auto whole = numberIn(axial, "gp_kn"); whole && wordsIn(axial, "from") == "given") {
        // The person's G + P with the model's P taken off; a model that read no load at all cannot tell the P in it.
        const double live = numberIn(axial, "p_kn").value_or(0);
        g = live + numberIn(axial, "g_kn").value_or(0) > 0 ? std::optional<double>(std::max(0.0, *whole - std::max(0.0, live))) : std::nullopt;
      }
      if (g) from.axialKn[wordsIn(c, "key")] = *g;
      if (auto lifts = liftsOf(c); !lifts.empty()) from.lifts[wordsIn(c, "key")] = std::move(lifts);
    }
    const std::string text = columnJointChecks(d, from);
    const json made = parsedObject(text);
    Link shear{"wall_lines", "壁の短期許容せん断耐力"}, axial{"posts_alone", "柱の長期の軸力"};
    const bool ownUnit = settingOf("joint_check").contains("unit_shear");
    for (const auto& w : listIn(of("wall_lines"), "walls")) shear.count(ownUnit, from.walls.count(wordsIn(w, "id")) > 0);
    for (const auto& c : listIn(made, "columns")) {
      const bool has = numberIn(c, "nw_kn").has_value(), chain = begins(wordsIn(c, "nw_source"), kBefore);
      axial.count(has && !chain, has && chain);
    }
    if (listIn(of("wall_lines"), "storeys").size() < 2) ratios = {"wall_lines", "階の検定比"};  // one storey: nothing over it to lessen
    Differs differs;
    lookAtRatios(differs, ownRatio, from.storeyRatio);
    if (const auto unit = numberIn(groupIn(settingOf("joint_check"), "unit_shear"), "kn_m"); unit && !from.walls.empty())
      differs.look("wall_lines", "壁倍率 1 あたりのせん断耐力", "kN/m", "", 1.96, unit, Unsafe::Smaller, 0.005);  // 告示1100号 第三, as 鉛直構面 has it
    for (const auto& c : listIn(made, "columns")) {
      const std::string key = "member:" + wordsIn(c, "column") + "@" + std::to_string(static_cast<int>(numberIn(c, "storey").value_or(1)));
      if (const auto it = from.axialKn.find(key); it != from.axialKn.end())
        differs.look("posts_alone", "引抜きを押さえる柱の軸力（固定荷重だけ）", "kN", columnPlace(c), it->second, numberIn(c, "nw_kn"), Unsafe::Greater);
    }
    return joined(text, {shear, ratios, axial}, differs);
  }

  // The storeys' 検定比 typed by the person: {floor: {X, Y}}.
  void lookAtRatios(Differs& differs, const json& own, const std::map<std::string, double>& worked) {
    for (const auto& [name, ratio] : worked) {
      const std::size_t slash = name.rfind('/');
      const std::string floor = name.substr(0, slash), axis = name.substr(slash + 1);
      differs.look("wall_lines", "階の検定比", "", floor + " " + axis + " 方向", ratio, numberIn(groupIn(own, floor.c_str()), axis.c_str()), Unsafe::Either, 0.01);
    }
  }
  static std::string columnPlace(const json& c) {
    const json at = listIn(c, "at");
    const std::string storey = std::to_string(static_cast<int>(numberIn(c, "storey").value_or(1))) + " 階";
    if (at.size() != 2 || !at[0].is_number() || !at[1].is_number()) return storey;
    return storey + "（X " + std::to_string(std::llround(at[0].get<double>())) + "・Y " + std::to_string(std::llround(at[1].get<double>())) + "）";
  }

  // ---- 土台・アンカー
  std::string sill() {
    SillForces from;
    const std::string pulled = source("joints", "柱脚の引抜き力・金物の耐力"), line = source("wall_lines", "通りの壁の短期許容せん断耐力の和。倍率 7 の打切りと梁の上の壁の低減をかける前の、大きい方の値。要確認");
    for (const auto& c : listIn(of("joints"), "columns")) {
      if (numberIn(c, "storey").value_or(0) != 1) continue;
      const json foot = groupIn(groupIn(c, "ends"), "foot");
      ColumnPull p;
      if (flagIn(c, "pull_known")) p.pullKn = numberIn(foot, "pull_kn");
      p.jointKn = numberIn(foot, "ta_kn"), p.source = pulled;
      if (!p.pullKn && !p.jointKn) continue;
      for (const auto& name : {wordsIn(c, "column"), wordsIn(foot, "key")})
        if (!name.empty()) from.columns[name] = p;
    }
    // A first-storey line: its walls' strength for the push that has the more; a wall not worked out leaves the line without.
    const std::vector<Floor> all = floors();
    const bool unfinished = !all.empty() && openFloors().count(all.front().id) > 0;  // the line may have more walls than are in
    const json made = parsedObject(sillChecks(d, from));  // the lines' names, and the columns with no wall
    for (const auto& c : listIn(of("joints"), "columns_without_wall"))
      if (numberIn(c, "storey").value_or(0) == 1 && wallsWhole() && !from.columns.count(wordsIn(c, "column"))) from.columns[wordsIn(c, "column")] = {0.0, std::nullopt, pulled + "：上下に耐力壁の無い柱"};
    // Lane structfig1: a column the vertical loads lift by themselves (long term, snow): no wall is in it.
    for (const auto& c : listIn(of("posts_alone"), "columns")) {
      if (numberIn(c, "storey").value_or(0) != 1) continue;  // (a 通し柱: its foot)
      const std::vector<VerticalPull> lifts = liftsOf(c);
      if (lifts.empty()) continue;
      for (const std::string& name : {nameOfKey(wordsIn(c, "key")), wordsIn(c, "id")})
        if (!name.empty()) from.columns[name].vertical = lifts;
    }
    for (const auto& l : listIn(made, "lines")) {
      double sum[2] = {0, 0};
      int count = 0;
      bool whole = true;
      for (const auto& w : listIn(of("wall_lines"), "walls")) {
        if (all.empty() || wordsIn(w, "floor") != all.front().id || wordsIn(w, "direction") != wordsIn(l, "direction")) continue;
        if (std::abs(numberIn(w, "line_mm").value_or(1e12) - numberIn(l, "offset_mm").value_or(-1e12)) > kSameLineMm) continue;
        ++count;
        // structaudit2: what the walls can push the 土台 with: before the cap of 7 and Ck, as at the 柱脚. The other reading has the 鉛直構面's
        // 短期許容せん断耐力 and does not speak of the cap: the greater of the two readings.
        const json qa = listIn(w, "qa_kn"), full = listIn(w, "pa_full_kn");
        if (qa.size() != 2 || full.size() != 2 || !qa[0].is_number() || !qa[1].is_number() || !full[0].is_number() || !full[1].is_number()) whole = false;
        else
          for (std::size_t push = 0; push < 2; ++push) sum[push] += std::max(qa[push].get<double>(), full[push].get<double>());
      }
      if (count && whole && !unfinished) from.lines[wordsIn(l, "key")] = {std::max(sum[0], sum[1]), line};
    }
    std::string text = sillChecks(d, from);
    if (json empty = parsedObject(text); listIn(empty, "columns").empty() && listIn(empty, "anchors").empty() && listIn(empty, "lines").empty()) {
      empty["missing"] = json::array({"土台とその上の柱（モデルから読めません）"});
      text = empty.dump();
    }
    Link pull{"joints", "柱脚の引抜き力"}, shear{"wall_lines", "通りの短期許容せん断耐力"};
    const json out = parsedObject(text);
    for (const auto& c : listIn(out, "columns")) {
      const bool has = numberIn(c, "pull_kn").has_value(), chain = begins(wordsIn(c, "pull_source"), kBefore);
      if (has || wordsIn(c, "status") == "not_evaluated") pull.count(has && !chain, has && chain);
    }
    for (const auto& l : listIn(out, "lines")) {
      const bool has = numberIn(l, "q_kn").has_value(), chain = begins(wordsIn(l, "source"), kBefore);
      shear.count(has && !chain, has && chain);
    }
    if (json noted = out; !from.lines.empty() && noted.contains("assumptions") && noted.at("assumptions").is_array()) {
      noted["assumptions"].push_back("通りのせん断は、壁の倍率を 7 で打ち切る前・梁の上の壁の低減（Ck）をかける前の耐力の和で見ます（柱脚の引抜きと同じ値）。打ち切った後の値で見る読み方もあり、大きい方です。要確認");
      text = noted.dump();
    }
    Differs differs;
    for (const auto& c : listIn(out, "columns"))
      if (const auto it = from.columns.find(wordsIn(c, "key")); it != from.columns.end()) {
        differs.look("joints", "柱脚の引抜き力", "kN", wordsIn(c, "place"), it->second.pullKn, numberIn(c, "pull_kn"), Unsafe::Smaller);
        differs.look("joints", "柱脚の金物の短期許容引張耐力", "kN", wordsIn(c, "place"), it->second.jointKn, numberIn(c, "joint_kn"), Unsafe::Smaller);
      }
    for (const auto& l : listIn(out, "lines"))
      if (const auto it = from.lines.find(wordsIn(l, "key")); it != from.lines.end())
        differs.look("wall_lines", "通りの短期許容せん断耐力の和", "kN", wordsIn(l, "name"), it->second.first, numberIn(l, "q_kn"), Unsafe::Smaller);
    return joined(text, {pull, shear}, differs);
  }
  // Every wall of every storey is in, and each is worked out: only then a column no wall touches has 0. Lane structfig1: or it stands with both its
  // ends at columns, which are themselves 未評価 for it: then no other column has it.
  bool wallsWhole() {
    const json& w = of("wall_lines");
    if (listIn(w, "walls").empty()) return false;
    for (const auto& one : listIn(w, "walls"))
      if (wordsIn(one, "status") != "evaluated" && !heldByItsColumns(one)) return false;
    try {
      const json calc = json::parse(construction::normalizeWallInputs(d.settings().wallCalculation));
      for (const auto& f : calc.at("floors"))
        if (!f.value("walls_complete", false)) return false;
    } catch (const std::exception&) {
      return false;
    }
    return true;
  }

  bool heldByItsColumns(const json& wall) {
    const auto from = numberIn(wall, "from_mm"), to = numberIn(wall, "to_mm"), line = numberIn(wall, "line_mm");
    const std::vector<Floor> all = floors();
    const auto floor = std::find_if(all.begin(), all.end(), [&](const Floor& f) { return f.id == wordsIn(wall, "floor"); });
    if (!from || !to || !line || floor == all.end()) return false;
    const bool x = wordsIn(wall, "direction") == "X";
    for (const double end : {*from, *to})
      if (const json columns = listIn(of("joints"), "columns"); std::none_of(columns.begin(), columns.end(), [&](const json& c) {
            const json at = listIn(c, "at");
            return numberIn(c, "storey").value_or(0) == static_cast<double>(floor - all.begin() + 1) && at.size() == 2 && !flagIn(c, "pull_known") && !flagIn(c, "shear_known") &&
                   std::abs(at[x ? 0 : 1].get<double>() - end) <= 1.0 && std::abs(at[x ? 1 : 0].get<double>() - *line) <= 1.0;
          }))
        return false;
    return true;
  }

  // ---- 柱: the walls' compression and the 速度圧
  PostSources postSources() {
    PostSources from;
    json known = {{"columns", json::array()}};
    for (const auto& c : listIn(of("joints"), "columns"))
      if (flagIn(c, "shear_known")) known["columns"].push_back(c);
    from.lateral = lateralFromJointChecks(known.dump());
    if (wallsWhole())
      for (const auto& c : listIn(of("joints"), "columns_without_wall"))
        from.lateral.emplace("member:" + wordsIn(c, "column") + "@" + std::to_string(static_cast<int>(numberIn(c, "storey").value_or(1))), PostLateral{0.0, 0.0, {}, {}});
    from.lateralSource = "壁が柱へ入れる圧縮は、" + source("joints", "耐力壁が短期許容せん断耐力を出した時。地震と風で同じ値");
    from.windQNm2 = numberIn(of("wind"), "q_n_m2"), from.windSource = source("wind", "速度圧 q");
    // Lane windbeam1: a 通し柱 beside a 吹抜け holds the 耐風梁 on its two sides.
    from.faceWidth = windBeamColumnWidths(text("wind_spans")), from.faceWidthSource = source("wind_beams", "両側の耐風梁の、横の支えの間の半分ずつ");
    // Lane structfig1: a column that is lifted is judged where the 金物 at each of its ends is (a 通し柱: over its storeys).
    std::map<std::string, std::map<std::string, bool>> judged;
    for (const auto& c : listIn(of("joints"), "columns")) {
      const std::string name = "member:" + wordsIn(c, "column"), key = flagIn(c, "through") ? name : name + "@" + std::to_string(static_cast<int>(numberIn(c, "storey").value_or(1)));
      for (const char* end : {"head", "foot"})
        for (const auto& v : listIn(groupIn(groupIn(c, "ends"), end), "vertical")) {
          const auto at = judged[key].emplace(wordsIn(v, "id"), true).first;
          at->second = at->second && wordsIn(v, "status") != "not_evaluated";
        }
    }
    for (const auto& [key, cases] : judged)
      for (const auto& [id, all] : cases)
        if (all) from.jointsJudged[key].insert(id);
    return from;
  }
  std::string posts() {
    const PostSources from = postSources();
    const std::string text = postChecks(d, from);
    const json own = settingOf("post_check"), ownColumns = groupIn(own, "columns");
    Link lateral{"joints", "壁が柱へ入れる圧縮"}, wind{"wind", "速度圧"};
    Differs differs;
    const json answer = parsedObject(text), forces = groupIn(answer, "member_forces");
    const auto snow = numberIn(groupIn(answer, "conditions"), "snow_n_m2");
    for (const auto& c : listIn(answer, "columns")) {
      const std::string key = wordsIn(c, "key");
      const auto keys = keysFor(wordsIn(c, "id"), nameOfKey(key), wordsIn(c, "kind"), static_cast<int>(numberIn(c, "storey").value_or(1)));
      for (const char* load : {"k_kn", "w_kn"}) lateral.count(hasGiven(ownColumns, keys, load), from.lateral.count(key) > 0, whoseIs(c));
      const std::string place = columnPlace(c);
      if (const auto it = from.lateral.find(key); it != from.lateral.end()) {
        const PostLateral& p = it->second;
        const auto positive = [](std::optional<double> v) { return v ? std::optional<double>(std::max(0.0, *v)) : v; };
        for (const auto& [load, foot, what, own1, own2] : {std::tuple<const char*, const char*, const char*, std::optional<double>, std::optional<double>>{"k", "k_foot_kn", "壁が柱へ入れる圧縮（地震時）", p.kKn, p.kFootKn},
                                                           {"w", "w_foot_kn", "壁が柱へ入れる圧縮（暴風時）", p.wKn, p.wFootKn}}) {
          differs.look("joints", what, "kN", place, positive(own1), numberIn(groupIn(groupIn(forces, key.c_str()), load), "walls_kn"), Unsafe::Smaller);
          differs.look("joints", std::string(what) + "・柱脚", "kN", place, positive(own2 ? own2 : own1), numberOf(givenAt(ownColumns, keys, foot)), Unsafe::Smaller);
        }
      }
      // G + P and S typed instead of what the model's own loads come to
      const json axial = groupIn(c, "axial");
      if (hasGiven(ownColumns, keys, "gp_kn"))
        differs.look("posts", "柱の軸力 G＋P（モデルの荷重から／人の入力）", "kN", place, numberIn(axial, "g_kn").value_or(0) + std::max(0.0, numberIn(axial, "p_kn").value_or(0)), numberIn(axial, "gp_kn"), Unsafe::Smaller);
      if (snow && hasGiven(ownColumns, keys, "s_kn"))
        differs.look("posts", "柱の軸力 S（モデルの屋根から／人の入力）", "kN", place, numberIn(axial, "snow_m2").value_or(0) * *snow / 1000, numberIn(axial, "s_kn"), Unsafe::Smaller);
    }
    if (lateral.given + lateral.worked + lateral.none > 0) wind.count(groupIn(own, "wind").contains("q_n_m2"), from.windQNm2.has_value());
    return joined(text, {lateral, wind}, differs);
  }

  // ---- 柱・梁の断面: the columns' forces (the beams' G + P and S are the model's own)
  std::string members() {
    MemberForceMap from;
    const json made = of("posts");
    const json forces = groupIn(made, "member_forces"), own = groupIn(parsedObject(d.settings().memberCheck), "forces");
    Link link{"posts", "柱の軸力（固定＋積載・積雪・風・地震）と、面外の風の曲げ"};
    Differs differs;
    for (const auto& c : listIn(made, "columns")) {
      const std::string key = wordsIn(c, "key");
      const json set = groupIn(forces, key.c_str());
      MemberForceSet to;
      to.source = source("posts");
      for (const char* load : {"gp", "s", "k"})
        if (const auto n = numberIn(groupIn(set, load), "n_kn")) to.loads[load] = {n, 0.0, 0.0};  // both ends pinned: no bending but the wind's
      if (const auto n = numberIn(groupIn(set, "w"), "n_kn")) {
        double most = 0, shear = 0;
        bool whole = true;
        for (const auto& f : listIn(c, "face")) {
          const auto m = numberIn(f, "m_knm"), l = numberIn(f, "length_mm");
          if (!m || !l || *l <= 0) whole = false;
          else if (*m > most) most = *m, shear = 4 * *m / (*l / 1000);  // an even load on a simple beam: M = q l² / 8, Q = q l / 2
        }
        for (const auto& k : listIn(c, "cases"))
          if (begins(wordsIn(k, "case"), "face_wind") && !numberIn(k, "m_knm")) whole = false;
        if (whole) to.loads["w"] = {n, most, shear};
      }
      const auto keys = keysFor(wordsIn(c, "id"), nameOfKey(key), wordsIn(c, "kind"), static_cast<int>(numberIn(c, "storey").value_or(1)));
      for (const char* load : {"gp", "s", "k", "w"}) link.count(hasGiven(own, keys, load), to.loads.count(load) > 0, whoseIs(c));
      for (const auto& [load, name] : {std::pair<const char*, const char*>{"gp", "G＋P"}, {"s", "S"}, {"k", "K"}, {"w", "W"}})
        if (const auto it = to.loads.find(load); it != to.loads.end()) {
          const json theirs = givenAt(own, keys, load);
          differs.look("posts", std::string("柱の軸力 ") + name, "kN", columnPlace(c), it->second.nKn, numberIn(theirs, "n_kn"), Unsafe::Smaller);
          differs.look("posts", std::string("柱の曲げ ") + name, "kN·m", columnPlace(c), it->second.mKnm, numberIn(theirs, "m_knm"), Unsafe::Smaller, 0.01);
        }
      from[key] = to;
    }
    return joined(memberChecks(d, from), {link}, differs);
  }

  // ---- 接地圧と転倒: FoundationPressureLanes.cpp reads the three itself
  std::string pressure() {
    const PressureAnswers from = pressureAnswers(d);
    const std::string text = foundationPressureReport(d, nullptr, &from);
    const json made = parsedObject(text), in = groupIn(made, "inputs"), own = groupIn(in, "storeys");
    std::vector<Link> links = {{"seismic", "地震層せん断力"}, {"wind", "風圧力の層せん断力"}, {"ground_alone", "地盤の許容応力度"}};
    if (wordsIn(made, "status") == "none") return joined(text, {});
    for (const auto& s : listIn(made, "storeys")) {
      const std::string name = wordsIn(s, "name");
      const json mine = groupIn(own, name.c_str());
      const PressureStorey* e = nullptr;
      const PressureStorey* w = nullptr;
      for (const auto& a : from.storeys) {
        const bool same = a.name == name || (a.elevation && std::abs(*a.elevation - numberIn(s, "elevation_mm").value_or(1e12)) < 5);
        if (same && a.earthquakeKn) e = &a;
        if (same && (a.windXKn || a.windYKn)) w = &a;
      }
      links[0].count(mine.contains("q_earthquake_kn"), e != nullptr);
      links[1].count(mine.contains("q_wind_x_kn"), w && w->windXKn), links[1].count(mine.contains("q_wind_y_kn"), w && w->windYKn);
    }
    links[2].count(false, from.qaLong.has_value()), links[2].count(in.contains("qa_short"), from.qaShort.has_value());
    // the storeys' heights: the next floor's level, and the top's 軒 as 風圧力 reads it (the forces themselves: StructuralAgreement.cpp)
    Differs differs;
    if (from.lift) {  // lane structfig1
      double most = 0;
      for (const auto& up : *from.lift) most = std::max(most, up.kn);
      differs.look("wind", "屋根の風の吹上げの合計", "kN", "", most, numberIn(groupIn(in, "wind_lift"), "kn"), Unsafe::Smaller);
    }
    if (from.low)
      for (const auto& [axis, key] : {std::pair<std::size_t, const char*>{0, "wind_low_x"}, {1, "wind_low_y"}})
        differs.look("wind", std::string("1 階の下半分に当たる風の力 ") + (axis ? "Y" : "X"), "kN", "", (*from.low)[axis].kn, numberIn(groupIn(in, key), "kn"), Unsafe::Smaller);
    const json storeys = listIn(made, "storeys"), height = groupIn(of("wind"), "height");
    for (const auto& s : storeys) {
      const auto level = numberIn(s, "elevation_mm"), theirs = numberIn(groupIn(own, wordsIn(s, "name").c_str()), "height_m");
      if (!level || !theirs) continue;
      std::optional<double> top;
      for (const auto& o : storeys)
        if (const auto up = numberIn(o, "elevation_mm"); up && *up > *level + 1 && (!top || *up < *top)) top = up;
      const bool last = !top;
      if (const auto eave = numberIn(height, "model_eave_m"); last && eave) top = *eave * 1000 + numberIn(height, "ground_z").value_or(0);
      if (top) differs.look(last ? "wind" : "seismic", "転倒に使う階の高さ", "m", wordsIn(s, "name"), (*top - *level) / 1000, theirs, Unsafe::Smaller);
    }
    return joined(text, links, differs);
  }

  // ---- 地盤と材料: the weight over the foundation (lane struct1). No ring: pressure() reads 「ground_alone」, this
  // chapter without the weight.
  BuildingWeight groundWeight() {
    BuildingWeight up;
    const json regions = listIn(of("pressure"), "regions");
    double sum = 0;
    bool whole = !regions.empty();
    for (const auto& r : regions) {
      const auto kn = numberIn(r, "building_kn");
      whole = whole && kn.has_value(), sum += kn.value_or(0);
    }
    if (whole) up.longKN = sum;
    const json all = groupIn(of("pressure"), "whole");  // the mean only, the ends are 「接地圧と転倒」's; lane structverify1: the greater of the two live loads
    up.shortKN = numberIn(all, "building_kn");
    if (const auto full = numberIn(all, "building_full_live_kn"); up.shortKN && full) up.shortKN = std::max(*up.shortKN, *full);
    up.source = source("pressure", "基礎より上の建物の長期の重さ、区画の合計");
    if (const json unit = groupIn(groupIn(of("pressure"), "inputs"), "concrete_unit"); numberIn(unit, "kn_m3"))
      up.concreteUnit = numberIn(unit, "kn_m3"), up.concreteFrom = "「" + title("pressure") + "」の入力。出典：" + wordsIn(unit, "source");
    return up;
  }
  std::string ground() {
    const BuildingWeight up = groundWeight();
    const std::string text = groundStressReport(d, nullptr, nullptr, &up);
    if (wordsIn(of("pressure"), "status") == "none") return joined(text, {});
    Link weight{"pressure", "基礎より上の建物の長期の重さ"};
    const json loads = groupIn(parsedObject(d.settings().groundStress), "loads");
    weight.count(loads.contains("building_long_kn"), up.longKN.has_value());
    Differs differs;
    differs.look("pressure", "基礎より上の建物の長期の重さ", "kN", "", up.longKN, numberIn(loads, "building_long_kn"), Unsafe::Smaller);
    differs.look("pressure", "基礎より上の建物の重さ（長期の計算の値／入力した短期の値）", "kN", "", up.longKN, numberIn(loads, "building_short_kn"), Unsafe::Smaller);
    return joined(text, {weight}, differs);
  }

  // ---- 基礎梁と底盤
  FoundationBeamAnswers beamAnswers() {
    FoundationBeamAnswers a;
    a.linked = true, a.wallWhy = why("wall_lines");
    for (const auto& r : listIn(of("pressure"), "regions"))
      if (const auto p = numberIn(r, "pressure_kn_m2")) a.regionKnM2[wordsIn(r, "name")] = *p;
    a.pressureFrom = source("pressure", "区画の長期の接地圧");
    {  // lane structaudit2: the short term's pressure at the worst corner, all four pushes or none; less the 底盤's own weight (the least of the 区画's)
      const auto qa = numberIn(groupIn(of("pressure"), "ground"), "long_kn_m2");
      std::optional<double> self;
      for (const auto& r : listIn(of("pressure"), "regions"))
        if (const auto e = numberIn(r, "effective_kn_m2"); e && qa) self = std::min(self.value_or(1e9), std::max(0.0, *qa - *e));
      const json pushes = listIn(of("pressure"), "overturning");
      bool whole = !pushes.empty();
      double net = 0, rise = 0;
      for (const auto& o : pushes) {
        const auto corner = numberIn(o, "corner_kn_m2"), mean = numberIn(o, "mean_kn_m2"), tilt = numberIn(o, "rise_kn_m2");
        whole = whole && corner && mean;
        if (corner && mean) net = std::max(net, *corner - self.value_or(0)), rise = std::max(rise, tilt.value_or(*corner - *mean));
      }
      if (whole) a.shortNetKnM2 = net, a.shortRiseKnM2 = rise, a.shortFrom = source("pressure", "転倒を入れた短期の角の接地圧、地震と風・X と Y の悪い方");
    }
    for (const auto& w : listIn(of("wall_lines"), "walls"))
      if (const json qa = listIn(w, "pa_full_kn"); qa.size() == 2 && qa[0].is_number() && qa[1].is_number()) a.wallKn[wordsIn(w, "id")] = {qa[0].get<double>(), qa[1].get<double>()};
    a.wallFrom = source("wall_lines", "短期許容せん断耐力（梁の上の壁の低減をかける前）");
    for (const auto& s : listIn(of("wall_lines"), "storeys"))
      for (const auto& dir : listIn(s, "directions")) {
        const json total = groupIn(dir, "total");
        const auto e = numberIn(total, "earthquake_ratio"), w = numberIn(total, "wind_ratio");
        const std::string at = wordsIn(s, "floor") + "/" + wordsIn(dir, "direction");
        if (e && w) a.storeyRatio[at] = std::max(*e, *w), a.quakeRatio[at] = *e, a.windRatio[at] = *w;  // both, or the greater is not known
      }
    a.ratioFrom = source("wall_lines", "階の検定比。上の階 ÷ 下の階は地震と風を別々に見て、大きい方");
    const json rebar = groupIn(of("ground"), "rebar");
    if (numberIn(rebar, "f_n_mm2")) a.grade = wordsIn(rebar, "grade"), a.gradeFrom = source("ground");
    if (const auto f = numberIn(groupIn(of("ground"), "concrete"), "f_n_mm2")) a.concreteF = f, a.concreteFrom = source("ground");
    return a;
  }
  std::string foundationBeams() {
    const FoundationBeamAnswers from = beamAnswers();
    const std::string text = foundationBeamReport(d, nullptr, &from);
    const json made = parsedObject(text), in = groupIn(made, "inputs");
    if (wordsIn(made, "status") == "none") return joined(text, {});
    Link push{"pressure", "区画の接地圧"}, wall{"wall_lines", "壁の短期許容せん断耐力"}, ratio{"wall_lines", "階の検定比"}, stuff{"ground", "鉄筋とコンクリートの強さ"};
    const json ownPressure = groupIn(in, "pressure"), ownWalls = groupIn(in, "walls"), ownRatio = groupIn(in, "storey_ratio");
    for (const auto& r : listIn(made, "regions")) {
      const bool worked = from.regionKnM2.count(wordsIn(r, "name")) > 0;  // 「all」 is only for a region the pressure has not
      push.count(ownPressure.contains(wordsIn(r, "key")) || (!worked && ownPressure.contains("all")), worked);
    }
    for (const auto& w : listIn(of("wall_lines"), "walls")) wall.count(ownWalls.contains(wordsIn(w, "id")) || in.contains("unit_shear"), from.wallKn.count(wordsIn(w, "id")) > 0);
    const std::vector<Floor> all = floors();
    if (all.size() > 1)
      for (const auto& f : all)
        for (const char* axis : {"X", "Y"}) ratio.count(groupIn(ownRatio, f.id.c_str()).contains(axis), from.storeyRatio.count(f.id + "/" + axis) > 0);
    stuff.count(in.contains("steel"), !from.grade.empty()), stuff.count(in.contains("concrete"), from.concreteF.has_value());
    Differs differs;
    for (const auto& r : listIn(made, "regions"))
      if (const auto it = from.regionKnM2.find(wordsIn(r, "name")); it != from.regionKnM2.end())
        differs.look("pressure", "区画の長期の接地圧", "kN/m²", wordsIn(r, "name"), it->second, numberIn(r, "pressure_kn_m2"), Unsafe::Smaller);
    lookAtWalls(differs, ownWalls, from.wallKn, "壁の短期許容せん断耐力", "kN", "plus_kn", "minus_kn");
    lookAtRatios(differs, ownRatio, from.storeyRatio);
    return joined(text, {push, wall, ratio, stuff}, differs);
  }

  // The walls' shear typed by the person: {wall id: {plus, minus}}.
  static void lookAtWalls(Differs& differs, const json& own, const std::map<std::string, std::pair<double, double>>& worked, const std::string& what, const std::string& unit, const char* plus, const char* minus) {
    for (const auto& [id, kn] : worked) {
      const json theirs = groupIn(own, id.c_str());
      differs.look("wall_lines", what, unit, "壁 " + id, kn.first, numberIn(theirs, plus), Unsafe::Smaller);
      differs.look("wall_lines", what, unit, "壁 " + id, kn.second, numberIn(theirs, minus), Unsafe::Smaller);
    }
  }

  // ---- 梁の検定の続き (lane beam2): what each upper wall can put on the beam under it
  std::string beamDetails() {
    BeamDetailSources from;
    from.linked = true, from.wallWhy = why("wall_lines");
    from.wallSource = source("wall_lines", "短期許容せん断耐力（梁の上の壁の低減をかける前）");
    for (const auto& w : listIn(of("wall_lines"), "walls")) {
      const json pa = listIn(w, "pa_full_kn");
      const double metres = std::abs(numberIn(w, "to_mm").value_or(0) - numberIn(w, "from_mm").value_or(0)) / 1000;
      if (pa.size() == 2 && pa[0].is_number() && pa[1].is_number() && metres > 0) from.walls[wordsIn(w, "id")] = {pa[0].get<double>() / metres, pa[1].get<double>() / metres};
    }
    probe::Laps laps("beam_details");
    const std::string text = beamDetailChecks(d, from);
    laps("report");
    Link link{"wall_lines", "梁に載る耐力壁の短期許容せん断耐力"};
    const json own = groupIn(groupIn(parsedObject(text), "input"), "walls");
    const std::vector<Floor> all = floors();
    for (const auto& w : listIn(of("wall_lines"), "walls"))
      if (!all.empty() && wordsIn(w, "floor") != all.front().id) link.count(own.contains(wordsIn(w, "id")), from.walls.count(wordsIn(w, "id")) > 0);
    Differs differs;
    std::map<std::string, std::pair<double, double>> metre;
    for (const auto& [id, q] : from.walls) metre[id] = {q.plusKnM, q.minusKnM};
    lookAtWalls(differs, own, metre, "梁に載る耐力壁の短期許容せん断耐力", "kN/m", "plus_kn_m", "minus_kn_m");
    return joined(text, {link}, differs);
  }

  // ---- 耐風梁・外周の柱・横架材の軸力 (lane windbeam1)
  std::string windBeams() {
    WindBeamSources from;
    from.spans = text("wind_spans"), from.beamDetails = text("beam_details"), from.posts = text("posts"), from.diaphragm = text("diaphragm"), from.wallLines = text("wall_lines");
    from.diaphragmWhy = why("diaphragm"), from.wallLinesWhy = why("wall_lines");
    std::vector<Link> links = {{"eaves", "耐風梁に掛かる風の力"}, {"beam_details", "鉛直の荷重による曲げと、欠き取りの後の断面"}, {"posts", "外周の柱が受ける風の幅・長さ・曲げ"}, {"diaphragm", "水平構面から横架材に入る軸力"}, {"wall_lines", "通りの耐力壁が負担する力"}};
    for (const auto& s : listIn(of("wind_spans"), "spans")) links[0].count(false, numberIn(s, "load_n_m").has_value(), whoseIs(s));
    for (const auto& b : listIn(of("beam_details"), "beams"))
      for (const auto& s : listIn(b, "spans")) links[1].count(false, s.contains("level_time"), whoseIs(b));
    for (const auto& c : listIn(of("posts"), "columns"))
      for (const auto& f : listIn(c, "face")) links[2].count(false, numberIn(f, "m_knm").has_value(), whoseIs(c));
    for (const auto& c : listIn(of("diaphragm"), "chords"))
      for (const char* t : {"t_k_kn", "t_w_kn"}) links[3].count(false, numberIn(c, t).has_value());
    if (listIn(of("diaphragm"), "chords").empty() && !from.diaphragmWhy.empty()) links[3].none = 1;
    for (const auto& s : listIn(of("wall_lines"), "storeys"))
      for (const auto& dir : listIn(s, "directions"))
        for (const auto& l : listIn(dir, "lines"))
          for (const char* load : {"qe_kn", "qw_kn"}) links[4].count(false, numberIn(l, load).has_value());
    if (listIn(of("wall_lines"), "storeys").empty() && !from.wallLinesWhy.empty()) links[4].none = 1;
    const std::string text = windBeamChecks(d, from);
    Differs differs;
    for (const auto& b : listIn(parsedObject(text), "axial"))
      if (const std::string before = wordsIn(b, "n_worked_from"); !before.empty())
        differs.look(before, "横架材の軸力", "kN", wordsIn(b, "storey") + " " + wordsIn(b, "name") + " " + wordsIn(b, "place"), numberIn(b, "n_worked_kn"), numberIn(b, "n_given_kn"), Unsafe::Smaller);
    return joined(text, links, differs);
  }

  std::string work(const std::string& id) {
    if (id == "wind_spans") return windBeamSpans(d, text("eaves"));  // only which beams and between what: the columns need it before their own chapter
    if (id == "wind_beams") return windBeams();
    if (id == "route") return joined(structuralRouteJson(d), {});
    if (id == "seismic") return joined(seismicForceReport(d), {});
    if (id == "wind") return joined(windLoadReport(d), {});
    if (id == "ground") return ground();
    if (id == "ground_alone") return joined(groundStressReport(d), {});  // the allowables only: the pressure needs them, and gives the weight back to 「地盤と材料」
    if (id == "eaves") return joined(eaveChecks(d), {});
    if (id == "posts_alone") {  // the axial forces only: the joints need them, and give the walls' compression back to 「柱」
      json j = parsedObject(postChecks(d));
      json lacks = json::array();
      for (const auto& c : listIn(j, "columns"))
        for (const auto& m : listIn(groupIn(c, "axial"), "missing"))
          if (std::find(lacks.begin(), lacks.end(), m) == lacks.end()) lacks.push_back(m);
      if (listIn(j, "columns").empty()) lacks.push_back("柱（モデルに木の柱がありません）");
      j["missing"] = lacks;
      return j.dump();
    }
    if (id == "wall_lines") return walls();
    if (id == "diaphragm") return plane();
    if (id == "joints") return joints();
    if (id == "sill") return sill();
    if (id == "posts") return posts();
    if (id == "members") return members();
    if (id == "beam_details") return beamDetails();
    if (id == "pressure") return pressure();
    if (id == "foundation_beams") return foundationBeams();
    return json{{"status", "not_evaluated"}, {"missing", json::array({"「" + id + "」という章はありません"})}, {"links", json::array()}}.dump();
  }
};

StructuralChain::StructuralChain(const Document& document) : impl_(std::make_unique<Impl>(document)) {}
StructuralChain::~StructuralChain() = default;
const Document& StructuralChain::document() const { return impl_->d; }
const std::string& StructuralChain::answer(const std::string& id) { return impl_->text(id); }
std::string StructuralChain::why(const std::string& id) { return impl_->why(id); }

const std::vector<std::string>& structuralChapters() {
  static const std::vector<std::string> ids = [] {
    std::vector<std::string> out;
    for (const auto& c : chapters()) out.push_back(c.id);
    return out;
  }();
  return ids;
}
std::string structuralChapterTitle(const std::string& id) {
  for (const auto& c : chapters())
    if (id == c.id) return c.title;
  return id;
}

std::string chainAnswer(const Document& document, const std::string& id) { return StructuralChain(document).answer(id); }

BuildingWeight StructuralChain::groundWeight() { return impl_->groundWeight(); }
FoundationBeamAnswers StructuralChain::foundationBeamInputs() { return impl_->beamAnswers(); }
FoundationBeamAnswers foundationBeamAnswers(const Document& document) { return StructuralChain(document).foundationBeamInputs(); }

std::string structuralChecks(const Document& document) {
  StructuralChain chain(document);
  const StructuralReport report = structuralReport(document, {}, &chain);
  const auto ratioJson = [](const ReportRatio& x) {
    return json{{"part", x.part}, {"place", x.place}, {"what", x.what}, {"load", x.load}, {"ratio", x.ratio ? json(*x.ratio) : json(nullptr)}, {"state", x.state}};
  };
  const auto placed = [](const ReportRatio& x) { return x.part + (x.place.empty() ? "" : " " + x.place) + (x.what.empty() ? "" : " " + x.what) + (x.load.empty() ? "" : "（" + x.load + "）"); };
  json out = {{"notice", "参考値です（構造計算書ではありません。建築基準法への適合・建物の安全の判定ではありません）。検定比が 1 以下でも、未評価や足りない物がある間は、全体の答えは「未評価」です。"},
              {"chapters", json::array()}, {"over", json::array()}, {"missing", json::array()}, {"rows", json::array()}, {"worst", nullptr}};
  int within = 0, over = 0, open = 0;
  bool whole = true;
  std::optional<double> greatest;
  for (const auto& slot : reportSlots()) {
    const ReportAnswer* answer = nullptr;
    for (const auto& c : report.chapters)
      for (const auto& a : c.answers)
        if (c.id == slot.chapter && a.source == slot.title) answer = &a;
    if (!answer || answer->reference) continue;  // a second look at what another chapter checks
    const ReportRatio* worst = nullptr;
    int n[3] = {0, 0, 0};
    for (const auto& r : answer->ratios) {
      const bool isOver = r.state == "超える", isWithin = r.state == "以内";
      n[isWithin ? 0 : isOver ? 1 : 2] += r.state != "対象外";
      if (isOver) out["over"].push_back(ratioJson(r));
      if ((isOver || isWithin) && r.ratio && (!worst || *r.ratio > *worst->ratio || (*r.ratio == *worst->ratio && isOver))) worst = &r;
    }
    const bool done = answer->state == kReportCalculated && n[2] == 0;
    const std::string status = n[1] ? "over" : done ? "within" : "not_evaluated";
    whole = whole && done;
    within += n[0], over += n[1], open += n[2];
    json links = json::array();
    if (slot.read) links = listIn(parsedObject(slot.read(chain)), "links");
    json one = {{"id", slot.id}, {"chapter", slot.chapter}, {"title", slot.title}, {"command", slot.command.empty() ? json(nullptr) : json(slot.command)}, {"state", answer->state},
                {"status", status}, {"counts", {{"以内", n[0]}, {"超える", n[1]}, {"未評価", n[2]}}}, {"worst", worst ? ratioJson(*worst) : json(nullptr)}, {"missing", answer->missing}, {"links", links}};
    if (worst && (!greatest || *worst->ratio > *greatest)) greatest = worst->ratio, out["worst"] = ratioJson(*worst), out["worst"]["title"] = slot.title;
    std::string from, lacks;
    for (const auto& l : links)
      from += (from.empty() ? "" : "\n") + wordsIn(l, "what") + "：" + wordsIn(l, "from_title") + "から " + std::to_string(l.at("worked").get<int>()) + "・入力 " + std::to_string(l.at("given").get<int>()) +
              "・無い " + std::to_string(l.at("none").get<int>());
    for (const auto& m : answer->missing) {
      out["missing"].push_back({{"chapter", slot.id}, {"title", slot.title}, {"text", m}});
      lacks += (lacks.empty() ? "" : "\n") + m;
    }
    out["rows"].push_back({{"chapter", slot.title}, {"id", slot.id}, {"state", n[1] ? "参考値を超える" : !done ? "未評価" : answer->ratios.empty() ? "計算済み" : "参考値内"}, {"worst_ratio", worst ? json(*worst->ratio) : json(nullptr)},
                           {"worst", worst ? placed(*worst) : std::string()}, {"within", n[0]}, {"over", n[1]}, {"open", n[2]}, {"missing", lacks}, {"from", from}});
    out["chapters"].push_back(std::move(one));
  }
  // Lane struct1: a value typed in one chapter only, and another in the next: not one house.
  out["agreement"] = json::parse(report.agreement);
  for (const auto& a : out["agreement"])
    if (a.at("state") == "different") {
      whole = false;
      out["missing"].push_back({{"chapter", "agreement"}, {"title", "章どうしの照合"}, {"text", a.at("what").get<std::string>() + "が章によって違います：" + a.at("text").get<std::string>() + (a.at("unit") == "" ? "" : " " + a.at("unit").get<std::string>()) + "。どちらかの章の入力をそろえます"}});
    }
  out["status"] = over ? "over" : whole ? "within" : "not_evaluated";
  out["counts"] = {{"以内", within}, {"超える", over}, {"未評価", open}};
  return out.dump();
}

std::vector<std::string> missingWithin(const std::string& answer) {
  std::vector<std::string> out;
  std::set<std::string> told;
  const std::function<void(const json&)> look = [&](const json& j) {
    if (j.is_object())
      for (const auto& [key, value] : j.items())
        if (key == "missing" && value.is_array()) {
          for (const auto& m : value)
            if (const std::string s = m.is_string() ? m.get<std::string>() : m.is_object() ? wordsIn(m, "text") : std::string(); !s.empty() && told.insert(s).second) out.push_back(s);
        } else if (key != "links" && key != "input" && key != "inputs") look(value);
    if (j.is_array())
      for (const auto& value : j) look(value);
  };
  look(parsedObject(answer));
  return out;
}

}  // namespace sbr::doc
