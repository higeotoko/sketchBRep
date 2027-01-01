// Lane sheetnotes (docs/lanes/sheetnotes.md): the drawings' and tables' missing words. See sbr/doc/SheetNotes.h.
#include "sbr/doc/HouseWords.h"  // lane housefix2
#include "GroundWork.h"  // lane permitreview2
#include "sbr/doc/FoundationGround.h"
#include "sbr/doc/SheetNotes.h"
#include "sbr/doc/SlopedCeiling.h"  // lane refcompare1
#include "sbr/doc/FoundationInsulation.h"  // lane energyfix

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <limits>
#include <map>
#include <optional>
#include <set>

#include <nlohmann/json.hpp>

#include "AreaEvidence.h"  // lane draw4 (N-7)
#include "sbr/ConstructionAssist.h"
#include "sbr/ConstructionQuantity.h"
#include "sbr/ConstructionRoofParts.h"  // lane roofmat1
#include "sbr/ConstructionWall.h"  // lane auditfix1
#include "sbr/RoofTypes.h"
#include "sbr/WallTypes.h"
#include "sbr/doc/ColumnCheck.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/EnergyDocuments.h"
#include "sbr/doc/EnvelopeInputs.h"
#include "sbr/doc/FireEnvelope.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Porch.h"
#include "sbr/doc/Mep.h"  // lane tablefix 8
#include "sbr/doc/Schedules.h"  // lane bugfix5: isFloorLevelName
#include "sbr/doc/Region.h"
#include "sbr/doc/RegionalRules.h"  // lane hdraw
#include "sbr/doc/RegionOrdinances.h"
#include "sbr/doc/RoofLayers.h"
#include "sbr/doc/Roofing.h"
#include "sbr/doc/SiteDrainage.h"
#include "sbr/doc/StairWork.h"  // lane houses3
#include "sbr/doc/EarthFloor.h"  // lane auditfix2
#include "sbr/doc/VentilationUnits.h"  // lane auditfix2
#include "sbr/doc/VentilationBasis.h"  // lane refcompare2
#include "sbr/geom/Stair.h"

#include "ThicknessText.h"  // lane tablefix

namespace sbr::doc {
namespace {
using json = nlohmann::json;

std::string attr(const Object& o, const std::string& key) {
  const auto it = o.attributes.find(key);
  return it == o.attributes.end() ? std::string() : it->second;
}

std::string fixed(double v, int digits) {
  char buf[48];
  std::snprintf(buf, sizeof buf, "%.*f", digits, v);
  return buf;
}

std::string mm(double v) {
  const long long r = std::llround(v);
  std::string s = std::to_string(std::llabs(r));
  for (int i = static_cast<int>(s.size()) - 3; i > 0; i -= 3) s.insert(static_cast<std::size_t>(i), ",");
  return (r < 0 ? "-" : "") + s;
}

// The height of a level named or numbered `key` (a stair's base_level is an id, a room's level an id or a name).
std::optional<double> levelZ(const Document& document, const std::string& key) {
  if (key.empty()) return std::nullopt;
  for (const FloorLevel& l : document.settings().levels)
    if (l.id == key || l.name == key) return l.elevation;
  return std::nullopt;
}

bool sameFloor(double a, double b) { return std::abs(a - b) < 1.0; }

std::string firstLine(const std::string& s) { return s.substr(0, s.find('\n')); }

// The first sentence (up to its "。", without it).
std::string firstSentence(const std::string& s) {
  const std::string line = firstLine(s);
  // Lane houses2: not a 「。」 inside brackets: 「…（市の条例があるか、知事の認定」 stopped in the middle of its words.
  const std::string open = "（", close = "）", stop = "。";
  int depth = 0;
  for (std::size_t i = 0; i < line.size(); ++i) {
    if (line.compare(i, open.size(), open) == 0) ++depth;
    else if (line.compare(i, close.size(), close) == 0) depth = std::max(0, depth - 1);
    else if (depth == 0 && line.compare(i, stop.size(), stop) == 0) return line.substr(0, i);
  }
  return line;
}

// Words joined with "、", each once, in the order first seen.
struct Words {
  std::vector<std::string> list;
  void add(const std::string& w) {
    if (!w.empty() && std::find(list.begin(), list.end(), w) == list.end()) list.push_back(w);
  }
  std::string joined(const char* by = "、") const {
    std::string out;
    for (const auto& w : list) out += (out.empty() ? "" : by) + w;
    return out;
  }
  bool empty() const { return list.empty(); }
};

}  // namespace

// ---------------------------------------------------------------------------------------------------------------
// 18・19: under the plans.

std::vector<std::string> planSheetNotes(const Document& document, double floorZ) {
  std::vector<std::string> out;
  // 18: the stairs that start on this floor (the plan draws their walking line with 上).
  for (const Object& o : document.objects()) {
    if (attr(o, "kind") != "stair") continue;
    const auto spec = stairInWorld(document, o);
    if (!spec) continue;
    const auto base = levelZ(document, attr(o, "base_level"));
    const bool outside = outsideStairOf(document, *spec, floorZ);  // lane houses3
    if (!outside && !sameFloor(base ? *base : spec->base, floorZ) && !sameFloor(spec->base, floorZ)) continue;
    const auto shape = geom::makeStair(*spec);
    if (!shape) continue;
    std::string going, winder, rail;
    for (const geom::StairCheck& c : shape->checks) {
      if (c.item == "going" && c.value > 0) going = fixed(c.value, 1);
      if (c.item == "winder_going" && c.value > 0) winder = fixed(c.value, 1);
      if (c.item == "handrail") rail = c.state == "ok" ? "設ける" : c.state == "ng" ? "無い（要確認）" : "未評価";
    }
    std::string line = (outside ? std::string("外の階段") : std::string("階段")) + (o.name.empty() || o.name == "階段" || isAppDefaultName(o.name) ? std::string() : "（" + o.name + "）") + "：";
    line += "有効幅 " + (std::abs(shape->clearWidth - std::round(shape->clearWidth)) < 0.05 ? mm(shape->clearWidth) : fixed(shape->clearWidth, 1)) + " mm";  // lane stairrail1: less what stands in it
    line += "・蹴上 " + fixed(shape->riser, 1) + " mm";
    if (!going.empty()) line += "・踏面 " + going + " mm";
    if (!winder.empty()) line += "・回り段の踏面 " + winder + " mm（狭い方の端から 30 cm）";
    line += "・" + std::to_string(shape->risers) + " 段";
    const std::string sides = spec->handrail == "left"    ? "片側（上がって左）"
                              : spec->handrail == "right" ? "片側（上がって右）"
                              : spec->handrail == "both"  ? "両側"
                                                          : "";
    line += "・手すり " + (sides.empty() ? rail : sides + " 高さ " + mm(spec->handrailHeight) + " mm");
    // Lane stairrail1: that newels and balusters are read as the 手すり等 of 令第23条第3項 is said where the width is.
    const bool posts = !shape->posts.empty() || (spec->newels && spec->stringer != "none");
    line += posts ? "（令第23条・第25条。親柱・手すり子も手すり等とした）" : "（令第23条・第25条）";
    out.push_back(line);
  }
  // 19: the rooms with fire on this floor: V = N·K·Q against the hoods and fans, and the 内装制限 of their walls and ceiling.
  std::string interior;
  bool interiorRead = false;
  for (const FireRoomRow& r : fireRoomVentilation(document)) {
    const auto z = levelZ(document, r.level);
    if (!z || !sameFloor(*z, floorZ)) continue;
    const std::string first = firstLine(r.details);
    // Lane drawreview5: out of the 換気 only (sealed, or by the room's windows): its 内装制限 is still written, as in the 仕上げ表.
    out.push_back("火気使用室（" + r.name + "）：" + first + (r.state == "対象外" ? "" : "　→ " + r.state + "（令第20条の3）"));
    if (!interiorRead) {
      interior = interiorFireCheck(document).details;
      interiorRead = true;
    }
    // The room's own line of the stage's 内装制限 row ("・<level> <name>（…）：壁 … → state").
    const std::string mark = "\n・";
    for (std::size_t at = interior.find(mark); at != std::string::npos; at = interior.find(mark, at + 1)) {
      const std::size_t from = at + mark.size();
      const std::size_t end = interior.find('\n', from);
      const std::string line = interior.substr(from, end == std::string::npos ? std::string::npos : end - from);
      // The level's name may have spaces of its own ("木造架構 1 1FL"): the room's name is after " " and before "（".
      const std::size_t named = line.find(" " + r.name + "（");
      if (named == std::string::npos) continue;
      const auto lz = levelZ(document, line.substr(0, named));
      if (lz && !sameFloor(*lz, floorZ)) continue;
      out.push_back("内装制限（令第128条の5第6項）：" + line.substr(named + 1));
    }
  }
  return out;
}

// ---------------------------------------------------------------------------------------------------------------
// 24: the rafters' ties to the eave beams.

std::vector<std::vector<std::string>> rafterTieRows(const Document& document) {
  std::vector<std::vector<std::string>> out;
  const auto made = construction::takeOff(document);
  if (!made) return out;
  const json report = json::parse(*made, nullptr, false);
  if (!report.is_object()) return out;
  int rafters = 0, eaves = 0;
  for (const auto& row : report.value("rows", json::array())) {
    const std::string role = row.value("role", std::string());
    if (role == "rafter") rafters += row.value("count", 0);
    if (role == "eave_beam") eaves += row.value("count", 0);
  }
  if (rafters == 0 || eaves == 0) return out;
  const std::string given = structuralSpecsOf(document).rafterTie;
  out.push_back({"垂木と軒桁", "ひねり金物等", std::to_string(rafters), given.empty() ? std::string("製品未選定") : given,
                 "垂木ごとに 1 か所（令第47条、小屋組の接合）"});
  return out;
}

// Lane permitreview2 (規則第1条の3 表二（十六）「二面以上の断面図」：最下階の居室の床の高さ及び防湿方法・換気孔の位置・ねずみの侵入を
// 防ぐための設備の設置状況).
std::string underfloorSectionNote(const Document& document) {
  bool slab = false, strip = false;
  for (const Object& o : document.objects()) {
    const std::string kind = attr(o, "kind");
    slab |= kind == "foundation_slab", strip |= kind == "foundation_footing";
  }
  if (!slab && !strip) return {};
  std::string out = "最下階の床の高さ・床下の防湿（令第22条）：";
  const auto height = lowestFloorHeight(document);
  out += "床の高さ " + (height ? "GL から " + mm(*height) + " mm" : std::string("未入力"));
  const double damp = dampProofThickness(document);
  if (slab) out += std::string("。") + (strip ? "べた基礎の所の" : "") + "床下はべた基礎のコンクリートで覆う";
  if (strip && damp > 0) out += "。床下に防湿コンクリート（土間） " + mm(damp) + " mm";
  if (strip && !(damp > 0)) out += std::string("。") + (slab ? "布基礎の所の" : "") + "床下の防湿方法 未入力";
  // Where, in words: the 提出用 set may have no 基礎・土台伏図 to point at.
  const StructuralSpecs specs = structuralSpecsOf(document);
  const char* where = specs.underfloorVent == "vents" ? "（位置：外壁の下の基礎の立上り）" : specs.underfloorVent == "packing" ? "（位置：外壁の下の土台と基礎の間）" : "";
  if (const std::string vent = underfloorVentText(specs); !vent.empty()) out += "。" + vent + where;
  else if (strip) out += "。外壁の床下の換気孔・ねずみよけ 未入力";
  return out;
}

draw::Table specificationLawTable(const Document& document) {
  draw::Table t;
  t.title = "仕様表（建築基準法関係）";
  t.headers = {"区分", "事項", "内容", "状態", "詳しくは"};
  t.rows = specificationLawRows(document);
  if (!t.rows.empty()) t.notes = specificationLawNotes();
  return t;
}

// ---------------------------------------------------------------------------------------------------------------
// 16: the 仕様表's rows of the articles the sheet did not have.

std::vector<std::vector<std::string>> specificationLawRows(const Document& document) {
  std::vector<std::vector<std::string>> out;
  const StructuralSpecs specs = structuralSpecsOf(document);
  // 令第22条: the floor's height and the damp proofing, as stage 8 compares them (permitFloorHeightCheck).
  {
    const std::string part = "居室の床の高さ及び防湿方法（令第22条）";
    const PermitCheck c = permitFloorHeightCheck(document);
    // The floor's line of the stage's row ("木造の床：1FL は GL から 600 mm（…45 cm 以上…）") or, for a mat, its reason.
    std::string text = firstSentence(c.details);
    if (const std::size_t open = text.find("（直下の地面から床の上面まで"); open != std::string::npos)
      text = text.substr(0, open) + (text.find("45 cm 未満", open) != std::string::npos ? "（45 cm 未満）" : "（45 cm 以上）");
    // The ground under the floor: an insulated foundation's stems (基礎断熱) and the packing, as given.
    if (!foundationInsulationText(document).empty()) text += foundationInsulationForEarthOnly(document) ? "。床断熱（土間床等のまわりの基礎の立上りだけ断熱）" : "。基礎断熱工法";
    if (const double damp = dampProofThickness(document); damp > 0) text += "。床下は防湿コンクリート（土間） " + mm(damp) + " mm";  // lane permitreview2
    if (const std::string vent = underfloorVentText(specs); !vent.empty()) text += "。" + vent;
    out.push_back({part, "床の高さ・防湿方法", text, c.state, foundationDetailTitle(document)});
  }
  // 令第39条: how the roofing (and the walls' outer boards) are fixed against wind and quakes.
  {
    const std::string part = "屋根ふき材等（令第39条）";
    Words fixing;
    std::string state;
    bool roofs = false;  // lane rule13b
    for (const Object& o : document.objects()) {
      if (attr(o, "kind") != "roof") continue;
      roofs = true;
      if (const construction::RoofType* t = roofTypeOf(o)) {
        for (const std::string& f : t->fixing)
          if (f.rfind("けらば：", 0) == 0 && !roofHasVerge(o)) continue;  // lane housefix2: a 寄棟 has none
          else if (f.find("告示109号 第1 第1号") == std::string::npos && f.find("（同 第2号）") == std::string::npos) fixing.add(t->roofing + "：" + f);
        const TileFastening tile = tileFastening(document, o);
        if (tile.tile) {
          fixing.add(tile.line);
          if (tile.state == "要確認") state = "要確認";
        }
      }
    }
    const RoofingText roofing = roofingText(document, {});
    if (fixing.empty()) {
      if (roofing.state != "未入力")
        out.push_back({part, "屋根ふき材の固定方法",
                       roofing.text + "。屋根の構成（屋根の種類）が無いので留め付けの書き方は出していない（屋根の種類で選ぶ）", "要確認",
                       "構造詳細図（仕様）"});
      // Lane rule13b (規則第1条の3 表二（一）構造詳細図「…取付け部分の構造方法」): a roof with neither its roofing nor its
      // build-up given: the row all the same, 未入力 with the input that gives it.
      else if (roofs)
        out.push_back({part, "屋根ふき材の固定方法", "未入力（屋根の構成）", "未入力", "外壁・屋根の構成"});
    } else {
      for (const std::string& f : fixing.list)
        out.push_back({part, "屋根ふき材の固定方法", f, state.empty() ? "入力済み" : state, "外壁・屋根の構成"});
    }
  }
  // 令第129条の2の3第二号: equipment other than lifts fixed by the minister's way (給湯設備の転倒防止).
  {
    const std::string part = "建築設備の構造強度（令第129条の2の3）";
    Words heaters;
    for (const auto& e : Modeler::equipmentOf(document))
      if (e.kind == "hot_water") heaters.add(e.name + (e.model.empty() ? std::string() : "（" + e.model + "）"));
    bool placed = false;
    for (const auto& d : Modeler::devicesIn(document)) placed = placed || d.kind == "water_heater";
    if (!heaters.empty() || placed || !specs.waterHeater.empty()) {
      const std::string what = heaters.empty() ? std::string("給湯設備") : heaters.joined();
      out.push_back({part, "給湯設備の転倒防止",
                     specs.waterHeater.empty() ? what + "：転倒防止の留め方が未入力（構造の仕様）" : what + "：" + specs.waterHeater,
                     specs.waterHeater.empty() ? "未入力" : "入力済み", "機器表・平面図"});
    }
  }
  // 令第129条の2の4: the pipes for water and drainage.
  {
    const std::string part = "給水、排水その他の配管設備（令第129条の2の4）";
    const SiteDrainage drainage = siteDrainageOf(document);
    Words routes;
    for (const DrainageRoute& r : drainage.routes) {
      const std::string kind = r.kind == "sewage" ? "汚水" : r.kind == "rain" ? "雨水" : r.kind == "combined" ? "合流" : r.kind;
      std::string w = kind + (r.pipe.empty() ? std::string() : " " + r.pipe) + (r.slope.empty() ? std::string() : " 勾配 " + r.slope);
      routes.add(w);
    }
    const bool any = !drainage.empty() || !specs.supplyPipe.empty() || !specs.drainPipe.empty();
    if (any) {
      // Lane tablefix 8: against the 使用材料表's rows (two inputs for one thing: PipeMaterialMatch.cpp).
      const auto matches = pipeMaterialMatches(document);
      const auto differs = [&](const char* what) -> std::string {  // (which kinds: check_drawing_set, the 設備の確認)
        for (const PipeMaterialMatch& m : matches)
          if (m.what == what && m.state == "食い違い") return "（使用材料表と違う）";
        return {};
      };
      const std::string supplyDiffers = differs("給水・給湯管"), drainDiffers = differs("排水管");
      // Lane auditfix2 (審査の目 B-15): not given here but in the 使用材料表: its words (one thing, one input is enough).
      const auto listed = [&](std::initializer_list<const char*> systems) {
        std::string w;
        for (const PipeMaterial& m : plumbingOf(document).materials)
          if (std::any_of(systems.begin(), systems.end(), [&](const char* s) { return m.system == s; }) && w.find(m.material) == std::string::npos)
            w += (w.empty() ? "" : "・") + m.material + (m.diameter.empty() ? "" : " " + m.diameter);
        return w.empty() ? w : w + "（配管設備の使用材料表）";
      };
      const std::string supplyListed = specs.supplyPipe.empty() ? listed({"water", "hot_water"}) : std::string();
      const std::string drainListed = specs.drainPipe.empty() ? listed({"drain"}) : std::string();
      out.push_back({part, "給水・給湯管", !supplyListed.empty() ? supplyListed : specs.supplyPipe.empty() ? std::string("未入力（構造の仕様）") : specs.supplyPipe + supplyDiffers,
                     !supplyListed.empty() ? "入力済み" : specs.supplyPipe.empty() ? "未入力" : supplyDiffers.empty() ? "入力済み" : "要確認",
                     // docs/467 §5: the services' sheet by its name in the set, when the set has it
                     hasMepInput(document) ? std::string(kPlumbingSystemTitle) : "設備の図（別途）"});
      std::string drain = drainListed.empty() ? specs.drainPipe : drainListed;
      if (!routes.empty()) drain += (drain.empty() ? "" : "。") + std::string("配置図の排水：") + routes.joined();
      out.push_back({part, "排水管・排水桝", drain.empty() ? std::string("未入力（構造の仕様）") : drain + drainDiffers,
                     !drainListed.empty() ? "入力済み" : specs.drainPipe.empty() ? (routes.empty() ? "未入力" : "要確認") : drainDiffers.empty() ? "入力済み" : "要確認", "配置図"});
    }
  }
  // 法第40条: the region's own ordinance rules for the site (がけ・路地状敷地・角敷地...), as stage 1 compares them.
  {
    const Region* region = ordinanceRegionOf(document);
    std::string title = region && !region->buildingOrdinance.title.empty() ? region->buildingOrdinance.title : std::string("条例");
    if (prefectureOrdinanceOf(document).region) title += "（市町村の条例は未確認）";  // docs/lanes/ordinance2.md §7
    const std::string fire = fireAreaCheck(document).item;
    for (const PermitCheck& c : siteOrdinanceChecks(document)) {
      if (c.item == fire) continue;
      out.push_back({"条例による制限の附加（法第40条）", c.item, firstSentence(c.details), c.state, title});
    }
  }
  return out;
}

std::vector<std::string> specificationLawNotes() {
  return {"令第22条・第39条・第47条・第129条の2の3・第129条の2の4、法第40条は e-Gov 法令検索の本文（建築基準法施行令 令和8年11月1日"
          "施行版、建築基準法 令和8年11月24日施行版）で確かめた（2026-12-06）。条文が引く告示（建築設備の構造方法など）の本文は照合していない。",
          "法第40条の行は条例の照合の要約です。"
          "令第39条：屋根ふき材は構造部材に取り付け、さび止め・防腐の措置をする（昭和46年告示第109号 第1）。"
          "令第129条の2の3第二号：昇降機以外の建築設備は構造耐力上安全なものとして大臣が定めた構造方法による。"
          "令第129条の2の4：給水・排水の配管設備（第1項・第2項・第3項。排水トラップ・通気管・公共下水道への接続などは設備の図で）。"};
}

// ---------------------------------------------------------------------------------------------------------------
// 15: the finish schedule's extra columns.

void earthFloorFinishRows(const Document& document, const RoomSchedule& rooms, draw::Table& table) {
  if (table.rows.size() != rooms.rows.size()) return;
  std::map<ObjectId, EarthFloorShape> parts;
  for (EarthFloorShape& e : earthFloorsIn(document))
    if (!e.whole) parts.emplace(e.room, std::move(e));
  if (parts.empty()) return;
  for (std::size_t i = rooms.rows.size(); i-- > 0;) {
    const auto it = parts.find(rooms.rows[i].id);
    if (it == parts.end()) continue;
    const EarthFloorShape& e = it->second;
    std::vector<std::string> row = table.rows[i];
    for (std::size_t c = 0; c < table.headers.size() && c < row.size(); ++c) {
      const std::string& h = table.headers[c];
      char text[64];
      if (h == "室名") row[c] = earthFloorRowName(e);
      else if (h == "床") row[c] = e.finish;
      else if (h == "床の下地") std::snprintf(text, sizeof text, "土間コンクリート %g", e.thickness), row[c] = text;
      else if (h == "巾木") row[c] = e.skirting;
      else if (h == "床高") std::snprintf(text, sizeof text, "%+lld", std::llround(e.floorOffset)), row[c] = text;
      else if (h == "天井高" && rooms.rows[i].ceilingHeight > 0)
        row[c] = std::to_string(std::llround(rooms.rows[i].ceilingHeight - e.floorOffset + rooms.rows[i].floorOffset.value_or(0.0)));
    }
    table.rows.insert(table.rows.begin() + static_cast<std::ptrdiff_t>(i) + 1, std::move(row));
  }
  table.notes.push_back("「（土間）」の行：室の一部の土間。壁・天井は室と同じ。床と巾木は土間の仕上げの入力、天井高は土間の床から（室の天井高と段差の和）。");
}

void finishScheduleColumns(const Document& document, const RoomSchedule& rooms, draw::Table& table) {
  if (table.rows.size() != rooms.rows.size()) return;
  // The 内装制限 rooms (準不燃): the stage 4 row's targets.
  std::set<ObjectId> restricted;
  std::string electricOnly;  // lane housefix2: why a kitchen has no such cell, where only electric appliances are in it
  if (std::any_of(rooms.rows.begin(), rooms.rows.end(), [](const RoomRow& r) { return !r.name.empty(); })) {
    const PermitCheck c = interiorFireCheck(document);
    if (c.state != "対象外" && c.state != "未評価") restricted.insert(c.targets.begin(), c.targets.end());
    electricOnly = electricKitchensNote(document);
  }
  // Insert after the finish each one belongs to (floor 3, wall 4, ceiling 5), right to left so the places hold.
  struct Column {
    std::size_t after;
    std::string header;
    std::string RoomRow::*field;
  };
  const Column columns[] = {{5, "廻り縁", &RoomRow::cornice}, {5, "天井の下地", &RoomRow::ceilingBase},
                            {4, "壁の下地", &RoomRow::wallBase}, {3, "巾木", &RoomRow::skirting}, {3, "床の下地", &RoomRow::floorBase}};
  // Lane sheets3 (製図レビュー3 N-12): a cell with nothing to give is 「―」 (該当なし), not 「未入力」: the 下地 and the 巾木・
  // 廻り縁 of a finish that is a unit (システムバス・ユニットバス: the maker's unit has its own floor, walls and ceiling), and
  // what the person entered as none (「なし」「―」「-」). 「未入力」 stays for what should be given and is not.
  const auto none = [](const std::string& v) { return v == "なし" || v == "無し" || v == "―" || v == "-" || v == "—" || v == "－"; };
  bool unitDash = false, noneDash = false;
  const auto cellOf = [&](const RoomRow& r, const Column& c) -> std::string {
    const std::string v = r.*c.field;
    if (none(v)) {
      noneDash = true;
      return "―";
    }
    if (!v.empty()) return v;
    const std::string& finish = c.after == 3 ? r.floor : c.after == 4 ? r.wall : r.ceiling;
    if (finishIsUnit(finish)) {
      unitDash = true;
      return "―";
    }
    return v;
  };
  bool added = false;
  for (const Column& c : columns) {
    // Lane draftfix2 (製図レビュー A-10, 製図の慣行): every column always (a 仕上げ表 shows each finish with what it is on and
    // its 巾木・廻り縁; one not entered reads 「未入力」, as the schedule's other blanks).
    table.headers.insert(table.headers.begin() + static_cast<std::ptrdiff_t>(c.after) + 1, c.header);
    for (std::size_t i = 0; i < rooms.rows.size(); ++i)
      table.rows[i].insert(table.rows[i].begin() + static_cast<std::ptrdiff_t>(c.after) + 1, cellOf(rooms.rows[i], c));
    added = true;
  }
  if (added) table.notes.push_back("下地・巾木・廻り縁は室ごとに入れた物。");
  if (unitDash || noneDash)
    table.notes.push_back(std::string("―：該当なし（") + (unitDash ? "ユニットバスは床・壁・天井を製品で納めるので、下地・巾木・廻り縁は無い" : "") +
                          (unitDash && noneDash ? "。" : "") + (noneDash ? "「なし」と入れた所" : "") + "）。");
  if (!restricted.empty()) {
    table.headers.push_back("内装制限");
    for (std::size_t i = 0; i < rooms.rows.size(); ++i)
      table.rows[i].push_back(restricted.count(rooms.rows[i].id) ? "準不燃" : "対象外");  // lane draftfix2: no blank
    table.notes.push_back("内装制限「準不燃」：階数が2以上の住宅の最上階以外の階で火を使用する室。壁・天井の室内に面する部分を準不燃材料"
                          "（不燃材料を含む）でする（令第128条の4第4項・第128条の5第6項）。");
    // Lane permitreview2: a room open to one of them without a door, itself 「対象外」 here.
    for (const RoomRow& fire : rooms.rows) {
      if (!restricted.count(fire.id)) continue;
      std::string open;
      for (const ObjectId& id : roomsThroughDoorlessOpenings(document, fire.id))
        for (const RoomRow& r : rooms.rows)
          if (r.id == id && !restricted.count(id)) open += "「" + r.name + "」";
      if (!open.empty())
        table.notes.push_back("内装制限：" + open + "は、火を使用する室「" + fire.name + "」と戸の無い開口でつながります。別の室として「対象外」と書きました。"
                              "一つの室と見る扱いの時の照らし合わせは、平面図の注「内装制限」に書いています。");
    }
  }
  if (!electricOnly.empty()) table.notes.push_back("内装制限（令第128条の4第4項）：" + electricOnly);
}

// ---------------------------------------------------------------------------------------------------------------
// 21: the ventilation of the whole house.

std::map<ObjectId, VentilationRoute> ventilationRoutes(const Document& document) {
  std::map<ObjectId, VentilationRoute> out;
  const RoomSchedule rooms = roomSchedule(document);
  std::map<ObjectId, VentilationRoute> served;  // 居室 -> its n (Vr / its volume), of a dwelling or not
  for (const RoomRow& r : rooms.rows)
    if (const auto required = requiredAirflow(r); required && r.ceilingHeight > 0 && r.centreArea > 0)
      served[r.id] = {*required / roomAirVolume(r), r.daylightKind == "dwelling"};
  if (served.empty()) return out;
  for (const VentilationPathRow& p : ventilationPaths(document)) {
    const auto from = served.find(p.room);
    if (!p.habitable || from == served.end()) continue;
    for (std::size_t k = 1; k < p.pathRooms.size(); ++k)
      for (const RoomRow& r : rooms.rows) {
        if (r.id != p.pathRooms[k] || requiredAirflow(r)) continue;  // lane auditfix2: by the room, not its name
        if (r.wholeHouse == "exclude") continue;  // lane hdraw (docs/439): left out by the person
        if (r.ceilingHeight <= 0 || r.centreArea <= 0 || !r.counted) continue;
        if (!r.voidOver.empty() || !openVoidOf(r).empty()) continue;  // lane housefix2: a 吹抜け's air is the room's below it
        const auto [it, added] = out.insert({r.id, {from->second.rate, from->second.dwelling, false, {}}});
        if (!added) it->second.dwelling |= from->second.dwelling, it->second.rate = std::max(it->second.rate, from->second.rate);
        it->second.from.push_back(p.room);  // lane auditfix2
      }
  }
  // Lane hdraw (docs/439): the rooms the person put in (not 居室, not on a way), at the highest n of the 居室 (the house's
  // 0.5 回/h as the 居室's); docs/467 §6: here, so that the 使用建築材料表 has the same rooms.
  VentilationRoute highest{0.0, false, true, {}};
  for (const auto& [id, s] : served) {
    highest.rate = std::max(highest.rate, s.rate);
    highest.dwelling |= s.dwelling;
  }
  for (const RoomRow& r : rooms.rows)
    if (r.wholeHouse == "include" && !requiredAirflow(r) && r.ceilingHeight > 0 && r.centreArea > 0 && r.counted &&
        r.voidOver.empty() && openVoidOf(r).empty())
      out.insert({r.id, highest});
  return out;
}

// Lane refcompare1: 令第21条第2項: the average height of a sloped ceiling = the volume under it over the floor (内法).
std::string averageCeilingWords(const Document& document, const ObjectId& room) {
  const auto c = slopedCeilingOfRoom(document, room);
  if (!c || c->area <= 0) return {};
  double flat = 0, sloped = 0, flatVolume = 0, slopedVolume = 0;
  for (const auto& p : c->pieces) {
    (p.flat ? flat : sloped) += p.area / 1e6;
    (p.flat ? flatVolume : slopedVolume) += p.area * p.mean / 1e9;
  }
  std::string words = "天井の下の容積 " + fixed(c->volume / 1e9, 3) + " m³";
  if (flat > 0.0005 && sloped > 0.0005)
    words += "（勾配の部分 " + fixed(slopedVolume, 3) + "＋水平の部分 " + fixed(flatVolume, 3) + "）";
  words += "÷内法の床面積 " + fixed(c->area / 1e6, 3) + " m²＝" + fixed(c->average / 1000, 3) + " m（低い所 " + fixed(c->lowest / 1000, 3) +
           "・高い所 " + fixed(c->highest / 1000, 3) + "。令第21条第2項）";
  return words;
}

draw::Table ventilationVolumeTable(const Document& document) {
  draw::Table t;
  t.title = "必要換気量の計算（全体）";
  t.headers = {"階", "室名", "床面積 (m²)", "天井高 (m)", "気積 (m³)", "換気回数 (回/h)", "必要有効換気量 (m³/h)", "設計換気量 (m³/h)"};
  const RoomSchedule rooms = roomSchedule(document);
  struct Row {
    const RoomRow* room;
    double area, height, volume, required;
    const char* mark = "";  // lane hfinish: not a 居室: on a 居室's way to the exhaust, or put in by the person
  };
  std::vector<Row> rows;
  for (const RoomRow& r : rooms.rows) {
    const auto required = requiredAirflow(r);
    if (!required || r.ceilingHeight <= 0 || r.centreArea <= 0) continue;
    const double area = r.centreArea / 1e6, height = r.ceilingHeight / 1000;
    rows.push_back({&r, area, height, roomAirVolume(r), *required});
  }
  if (rows.empty()) return t;
  // Lane hfinish (docs/438, 熊本県 作成例 0-8): the rooms that are not 居室 but on a 居室's way to its exhaust (換気経路の表:
  // the hall, the toilet, the stairs ...). 令第20条の7 第1項第一号 reads 居室 as 「常時開放された開口部を通じてこれと相互に通
  // 気が確保される廊下その他の建築物の部分を含む」 for this 節 (令第20条の7〜20条の9; e-Gov API 2026-12-07): they are in the
  // volume ventilated, at the n of the 居室 whose way it is.
  int onRoute = 0, chosen = 0;
  {
    std::set<ObjectId> taken;
    for (const Row& r : rows) taken.insert(r.room->id);
    const auto routes = ventilationRoutes(document);
    for (const RoomRow& r : rooms.rows) {
      const auto route = routes.find(r.id);
      if (route == routes.end() || taken.count(r.id)) continue;
      const double area = r.centreArea / 1e6, height = r.ceilingHeight / 1000;
      rows.push_back({&r, area, height, roomAirVolume(r), route->second.rate * roomAirVolume(r), route->second.mark()});
      taken.insert(r.id);
      ++(route->second.chosen ? chosen : onRoute);
    }
    // In the order of the room schedule (the 居室 and the others of a storey together).
    std::map<ObjectId, std::size_t> order;
    for (std::size_t k = 0; k < rooms.rows.size(); ++k) order[rooms.rows[k].id] = k;
    std::stable_sort(rows.begin(), rows.end(), [&](const Row& a, const Row& b) { return order[a.room->id] < order[b.room->id]; });
  }
  // 設計換気量: the fan units' airflows (each unit once), else the 24-hour fans placed (換気扇: not the range hoods).
  std::map<std::string, double> units;
  double loose = 0;
  for (const Row& r : rows)
    if (r.room->fanM3h > 0) {
      if (r.room->fanUnit.empty()) loose += r.room->fanM3h;
      else units[r.room->fanUnit] = std::max(units[r.room->fanUnit], r.room->fanM3h);
    }
  double design = loose;
  for (const auto& [unit, flow] : units) design += flow;
  std::string designFrom = "室の換気の機器の風量（換気の入力。同じ機器の名前の室は 1 回）";
  const bool fromPlan = design <= 0;
  if (design <= 0) {
    for (const auto& d : Modeler::devicesIn(document))
      if (d.kind == "exhaust_fan" && d.flowM3h) design += *d.flowM3h;
    designFrom = "平面図に置いた換気扇の有効換気量（レンジフードを除く）";
  }
  if (design <= 0) return t;
  std::map<std::string, std::vector<const Row*>> byLevel;
  std::vector<std::string> levels;
  for (const Row& r : rows) {
    if (!byLevel.count(r.room->level)) levels.push_back(r.room->level);
    byLevel[r.room->level].push_back(&r);
  }
  double area = 0, volume = 0, required = 0;
  bool voids = false;  // lane housefix2
  for (const std::string& level : levels) {
    double a = 0, v = 0, q = 0;
    for (const Row* r : byLevel[level]) {
      const double rate = r->required / r->volume, own = r->area * r->height;  // lane housefix2: the 吹抜け on rows of their own
      t.rows.push_back({level, r->room->name + r->mark, fixed(writtenRoomArea(*r->room), 2), fixed(r->height, 2), fixed(own, 2),
                        fixed(rate, 2), fixed(rate * own, 2),
                        r->room->fanM3h > 0 ? fixed(r->room->fanM3h, 1) + (r->room->fanUnit.empty() ? "" : "（" + r->room->fanUnit + "）") : ""});
      for (const RoomVoid& above : r->room->voids) {
        t.rows.push_back({level, r->room->name + "の上の" + above.name, "（" + fixed(above.areaM2, 2) + "）", fixed(above.heightM, 2),
                          fixed(above.volume(), 2), fixed(rate, 2), fixed(rate * above.volume(), 2), ""});
        voids = true;
      }
      a += writtenRoomArea(*r->room), v += r->volume, q += r->required;
    }
    t.rows.push_back({level, "小計", fixed(a, 2), "", fixed(v, 2), "", fixed(q, 2), ""});
    area += a, volume += v, required += q;
  }
  t.rows.push_back({"合計", "換気対象", fixed(area, 2), "", fixed(volume, 2), "", fixed(required, 2), fixed(design, 1)});
  // Lane auditfix2 (審査の目 A-2): unit by unit (令第20条の8 第1項第一号イ(1)(2)), not the house's total against its total: a
  // 1階 with airflow to spare does not air the 2階 (例題E: 60 for 79.50 on the 2階, 「必要量以上」 on 180 for 143.10).
  std::vector<std::string> carried;
  for (const VentilationUnitNeed& u : ventilationUnits(document, fromPlan)) {
    const std::string name = u.name.empty() ? u.label() : u.name;
    const std::string need = u.problem.empty() ? fixed(u.required, 2) : std::string("未評価");
    std::string words;
    if (u.airflow < 0) words = "室ごとに違う風量";
    else if (u.airflow == 0) words = "風量が未入力";
    else if (!u.problem.empty()) words = fixed(u.airflow, 1) + "：未評価";
    else if (u.airflow + 1e-9 < u.required) words = fixed(u.airflow, 1) + "：必要量に足りない";
    else if (!u.enough()) words = fixed(u.airflow, 1) + "：共に受け持つ室を入れると足りない";
    else if (u.sharedOpen()) words = fixed(u.airflow, 1) + "：未評価（共に受け持つ設備の値が未入力）";  // lane codereview2
    else if (!u.cutOff.empty()) words = fixed(u.airflow, 1) + "：風量は必要量以上・経路は要確認";  // lane review10
    else words = fixed(u.airflow, 1) + "：必要量以上（参考）";
    t.rows.push_back({"判定", name, "", "", u.volume > 0 ? fixed(u.volume, 2) : "",
                      u.volume > 0 && u.airflow > 0 ? fixed(u.airflow / u.volume, 2) : "", need, words});
    carried.push_back(name + "：" + u.served() + (u.cutOff.empty() ? std::string() : "。要確認：" + u.cutOffWords()));
    if (u.groupAirflow > 0) {
      std::string shared, with;
      for (const auto& s : u.sharedNames) shared += (shared.empty() ? "" : "・") + s;
      for (const auto& w : u.sharedWith) with += (with.empty() ? "" : "・") + w;
      carried.back() += "。" + shared + " は " + with + " とも経路でつながる（合わせて " + fixed(u.groupAirflow, 1) + "／必要 " +
                        fixed(u.groupRequired, 2) + " m³/h）";
    } else if (u.sharedOpen()) {
      std::string shared;
      for (const auto& s : u.sharedNames) shared += (shared.empty() ? "" : "・") + s;
      carried.back() += "。" + shared + " は、ほかの設備とも経路でつながる（合わせた比べは、まだ出せない）";
    }
  }
  t.notes = {"必要有効換気量 Vr ＝ n·A·h（令第20条の8 第1項第一号イ(1)。住宅等の居室 n＝0.5 回/h、その他の居室 0.3 回/h。"
             "A は室の壁芯の面積、h は天井高）。床面積は室の表・採光・換気計算表と同じ書き方の値（小計・合計は書いた値の和）。"
             "気積と必要有効換気量は端数を切る前の面積から出しています（書いた面積から出すより小さくなりません）。",
             "設計換気量：" + designFrom + "。合否の判定ではありません。",
             "判定は機器ごと：1 台が 2 以上の居室に係る時は、それぞれの必要有効換気量の合計以上（令第20条の8 第1項第一号イ(2)）。判定の行の"
             "気積・必要量はその機器の受け持ちの合計、換気回数は有効換気量÷気積です。"};
  // Lane refcompare1 (規則第1条の3 表二（十）「有効換気量…及びその算出方法」, 令第21条第2項): h of a room with a sloped ceiling is its
  // average height: how it was worked out, not only the figure.
  for (const Row& r : rows)
    if (r.room->ceilingSloped)
      if (const std::string words = averageCeilingWords(document, r.room->id); !words.empty())
        t.notes.push_back("平均天井高　" + r.room->name + "：" + words);
  if (voids)
    t.notes.push_back("「の上の吹抜け」の行：下の室とつながった空気なので、下の室の気積に足す（一室で天井の高さが違う時は平均の高さ：令第21条第2項）。"
                      "面積は下の室と重なる所（かっこの値は床面積の計に入れない）、高さは下の室の天井から吹抜けの天井まで。");
  for (const auto& c : carried) t.notes.push_back("受け持ち　" + c);
  // Lane refcompare2 (平成15年国土交通省告示第274号 第一第三号): how the 天井裏等 are kept from the rooms; one note for the units that
  // do it the same way.
  {
    std::vector<std::pair<std::string, std::string>> ways;  // the way, the units
    for (const AtticMeasure& m : atticMeasures(document)) {
      const std::string way = atticMeasureText(m), kind = ventMethodLabel(m.method);
      std::string who = m.unit.empty() ? m.label() : m.unit;
      if (!kind.empty()) who += "（" + kind.substr(0, kind.find("（")) + "）";
      const auto it = std::find_if(ways.begin(), ways.end(), [&](const auto& w) { return w.first == way; });
      if (it == ways.end()) ways.push_back({way, who});
      else if (("、" + it->second + "、").find("、" + who + "、") == std::string::npos) it->second += "、" + who;
    }
    for (const auto& [way, who] : ways)
      t.notes.push_back("天井裏等のホルムアルデヒド（平成15年国土交通省告示第274号 第一第三号）　" + who + "　" + way);
  }
  if (onRoute > 0)  // lane hfinish
    t.notes.push_back("（経路）：居室ではないが、居室から排気までの換気経路（換気経路の表）に入る室。令第20条の7 第1項第一号の括弧書き"
                      "（常時開放された開口部を通じて居室と相互に通気が確保される廊下その他の部分は居室に含む）により換気対象に入れ、"
                      "その経路の居室と同じ換気回数で数えました。");
  if (chosen > 0)
    t.notes.push_back("（換気対象）：採光では居室に数えていないが、室の入力で全般換気の対象に入れた室。居室の換気回数（一番大きい値）で数えました。");
  // The equipment (品番) and the power's frequency.
  Words machines;
  for (const auto& e : Modeler::equipmentOf(document))
    if (e.kind == "ventilation")
      machines.add(e.name + (e.model.empty() ? "（品番 未入力）" : "　品番 " + e.model) + "　" + std::to_string(e.count) + " 台");
  t.notes.push_back("換気設備の機器：" + (machines.empty() ? std::string("未入力（機器表の換気）") : machines.joined("、")));
  const auto outline = projectOutline(document);
  const auto hz = outline.find("power_frequency");
  t.notes.push_back("電源周波数：" + (hz == outline.end() ? std::string("未入力（計画概要の項目で 50 Hz・60 Hz を選ぶ。機器の風量は周波数で違う）")
                                                     : projectOutlineText("power_frequency", hz->second)));
  return t;
}

// ---------------------------------------------------------------------------------------------------------------
// 14: the outside finishes, the cover's words.

namespace {
struct ExteriorFinishes {
  Words roofs, walls, windows, doors;
  bool hasRoof = false, hasPorch = false, hasBalcony = false, hasCanopy = false;
};

// An outside wall's finish (its outermost layer's name and thickness) or a roof's roofing; empty for anything else.
std::string outsideFinishOf(const Object& o) {
  const std::string kind = attr(o, "kind");
  if (kind == "roof") {
    if (const construction::RoofType* t = roofTypeOf(o)) return t->roofing;
    return {};
  }
  if (kind != "wall") return {};
  const std::string type = attr(o, "wall_type");
  const auto preset = type.empty() ? Result<construction::WallType>::failure("") : construction::wallType(type);
  if (preset && !preset->exterior) return {};
  const json layers = json::parse(attr(o, "wall_layers"), nullptr, false);
  if (!layers.is_array() || layers.empty() || !layers.front().is_object()) return {};
  const json& outer = layers.front();
  if (outer.value("role", std::string()) != "finish") return {};
  if (!preset) {
    // A type of the person's own: an outside wall when its build-up has insulation or a board on the outside of the core.
    const std::string name = attr(o, "wall_type_name");
    if (name.find("外壁") == std::string::npos) return {};
  }
  return outer.value("name", std::string()) + " t" + thicknessText(outer.value("thickness", 0.0));
}

ExteriorFinishes exteriorFinishesOf(const Document& document) {
  ExteriorFinishes out;
  for (const Object& o : document.objects()) {
    const std::string kind = attr(o, "kind");
    if (kind == "roof") {
      out.hasRoof = true;
      if (const std::string f = outsideFinishOf(o); !f.empty()) out.roofs.add(f);
    } else if (kind == "wall") {
      if (const std::string f = outsideFinishOf(o); !f.empty()) out.walls.add(f);
    } else if (kind == "balcony") {
      out.hasBalcony = true;
    } else if (kind == "canopy") {
      out.hasCanopy = true;
    }
  }
  out.hasPorch = !porchesIn(document).empty();
  for (const OpeningRow& r : openingSchedule(document).rows) {
    if (r.inner) continue;
    std::string w = r.fitting;
    // The product's series (its words before the size) and the glass: what the outside shows, not each size.
    std::string series = r.product.substr(0, r.product.find_last_of(' ') == std::string::npos ? r.product.size() : r.product.find_last_of(' '));
    if (!series.empty()) w = series;
    if (!r.glass.empty()) w += (w.empty() ? "" : "　") + r.glass;
    (r.kind == "door" ? out.doors : out.windows).add(w);
  }
  return out;
}
}  // namespace

bool finishIsUnit(const std::string& finish) {
  return finish.find("システムバス") != std::string::npos || finish.find("ユニットバス") != std::string::npos;
}

std::string eaveFireWords(const Document& document) {
  const FireEnvelope fire = fireEnvelopeOf(document);
  const FireSpecOption* eave = fireSpecOption(fire.eave);
  if (!eave || eave->level == "shielded") return {};
  return eave->label + (fire.eaveCert.empty() ? std::string() : "（認定 " + fire.eaveCert + "）") + "（軒裏の防火の仕様）";
}

std::string porchFinishWords(const Document& document) {
  Words finishes;
  for (const PorchInfo& p : porchesIn(document))
    if (!p.slope() && !p.spec.finish.empty() && p.spec.finish != PorchSpec{}.finish) finishes.add(p.spec.finish);
  return finishes.empty() ? std::string() : finishes.joined();
}

namespace {
std::string ownWaterproof(const Object& balcony) {
  const json b = json::parse(attr(balcony, "balcony"), nullptr, false);
  return b.is_object() ? b.value("waterproof", std::string()) : std::string();
}
std::string outlineBalcony(const Document& document) {
  const auto outline = projectOutline(document);
  const auto it = outline.find("ext_balcony");
  return it == outline.end() ? std::string() : it->second;
}
}  // namespace

std::string balconyWaterproof(const Document& document, const Object& balcony) {
  if (const std::string own = ownWaterproof(balcony); !own.empty()) return own;
  const std::string words = outlineBalcony(document);
  return words.find("防水") == std::string::npos ? std::string() : words;
}

std::string balconyFinishWords(const Document& document) {
  if (const std::string words = outlineBalcony(document); !words.empty()) return words;
  Words made;
  for (const Object& o : document.objects()) {
    if (attr(o, "kind") != "balcony") continue;
    const std::string own = ownWaterproof(o);
    if (own.empty()) return {};
    made.add(own);
  }
  return made.joined();
}

draw::Table exteriorFinishTable(const Document& document) {
  draw::Table t;
  t.title = "外部仕上表";
  t.headers = {"部位", "仕上げ", "出どころ"};
  const ExteriorFinishes f = exteriorFinishesOf(document);
  const auto outline = projectOutline(document);
  const auto given = [&](const char* key) {
    const auto it = outline.find(key);
    return it == outline.end() ? std::string() : it->second;
  };
  bool anyGiven = false;
  for (const char* key : {"ext_foundation", "ext_soffit", "ext_fascia", "ext_gutter", "ext_shutter", "ext_canopy", "ext_porch", "ext_balcony"})
    anyGiven = anyGiven || !given(key).empty();
  if (f.roofs.empty() && f.walls.empty() && !anyGiven) return t;
  const std::string open = "未入力";
  const auto word = [&](const char* part, const char* key, bool needed) {
    const std::string w = given(key);
    if (!w.empty()) t.rows.push_back({part, w, "計画概要の項目（外部仕上げ）"});
    else if (needed) t.rows.push_back({part, open, "計画概要の項目（外部仕上げ）で入れる"});
  };
  t.rows.push_back({"屋根", f.roofs.empty() ? open : f.roofs.joined(), f.roofs.empty() ? "屋根の種類（屋根の構成）で選ぶ" : "屋根の構成"});
  t.rows.push_back({"外壁", f.walls.empty() ? open : f.walls.joined(), f.walls.empty() ? "外壁の種類で選ぶ" : "外壁の種類の層"});
  word("基礎", "ext_foundation", true);
  // Lane auditfix2 (審査の目 B-5): no 軒天 given but the 軒裏's fire construction chosen: that, as the elevations write it.
  if (const std::string eave = eaveFireWords(document); f.hasRoof && given("ext_soffit").empty() && !eave.empty())
    t.rows.push_back({"軒天", eave, "軒裏の防火の仕様"});
  else word("軒天", "ext_soffit", f.hasRoof);
  if (const std::string own = construction::fasciaFinishWords(document); given("ext_fascia").empty() && !own.empty())  // lane roofmat1
    t.rows.push_back({"破風・鼻隠し", own, "屋根の部材（鼻隠し）の仕上げ"});
  else word("破風・鼻隠し", "ext_fascia", f.hasRoof);
  word("雨樋", "ext_gutter", f.hasRoof);
  if (!f.windows.empty()) t.rows.push_back({"開口部（窓）", f.windows.joined(), "建具表・開口部仕様表"});
  if (!f.doors.empty()) t.rows.push_back({"開口部（ドア）", f.doors.joined(), "建具表・開口部仕様表"});
  word("雨戸・シャッター", "ext_shutter", false);
  word("庇", "ext_canopy", f.hasCanopy);  // lane reviewfix1
  // Lane drawreview5, houses3 (家 D-11): the finish the porch was made with, as the plans write it, when the outline has none.
  if (const std::string porch = porchFinishWords(document); given("ext_porch").empty() && !porch.empty())
    t.rows.push_back({"ポーチ", porch, "ポーチの仕上げ"});
  else word("ポーチ", "ext_porch", f.hasPorch);
  if (const std::string own = balconyFinishWords(document); given("ext_balcony").empty() && !own.empty())  // lane drawreview7
    t.rows.push_back({"ベランダ・バルコニー", own, "バルコニーの防水"});
  else word("ベランダ・バルコニー", "ext_balcony", f.hasBalcony);
  t.notes = {"モデルの屋根・外壁の構成と建具、計画概要の項目（外部仕上げ）から作った表です。防火の仕様は外壁・軒裏・開口部の延焼確認の表にあります。"};
  return t;
}

std::string elevationFinishNote(const Document& document) {
  const draw::Table t = exteriorFinishTable(document);
  std::string out;
  for (const auto& row : t.rows) {
    if (row.size() < 2 || row[1] == "未入力" || row[0].rfind("開口部", 0) == 0) continue;
    out += (out.empty() ? "" : "／") + row[0] + " " + row[1];
  }
  return out.empty() ? out : "仕上げ：" + out;
}

std::string elevationBearingNote(const Document& document, const gp_Dir& toViewer) {
  const auto& north = document.settings().siteNorth;
  if (!north || std::hypot(toViewer.X(), toViewer.Y()) < 0.5) return {};
  static const char* const names[8] = {"北", "北東", "東", "南東", "南", "南西", "西", "北西"};
  const auto name = [&](double turned) {
    double bearing = std::fmod(std::atan2(toViewer.X(), toViewer.Y()) * 180.0 / 3.14159265358979323846 - turned, 360.0);
    if (bearing < 0) bearing += 360.0;
    return std::string(names[static_cast<int>(std::floor((bearing + 22.5) / 45.0)) % 8]);
  };
  const std::string drawn = name(0.0), real = name(north->angle);
  if (drawn == real) return {};
  char turn[32];
  std::snprintf(turn, sizeof turn, "%.1f", std::abs(std::remainder(north->angle, 360.0)));
  return "方位：この図の名前の「" + drawn + "」は図面の向きの呼び方です。真北が図面の上から " + turn + "° 振れているので、この面は" + real +
         "を向いています。";
}

std::string outsideFinish(const Object& object) { return outsideFinishOf(object); }  // lane draftfix2

std::vector<std::string> coverNotes(const Document& document) {
  std::vector<std::string> out;
  const auto outline = projectOutline(document);
  const auto get = [&](const char* key) {
    const auto it = outline.find(key);
    return it == outline.end() ? std::string() : projectOutlineText(key, it->second);
  };
  std::string what;
  if (!get("main_use").empty()) what += get("main_use");
  if (!get("structure").empty()) what += (what.empty() ? "" : "・") + get("structure");
  std::set<long long> floors;  // the storeys: the levels named "...FL", one per height
  for (const FloorLevel& l : buildingStoreys(document))  // lane lawaudit1
    if (!levelIsBasement(document, l)) floors.insert(std::llround(l.elevation));
  if (!floors.empty()) what += (what.empty() ? "" : "・") + std::string("地上 ") + std::to_string(floors.size()) + " 階";
  const AreaTable areas = areaTable(document);
  if (areas.legalTotal > 0) what += "・延べ面積 " + fixed(permitTotalFloorArea(document, areas), 2) + " m²";  // lane sectab: as the outline
  // Lane review10: the way the structure is shown safe is the person's word (計画概要の「構造の確かめ方」): not said to be 仕様規定 when
  // it is not given, nor when it is by calculation.
  const auto method = outline.find("structural_method");
  const std::string structural = method == outline.end() || method->second.empty()
                                     ? "壁量・柱の小径・N値・四分割の値（構造の確かめ方は未入力）"
                                 : method->second == "calculation" ? "構造計算による（別に添える構造計算書）"
                                                                   : "仕様規定（壁量・柱の小径・N値・四分割）";
  out.push_back("目的：" + (what.empty() ? std::string() : what + "の") +
                "建築確認申請（建築基準法第6条第1項）に添える図書です。構造は" + structural + "、省エネは選んだ適用ルートで"
                "確かめた値を、同じモデルから書きました。");
  out.push_back("凡例（表の状態の語）：参考値内＝決まりの値と比べて内側／規定外・不足＝外側／要確認＝人が確かめる事が残る／未入力＝値が無い／"
                "未評価＝比べていない／対象外＝決まりが掛からない。どれも審査の合否ではありません。");
  return out;
}

// ---------------------------------------------------------------------------------------------------------------
// 22: 見付面積算定図.

// Lane perf5: the same conditions and specs as windAreaDrawings below (tests/test_perf5.cpp: no view is made in vain).
std::vector<draw::ViewSpec> windAreaViews(const Document& document) {
  const json calc = json::parse(document.settings().wallCalculation, nullptr, false);
  if (!calc.is_object() || !calc.contains("floors") || !calc.at("floors").is_array() || calc.at("floors").empty()) return {};
  const std::string made = document.keptButDevices<std::string>("wall_quantity_wind", [&] {
    const auto r = construction::structureAssist(document);
    return r ? *r : std::string();
  });
  const json assist = json::parse(made, nullptr, false);
  if (!assist.is_object() || !assist.contains("storeys") || assist.at("storeys").empty()) return {};
  std::vector<draw::ViewSpec> out;
  for (const auto& [side, title] : {std::pair{1, "見付面積算定図（X 方向：東立面）"}, std::pair{0, "見付面積算定図（Y 方向：南立面）"}}) {
    out.push_back(draw::elevationView(document, side));
    out.back().title = title;
  }
  return out;
}

// Lane drawspeed1: `areasOnly`: each storey's parts and their sums (of the model's outline, not of the elevation's lines)
// without the elevation under them.
static std::vector<WindAreaDrawing> windAreas(const Document& document, double scale, bool areasOnly);
std::vector<WindAreaDrawing> windAreaDrawings(const Document& document, double scale) { return windAreas(document, scale, false); }
static std::vector<WindAreaDrawing> windAreas(const Document& document, double scale, bool areasOnly) {
  std::vector<WindAreaDrawing> out;
  const json calc = json::parse(document.settings().wallCalculation, nullptr, false);
  if (!calc.is_object() || !calc.contains("floors") || !calc.at("floors").is_array() || calc.at("floors").empty()) return out;
  // The model's own estimate (the same 1,350 mm cut as 昭56建告1100号 第三第1項第二号 (since 2025-04-01; 令第46条第4項 表3
  // before): the part above FL+1.35 m).
  json assist;
  // (Lane perf4: as the wall quantity's check keeps it.)
  const std::string made = document.keptButDevices<std::string>("wall_quantity_wind", [&] {
    const auto r = construction::structureAssist(document);
    return r ? *r : std::string();
  });
  if (!made.empty()) assist = json::parse(made, nullptr, false);
  if (!assist.is_object() || !assist.contains("storeys")) return out;
  struct Storey {
    std::string name;
    double cut = 0;
    std::optional<double> givenX, givenY, modelX, modelY;
  };
  std::vector<Storey> storeys;
  const auto& floors = calc.at("floors");
  std::size_t n = 0;
  for (const auto& s : assist.value("storeys", json::array())) {
    Storey st;
    st.name = s.value("name", std::string());
    st.cut = s.value("fl", 0.0) + 1350.0;
    for (const auto& w : assist.value("wind", json::array()))
      if (w.value("floor", std::string()) == s.value("id", std::string())) {
        st.cut = w.value("cut_z", st.cut);
        st.modelX = w.value("wind_x_m2", 0.0);
        st.modelY = w.value("wind_y_m2", 0.0);
      }
    if (n < floors.size() && floors[n].is_object()) {
      const auto& f = floors[n];
      if (f.contains("wind_x_m2") && f.at("wind_x_m2").is_number()) st.givenX = f.at("wind_x_m2").get<double>();
      if (f.contains("wind_y_m2") && f.at("wind_y_m2").is_number()) st.givenY = f.at("wind_y_m2").get<double>();
      if (f.contains("name") && f.at("name").is_string()) st.name = f.at("name").get<std::string>();
    }
    storeys.push_back(st);
    ++n;
  }
  if (storeys.empty()) return out;
  std::stable_sort(storeys.begin(), storeys.end(), [](const Storey& a, const Storey& b) { return a.cut < b.cut; });
  for (const auto& [direction, side, viewer] : {std::tuple{"X", 1, "東立面"}, std::tuple{"Y", 0, "南立面"}}) {
    draw::ViewSpec spec = draw::elevationView(document, side);
    spec.title = std::string("見付面積算定図（") + direction + " 方向：" + viewer + "）";
    draw::View view;
    if (!areasOnly) {
      auto made = draw::makeView(document, spec);
      if (!made) continue;
      view = std::move(*made);
    }
    WindAreaDrawing wind;  // lane draw4
    // The areas are of the building's outline: the grid's marks (and the crowding of half-bay ones, docs/437 抜け 4) are
    // not needed here; the elevation sheets have them.
    view.grids.clear();
    // Lane draw4 (製図レビュー 3 N-7): the 見付面積算定図 draws the outline the areas are of, as a 求積図 draws its parts: the
    // ground line and the levels kept, the elevation's own lines and words (windows, siding, the 延焼のおそれのある部分's
    // lines drawn in the same dashed colour as the FL+1,350 lines) left to the elevations, so the parts' dimensions and
    // areas are read over nothing else.
    view.items.erase(std::remove_if(view.items.begin(), view.items.end(), [](const draw::Item& i) { return i.pen != draw::Pen::Ground; }),
                     view.items.end());
    view.bracingMarks.clear();
    view.dimensions.clear();
    view.airflows.clear();
    const double u0 = view.minU - 600, u1 = view.maxU + 600;
    for (const Storey& s : storeys) {
      draw::Item cut;
      cut.kind = draw::Item::Kind::Line;
      cut.pen = draw::Pen::HeightReview;  // a dashed coloured line, as a limit drawn on the elevation
      // lane draw6 (区切りの点検 C-2): its own row in the legend, in its own words (the pen's row says 高さ制限（未確認）)
      cut.legend = kWindAreaLineLegend;
      cut.points = {gp_Pnt2d(u0, s.cut), gp_Pnt2d(u1, s.cut)};
      view.items.push_back(cut);
      draw::Item label;
      label.kind = draw::Item::Kind::Text;
      label.pen = draw::Pen::Text;
      label.height = 2.5;
      label.hAlign = 0;
      label.vAlign = 0;
      label.points = {gp_Pnt2d(u1 + 200, s.cut + 100)};
      label.text = s.name + "の見付面積（FL+1,350 より上）";
      view.items.push_back(label);
    }
    // (lane draw6, 区切りの点検 C-1: the input and the model's rough estimate per storey are no longer written here: the
    // sheet gives each storey's 見付面積 once, below)
    // Lane draw4 (製図レビュー 3 N-7; 施行規則 第1条の3 表二の求積図「…の求積に必要な…各部分の寸法及び算式」と同じ表し方): the
    // part each storey counts drawn as the 求積図's parts are: from the storey's FL+1,350 line to the next storey's (the top
    // storey's: to the top), each part its width and heights and its code with its area, the formulas in the table beside;
    // the storey's 見付面積 the sum of its parts and those of the storeys over it (a storey's area is all of the outline
    // above its line).
    {
      draw::Table table{std::string("見付面積の求積表（") + direction + " 方向）", {"符号", "範囲", "算式 (mm)", "面積 (m²)"}, {}, {}};
      // (the table is kept for the parts' sums; the drawing gives each part's width, heights and area, the notes the sums)
      const gp_Pnt o = spec.frame.Location();
      const gp_Vec xd(spec.frame.XDirection()), yd(spec.frame.YDirection());
      std::vector<double> sums(storeys.size(), 0.0);
      for (std::size_t k = 0; k < storeys.size(); ++k) {
        const double lo = storeys[k].cut, hi = k + 1 < storeys.size() ? storeys[k + 1].cut : std::numeric_limits<double>::infinity();
        std::vector<std::vector<gp_Pnt2d>> loops;
        for (const auto& polygon : construction::windOutlines(document, std::string(direction) == "X", lo, hi)) {
          std::vector<gp_Pnt2d> loop;
          for (const auto& [h, z] : polygon) {
            const gp_Pnt p = std::string(direction) == "X" ? gp_Pnt(o.X(), h, z) : gp_Pnt(h, o.Y(), z);
            // to the millimetre on the drawing (the dimensions whole millimetres, as the formula writes them)
            loop.emplace_back(std::round(gp_Vec(o, p).Dot(xd)), std::round(gp_Vec(o, p).Dot(yd)));
          }
          loops.push_back(std::move(loop));
        }
        const std::string range = storeys[k].name + "の FL+1,350 から" +
                                  (k + 1 < storeys.size() ? storeys[k + 1].name + "の FL+1,350 まで" : std::string("上"));
        sums[k] = detail::areaPiecesOf(view, table, loops, std::to_string(k + 1) + "-", range, scale);
      }
      // Lane draw6 (区切りの点検 C-1): one 見付面積 per storey on paper, the one the wall calculation uses (its input: the
      // 壁量計算表 reads it); with the parts' sum as its formula when they agree (to the 0.01 m² written), alone when not
      // (check_drawing_set says they differ: wind_area_differs); the parts' sum when nothing is given.
      wind.direction = direction;
      wind.storeys.resize(storeys.size());
      double above = 0.0;
      for (std::size_t k = storeys.size(); k-- > 0;) {
        above += sums[k];
        std::string formula;
        for (std::size_t j = k; j < storeys.size(); ++j) formula += (formula.empty() ? "" : " ＋ ") + std::to_string(j + 1) + "- の合計";
        const auto given = std::string(direction) == "X" ? storeys[k].givenX : storeys[k].givenY;
        const double parts = above / 1e6;
        wind.storeys[k] = {storeys[k].name, parts, given};
        table.rows.push_back({"", storeys[k].name + "の見付面積", formula, fixed(parts, 2)});
        std::string note;
        if (!given)
          note = storeys[k].name + "の見付面積 ＝ " + formula + " ＝ " + fixed(parts, 2) + " m²（壁量計算の入力は未入力）";
        else if (std::llround(*given * 100) == std::llround(parts * 100))
          note = storeys[k].name + "の見付面積 ＝ " + formula + " ＝ " + fixed(*given, 2) + " m²（壁量計算に使った値）";
        else
          note = storeys[k].name + "の見付面積 " + fixed(*given, 2) + " m²（壁量計算に使った値）";
        view.calculationNotes.push_back(note);
      }
      view.calculationNotes.push_back("区画（1-1、2-1 …）は各階の FL+1,350 の線から上の外形を、幅・高さの寸法と面積で示す。外形はモデルの見える形を"
                                      "投影した物（窓などの開口は壁に含める。セル 25 mm の外形を直線にまとめた値。寸法は mm）。");
      wind.tables.clear();
    }
    view.calculationNotes.push_back(std::string(direction) +
                                    " 方向の風を受ける面（" + viewer + "に投影）。各階の床面から 1.35 m 以下の部分を除いた見付面積で、"
                                    "壁量計算（昭56建告1100号 第三第1項第二号）に使う。");
    wind.name = spec.title;
    wind.view = std::move(view);
    out.push_back(std::move(wind));
  }
  return out;
}

std::vector<WindAreaShortfall> windAreaShortfalls(const Document& document) {
  if (document.settings().wallCalculation == "{}") return {};
  return document.keptButDevices<std::vector<WindAreaShortfall>>("wind_area_shortfalls", [&] {
    std::vector<WindAreaShortfall> out;
    const auto made = construction::checkWallQuantity(document);
    if (!made) return out;
    const json report = json::parse(*made, nullptr, false);
    if (!report.is_object()) return out;
    const json inputs = report.value("inputs", json::object());
    if (!inputs.contains("wind_coefficient_cm_m2") || !inputs.at("wind_coefficient_cm_m2").is_number()) return out;
    const double coefficient = inputs.at("wind_coefficient_cm_m2").get<double>();
    const auto value = [](const json& row, const char* key) {
      return row.contains(key) && row.at(key).is_number() ? std::optional<double>(row.at(key).get<double>()) : std::nullopt;
    };
    std::vector<json> passed;
    for (const auto& row : report.value("rows", json::array()))
      if (row.value("status", std::string()) == "pass" && value(row, "existing_m")) passed.push_back(row);
    if (passed.empty()) return out;
    const auto shortOf = [&](const std::vector<WindAreaDrawing>& drawings) {
    out.clear();
    for (const json& row : passed) {
      const std::string name = row.value("name", std::string()), direction = row.value("direction", std::string());
      for (const WindAreaDrawing& d : drawings) {
        if (d.direction != direction) continue;
        for (const WindAreaStorey& s : d.storeys) {
          if (s.name != name || !s.usedM2 || std::llround(s.partsM2 * 100) <= std::llround(*s.usedM2 * 100)) continue;
          WindAreaShortfall w;
          w.floor = row.at("floor").is_string() ? row.at("floor").get<std::string>() : row.at("floor").dump();
          w.storey = name;
          w.direction = direction;
          w.usedM2 = *s.usedM2;
          w.partsM2 = s.partsM2;
          w.existingM = *value(row, "existing_m");
          w.requiredM = std::max(value(row, "earthquake_m").value_or(0.0), std::round(s.partsM2 * 100) / 100 * coefficient / 100);
          if (w.existingM + 1e-10 >= w.requiredM) continue;
          char text[640];
          std::snprintf(text, sizeof text,
                        "%s %s 方向：見付面積の入力 %.2f m² が算定図の区画の和 %.2f m² より小さい。区画の和では必要壁量 %.0f cm に対し"
                        "存在壁量 %.0f cm で不足（令第46条第4項）",
                        name.c_str(), direction.c_str(), w.usedM2, w.partsM2, std::ceil(w.requiredM * 100 - 1e-6), std::floor(w.existingM * 100 + 1e-6));
          w.text = text;
          if (row.contains("walls_left_out")) {  // lane wallpart1 (docs/406 その 33): not told short without a wall that may count
            w.toConfirm = true;
            if (const auto at = w.text.find(" cm で不足（"); at != std::string::npos)
              w.text.replace(at, std::string(" cm で不足（").size(),
                             " cm（数えていない壁 " + std::to_string(row.at("walls_left_out").size()) + " 枚を除く）で、要確認（");
          }
          out.push_back(std::move(w));
        }
      }
    }
    };
    // Lane drawspeed1: by the areas alone; the two elevations are drawn (most of the check's time) only when a storey is short
    // by them: the drawing is what the words point to, and with no elevation to be had nothing is told of it.
    shortOf(windAreas(document, 100.0, true));
    if (!out.empty()) shortOf(windAreaDrawings(document));
    return out;
  });
}

// ---------------------------------------------------------------------------------------------------------------
// 25: the 仕様基準 checklist.

namespace {
struct ChecklistRow {
  std::string section, part, need, value, verdict;
};

// The worst of the verdicts of one part, in the checklist's words.
std::string checklistVerdict(const std::vector<std::string>& verdicts) {
  bool fails = false, open = false, any = false;
  for (const std::string& v : verdicts) {
    any = true;
    if (v.find("不足") != std::string::npos) fails = true;
    else if (v.find("未評価") != std::string::npos || v.find("未入力") != std::string::npos || v.find("要確認") != std::string::npos ||
             v.find("図で確認") != std::string::npos)
      open = true;
  }
  return !any ? "該当なし" : fails ? "不適" : open ? "要確認" : "適";
}

std::vector<ChecklistRow> checklistRows(const Document& document) {
  std::vector<ChecklistRow> out;
  const int region = energyRegion(document);
  if (envelopeRoute(document) != "spec" || region < 1 || region > 8) return out;
  // 1. 断熱材の熱抵抗 (告示第266号 1(2)ロ(イ), 一戸建て・木造軸組構法).
  const draw::Table insulation = insulationSpecificationTable(document);
  for (const char* part : {"屋根", "天井", "壁", "床"}) {
    std::vector<std::string> verdicts;
    Words needs, values;
    for (const auto& r : insulation.rows) {
      if (r.size() < 7 || r[0].rfind(part, 0) != 0) continue;
      if (r[0] == "床（外気に接する部分）") continue;  // lane energyext: its own row below
      verdicts.push_back(r[6]);
      if (r[3] == "未入力" && r[2] == "—") {  // lane codereview3: parts with no insulation given
        values.add("断熱材の入力なし " + r[4] + " か所");
        continue;
      }
      needs.add(r[5]);
      values.add(r[1] + " " + r[2] + " mm " + r[3]);
    }
    out.push_back({"1 断熱材の熱抵抗", std::string(part) + (std::string(part) == "床" ? "（その他の部分）" : ""),
                   needs.empty() ? "" : needs.joined("・"), values.empty() ? "該当部位なし" : values.joined("、"),
                   checklistVerdict(verdicts)});
  }
  if (out[0].verdict == "該当なし" && out[1].verdict == "該当なし") {  // lane lawsafe1 E4: every house has a roof or a ceiling
    out[1].value = "未入力（モデルに屋根も天井も無い）";
    out[1].verdict = "未入力";
  }
  {
    // Lane energyext: the floors given as 外気に接する部分 (insulation_exposure), their own row of the notice.
    std::vector<std::string> verdicts;
    Words needs, values;
    for (const auto& r : insulation.rows) {
      if (r.size() < 7 || r[0] != "床（外気に接する部分）") continue;
      verdicts.push_back(r[6]);
      needs.add(r[5]);
      values.add(r[1] + " " + r[2] + " mm " + r[3]);
    }
    for (const Object& o : document.objects())  // given as such, without insulation
      if (attr(o, "kind") == "slab" && attr(o, "insulation_exposure") == "outside_air") {
        const json j = json::parse(attr(o, "insulation"), nullptr, false);
        if (j.is_object() && !j.value("material", std::string()).empty()) continue;
        values.add(o.name + " 断熱材の入力なし");
        verdicts.push_back("未入力");
      }
    if (!values.empty())
      out.push_back({"1 断熱材の熱抵抗", "床（外気に接する部分）", needs.empty() ? "" : needs.joined("・"), values.joined("、"),
                     checklistVerdict(verdicts)});
  }
  // 土間床等の外周部分の基礎壁: 外気に接する部分 (告示第266号 1(2)ロ(イ)の表 木造軸組構法 1・2 3.5、3 3.5、4 1.7、5〜7 1.7、8 なし;
  // 国土交通省の告示本文 PDF、最終改正 令和6年告示第975号、2026-12-06 読んだ) and, lane energyext, その他の部分 (同 1・2 1.2、3 1.2、
  // 4 0.5、5〜7 0.5、8 なし; 同 PDF p.6、2026-12-17 読んだ, docs/lanes/energydoc.md). A stem not given (insulation_exposure) is
  // 外気に接する部分, as before.
  // Lane energyfix: the stems as every sheet reads them (FoundationInsulation.h). One not given is compared with both
  // values and stands in the 外気に接する部分 row, said so.
  const auto stems = foundationStemInsulation(document);
  for (const bool other : {false, true}) {
    const double need = other ? (region <= 3 ? 1.2 : region <= 7 ? 0.5 : -1) : (region <= 3 ? 3.5 : region <= 7 ? 1.7 : -1);
    std::vector<std::string> verdicts;
    Words values;
    int notGiven = 0;
    for (const FoundationStemInsulation& stem : stems) {
      if ((stem.exposure == "other") != other) continue;
      if (stem.text.empty()) values.add(stem.name + " 断熱材の入力なし");
      else values.add(stem.material + " " + thicknessText(stem.thickness) + " mm " + (stem.resistance > 0 ? "R=" + fixed(stem.resistance, 2) : std::string("R 未入力")));
      verdicts.push_back(stem.verdict);
      notGiven += stem.exposure.empty();
    }
    if (other && values.empty()) continue;  // その他の部分: a row only when some stem is given so
    // Lane auditfix2 (審査の目 B-16): 土間床等 in the model and no stem's insulation: there is such a part, not given yet (the
    // 断熱範囲図 says so; 「該当部位なし」 here).
    if (values.empty() && need >= 0)
      if (const auto earths = earthFloorsIn(document); !earths.empty()) {
        std::string names;
        for (const auto& e : earths) names += (names.empty() ? "" : "・") + e.name;
        values.add("未入力（土間「" + names + "」の周りの基礎の立上りの断熱）");
        verdicts.push_back("未入力");
      }
    out.push_back({"1 断熱材の熱抵抗", std::string("土間床等の外周部分の基礎壁（") + (other ? "その他の部分" : "外気に接する部分") + "）",
                   need < 0 ? "基準なし" : "R≧" + fixed(need, 1),
                   values.empty() ? "該当部位なし"
                                  : values.joined("、") + (notGiven > 0 ? "（外気に接するかの入力が無い基礎壁 " + std::to_string(notGiven) + " を含む）" : std::string()),
                   verdicts.empty() ? "該当なし" : need < 0 ? "該当なし" : checklistVerdict(verdicts)});
  }
  // Lane lawsafe1 E4: and a floor or an earth floor.
  if (region <= 7 && std::none_of(out.begin(), out.end(), [](const ChecklistRow& r) {
        return (r.part.rfind("床", 0) == 0 || r.part.rfind("土間床等", 0) == 0) && r.verdict != "該当なし";
      }))
    for (ChecklistRow& r : out)
      if (r.part == "床（その他の部分）") r.value = "未入力（モデルに床も土間床等も無い）", r.verdict = "未入力";
  // 2. 開口部の熱貫流率・日射遮蔽 (告示第266号 1(3)).
  const draw::Table openings = openingSpecificationTable(document);
  for (const char* part : {"窓", "ドア"}) {
    std::vector<std::string> verdicts;
    Words needs, values;
    for (const auto& r : openings.rows) {
      // Lane lawsafe1 E7, E3: an opening with no fitting and a 天窓 stand with the windows.
      if (r.size() < 8 || (r[0] != part && !(std::string(part) == "窓" && (r[0] == "開口（建具なし）" || r[0] == "天窓")))) continue;
      verdicts.push_back(r[7]);
      needs.add(r[6]);
      values.add(r[1] + " " + r[3]);
    }
    out.push_back({"2 開口部", part, needs.empty() ? "" : needs.joined("・"), values.empty() ? "該当部位なし" : values.joined("、"),
                   checklistVerdict(verdicts)});
  }
  // 3. 設備機器 (告示第266号 2): which machines meet the notice is in their catalogues; the words given are compared only
  // where they name the machine the notice names.
  const auto items = Modeler::equipmentOf(document);
  // Lane lawaudit1: the notice asks it of the machines the house takes (「単位住戸に採用する給湯設備」, 「非居室に白熱灯…を採用しない」):
  // 適 only when every machine of the kind says so. One LED lamp beside a 白熱灯, one エコキュート beside another heater, was 適.
  const auto named = [](const std::string& all, std::initializer_list<const char*> words) {
    for (const char* w : words)
      if (all.find(w) != std::string::npos) return true;
    return false;
  };
  const auto every = [&](const char* kind, const std::function<bool(const std::string&)>& meets) {
    bool any = false;
    for (const auto& e : items) {
      if (e.kind != kind) continue;
      any = true;
      if (!meets(e.name + " " + e.model + " " + e.value)) return false;
    }
    return any;
  };
  const auto listed = [&](const char* kind) {
    Words w;
    for (const auto& e : items)
      if (e.kind == kind) w.add(e.name + (e.model.empty() ? "" : " " + e.model) + (e.value.empty() ? "" : " " + e.value));
    return w;
  };
  // A number written after `label` in a machine's words ("モード熱効率 83.7%", "比消費電力 0.3").
  const auto figure = [](const std::string& all, const char* label) -> std::optional<double> {
    const std::size_t at = all.find(label);
    if (at == std::string::npos) return std::nullopt;
    const char* from = all.c_str() + at + std::string(label).size();
    while (*from == ' ' || *from == ':' || *from == '=') ++from;
    char* end = nullptr;
    const double v = std::strtod(from, &end);
    if (end == from) return std::nullopt;
    return v;
  };
  for (const auto& [kind, part] : {std::pair{"heating_cooling", "暖冷房設備"}, std::pair{"ventilation", "換気設備"},
                                   std::pair{"hot_water", "給湯設備"}, std::pair{"lighting", "照明設備"}}) {
    const Words given = listed(kind);
    std::string verdict = given.empty() ? "未入力" : "要確認";
    std::string need;
    if (std::string(kind) == "hot_water") {
      need = region <= 4 ? "石油 81.3％・ガス 83.7％以上、又は CO2 冷媒の電気ヒートポンプ（効率の下限あり）"
                         : "石油 77.8％・ガス 78.2％以上、又は CO2 冷媒の電気ヒートポンプ給湯機";
      // 石油・ガスの給湯機：モード熱効率が両方の下限（1〜4 地域 83.7、5〜7 地域 78.2）以上なら、燃料によらず満たす。
      if (every(kind, [&](const std::string& all) {
            const auto eff = figure(all, "モード熱効率");
            return (region >= 5 && named(all, {"エコキュート", "CO2", "自然冷媒"})) || (eff && *eff + 1e-9 >= (region <= 4 ? 83.7 : 78.2));
          }))
        verdict = "適";
    } else if (std::string(kind) == "lighting") {
      need = "非居室に白熱灯又はこれと同等以下の照明を使わない";
      if (every(kind, [&](const std::string& all) { return named(all, {"LED", "蛍光灯"}) && !named(all, {"白熱"}); })) verdict = "適";
    } else if (std::string(kind) == "ventilation") {
      need = "比消費電力 0.3 W/(m³/h) 以下、又は内径 75 mm 以上のダクト式第二種・第三種・壁付式第二種・第三種など";
      if (every(kind, [&](const std::string& all) {
            auto w = figure(all, "比消費電力");
            if (w && named(all, {"熱交換"})) {  // lane lawsafe1 E10: 告示第266号 2(3)イ: divided by the 有効換気量率
              const auto rate = figure(all, "有効換気量率");
              if (rate && *rate > 0 && *rate <= 1) *w /= *rate;
              else if (rate && *rate > 1 && *rate <= 100) *w /= *rate / 100;  // written in %
              else w.reset();
            }
            return (w && *w <= 0.3 + 1e-9) || named(all, {"壁付式第二種", "壁付式第三種", "壁付け式第二種", "壁付け式第三種"});
          }))
        verdict = "適";
    } else {
      need = "ルームエアコンは 能力÷消費電力 が告示の式以上、ほか告示の機器";
    }
    out.push_back({"3 設備機器", part, need, given.empty() ? "未入力（機器表）" : given.joined("、"), verdict});
  }
  return out;
}
}  // namespace

draw::Table energySpecChecklist(const Document& document) {
  draw::Table t;
  t.title = "省エネ基準適否チェックリスト（仕様基準）";
  t.headers = {"確認", "部位", "基準値", "この建物", "適否(参考)"};
  const auto rows = checklistRows(document);
  if (rows.empty()) return t;
  bool fails = false, open = false;
  for (const ChecklistRow& r : rows) {
    t.rows.push_back({r.section, r.part, r.need, r.value, r.verdict});
    fails = fails || r.verdict == "不適";
    open = open || r.verdict == "要確認" || r.verdict == "未入力";
  }
  t.rows.push_back({"判定", "すべて「適」又は「該当なし」で適合", "", "", fails ? "不適あり" : open ? "要確認あり" : "適（参考）"});
  t.notes = {"仕様基準（平成28年国土交通省告示第266号、最終改正 令和6年告示第975号）の 1(2) 断熱材の熱抵抗・1(3) 開口部・2 設備機器を、"
             "断熱仕様表・開口部仕様表・機器表の値で一つの表にしました（熊本県の作成例 添付3 の形）。告示の本文は国土交通省の PDF で読んだ"
             "（2026-11-21・2026-12-06。e-Gov には無い）。",
             std::to_string(energyRegion(document)) +
                 " 地域・一戸建て・木造軸組構法の値。床は「その他の部分」、基礎壁は「外気に接する部分」の値で比べています。",
             "設備機器は、機器の種類と効率をカタログで確かめる物です。給湯（5〜7 地域の CO2 冷媒ヒートポンプ）と照明（LED・蛍光灯）は、"
             "入れた名前に機器の種類が書いてある時、給湯（石油・ガス）のモード熱効率と換気の比消費電力は入れた数字が書いてある時だけ"
             "「適」にしています。設備の「要確認」は、カタログで確かめる事です。",
             "参考の照合で、適合の判定（審査）ではありません。"};
  return t;
}

std::vector<PermitCheck> energyChecklistStageRows(const Document& document) {
  std::vector<PermitCheck> out;
  const auto rows = checklistRows(document);
  if (rows.empty()) {
    out.push_back({"まだ確かめていない事", "未評価",
                   "仕様基準の値（地域ごとの断熱材の熱抵抗・開口部の熱貫流率など）との比較、外皮の性能・一次エネルギー消費量の計算、"
                   "省エネ基準への適合。告示の原文を確かめてから照らします。",
                   {}});
    return out;
  }
  int ok = 0, fail = 0, open = 0, none = 0;
  bool envelopeOpen = false, missing = false;
  std::string lines;
  for (const ChecklistRow& r : rows) {
    if (r.verdict == "適") ++ok;
    else if (r.verdict == "不適") ++fail;
    else if (r.verdict == "該当なし") ++none;
    else ++open;
    if (r.verdict == "未入力") missing = true;
    if (r.verdict == "要確認" && r.section.rfind("3", 0) != 0) envelopeOpen = true;
    if (r.verdict != "適" && r.verdict != "該当なし") lines += "\n・" + r.part + "：" + r.verdict;
  }
  // The equipment's 要確認 (the catalogue's figures the words given do not carry) is the person's to check with the
  // catalogue: told, not counted as left (it would never clear). A shortfall, a missing input or an envelope part not
  // compared is.
  const std::string state = fail > 0 ? "規定外" : missing ? "未入力" : envelopeOpen ? "要確認" : open > 0 ? "参考" : "参考値内";
  out.push_back({"仕様基準の照合（チェックリスト）", state,
                 "適 " + std::to_string(ok) + "・不適 " + std::to_string(fail) + "・要確認／未入力 " + std::to_string(open) + "・該当なし " +
                     std::to_string(none) + "（省エネ基準適否チェックリストの表）。" + lines,
                 {}, state != "参考値内" && state != "参考"});
  out.push_back({"まだ確かめていない事", "参考",
                 "設備機器の効率（カタログの値）と告示の機器の種類の照合、熱貫流率 U による部位の確かめ方。適合の判定は審査で行います。", {}});
  return out;
}

// ---------------------------------------------------------------------------------------------------------------
// Lane hdraw (#7): the 計画概要's rows for the 住宅用防災機器 and the 換気.

std::vector<std::vector<std::string>> outlineEquipmentRows(const Document& document) {
  // One row (住宅用防災機器／換気設備): a row each ran the outline onto a second sheet.
  // 住宅用防災機器 (消防法第9条の2): the detectors placed in the model, by kind, under the region's ordinance.
  int smoke = 0, heat = 0;
  for (const auto& d : Modeler::devicesIn(document)) {
    if (d.kind == "smoke_detector") ++smoke;
    if (d.kind == "heat_detector") ++heat;
  }
  // Short: a wider cell pushed the outline's notes column onto sheets of their own (the table's columns do not wrap).
  std::string alarms = "住警器";
  if (smoke > 0) alarms += " 煙式 " + std::to_string(smoke);
  if (heat > 0) alarms += (smoke > 0 ? "・" : " ") + std::string("熱式 ") + std::to_string(heat);
  alarms += smoke + heat == 0 ? " 未入力" : " 個";
  std::string law = "消防法第9条の2";
  if (const Region* region = regionOf(document); region && !region->homeFireAlarms.source.url.empty()) {
    const auto& src = region->homeFireAlarms.source;
    law += "・" + (src.citation.empty() ? src.title : src.citation);
  }
  // 換気 (令第20条の8): the ventilation equipment given and the whole house's airflows (必要換気量の計算（全体）).
  Words machines;
  for (const auto& e : Modeler::equipmentOf(document))
    if (e.kind == "ventilation") machines.add(e.name.empty() ? std::string("換気設備") : e.name);
  const std::string air = machines.empty() ? std::string("換気 未入力") : machines.joined("、");
  return {{"住宅用防災機器・換気設備", alarms + "／" + air, law + "。令第20条の8（必要換気量の計算（全体））"}};
}

}  // namespace sbr::doc
