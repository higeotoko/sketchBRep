// Lane mep1 (docs/lanes/mep1.md): the building services' points, tables, connections and review (Mep.h). The drawings
// are MepDrawing.cpp.
#include "sbr/doc/Mep.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <set>

#include <nlohmann/json.hpp>

#include "sbr/doc/Document.h"
#include "sbr/doc/Fixtures.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SepticTank.h"
#include "sbr/doc/PipeSleeves.h"
#include "sbr/doc/SiteDrainage.h"

namespace sbr::doc {

using json = nlohmann::json;

namespace {
bool oneLineText(const std::string& s, std::size_t max = 300) {
  return s.size() <= max && s.find_first_of("\r\n") == std::string::npos;
}
std::string attrOf(const Object& o, const char* key) {
  const auto it = o.attributes.find(key);
  return it == o.attributes.end() ? std::string() : it->second;
}
}  // namespace

// ---- the points

const std::vector<MepDeviceKind>& mepDeviceKinds() {
  // The labels are the manual's legend words where it has them (確認申請・審査マニュアル 本編 p.58 凡例: 受電点・分電盤・
  // 給湯器・排水桝・水栓); the rest are the usual names.
  static const std::vector<MepDeviceKind> kinds = {
      {"service_point", "受電点（電気の引込み）", "electrical"},
      {"power_meter", "電力量計", "electrical"},
      {"distribution_board", "分電盤", "electrical"},
      {"water_meter", "水道メーター", "plumbing"},
      {"stop_valve", "止水弁", "plumbing"},
      {"outdoor_tap", "屋外水栓（散水栓）", "plumbing"},
      {"drain_stack", "排水立て管（PS）", "plumbing"},
      {"vent_pipe", "通気管", "plumbing"},
      {"trap", "排水トラップ（器具の外）", "plumbing"},
      {"cleanout", "掃除口", "plumbing"},
      {"gas_meter", "ガスメーター", "gas"},
      {"gas_cock", "ガス栓", "gas"}};
  return kinds;
}

bool isMepDeviceKind(const std::string& kind) {
  const auto& k = mepDeviceKinds();
  return std::any_of(k.begin(), k.end(), [&](const MepDeviceKind& m) { return m.key == kind; });
}

std::string mepSystemOf(const std::string& kind) {
  for (const MepDeviceKind& m : mepDeviceKinds())
    if (m.key == kind) return m.system;
  return kind == "water_heater" || kind == "ground_tap" ? "plumbing" : std::string();  // (lane exterior3: 散水栓, ExteriorDevices.h)
}

std::string mepSystemLabel(const std::string& system) {
  if (system == "electrical") return "電気";
  if (system == "plumbing") return "給排水";
  if (system == "gas") return "ガス";
  return system;
}

double mepDeviceHeight(const std::string& kind) {
  if (kind == "distribution_board") return 1800.0;
  if (kind == "power_meter" || kind == "gas_meter") return 1500.0;
  if (kind == "gas_cock") return 600.0;
  if (kind == "outdoor_tap") return 600.0;
  return 0.0;
}

// ---- the settings

const std::vector<std::pair<std::string, std::string>>& pipeSystems() {
  static const std::vector<std::pair<std::string, std::string>> systems = {
      {"service", "引込み管"}, {"water", "給水管"}, {"hot_water", "給湯管"},
      {"drain", "排水管"},     {"vent", "通気管"},  {"gas", "ガス管"}};
  return systems;
}

std::string pipeSystemLabel(const std::string& system) {
  for (const auto& [key, label] : pipeSystems())
    if (key == system) return label;
  return system;
}

const std::vector<PlumbingSpecItem>& plumbingSpecItems() {
  // 規則第1条の3 第4項 表一（十）「配管設備の仕様書」の明示すべき事項 (e-Gov, 令和8年国土交通省令第88号 施行 2026-11-24 の版、
  // 2026-12-17 読み). The examples are the manual's 作成例 (p.59 特記事項, p.30 仕様表) words.
  static const std::vector<PlumbingSpecItem> items = {
      {"corrosion", "腐食するおそれのある部分及び当該部分の材料に応じ腐食防止のために講じた措置", "地中埋設管：防食テープにて処理"},
      {"safety_device", "圧力タンク及び給湯設備に設ける安全装置の種別", ""},
      {"backflow", "水槽、流しその他水を入れ、又は受ける設備に給水する飲料水の配管設備の水栓の開口部に講じた水の逆流防止のための措置",
       "有効な吐水口空間を確保する"},
      {"freeze", "給水管の凍結による破壊のおそれのある部分及び当該部分に講じた防凍のための措置", ""},
      {"tank_rust", "金属製の給水タンク等に講じたさび止めのための措置", ""},
      {"water_hammer", "給水管に講じたウォーターハンマー防止のための措置", "給水管にはウォーターハンマー防止措置を行う"},
      {"gas_joint", "ガス栓の金属管等への接合方法", ""},
      {"gas_overflow", "ガスが過流出した場合に自動的にガスの流出を停止することができる機構の種別", ""},
      {"trap", "排水トラップの深さ及び汚水に含まれる汚物等が付着又は沈殿しない措置",
       "排水トラップの構造は、昭50年建告第1597号 第2第3号の規定に適合すること"}};
  return items;
}

PlumbingData plumbingFromJson(const std::string& text) {
  PlumbingData d;
  const json j = json::parse(text, nullptr, false);
  if (!j.is_object()) return d;
  const auto str = [](const json& o, const char* key) {
    return o.contains(key) && o.at(key).is_string() ? o.at(key).get<std::string>() : std::string();
  };
  if (j.contains("materials") && j.at("materials").is_array())
    for (const json& r : j.at("materials")) {
      if (!r.is_object()) continue;
      d.materials.push_back({str(r, "system"), str(r, "place"), str(r, "material"), str(r, "diameter"), str(r, "measure"),
                             str(r, "source")});
    }
  if (j.contains("spec") && j.at("spec").is_object())
    for (const auto& [key, value] : j.at("spec").items())
      if (value.is_string() && !value.get<std::string>().empty()) d.spec[key] = value.get<std::string>();
  if (j.contains("electrical") && j.at("electrical").is_object()) {
    const json& e = j.at("electrical");
    d.electrical = {str(e, "supply"), str(e, "service"), str(e, "note"), str(e, "source")};
  }
  if (j.contains("drain_basis") && j.at("drain_basis").is_object()) {  // lane mep1 段 2
    const json& b = j.at("drain_basis");
    d.drainBasis.name = str(b, "name");
    d.drainBasis.source = str(b, "source");
    if (b.contains("slopes") && b.at("slopes").is_array())
      for (const json& r : b.at("slopes"))
        if (r.is_object())
          d.drainBasis.slopes.push_back({r.contains("max_diameter") && r.at("max_diameter").is_number() ? r.at("max_diameter").get<double>() : 0.0,
                                         str(r, "min_slope")});
  }
  if (j.contains("board") && j.at("board").is_object()) {  // lane refcompare5
    const json& b = j.at("board");
    d.board.main = str(b, "main");
    d.board.spare = str(b, "spare");
    if (b.contains("circuits") && b.at("circuits").is_array())
      for (const json& r : b.at("circuits"))
        if (r.is_object())
          d.board.circuits.push_back({str(r, "name"), str(r, "use"), str(r, "voltage"), str(r, "breaker"), str(r, "note"),
                                      r.contains("proposed") && r.at("proposed").is_boolean() && r.at("proposed").get<bool>()});
  }
  return d;
}

PlumbingData plumbingOf(const Document& document) { return plumbingFromJson(document.settings().plumbing); }

std::string plumbingToJson(const PlumbingData& d) {
  json j = json::object();
  if (!d.materials.empty()) {
    json rows = json::array();
    for (const PipeMaterial& r : d.materials) {
      json row{{"system", r.system}, {"material", r.material}};
      if (!r.place.empty()) row["place"] = r.place;
      if (!r.diameter.empty()) row["diameter"] = r.diameter;
      if (!r.measure.empty()) row["measure"] = r.measure;
      if (!r.source.empty()) row["source"] = r.source;
      rows.push_back(std::move(row));
    }
    j["materials"] = std::move(rows);
  }
  if (!d.spec.empty()) {
    json spec = json::object();
    for (const auto& [key, value] : d.spec) spec[key] = value;
    j["spec"] = std::move(spec);
  }
  if (!d.electrical.empty()) {
    json e = json::object();
    if (!d.electrical.supply.empty()) e["supply"] = d.electrical.supply;
    if (!d.electrical.service.empty()) e["service"] = d.electrical.service;
    if (!d.electrical.note.empty()) e["note"] = d.electrical.note;
    if (!d.electrical.source.empty()) e["source"] = d.electrical.source;
    j["electrical"] = std::move(e);
  }
  if (!d.drainBasis.empty()) {  // lane mep1 段 2
    json b = json::object();
    if (!d.drainBasis.name.empty()) b["name"] = d.drainBasis.name;
    if (!d.drainBasis.source.empty()) b["source"] = d.drainBasis.source;
    json slopes = json::array();
    for (const DrainSlopeRule& r : d.drainBasis.slopes) slopes.push_back({{"max_diameter", r.maxDiameter}, {"min_slope", r.minSlope}});
    if (!slopes.empty()) b["slopes"] = std::move(slopes);
    j["drain_basis"] = std::move(b);
  }
  if (!d.board.empty()) {  // lane refcompare5
    json b = json::object();
    if (!d.board.main.empty()) b["main"] = d.board.main;
    if (!d.board.spare.empty()) b["spare"] = d.board.spare;
    json circuits = json::array();
    for (const SwitchboardCircuit& c : d.board.circuits) {
      json row{{"name", c.name}};
      if (!c.use.empty()) row["use"] = c.use;
      if (!c.voltage.empty()) row["voltage"] = c.voltage;
      if (!c.breaker.empty()) row["breaker"] = c.breaker;
      if (!c.note.empty()) row["note"] = c.note;
      if (c.proposed) row["proposed"] = true;
      circuits.push_back(std::move(row));
    }
    if (!circuits.empty()) b["circuits"] = std::move(circuits);
    j["board"] = std::move(b);
  }
  return j.dump();
}

namespace {
Status checkPlumbing(const PlumbingData& d) {
  if (d.materials.size() > 60) return Status::failure("使用材料表は 60 行までです");
  for (std::size_t i = 0; i < d.materials.size(); ++i) {
    const PipeMaterial& r = d.materials[i];
    const std::string where = "使用材料表 " + std::to_string(i + 1) + " 行目: ";
    const auto& systems = pipeSystems();
    if (std::none_of(systems.begin(), systems.end(), [&](const auto& s) { return s.first == r.system; }))
      return Status::failure(where + "系統は service（引込み管）・water（給水管）・hot_water（給湯管）・drain（排水管）・"
                                     "vent（通気管）・gas（ガス管）のどれかです");
    if (r.material.empty()) return Status::failure(where + "材料の種別が要ります（例：硬質ポリ塩化ビニル管）");
    for (const std::string* t : {&r.place, &r.material, &r.diameter, &r.measure, &r.source})
      if (!oneLineText(*t)) return Status::failure(where + "どの欄も1行、100 字までです");
  }
  const auto& items = plumbingSpecItems();
  for (const auto& [key, value] : d.spec) {
    if (std::none_of(items.begin(), items.end(), [&](const PlumbingSpecItem& s) { return s.key == key; }))
      return Status::failure("仕様書の項目 '" + key + "' はありません（corrosion・safety_device・backflow・freeze・tank_rust・"
                             "water_hammer・gas_joint・gas_overflow・trap）");
    if (!oneLineText(value, 600)) return Status::failure("仕様書の項目は1行、200 字までです");
  }
  for (const std::string* t : {&d.electrical.supply, &d.electrical.service, &d.electrical.note, &d.electrical.source})
    if (!oneLineText(*t)) return Status::failure("電源の種類・引込み・備考・資料は1行、100 字までです");
  // Lane mep1 段 2: the drain's basis: a name and a source with any slope, each slope "1/n" for sizes up to a diameter.
  const DrainBasis& b = d.drainBasis;
  if (!oneLineText(b.name) || !oneLineText(b.source)) return Status::failure("排水の基準の名前・資料は1行、100 字までです");
  if (!b.slopes.empty() && (b.name.empty() || b.source.empty()))
    return Status::failure("排水の基準には名前と資料（どこの何の何年版か）が要ります");
  if (b.slopes.size() > 20) return Status::failure("排水の基準の勾配は 20 行までです");
  for (const DrainSlopeRule& r : b.slopes) {
    if (!(r.maxDiameter > 0 && r.maxDiameter <= 1000)) return Status::failure("排水の基準の管径は 0〜1000 mm です");
    const auto slash = r.minSlope.find('/');
    if (slash == std::string::npos || std::atof(r.minSlope.c_str()) <= 0 || std::atof(r.minSlope.c_str() + slash + 1) <= 0)
      return Status::failure("排水の基準の勾配は「1/50」の形です: " + r.minSlope);
  }
  if (d.board.circuits.size() > 100) return Status::failure("分電盤の回路は 100 までです");  // lane refcompare5
  std::set<std::string> names;
  for (const SwitchboardCircuit& c : d.board.circuits) {
    if (c.name.empty() || !names.insert(c.name).second) return Status::failure("分電盤の回路の番号が空か、同じ番号が 2 つあります: " + c.name);
    for (const std::string* t : {&c.name, &c.use, &c.voltage, &c.breaker, &c.note})
      if (!oneLineText(*t)) return Status::failure("回路の用途・電圧・ブレーカー・備考は1行、100 字までです");
  }
  if (!oneLineText(d.board.main) || !oneLineText(d.board.spare)) return Status::failure("主幹・予備回路は1行、100 字までです");
  return Status::success();
}
}  // namespace

Result<std::string> normalizePlumbing(const std::string& text) {
  const json j = json::parse(text, nullptr, false);
  if (!j.is_object()) return Result<std::string>::failure("配管設備の入力の形が違います（JSON のオブジェクト）");
  for (const auto& [key, value] : j.items())
    if (key != "materials" && key != "spec" && key != "electrical" && key != "drain_basis" && key != "board")
      return Result<std::string>::failure("配管設備の入力に '" + key + "' はありません（materials・spec・electrical・drain_basis・board）");
  const PlumbingData d = plumbingFromJson(text);
  if (const Status ok = checkPlumbing(d); !ok) return Result<std::string>::failure(ok.message());
  return Result<std::string>(plumbingToJson(d));
}

Status setPipeMaterials(Modeler& modeler, const std::vector<PipeMaterial>& rows) {
  PlumbingData d = plumbingOf(modeler.document());
  d.materials = rows;
  if (const Status ok = checkPlumbing(d); !ok) return ok;
  return modeler.setPlumbing(plumbingToJson(d), "Pipe Materials");
}

Status setPlumbingSpec(Modeler& modeler, const std::map<std::string, std::string>& items) {
  PlumbingData d = plumbingOf(modeler.document());
  for (const auto& [key, value] : items) {
    if (value.empty()) {
      const auto& all = plumbingSpecItems();
      if (std::none_of(all.begin(), all.end(), [&](const PlumbingSpecItem& s) { return s.key == key; }))
        return Status::failure("仕様書の項目 '" + key + "' はありません");
      d.spec.erase(key);
    } else {
      d.spec[key] = value;
    }
  }
  if (const Status ok = checkPlumbing(d); !ok) return ok;
  return modeler.setPlumbing(plumbingToJson(d), "Plumbing Specification");
}

Status setElectricalService(Modeler& modeler, const ElectricalService& service) {
  PlumbingData d = plumbingOf(modeler.document());
  d.electrical = service;
  if (const Status ok = checkPlumbing(d); !ok) return ok;
  return modeler.setPlumbing(plumbingToJson(d), "Electrical Service");
}

// ---- the connections

namespace {
struct Point2 {
  std::string id, kind, label, level;
  gp_Pnt at;
};

// The storeys: the floor levels ("...FL"), lowest first.
std::vector<std::pair<std::string, double>> floorsOf(const Document& document) {
  std::vector<std::pair<std::string, double>> out;
  for (const FloorLevel& l : document.settings().levels)
    if (isFloorLevelName(l.name) && l.basement != "yes") out.push_back({l.name, l.elevation});
  std::sort(out.begin(), out.end(), [](const auto& a, const auto& b) { return a.second < b.second; });
  return out;
}

// The storey a point at height z is on (the highest floor not above it, with 400 mm to spare); "" without levels.
std::string storeyAt(const std::vector<std::pair<std::string, double>>& floors, double z, int* index = nullptr) {
  std::string name;
  int at = -1;
  for (std::size_t i = 0; i < floors.size(); ++i)
    if (floors[i].second <= z + 400.0) name = floors[i].first, at = static_cast<int>(i);
  if (at < 0 && !floors.empty()) name = floors.front().first, at = 0;
  if (index) *index = at;
  return name;
}

std::vector<Point2> mepPoints(const Document& document, const std::string& kind) {
  std::vector<Point2> out;
  const auto floors = floorsOf(document);
  for (const Modeler::DeviceInfo& d : Modeler::devicesIn(document)) {
    if (d.kind != kind) continue;
    Point2 p;
    p.id = d.id;
    p.kind = d.kind;
    p.at = d.position;
    p.level = storeyAt(floors, d.position.Z());
    std::string label;
    for (const auto& [key, words] : Modeler::deviceKinds())
      if (key == kind) label = words;
    p.label = d.note.empty() ? label : label + "（" + d.note + "）";
    out.push_back(std::move(p));
  }
  return out;
}

double planDistance(const gp_Pnt& a, double x, double y) { return std::hypot(a.X() - x, a.Y() - y); }

bool defaultHot(const std::string& kind) { return kind == "unit_bath" || kind == "washbasin" || kind == "kitchen"; }

DrainTarget basinTarget(const DrainBasin& b) {
  DrainTarget t;
  t.key = "basin:" + std::to_string(b.number);
  t.name = b.name;
  return t;
}
}  // namespace

std::vector<DrainBasin> drainBasins(const Document& document) {
  std::vector<DrainBasin> out;
  const SiteDrainage site = siteDrainageOf(document);
  std::map<std::string, int> counts;
  for (std::size_t i = 0; i < site.points.size(); ++i) {
    const DrainagePoint& p = site.points[i];
    if (p.kind == "rain_basin" || p.kind == "downspout") continue;  // the rain's (lane auditfix1, 審査 A-7: a 竪樋 is no basin)
    DrainBasin b;
    b.number = static_cast<int>(i) + 1;
    b.kind = p.kind;
    b.at = p.at;
    const int n = ++counts[p.kind];
    b.name = drainagePointName(p.kind) + " " + (p.name.empty() ? "No." + std::to_string(n) : p.name);
    out.push_back(std::move(b));
  }
  return out;
}

std::map<int, int> drainBasinsDownstream(const Document& document) {
  std::map<int, int> out;
  const auto basins = drainBasins(document);
  constexpr double kOnPipe = 400.0;  // as a run's end joins what is within 400 mm (addPipeRun)
  for (const DrainageRoute& route : siteDrainageOf(document).routes) {
    if (route.kind != "sewage" && route.kind != "combined") continue;
    std::vector<std::pair<double, const DrainBasin*>> along;  // how far down the pipe each basin on it is
    for (const DrainBasin& b : basins) {
      double run = 0, best = kOnPipe, at = -1;
      for (std::size_t i = 0; i + 1 < route.points.size(); ++i) {
        const auto &p = route.points[i], &q = route.points[i + 1];
        const double dx = q[0] - p[0], dy = q[1] - p[1], l = std::hypot(dx, dy);
        if (l < 1e-6) continue;
        const double t = std::clamp(((b.at[0] - p[0]) * dx + (b.at[1] - p[1]) * dy) / (l * l), 0.0, 1.0);
        if (const double d = std::hypot(b.at[0] - p[0] - dx * t, b.at[1] - p[1] - dy * t); d < best) best = d, at = run + t * l;
        run += l;
      }
      if (at >= 0) along.push_back({at, &b});
    }
    std::sort(along.begin(), along.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    for (std::size_t i = 0; i + 1 < along.size(); ++i) {
      const int from = along[i].second->number, to = along[i + 1].second->number;
      if (along[i].second->kind == "public_basin" || out.count(from)) continue;
      bool round = false;  // pipes drawn against each other: no basin runs back to itself
      for (int k = to; !round && out.count(k); k = out.at(k)) round = out.at(k) == from;
      if (!round) out[from] = to;
    }
  }
  return out;
}

std::vector<FixturePlumbing> fixturePlumbing(const Document& document) {
  std::vector<FixturePlumbing> out;
  const auto floors = floorsOf(document);
  const auto basins = drainBasins(document);
  // The basins a fixture drains to by itself: the 汚水ます first (a fixture is not put straight on the public basin when
  // the site has its own basins).
  std::vector<DrainBasin> own;
  for (const DrainBasin& b : basins)
    if (b.kind == "sewage_basin") own.push_back(b);
  if (own.empty()) own = basins;
  const auto stacks = mepPoints(document, "drain_stack");
  const bool heater = !mepPoints(document, "water_heater").empty();
  std::map<ObjectId, FixtureCheck> checks;
  for (const FixtureCheck& c : fixtureChecks(document)) checks[c.fixture] = c;
  for (const FixtureInfo& f : fixturesIn(document)) {
    const Object* o = document.find(f.id);
    if (!o) continue;
    FixturePlumbing p;
    p.id = f.id;
    p.kind = f.kind;
    p.label = fixtureKindLabel(f.kind);
    p.position = f.position;
    p.at = f.plumbingPoint();
    p.outline = f.outline();
    p.details = fixtureDetails(document, f);
    int storey = 0;
    p.level = storeyAt(floors, f.position.Z(), &storey);
    if (const auto c = checks.find(f.id); c != checks.end()) {
      p.room = c->second.roomName;
      if (!c->second.roomLevel.empty()) p.level = c->second.roomLevel;
    }
    const std::string hot = attrOf(*o, "mep_hot");
    p.hotGiven = hot == "yes" || hot == "no";
    p.hot = p.hotGiven ? hot == "yes" : defaultHot(f.kind);
    p.reheat = f.kind == "unit_bath" && heater;
    const std::string given = attrOf(*o, "mep_drain_to");
    if (!given.empty()) {
      p.drain.given = true;
      if (given.rfind("basin:", 0) == 0) {
        const int n = std::atoi(given.c_str() + 6);
        const auto b = std::find_if(basins.begin(), basins.end(), [&](const DrainBasin& x) { return x.number == n; });
        if (b != basins.end()) p.drain = basinTarget(*b), p.drain.given = true;
        else p.drain.missing = true;
      } else {
        const auto s = std::find_if(stacks.begin(), stacks.end(), [&](const Point2& x) { return x.id == given; });
        if (s != stacks.end()) {
          p.drain.key = s->id;
          p.drain.name = s->label;
          p.drain.stack = true;
        } else {
          p.drain.missing = true;
        }
      }
    } else if (storey > 0 && !stacks.empty()) {
      // An upper storey's fixture: down the nearest drain stack.
      const auto s = std::min_element(stacks.begin(), stacks.end(), [&](const Point2& a, const Point2& b) {
        return planDistance(f.position, a.at.X(), a.at.Y()) < planDistance(f.position, b.at.X(), b.at.Y());
      });
      p.drain.key = s->id;
      p.drain.name = s->label;
      p.drain.stack = true;
    } else if (!own.empty()) {
      const auto b = std::min_element(own.begin(), own.end(), [&](const DrainBasin& a, const DrainBasin& c) {
        return planDistance(f.position, a.at[0], a.at[1]) < planDistance(f.position, c.at[0], c.at[1]);
      });
      p.drain = basinTarget(*b);
    }
    out.push_back(std::move(p));
  }
  return out;
}

Status setFixturePlumbing(Modeler& modeler, const ObjectId& fixture, const std::optional<std::string>& drainTo,
                          const std::optional<std::string>& hot) {
  const Object* o = modeler.document().find(fixture);
  if (!o || !isFixture(*o)) return Status::failure("衛生器具ではありません: " + fixture);
  std::string drain = attrOf(*o, "mep_drain_to"), hotValue = attrOf(*o, "mep_hot");
  if (drainTo) {
    if (*drainTo == "auto" || drainTo->empty()) {
      drain.clear();
    } else if (drainTo->rfind("basin:", 0) == 0) {
      const int n = std::atoi(drainTo->c_str() + 6);
      const auto basins = drainBasins(modeler.document());
      if (std::none_of(basins.begin(), basins.end(), [&](const DrainBasin& b) { return b.number == n; }))
        return Status::failure("排水の行き先 '" + *drainTo + "' のますがありません（汚水ます・公共ます・マンホールの番号。雨水ますは選べません）");
      drain = *drainTo;
    } else {
      const auto stacks = mepPoints(modeler.document(), "drain_stack");
      if (std::none_of(stacks.begin(), stacks.end(), [&](const Point2& s) { return s.id == *drainTo; }))
        return Status::failure("排水の行き先は auto・basin:番号・排水立て管の id のどれかです: " + *drainTo);
      drain = *drainTo;
    }
  }
  if (hot) {
    if (*hot == "auto" || hot->empty()) hotValue.clear();
    else if (*hot == "yes" || *hot == "no") hotValue = *hot;
    else return Status::failure("給湯は auto・yes・no のどれかです");
  }
  if (drain == attrOf(*o, "mep_drain_to") && hotValue == attrOf(*o, "mep_hot")) return Status::success();
  modeler.history().beginGroup("Fixture Plumbing");
  if (const Status ok = modeler.setAttribute({fixture}, "mep_drain_to", drain); !ok) {
    modeler.history().abortGroup();
    return ok;
  }
  if (const Status ok = modeler.setAttribute({fixture}, "mep_hot", hotValue); !ok) {
    modeler.history().abortGroup();
    return ok;
  }
  modeler.history().endGroup();
  return Status::success();
}

// ---- the system

std::vector<ObjectId> gasHeaters(const Document& document) {
  std::string all;
  const json outline = json::parse(document.settings().projectOutline, nullptr, false);
  if (outline.is_object() && outline.contains("supply_hot_water") && outline.at("supply_hot_water").is_string()) all = outline.at("supply_hot_water").get<std::string>();
  for (const auto& e : Modeler::equipmentOf(document))
    if (e.kind == "hot_water") all += "\n" + e.name;
  const auto gas = [](const std::string& words) {
    const auto has = [&](const char* w) { return words.find(w) != std::string::npos; };
    return (has("ガス") || has("ｶﾞｽ")) && (has("ハイブリッド") || !(has("エコキュート") || has("ヒートポンプ") || has("電気温水")));
  };
  std::vector<ObjectId> out;
  for (const Modeler::DeviceInfo& d : Modeler::devicesIn(document))
    if (d.kind == "water_heater" && (gas(d.note) || (d.note.find("電気") == std::string::npos && gas(all)))) out.push_back(d.id);
  return out;
}

PlumbingSystem plumbingSystem(const Document& document) {
  PlumbingSystem s;
  const auto fixtures = fixturePlumbing(document);
  const auto meters = mepPoints(document, "water_meter");
  const auto valves = mepPoints(document, "stop_valve");
  const auto heaters = mepPoints(document, "water_heater");
  auto taps = mepPoints(document, "outdoor_tap");
  for (auto& t : mepPoints(document, "ground_tap")) taps.push_back(std::move(t));  // lane codereview16: 散水栓 (lane exterior3)
  const auto fixtureName = [](const FixturePlumbing& f) {
    std::string name = f.label;
    if (!f.room.empty()) name += "（" + (f.level.empty() ? std::string() : f.level + " ") + f.room + "）";
    else if (!f.level.empty()) name += "（" + f.level + "）";
    return name;
  };
  // The supply.
  if (!fixtures.empty() || !meters.empty() || !valves.empty() || !taps.empty()) {
    s.supply.push_back({"main", "", "main", "水道本管（配水管）から引込み", "", false});
    std::string parent = "main";
    for (const Point2& m : meters) {
      s.supply.push_back({m.id, parent, "meter", m.label, m.level, false});
    }
    if (!meters.empty()) parent = meters.front().id;
    else s.notes.push_back("水道メーターが未入力です（設備 ▸ 水道メーター）");
    for (const Point2& v : valves) s.supply.push_back({v.id, parent, "stop_valve", v.label, v.level, false});
    if (!valves.empty()) parent = valves.front().id;
    else s.notes.push_back("給水管の止水弁の位置が未入力です（表一（十）系統図「給水管の止水弁の位置」）");
    std::string hotParent;
    for (const Point2& h : heaters) s.supply.push_back({h.id, parent, "heater", h.label, h.level, false});
    if (!heaters.empty()) hotParent = heaters.front().id;
    for (const Point2& t : taps) s.supply.push_back({t.id, parent, "tap", t.label, t.level, false});
    for (const FixturePlumbing& f : fixtures) {
      s.supply.push_back({f.id + "#cold", parent, "fixture", fixtureName(f) + " 給水", "", false});
      if (f.hot) {
        if (hotParent.empty()) {
          s.supply.push_back({f.id + "#hot", "", "fixture", fixtureName(f) + " 給湯", "給湯器が未入力", true});
        } else {
          s.supply.push_back({f.id + "#hot", hotParent, "fixture", fixtureName(f) + (f.reheat ? " 給湯・追焚き" : " 給湯"), "", true});
        }
      }
    }
    if (hotParent.empty() && std::any_of(fixtures.begin(), fixtures.end(), [](const FixturePlumbing& f) { return f.hot; }))
      s.notes.push_back("給湯する器具がありますが、給湯器が未入力です（機器 ▸ 給湯器）");
  }
  // The drain: from the root (the end it connects to) down to the fixtures.
  const SiteDrainage site = siteDrainageOf(document);
  const auto basins = drainBasins(document);
  const auto stacks = mepPoints(document, "drain_stack");
  const bool publicBasin = std::any_of(basins.begin(), basins.end(), [](const DrainBasin& b) { return b.kind == "public_basin"; });
  // Lane septic: with a septic tank the sewage ends there and its treated water goes where the person said.
  const bool septic = sewageDisposalOf(document) == "septic";
  if (septic) {
    if (!site.septicTanks.empty()) {
      const SepticTank& t = site.septicTanks.front();
      s.end = septicTankLabel(t, 0, static_cast<int>(site.septicTanks.size())) + "（放流先：" +
              (t.discharge.empty() ? std::string("未入力") : t.discharge) + "）";
    }
  } else if (!site.sewers.empty()) {
    s.end = site.sewers.front().label.empty() ? "公共下水道" : site.sewers.front().label;
  } else if (publicBasin) {
    s.end = "公共下水道（公共ますから）";
  }
  if (!fixtures.empty() || !basins.empty() || !stacks.empty() || (septic && !site.septicTanks.empty())) {
    s.drain.push_back({"end", "", septic ? "septic" : "sewer", s.end.empty() ? "末端の連結先（未入力）" : s.end, "", false});
    if (s.end.empty())
      s.notes.push_back(septic ? "浄化槽の位置が未入力です（敷地の排水：浄化槽）"
                               : "配管設備の末端の連結先が未入力です（敷地の排水：公共ます・公共下水道、または浄化槽）");
    else if (septic && site.septicTanks.front().discharge.empty())
      s.notes.push_back("浄化槽の放流先又は放流方法が未入力です（表一（四）配置図）");
    std::string top = "end";
    for (const DrainBasin& b : basins)
      if (b.kind == "public_basin") {
        s.drain.push_back({"basin:" + std::to_string(b.number), "end", "basin", b.name, "", false});
        top = "basin:" + std::to_string(b.number);
      }
    // Lane auditfix2 (審査の目 B-14): each basin runs to the next one down its 汚水管 as the 配置図 draws it (they were all put
    // on the 公共ます side by side); one on no pipe, to the end.
    const auto next = drainBasinsDownstream(document);
    for (const DrainBasin& b : basins)
      if (b.kind != "public_basin") {
        const auto to = next.find(b.number);
        s.drain.push_back({"basin:" + std::to_string(b.number), to == next.end() ? top : "basin:" + std::to_string(to->second), "basin", b.name, "", false});
      }
    // A stack goes down to the nearest basin of the site's own.
    for (const Point2& st : stacks) {
      std::string to = top;
      double best = std::numeric_limits<double>::max();
      for (const DrainBasin& b : basins)
        if (b.kind == "sewage_basin")
          if (const double d = planDistance(st.at, b.at[0], b.at[1]); d < best) best = d, to = "basin:" + std::to_string(b.number);
      s.drain.push_back({st.id, to, "stack", st.label, st.level, false});
    }
    int unconnected = 0;
    for (const FixturePlumbing& f : fixtures) {
      std::string note;
      if (f.drain.missing) note = "選んだ行き先がありません";
      else if (f.drain.key.empty()) note = "行き先が未入力";
      if (!note.empty()) ++unconnected;
      s.drain.push_back({f.id + "#drain", f.drain.key.empty() ? "" : f.drain.key, "fixture",
                         fixtureName(f) + " 排水（器具トラップ）", note, false});
    }
    if (unconnected > 0)
      s.notes.push_back(std::to_string(unconnected) + " 個の器具の排水の行き先が決まりません（敷地の排水の汚水ますも、"
                        "器具ごとの行き先も 未入力）");
    // The vents, traps and cleanouts placed: by the nearest stack or fixture.
    for (const char* kind : {"vent_pipe", "trap", "cleanout"})
      for (const Point2& p : mepPoints(document, kind)) {
        std::string to, toName;
        double best = std::numeric_limits<double>::max();
        for (const Point2& st : stacks)
          if (const double d = planDistance(p.at, st.at.X(), st.at.Y()); d < best) best = d, to = st.id;
        for (const FixturePlumbing& f : fixtures)
          if (const double d = planDistance(p.at, f.position.X(), f.position.Y()); d < best)
            best = d, to = f.id + "#drain";
        s.drain.push_back({p.id, to, kind, p.label, p.level, false});
      }
    if (mepPoints(document, "vent_pipe").empty() && !fixtures.empty())
      s.notes.push_back("通気管の位置が未入力です（表一（十）系統図「排水トラップ、通気管等の位置」。器具トラップは器具に含む）");
  }
  // Lane auditfix1 (審査 A-7; 規則第1条の3 第4項 表一（十）系統図「配管設備の末端の連結先」): the rain's own way, as the site plan has it.
  if (!s.drain.empty() && !site.empty())
    if (const RainRoute rain = rainRoute(document); rain.roofs) {
      // Together, not one by one: which 竪樋 runs to which ます is not in the model.
      const auto many = [](const char* what, int n) { return std::string(what) + (n > 0 ? "（" + std::to_string(n) + " か所）" : " 未入力"); };
      s.rain.push_back({"rain_end", "", "main", "雨水の放流先：" + (rain.outlet.empty() ? std::string("未入力") : rain.outlet), "", false});
      if (!rain.basinsAreOutlet())  // lane sheeteyes1: the 浸透ます were drawn twice, as the ます and as where they drain to
        s.rain.push_back({"rain_basin", "rain_end", "basin", many("雨水ます", rain.basins), "", false});
      s.rain.push_back({"downspout", rain.basinsAreOutlet() ? "rain_end" : "rain_basin", "drain", many("竪樋", rain.downspouts), "", false});
    }
  // base504: a gas 給湯器 with no gas to it on the sheets.
  if (const auto burning = gasHeaters(document); !burning.empty()) {
    if (mepPoints(document, "gas_meter").empty()) {
      s.notes.push_back("給湯器はガスですが、ガスメーターの位置が未入力です（設備 ▸ ガスメーター）");
    } else {
      bool any = false, reached = false;
      for (const PipeRun& r : pipeRunsIn(document)) {
        if (r.system != "gas") continue;
        any = true;
        for (const ObjectId& id : burning) reached = reached || r.from == id || r.to == id;
      }
      if (any && !reached) s.notes.push_back("給湯器はガスですが、給湯器へのガス管の経路が未入力です（配管の経路の案で足せます）");
    }
  }
  // The electricity.
  const auto service = mepPoints(document, "service_point");
  const auto power = mepPoints(document, "power_meter");
  const auto boards = mepPoints(document, "distribution_board");
  const PlumbingData given = plumbingOf(document);
  if (!service.empty() || !power.empty() || !boards.empty() || !given.electrical.empty()) {
    std::string parent;
    std::string root = "配電線（電気事業者）";
    if (!given.electrical.service.empty()) root += "　" + given.electrical.service;
    s.electrical.push_back({"grid", "", "main", root, "", false});
    parent = "grid";
    for (const Point2& p : service) s.electrical.push_back({p.id, "grid", "service", p.label, p.level, false});
    if (!service.empty()) parent = service.front().id;
    for (const Point2& p : power) s.electrical.push_back({p.id, parent, "meter", p.label, p.level, false});
    if (!power.empty()) parent = power.front().id;
    for (const Point2& p : boards)
      s.electrical.push_back({p.id, parent, "board", p.label,
                              given.electrical.supply.empty() ? "電源の種類 未入力" : given.electrical.supply, false});
    if (given.electrical.supply.empty()) s.notes.push_back("常用の電源の種類が未入力です（例：単相3線式 100V/200V）");
    if (boards.empty()) s.notes.push_back("分電盤の位置が未入力です（設備 ▸ 分電盤）");
  }
  return s;
}

// ---- the review

std::vector<MepReviewRow> mepReview(const Document& document) {
  std::vector<MepReviewRow> out;
  const PlumbingData given = plumbingOf(document);
  const auto basins = drainBasins(document);
  const auto fixtures = fixturePlumbing(document);
  const PlumbingSystem system = plumbingSystem(document);
  const auto count = [&](const char* kind) { return mepPoints(document, kind).size(); };
  const std::string plan = "給排水衛生・電気設備図（各階）";
  // 11-1 排水ますの位置 (表一（三）配置図, the manual's checklist: 配置図から転記).
  {
    MepReviewRow r{"11-1", "排水ます及び公共下水道の位置", "配置図・" + plan, "", ""};
    const bool sewer = !siteDrainageOf(document).sewers.empty();
    const bool septic = sewageDisposalOf(document) == "septic";  // lane septic
    if (basins.empty()) r.state = "未入力", r.details = "敷地の排水（set_site_drainage）に汚水ます・公共ますを入れる";
    else if (septic)
      r.state = "入力済み", r.details = std::to_string(basins.size()) + " 個のます。汚水は浄化槽へ（公共下水道の位置は表一（三）"
                                       "＝法第31条第1項の便所の行。浄化槽の位置・放流先は下の表一（四）の行）";
    else if (!sewer && std::none_of(basins.begin(), basins.end(), [](const DrainBasin& b) { return b.kind == "public_basin"; }))
      r.state = "入力不足", r.details = "ますはあるが、公共ます・公共下水道が無い";
    else r.state = "入力済み", r.details = std::to_string(basins.size()) + " 個のます";
    out.push_back(r);
  }
  // 11-2 常用の電源の種類及び位置 (表一（五）各階平面図).
  {
    MepReviewRow r{"11-2", "常用の電源の種類及び位置", plan, "", ""};
    const bool kind = !given.electrical.supply.empty();
    const bool place = count("service_point") + count("distribution_board") > 0;
    r.state = kind && place ? "入力済み" : kind || place ? "入力不足" : "未入力";
    r.details = std::string("種類：") + (kind ? given.electrical.supply : "未入力") + "／位置（受電点・分電盤）：" +
                (place ? std::to_string(count("service_point") + count("distribution_board")) + " 個" : "未入力");
    out.push_back(r);
  }
  // 11-3 配管設備の種類、配置及び構造.
  {
    MepReviewRow r{"11-3", "配管設備の種類、配置及び構造", plan + "・" + kPlumbingSystemTitle, "", ""};
    if (fixtures.empty()) {
      r.state = "未入力", r.details = "衛生器具が置かれていません";
    } else {
      // Lane mep1 段 2: with the drain's and the water's runs drawn, the plans show the pipes' kind and place.
      std::set<std::string> drawn;
      for (const PipeRun& run : serviceRunsIn(document)) drawn.insert(run.system);
      if (drawn.count("drain") && drawn.count("water")) {
        r.state = "入力済み";
        r.details = std::to_string(fixtures.size()) + " 個の器具、経路 " + std::to_string(serviceRunsIn(document).size()) +
                    " 本（系統ごとの線種・管径・勾配）";
      } else {
        r.state = "要確認";
        r.details = std::to_string(fixtures.size()) + " 個の器具と点の位置・系統（接続の関係）まで。排水・給水の経路が未入力"
                    "（設備 ▸ 経路の案を出す）";
      }
    }
    out.push_back(r);
  }
  // Lane detailrest3: the pipes drawn against the structure.
  if (const auto runs = serviceRunsIn(document); std::any_of(runs.begin(), runs.end(), [](const PipeRun& r) { return r.system != "power"; })) {
    const auto clashes = pipeClashes(document);
    // Lanes codereview15, drawfix2: the sleeves with their diameter and bars given are no more in the table: told by their count.
    const PipeSleeves holes = pipeSleeves(document);
    const auto given = std::count_if(holes.sleeves.begin(), holes.sleeves.end(), [](const PipeSleeve& s) { return s.decided(); });
    const std::string told = given ? "基礎のスリーブを入力済み " + std::to_string(given) + " か所" : std::string();
    out.push_back({"", "配管と、基礎の立上り・柱・梁・耐力壁の当たり", "設備図（実施図）・" + std::string(kPipeClashTitle), clashes.empty() && !given ? "未評価" : "要確認",
                   clashes.empty() && given ? told + "。ほかに当たる所は見つからなかった（保温材・継手は見ていない）。通してよいかは構造の設計者が決める"
                   : clashes.empty() ? "描いた配管の道筋に、当たる所は見つからなかった（保温材・継手は見ていない）"
                                   : std::to_string(clashes.size()) + " か所" + (given ? "（ほかに" + told + "）" : "") + "：" + pipeClashSummary(clashes, 12) + "。通してよいかは構造の設計者が決める。道は自動では変えない"});
  }
  // 11-4 配管設備の末端の連結先.
  {
    MepReviewRow r{"11-4", "配管設備の末端の連結先", kPlumbingSystemTitle, "", ""};
    const int open = static_cast<int>(std::count_if(fixtures.begin(), fixtures.end(),
                                                    [](const FixturePlumbing& f) { return f.drain.key.empty(); }));
    const SiteDrainage site = siteDrainageOf(document);
    if (system.end.empty()) r.state = fixtures.empty() ? "未入力" : "入力不足", r.details = "公共ます・公共下水道（または浄化槽）が未入力";
    else if (sewageDisposalOf(document) == "septic" && site.septicTanks.front().discharge.empty())  // lane septic
      r.state = "入力不足", r.details = "浄化槽の放流先又は放流方法が未入力";
    else if (open > 0) r.state = "入力不足", r.details = std::to_string(open) + " 個の器具の行き先が決まらない";
    else r.state = "入力済み", r.details = system.end;
    out.push_back(r);
  }
  // 系統図: 給水管の止水弁の位置.
  {
    MepReviewRow r{"", "給水管の止水弁の位置", kPlumbingSystemTitle + std::string("・") + plan, "", ""};
    r.state = count("stop_valve") > 0 ? "入力済み" : "未入力";
    r.details = count("stop_valve") > 0 ? std::to_string(count("stop_valve")) + " 個" : "設備 ▸ 止水弁 で置く";
    out.push_back(r);
  }
  // 11-5 排水トラップ、阻集器及び通気管の位置.
  {
    MepReviewRow r{"11-5", "排水トラップ、阻集器及び通気管の位置", kPlumbingSystemTitle + std::string("・") + plan, "", ""};
    const bool vent = count("vent_pipe") > 0;
    r.state = vent ? "入力済み" : fixtures.empty() ? "未入力" : "入力不足";
    r.details = std::string("通気管：") + (vent ? std::to_string(count("vent_pipe")) + " 個" : "未入力") +
                "／排水トラップ：器具トラップは器具の位置（器具の外のトラップは " + std::to_string(count("trap")) +
                " 個）／阻集器：住宅では通常なし（あれば構造詳細図）";
    out.push_back(r);
  }
  // Lane septic: the sewage's end: the choice of public sewer or septic tank, and the tank's rows (表一（四）).
  for (MepReviewRow& row : septicReview(document)) out.push_back(std::move(row));
  // 防火区画等の貫通 (表一（十）各階平面図・断面図・系統図).
  out.push_back({"", "給水管、配電管その他の管が防火区画等を貫通する部分の位置及び構造", plan, "未評価",
                 "区画の貫通は見ていない。区画の無い住宅では該当しない"});
  // 配管設備の使用材料表.
  {
    MepReviewRow r{"", "配管設備に用いる材料の種別", kPipeMaterialTitle, "", ""};
    std::set<std::string> systems;
    for (const PipeMaterial& m : given.materials) systems.insert(m.system);
    const bool basic = systems.count("water") && systems.count("drain");
    r.state = given.materials.empty() ? "未入力" : basic ? "入力済み" : "入力不足";
    r.details = given.materials.empty() ? "set_pipe_materials・配管設備の画面で入れる"
                                        : std::to_string(given.materials.size()) + " 行" + (basic ? "" : "（給水管・排水管の行が要る）");
    for (const PipeMaterialMatch& m : pipeMaterialMatches(document)) {  // lane tablefix 8
      if (m.state == "食い違い") r.state = "要確認";
      if (!m.text.empty()) r.details += "。" + m.text;
    }
    out.push_back(r);
  }
  // 配管設備の仕様書.
  {
    MepReviewRow r{"", "配管設備の仕様書（表一（十）の 9 項目）", kPlumbingSpecTitle, "", ""};
    const std::size_t n = given.spec.size();
    r.state = n == 0 ? "未入力" : n < plumbingSpecItems().size() ? "入力不足" : "入力済み";
    r.details = std::to_string(n) + " / " + std::to_string(plumbingSpecItems().size()) +
                " 項目（該当しない項目は「該当なし（理由）」と書く）";
    out.push_back(r);
  }
  // 排水の容量・傾斜の計算書.
  {  // Lane mep1 段 2: against the basis the person gives (the law and 昭50建告第1597号 give no figure).
    MepReviewRow r{"", "排水のための配管設備の容量及び傾斜並びにそれらの算出方法", kDrainCalcTitle, "", ""};
    const auto rows = drainCalculation(document);
    const auto count = [&](const char* state) {
      return std::count_if(rows.begin(), rows.end(), [&](const DrainCalcRow& c) { return c.state == state; });
    };
    if (rows.empty()) r.state = "未入力", r.details = "排水の経路が未入力";
    else if (drainBasisOf(document).slopes.empty())
      r.state = "未評価", r.details = "算出の基準が未入力（政令・告示に数値なし。set_drain_basis で採る基準と資料を入れる）";
    else if (count("入力した基準より緩い") > 0) r.state = "要確認", r.details = std::to_string(count("入力した基準より緩い")) + " 区間が基準より緩い";
    else if (count("未入力") + count("未評価") > 0)
      r.state = "入力不足", r.details = std::to_string(count("未入力") + count("未評価")) + " 区間の管径・勾配が未入力か基準の範囲外";
    else r.state = "入力済み", r.details = std::to_string(rows.size()) + " 区間とも入力した基準の値内（容量は比べていない）";
    out.push_back(r);
  }
  // 電気設備の構造詳細図.
  {
    MepReviewRow r{"", "受電設備の電気配線の状況", kElectricalDetailTitle, "", ""};
    const bool any = count("service_point") + count("power_meter") + count("distribution_board") > 0;
    r.state = any && !given.electrical.supply.empty() ? "入力済み" : any || !given.electrical.empty() ? "入力不足" : "未入力";
    r.details = "受電点 " + std::to_string(count("service_point")) + "・電力量計 " + std::to_string(count("power_meter")) +
                "・分電盤 " + std::to_string(count("distribution_board")) + "（予備電源・非常用の照明は住宅では通常なし）";
    out.push_back(r);
  }
  // ガス栓の位置 (表一（十）各階平面図), only when there is gas.
  if (count("gas_meter") + count("gas_cock") > 0)
    out.push_back({"", "ガス栓及びガス漏れ警報設備の位置", plan, count("gas_cock") > 0 ? "入力済み" : "入力不足",
                   "ガス栓 " + std::to_string(count("gas_cock")) + " 個（ガス漏れ警報設備は 3 階以上の共同住宅等。2 階建ての住宅は通常なし）"});
  return out;
}

double mepPlanLowest(const Document& document, double cutZ, double depth) {
  const double seen = cutZ - (depth > 0 ? depth : 1500.0);
  bool below = false, any = false;
  for (const FloorLevel& l : document.settings().levels)
    if (isFloorLevelName(l.name)) any = true, below |= l.elevation < seen - 100.0;
  return any && !below ? -1e9 : seen;
}

bool hasMepInput(const Document& document) {
  if (!plumbingOf(document).empty()) return true;
  if (const SiteDrainage site = siteDrainageOf(document); site.disposal == "septic" || !site.septicTanks.empty()) return true;
  Document::readsDevices();
  for (const Object& o : document.objects())
    if (isFixture(o) || (attrOf(o, "kind") == "device" && isMepDeviceKind(attrOf(o, "device")))) return true;
  return false;
}

std::string plumbingInfoJson(const Document& document) {
  const PlumbingData d = plumbingOf(document);
  json out = json::parse(plumbingToJson(d));
  if (!out.contains("materials")) out["materials"] = json::array();
  if (!out.contains("spec")) out["spec"] = json::object();
  if (!out.contains("electrical")) out["electrical"] = json::object();
  json items = json::array();
  for (const PlumbingSpecItem& i : plumbingSpecItems()) {
    const auto it = d.spec.find(i.key);
    items.push_back({{"key", i.key}, {"words", i.words}, {"value", it == d.spec.end() ? json(nullptr) : json(it->second)},
                     {"example", i.example}});
  }
  out["spec_items"] = std::move(items);
  json fixtures = json::array();
  const auto outlet = [](const FixtureOutlet& o, const std::optional<gp_Pnt>& at, bool tap) {  // lane refcompare5
    if (o.empty()) return json(nullptr);
    const auto mm = [](const std::optional<double>& v) { return v ? json(*v) : json(nullptr); };
    json j = {{"side_mm", mm(o.side)}, {"back_mm", mm(o.back)}};
    if (tap) j["height_mm"] = mm(o.height);
    j["at"] = at ? json::array({at->X(), at->Y()}) : json(nullptr);
    return j;
  };
  for (const FixturePlumbing& f : fixturePlumbing(document))
    fixtures.push_back({{"id", f.id}, {"kind", f.kind}, {"label", f.label}, {"room", f.room}, {"level", f.level},
                        {"hot", f.hot}, {"hot_given", f.hotGiven}, {"reheat", f.reheat},
                        {"drain_to", f.drain.key.empty() ? json(nullptr) : json(f.drain.key)},
                        {"drain_name", f.drain.name}, {"drain_given", f.drain.given}, {"drain_missing", f.drain.missing},
                        {"reheat_outlet", outlet(f.details.reheat, f.details.reheatAt, true)},  // lane detailrest3
                        {"tap", outlet(f.details.tap, f.details.tapAt, true)}, {"drain", outlet(f.details.drain, f.details.drainAt, false)},
                        {"position_source", f.details.positionSource}, {"positions_for_other_product", f.details.positionsForOther}});
  out["fixtures"] = std::move(fixtures);
  json basins = json::array();
  for (const DrainBasin& b : drainBasins(document))
    basins.push_back({{"key", "basin:" + std::to_string(b.number)}, {"kind", b.kind}, {"name", b.name}, {"at", b.at}});
  out["basins"] = std::move(basins);
  const PlumbingSystem s = plumbingSystem(document);
  const auto nodes = [](const std::vector<SystemNode>& list) {
    json a = json::array();
    for (const SystemNode& n : list)
      a.push_back({{"id", n.id}, {"parent", n.parent}, {"kind", n.kind}, {"label", n.label}, {"note", n.note}, {"hot", n.hot}});
    return a;
  };
  out["system"] = {{"supply", nodes(s.supply)}, {"drain", nodes(s.drain)}, {"rain", nodes(s.rain)}, {"electrical", nodes(s.electrical)},
                   {"end", s.end}, {"notes", s.notes}};
  json kinds = json::array();
  for (const MepDeviceKind& k : mepDeviceKinds())
    kinds.push_back({{"kind", k.key}, {"label", k.label}, {"system", k.system}});
  out["point_kinds"] = std::move(kinds);
  json systems = json::array();
  for (const auto& [key, label] : pipeSystems()) systems.push_back({{"key", key}, {"label", label}});
  out["pipe_systems"] = std::move(systems);
  out["septic"] = json::parse(septicInfoJson(document));  // lane septic
  return out.dump();
}

std::string mepReviewJson(const Document& document) {
  json rows = json::array();
  for (const MepReviewRow& r : mepReview(document))
    rows.push_back({{"number", r.number}, {"item", r.item}, {"drawing", r.drawing}, {"state", r.state}, {"details", r.details}});
  return json{{"rows", rows},
              {"basis", "建築基準法施行規則 第1条の3 第4項 表一（三）（五）（十）（e-Gov、2026-11-24 施行の版、2026-12-17 確認）、"
                        "同 表一（四）（十八）と施行令 第32条（浄化槽。2026-12-20 確認）、"
                        "国土交通省「確認申請・審査マニュアル 本編」（11）給排水衛生・電気設備図 チェックリスト 11-1〜11-5"},
              {"note", "入力の有無だけを言います。設計の適否・審査の合否ではありません"}}
      .dump();
}

}  // namespace sbr::doc
