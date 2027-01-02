// docs/lanes/rules-fire.md (A2-4・A4-4). See RegionalRules.h.
#include "sbr/doc/Counted.h"  // lane lowerfix2
#include "sbr/doc/RegionalRules.h"

#include "sbr/doc/SlopedCeiling.h"
#include "sbr/doc/CeilingHeight.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>
#include <map>
#include <optional>
#include <set>

#include <Bnd_Box.hxx>
#include <IntCurvesFace_ShapeIntersector.hxx>
#include <TopoDS_Shape.hxx>
#include <gp_Dir.hxx>
#include <gp_Lin.hxx>
#include <gp_Vec.hxx>

#include "sbr/doc/Basement.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Region.h"
#include "sbr/doc/Schedules.h"  // lane bugfix5: isFloorLevelName

#include <nlohmann/json.hpp>

namespace sbr::doc {
namespace {

// The national values (総務省令第138号 第7条 第2号・第3号, e-Gov 2026-12-02); a region's data may give its own.
constexpr double kCeilingFromWallM = 0.6;
constexpr double kWallBelowCeilingMinM = 0.15, kWallBelowCeilingMaxM = 0.5;  // 同 第7条第2号ロ（2026-12-02 smallfix も読んだ）
constexpr double kFromAirOutletM = 1.5;

// docs/lanes/smallfix.md: the members' roles that are beams (as ConstructionCheck reads them; not the lintels, in the walls).
bool isBeamRole(const std::string& role) {
  static const std::set<std::string> roles{"floor_beam", "rim_beam", "eave_beam", "roof_beam", "floor_girder",
                                           "beam",       "girder",   "purlin",    "ridge"};
  return roles.count(role) > 0;
}
constexpr double kStairReachMm = 900.0;  // decided here: the 上端 is the stair's plan and 900 mm round it

constexpr const char* kNationalBasis =
    "消防法施行令 第5条の7・住宅用防災機器の設置及び維持に関する条例の制定に関する基準を定める省令（平成16年総務省令第138号）"
    "第4条・第7条（e-Gov 法令検索、2026-12-02 に読んだ現行）";

std::string metres(double mm) {
  char b[32];
  std::snprintf(b, sizeof b, "%.2f", mm / 1000.0);
  return b;
}

struct Storey {
  std::string id, name;
  double elevation = 0;
  bool basement = false;
};

std::vector<Storey> storeysOf(const Document& document) {
  std::vector<Storey> out;
  for (const FloorLevel& l : buildingStoreys(document))  // lane lawaudit1: one per storey, not RFL nor a loft's floor
    out.push_back({l.id, l.name, l.elevation, levelIsBasement(document, l)});
  std::sort(out.begin(), out.end(), [](const Storey& a, const Storey& b) { return a.elevation < b.elevation; });
  return out;
}

// The storey a height is on: the highest whose floor is at or under it (-1: under every one).
int storeyAt(const std::vector<Storey>& storeys, double z) {
  int at = -1;
  for (int i = 0; i < static_cast<int>(storeys.size()); ++i)
    if (storeys[i].elevation <= z + 1.0) at = i;
  return at;
}

bool inside(const std::vector<gp_Pnt>& poly, double x, double y) {
  bool in = false;
  for (size_t i = 0, j = poly.size() - 1; i < poly.size(); j = i++) {
    const double xi = poly[i].X(), yi = poly[i].Y(), xj = poly[j].X(), yj = poly[j].Y();
    if ((yi > y) != (yj > y) && x < (xj - xi) * (y - yi) / (yj - yi) + xi) in = !in;
  }
  return in;
}

double toEdges(const std::vector<gp_Pnt>& poly, double x, double y) {
  double best = std::numeric_limits<double>::max();
  for (size_t i = 0, j = poly.size() - 1; i < poly.size(); j = i++) {
    const double ax = poly[j].X(), ay = poly[j].Y(), bx = poly[i].X(), by = poly[i].Y();
    const double dx = bx - ax, dy = by - ay, len = dx * dx + dy * dy;
    double t = len > 0 ? ((x - ax) * dx + (y - ay) * dy) / len : 0.0;
    t = std::clamp(t, 0.0, 1.0);
    best = std::min(best, std::hypot(x - (ax + t * dx), y - (ay + t * dy)));
  }
  return best;
}

bool has(const std::string& text, const char* word) { return text.find(word) != std::string::npos; }

// Lane lawsafe1: a room of no kind (roomKinds() has no word of its name) that is plainly none slept in: by its name, its
// daylight kind (居室でない) or its part of the floor area ratio (車庫・備蓄倉庫 …).
bool plainlyNotSleptIn(const std::string& name, const RoomRow* row) {
  if (namedAsVoid(name) || (row && namedAsVoid(row->use)) || (row && (row->daylightKind == "none" || (!row->ratioPart.empty() && row->ratioPart != "basement_dwelling")))) return true;
  if (has(name, "部屋")) return false;  // 「車庫の上の部屋」
  for (const char* word : {"パントリー", "家事", "ユーティリティ", "ランドリー", "シューズ", "SIC", "SCL", "WCL", "クロゼット", "クローク", "食品庫", "土間",
                           "ポーチ", "テラス", "バルコニー", "ベランダ", "物置", "車庫", "ガレージ", "床の間", "踏込", "板の間", "広縁", "縁側", "通路",
                           "風除室", "機械室", "設備", "エレベーター", "パイプスペース", "店舗"})
    if (has(name, word)) return true;
  return name == "PS" || name == "EV" || name == "DS" || name == "CL";
}

}  // namespace

std::vector<RoomCeiling> roomCeilings(const Document& document) {
  std::vector<RoomCeiling> out;
  const auto storeys = storeysOf(document);
  std::map<ObjectId, RoomRow> rows;
  for (const RoomRow& r : roomSchedule(document).rows) rows[r.id] = r;
  for (const RoomInfo& r : Modeler::roomsIn(document)) {
    if (!r.closed) continue;
    const auto row = rows.find(r.id);
    const int s = storeyAt(storeys, r.at.Z());
    if (row == rows.end() || !(row->second.ceilingHeight > 0) || s < 0) continue;
    RoomCeiling c;
    c.outline = r.innerKnown && r.inner.size() >= 3 ? r.inner : r.centre;
    if (c.outline.size() < 3) continue;
    c.floorZ = storeys[s].elevation;
    c.nextFloorZ = s + 1 < static_cast<int>(storeys.size()) ? storeys[s + 1].elevation : std::numeric_limits<double>::max();
    c.ceilingZ = ceilingUndersideZ(c.floorZ, row->second.floorOffset, row->second.ceilingHeight);
    if (auto sloped = slopedCeilingOfRoom(document, r.id)) c.sloped = std::make_shared<const SlopedCeiling>(std::move(*sloped));
    out.push_back(std::move(c));
  }
  return out;
}

double RoomCeiling::ceilingAt(double x, double y) const {
  if (sloped)
    if (const auto z = slopedCeilingZ(*sloped, x, y)) return *z;
  return ceilingZ;
}

double deviceStoreyZ(const std::vector<RoomCeiling>& ceilings, const gp_Pnt& at) {
  for (const RoomCeiling& c : ceilings)
    if (c.sloped && at.Z() >= c.nextFloorZ - 10.0 && at.Z() <= c.ceilingAt(at.X(), at.Y()) + 100.0 && inside(c.outline, at.X(), at.Y()))
      return c.nextFloorZ - 10.0;
  return at.Z();
}

std::optional<double> ceilingOver(const std::vector<RoomCeiling>& ceilings, const gp_Pnt& at) {
  for (const RoomCeiling& c : ceilings)
    if (c.floorZ <= at.Z() + 1.0 && at.Z() + 1.0 < c.nextFloorZ && inside(c.outline, at.X(), at.Y())) return c.ceilingAt(at.X(), at.Y());
  return std::nullopt;
}

bool deviceOfStoreyBelow(const std::vector<RoomCeiling>& ceilings, const gp_Pnt& at, double cutZ) {
  return std::any_of(ceilings.begin(), ceilings.end(), [&](const RoomCeiling& c) {
    return c.nextFloorZ <= cutZ + 1.0 && c.floorZ <= at.Z() + 1.0 && at.Z() < c.nextFloorZ - 1.0 && inside(c.outline, at.X(), at.Y()) &&
           at.Z() <= c.ceilingAt(at.X(), at.Y()) + 1.0;
  });
}

// docs/lanes/smallfix4.md: the ordinance's name without its article (「横浜市火災予防条例 第35条の3」 → 「横浜市火災予防条例」),
// for the exemption's own article after it.
static std::string ordinanceName(const RegionSource& s) {
  const std::string t = s.citation.empty() ? s.title : s.citation;
  const auto at = t.find(" 第");
  return at == std::string::npos ? t : t.substr(0, at);
}

HomeFireAlarms homeFireAlarms(const Document& document) {
  HomeFireAlarms out;
  const auto storeys = storeysOf(document);
  const Region* region = regionOf(document);
  const RegionHomeFireAlarms* local =
      region && !region->homeFireAlarms.source.url.empty() ? &region->homeFireAlarms : nullptr;
  // docs/lanes/region-layers.md: the ordinance's value, else the region's guide's (解説, said so), else the national.
  const auto pick = [&](double own, double guide, double national, bool& fromGuide) {
    fromGuide = local && !(own > 0) && guide > 0;
    return 1000.0 * (local && own > 0 ? own : fromGuide ? guide : national);
  };
  bool wallFromGuide = false, outletFromGuide = false;
  const double fromWallMm = pick(local ? local->ceilingFromWallM : 0, local ? local->guidanceCeilingFromWallM : 0, kCeilingFromWallM, wallFromGuide);
  const double fromOutletMm = pick(local ? local->fromAirOutletM : 0, local ? local->guidanceFromAirOutletM : 0, kFromAirOutletM, outletFromGuide);
  const std::string layer = local ? region->layerOf("home_fire_alarms") : std::string();

  // The 避難階: the lowest storey not marked a basement (a storey with a door straight to the ground, 令13条1号).
  int evacuation = -1;
  for (int i = 0; i < static_cast<int>(storeys.size()) && evacuation < 0; ++i)
    if (!storeys[i].basement) evacuation = i;
  if (evacuation >= 0)
    out.notes.push_back("避難階は " + storeys[evacuation].name +
                        " としました（地階でない一番下の階。直接地上へ通ずる出入口が別の階にある時は、要る所が変わります）。");
  else if (storeys.empty())  // lane lawsafe1: the stairs were left out without a word
    out.notes.push_back("階のレベル（1FL など）が無いので、階段の感知器は見ていません（未評価）。階のレベルを登録します。");

  struct Alarm {
    Modeler::DeviceInfo info;
    int storey = -1;
  };
  std::vector<Alarm> alarms;
  std::vector<Modeler::DeviceInfo> outlets;
  const auto ceilings = roomCeilings(document);
  for (const auto& d : Modeler::devicesIn(document)) {
    if (d.kind == "smoke_detector" || d.kind == "heat_detector") {
      alarms.push_back({d, storeyAt(storeys, deviceStoreyZ(ceilings, d.position))});
      (d.kind == "smoke_detector" ? out.smoke : out.heat) += 1;
    } else if (d.kind == "supply_vent") {
      outlets.push_back(d);
    }
  }

  // The rooms: their outline (内法 where known) and kind.
  std::map<ObjectId, RoomRow> rows;
  for (const RoomRow& r : roomSchedule(document).rows) rows[r.id] = r;
  std::set<ObjectId> cooking;
  for (const VentilationPathRow& v : ventilationPaths(document))
    if (v.cooking) cooking.insert(v.room);
  struct Room {
    RoomInfo info;
    std::string kind;
    int storey = -1;
    bool habitable = false;
    std::optional<double> ceilingZ;  // docs/lanes/smallfix.md: the storey's FL + the floor's offset + 天井高さ (world)
    bool noCeiling = false;          // docs/lanes/smallrules.md: the roof's underside is its ceiling
  };
  std::vector<Room> rooms;
  // Lane lawsafe1: the rooms not looked at that may be slept in: said, and never a pass.
  std::string open, unnamed;
  for (const RoomInfo& r : Modeler::roomsIn(document)) {
    {
      const auto it = rows.find(r.id);
      const RoomRow* known = it == rows.end() ? nullptr : &it->second;
      const RoomKind* kind = known ? findRoomKind(known->kind) : nullptr;
      const std::string name = r.name.empty() ? "名前の無い室" : r.name;
      if (!r.closed && (kind ? kind->habitable : !plainlyNotSleptIn(r.name, known))) open += (open.empty() ? "" : "・") + name;
      if (r.closed && !kind && !plainlyNotSleptIn(r.name, known)) unnamed += (unnamed.empty() ? "" : "・") + name;
    }
    if (!r.closed) continue;
    Room room{r, {}, storeyAt(storeys, r.at.Z()), false, std::nullopt, false};
    if (const auto it = rows.find(r.id); it != rows.end()) {
      room.kind = it->second.kind;
      room.noCeiling = it->second.noCeiling;
      if (it->second.ceilingHeight > 0 && room.storey >= 0)
        room.ceilingZ = ceilingUndersideZ(storeys[room.storey].elevation, it->second.floorOffset, it->second.ceilingHeight);
    }
    const RoomKind* k = findRoomKind(room.kind);
    room.habitable = k && k->habitable;
    rooms.push_back(room);
  }
  if (!open.empty())
    out.notes.push_back("壁で閉じていない室（" + open + "）は、感知器が要るかを見ていません（未評価）。壁を閉じます。");
  if (!unnamed.empty())
    out.notes.push_back("室の種類が決まらない室（" + unnamed + "）は、寝る室かが分からず、感知器が要るかを見ていません（未評価）。室の種類を選びます。");
  const auto outline = [](const Room& r) -> const std::vector<gp_Pnt>& { return r.info.innerKnown && r.info.inner.size() >= 3 ? r.info.inner : r.info.centre; };
  const auto label = [&](const Room& r) {
    return (r.storey >= 0 ? storeys[r.storey].name + " " : std::string()) + r.info.name;
  };
  const auto count = [&](HomeFireAlarmPlace& p, const auto& isIn) {
    for (const Alarm& a : alarms)
      if (isIn(a)) (a.info.kind == "smoke_detector" ? p.smoke : p.heat) += 1;
  };

  // 令第5条の7第1項第1号イ: each room slept in (the room kind 寝室・個室).
  std::set<int> bedroomStoreys;
  for (const Room& r : rooms) {
    if (r.kind != "bedroom") continue;
    if (r.storey >= 0) bedroomStoreys.insert(r.storey);
    HomeFireAlarmPlace p{label(r), "消防法施行令 第5条の7第1項第1号イ（就寝の用に供する居室）", r.info.id};
    const auto& poly = outline(r);
    count(p, [&](const Alarm& a) { return a.storey == r.storey && poly.size() >= 3 && inside(poly, a.info.position.X(), a.info.position.Y()); });
    if (p.smoke > 0) p.state = "参考値内";
    else if (p.heat > 0) p.state = "要確認", p.note = "熱式だけ。就寝の居室は光電式（煙式）です";
    else p.state = "要確認", p.note = "感知器がありません";
    out.places.push_back(p);
  }

  // The stairs: their top and foot storeys and plan.
  struct Stair {
    ObjectId id;
    std::string name;
    int foot = -1, top = -1;
    Bnd_Box box;
  };
  std::vector<Stair> stairs;
  for (const Object& o : document.objects()) {
    const auto k = o.attributes.find("kind");
    if (k == o.attributes.end() || k->second != "stair") continue;
    const auto spec = stairInWorld(document, o);
    if (!spec) continue;
    stairs.push_back({o.id, o.name, storeyAt(storeys, spec->base), storeyAt(storeys, spec->base + spec->rise), document.worldBounds(o)});
  }
  const auto stairTop = [&](int storey, const std::string& basis) {
    bool any = false;
    for (const Stair& s : stairs) {
      if (s.top != storey || s.foot >= storey || s.box.IsVoid()) continue;
      any = true;
      double x0, y0, z0, x1, y1, z1;
      s.box.Get(x0, y0, z0, x1, y1, z1);
      HomeFireAlarmPlace p{storeys[storey].name + " 階段の上端（" + s.name + "）", basis, s.id};
      count(p, [&](const Alarm& a) {
        const double x = a.info.position.X(), y = a.info.position.Y();
        return a.storey == storey && x >= x0 - kStairReachMm && x <= x1 + kStairReachMm && y >= y0 - kStairReachMm &&
               y <= y1 + kStairReachMm;
      });
      if (p.smoke > 0) p.state = "参考値内";
      else if (p.heat > 0) p.state = "要確認", p.note = "熱式だけ。階段は光電式（煙式）です";
      else p.state = "要確認", p.note = "階段の上端（上の階の、階段とそのまわり 0.9 m の範囲）に感知器がありません";
      out.places.push_back(p);
    }
    if (!any)
      out.notes.push_back(storeys[storey].name + " から直下階へ下りる階段（階段ツールの物）が無いので、階段の上端は見ていません（未評価）。");
  };
  // ロ: a storey with a bedroom, not the 避難階, above it: its stair down, at the top.
  for (int s : bedroomStoreys)
    if (evacuation >= 0 && s > evacuation) stairTop(s, "消防法施行令 第5条の7第1項第1号ロ・省令第7条第1号（階段の上端）");
  // 省令第4条第2号: bedrooms on the 避難階 only: the top storey with a 居室, 「避難階から上方に
  // 数えた階数が二以上」: the 3rd or above (as 第1号 below; 消防安第220号: 3階建ての住宅の例). Lane lawaudit1: was the 2nd.
  if (evacuation >= 0 && !bedroomStoreys.empty() && *bedroomStoreys.rbegin() == evacuation && *bedroomStoreys.begin() == evacuation) {
    int topHabitable = -1;
    for (const Room& r : rooms)
      if (r.habitable && r.storey > topHabitable) topHabitable = r.storey;
    if (topHabitable >= evacuation + 2) stairTop(topHabitable, "省令第138号 第4条第2号（寝室が避難階だけの時、居室のある最上階からの階段の上端）");
  }
  // docs/lanes/smallrules.md: the 下端 of the stair coming down to a storey from the one above (省令第138号 第4条第1号・
  // 第3号ハ): on that storey, the stair's plan and 0.9 m round it (as the 上端). `exemptByTop`: none needed when the
  // stair's 上端 (the storey above, the same reach) has a smoke detector (第4条第1号ただし書き; heat only is not taken).
  // Returns the storeys of the places made.
  const auto inReach = [&](const Stair& s, int storey) {
    return [&s, storey](const Alarm& a) {
      double x0, y0, z0, x1, y1, z1;
      s.box.Get(x0, y0, z0, x1, y1, z1);
      const double x = a.info.position.X(), y = a.info.position.Y();
      return a.storey == storey && x >= x0 - kStairReachMm && x <= x1 + kStairReachMm && y >= y0 - kStairReachMm &&
             y <= y1 + kStairReachMm;
    };
  };
  const auto stairFoot = [&](int storey, const std::string& basis, bool exemptByTop) {
    bool any = false;
    for (const Stair& s : stairs) {
      if (s.foot != storey || s.top != storey + 1 || s.box.IsVoid()) continue;
      any = true;
      HomeFireAlarmPlace p{storeys[storey].name + " 階段の下端（" + s.name + "）", basis, s.id};
      count(p, inReach(s, storey));
      HomeFireAlarmPlace top{"", "", s.id};
      count(top, inReach(s, storey + 1));
      if (p.smoke > 0) p.state = "参考値内";
      else if (exemptByTop && top.smoke > 0)
        p.state = "参考値内", p.note = "同じ階段の上端（" + storeys[storey + 1].name + "）に感知器があるので、下端には要りません（ただし書き）";
      else if (p.heat > 0) p.state = "要確認", p.note = "熱式だけ。階段は光電式（煙式）です";
      else
        p.state = "要確認", p.note = "階段の下端（この階の、階段とそのまわり 0.9 m の範囲。踊り場の天井か壁）に感知器がありません" +
                                     std::string(exemptByTop ? "（同じ階段の上端に煙式があれば要りません）" : "");
      out.places.push_back(p);
    }
    if (!any)
      out.notes.push_back(storeys[storey].name + " へ直上階から下りてくる階段（階段ツールの物）が無いので、階段の下端は見ていません（未評価）。");
    return any;
  };
  // 省令第4条第1号: a bedroom two or more storeys above the 避難階 (counted from it, it not counted): on the storey two
  // below it, the 下端 of the stair coming down from the storey above (消防庁 消防安第220号: 3 階だけに寝室 → 2 階から 1 階に
  // 通ずる階段の下端).
  std::set<int> footStoreys;
  for (int s : bedroomStoreys)
    if (evacuation >= 0 && s >= evacuation + 2 && s - 2 >= 0 && footStoreys.insert(s - 2).second)
      stairFoot(s - 2, "省令第138号 第4条第1号（寝室が避難階から上方に数えて 2 以上の階にある時、下方に数えて 2 の階の階段の下端）", true);
  // 省令第4条第3号: a storey where none is needed by the above, with five or more 居室 of 7 m2 or more: イ the corridor;
  // without one, ロ the 上端 of the stair down from it; without that, ハ the 下端 of the stair coming down to it.
  {
    std::set<int> withPlaces = bedroomStoreys;
    for (const auto& p : out.places)
      for (const Stair& s : stairs)
        if (s.id == p.target) withPlaces.insert(p.what.find("下端") != std::string::npos ? s.foot : s.top);
    std::map<int, int> big;
    for (const Room& r : rooms)
      if (r.habitable && r.info.centreArea >= 7.0e6 - 1.0) ++big[r.storey];
    for (const auto& [s, n] : big) {
      if (n < 5 || s < 0 || withPlaces.count(s)) continue;
      const std::string why = storeys[s].name + " は 7 ㎡以上の居室が " + std::to_string(n) + " 室ある階";
      bool corridor = false;
      for (const Room& r : rooms) {
        if (r.storey != s || r.kind != "hall") continue;
        corridor = true;
        HomeFireAlarmPlace p{label(r) + "（廊下）", "省令第138号 第4条第3号イ（" + why + "の廊下）", r.info.id};
        const auto& poly = outline(r);
        count(p, [&](const Alarm& a) { return a.storey == r.storey && poly.size() >= 3 && inside(poly, a.info.position.X(), a.info.position.Y()); });
        if (p.smoke > 0) p.state = "参考値内";
        else if (p.heat > 0) p.state = "要確認", p.note = "熱式だけ。廊下はイオン化式か光電式（煙式）です";
        else p.state = "要確認", p.note = "感知器がありません";
        out.places.push_back(p);
      }
      if (corridor) continue;
      bool down = false;
      for (const Stair& st : stairs) down = down || (st.top == s && st.foot < s);
      if (down) stairTop(s, "省令第138号 第4条第3号ロ（" + why + "で廊下が無い時、直下階に通ずる階段の上端）");
      else if (s + 1 < static_cast<int>(storeys.size()))
        stairFoot(s, "省令第138号 第4条第3号ハ（" + why + "で廊下も直下階も無い時、直上階から通ずる階段の下端）", false);
      else
        out.notes.push_back(why + "ですが、廊下（室の種類「廊下・ホール・階段」）も階段も無いので、省令第138号 第4条第3号の所は見ていません（未評価）。");
    }
  }

  // The region's own places (横浜市: 台所; 東京都: 各居室・台所・階段). docs/lanes/region-layers.md: the basis names the
  // layer the ordinance came from (東京消防庁, 横浜市).
  if (local) {
    const std::string law = local->source.citation.empty() ? local->source.title : local->source.citation;
    const auto basisOf = [&](const RegionHomeFireAlarmPlace& extra) {
      return layer + "　" + law + (extra.article.empty() ? std::string() : "（" + extra.article + "）");
    };
    const auto inRoom = [&](const Room& r) {
      const auto& poly = outline(r);
      return [&, poly](const Alarm& a) { return a.storey == r.storey && poly.size() >= 3 && inside(poly, a.info.position.X(), a.info.position.Y()); };
    };
    for (const RegionHomeFireAlarmPlace& extra : local->extraPlaces) {
      if (extra.place == "kitchen") {
        for (const Room& r : rooms) {
          if (r.kind != "kitchen" && !cooking.count(r.info.id)) continue;
          HomeFireAlarmPlace p{label(r) + "（台所）", basisOf(extra), r.info.id};
          count(p, inRoom(r));
          if (p.smoke > 0) p.state = "参考値内";
          else if (p.heat > 0 && !extra.altKind.empty()) p.state = "参考値内", p.note = extra.altKind + "（" + extra.altNote + "）";
          else if (p.heat > 0) p.state = "参考値内", p.note = "熱式（" + extra.fallbackNote + "）";
          else p.state = "要確認", p.note = "感知器がありません（" + extra.kind + (extra.altKind.empty() ? "" : "か" + extra.altKind) + "）";
          out.places.push_back(p);
        }
      } else if (extra.place == "habitable_room") {
        // Every 居室 (寝室 already counted by the national rule above).
        for (const Room& r : rooms) {
          if (!r.habitable || r.kind == "bedroom") continue;
          HomeFireAlarmPlace p{label(r) + "（居室）", basisOf(extra), r.info.id};
          count(p, inRoom(r));
          if (p.smoke > 0) p.state = "参考値内";
          else if (p.heat > 0) p.state = "要確認", p.note = "熱式だけ。居室は" + extra.kind + "（煙式）です";
          else p.state = "要確認", p.note = "感知器がありません（" + extra.kind + "）";
          out.places.push_back(p);
        }
      } else if (extra.place == "stair_top") {
        // Every stair's top, whatever the bedrooms (the national rule's ones are not counted twice).
        std::set<int> done;
        for (const auto& p : out.places)
          for (const Stair& s : stairs)
            if (s.id == p.target) done.insert(s.top);
        std::set<int> tops;
        for (const Stair& s : stairs)
          if (s.top >= 0 && s.foot < s.top && !done.count(s.top)) tops.insert(s.top);
        for (int t : tops) stairTop(t, basisOf(extra));
      } else if (extra.place == "stair_bottom_two_below_top") {
        int topStorey = -1;
        for (const Stair& s : stairs) topStorey = std::max(topStorey, s.top);
        if (topStorey >= 2)
          out.notes.push_back(layer + "：" + law + "（" + extra.article + "）の、最上階から数えて 2 つ下の階の階段の下端は、ここでは"
                              "見ていません（3 階建ての時。数え方は消防署に確かめます）。");
      }
    }
    if (!local->note.empty()) out.notes.push_back(layer + "：" + local->note + "。");
    if (wallFromGuide || outletFromGuide)
      out.notes.push_back("感知器の位置の" + std::string(wallFromGuide ? "壁・はりから " + metres(fromWallMm) + " m" : "") +
                          (wallFromGuide && outletFromGuide ? "・" : "") +
                          (outletFromGuide ? "吹出し口から " + metres(fromOutletMm) + " m" : "") + " は、" +
                          (local->guidanceSource.title.empty() ? std::string("解説") : local->guidanceSource.title) +
                          "の値です（条例・規則の本文の値ではありません）。");
  } else {
    out.notes.push_back((region ? region->name : std::string("この敷地の市町村")) +
                        "の火災予防条例（台所などの上乗せ）は地域のデータに無く、未確認です。国の基準（寝室・階段）だけを見ています。");
  }

  // Where they are (省令第7条第2号・第3号; the region's own values where it gives them): by the detector's mount
  // (docs/lanes/smallfix.md, A2-4): on a ceiling 0.6 m from the room's walls and from the beams coming down under the
  // ceiling; on a wall 0.15–0.5 m below the ceiling (the detector's z is its centre: decided here); not given: from the
  // walls as on a ceiling, and the way it is mounted asked for. 1.5 m from an air outlet whatever the mount.
  const double belowMinMm = 1000.0 * (local && local->wallBelowCeilingMinM > 0 ? local->wallBelowCeilingMinM : kWallBelowCeilingMinM);
  const double belowMaxMm = 1000.0 * (local && local->wallBelowCeilingMaxM > 0 ? local->wallBelowCeilingMaxM : kWallBelowCeilingMaxM);
  struct Beam {
    Bnd_Box box;
  };
  std::vector<Beam> beams;
  for (const Object& o : document.objects()) {
    const auto k = o.attributes.find("kind");
    if (k == o.attributes.end() || !isBeamRole(k->second) || o.isContainer() || !counted(document, o)) continue;
    const Bnd_Box box = document.worldBounds(o);
    if (!box.IsVoid()) beams.push_back({box});
  }
  // docs/lanes/smallrules.md (A2-4): a room with no ceiling: 「天井のない場合にあつては、屋根又は壁の屋内に面する部分」
  // (省令第7条第2号): the underside of the roof right above the detector is taken as its ceiling. How 0.6 m and 0.15–0.5 m
  // are measured under a slope the order and the notices do not say: never a pass (要確認).
  std::vector<TopoDS_Shape> roofShapes;
  for (const Object& o : document.objects()) {
    const auto k = o.attributes.find("kind");
    if (k == o.attributes.end() || k->second != "roof" || o.isContainer() || !document.isVisible(o.id)) continue;
    const TopoDS_Shape s = document.worldShape(o);
    if (!s.IsNull()) roofShapes.push_back(s);
  }
  const auto roofUnderside = [&](double x, double y, double z) -> std::optional<double> {
    std::optional<double> lowest;
    for (const TopoDS_Shape& s : roofShapes) {
      IntCurvesFace_ShapeIntersector hit;
      hit.Load(s, 1e-6);
      hit.Perform(gp_Lin(gp_Pnt(x, y, z), gp::DZ()), 0.0, 1.0e5);
      if (!hit.IsDone()) continue;
      for (int i = 1; i <= hit.NbPnt(); ++i)
        if (!lowest || hit.Pnt(i).Z() < *lowest) lowest = hit.Pnt(i).Z();
    }
    return lowest;
  };
  // Lane base522 (docs/lanes/blankwalk6.md): the outlet of the next room, on the other side of a wall, does not blow on the detector (with
  // one each side of a bedroom no place was left in it). Counted where the wall is open up there, or the outlet's room is not read.
  const auto wallBetween = [&](const Room* in, const gp_Pnt& outlet, const Alarm& a) {
    const Room* other = nullptr;
    for (const Room& r : rooms)
      if (const auto& poly = outline(r); a.storey == r.storey && poly.size() >= 3 && inside(poly, outlet.X(), outlet.Y())) other = &r;
    if (!in || !other || other->info.id == in->info.id) return false;
    const gp_Pnt from = a.info.position, to(outlet.X(), outlet.Y(), from.Z());
    if (from.Distance(to) < 1.0) return false;
    for (const Object& o : document.objects()) {
      if (!o.attributes.count("wall_type") || o.isContainer() || !document.isVisible(o.id)) continue;
      const TopoDS_Shape s = document.worldShape(o);
      if (s.IsNull()) continue;
      IntCurvesFace_ShapeIntersector hit;
      hit.Load(s, 1e-6);
      hit.Perform(gp_Lin(from, gp_Dir(gp_Vec(from, to))), 0.0, from.Distance(to));
      if (hit.IsDone() && hit.NbPnt() > 0) return true;
    }
    return false;
  };
  std::set<ObjectId> underRoofRooms;
  bool mountMissing = false;
  for (const Alarm& a : alarms) {
    std::string why;
    const double x = a.info.position.X(), y = a.info.position.Y(), z = a.info.position.Z();
    const Room* in = nullptr;
    for (const Room& r : rooms) {
      const auto& poly = outline(r);
      if (a.storey != r.storey || poly.size() < 3 || !inside(poly, x, y)) continue;
      in = &r;
      if (a.info.mount == "wall") continue;
      const double d = toEdges(poly, x, y);
      if (d >= fromWallMm - 1e-6) continue;
      if (a.info.mount == "ceiling")
        why += label(r) + "：天井付けで壁から " + metres(d) + " m（" + metres(fromWallMm) + " m 以上）";
      else
        why += label(r) + "：壁から " + metres(d) + " m（天井付けなら " + metres(fromWallMm) + " m 以上。壁付けなら天井から下へ " +
               metres(belowMinMm) + "〜" + metres(belowMaxMm) + " m の位置。付け方が未入力）";
    }
    std::optional<double> ceiling = in ? in->ceilingZ : std::nullopt;
    if (in && in->noCeiling) {  // docs/lanes/smallrules.md
      out.underRoof.push_back(a.info.id);
      ceiling = roofUnderside(x, y, z);
      if (underRoofRooms.insert(in->info.id).second)
        out.notes.push_back(label(*in) + " は天井なしの室です。感知器は、真上の屋根の下面" +
                            (ceiling ? "（高さ " + metres(*ceiling - (a.storey >= 0 ? storeys[a.storey].elevation : 0.0)) + " m、階の床から）"
                                     : std::string("（真上に屋根が見つからない）")) +
                            "を天井とみなして照らしました（省令第138号 第7条第2号「天井のない場合にあつては、屋根又は壁の屋内に面する部分」）。"
                            "勾配の時に 0.6 m・0.15〜0.5 m をどこから測るかは省令・通知に無いので、所轄の消防と確かめます（要確認）。"
                            "天井を張るなら、室のプロパティの「天井なし」を外して天井高を入れます。");
    }
    if (a.info.mount != "wall" && ceiling) {
      // docs/lanes/gfix.md (例題G 1): a detector on the ceiling must be on it: not above it (in the space over the
      // ceiling, e.g. the upper storey's FL − 100; the plan does not draw it there) nor hanging further down than even
      // a wall one may be. Not given a mount: above the ceiling is asked about all the same.
      if (z > *ceiling + 1.0)
        why += (why.empty() ? "" : "、") + std::string(a.info.mount == "ceiling" ? "天井付けですが、" : "") + "天井（" +
               label(*in) + " の天井高さ）より " + metres(z - *ceiling) + " m 上（天井裏）にあります。天井の面に置きます";
      else if (a.info.mount == "ceiling" && *ceiling - z > belowMaxMm + 1e-6)
        why += (why.empty() ? "" : "、") + std::string("天井付けですが、天井から下へ ") + metres(*ceiling - z) +
               " m 離れています。天井の面に置きます";
    }
    if (a.info.mount == "ceiling") {
      // The beams coming down under the ceiling (the 天井高さ where given; else the detector's own height): their
      // underside between the storey's floor and the ceiling, within 0.6 m in plan (their bounding box).
      const double top = ceiling.value_or(z);
      const double floorZ = a.storey >= 0 ? storeys[a.storey].elevation : -std::numeric_limits<double>::max();
      double nearest = std::numeric_limits<double>::max();
      for (const Beam& b : beams) {
        double x0, y0, z0, x1, y1, z1;
        b.box.Get(x0, y0, z0, x1, y1, z1);
        if (!(z0 < top - 1.0 && z0 > floorZ + 1.0)) continue;
        nearest = std::min(nearest, std::hypot(std::max({x0 - x, 0.0, x - x1}), std::max({y0 - y, 0.0, y - y1})));
      }
      if (nearest < fromWallMm - 1e-6)
        why += (why.empty() ? "" : "、") + std::string("天井付けで、天井から下に出たはりから ") + metres(nearest) + " m（" +
               metres(fromWallMm) + " m 以上）";
    } else if (a.info.mount == "wall") {
      if (!ceiling) {
        why += (why.empty() ? "" : "、") + std::string("壁付けですが、") +
               (in && in->noCeiling ? label(*in) + " は天井なしで、真上の屋根が不明"
                : in                 ? label(*in) + " の天井高さが未入力"
                                     : std::string("感知器が室の中に無く天井高さが分からない")) +
               "なので、天井からの距離を見ていません（室の仕上げの天井高さ）";
      } else {
        const double drop = *ceiling - z;
        if (drop < belowMinMm - 1e-6 || drop > belowMaxMm + 1e-6)
          why += (why.empty() ? "" : "、") + std::string("壁付けで天井から下へ ") + metres(drop) + " m（" + metres(belowMinMm) + "〜" +
                 metres(belowMaxMm) + " m）";
      }
      // docs/lanes/region2.md (東京都 規則第11条の8第3号ロ): on a wall in a room over the region's area, a smoke one.
      if (local && a.info.kind == "heat_detector" && in && region->raw.count("home_fire_alarms")) {
        const nlohmann::json own = nlohmann::json::parse(region->raw.at("home_fire_alarms"), nullptr, false);
        const nlohmann::json pos = own.is_object() ? own.value("position", nlohmann::json::object()) : nlohmann::json::object();
        const double limit = pos.value("wall_room_over_m2_smoke", 0.0);
        const double area = (in->info.innerKnown ? in->info.innerArea : in->info.centreArea) / 1e6;
        if (limit > 0 && area > limit + 1e-9)
          why += (why.empty() ? "" : "、") + std::string("壁付けの熱式ですが、") + label(*in) + " は " + metres(area * 1000) + " ㎡（" +
                 std::to_string(static_cast<int>(limit)) + " ㎡ を超える室の壁付けは煙式。" + layer + "　" + pos.value("wall_room_article", std::string()) + "）";
      }
    } else if (!why.empty()) {
      mountMissing = true;
    }
    for (const auto& o : outlets) {
      if (storeyAt(storeys, o.position.Z()) != a.storey) continue;
      const double d = std::hypot(o.position.X() - a.info.position.X(), o.position.Y() - a.info.position.Y());
      if (d < fromOutletMm - 1e-6 && wallBetween(in, o.position, a)) continue;
      if (d < fromOutletMm - 1e-6) why += (why.empty() ? "" : "、") + std::string("給気口から ") + metres(d) + " m（" + metres(fromOutletMm) + " m 以上）";
    }
    if (!why.empty()) {
      out.misplaced.push_back(a.info.id);
      // lane houses4: which one (its kind and its place in plan)
      out.notes.push_back("感知器の位置：" + std::string(a.info.kind == "heat_detector" ? "熱式" : "煙式") + "（平面の [" +
                          std::to_string(std::lround(a.info.position.X())) + ", " + std::to_string(std::lround(a.info.position.Y())) + "]）が、" + why + "。");
    }
  }
  if (mountMissing)
    out.notes.push_back("付け方（天井付け・壁付け）は、感知器を選んでプロパティの「付け方」で入れます（AI は change_device の mount）。"
                        "天井付けは壁・はりから " + metres(fromWallMm) + " m 以上、壁付けは天井から下へ " + metres(belowMinMm) + "〜" +
                        metres(belowMaxMm) + " m で見ます。");
  // docs/lanes/smallfix4.md (A2-4): a place the person exempted (a sprinkler's or an automatic fire alarm system's
  // effective range): told as given, never a pass; its conditions from the region's ordinance when the data holds them.
  const RegionHomeFireAlarms::Exemption* rule = local && !local->exemption.article.empty() ? &local->exemption : nullptr;
  for (HomeFireAlarmPlace& p : out.places) {
    const Object* o = document.find(p.target);
    if (!o) continue;
    const auto it = o->attributes.find(kHomeAlarmExemptionKey);
    if (it == o->attributes.end() || it->second.empty()) continue;
    const auto src = o->attributes.find(kHomeAlarmExemptionSourceKey);
    const std::string source = src == o->attributes.end() ? std::string() : src->second;
    bool named = false;
    if (rule)
      for (const auto& e : rule->equipment) named = named || e.first == it->second;
    const std::string law = local ? ordinanceName(local->source) : std::string();
    // An article that names its ordinance itself (東京都) is said as it is.
    const auto cite = [&](const std::string& article) { return article.find("条例") != std::string::npos ? article : law + " " + article; };
    p.exemption = it->second;
    p.state = "免除（入力）";
    p.note = "免除：" + homeFireAlarmExemptionLabel(document, it->second) +
             (source.empty() ? "（資料が未入力）" : "（資料：" + source + "）") +
             (named ? "。" + layer + "　" + cite(rule->article) + "。その設備の有効範囲に入るかは、設備の図・仕様で確かめます"
              : rule ? "。この設備は " + cite(rule->article) + " に名前がありません。条件は条例の本文で確かめます"
                     : "。地域のデータに火災予防条例の免除の本文が無いので、条件は条例で確かめます");
  }
  return out;
}

const std::vector<std::pair<std::string, std::string>>& homeFireAlarmExemptionCodes() {
  static const std::vector<std::pair<std::string, std::string>> codes = {
      {"sprinkler", "スプリンクラー設備"},
      {"auto_fire_alarm", "自動火災報知設備"},
      {"alternative", "それらに代わる設備"},
      {"special", "特殊消防用設備等（総務大臣の認定）"},
      {"other", "その他の設備（条例で確かめる）"}};
  return codes;
}

std::string homeFireAlarmExemptionLabel(const Document& document, const std::string& code) {
  const Region* region = regionOf(document);
  if (region && !region->homeFireAlarms.source.url.empty())
    for (const auto& e : region->homeFireAlarms.exemption.equipment)
      if (e.first == code && !e.second.empty()) return e.second;
  for (const auto& c : homeFireAlarmExemptionCodes())
    if (c.first == code) return c.second;
  return code;
}

std::string homeFireAlarmExemptionRule(const Document& document) {
  const Region* region = regionOf(document);
  if (!region || region->homeFireAlarms.source.url.empty()) return {};
  const RegionHomeFireAlarms& h = region->homeFireAlarms;
  const std::string law = ordinanceName(h.source);
  const auto cite = [&](const std::string& article) { return article.find("条例") != std::string::npos ? article : law + " " + article; };
  if (h.exemption.article.empty())
    return law + "の免除の本文は地域のデータにありません。免除を入れても、条件は条例の本文で確かめます。";
  return cite(h.exemption.article) + "：" + h.exemption.text + "。";
}

Status Modeler::setHomeFireAlarmExemption(const std::vector<ObjectId>& ids, const std::string& equipment,
                                          const std::string& source) {
  if (ids.empty()) return Status::failure("免除を入れる室か階段を選びます");
  if (!equipment.empty()) {
    bool known = false;
    std::string list;
    for (const auto& c : homeFireAlarmExemptionCodes()) {
      known = known || c.first == equipment;
      list += (list.empty() ? "" : "／") + c.first + "（" + c.second + "）";
    }
    if (!known) return Status::failure("設備は次のどれかです：" + list + "。外す時は空にします");
  }
  if (source.size() > 300 || source.find_first_of("\r\n") != std::string::npos)
    return Status::failure("資料は 1 行、100 字以内で入れます");
  if (equipment.empty() && !source.empty()) return Status::failure("資料だけは入れられません。設備を選びます");
  std::vector<ObjectDelta> deltas;
  for (const ObjectId& id : ids) {
    const Object* o = document_.find(id);
    if (!o) return Status::failure("ありません：" + id);
    const auto kind = o->attributes.find("kind");
    const bool room = kind != o->attributes.end() && kind->second == "room" && std::holds_alternative<TextNote>(o->recipe.base);
    const bool stair = kind != o->attributes.end() && kind->second == "stair";
    if (!room && !stair) return Status::failure("免除は室（室の名前）か階段に入れます：" + o->name);
    if (o->locked) return Status::failure("ロックされています：" + o->name);
    Object changed = *o;
    if (equipment.empty()) {
      changed.attributes.erase(kHomeAlarmExemptionKey);
      changed.attributes.erase(kHomeAlarmExemptionSourceKey);
    } else {
      changed.attributes[kHomeAlarmExemptionKey] = equipment;
      if (source.empty()) changed.attributes.erase(kHomeAlarmExemptionSourceKey);
      else changed.attributes[kHomeAlarmExemptionSourceKey] = source;
    }
    if (changed.attributes == o->attributes) continue;
    deltas.push_back(ObjectDelta{id, *o, changed, document_.indexOf(id)});
  }
  if (!deltas.empty()) history_.execute(Command{"Home Fire Alarm Exemption", std::move(deltas), {}});
  return Status::success();
}

namespace {
// docs/lanes/region-layers.md: the region's places in words for 「要る所」 (・台所, ・各居室・台所 ...).
std::string regionPlaceWords(const Region* region) {
  if (!region || region->homeFireAlarms.source.url.empty()) return {};
  std::string out;
  for (const auto& p : region->homeFireAlarms.extraPlaces)
    out += p.place == "kitchen" ? "・台所" : p.place == "habitable_room" ? "・各居室" : "";
  return out;
}
}  // namespace

PermitCheck homeFireAlarmCheck(const Document& document) {
  const HomeFireAlarms a = homeFireAlarms(document);
  const Region* region = regionOf(document);
  const bool local = region && !region->homeFireAlarms.source.url.empty();
  std::vector<ObjectId> targets;
  std::string list;
  int short_ = 0;
  int exempted = 0;
  for (const HomeFireAlarmPlace& p : a.places) {
    list += "\n・" + p.what + "：煙式 " + std::to_string(p.smoke) + "・熱式 " + std::to_string(p.heat) + " → " + p.state +
            (p.note.empty() ? std::string() : "（" + p.note + "）") + "［" + p.basis + "］";
    if (!p.exemption.empty()) ++exempted;  // docs/lanes/smallfix4.md: not short, never a pass
    else if (p.state != "参考値内") {
      ++short_;
      targets.push_back(p.target);
    }
  }
  for (const ObjectId& id : a.misplaced) targets.push_back(id);
  for (const ObjectId& id : a.underRoof)  // docs/lanes/smallrules.md
    if (std::find(targets.begin(), targets.end(), id) == targets.end()) targets.push_back(id);
  std::string details;
  if (a.smoke + a.heat == 0)
    details = "住宅用防災機器（煙式・熱式の感知器）の位置がありません（place_device）。住宅では、平面図に位置及び種類を書きます"
              "（消防法第9条の2、規則第1条の3 第1項 表二（六十五））。";
  else
    details = "煙式 " + std::to_string(a.smoke) + " 個、熱式 " + std::to_string(a.heat) + " 個を平面図に描きます。";
  if (a.places.empty())
    details += "\n要る所：寝室（室の種類「寝室・個室」）" + regionPlaceWords(region) +
               "の室がまだありません。就寝に使う室は、室の種類を「寝室・個室」にします（寝ない書斎などは「その他の居室」に）。";
  else
    details += "\n要る所と置いた感知器（室の中・階段のまわりで数えた）：" + list;
  for (const std::string& n : a.notes) details += "\n" + n;
  // docs/lanes/smallrules.md: what the 下端 is taken as (only said when a 下端 is asked for).
  for (const HomeFireAlarmPlace& p : a.places)
    if (p.what.find("階段の下端") != std::string::npos) {
      details += "\n階段の上端・下端は、その階段の踊り場の天井か壁（堺市の火災予防条例の解説の運用）として、階段とそのまわり 0.9 m で数えています。"
                 "下方に数えた階は消防庁通知（消防安第220号、平成16年11月26日）の例（3 階だけに寝室 → 2 階から 1 階に通ずる階段の下端）による。";
      break;
    }
  details += "\n根拠：" + std::string(kNationalBasis) + "。";
  if (local)
    details += (region->layerOf("home_fire_alarms") == region->name ? std::string() : region->layerOf("home_fire_alarms") + "　") +
               region->homeFireAlarms.source.title + "（" + region->homeFireAlarms.source.url + "、" +
               region->homeFireAlarms.source.checkedOn + " に読んだ）。";
  // docs/lanes/smallfix4.md (A2-4): the exemption: where to give it and its conditions (the region's ordinance).
  const std::string rule = homeFireAlarmExemptionRule(document);
  if (exempted > 0)
    details += "\n免除を入れた所 " + std::to_string(exempted) + " か所：設備の有効範囲に入るかはモデルから分からないので、設備の図・仕様で確かめます（要確認）。" + rule;
  else
    details += "\n免除（スプリンクラー設備・自動火災報知設備などの有効範囲）がある時は、室か階段を選んで、プロパティの「警報器の免除」で設備を選びます"
               "（AI は set_home_fire_alarm_exemption）。" + (rule.empty() ? std::string("免除の条件は、その市町村の火災予防条例で確かめます。") : rule);
  details += "\nはりは、天井付けの感知器で、天井から下に出たはり（部材）だけを見ています。";

  std::string state;
  if (a.smoke + a.heat == 0 && (a.places.empty() || exempted < static_cast<int>(a.places.size()))) state = "未入力";
  else if (a.places.empty() || short_ > 0 || exempted > 0 || !a.misplaced.empty() || !a.underRoof.empty() || !local) state = "要確認";
  else state = "参考値内";
  for (const std::string& n : a.notes)
    if (n.find("ここでは見ていません") != std::string::npos || n.find("未評価") != std::string::npos) state = state == "参考値内" ? "要確認" : state;
  // Lane houses4: why it is 要確認 comes first (it was one line near the end of some 2,000 letters, under rows all 参考値内).
  if (state == "要確認") {
    std::string why;
    if (short_ > 0) why += "\n・要る所のうち " + std::to_string(short_) + " か所が足りないか、見られていません（下の一覧）。";
    if (exempted > 0) why += "\n・免除を入れた所が " + std::to_string(exempted) + " か所あります（設備の図で確かめます）。";
    for (const std::string& n : a.notes)
      if (n.rfind("感知器の位置：", 0) == 0 || n.find("ここでは見ていません") != std::string::npos || n.find("未評価") != std::string::npos ||
          n.find("天井なしの室です") != std::string::npos)
        why += "\n・" + n;
    if (a.places.empty()) why += "\n・要る所（寝室など）の室がまだありません。";
    if (!local) why += "\n・この敷地の市町村の火災予防条例が地域のデータに無いので、条例で確かめます。";
    if (!why.empty()) details = "要確認の訳：" + why + "\n" + details;
  }
  return {kHomeFireAlarmItem, state, details, targets, state != "参考値内"};
}

BasementOrdinance basementOrdinance(const Document& document) {
  BasementOrdinance out;
  const Region* region = regionOf(document);
  const auto outlineItems = projectOutline(document);
  const std::string use = outlineItems.count("main_use") ? outlineItems.at("main_use") : std::string();
  // docs/lanes/regionhiro.md: a layer that read the ordinances and found none ("none": true, 広島県).
  if (region && std::find(region->itemNone.begin(), region->itemNone.end(), "basement_ground") != region->itemNone.end()) {
    const RegionSource& s = region->basementGround.source;
    out.text = "法52条5項（地方公共団体が条例で地盤面を別に定める）：" + region->name + "には、その条例は無い（" +
               (s.citation.empty() ? s.title : s.citation) + "、確かめ済み）。地盤面は法52条4項のまま。";
    return out;
  }
  if (!region || region->basementGround.source.url.empty()) {
    out.text = "法52条5項（地方公共団体が条例で地盤面を別に定める）：" +
               (region ? region->name : std::string("この敷地の市町村")) + "の条例は地域のデータに無く、未確認です。";
    const std::string kind = dwellingUseKind(use);
    out.attention = kind == "老人ホーム等" || kind == "類する" || has(use, "共同住宅") || has(use, "長屋");
    return out;
  }
  const RegionBasementGround& g = region->basementGround;
  const std::string law = g.source.citation.empty() ? g.source.title : g.source.citation;
  // docs/lanes/region2.md: the region's own words (横浜市: 第4項第1号・第2項) and conditions (世田谷区: only over a 3 m
  // difference, only with the use in a basement), read from the data.
  const nlohmann::json own = region->raw.count("basement_ground")
                                 ? nlohmann::json::parse(region->raw.at("basement_ground"), nullptr, false)
                                 : nlohmann::json();
  const auto word = [&](const char* key, const char* fallback) {
    return own.is_object() && own.contains(key) && own.at(key).is_string() ? own.at(key).get<std::string>() : std::string(fallback);
  };
  const std::string exemptNote = word("exempt_note", "一戸建ての住宅は対象外");
  const std::string zoneNote = word("zone_note", "条例の区域");
  const std::string spanNote = word("span_note", "条例の決まりで当てます");
  const double overM = own.is_object() ? own.value("applies_when_height_difference_over_m", 0.0) : 0.0;
  const bool inBasement = own.is_object() && own.value("requires_use_in_basement", false);
  bool usesIt = false;
  for (const std::string& w : g.uses) usesIt = usesIt || has(use, w.c_str());
  const std::string kind = dwellingUseKind(use);
  const bool similar = kind == "類する";
  if (use.empty()) {
    out.text = "法52条5項：" + law + "は、主要用途が未入力なので掛かるか決められません（共同住宅・長屋・老人ホーム等に掛かる）。";
    out.attention = true;
    return out;
  }
  if (!usesIt && !similar) {
    out.text = "法52条5項：" + law + "は、共同住宅・長屋・老人ホーム・福祉ホームその他これらに類する用途でない建築物には掛かりません"
               "（" + exemptNote + "）。地盤面は法52条4項のまま。";
    return out;
  }
  const std::string zone = siteHeightConditions(document).zone;
  const bool inZone = std::find(g.zones.begin(), g.zones.end(), zone) != g.zones.end();
  if (!zone.empty() && !inZone) {
    out.text = "法52条5項：" + law + "の区域（" + zoneNote + "）の外です。ただし建築物が区域にまたがる時は、" + spanNote + "。";
    out.attention = true;
    return out;
  }
  // docs/lanes/region2.md (世田谷区 第7条): only a building with the use in a basement and over the difference.
  if (inBasement || overM > 0) {
    const AreaTable areas = areaTable(document);
    bool basement = false;
    for (const AreaRow& r : areas.rows) basement = basement || (r.enclosedKnown && (r.judgement.basement || r.basement));
    double low = 0, high = 0;
    bool known = false;
    for (const BasementGround& b : areas.grounds.grounds) {
      if (!known) low = high = b.z;
      low = std::min(low, b.z), high = std::max(high, b.z), known = true;
    }
    if (inBasement && !basement) {
      out.text = "法52条5項：" + law + "は、" + use + "の部分を地階に持つ建築物（斜面地建築物）に掛かります。地階が無いので掛かりません。地盤面は法52条4項のまま。";
      return out;
    }
    if (overM > 0 && known && areas.grounds.zoned && high - low <= overM * 1000 + 1e-6) {
      out.text = "法52条5項：" + law + "は、周囲の地面と接する位置の高低差が " + metres(overM * 1000) + " m を超える建築物に掛かります。地盤面の区分の高低差 " +
                 metres(high - low) + " m なので掛かりません（令2条2項のまま）。";
      return out;
    }
  }
  out.applies = true;
  out.attention = true;
  out.text = "法52条5項：主要用途「" + use + "」" + (similar ? "（その他これらに類する用途か確かめる）" : "") + "には " + law +
             (zone.empty() ? "が、用途地域が未入力ですが区域内なら掛かります。" : "が掛かります。") + g.note +
             "。ここでは条例の地盤面（建築物ごとに 1 つ）で測っていません。「最も低い位置から 3 m の高さまでの平均」の出し方を確かめて、"
             "地階の住宅等の判定をし直します（" + g.source.url + "、" + g.source.checkedOn + " に読んだ）。";
  return out;
}

}  // namespace sbr::doc
