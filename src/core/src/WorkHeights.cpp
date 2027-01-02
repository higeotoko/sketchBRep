// Lane detailrest1 (docs/lanes/detailrest1.md). See WorkHeights.h.
#include "sbr/doc/Counted.h"  // lane lowerfix2
#include "sbr/doc/WorkHeights.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <optional>
#include <set>
#include <vector>

#include <Bnd_Box.hxx>
#include <nlohmann/json.hpp>

#include "GroundWork.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/DrawingStyle.h"
#include "sbr/doc/EarthFloor.h"
#include "sbr/doc/FoundationGround.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Porch.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/ShadowRegulation.h"

namespace sbr::doc {
namespace {
std::string attr(const Object& o, const char* key) {
  const auto it = o.attributes.find(key);
  return it == o.attributes.end() ? std::string() : it->second;
}
// To the half millimetre (a step's half, not a mean's tenths), without a 「.0」, thousands parted, its sign written.
std::string signedMm(double v) {
  const double tenth = std::round(v * 2.0) / 2.0;
  if (tenth == 0.0) return "±0";
  char text[48];
  std::snprintf(text, sizeof text, "%.1f", std::abs(tenth));
  std::string s = text;
  std::string rest = s.substr(s.size() - 2);
  s.erase(s.size() - 2);
  for (int i = static_cast<int>(s.size()) - 3; i > 0; i -= 3) s.insert(static_cast<std::size_t>(i), ",");
  return (tenth > 0 ? "+" : "-") + s + (rest == ".0" ? "" : rest);
}
// To the millimetre, as the elevations write the building's own heights.
std::string wholeMm(double v) { return signedMm(static_cast<double>(std::llrint(v))); }
std::string orNot(const std::string& s) { return s.empty() ? std::string("未入力") : s; }
// In plan.
bool within(const std::vector<gp_Pnt>& o, const gp_Pnt& p) {
  bool in = false;
  for (std::size_t i = 0, j = o.size() - 1; i < o.size(); j = i++)
    if ((o[i].Y() > p.Y()) != (o[j].Y() > p.Y()) && p.X() < (o[j].X() - o[i].X()) * (p.Y() - o[i].Y()) / (o[j].Y() - o[i].Y()) + o[i].X()) in = !in;
  return in;
}
struct Height {
  std::string name;
  double z = 0;
  std::string note;
  bool whole = false;  // lane detailfix1: to the millimetre on the elevations: here too
};
}  // namespace

draw::Table heightTable(const Document& document) {
  draw::Table out;
  out.title = kHeightTableTitle;
  std::optional<double> gl, fl;
  std::string flName;
  for (const FloorLevel& l : document.settings().levels) {
    if (isGroundLevelName(l.name)) gl = l.elevation;
    if (isFloorLevelName(l.name) && (!fl || l.elevation < *fl)) fl = l.elevation, flName = levelLabel(document, l.name);
  }
  if (!gl || !fl) return out;
  const std::set<std::string> building{"wall", "roof"};
  if (std::none_of(document.objects().begin(), document.objects().end(), [&](const Object& o) { return building.count(attr(o, "kind")) > 0; })) return out;
  // The ±0 as the sections write it (Drawing.cpp siteDatumZ).
  double datum = 0.0;
  std::string datumName = "図面の ±0";
  if (drawingChoices(document).levelDatum == "building_gl") datum = *gl, datumName = "建物の周りの GL";
  else if (const auto& site = document.settings().siteBoundary; site && site->ground && site->ground->datumZ) {
    datum = *site->ground->datumZ;
    datumName = site->ground->datum.empty() ? "敷地の基準点" : site->ground->datum;
  }
  const bool apart = std::abs(datum - *gl) > 0.5;

  std::vector<Height> all;
  for (const FloorLevel& l : document.settings().levels) all.push_back({levelLabel(document, l.name), l.elevation, {}});
  const ShadowMeasure measure = shadowMeasure(document);
  const std::string ground = measure.groundName.find("算出") != std::string::npos ? std::string("平均地盤面") : measure.groundName;  // as the sections name it
  if (measure.known && !measure.groundUnknown) {
    if (measure.heightMm) all.push_back({"最高の高さ", measure.groundZ + *measure.heightMm, ground + "から " + wholeMm(*measure.heightMm).substr(1), true});
    if (measure.eaveMm) {
      const double z = measure.groundZ + *measure.eaveMm;
      const std::string from = "軒の高さ：" + ground + "から " + wholeMm(*measure.eaveMm).substr(1);
      const auto same = std::find_if(all.begin(), all.end(), [&](const Height& h) { return std::abs(h.z - z) < 0.5 && h.name.find("桁") != std::string::npos; });
      if (same != all.end()) same->note = from;
      else all.push_back({"軒桁の上端", z, from, true});
    }
    if (std::abs(measure.groundZ - *gl) > 0.5) all.push_back({ground, measure.groundZ, "接地外周の測点から"});
  }
  // Lane workset2 (例題F・K・N: the 下屋's 桁 and 垂木掛け, the 棟木 and the 庇 had no height on any sheet): a line for each height.
  {
    static const std::map<std::string, std::string> kTops = {{"eave_beam", "桁の上端"}, {"rafter_hanger", "垂木掛けの上端"}, {"ridge", "棟木の上端"}};
    std::map<std::pair<std::string, long long>, int> tops;
    for (const Object& o : document.objects()) {
      const std::string kind = attr(o, "kind");
      const bool lower = attr(o, "roof_zone") == "lower";
      if (o.shape.IsNull() || !counted(document, o) || attr(o, "display_only") == "true" || !document.isVisible(o.id)) continue;
      const Bnd_Box b = document.worldBounds(o);
      if (b.IsVoid()) continue;
      const gp_Pnt lo = b.CornerMin(), hi = b.CornerMax();
      if (kind == "canopy") {
        all.push_back({(o.name.empty() ? std::string("庇") : o.name) + " の下端", lo.Z(), "上端はここから " + std::to_string(std::lround(hi.Z() - lo.Z())) + " mm 上（モデルの庇の全体。壁に付く所の仕口・下地は 未入力）", true});
        continue;
      }
      const auto name = kTops.find(kind);
      if (name == kTops.end() || std::max(hi.X() - lo.X(), hi.Y() - lo.Y()) < 1000.0) continue;
      if (kind == "eave_beam" && !lower) continue;  // the main roof's: 軒桁の上端
      ++tops[{(lower ? "下屋の" : "") + name->second, std::llround(hi.Z())}];
    }
    for (const auto& [key, count] : tops) all.push_back({key.first, static_cast<double>(key.second), "架構の材（" + std::to_string(count) + " 本）", true});
  }
  std::set<std::string> earthRooms;
  for (const EarthFloorShape& e : earthFloorsIn(document)) {
    earthRooms.insert(e.room);
    all.push_back({e.whole ? e.name + "の土間" : earthFloorRowName(e), e.top(), "コンクリートの上端"});
  }
  const RoomSchedule rooms = roomSchedule(document);
  for (const RoomRow& r : rooms.rows) {
    if (earthRooms.count(r.id) || !r.floorOffset || std::abs(*r.floorOffset) < 0.5) continue;
    for (const FloorLevel& l : document.settings().levels)
      if (l.name == r.level) all.push_back({r.name + "の床", l.elevation + *r.floorOffset, levelLabel(document, l.name) + signedMm(*r.floorOffset)});
  }
  for (const PorchInfo& p : porchesIn(document))
    if (!p.slope()) all.push_back({p.name + " の上端", p.topZ, {}});
  for (const Object& o : document.objects()) {
    if (attr(o, "kind") != "balcony" || !document.isVisible(o.id)) continue;
    const auto b = nlohmann::json::parse(attr(o, "balcony"), nullptr, false);
    if (!b.is_object() || !b.contains("top") || !b.at("top").is_number()) continue;
    const Bnd_Box box = document.worldBounds(o);
    const double top = b.at("top").get<double>();
    if (box.IsVoid() || std::abs(box.CornerMin().Z() - (top - b.value("thickness", 0.0))) > 1.0) continue;  // moved or reshaped by hand
    all.push_back({o.name + " の床", top, "床の板の上端（防水・仕上げの厚さは含まない）"});
  }
  for (const SurfaceTop& t : foundationTops(document)) all.push_back({t.name + (t.where.empty() ? "" : "（" + t.where + "）") + "の上端", t.z, {}});  // lane elevparts1
  {
    std::vector<double> bottoms;
    for (const FoundationDepth& f : foundationDepths(document))
      if (std::none_of(bottoms.begin(), bottoms.end(), [&](double z) { return std::abs(z - f.bottom) < 0.5; })) bottoms.push_back(f.bottom);
    const auto lowest = lowestGroundZ(document);
    for (const double z : bottoms) {
      std::string words = z < *gl ? "根入れ深さ " + signedMm(*gl - z).substr(1) : std::string();
      if (!words.empty() && lowest && *lowest < *gl - 1.0)  // lane detailfix1: as the foundation's section says it
        words += "（GL から）。地盤の低い所（GL" + signedMm(*lowest - *gl) + "）では " +
                 (*lowest >= z ? signedMm(*lowest - z).substr(std::abs(*lowest - z) < 0.25 ? 0 : 1) : "基礎の底が地盤より " + signedMm(z - *lowest).substr(1) + " 高い");
      all.push_back({"基礎の下端", z, words});
    }
    if (std::any_of(document.objects().begin(), document.objects().end(), [&](const Object& o) { return isDeepPart(o) && counted(document, o); }))
      out.notes.push_back("掘り下げた所の基礎の下端は、この表に入れていません（基礎の図によります）。");
  }
  std::stable_sort(all.begin(), all.end(), [](const Height& a, const Height& b) { return a.z > b.z + 1e-6; });

  out.headers = {"所"};
  if (apart) out.headers.push_back("±0 から");
  out.headers.push_back("GL から");
  out.headers.push_back(flName + " から");
  out.headers.push_back("備考");
  for (const Height& h : all) {
    std::vector<std::string> row{h.name};
    const auto from = [&](double origin) { return h.whole ? wholeMm(h.z - origin) : signedMm(h.z - origin); };
    if (apart) row.push_back(from(datum));
    row.push_back(from(*gl));
    row.push_back(from(*fl));
    row.push_back(h.note);
    out.rows.push_back(std::move(row));
  }
  out.notes.insert(out.notes.begin(), "モデルの高さを、測る元ごとに書き直した表です（mm）。" + (apart ? "±0 は" + datumName + "（配置図・断面図と同じ）。" : std::string("断面図の ±0 は GL と同じ高さです。")));
  out.notes.push_back("窓の高さは建具表・矩計図、天井の高さは仕上げ表・天井伏図によります。");
  return out;
}

draw::Table floorChangeTable(const Document& document) {
  draw::Table out;
  out.title = kFloorChangeTableTitle;
  out.headers = {"階", "所", "境", "床の仕上げ", "段差", "見切り材・敷居"};
  const std::vector<RoomInfo> rooms = Modeler::roomsIn(document);
  std::map<std::string, const RoomRow*> rows;
  const RoomSchedule schedule = roomSchedule(document);
  for (const RoomRow& r : schedule.rows) rows[r.id] = &r;
  const auto roomAt = [&](const gp_Pnt& p) -> const RoomInfo* {
    for (const RoomInfo& r : rooms) {
      if (!r.closed || std::abs(r.at.Z() - p.Z()) > 600.0) continue;
      if (within(r.centre.size() >= 3 ? r.centre : r.inner, p)) return &r;
    }
    return nullptr;
  };
  // Lane detailfix1: the floor under a point, not its room's one height: an earth floor (土間), the whole room or a part of it,
  // is at its own top and has its own finish; a lowered room's is on its row (床の高さ).
  struct Floor {
    std::string level, name, finish;
    double z = 0;
  };
  const std::vector<EarthFloorShape> earth = earthFloorsIn(document);
  const auto floorAt = [&](const RoomInfo& r, const gp_Pnt& p) -> std::optional<Floor> {
    const auto row = rows.find(r.id);
    if (row == rows.end()) return std::nullopt;
    Floor f{row->second->level, r.name, row->second->floor, r.at.Z() + row->second->floorOffset.value_or(0.0)};
    for (const EarthFloorShape& e : earth) {
      if (e.room != r.id || (!e.whole && !within(e.outline, p))) continue;
      f.z = r.at.Z() + e.floorOffset;
      if (!e.whole) f.name = earthFloorRowName(e), f.finish = e.finish;
      break;
    }
    return f;
  };
  const auto tell = [&](const RoomInfo& ra, const gp_Pnt& pa, const RoomInfo& rb, const gp_Pnt& pb, const std::string& border) {
    const auto a = floorAt(ra, pa), b = floorAt(rb, pb);
    if (!a || !b) return;
    const double step = b->z - a->z;
    const std::string &fa = a->finish, &fb = b->finish;
    if (fa == fb && std::abs(step) < 0.5) return;
    out.rows.push_back({levelLabel(document, a->level), a->name + "／" + b->name, border, fa == fb ? orNot(fa) + "（同じ）" : orNot(fa) + "／" + orNot(fb),
                        std::abs(step) < 0.5 ? std::string("なし") : b->name + "が " + signedMm(step), "未入力"});
  };
  for (const OpeningRow& o : openingSchedule(document).rows) {
    if (!o.inner || o.kind == "window" || std::abs(o.sill) > 300.0) continue;
    const gp_Vec n(o.normal);
    const gp_Pnt at(o.center.X(), o.center.Y(), o.storeyZ());
    const gp_Pnt pa = at.Translated(n * 150.0), pb = at.Translated(n * -(o.depth + 150.0));
    const RoomInfo *a = roomAt(pa), *b = roomAt(pb);
    if (!a || !b) continue;  // (the same room on both sides: its earth floor and its raised one may be)
    tell(*a, pa, *b, pb, o.kind == "door" ? orNot(o.mark) + (o.fitting.empty() ? "" : " " + o.fitting) : std::string("開口（建具なし）") + (o.mark.empty() ? "" : " " + o.mark));
  }
  std::set<std::pair<std::string, std::string>> met;
  for (const RoomInfo& r : rooms)
    for (const RoomInfo::OpenTo& to : r.openTo) {
      if (!to.at || !met.insert(std::minmax(r.id, to.id)).second) continue;
      for (const RoomInfo& other : rooms)
        if (other.id == to.id) {
          // On each side of the line, a little into the room.
          const auto side = [&](const RoomInfo& room) {
            for (const auto& [x, y] : {std::pair{150.0, 0.0}, std::pair{-150.0, 0.0}, std::pair{0.0, 150.0}, std::pair{0.0, -150.0}, std::pair{110.0, 110.0},
                                       std::pair{-110.0, 110.0}, std::pair{110.0, -110.0}, std::pair{-110.0, -110.0}})
              if (const gp_Pnt p(to.at->X() + x, to.at->Y() + y, room.at.Z()); roomAt(p) == &room) return p;
            return *to.at;
          };
          tell(r, side(r), other, side(other), "壁なし（部屋の境の線）");
        }
    }
  // base499 (drawreview7: 「玄関の上がり框が表に無い」): the edge of an earth floor that is a part of its room, once: no wall, no door
  // and no line of the rooms is there.
  for (const EarthFloorShape& e : earth) {
    if (e.whole) continue;
    const auto room = std::find_if(rooms.begin(), rooms.end(), [&](const RoomInfo& r) { return r.id == e.room; });
    if (room == rooms.end()) continue;
    bool told = false;
    for (std::size_t i = 0; i < e.outline.size() && !told; ++i) {
      const gp_Pnt &p = e.outline[i], &q = e.outline[(i + 1) % e.outline.size()];
      const gp_Vec along(p, q);
      if (along.Magnitude() < 300.0) continue;
      const gp_Pnt mid((p.X() + q.X()) / 2, (p.Y() + q.Y()) / 2, room->at.Z());
      const gp_Vec out150 = gp_Vec(along.Y(), -along.X(), 0) * (150.0 / along.Magnitude());  // counter-clockwise: the outside
      const gp_Pnt outside = mid.Translated(out150);
      if (roomAt(outside) != &*room || within(e.outline, outside)) continue;
      const std::size_t before = out.rows.size();
      tell(*room, mid.Translated(-out150), *room, outside, "土間の縁（上がり框。壁・建具なし）");
      told = out.rows.size() > before;
    }
  }
  std::stable_sort(out.rows.begin(), out.rows.end(), [](const auto& a, const auto& b) { return a[0] < b[0]; });
  if (out.rows.empty()) return out;
  out.notes.push_back("床の仕上げか高さが変わる所だけの表です。段差は床の高さ（モデルの値。土間はコンクリートの上端）の差で、仕上げの厚さの違いは含みません。");
  out.notes.push_back("見切り材・敷居の形と品番はモデルに無いので未入力です。決めてから、下地の高さと合わせます。");
  return out;
}

std::string groundUnderNote(const Document& document) {
  const FoundationGroundStudy study = foundationGroundStudy(document);
  if (!study.hasFoundation) return {};
  const FoundationGround& g = study.ground;
  char qa[32] = "";
  if (g.allowableKNm2) std::snprintf(qa, sizeof qa, "%g kN/m²", std::round(*g.allowableKNm2 * 100.0) / 100.0);
  return "基礎の下の地盤：長期許容応力度 " + std::string(g.allowableKNm2 ? qa : "未入力") + "、地盤改良 " + orNot(g.improvement) + "（「基礎・地盤説明書」）。";
}
}  // namespace sbr::doc
