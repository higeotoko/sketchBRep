// Lane sitefix1 (docs/lanes/sitefix1.md): what does not fit when built as drawn. See SiteFit.h.
#include "sbr/Counted.h"
#include "sbr/Probe.h"
#include "sbr/doc/PipeSleeves.h"  // lane elevparts1
#include "sbr/doc/Counted.h"  // lane lowerfix2
#include "sbr/doc/SiteFit.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <map>
#include <optional>
#include <set>

#include <Bnd_Box.hxx>
#include <gp_Dir.hxx>
#include <gp_Vec.hxx>
#include <nlohmann/json.hpp>

#include "ThicknessText.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/EarthFloor.h"
#include "sbr/doc/ExteriorWorks.h"  // lane exterior3
#include "sbr/doc/Fixtures.h"
#include "sbr/doc/FoundationRebar.h"
#include "sbr/doc/FoundationStepPassage.h"
#include "sbr/doc/LoweredFloor.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/RoofParts.h"
#include "sbr/doc/SheetAgreement.h"
#include "sbr/doc/SheetNotes.h"
#include "sbr/doc/ColumnCheck.h"
#include "sbr/doc/BuildUps.h"
#include "sbr/doc/UnderfloorReach.h"

namespace sbr::doc {
namespace {
using nlohmann::json;

std::string attr(const Object& o, const char* key) {
  const auto it = o.attributes.find(key);
  return it == o.attributes.end() ? std::string() : it->second;
}
bool has(const std::string& s, const std::string& what) { return s.find(what) != std::string::npos; }
std::string whole(double v) { return std::to_string(std::llround(v)); }
std::string fromFloor(double v) { return "FL" + (std::llround(v) == 0 ? std::string("±0") : (v > 0 ? "+" : "") + whole(v)); }

struct Box {
  double x0 = 0, y0 = 0, z0 = 0, x1 = 0, y1 = 0, z1 = 0;
  gp_Pnt middle() const { return gp_Pnt((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2); }
};
std::optional<Box> boxOf(const Document& document, const Object& o) {
  if (o.shape.IsNull()) return std::nullopt;
  const Bnd_Box b = document.worldBounds(o);
  if (b.IsVoid()) return std::nullopt;
  Box out;
  b.Get(out.x0, out.y0, out.z0, out.x1, out.y1, out.z1);
  return out;
}

bool inside(const std::vector<gp_Pnt>& outline, double x, double y) {
  bool in = false;
  for (std::size_t i = 0, j = outline.size() - 1; i < outline.size(); j = i++) {
    const gp_Pnt &a = outline[i], &b = outline[j];
    if ((a.Y() > y) != (b.Y() > y) && x < (b.X() - a.X()) * (y - a.Y()) / (b.Y() - a.Y()) + a.X()) in = !in;
  }
  return in;
}

// --- the 人通口: columns over them, bolts by their edges ---
void passageFits(const Document& document, std::vector<SiteFit>& out) {
  for (const PassageBolts& p : passageBoltClashes(document)) {
    SiteFit f;
    f.kind = "bolt_in_passage";
    f.at = gp_Pnt(p.x, p.y, 0);
    f.ids = p.bolts;
    f.text = "人通口（" + gridPlace(document, f.at) + "）の中にアンカーボルトが " + std::to_string(p.bolts.size()) + " 本あり、埋めるコンクリートがない";
    f.elsewhere = true;
    f.todo = p.added ? (p.jointInTheWay ? "土台の継手が、置ける所をふさいでいます。架構、基礎の順に作り直すと、継手と人通口がよけます"
                        : p.unavoidable ? "この立上りには、ボルトを避けて置ける所がありません。土台の継手か耐力壁の位置を変えるか、この区画に床下点検口を設けて人通口を外します"
                                        : "基礎を作り直すと、ボルトを避けた所に置き直します")
                     : "人通口を立上りに沿って " + whole(p.moveMm) + " mm ずらします（ボルトは、土台の端・継手・耐力壁の柱のそばに要るので動かしません）";
    out.push_back(std::move(f));
  }
  struct Upright {
    ObjectId id;
    Box box;
    bool bolt;
  };
  std::vector<Upright> uprights;
  for (const Object& o : document.objects()) {
    const std::string kind = attr(o, "kind");
    const bool bolt = kind == "anchor_bolt";
    if (!bolt && kind != "column" && kind != "through_column") continue;
    if (const auto b = boxOf(document, o)) uprights.push_back({o.id, *b, bolt});
  }
  for (const Object& root : document.objects()) {
    const json plan = json::parse(attr(root, "foundation_plan"), nullptr, false);
    if (!plan.is_object() || !plan.contains("inputs")) continue;
    const double stem = plan.at("inputs").value("stem_width", 150.0), top = plan.value("top_z", 0.0);
    for (const json& p : foundationPassageRows(plan)) {
      if (!p.is_object() || !p.contains("at") || !p.at("at").is_array() || p.at("at").size() != 2 || !p.contains("along")) continue;
      const double x = p.at("at")[0], y = p.at("at")[1], ax = p.at("along")[0], ay = p.at("along")[1], w = p.value("width", 600.0);
      std::vector<ObjectId> columns, bolts;
      double low = 1e300, high = -1e300, nearest = 1e300;
      double before = -1e300, after = 1e300;  // lane houses4: the uprights' near sides either side of the passage, along the stem
      for (const Upright& u : uprights) {
        const gp_Pnt c = u.box.middle();
        const double s = (c.X() - x) * ax + (c.Y() - y) * ay, t = -(c.X() - x) * ay + (c.Y() - y) * ax;
        if (std::abs(t) > stem / 2) continue;
        if (u.bolt) {
          const double beyond = std::abs(s) - w / 2;
          if (std::abs(c.Z() - top) <= 1000) (s < 0 ? before = std::max(before, s + kPassageEdgeMm) : after = std::min(after, s - kPassageEdgeMm));
          if (std::abs(c.Z() - top) > 1000 || beyond < -1e-6 || beyond > kPassageEdgeMm - 0.5) continue;
          bolts.push_back(u.id);
          nearest = std::min(nearest, beyond);
        } else {
          const double half = (std::abs(ax) * (u.box.x1 - u.box.x0) + std::abs(ay) * (u.box.y1 - u.box.y0)) / 2;
          if (std::abs(u.box.z0 - top) <= 600) (s < 0 ? before = std::max(before, s + half) : after = std::min(after, s - half));
          if (std::abs(u.box.z0 - top) > 600 || std::abs(s) >= w / 2 + half - 1.0) continue;
          columns.push_back(u.id);
          low = std::min(low, s - half), high = std::max(high, s + half);
        }
      }
      const gp_Pnt at(x, y, 0);
      if (!columns.empty()) {
        SiteFit f;
        f.kind = "column_in_passage";
        f.at = at;
        f.ids = columns;
        f.text = "人通口（" + gridPlace(document, at) + "）の上に柱が " + std::to_string(columns.size()) + " 本載り、柱の下の立上りが切れている";
        f.todo = "人通口を立上りに沿って " + whole(std::ceil(std::min(high + w / 2, w / 2 - low))) +
                 " mm 以上ずらすと柱から外れます（柱と、柱のそばのボルトの位置が先に決まります。柱を後から足した時は、基礎を作り直すと足した人通口は柱をよけます）";
        out.push_back(std::move(f));
      }
      if (!bolts.empty()) {
        SiteFit f;
        f.kind = "bolt_beside_passage";
        f.at = at;
        f.ids = bolts;
        f.text = "人通口（" + gridPlace(document, at) + "）の縁から " + (nearest < 0.5 ? std::string("0") : whole(nearest)) + " mm の所にアンカーボルトがある（かぶりが取れない）";
        const double room = after - before;  // lane houses4: whether a move is enough, or which width goes in
        const std::string how = !(room < 1e6) ? std::string("人通口をボルトから離します")
                                : room >= w - 1e-6
                                    ? "人通口を立上りに沿って " + whole(std::ceil(std::max(before + w / 2, w / 2 - after))) + " mm ずらすと離れます（両隣の柱・ボルトの間に、幅 " + whole(std::floor(room)) + " mm まで入る）"
                                    : "ここは両隣の柱・ボルトの間が狭く、幅 " + whole(w) + " mm では離せません。幅 " + whole(std::floor(std::max(room, 0.0))) + " mm までなら入ります。別の所に移すか、幅を小さくします";
        f.todo = how + "（アプリが人通口を足す時にあける " + whole(kPassageEdgeMm) + " mm は描くための目安で、法令の値ではありません）";
        out.push_back(std::move(f));
      }
    }
  }
}

// --- under the floor (lane sitefix3, B-12): the parts of it nobody gets to from a 床下点検口 ---
void underfloorFits(const Document& document, std::vector<SiteFit>& out) {
  // Lane stepcrawl1: a 人通口 in the wall of a step that is not one: not made any more, or the boards of the lowered floor in it.
  for (const Object& root : document.objects()) {
    if (!root.attributes.count("foundation_plan") || !counted(document, root)) continue;
    for (const StepPassage& p : stepPassages(document, root.id)) {
      if (p.made && p.passable) continue;
      SiteFit f;
      f.kind = "step_passage";
      f.at = gp_Pnt(p.x, p.y, p.made ? p.z0 : 0.0);
      f.ids = {root.id};
      f.text = "段差の人通口 " + std::to_string(p.no) + "は、" + stepPassageWords(p);
      f.todo = p.made ? "人通口の下端か高さ、下げた床の高さを見直すか、低い側に床下点検口を足します" : "基礎の入力で、人通口の位置か寸法を直すか、外します";
      out.push_back(std::move(f));
    }
  }
  const UnderfloorReach under = underfloorReach(document);
  if (under.parts.empty()) return;
  // Lane houses6fix: the 防湿コンクリート in the way of the 人通口: they are there, too low to go through.
  const std::string fill = under.overFill > 0 ? "防湿コンクリートの上端（damp_proof_top_z）が人通口 " + std::to_string(under.overFill) +
                                                    " か所をふさぎ、残る高さが足りません。上端を下げるか、人通口の高さ・位置を直します。又は" : std::string();
  const auto place = [&](const UnderfloorPart& p) {
    std::string rooms;
    for (std::size_t k = 0; k < p.rooms.size() && k < 3; ++k) rooms += (rooms.empty() ? "「" : "・「") + p.rooms[k] + "」";
    return rooms.empty() ? gridPlace(document, p.at) + " の床下" : rooms + (p.rooms.size() > 3 ? "ほか" : "") + "の床下（" + gridPlace(document, p.at) + "）";
  };
  if (under.hatches == 0) {  // which part is entered is not known: said once, with whether they join
    SiteFit f;
    f.kind = "underfloor_no_hatch";
    f.at = under.parts.front().at;
    f.ids = under.parts.front().roomIds;
    f.text = "床下点検口が 1 か所も入力されていない（床下は " + std::to_string(under.parts.size()) + " つに分かれている）";
    const bool dug = std::any_of(under.parts.begin(), under.parts.end(), [](const UnderfloorPart& p) { return p.dug; });
    f.todo = under.parts.size() == 1 ? "床下点検口を 1 か所以上置きます"
             : dug || !under.remakingJoins  // lane refbuild6fix: making it again would say the same
                 ? !fill.empty() ? fill + "、分かれた床下ごとに床下点検口を足します" : std::string(dug ? "掘り下げた所の周りには人通口を足せない" : "人通口の自動ではつながらない") + "ので、分かれた床下ごとに床下点検口を足します"
                                     : "床下点検口を置き、ほかの床下へは人通口でつなぎます（基礎を作り直すと、人通口の自動で全部の床下をつなぎます）";
    out.push_back(std::move(f));
    return;
  }
  for (const UnderfloorPart& p : under.parts) {
    if (p.hatches > 0) continue;
    SiteFit f;
    f.kind = "underfloor_unreached";
    f.at = p.at;
    f.ids = p.roomIds;
    f.text = place(p) + "へ、床下点検口からも人通口からも入れない";
    f.todo = p.dug ? "掘り下げた所の周りには人通口を足せないので、ここに床下点検口を足します（自動では足しません。段差の壁の人通口は、位置と寸法を決めれば開けられます）"
             : !fill.empty() ? fill + "、ここに床下点検口を足します"
             : !under.remakingJoins
                 ? "基礎を作り直しても、人通口の自動ではつながりません。ここに床下点検口を足すか、人通口の位置を指定します。土間で埋める作りなら土間を入力します"
                 : "基礎を作り直すと、人通口の自動で床下を全部つなぎます。ここに床下点検口を置くか、土間で埋める作りなら土間を入力します";
    out.push_back(std::move(f));
  }
}

// --- the floors: finish and base against the height over the members under them ---
void floorFits(const Document& document, std::vector<SiteFit>& out) {
  static const std::set<std::string> kUnder = {"sill", "floor_girder", "joist", "floor_beam", "rim_beam"};
  std::vector<std::pair<Box, const Object*>> members;
  for (const Object& o : document.objects())
    if (kUnder.count(attr(o, "kind")) && attr(o, "display_only") != "true")
      if (const auto b = boxOf(document, o)) members.push_back({*b, &o});
  if (members.empty()) return;
  const auto earth = earthFloorsIn(document);
  for (const RoomInfo& room : Modeler::roomsIn(document)) {
    const Object* marker = document.find(room.id);
    if (!marker || !room.closed || room.centre.size() < 3) continue;
    if (std::any_of(earth.begin(), earth.end(), [&](const EarthFloorShape& e) { return e.room == room.id && e.whole; })) continue;
    const RoomFinish finish = roomFinishOf(*marker);
    const double need = givenThickness(finish.floor) + givenThickness(finish.floorBase);
    if (need <= 0) continue;
    const double floor = room.at.Z() + finish.floorOffset.value_or(0.0);
    // The highest member the floor lies on: those running under the room, not only along its walls.
    std::optional<double> top;
    const Object* carrier = nullptr;
    for (const auto& [b, o] : members) {
      if (b.z1 > floor + 1.0 || b.z1 < floor - 400.0) continue;
      const bool alongX = b.x1 - b.x0 >= b.y1 - b.y0;
      const auto& outline = room.innerKnown && room.inner.size() >= 3 ? room.inner : room.centre;
      bool under = false;
      for (int k = 0; k <= 20 && !under; ++k) {
        const double f = k / 20.0;
        under = inside(outline, alongX ? b.x0 + (b.x1 - b.x0) * f : (b.x0 + b.x1) / 2, alongX ? (b.y0 + b.y1) / 2 : b.y0 + (b.y1 - b.y0) * f);
      }
      if (under && (!top || b.z1 > *top)) top = b.z1, carrier = o;
    }
    if (!top) continue;
    const double depth = floor - *top;
    if (need <= depth + 2.0) continue;  // (a millimetre or two is the levels' rounding)
    static const std::map<std::string, std::string> kWords = {
        {"sill", "土台"}, {"floor_girder", "大引"}, {"joist", "根太"}, {"floor_beam", "床梁"}, {"rim_beam", "胴差"}};
    SiteFit f;
    f.kind = "floor_over_level";
    f.at = room.at;
    f.ids = {room.id};
    f.text = "「" + room.name + "」の床（" + finish.floor + (finish.floorBase.empty() ? "" : "＋" + finish.floorBase) + "）は厚さ " + thicknessText(need) +
             " mm 以上で、FL と" + kWords.at(attr(*carrier, "kind")) + "天端の間 " + thicknessText(depth) + " mm に " + thicknessText(need - depth) + " mm 入らない";
    f.todo = "この室の大引・床梁を下げるか、床の高さか床の厚さを変えます";
    out.push_back(std::move(f));
  }
}

// --- the 玄関: the outer door, the sill and what stands on the earth floor ---
void entranceFits(const Document& document, std::vector<SiteFit>& out) {
  const auto earth = earthFloorsIn(document);
  if (earth.empty()) return;
  const auto rows = openingSchedule(document).rows;
  const auto rooms = Modeler::roomsIn(document);
  const auto fixtures = fixturesIn(document);
  const auto devices = Modeler::devicesIn(document);
  for (const EarthFloorShape& e : earth) {
    if (e.outline.size() < 3) continue;
    const std::string where = "「" + e.name + "」の土間";
    for (const OpeningRow& r : rows) {
      if (r.kind == "window" || std::abs(r.normal.Z()) > 1e-6 || r.width <= 0) continue;
      if (r.bottom < e.floorZ - 600.0 || r.bottom > e.floorZ + 50.0) continue;  // a door from the floor
      // It opens onto the earth floor on one side, and onto no room on the other.
      const gp_Vec n(r.normal.X(), r.normal.Y(), 0);
      const double reach = std::max(r.depth, 100.0) + 250.0;
      const gp_Pnt middle = r.center.Translated(n * (-r.depth / 2));
      const gp_Pnt a = middle.Translated(n * reach), b = middle.Translated(n * -reach);
      const bool aIn = inside(e.outline, a.X(), a.Y()), bIn = inside(e.outline, b.X(), b.Y());
      if (aIn == bIn) continue;
      const gp_Pnt& other = aIn ? b : a;
      if (std::any_of(rooms.begin(), rooms.end(), [&](const RoomInfo& q) {
            return q.closed && q.centre.size() >= 3 && std::abs(q.at.Z() - e.floorZ) < 600.0 && inside(q.centre, other.X(), other.Y());
          }))
        continue;
      const std::string door = r.mark.empty() ? "外の戸" : "外の戸 " + r.mark;
      const double off = r.bottom - e.top();
      if (std::abs(off) > 50.0) {
        SiteFit f;
        f.kind = "door_off_earth_floor";
        f.at = middle;
        f.ids = {r.host};
        f.text = door + " の下端（" + fromFloor(r.bottom - e.floorZ) + "）が" + where + "（" + fromFloor(e.floorOffset) + "）より " + whole(std::abs(off)) + " mm " +
                 (off > 0 ? "高い" : "低い");
        f.todo = "戸の下端を土間の高さに合わせる（開口の下端を変える）か、土間の高さを変えます";
        out.push_back(std::move(f));
      }
      // A sill going on across the door's width, over the earth floor.
      const gp_Vec along(-n.Y(), n.X(), 0);
      std::vector<ObjectId> sills, joists;
      double top = -1e300;
      for (const Object& o : document.objects()) {
        const bool joist = attr(o, "kind") == "joist";  // lane drawpolish4 (例題F・G・N 1階床伏図)
        if (attr(o, "kind") != "sill" && !joist) continue;
        const auto s = boxOf(document, o);
        if (!s || s->z1 < e.top() + 5.0 || s->z0 > e.floorZ) continue;
        double lo = 1e300, hi = -1e300, nearest = 1e300, farthest = -1e300;
        for (const double x : {s->x0, s->x1})
          for (const double y : {s->y0, s->y1}) {
            const gp_Vec d(middle, gp_Pnt(x, y, middle.Z()));
            lo = std::min(lo, d.Dot(along)), hi = std::max(hi, d.Dot(along));
            nearest = std::min(nearest, d.Dot(n)), farthest = std::max(farthest, d.Dot(n));
          }
        if (farthest - nearest > hi - lo || nearest > r.depth / 2 + 30.0 || farthest < -r.depth / 2 - 30.0) continue;
        if (std::min(hi, r.width / 2) - std::max(lo, -r.width / 2) < 100.0) continue;
        if (joist) {
          joists.push_back(o.id);
          continue;
        }
        sills.push_back(o.id);
        top = std::max(top, s->z1);
      }
      if (!joists.empty()) {
        SiteFit f;
        f.kind = "joist_across_entrance";
        f.at = middle;
        f.ids = joists;
        f.text = "根太が " + door + " の開口を横切り、" + where + "の上を通る";
        f.todo = "根太を土間の手前で切ります";
        f.elsewhere = true;
        out.push_back(std::move(f));
      }
      if (!sills.empty()) {
        SiteFit f;
        f.kind = "sill_across_entrance";
        f.at = middle;
        f.ids = sills;
        f.text = door + " の下を土台（天端 " + fromFloor(top - e.floorZ) + "）と立上りが通り、" + where + "（" + fromFloor(e.floorOffset) + "）より " + whole(top - e.top()) + " mm 高い";
        f.todo = "架構と基礎を作り直すと、土間に開く外の戸の幅で土台を切り、立上りを土間の高さまで下げます";
        out.push_back(std::move(f));
      }
    }
    if (e.whole) continue;  // a room that is an earth floor all over (a 土間の台所) is meant so
    std::vector<ObjectId> ids;
    std::string names;
    // Lane houses3 (家 B-4): up to the next floor, not 2,900 up: a kitchen of the second storey (its floor 2,850 up) over the
    // entrance was told to stand on the entrance's earth floor.
    double most = 2900.0;
    for (const FloorLevel& l : document.settings().levels)
      if (isFloorLevelName(l.name) && l.elevation > e.floorZ + 1000.0) most = std::min(most, l.elevation - 300.0 - e.floorZ);
    const auto told = [&](const ObjectId& id, const gp_Pnt& p, const std::string& word) {
      if (p.Z() - e.floorZ > most || p.Z() < e.floorZ - 600.0 || !inside(e.outline, p.X(), p.Y())) return;
      ids.push_back(id);
      if (!has(names, word)) names += (names.empty() ? "" : "・") + word;
    };
    for (const FixtureInfo& x : fixtures)
      if (x.kind == "kitchen") told(x.id, x.position, "キッチン（流し台）");
    for (const auto& d : devices)
      if (d.kind == "cooking_appliance") told(d.id, d.position, "こんろ");
      else if (d.kind == "range_hood") told(d.id, d.position, "レンジフード");
    if (!ids.empty()) {
      SiteFit f;
      f.kind = "kitchen_on_earth_floor";
      f.at = e.outline.front();
      f.ids = ids;
      f.text = names + " が" + where + "の上にある";
      f.todo = "台所の器具を床のある側へ動かすか、土間の範囲を直します";
      out.push_back(std::move(f));
    }
  }
}
}  // namespace

std::string gridPlace(const Document& document, const gp_Pnt& at) {
  struct Line {
    std::string name;
    double off;  // from the point, across the line
  };
  std::vector<Line> families[2];
  for (const Object& o : document.objects()) {
    const auto* node = std::get_if<GroupNode>(&o.recipe.base);
    if (!node || !node->grid || !document.isVisible(o.id)) continue;
    const gp_Pnt local = at.Transformed(document.worldTransform(o).Inverted());
    for (const GridAxis& a : node->grid->x) families[0].push_back({a.name, a.offset - local.X()});
    for (const GridAxis& a : node->grid->y) families[1].push_back({a.name, a.offset - local.Y()});
    break;
  }
  const std::string coordinates = "x " + whole(at.X()) + ", y " + whole(at.Y());
  if (families[0].empty() || families[1].empty()) return coordinates;
  std::string on[2], between[2];
  for (int k = 0; k < 2; ++k) {
    const Line *below = nullptr, *above = nullptr, *here = nullptr;
    for (const Line& l : families[k]) {
      if (std::abs(l.off) < 100.0 && (!here || std::abs(l.off) < std::abs(here->off))) here = &l;
      if (l.off <= 0 && (!below || l.off > below->off)) below = &l;
      if (l.off > 0 && (!above || l.off < above->off)) above = &l;
    }
    if (here) on[k] = here->name;
    if (below && above) between[k] = below->name + "〜" + above->name;
    else if (below || above) between[k] = (below ? below : above)->name + " の外";
  }
  if (!on[0].empty() && !on[1].empty()) return on[0] + "・" + on[1];
  if (!on[1].empty()) return on[1] + " 通り " + between[0];
  if (!on[0].empty()) return on[0] + " 通り " + between[1];
  return between[0] + "・" + between[1];
}

double givenThickness(const std::string& words, bool* all) {
  // Without what is in brackets (a pitch, a product's name).
  std::string plain;
  int depth = 0;
  for (std::size_t i = 0; i < words.size();) {
    if (words[i] == '(' || words.compare(i, 3, "（") == 0) {
      ++depth;
      i += words[i] == '(' ? 1 : 3;
    } else if (words[i] == ')' || words.compare(i, 3, "）") == 0) {
      depth = std::max(0, depth - 1);
      i += words[i] == ')' ? 1 : 3;
    } else {
      if (depth == 0) plain += words[i];
      ++i;
    }
  }
  std::vector<std::string> parts(1);
  for (std::size_t i = 0; i < plain.size();) {
    std::size_t cut = plain[i] == '+' || plain[i] == '/' ? 1 : 0;
    for (const char* s : {"＋", "、", "・", "／"})
      if (plain.compare(i, 3, s) == 0) cut = 3;
    if (cut) parts.emplace_back(), i += cut;
    else parts.back() += plain[i++];
  }
  double sum = 0;
  bool every = true, any = false;
  for (std::string part : parts) {
    if (part.find_first_not_of(" ") == std::string::npos) continue;
    any = true;
    double found = 0;
    // A size (45×45), a pitch (@303) is not told apart from a thickness for sure: the part is left out.
    if (!has(part, "@") && !has(part, "×") && !has(part, "x") && !has(part, "＠")) {
      for (std::size_t i = 0; i < part.size();) {
        if (!std::isdigit(static_cast<unsigned char>(part[i]))) {
          ++i;
          continue;
        }
        std::size_t end = i;
        while (end < part.size() && (std::isdigit(static_cast<unsigned char>(part[end])) || part[end] == '.')) ++end;
        const double value = std::strtod(part.substr(i, end - i).c_str(), nullptr);
        const std::string before = part.substr(0, i);
        std::size_t next = end;
        while (next < part.size() && part[next] == ' ') ++next;
        const std::string after = part.substr(next);
        const auto endsWith = [&](const std::string& w) { return before.size() >= w.size() && before.compare(before.size() - w.size(), w.size(), w) == 0; };
        const bool named = endsWith("t") || endsWith("t=") || endsWith("厚") || endsWith("厚さ") || endsWith("厚さ ") || endsWith("厚 ") || endsWith("t ");
        // on its own: after a space or the words, not a letter's (A5905), and nothing but mm or 厚 after it
        const bool apart = before.empty() || before.back() == ' ' || static_cast<unsigned char>(before.back()) >= 0x80;
        const bool unit = after.rfind("mm", 0) == 0 || after.rfind("㎜", 0) == 0 || after.rfind("ミリ", 0) == 0 || after.rfind("厚", 0) == 0;
        if (value > 0 && value <= 200 && (named || (apart && (after.empty() || unit)))) found = value;
        i = end;
      }
    }
    sum += found;
    every = every && found > 0;
  }
  if (all) *all = any && every;
  return sum;
}

// Lane exterior3 (ExteriorGround.cpp): of the site, on no storey.
static bool exteriorFit(const std::string& kind) {
  return kind == "drain_uphill" || kind == "drain_slope_differs" || kind == "basin_depth" || kind == "ground_to_building" || kind == "exterior_building" ||
         kind == "outdoor_unit_meets" || kind == "pipe_through_steps";  // lane worklist1
}
static std::vector<SiteFit> siteFitsMade(const Document& document) {
  std::vector<SiteFit> out;
  probe::Laps laps("site fits");  // lane blankwalk2
  passageFits(document, out);
  underfloorFits(document, out);
  floorFits(document, out);
  entranceFits(document, out);
  laps("passages, underfloor, floors, entrances");
  siteFitsOfTheFrame(document, out);  // lane drawpolish4
  laps("frame");
  siteFitsOfThePlaces(document, out);  // lane examplefix2
  laps("places");
  siteFitsOfTheSleeves(document, out);  // lane elevparts1
  laps("sleeves");
  siteFitsOfTheFraming(document, out);  // lane workset2
  laps("framing");
  siteFitsOfTheOutside(document, out);  // lane worklist1
  laps("outside");
  siteFitsOfTheExterior(document, out);  // lane exterior3
  laps("exterior");
  for (UpperFloorMisfit& w : upperFloorMisfits(document)) {  // lane upperfloor1 (told by the lowered floors' own check already)
    SiteFit f;
    f.kind = w.kind, f.text = std::move(w.text), f.todo = std::move(w.todo), f.ids = std::move(w.ids), f.at = w.at;
    out.push_back(std::move(f));
  }
  {
    // The FL each is on: the highest at or under its floor (an earth floor and a lowered room are under theirs).
    std::vector<FloorLevel> levels = document.settings().levels;
    std::sort(levels.begin(), levels.end(), [](const FloorLevel& a, const FloorLevel& b) { return a.elevation < b.elevation; });
    for (SiteFit& f : out) {
      if (f.kind == "column_in_passage" || f.kind == "bolt_in_passage" || f.kind == "bolt_beside_passage" ||
          f.kind == "sleeve_near" || f.kind == "pipe_in_foundation" || f.kind.rfind("underfloor_", 0) == 0 || (exteriorFit(f.kind) && f.kind != "pipe_through_steps"))
        continue;
      if (f.kind == "pipe_through_steps")  // lane worklist1: under the ground too, it is the lowest storey's
        if (const auto l = std::find_if(levels.begin(), levels.end(), [](const FloorLevel& x) { return isFloorLevelName(x.name); }); l != levels.end()) f.storey = floorLevelStorey(l->name);
      // Lane workset3 (例題K: the 1FL's hatch told on the 2FL's 天井伏図): a ceiling is over its floor, often within 600 mm of the next one.
      const double over = f.kind.rfind("ceiling_", 0) == 0 ? -1.0 : 600.0;
      for (const FloorLevel& l : levels)
        if (isFloorLevelName(l.name) && l.elevation <= f.at.Z() + over) f.storey = floorLevelStorey(l.name);
    }
  }
  for (const InsulationDepthIssue& i : insulationDepthIssues(document)) {
    if (i.layer.empty()) continue;
    SiteFit f;
    f.kind = "insulation_over_layer";
    f.ids = i.ids;
    // Lane drawreview6 (例題N 矩計図: which of the two roofs): the roofs by their names, when they are not all of them.
    std::string which;
    if (i.part == "屋根") {
      std::size_t all = 0;
      for (const Object& o : document.objects())
        if (const auto kind = o.attributes.find("kind"); kind != o.attributes.end() && kind->second == "roof" && !o.shape.IsNull()) ++all;
      if (all > i.ids.size() && i.ids.size() <= 3)
        for (const ObjectId& id : i.ids)
          if (const Object* roof = document.find(id); roof && !roof->name.empty()) which += (which.empty() ? "" : "・") + roof->name;
    }
    f.text = i.part + (which.empty() ? std::string() : "（" + which + "）") + "の充填断熱「" + i.insulation + "」が、入れる層「" + i.layer + "」" + thicknessText(i.room) + " mm より " + thicknessText(i.thickness - i.room) + " mm 厚く、入らない";
    f.elsewhere = true;
    out.push_back(std::move(f));
  }
  return out;
}
// Lane perf7: asked for by every plan for the work and by several tables: worked out once while the model stays.
std::vector<SiteFit> siteFits(const Document& document) {
  return document.kept<std::vector<SiteFit>>("site_fits", [&] {
    Counted::add("site fits");
    return siteFitsMade(document);
  });
}

bool siteFitListed(const SiteFit& fit) { return !fit.elsewhere || fit.kind == "bolt_in_passage"; }

std::vector<std::string> siteFitKeys(const std::vector<SiteFit>& fits) {
  std::vector<std::string> out;
  std::map<std::string, int> seen;
  for (const SiteFit& f : fits) {
    const std::string key = f.kind + "@" + whole(f.at.X()) + "," + whole(f.at.Y()) + "," + whole(f.at.Z());
    const int n = ++seen[key];
    out.push_back(n == 1 ? key : key + "#" + std::to_string(n));
  }
  return out;
}

std::string siteFitTitle(const Document& document, const SiteFit& fit) {
  static const std::map<std::string, std::string> kTitles = {
      {"column_in_passage", "人通口の上に柱"}, {"bolt_in_passage", "人通口の中にボルト"}, {"bolt_beside_passage", "人通口の縁にボルト"},
      {"floor_over_level", "床が厚すぎる"}, {"door_off_earth_floor", "戸の下端と土間の高さ"}, {"sill_across_entrance", "戸の下を土台が横切る"},
      {"kitchen_on_earth_floor", "台所の器具が土間の上"}, {"underfloor_unreached", "入れない床下"}, {"underfloor_no_hatch", "床下点検口が無い"},
      {"hatch_over_framing", "床下点検口の下に材"}, {"fixture_before_door", "戸の前をふさぐ器具"}, {"drain_under_porch", "ポーチの下の排水管"},
      {"hood_off_wall", "壁から離れたフード"}, {"joint_under_post", "上の柱の下に継手"}, {"column_through_beam", "梁を貫く柱"}, {"header_off_beam", "受け梁と上の梁のずれ"}, {"stud_short", "間柱の長さ"}, {"short_piece", "短い材"},
      {"over_stock", "定尺を超える材"}, {"floor_edge_loose", "端に受けの無い床下地合板"}, {"joint_in_cantilever", "持ち出しの継手"}, {"joint_at_eaves", "軒先の継手"}, {"board_in_joists", "床板と根太の高さ"},
      {"insulation_over_joist", "根太より厚い断熱"}, {"joist_across_entrance", "土間を横切る根太"}, {"balcony_beam_over_floor", "バルコニーの梁の高さ"},
      {"slab_bars", "底盤の配筋の納まり"}, {"slab_outline", "読み取れない耐圧盤の外形"}, {"vent_hole", "換気の穴に材"}, {"unit_bath", "ユニットバスの大きさ"}, {"device_off_wall", "壁から離れた機器"},
      {"lowered_floor_ceiling", "下げた床の下の天井"}, {"lowered_floor_beam", "下げた梁を受ける梁の成"}, {"lowered_floor_column", "下げた梁と 1 階の柱"}, {"lowered_floor_wall", "下げた床に出る下の壁"}, {"lowered_floor_brace", "下げた梁と筋かい"},
      {"lowered_floor_stair", "下げた床と階段の着く高さ"}, {"lowered_floor_pipe", "下げた床と配管"},
      {"stair_hole_wide", "階段より大きい床の開口"}, {"stair_hole_floor", "階段の開口の中の床と壁"}, {"stair_meets_frame", "階段の段と梁・壁の食い込み"}, {"stair_through_ceiling", "階段と下の室の天井"}, {"stair_rail_loose", "階段の手すりの支え"}, {"step_passage", "段差の人通口"},
      {"sleeve_near", "基礎を貫く配管の近さ"}, {"pipe_in_foundation", "基礎の中の配管"},  // lane elevparts1
      {"drain_uphill", "逆に流れる排水管"}, {"drain_slope_differs", "管底と勾配の食い違い"}, {"basin_depth", "ますの深さと管底"},  // lane exterior3
      {"ground_to_building", "建物へ下がる地面"}, {"exterior_building", "建築物かどうかの確認"},
      {"column_short", "通る梁に届かない柱"}, {"stud_no_top", "上に受けの無い間柱"}, {"opening_no_post", "端に受けの無いまぐさ・窓台"}, {"opening_frame_room", "窓・戸の枠が入らない所"}, {"stub_beam", "通し柱から持ち出す短い梁"},  // lane workset2
      {"rafter_span", "垂木を受ける間隔"}, {"beam_over_receiver", "受ける梁より高い梁"}, {"ceiling_hatch_beam", "天井点検口の上に梁"}, {"ceiling_hatch_light", "天井点検口に近い照明"}, {"stair_edge_open", "階段の開口の縁の手すり"},
      {"tatami_thickness", "畳の厚さ"}, {"ceiling_at_beams", "勾配天井の板の厚さ"}, {"insulation_no_layer", "断熱を入れる層"},
      {"outdoor_unit_meets", "外の機器と段・ます・竪樋"}, {"pipe_through_steps", "ポーチ・階段・デッキを通る配管"}, {"ceiling_light_framing", "照明の穴と壁・柱・梁"}};  // lane worklist1
  const auto it = kTitles.find(fit.kind);
  const std::string place = gridPlace(document, fit.at);
  return (it == kTitles.end() ? std::string("納まらない所") : it->second) + (place.empty() ? "" : "（" + place + "）");
}

bool siteFitFixable(const SiteFit& fit) {
  if (fit.kind == "hatch_over_framing" || fit.kind == "hood_off_wall" || fit.kind == "outdoor_unit_meets" || fit.kind == "ceiling_light_framing") return fit.to.has_value();
  return fit.kind == "column_in_passage" || fit.kind == "bolt_in_passage" || fit.kind == "bolt_beside_passage" || fit.kind == "joint_under_post" || fit.kind == "floor_edge_loose";
}

namespace {
struct Place {
  const char* kind;
  std::vector<const char*> sheets;  // words in the sheets' names
};
const std::vector<Place> kPlaces = {
    {"drain_uphill", {"外構図"}},  // lane exterior3
    {"drain_slope_differs", {"外構図"}},
    {"basin_depth", {"外構図"}},
    {"ground_to_building", {"外構図"}},
    {"exterior_building", {"外構図"}},
    {"column_in_passage", {"基礎・土台伏図", "基礎伏図"}},
    {"bolt_in_passage", {"基礎・土台伏図", "基礎伏図"}},
    {"bolt_beside_passage", {"基礎・土台伏図", "基礎伏図"}},
    {"underfloor_unreached", {"基礎・土台伏図", "基礎伏図"}},
    {"underfloor_no_hatch", {"基礎・土台伏図", "基礎伏図"}},
    {"step_passage", {"基礎・土台伏図", "基礎伏図"}},
    {"pipe_in_foundation", {"基礎・土台伏図", "基礎伏図"}},  // lane elevparts1 (sleeve_near: a column of the sleeves' table says it)
    {"sill_across_entrance", {"土台伏図", "基礎・土台伏図", "基礎伏図", "平面詳細図"}},
    {"floor_over_level", {"部位の構成表", "矩計図", "断面詳細図", "床伏図"}},
    {"insulation_over_layer", {"部位の構成表", "矩計図", "断面詳細図"}},
    {"door_off_earth_floor", {"建具表", "平面詳細図"}},
    {"kitchen_on_earth_floor", {"平面詳細図"}},
    {"stud_short", {"部材符号表"}},
    {"short_piece", {"部材符号表"}},
    {"over_stock", {"部材符号表"}},
    // Lane drawreview5: the ones whose timbers the sheet is of (makeView leaves the others' out).
    {"joint_in_cantilever", {"床伏図", "小屋伏図", "下屋伏図"}},
    {"joint_at_eaves", {"小屋伏図", "下屋伏図"}},
    {"board_in_joists", {"床伏図", "矩計図"}},  // base501: the 矩計図 draws and names both (例題 E・F・N)
    {"floor_edge_loose", {"床伏図"}},  // lane subfloor1
    {"insulation_over_joist", {"床伏図", "部位の構成表", "矩計図"}},
    {"joist_across_entrance", {"床伏図"}},
    {"balcony_beam_over_floor", {"床伏図"}},
    {"slab_bars", {"基礎の断面"}},
    {"slab_outline", {"基礎の断面"}},
    {"vent_hole", {"平面詳細図"}},
    {"unit_bath", {"平面詳細図"}},
    {"device_off_wall", {"平面詳細図"}},
    {"hatch_over_framing", {"床伏図"}},
    {"stair_hole_wide", {"床伏図"}},
    {"stair_hole_floor", {"床伏図"}},  // lane stairfix1
    {"stair_meets_frame", {"平面詳細図"}},
    {"stair_through_ceiling", {"天井伏図"}},
    {"stair_rail_loose", {"平面詳細図"}},  // lane stairrail1
    {"joint_under_post", {"床伏図", "小屋伏図", "下屋伏図"}},
    {"column_through_beam", {"床伏図", "小屋伏図", "下屋伏図"}},  // lane framefix3
    {"header_off_beam", {"床伏図", "小屋伏図", "下屋伏図"}},
    {"fixture_before_door", {"平面詳細図"}},
    {"hood_off_wall", {"平面詳細図"}},
    {"drain_under_porch", {"配置図", "外構図"}},
    {"lowered_floor_ceiling", {"床伏図", "矩計図", "断面詳細図"}},  // lane upperfloor1
    {"lowered_floor_beam", {"床伏図"}},
    {"lowered_floor_column", {"床伏図"}},  // lane lowerfix1
    {"lowered_floor_wall", {"床伏図", "平面詳細図"}},
    {"lowered_floor_brace", {"床伏図"}},
    {"lowered_floor_stair", {"平面詳細図"}},
    {"lowered_floor_pipe", {"床伏図"}},
    {"column_short", {"床伏図", "小屋伏図", "下屋伏図"}},  // lane workset2
    {"stud_no_top", {"部材符号表"}},
    {"opening_no_post", {"平面詳細図"}},
    {"opening_frame_room", {"平面詳細図"}},  // lane roughopen1
    {"stub_beam", {"小屋伏図"}},
    {"rafter_span", {"小屋伏図", "下屋伏図"}},
    {"beam_over_receiver", {"下屋伏図", "小屋伏図"}},
    {"ceiling_hatch_beam", {"天井伏図"}},
    {"ceiling_hatch_light", {"天井伏図"}},  // lane workset3
    {"stair_edge_open", {"平面詳細図"}},
    {"tatami_thickness", {"部位の構成表", "矩計図"}},
    {"ceiling_at_beams", {"天井伏図", "矩計図"}},
    {"insulation_no_layer", {"部位の構成表", "矩計図"}},
    {"outdoor_unit_meets", {"外構図"}},  // lane worklist1
    {"pipe_through_steps", {"設備図", "外構図"}},
    {"ceiling_light_framing", {"天井伏図"}},
};
// A storey's sheet by its name: 「1FL 平面詳細図」, 「1階床伏図（1/2…）」; 0: not one storey's.
int sheetStorey(const std::string& sheet) {
  int storey = 0;
  for (const char* w : {"平面詳細図", "床伏図", "天井伏図", "給排水衛生"})
    if (const auto at = sheet.find(w); at != std::string::npos) {
      std::string name = sheet.substr(0, at);
      while (!name.empty() && name.back() == ' ') name.pop_back();
      storey = floorLevelStorey(name);
    }
  return storey;
}
bool saysKind(const Place& p, const std::string& sheet) {
  return std::any_of(p.sheets.begin(), p.sheets.end(), [&](const char* w) {
    return has(sheet, w) && !(std::string(w) == "配置図" && has(sheet, "耐力壁配置図"));  // lane examplefix2: the site plan only
  });
}
bool onStorey(const SiteFit& f, int storey) { return storey == 0 || f.storey == 0 || f.storey == storey; }
// Lane worklist1: the ones with a row's words (SiteFit::kinds) once, with the names of all that are so (a plan with ten downlights by a
// wall said its sentence ten times).
std::string fitsTogether(const std::vector<const SiteFit*>& fits) {
  std::string all;
  std::vector<std::pair<std::string, std::string>> kinds;
  for (const SiteFit* f : fits) {
    if (f->kinds.empty() || f->name.empty()) all += (all.empty() ? "" : "／") + f->text;
    for (const std::string& k : f->name.empty() ? std::vector<std::string>{} : f->kinds) {
      auto it = std::find_if(kinds.begin(), kinds.end(), [&](const auto& one) { return one.first == k; });
      if (it == kinds.end()) kinds.push_back({k, f->name});
      else it->second += "、" + f->name;
    }
  }
  for (const auto& [kind, names] : kinds) all += (all.empty() ? "" : "／") + kind + "：" + names;
  return all;
}
std::string fitNote(const std::string& all) { return "要確認（このままでは納まりません）：" + all + "。"; }
}  // namespace

bool siteFitSheet(const std::string& sheet) {
  return std::any_of(kPlaces.begin(), kPlaces.end(), [&](const Place& p) { return saysKind(p, sheet); });
}

bool siteFitBelongs(const SiteFit& fit, const std::string& sheet) {
  return std::any_of(kPlaces.begin(), kPlaces.end(), [&](const Place& p) { return p.kind == fit.kind && saysKind(p, sheet) && onStorey(fit, sheetStorey(sheet)); });
}

std::vector<std::string> siteFitNotesLeft(const std::vector<SiteFit>& fits, const std::vector<std::string>& sheets) {
  std::vector<std::string> out;
  for (const Place& p : kPlaces) {
    std::vector<const SiteFit*> here;
    for (const SiteFit& f : fits)
      if (f.kind == p.kind && std::none_of(sheets.begin(), sheets.end(), [&](const std::string& s) {
            return !has(s, "断面詳細図") && saysKind(p, s) && onStorey(f, sheetStorey(s));  // (that one only names the 部位の構成表)
          }))
        here.push_back(&f);
    const std::string all = fitsTogether(here);
    if (!all.empty()) out.push_back(fitNote(all));
  }
  return out;
}

std::vector<std::string> siteFitNotes(const std::vector<SiteFit>& fits, const std::string& sheet) {
  const int storey = sheetStorey(sheet);
  std::vector<std::string> out;
  if (has(sheet, "断面詳細図")) {  // one line there: the whole words made the drawing smaller; the 構成表 has them
    std::string all;
    for (const SiteFit& f : fits)
      for (const auto& [kind, name] : {std::pair{"floor_over_level", "床の厚さ"}, std::pair{"insulation_over_layer", "充填断熱の厚さ"},
                                      std::pair{"insulation_over_joist", "床の断熱の厚さ"}})
        if (f.kind == kind && !has(all, name)) all += (all.empty() ? "" : "・") + std::string(name);
    if (!all.empty()) out.push_back("要確認（このままでは納まりません）：" + all + "。中身は「部位の構成表」の注にあります。");
    return out;
  }
  for (const Place& p : kPlaces) {
    if (!saysKind(p, sheet)) continue;
    std::vector<const SiteFit*> here;
    for (const SiteFit& f : fits)
      if (f.kind == p.kind && onStorey(f, storey)) here.push_back(&f);
    const std::string all = fitsTogether(here);
    if (!all.empty()) out.push_back(fitNote(all));
  }
  return out;
}

std::string absentEavesNote(const Document& document) {
  bool roof = false;
  for (const Object& o : document.objects()) roof = roof || (attr(o, "kind") == "roof" && document.isVisible(o.id));
  if (!roof) return {};
  const auto outline = projectOutline(document);
  const auto given = [&](const char* key) {
    const auto it = outline.find(key);
    const std::string text = it == outline.end() ? std::string() : projectOutlineText(key, it->second);
    return "（" + (text.empty() ? std::string("材料は未入力") : text) + "）";
  };
  const auto parts = roofParts(document);
  const bool gutter = std::any_of(parts.begin(), parts.end(), [](const PlacedRoofPart& p) { return p.spec.kind == "roof_gutter" && p.lost.empty(); });
  // Lane roofparts1: a 鼻隠し the frame made is drawn.
  const bool fascia = std::any_of(document.objects().begin(), document.objects().end(), [&](const Object& o) {
    return attr(o, "kind") == "fascia" && !attr(o, "frame_key").empty() && document.isVisible(o.id);
  });
  // Lane drawreview5: the 軒天 as the 外部仕上表 says it: the 軒裏's fire construction when no other is given.
  const std::string eave = outline.count("ext_soffit") ? std::string() : eaveFireWords(document);
  std::string words = "軒天" + (eave.empty() ? given("ext_soffit") : "（" + eave + "）") + (fascia ? "・破風" : "・鼻隠しと破風") + given("ext_fascia");
  if (!gutter) words += "・軒樋" + given("ext_gutter");
  // Lane workset2 (例題F・N: 「雨押え」 on no sheet): a 下屋 against the wall of the storey over it.
  const auto kindIs = [&](const char* kind) {
    return std::any_of(document.objects().begin(), document.objects().end(), [&](const Object& o) { return attr(o, "kind") == kind && document.isVisible(o.id); });
  };
  if (kindIs("rafter_hanger") && !kindIs("roof_flashing")) words += "・下屋と 2 階の外壁の取り合いの雨押え（材料と防水の立上りは未入力）";
  return "軒先でモデルに無い物（矩計図・部分詳細図の形は標準の納まり）：" + words + "。";
}

std::string waterproofSheetNote(const Document& document) {
  static const char* const kSheets[] = {"防水シート", "防水紙", "透湿", "フェルト", "ルーフィング"};
  const auto sheetIn = [&](const std::string& s) { return std::any_of(std::begin(kSheets), std::end(kSheets), [&](const char* w) { return has(s, w); }); };
  std::string codes;
  for (const BuildUp& b : buildUps(document).list)
    if (has(b.part, "外壁") && has(b.layers, "通気") && !sheetIn(b.layers)) codes += (codes.empty() ? "" : "・") + b.code;
  if (codes.empty()) return {};
  const std::string base = structuralSpecsOf(document).wallBase;
  return "外壁 " + codes + " の防水紙は層に入っていません（厚さが小さく、計に入れていない）。" +
         (sheetIn(base) ? "外壁の下地の仕様は「" + base + "」（仕様表・特記仕様書）。" : "防水紙：未入力。");
}
}  // namespace sbr::doc
