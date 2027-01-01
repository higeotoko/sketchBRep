// Lane refbuild3 (docs/lanes/refbuild3.md): a room's timber floor under its storey's. See sbr/doc/LoweredFloor.h.
#include "sbr/doc/LoweredFloor.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <stdexcept>

#include <BRepAlgoAPI_Common.hxx>
#include <BRepBndLib.hxx>
#include <BRepGProp.hxx>
#include <Bnd_Box.hxx>
#include <GProp_GProps.hxx>
#include <TopLoc_Location.hxx>
#include <gp_Ax3.hxx>
#include <gp_Trsf.hxx>
#include <nlohmann/json.hpp>

#include "EarthFloorParts.h"
#include "KeptArguments.h"
#include "sbr/ConstructionFoundation.h"
#include "sbr/doc/CeilingHeight.h"
#include "sbr/doc/SheetParts.h"
#include "sbr/doc/EarthFloor.h"
#include "sbr/doc/FoundationStepPassage.h"
#include "sbr/doc/Fixtures.h"
#include "sbr/doc/FoundationDeep.h"
#include "sbr/doc/FoundationDeepWork.h"  // docs/lanes/digdetail1.md
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SiteFit.h"
#include "sbr/doc/FoundationRebar.h"
#include "sbr/doc/Mep.h"
#include "sbr/doc/UnderfloorReach.h"

namespace sbr::doc {
namespace {
using namespace floorparts;
using json = nlohmann::json;
constexpr const char* kLowShape = "lowered_floor_shape";
constexpr const char* kLowRoom = "lowered_floor_room";
constexpr const char* kLowPart = "lowered_floor_part";
constexpr const char* kRoomOfStep = "earth_floor_room";  // the steps go with their room (Modeler::refitStairOpenings)
constexpr double kBoard = 12.0;                          // the upright boards: a size for drawing

struct Side {
  gp_Pnt a, b;
  double len = 0, ux = 0, uy = 0;
  gp_Pnt at(double s, double across) const { return {a.X() + ux * s - uy * across, a.Y() + uy * s + ux * across, 0}; }
};
// Counter-clockwise, no point in the middle of a straight side.
std::vector<gp_Pnt> tidy(std::vector<gp_Pnt> p) {
  for (gp_Pnt& q : p) q.SetZ(0);
  if (area2(p) < 0) std::reverse(p.begin(), p.end());
  for (std::size_t i = 0; i < p.size() && p.size() > 3;) {
    const gp_Pnt &a = p[(i + p.size() - 1) % p.size()], &b = p[i], &c = p[(i + 1) % p.size()];
    const double l1 = a.Distance(b), l2 = b.Distance(c);
    const double turn = (b.X() - a.X()) * (c.Y() - b.Y()) - (b.Y() - a.Y()) * (c.X() - b.X());
    if (l1 < 1 || l2 < 1 || std::abs(turn) < 1e-3 * l1 * l2) p.erase(p.begin() + static_cast<std::ptrdiff_t>(i));
    else ++i;
  }
  return p;
}
std::vector<Side> sidesOf(const std::vector<gp_Pnt>& p) {
  std::vector<Side> out;
  for (std::size_t i = 0; i < p.size(); ++i) {
    Side s{p[i], p[(i + 1) % p.size()]};
    s.len = s.a.Distance(s.b);
    s.ux = (s.b.X() - s.a.X()) / s.len;
    s.uy = (s.b.Y() - s.a.Y()) / s.len;
    out.push_back(s);
  }
  return out;
}
// The outline further in, each side by its own depth; empty when nothing sensible is left.
std::vector<gp_Pnt> inward(const std::vector<gp_Pnt>& outline, const std::vector<double>& depths) {
  if (std::all_of(depths.begin(), depths.end(), [](double d) { return d < 1e-6; })) return outline;
  const auto sides = sidesOf(outline);
  std::vector<gp_Pnt> out;
  for (std::size_t i = 0; i < sides.size(); ++i) {
    const Side &p = sides[(i + sides.size() - 1) % sides.size()], &q = sides[i];
    const double cross = p.ux * q.uy - p.uy * q.ux;
    if (std::abs(cross) < 1e-3) return {};
    const gp_Pnt a = p.at(0, depths[(i + sides.size() - 1) % sides.size()]), b = q.at(0, depths[i]);
    const double t = ((b.X() - a.X()) * q.uy - (b.Y() - a.Y()) * q.ux) / cross;
    out.emplace_back(a.X() + p.ux * t, a.Y() + p.uy * t, 0);
  }
  const auto after = sidesOf(out);
  for (std::size_t i = 0; i < sides.size(); ++i)
    if (after[i].len < 50 || after[i].ux * sides[i].ux + after[i].uy * sides[i].uy < 0.99) return {};
  return out;
}
struct OpenRun {
  std::size_t side;
  double from, to;
};
// Where the room's outline is a room line (no wall: the raised floor of the next room beyond it).
std::vector<OpenRun> openRuns(const Document& d, const RoomInfo& room, const std::vector<Side>& sides) {
  std::vector<OpenRun> out;
  for (const ObjectId& id : room.lines) {
    const Object* o = d.find(id);
    const auto* curve = o ? std::get_if<PolylineCurve>(&o->recipe.base) : nullptr;
    if (!curve) continue;
    const gp_Trsf world = d.worldTransform(*o);
    for (std::size_t k = 0; k + 1 < curve->points.size(); ++k) {
      const gp_Pnt p = curve->points[k].Transformed(world), q = curve->points[k + 1].Transformed(world);
      for (std::size_t i = 0; i < sides.size(); ++i) {
        const Side& s = sides[i];
        const auto along = [&](const gp_Pnt& r) { return (r.X() - s.a.X()) * s.ux + (r.Y() - s.a.Y()) * s.uy; };
        const auto across = [&](const gp_Pnt& r) { return -(r.X() - s.a.X()) * s.uy + (r.Y() - s.a.Y()) * s.ux; };
        if (std::abs(across(p)) > 1.5 || std::abs(across(q)) > 1.5) continue;
        const double from = std::max(0.0, std::min(along(p), along(q))), to = std::min(s.len, std::max(along(p), along(q)));
        if (to - from > 10) out.push_back({i, from, to});
      }
    }
  }
  return out;
}

json shapeJson(const LoweredFloorShape& s) {
  return {{"outline", points(s.outline)}, {"drop", s.drop}, {"inset", s.inset}, {"step", s.step}, {"ceiling_added", s.ceilingAdded},
          {"offset_before", s.offsetBefore ? json(*s.offsetBefore) : json()}};
}
json storedShape(const LoweredFloorShape& s) {
  json j = shapeJson(s);
  if (s.dig > 0) j["dig"] = s.dig, j["dig_same"] = s.digSame;  // lane refbuild6: no key without it
  if (s.upper()) j["method"] = s.method, j["fixtures"] = s.fixtures;  // lane upperfloor1: the same
  return j;
}
// Lane refbuild6: a foundation's deep_zones with this room's (the depth asked) in place of the one it had.
json zonesWith(const json& inputs, const ObjectId& room, const LoweredFloorShape* shape) {
  json out = json::array();
  for (const auto& e : inputs.value("deep_zones", json::array())) {
    if (!e.is_object() || e.value("room", std::string()) != room) {
      out.push_back(e);
      continue;
    }
    if (!shape || shape->dig <= 0) continue;
    json own = {{"room", room}, {"outline", points(shape->outline)}, {"depth", shape->dig}};
    // The slope's run kept when it was given a value of its own.
    if (e.contains("slope") && e.at("slope") != e.value("depth", json())) own["slope"] = e.at("slope");
    else own["slope"] = shape->dig;
    out.push_back(own);
    shape = nullptr;
  }
  if (shape && shape->dig > 0) out.push_back({{"room", room}, {"outline", points(shape->outline)}, {"depth", shape->dig}, {"slope", shape->dig}});
  return out;
}
std::vector<ObjectId> slabsOf(const Document& d, const ObjectId& room) {
  std::vector<ObjectId> out;
  for (const Object& o : d.objects()) {
    const auto kind = o.attributes.find("kind"), of = o.attributes.find(kLowRoom);
    if (kind != o.attributes.end() && kind->second == "slab" && of != o.attributes.end() && of->second == room) out.push_back(o.id);
  }
  return out;
}
json without(const json& inputs, const ObjectId& room) {
  json out = json::array();
  for (const auto& e : inputs.value("low_floors", json::array()))
    if (!(e.is_object() && e.value("room", std::string()) == room)) out.push_back(e);
  return out;
}
json nameless(json list) {
  for (auto& e : list)
    if (e.is_object()) e.erase("name");
  return list;
}
// The concrete the 床束 stand on inside the outline (耐圧盤, 防湿コンクリート): its top; none when there is none yet. Where it is
// dug down (lane refbuild6), the usual height there, before the digging.
std::optional<double> concreteUnder(const Document& d, const std::vector<gp_Pnt>& outline, double floorZ) {
  std::optional<double> top;
  const auto sides = sidesOf(outline);
  const gp_Pnt in = sides.empty() ? gp_Pnt() : sides[0].at(sides[0].len / 2, 200);
  for (const Object& o : d.objects()) {
    const std::string kind = o.isContainer() ? std::string() : attribute(d, o, "kind");
    if (kind != "foundation_slab" && kind != "foundation_damp_proof") continue;
    const Bnd_Box b = d.worldBounds(o);
    if (b.IsVoid()) continue;
    const gp_Pnt lo = b.CornerMin(), hi = b.CornerMax();
    if (in.X() < lo.X() || in.X() > hi.X() || in.Y() < lo.Y() || in.Y() > hi.Y() || hi.Z() > floorZ) continue;
    const auto dug = o.attributes.find(kFoundationDeepDepth);
    const double usual = hi.Z() + (dug == o.attributes.end() ? 0.0 : json::parse(dug->second, nullptr, false).get<double>());
    if (!top || usual > *top) top = usual;
  }
  return top;
}

// The frames under the room made again with (`shape`) or without its low floor, and the foundations made from them.
// `made`: the low floor is in a frame. Throws to refuse the whole step.
// `preserve`: the parts of the frame a person changed by hand stay as they are (lane lowerfix1).
void remakeLow(Modeler& m, const ObjectId& room, LoweredFloorShape* shape, bool upper, bool frames, bool foundations, bool preserve, json& result, bool& made) {
  result["frames"] = json::array();
  result["foundations"] = json::array();
  made = false;
  for (const FrameGrid& f : frameGrids(m)) {
    const json now = f.inputs.value("low_floors", json::array());
    const json others = without(f.inputs, room);
    const bool hadMine = others.size() != now.size();
    std::vector<std::array<int, 4>> rects;
    const std::string why = shape ? gridRectangles(f, shape->outline, rects) : std::string();
    if (why == "outside" && !hadMine) continue;
    if (upper && f.inputs.value("storeys", 2) < 2 && !hadMine) continue;
    json row = {{"frame", f.frame}, {"name", f.name}};
    const json list = json::parse(construction::foundationsOnFrame(m.document(), f.frame));
    if (shape && shape->dig > 0) {  // lane refbuild6: every way the foundation would be left as it is
      const std::string head = "基礎の底を掘り下げられません：";
      if (!frames || !foundations) throw std::runtime_error(head + "架構と基礎を作り直さない指定（frame / foundation: false）とは一緒に使えません");
      if (!why.empty()) throw std::runtime_error(head + "室「" + shape->name + "」の外周が架構「" + f.name + "」の通り芯に乗っていません。室を分ける線を通り芯に合わせるか、補助の通り芯を足します");
      bool any = false;
      for (const auto& e : list) {
        if (e.value("by", std::string()) == "pads") continue;
        any = true;
        if (e.value("by", std::string()) == "sources") throw std::runtime_error(head + "基礎「" + e.value("name", std::string()) + "」は土台を 1 本ずつ選んで作った物です。架構から作り直した基礎だけ掘り下げられます");
        if (e.value("status", std::string()) == "modified") throw std::runtime_error(head + "基礎「" + e.value("name", std::string()) + "」は手で直されています。基礎の画面で作り直してからにします");
      }
      if (!any) throw std::runtime_error(head + "この架構の布基礎・べた基礎がまだありません。先に基礎を作ります");
    }
    if (!frames) {
      row["status"] = "left";
      row["text"] = "架構は作り直していません（frame: false）。床組は未評価です。";
      result["frames"].push_back(row);
      continue;
    }
    json next = others;
    if (shape && why.empty()) {
      double stem = 0;
      if (shape->upper()) {  // lane upperfloor1: no stem and no concrete under it
        shape->inset = 60;   // half a beam's width (below: the beams' own, once they are made)
        for (const auto& r : rects)
          next.push_back({{"storey", 2}, {"x", {r[0], r[1]}}, {"y", {r[2], r[3]}}, {"room", room}, {"name", shape->name}, {"drop", shape->drop}, {"method", shape->method}});
      } else {
      for (const auto& e : list) {
        const json in = foundationInputs(m.document(), e.value("foundation", std::string()));
        stem = std::max({stem, in.value("stem_width", 150.0), in.value("inner_stem_width", 0.0)});
      }
      shape->inset = (stem > 0 ? stem : 150.0) / 2;
      const auto support = concreteUnder(m.document(), shape->outline, shape->floorZ);
      for (const auto& r : rects) {
        json e = {{"x", {r[0], r[1]}}, {"y", {r[2], r[3]}}, {"room", room}, {"name", shape->name}, {"drop", shape->drop}, {"inset", shape->inset}};
        if (support) e["support_z"] = std::round((*support - shape->dig) * 1000) / 1000;
        next.push_back(e);
      }
      }
    }
    if (shape && shape->upper() && !why.empty())
      throw std::runtime_error("室「" + shape->name + "」の外周が架構「" + f.name + "」の通り芯に乗っていないので、2 階の床組を下げられません。"
                               "室を分ける線・壁を通り芯に合わせるか、そこに補助の通り芯を足して架構を作り直してから下げます");
    if (shape && !why.empty()) {
      row["status"] = "off_grid";
      row["text"] = "室「" + shape->name + "」の外周が架構「" + f.name + "」の通り芯に乗っていないので、床組は下げていません（未評価）。"
                    "室を分ける線を通り芯に合わせるか、そこに補助の通り芯を足して架構を作り直してから、もう一度下げます。";
    }
    const bool same = nameless(next) == nameless(now);  // (the name is only for a room that is gone: loweredFloorsGone)
    if (!same) {
      const auto done = m.generateFrame(json{{"replace", f.frame}, {"on_modified", preserve ? "preserve" : "ask"}, {"inputs", {{"low_floors", next}}}}.dump());
      if (!done) throw std::runtime_error("架構「" + f.name + "」を作り直せません: " + done.error());
      if (upper && shape)  // lane lowerfix1: what the frame says of the lowered floor (posts made shorter, corner braces left out)
        for (const auto& w : json::parse(*done).value("warnings", json::array()))
          if (w.is_string() && w.get<std::string>().find("下げた床") != std::string::npos) result["notes"].push_back(w);
    }
    if (shape && why.empty()) made = true;
    if (!row.contains("status")) {
      row["status"] = same ? "unchanged" : "remade";
      row["text"] = same    ? "架構「" + f.name + "」の下げた床は前と同じです（作り直していません）。"
                    : shape && shape->upper() ? "架構「" + f.name + "」を作り直しました：" + loweredFloorWay(shape->method) + "形です。"
                    : shape ? "架構「" + f.name + "」を作り直しました：室の周りに土台を入れ、中に下げた大引・床束・厚物合板を入れました。"
                            : "架構「" + f.name + "」を作り直しました：床組を元の高さに戻しました。";
    }
    result["frames"].push_back(row);
    if (upper) {  // lane upperfloor1: the foundation only where the frame's change left it out of date
      std::set<std::string> was;
      for (const auto& e : list) was.insert(e.value("foundation", std::string()) + e.value("status", std::string()));
      for (const auto& e : json::parse(construction::foundationsOnFrame(m.document(), f.frame))) {
        const std::string id = e.value("foundation", std::string()), name = e.value("name", std::string("基礎"));
        if (same || was.count(id + e.value("status", std::string()))) continue;
        json line = {{"foundation", id}, {"name", name}};
        if (foundations && e.value("regenerable", false)) {
          if (const auto done = m.generateFoundation(json{{"replace", id}}.dump()); !done)
            throw std::runtime_error("基礎「" + name + "」を作り直せません: " + done.error());
          line["status"] = "remade", line["text"] = "基礎「" + name + "」を、作り直した架構に合わせました。";
        } else {
          line["status"] = "left", line["text"] = "基礎「" + name + "」は作り直していません（基礎の画面で、架構と合うか確かめます）。";
        }
        result["foundations"].push_back(line);
      }
      continue;
    }
    for (const auto& e : list) {
      const std::string id = e.value("foundation", std::string()), name = e.value("name", std::string("基礎"));
      const json had = foundationInputs(m.document(), id).value("deep_zones", json::array());
      const json zones = zonesWith(foundationInputs(m.document(), id), room, shape);
      if (e.value("by", std::string()) == "pads" || (same && zones == had)) continue;
      json line = {{"foundation", id}, {"name", name}};
      if (!foundations || e.value("status", std::string()) == "modified" || e.value("by", std::string()) == "sources") {
        line["status"] = "left";
        line["text"] = "基礎「" + name + "」は作り直していません（" +
                       (!foundations ? "foundation: false" : e.value("status", std::string()) == "modified" ? "手で直した基礎" : "土台を 1 本ずつ選んだ基礎") +
                       "）。下げた床の周りの土台の下に立上りがあるか、基礎の画面で確かめます（未評価）。";
      } else {
        const auto done = m.generateFoundation(json{{"replace", id}, {"inputs", zones == had ? json::object() : json{{"deep_zones", zones}}}}.dump());
        if (!done) throw std::runtime_error("基礎「" + name + "」を作り直せません: " + done.error());
        line["status"] = "remade";
        line["text"] = "基礎「" + name + "」を作り直しました" + (shape ? "：下げた床の周りの土台の下に立上りを入れました。" : "。");
        if (shape && shape->dig > 0) line["text"] = line["text"].get<std::string>() + "下げた床の下は、基礎の底も " + mm(shape->dig) + " mm 掘り下げました。";
        // Lane stepcrawl1: the 人通口 in the walls of the steps that went along, or do not fit any more.
        const auto answer = json::parse(*done, nullptr, false);
        if (answer.is_object() && answer.contains("step_passages"))
          for (const std::string& n : stepRowNotes(answer.at("step_passages"))) result["notes"].push_back(n);
      }
      result["foundations"].push_back(line);
    }
  }
}

// Lane refbuild6fix: how the underfloor is gone round, before and after: the 人通口 made by themselves and the parts nobody gets
// into. The dug place takes the passages out of the stems round it, and with them the way to what lies behind it.
struct Crawl {
  std::size_t added = 0;
  UnderfloorReach under;
};
Crawl crawlOf(const Document& d) {
  Crawl out;
  for (const Object& o : d.objects())
    if (const auto stored = o.attributes.find("foundation_plan"); stored != o.attributes.end())
      out.added += foundationPassageRows(json::parse(stored->second, nullptr, false), true).size();
  out.under = underfloorReach(d);
  return out;
}
void tellCrawl(const Crawl& before, const Document& now, json& result) {
  const Crawl after = crawlOf(now);
  const auto was = underfloorUnreached(before.under), shut = underfloorUnreached(after.under);
  json parts = json::array();
  std::string places;
  for (const UnderfloorPart& p : shut) {
    const bool had = !p.dug && std::any_of(was.begin(), was.end(), [&](const UnderfloorPart& q) { return q.roomIds == p.roomIds && q.at.Distance(p.at) < 200; });
    std::string name;
    for (std::size_t k = 0; k < p.rooms.size() && k < 3; ++k) name += (k ? "・「" : "「") + p.rooms[k] + "」";
    if (p.rooms.size() > 3) name += "ほか";
    if (name.empty()) name = "室名の無い所";
    parts.push_back({{"rooms", p.rooms}, {"room_ids", p.roomIds}, {"at", {std::round(p.at.X()), std::round(p.at.Y())}},
                     {"area_m2", std::round(p.areaMm2 / 1e4) / 100}, {"dug", p.dug}, {"new", !had}});
    if (!had) places += (places.empty() ? "" : "、") + name + (p.dug ? "（掘り下げた所）" : "");
  }
  std::string text;
  if (after.added < before.added)
    text = "自動の人通口が " + std::to_string(before.added) + " か所から " + std::to_string(after.added) + " か所に減りました（掘り下げた所の周りの立上りには足せません）。";
  if (!places.empty()) text += "床下でつながらなくなり、入れなくなる所：" + places + "。それぞれに床下点検口を足します（要確認）。";
  if (after.under.overLowered > 0)
    text += "位置を決めて入れた人通口のうち " + std::to_string(after.under.overLowered) +
            " か所は、穴が下げた床に掛かる（床の横か上に出る）ので、決めた高さでは床下へ通れません。基礎の入力から外すか、位置を変えます（要確認）。";
  result["underfloor"] = {{"passages_before", before.added}, {"passages_after", after.added}, {"parts", after.under.parts.size()},
                          {"hatches", after.under.hatches}, {"passages_over_the_floor", after.under.overLowered}, {"unreached", parts}, {"text", text}};
  if (!text.empty()) result["notes"].push_back(text);
}

// Lane upperfloor1: the second storey's beam (of the storey's own height) under a plan point: its top and its width.
bool beamUnder(const Document& d, double x, double y, double floorZ, double& top, double& width) {
  bool any = false;
  for (const Object& o : d.objects()) {
    const std::string kind = o.isContainer() ? std::string() : attribute(d, o, "kind");
    if ((kind != "floor_beam" && kind != "rim_beam") || o.attributes.count(kLowRoom)) continue;
    const Bnd_Box b = d.worldBounds(o);
    if (b.IsVoid()) continue;
    const gp_Pnt lo = b.CornerMin(), hi = b.CornerMax();
    if (x < lo.X() - 1 || x > hi.X() + 1 || y < lo.Y() - 1 || y > hi.Y() + 1 || hi.Z() > floorZ + 1 || hi.Z() < floorZ - 200) continue;
    if (any && hi.Z() <= top) continue;
    any = true, top = hi.Z(), width = std::min(hi.X() - lo.X(), hi.Y() - lo.Y());
  }
  return any;
}
// Lane upperfloor1: the fixtures standing in the room go down (up) with its floor.
std::vector<ObjectId> moveFixtures(Modeler& m, const std::vector<ObjectId>& ids, double by) {
  std::vector<ObjectId> moved;
  for (const ObjectId& id : ids)
    if (const Object* o = m.document().find(id); o && !o->locked) moved.push_back(id);
  if (moved.empty()) return moved;
  if (const Status st = m.move(moved, gp_Vec(0, 0, by)); !st) throw std::runtime_error("室の中の器具を動かせません: " + st.message());
  return moved;
}
std::vector<ObjectId> fixturesOn(const Document& d, const std::vector<gp_Pnt>& outline, double floorZ) {
  std::vector<ObjectId> out;
  for (const FixtureInfo& f : fixturesIn(d))
    if (std::abs(f.position.Z() - floorZ) < 5 && inside(outline, f.position.X(), f.position.Y())) out.push_back(f.id);
  return out;
}
// Lane lowerfix1 (codereview11, 3): back up go only the fixtures that stand on the lowered floor now, in the room (one put there since
// too). One a person took elsewhere or put at another height was lifted as well, and hung in the air: it stays, and is told by name.
void raiseFixtures(Modeler& m, const LoweredFloorShape& kept, json& result) {
  const auto on = fixturesOn(m.document(), kept.outline, kept.top());
  std::vector<ObjectId> left;
  for (const ObjectId& id : kept.fixtures)
    if (m.document().find(id) && std::find(on.begin(), on.end(), id) == on.end()) left.push_back(id);
  for (const ObjectId& id : fixturesOn(m.document(), kept.outline, kept.floorZ))
    if (std::find(left.begin(), left.end(), id) == left.end()) left.push_back(id);
  const auto moved = moveFixtures(m, on, kept.drop);
  for (const ObjectId& id : on)
    if (std::find(moved.begin(), moved.end(), id) == moved.end()) left.push_back(id);  // (locked)
  if (left.empty()) return;
  std::string names;
  for (const ObjectId& id : left) names += "「" + m.document().find(id)->name + "」";
  result["fixtures_left"] = left;
  result["notes"].push_back("器具" + names + "は、下げた床の上に無い（人が動かした・ロックされている）ので、高さを変えていません。置く高さを確かめます。");
}

// Lane outerdefault1: how far in from each side of the room's outline the timbers standing there (土台・胴差・梁・柱) come between the
// lowered floor and the FL. The floor, the boards and the nosing stop at the deepest of those faces, so nothing is notched. Measured
// on the timbers themselves: the outline's are at the columns' outer faces or on their lines, and a 通し柱 may be wider than they are.
// Nothing deeper than what is known without them (`inset`: the stem, half a beam): that.
std::vector<double> standingFaces(const Document& d, const std::vector<Side>& sides, const LoweredFloorShape& s) {
  std::vector<double> in(sides.size(), s.inset);
  if (s.inset < 1e-6) return in;  // no frame made for it
  static const std::set<std::string> timbers = {"sill", "floor_beam", "floor_girder", "rim_beam", "column", "through_column"};
  for (const Object& o : d.objects()) {
    if (o.isContainer() || !timbers.count(attribute(d, o, "kind"))) continue;
    const bool post = attribute(d, o, "kind").find("column") != std::string::npos;
    const Bnd_Box box = d.worldBounds(o);
    if (box.IsVoid() || box.CornerMax().Z() < s.top() + 1 || box.CornerMin().Z() > s.floorZ - 1) continue;
    for (std::size_t i = 0; i < sides.size(); ++i) {
      const Side& side = sides[i];
      gp_Trsf local;  // X along the side, Y into the room
      local.SetTransformation(gp_Ax3(gp_Pnt(side.a.X(), side.a.Y(), 0), gp_Dir(0, 0, 1), gp_Dir(side.ux, side.uy, 0)));
      const auto at = [&](const Bnd_Box& b) {
        return !b.IsVoid() && b.CornerMin().X() < side.len - 1 && b.CornerMax().X() > 1 && b.CornerMin().Y() < 1 && b.CornerMax().Y() > in[i] + 0.001;
      };
      if (!at(box.Transformed(local))) continue;
      Bnd_Box exact;
      BRepBndLib::Add(d.worldShape(o).Moved(TopLoc_Location(local)), exact, false);
      exact.SetGap(0);
      const double length = exact.CornerMax().X() - exact.CornerMin().X(), width = exact.CornerMax().Y() - exact.CornerMin().Y();
      // (across the side: the next side's timber, its joint a little way in)
      if (at(exact) && (width < length + 1 || post) && exact.CornerMax().Y() < 200) in[i] = std::round(exact.CornerMax().Y() * 1000) / 1000;
    }
  }
  return in;
}

void layBoards(Modeler& m, const LoweredFloorShape& s, const RoomInfo& room, const std::vector<Side>& sides, const std::vector<double>& faces,
               const std::vector<gp_Pnt>& edge, json& result);
// The lowered floor itself, the step's nosing and the upright boards round the drop.
void layFloor(Modeler& m, const LoweredFloorShape& s, const RoomInfo& room, const std::vector<ObjectId>& opened, json& result) {
  const auto check = [](const Status& st) {
    if (!st) throw std::runtime_error(st.message());
  };
  const std::vector<gp_Pnt> outline = tidy(s.outline);
  const auto sides = sidesOf(outline);
  const std::vector<double> faces = standingFaces(m.document(), sides, s);
  const std::vector<gp_Pnt> edge = inward(outline, faces);
  if (edge.empty()) throw std::runtime_error("室「" + s.name + "」が小さすぎるか細すぎて、床を下げられません");
  const Object* source = opened.empty() ? nullptr : m.document().find(opened.front());
  if (!source)  // the storey's floor drawn without this room: a floor like it
    for (const Object& o : m.document().objects()) {
      if (o.isContainer() || attribute(m.document(), o, "kind") != "slab" || o.attributes.count(kLowRoom)) continue;
      const Bnd_Box b = m.document().worldBounds(o);
      if (b.IsVoid() || std::abs(b.CornerMax().Z() - s.floorZ) > 1.0) continue;
      source = &o;
      break;
    }
  if (source) {
    const Bnd_Box b = m.document().worldBounds(*source);
    const double thickness = std::round((b.CornerMax().Z() - b.CornerMin().Z()) * 1000) / 1000;
    const auto words = source->attributes;  // copied: the objects move when one is added
    const auto id = m.createSlab(edge, s.top(), thickness);
    if (!id) throw std::runtime_error("下げた床を作れません: " + id.error());
    static const std::set<std::string> own = {"kind", "top_level", "top_offset", "base_level", "host", "room", "mark"};
    for (const auto& [key, value] : words)
      if (!own.count(key) && !value.empty()) check(m.setAttribute({*id}, key, value));
    check(m.setAttribute({*id}, kLowRoom, s.room));
    check(m.rename(*id, "下げた床（" + s.name + "）"));
    result["floor"] = *id;
  } else {
    result["floor"] = nullptr;
    result["notes"].push_back("この階に床（床ツールの床）が無いので、下げた床の板は作っていません。床を作ってからもう一度下げます。");
  }
  result["steps"] = json::array();
  if (s.step) layBoards(m, s, room, sides, faces, edge, result);
}
void layBoards(Modeler& m, const LoweredFloorShape& s, const RoomInfo& room, const std::vector<Side>& sides, const std::vector<double>& faces,
               const std::vector<gp_Pnt>& edge, json& result) {
  const auto check = [](const Status& st) {
    if (!st) throw std::runtime_error(st.message());
  };
  const auto runs = openRuns(m.document(), room, sides);
  std::map<std::size_t, double> nosing;  // each run's depth
  bool unfitted = false;
  for (std::size_t k = 0; k < runs.size(); ++k) {
    const Side& side = sides[runs[k].side];
    const double middle = (runs[k].from + runs[k].to) / 2;
    double sillTop = 0, sillWidth = 0;
    const gp_Pnt mid = side.at(middle, 0);
    const bool sill = s.upper() ? beamUnder(m.document(), mid.X(), mid.Y(), s.floorZ, sillTop, sillWidth)
                                : sillUnder(m.document(), mid.X(), mid.Y(), s.floorZ, sillTop, sillWidth);
    Modeler::MemberSpec spec;
    spec.section.width = std::max(faces[runs[k].side] + kBoard, 30.0);
    spec.section.depth = std::round(std::min(sill && s.floorZ - sillTop > 5 ? s.floorZ - sillTop : 40.0, s.drop) * 10) / 10;
    spec.anchor.up = 1;
    spec.role = "entrance_step";
    spec.name = "上がり框（下げた床）";
    nosing[k] = spec.section.depth;
    const StepRun run{side.at(runs[k].from, 0), side.at(runs[k].to, 0), 0, "室を分ける線の所"};
    const StepFit fit = fitStep(m, run, spec, s.floorZ, s.room, 0.0);
    unfitted |= fit.left || fit.none;
    for (const StepPiece& piece : fit.pieces) {
      check(m.setAttribute({piece.id}, kLowPart, "nosing"));
      result["steps"].push_back({{"id", piece.id}, {"length", std::round(piece.length)}, {"rise", s.drop}});
    }
  }
  if (runs.empty()) result["notes"].push_back("上がり框は作っていません：室の境が全部壁です（戸の所の段差は、戸の納まりとして決めます）。");
  if (unfitted) result["notes"].push_back("上がり框の一部が、ほかの部材と重なるか、入る場所がありません（要確認）。");
  // The upright boards: along each side of the lowered floor, on it, up to the nosing's underside or the FL.
  const auto inner = sidesOf(edge);
  int boards = 0;
  for (std::size_t i = 0; i < sides.size(); ++i) {
    const Side& side = sides[i];
    const auto along = [&](const gp_Pnt& r) { return (r.X() - side.a.X()) * side.ux + (r.Y() - side.a.Y()) * side.uy; };
    const Side& before = sides[(i + sides.size() - 1) % sides.size()];
    const bool convex = before.ux * side.uy - before.uy * side.ux > 0;
    const double from = along(inner[i].a) + (convex ? kBoard : 0), to = along(inner[i].b);
    std::vector<std::pair<double, double>> cuts{{from, s.floorZ}};  // from here on: up to this height
    std::vector<std::size_t> mine;
    for (std::size_t k = 0; k < runs.size(); ++k)
      if (runs[k].side == i) mine.push_back(k);
    std::sort(mine.begin(), mine.end(), [&](std::size_t a, std::size_t b) { return runs[a].from < runs[b].from; });
    for (const std::size_t k : mine) {
      cuts.push_back({std::max(from, runs[k].from), s.floorZ - nosing[k]});
      cuts.push_back({std::min(to, runs[k].to), s.floorZ});
    }
    for (std::size_t c = 0; c < cuts.size(); ++c) {
      const double a = cuts[c].first, b = c + 1 < cuts.size() ? cuts[c + 1].first : to, high = cuts[c].second;
      if (b - a < 20 || high - s.top() < 5) continue;
      Modeler::MemberSpec spec;
      spec.section.width = kBoard;
      spec.section.depth = high - s.top();
      spec.anchor.up = 1;
      spec.role = "entrance_step";
      spec.name = "段差の立上り板";
      gp_Pnt p = side.at(a, faces[i] + kBoard / 2), q = side.at(b, faces[i] + kBoard / 2);
      p.SetZ(high), q.SetZ(high);
      spec.start = p, spec.end = q;
      const auto id = m.createMember(spec);
      if (!id) throw std::runtime_error("段差の立上り板を作れません: " + id.error());
      check(m.setAttribute({*id}, kRoomOfStep, s.room));
      check(m.setAttribute({*id}, kLowPart, "board"));
      ++boards;
    }
  }
  result["boards"] = boards;
}

std::string rowsText(const json& result) {
  std::string t;
  for (const char* key : {"frames", "foundations"})
    for (const auto& r : result.value(key, json::array())) t += r.value("text", std::string());
  return t;
}
// Lane upperfloor1: the second storey's floor members in and round an upper lowered floor.
struct UpperFraming {
  std::vector<const Object*> own;       // the lowered floor's
  int beams = 0, joists = 0, ordinary = 0;
  double lowest = 1e300;
};
bool runsThrough(const Document& d, const Object& o, const std::vector<gp_Pnt>& outline) {  // some of it is inside, off the outline
  const Bnd_Box box = d.worldBounds(o);
  if (box.IsVoid()) return false;
  const gp_Pnt lo = box.CornerMin(), hi = box.CornerMax();
  const bool alongX = hi.X() - lo.X() >= hi.Y() - lo.Y();
  const double length = alongX ? hi.X() - lo.X() : hi.Y() - lo.Y();
  const int samples = std::clamp(static_cast<int>(length / 100.0), 1, 400);
  for (int k = 0; k < samples; ++k) {
    const double t = (k + 0.5) / samples, px = alongX ? lo.X() + t * length : (lo.X() + hi.X()) / 2, py = alongX ? (lo.Y() + hi.Y()) / 2 : lo.Y() + t * length;
    if (inside(outline, px, py) && toOutline(outline, px, py) > 90) return true;
  }
  return false;
}
// Lane lowerfix1: is the room now a hole of the second floor (a 吹抜け) all over?
bool openedAll(const Document& d, const LoweredFloorShape& s) {
  const auto holes = floorHoles(d, "second_floor");
  if (holes.empty() || s.outline.size() < 3) return false;
  double x0 = 1e300, x1 = -1e300, y0 = 1e300, y1 = -1e300;
  for (const gp_Pnt& p : s.outline) x0 = std::min(x0, p.X()), x1 = std::max(x1, p.X()), y0 = std::min(y0, p.Y()), y1 = std::max(y1, p.Y());
  int in = 0;
  for (int i = 0; i < 20; ++i)
    for (int k = 0; k < 20; ++k) {
      const double x = x0 + (x1 - x0) * (i + 0.5) / 20, y = y0 + (y1 - y0) * (k + 0.5) / 20;
      if (!inside(s.outline, x, y) || toOutline(s.outline, x, y) < 90) continue;
      ++in;
      if (std::none_of(holes.begin(), holes.end(), [&](const FloorHole& h) { return x > h.at[0] && x < h.at[2] && y > h.at[1] && y < h.at[3]; })) return false;
    }
  return in > 0;
}
UpperFraming upperFramingOf(const Document& d, const LoweredFloorShape& s) {
  static const std::set<std::string> kinds = {"floor_beam", "rim_beam", "joist", "floor_sheathing", "horizontal_brace"};
  UpperFraming out;
  for (const Object& o : d.objects()) {
    if (o.isContainer()) continue;
    const std::string kind = attribute(d, o, "kind");
    if (!kinds.count(kind)) continue;
    const Bnd_Box box = d.worldBounds(o);
    if (box.IsVoid()) continue;
    if (attribute(d, o, kLowRoom) == s.room) {
      out.own.push_back(&o);
      out.beams += kind == "floor_beam";
      out.joists += kind == "joist";
      out.lowest = std::min(out.lowest, box.CornerMin().Z());
      continue;
    }
    if (s.method == "layers" && kind != "joist") continue;
    if (box.CornerMax().Z() > s.floorZ + 1 || box.CornerMax().Z() < s.top() - 1 || box.CornerMax().Z() < s.floorZ - 200) continue;
    out.ordinary += runsThrough(d, o, s.outline);
  }
  return out;
}
// Lane lowerfix2: the floor's members changed by hand (the frame keeps them as they are) that lie at another height than the plan's now,
// and those of a floor let down that is no more where it was. Never moved nor taken away here: told.
struct LeftByHand {
  const Object* part = nullptr;
  ObjectId room;                // the lowered floor it was made for ("": none)
  bool put = false;             // that floor is back at the storey's height
  std::optional<double> off;    // mm over (+) or under (-) the plan's height; none: the plan has no such member
};
std::vector<LeftByHand> leftByHand(const Document& d) {
  std::vector<LeftByHand> out;
  static const std::set<std::string> kinds = {"floor_beam", "rim_beam", "joist", "floor_sheathing", "floor_girder", "floor_post"};
  std::map<ObjectId, json> levels;     // by the frame
  std::map<ObjectId, std::set<std::string>> let;  // the rooms let down in it
  for (const Object& o : d.objects()) {
    const auto* group = std::get_if<GroupNode>(&o.recipe.base);
    if (!group || group->constructionFrame.empty()) continue;
    const json manifest = json::parse(group->constructionFrame, nullptr, false);
    if (!manifest.is_object()) continue;
    levels[o.id] = manifest.value("hand_levels", json::object());
    let[o.id];
    for (const auto& e : manifest.value("inputs", json::object()).value("low_floors", json::array()))
      if (e.is_object()) let[o.id].insert(e.value("room", std::string()));
  }
  if (levels.empty()) return out;
  for (const Object& o : d.objects()) {
    if (o.isContainer() || o.shape.IsNull() || !kinds.count(attribute(d, o, "kind"))) continue;
    const std::string key = attribute(d, o, "frame_key");
    if (key.empty()) continue;
    const auto frame = std::find_if(levels.begin(), levels.end(), [&](const auto& f) { return d.isAncestor(f.first, o.id); });
    if (frame == levels.end()) continue;
    LeftByHand r{&o, attribute(d, o, kLowRoom), false, std::nullopt};
    r.put = !r.room.empty() && !let.at(frame->first).count(r.room);
    if (const auto at = frame->second.find(key); !r.put && at != frame->second.end()) {
      r.off = d.worldBounds(o).CornerMax().Z() - at->get<double>();
      if (std::abs(*r.off) <= 10) continue;  // a little to one side: the person's own
    } else if (!r.put && (r.room.empty() || key.find("/kept") == std::string::npos)) {
      continue;
    }
    out.push_back(r);
  }
  return out;
}
std::string leftNames(const Document& d, const std::vector<const LeftByHand*>& list) {
  static const std::map<std::string, std::string> names = {{"floor_beam", "床梁"}, {"rim_beam", "胴差"}, {"joist", "根太"},
                                                           {"floor_sheathing", "床の板"}, {"floor_girder", "大引"}, {"floor_post", "床束"}};
  std::string out;
  for (std::size_t i = 0; i < list.size() && i < 5; ++i) {
    const Bnd_Box b = d.worldBounds(*list[i]->part);
    const gp_Pnt lo = b.CornerMin(), hi = b.CornerMax();
    const auto& off = list[i]->off;
    out += (i ? "、" : "") + gridPlace(d, gp_Pnt((lo.X() + hi.X()) / 2, (lo.Y() + hi.Y()) / 2, hi.Z())) + "の" + names.at(attribute(d, *list[i]->part, "kind")) +
           (off ? "（" + mm(std::abs(*off)) + " mm " + (*off > 0 ? "高い" : "低い") + "）" : std::string());
  }
  return out + (list.size() > 5 ? " ほか" : "");
}
// Of a floor put back at the storey's height.
std::string putBackWords(const Document& d, const std::vector<const LeftByHand*>& list) {
  return "床を元の高さに戻しましたが、下げた時の床組のうち手で直した " + std::to_string(list.size()) + " 本が、下げた高さに残っています：" + leftNames(d, list) +
         "。元の高さの床組は別に作ってあります。選んで消すか、残すなら、ほかの材と重ならない高さに合わせます。";
}
// Of a floor as it is let down now, or of the storey's own.
std::string otherHeightWords(const Document& d, const std::vector<const LeftByHand*>& list) {
  std::string out;
  std::vector<const LeftByHand*> off, none;
  for (const LeftByHand* r : list) (r->off ? off : none).push_back(r);
  if (!off.empty())
    out += "手で直した床組 " + std::to_string(off.size()) + " 本が、今の計画の高さと違います：" + leftNames(d, off) + "。選んで消すか（消した所は、作り直しても空いたままです）、計画の高さに合わせます。";
  if (!none.empty()) out += "手で直した床組 " + std::to_string(none.size()) + " 本は、今の下げ方の計画に無い材です：" + leftNames(d, none) + "。選んで消すか、周りの材と重ならない高さに合わせます。";
  return out;
}
// What to say once a floor is put back.
void tellPutBack(const Document& d, const ObjectId& room, json& result) {
  const auto all = leftByHand(d);
  std::vector<const LeftByHand*> mine, others;
  for (const LeftByHand& r : all) {
    if (r.put && r.room == room) mine.push_back(&r);
    else if (!r.put && r.room.empty() && *r.off < 0) others.push_back(&r);  // one brought down with the floor
  }
  if (!mine.empty()) result["notes"].push_back("要確認：" + putBackWords(d, mine));
  if (!others.empty()) result["notes"].push_back("要確認：" + otherHeightWords(d, others));
}
const std::set<std::string>& framingKinds() {
  static const std::set<std::string> kinds = {"floor_girder", "joist", "floor_sheathing", "floor_post"};
  return kinds;
}
struct Framing {
  int own = 0, girders = 0, posts = 0, ordinary = 0;
  double girderLow = 1e300;
};
Framing framingOf(const Document& d, const LoweredFloorShape& s) {
  Framing out;
  for (const Object& o : d.objects()) {
    if (o.isContainer()) continue;
    const std::string kind = attribute(d, o, "kind");
    if (!framingKinds().count(kind)) continue;
    const Bnd_Box box = d.worldBounds(o);
    if (box.IsVoid()) continue;
    const gp_Pnt lo = box.CornerMin(), hi = box.CornerMax();
    if (hi.Z() > s.floorZ + 1 || hi.Z() < s.floorZ - 2000) continue;
    const double x = (lo.X() + hi.X()) / 2, y = (lo.Y() + hi.Y()) / 2;
    const bool mine = attribute(d, o, kLowRoom) == s.room;
    if (mine) {
      ++out.own;
      out.girders += kind == "floor_girder";
      out.posts += kind == "floor_post";
      if (kind == "floor_girder") out.girderLow = std::min(out.girderLow, lo.Z());
      continue;
    }
    if (kind == "floor_post") {
      out.ordinary += inside(s.outline, x, y) && toOutline(s.outline, x, y) > 30;
      continue;
    }
    const bool alongX = hi.X() - lo.X() >= hi.Y() - lo.Y();
    const double length = alongX ? hi.X() - lo.X() : hi.Y() - lo.Y();
    const int samples = std::clamp(static_cast<int>(length / 100.0), 1, 400);
    for (int k = 0; k < samples; ++k) {
      const double t = (k + 0.5) / samples, px = alongX ? lo.X() + t * length : x, py = alongX ? y : lo.Y() + t * length;
      if (!inside(s.outline, px, py) || toOutline(s.outline, px, py) <= 30) continue;
      ++out.ordinary;
      break;
    }
  }
  return out;
}
}  // namespace

std::optional<LoweredFloorShape> loweredFloorOf(const Document& document, const Object& marker) {
  const auto stored = marker.attributes.find(kLowShape);
  if (stored == marker.attributes.end() || !isRoom(marker)) return std::nullopt;
  const json j = json::parse(stored->second, nullptr, false);
  if (!j.is_object() || !j.contains("outline") || !j.at("outline").is_array() || !j.contains("drop") || !j.at("drop").is_number())
    return std::nullopt;
  LoweredFloorShape s;
  s.room = marker.id;
  const TextNote& note = std::get<TextNote>(marker.recipe.base);
  s.name = note.text;
  s.floorZ = note.position.Transformed(document.worldTransform(marker)).Z();
  for (const auto& p : j.at("outline")) {
    if (!p.is_array() || p.size() != 2 || !p[0].is_number() || !p[1].is_number()) return std::nullopt;
    s.outline.emplace_back(p[0].get<double>(), p[1].get<double>(), 0.0);
  }
  if (s.outline.size() < 3) return std::nullopt;
  s.drop = j.at("drop").get<double>();
  s.inset = j.value("inset", 0.0);
  s.step = j.value("step", true);
  if (j.contains("dig") && j.at("dig").is_number()) s.dig = j.at("dig").get<double>(), s.digSame = j.value("dig_same", false);
  s.method = j.value("method", std::string());
  if (j.contains("fixtures") && j.at("fixtures").is_array())
    for (const auto& id : j.at("fixtures")) s.fixtures.push_back(id.get<std::string>());
  s.ceilingAdded = j.value("ceiling_added", 0.0);
  if (j.contains("offset_before") && j.at("offset_before").is_number()) s.offsetBefore = j.at("offset_before").get<double>();
  return s;
}
std::vector<LoweredFloorShape> loweredFloorsIn(const Document& document) {
  std::vector<LoweredFloorShape> out;
  for (const Object& o : document.objects())
    if (auto s = loweredFloorOf(document, o)) out.push_back(std::move(*s));
  return out;
}

std::vector<LoweredFloorGone> loweredFloorsGone(const Document& document) {
  std::vector<LoweredFloorGone> out;
  for (const Object& o : document.objects()) {
    const auto* group = std::get_if<GroupNode>(&o.recipe.base);
    if (!group || group->constructionFrame.empty()) continue;
    const json manifest = json::parse(group->constructionFrame, nullptr, false);
    if (!manifest.is_object() || !manifest.contains("inputs") || !manifest.at("inputs").contains("low_floors") ||
        !manifest.contains("grid") || !manifest.at("grid").is_string())
      continue;
    const Object* grid = document.find(manifest.at("grid").get<std::string>());
    const auto* axes = grid ? std::get_if<GroupNode>(&grid->recipe.base) : nullptr;
    if (!axes || !axes->grid) continue;
    const gp_Trsf world = document.worldTransform(*grid);
    const auto line = [](const std::vector<GridAxis>& all, const json& pair, int end) -> std::optional<double> {
      if (!pair.is_array() || pair.size() != 2 || !pair[end].is_number_integer()) return std::nullopt;
      const int n = pair[end].get<int>();
      return n < 0 || n >= static_cast<int>(all.size()) ? std::nullopt : std::optional<double>(all[n].offset);
    };
    for (const auto& e : manifest.at("inputs").at("low_floors")) {
      if (!e.is_object() || !e.contains("x") || !e.contains("y") || !e.contains("drop") || !e.at("drop").is_number()) continue;
      const std::string room = e.value("room", std::string());
      const Object* marker = room.empty() ? nullptr : document.find(room);
      if (room.empty() || (marker && isRoom(*marker) && loweredFloorOf(document, *marker))) continue;
      const auto x0 = line(axes->grid->x, e.at("x"), 0), x1 = line(axes->grid->x, e.at("x"), 1), y0 = line(axes->grid->y, e.at("y"), 0),
                 y1 = line(axes->grid->y, e.at("y"), 1);
      if (!x0 || !x1 || !y0 || !y1) continue;
      std::array<gp_Pnt, 4> r{gp_Pnt(*x0, *y0, 0), gp_Pnt(*x1, *y0, 0), gp_Pnt(*x1, *y1, 0), gp_Pnt(*x0, *y1, 0)};
      for (gp_Pnt& p : r) p.Transform(world), p.SetZ(0);
      auto mine = std::find_if(out.begin(), out.end(), [&](const LoweredFloorGone& g) { return g.shape.room == room && g.frame == o.id; });
      if (mine == out.end()) {
        LoweredFloorGone g;
        g.frame = o.id;
        g.shape.room = room;
        g.shape.name = e.value("name", std::string("名前の分からない室"));
        g.shape.drop = e.at("drop").get<double>();
        g.shape.method = e.value("method", std::string());
        g.shape.outline.assign(r.begin(), r.end());
        const std::string level = manifest.value("levels", json::object()).value(e.value("storey", 1) == 2 ? "second_fl" : "first_fl", std::string());
        for (const FloorLevel& l : document.settings().levels)
          if (l.id == level) g.shape.floorZ = l.elevation;
        for (const DeepFoundation& deep : deepFoundations(document))
          if (deep.room == room) g.shape.dig = deep.depth;
        out.push_back(std::move(g));
        mine = std::prev(out.end());
      }
      mine->areaM2 += r[0].Distance(r[1]) * r[1].Distance(r[2]) / 1e6;
      mine->areas.push_back(r);
    }
  }
  return out;
}

// Lane outerdefault1: is the floor, with its boards, as it is laid to these faces?
static bool laidTo(const Document& d, const LoweredFloorShape& s, const std::vector<Side>& sides, const std::vector<double>& faces) {
  const auto edge = inward(tidy(s.outline), faces);
  const auto slabs = slabsOf(d, s.room), steps = stepsOf(d, s.room);
  if (edge.empty() || slabs.size() > 1 || (slabs.empty() && steps.empty())) return false;
  for (const ObjectId& id : slabs) {
    const Object& slab = *d.find(id);
    const Bnd_Box is = d.worldBounds(slab);
    Bnd_Box as;
    for (const gp_Pnt& p : edge) as.Add(gp_Pnt(p.X(), p.Y(), s.top()));
    if (slab.locked || std::holds_alternative<BooleanFeature>(slab.recipe.base) || is.IsVoid() || std::abs(is.CornerMax().Z() - s.top()) > 0.5 ||
        std::hypot(is.CornerMin().X() - as.CornerMin().X(), is.CornerMin().Y() - as.CornerMin().Y()) > 0.5 ||
        std::hypot(is.CornerMax().X() - as.CornerMax().X(), is.CornerMax().Y() - as.CornerMax().Y()) > 0.5)
      return false;
  }
  for (const ObjectId& id : steps) {
    const Object& board = *d.find(id);
    if (board.locked) return false;
    if (attribute(d, board, kLowPart) != "board") continue;
    const Bnd_Box b = d.worldBounds(board);
    if (b.IsVoid()) return false;
    const gp_Pnt mid((b.CornerMin().X() + b.CornerMax().X()) / 2, (b.CornerMin().Y() + b.CornerMax().Y()) / 2, 0);
    bool on = false;
    for (std::size_t i = 0; i < sides.size() && !on; ++i) {
      const double dx = mid.X() - sides[i].a.X(), dy = mid.Y() - sides[i].a.Y();
      const double along = dx * sides[i].ux + dy * sides[i].uy, across = dy * sides[i].ux - dx * sides[i].uy;
      on = along > 0 && along < sides[i].len && std::abs(across - faces[i] - kBoard / 2) < 0.5;
    }
    if (!on) return false;
  }
  return true;
}
std::vector<LoweredFloorStood> loweredFloorsStanding(const Document& document) {
  std::vector<LoweredFloorStood> out;
  for (const LoweredFloorShape& s : loweredFloorsIn(document)) {
    if (s.inset < 1e-6) continue;  // no frame made for it
    const auto sides = sidesOf(tidy(s.outline));
    const auto faces = standingFaces(document, sides, s);
    LoweredFloorStood stood{s.room, {}, faces};
    // (laid before this lane: everywhere by half the beam's width)
    for (const auto& laid : {faces, std::vector<double>(sides.size(), s.inset)})
      if (stood.laid.empty() && laidTo(document, s, sides, laid)) stood.laid = laid;
    out.push_back(stood);
  }
  return out;
}
std::vector<std::string> refitLoweredFloors(Modeler& m, const std::vector<LoweredFloorStood>& before) {
  std::vector<std::string> notes;
  const auto same = [](const std::vector<double>& a, const std::vector<double>& b) {
    return std::equal(a.begin(), a.end(), b.begin(), b.end(), [](double x, double y) { return std::abs(x - y) < 0.01; });
  };
  const auto need = [](const Status& st) {
    if (!st) throw std::runtime_error(st.message());
  };
  std::vector<RoomInfo> rooms;
  for (const LoweredFloorStood& was : before) {
    const Object* marker = m.document().find(was.room);
    const auto shape = marker ? loweredFloorOf(m.document(), *marker) : std::nullopt;
    if (!shape) continue;
    const auto outline = tidy(shape->outline);
    const auto sides = sidesOf(outline);
    const auto faces = standingFaces(m.document(), sides, *shape);
    if (same(faces, was.laid.empty() ? was.faces : was.laid)) continue;
    const auto edge = inward(outline, faces);
    if (rooms.empty()) rooms = m.rooms();
    const RoomInfo* room = findRoom(rooms, was.room);
    if (was.laid.empty() || edge.empty() || !room) {
      notes.push_back("室「" + shape->name + "」の下げた床と段差の立上り板は、手で直してあるので動かしていません。周りの梁・柱と重ならないか確かめます（要確認）。");
      continue;
    }
    for (const ObjectId& id : slabsOf(m.document(), was.room)) {  // the same floor, to its new edge
      const Object old = *m.document().find(id);
      const Bnd_Box b = m.document().worldBounds(old);
      const auto laid = m.createSlab(edge, shape->top(), std::round((b.CornerMax().Z() - b.CornerMin().Z()) * 1000) / 1000);
      if (!laid) throw std::runtime_error("下げた床を梁・柱の面に合わせられません: " + laid.error());
      const Object made = *m.document().find(*laid);
      dropTrial(m, {*laid});
      Object now = old;
      now.recipe = made.recipe, now.shape = made.shape, now.transform = made.transform, now.parent = made.parent;
      Command command{"Lower Floor", {}, {}, {}, std::nullopt};
      command.deltas.push_back({id, old, now, std::nullopt});
      m.history().execute(std::move(command));
    }
    if (const auto steps = stepsOf(m.document(), was.room); !steps.empty()) {
      dropTrial(m, steps);
      json result = {{"steps", json::array()}, {"notes", json::array()}};
      layBoards(m, *shape, *room, sides, faces, edge, result);
      for (const auto& n : result.at("notes")) notes.push_back("室「" + shape->name + "」：" + n.get<std::string>());
    }
    notes.push_back("室「" + shape->name + "」の下げた床と段差の立上り板を、作り直した梁・柱の室内側の面に合わせました。");
  }
  return notes;
}

std::string loweredFloorWay(const std::string& method) {
  if (method == "beams") return "床梁を下げる";
  if (method == "hung") return "梁の間に根太で落とし込む";
  if (method == "layers") return "梁はそのままで床の層を薄くする";
  return {};
}

namespace {
// Lane upperfloor1: nobody has said how: what each way would do to this room's frame, nothing changed.
json waysToChoose(Modeler& m, const LoweredFloorShape& s, bool preserve) {
  static const std::map<std::string, std::string> kWhat = {
      {"beams", "室の中の床梁・根太・合板をまとめて下げ、室の周りの梁の横に掛けます。段差が大きい時に使います。下の階の天井が低くなり、周りの梁は、下げた梁を受けられる成が要ります。"},
      {"hung", "室の中に梁を通さず、周りの梁の間に受け材と根太で床を落とし込みます。浴室・洗面などの小さい室向き。広い室で中を大きい床梁が通る時は、できません。"},
      {"layers", "梁は動かさず、根太をやめて厚物合板を直に張るか、仕上げを薄くします。下げられるのは床の層の厚さの分だけです。"}};
  json out = json::array();
  for (const char* method : {"beams", "hung", "layers"}) {
    json row = {{"method", method}, {"name", loweredFloorWay(method)}, {"text", kWhat.at(method)}, {"possible", nullptr}, {"why", "架構がまだ無いので、入るかは未評価です。"}};
    LoweredFloorShape trial = s;
    trial.method = method;
    json unused = json::object();
    bool made = false;
    const int open = m.history().groupDepth();
    m.history().beginGroup("Try Lower Floor");
    try {
      remakeLow(m, s.room, &trial, true, true, false, preserve, unused, made);
      if (made) row["possible"] = true, row["why"] = "この室に入ります（断面は未照査）。";
    } catch (const std::exception& e) {
      if (std::string(e.what()).find("requires_decision") != std::string::npos) {  // lane lowerfix1: that is asked first, not a way's
        m.history().abortTo(open);
        throw;
      }
      row["possible"] = false, row["why"] = e.what();
    }
    m.history().abortTo(open);
    out.push_back(row);
  }
  return out;
}
}  // namespace

namespace {
constexpr const char* kPreserveWords = "on_modified は ask（手で直した部材があれば断る）か preserve（手で直した部材を残して作り直す）です";
bool readPreserve(const json& a, bool& preserve) {
  if (!a.contains("on_modified")) return true;
  const json& v = a.at("on_modified");
  preserve = v == "preserve";
  return preserve || v == "ask";
}
bool overlaps(const LoweredFloorGone& g, const std::vector<gp_Pnt>& outline) {
  for (const auto& r : g.areas)
    for (int i = 0; i < 10; ++i)
      for (int k = 0; k < 10; ++k) {
        const double u = (i + 0.5) / 10, v = (k + 0.5) / 10;
        const gp_XYZ p = r[0].XYZ() + (r[1].XYZ() - r[0].XYZ()) * u + (r[3].XYZ() - r[0].XYZ()) * v;
        if (inside(outline, p.X(), p.Y())) return true;
      }
  return false;
}
// The floor of a room that is gone: out of the frame and the foundation, and what is left of it in the model.
Result<std::string> restoreGone(Modeler& m, const LoweredFloorGone& g, bool preserve) {
  using R = Result<std::string>;
  const LoweredFloorShape& s = g.shape;
  json result = {{"room", s.room}, {"name", s.name}, {"room_gone", true}, {"notes", json::array()}};
  const int openBefore = m.history().groupDepth();
  m.history().beginGroup("Restore Floor");
  try {
    dropTrial(m, stepsOf(m.document(), s.room));
    dropTrial(m, slabsOf(m.document(), s.room));
    if (s.upper()) {  // which fixtures went down is no longer written: those standing on it now
      std::vector<ObjectId> on;
      for (const auto& r : g.areas)
        for (const ObjectId& id : fixturesOn(m.document(), {r.begin(), r.end()}, s.top()))
          if (std::find(on.begin(), on.end(), id) == on.end()) on.push_back(id);
      if (const auto moved = moveFixtures(m, on, s.drop); !moved.empty())
        result["notes"].push_back("下げた床の高さにあった器具 " + std::to_string(moved.size()) + " 点も、同じだけ上げました。");
    }
    const auto closed = m.setEarthFloorOpenings(s.room, {}, s.floorZ);
    if (!closed) throw std::runtime_error(closed.error());
    result["floors_closed"] = *closed;
    bool unused = false;
    remakeLow(m, s.room, nullptr, s.upper(), true, true, preserve, result, unused);
    tellPutBack(m.document(), s.room, result);  // lane lowerfix2
  } catch (const std::exception& e) {
    m.history().abortTo(openBefore);
    return R::failure(e.what());
  }
  m.history().endGroup();
  result["text"] = "消えた室「" + s.name + "」の下げた床を、元の高さに戻しました。" + rowsText(result);
  return result.dump();
}
}  // namespace

Result<std::string> lowerFloor(Modeler& m, const std::string& argsJson) {
  using R = Result<std::string>;
  const json a = json::parse(argsJson, nullptr, false);
  if (!a.is_object() || !a.contains("room") || !a.at("room").is_string()) return R::failure("床を下げる室（room: 室の id）を指定します");
  for (const auto& [key, value] : a.items()) {
    static const std::set<std::string> flags = {"keep_ceiling", "step", "frame", "foundation"};
    if (key != "room" && key != "drop" && key != "dig" && key != "method" && key != "on_modified" && !flags.count(key)) return R::failure("不明な項目: " + key);
    if (flags.count(key) && !value.is_boolean()) return R::failure(key + " は true / false です");
  }
  bool preserve = false;
  if (!readPreserve(a, preserve)) return R::failure(kPreserveWords);
  const ObjectId roomId = a.at("room").get<std::string>();
  const Object* marker = m.document().find(roomId);
  if (!marker || !isRoom(*marker)) return R::failure("室ツールで作った室を指定します: " + roomId);
  if (marker->locked) return R::failure("室「" + marker->name + "」はロックされています");
  const std::vector<RoomInfo> rooms = m.rooms();
  const RoomInfo* found = findRoom(rooms, roomId);
  if (!found || !found->closed || found->centre.size() < 3)
    return R::failure("室「" + (found ? found->name : roomId) + "」が壁で閉じていません。壁か、室を分ける線で囲んでから床を下げます");
  const RoomInfo room = *found;
  const bool upper = room.at.Z() > lowestFloor(rooms) + 1.0;  // lane upperfloor1
  if (upper) {
    bool third = std::any_of(rooms.begin(), rooms.end(), [&](const RoomInfo& r) { return r.at.Z() > lowestFloor(rooms) + 1500.0 && r.at.Z() < room.at.Z() - 1500.0; });
    for (const FloorLevel& l : m.document().settings().levels)
      third |= isFloorLevelName(l.name) && std::abs(l.elevation - room.at.Z()) < 1.0 && floorLevelStorey(l.name) > 2;
    if (third) return R::failure("床を下げられるのは 1 階と 2 階の室です。室「" + room.name + "」は 3 階以上で、架構がまだ無いので作れません");
    if (a.contains("dig") && a.at("dig") != false && a.at("dig") != 0) return R::failure("基礎の底を掘り下げる（dig）は、一番下の階の室だけです");
  }
  if (a.contains("method") && !a.at("method").is_null()) {
    if (!a.at("method").is_string() || loweredFloorWay(a.at("method").get<std::string>()).empty())
      return R::failure("下げ方（method）は beams（床梁を下げる）・hung（梁の間に落とし込む）・layers（床の層を薄くする）のどれかです");
    if (!upper) return R::failure("下げ方（method）を選ぶのは 2 階の室だけです。一番下の階の床は、床束で受けます");
  }
  if (earthFloorOf(m.document(), *marker)) return R::failure("室「" + room.name + "」には土間があります。先に土間を外します");
  const auto kept = loweredFloorOf(m.document(), *marker);
  if (!a.contains("drop") && !kept) return R::failure("下げる寸法（drop：階の FL からの mm。例：300）を指定します");
  if (a.contains("drop") && !a.at("drop").is_number()) return R::failure("下げる寸法（drop）は mm です");
  const double drop = a.contains("drop") ? a.at("drop").get<double>() : kept->drop;
  if (drop < 0) return R::failure("床を FL より上げる形は、まだ作れません。下げる寸法は正の数で入れます");
  if (!std::isfinite(drop) || drop < 10 || drop > 1500) return R::failure("下げる寸法は 10〜1500 mm です");
  for (const auto& other : room.openTo) {
    const Object* next = m.document().find(other.id);
    if (next && (earthFloorOf(m.document(), *next) || loweredFloorOf(m.document(), *next)))
      return R::failure("線だけで隣り合う室「" + other.name + "」も床が下がっています。下がった床どうしが線で続く形は、まだ作れません。"
                        "一つの室にまとめて下げるか、間に壁を置きます");
  }
  LoweredFloorShape s;
  s.room = roomId;
  s.name = room.name;
  s.floorZ = room.at.Z();
  s.drop = drop;
  s.outline = room.centre;
  for (gp_Pnt& p : s.outline) p.SetZ(0);
  if (area2(s.outline) < 0) std::reverse(s.outline.begin(), s.outline.end());
  for (const LoweredFloorGone& g : loweredFloorsGone(m.document())) {  // lane lowerfix1: not two under one another
    if (g.shape.room == roomId || std::abs(g.shape.floorZ - s.floorZ) > 1.0 || !overlaps(g, s.outline)) continue;
    return R::failure("この場所には、消えた室「" + g.shape.name + "」の下げた床（" + flText(-g.shape.drop) + "）が、架構に残っています。先にそれを元の高さに戻します"
                      "（restore_floor の room: " + g.shape.room + "。画面では「床を下げる」の窓の室の一覧から）");
  }
  s.step = a.value("step", kept ? kept->step : true);
  s.digSame = kept && kept->digSame;
  s.dig = s.digSame ? drop : kept ? kept->dig : 0.0;
  if (a.contains("dig")) {  // lane refbuild6
    const json& dig = a.at("dig");
    if (!dig.is_boolean() && !dig.is_number()) return R::failure("基礎の底を掘り下げる深さ（dig）は、true（床と同じだけ）か mm です");
    s.digSame = dig.is_boolean() && dig.get<bool>();
    s.dig = dig.is_boolean() ? (s.digSame ? drop : 0.0) : dig.get<double>();
    if (!std::isfinite(s.dig) || s.dig < 0 || s.dig > 1500 || (s.dig > 0 && s.dig < 10)) return R::failure("基礎の底を掘り下げる深さは 10〜1500 mm です（0 か false で掘り下げない）");
  }
  RoomFinish finish = roomFinishOf(*marker);
  s.offsetBefore = kept ? kept->offsetBefore : finish.floorOffset;
  const bool keepCeiling = a.value("keep_ceiling", kept ? std::abs(kept->ceilingAdded) > 0 : true);
  const double plain = finish.ceilingHeight - (kept ? kept->ceilingAdded : 0.0);
  if (finish.ceilingHeight > 0 && plain > 0) {
    s.ceilingAdded = keepCeiling ? drop + s.offsetBefore.value_or(0.0) : 0;  // (from the floor it had: lane lowerfix1)
    finish.ceilingHeight = plain + s.ceilingAdded;
  }
  finish.floorOffset = -drop;
  if (upper) {  // lane upperfloor1: the way is a person's choice
    s.method = a.contains("method") && a.at("method").is_string() ? a.at("method").get<std::string>() : kept ? kept->method : std::string();
    if (drop > 1000) return R::failure("2 階の床を下げる寸法は 1000 mm までです");
    if (!s.upper()) {
      json choices;
      try {
        choices = waysToChoose(m, s, preserve);
      } catch (const std::exception& e) {
        return R::failure(e.what());
      }
      std::string text = "入力待ち：室「" + s.name + "」（2 階）の床を " + mm(drop) + " mm 下げる、下げ方（method）を選びます。まだ何も変えていません。";
      for (const auto& c : choices)
        text += "\n・" + c.at("name").get<std::string>() + "（" + c.at("method").get<std::string>() + "）：" +
                (c.at("possible").is_null() ? "" : c.at("possible").get<bool>() ? "この室に入ります。" : "できません。" + c.at("why").get<std::string>() + "。");
      return json{{"status", "needs_input"}, {"needs", {"method"}}, {"room", roomId}, {"name", s.name}, {"drop", drop}, {"choices", choices}, {"text", text}}.dump();
    }
  }

  json result = {{"room", roomId}, {"name", s.name}, {"drop", drop}, {"top_z", s.top()},
                 {"area_m2", std::round(std::abs(area2(s.outline)) / 2 / 1e4) / 100}, {"notes", json::array()}};
  std::optional<Crawl> crawl;
  if (s.dig > 0) crawl = crawlOf(m.document());
  const int openBefore = m.history().groupDepth();
  m.history().beginGroup("Lower Floor");
  try {
    const auto check = [](const Status& st) {
      if (!st) throw std::runtime_error(st.message());
    };
    dropTrial(m, stepsOf(m.document(), roomId));
    dropTrial(m, slabsOf(m.document(), roomId));
    std::vector<ObjectId> notOurs;  // in the room at the FL though its floor is lower: a person's choice
    if (kept && kept->upper()) {    // lane upperfloor1: back up first
      notOurs = fixturesOn(m.document(), kept->outline, kept->floorZ);
      raiseFixtures(m, *kept, result);
    }
    check(m.setRoomFinish(roomId, finish));
    const auto opened = m.setEarthFloorOpenings(roomId, s.outline, s.floorZ);
    if (!opened) throw std::runtime_error(opened.error());
    result["floors_opened"] = *opened;
    bool framed = false;
    remakeLow(m, roomId, &s, upper, a.value("frame", true), a.value("foundation", true), preserve, result, framed);
    if (!framed) s.inset = 0;
    if (upper) {
      double top = 0, width = 0;
      if (framed && beamUnder(m.document(), (s.outline[0].X() + s.outline[1].X()) / 2, (s.outline[0].Y() + s.outline[1].Y()) / 2, s.floorZ, top, width)) s.inset = width / 2;
      auto down = fixturesOn(m.document(), s.outline, s.floorZ);
      down.erase(std::remove_if(down.begin(), down.end(), [&](const ObjectId& id) { return std::find(notOurs.begin(), notOurs.end(), id) != notOurs.end(); }), down.end());
      s.fixtures = moveFixtures(m, down, -drop);
      result["method"] = s.method;
      result["fixtures_moved"] = s.fixtures;
      if (!s.fixtures.empty()) result["notes"].push_back("室の中の器具 " + std::to_string(s.fixtures.size()) + " 点も、同じだけ下げました。");
    }
    if (!framed && s.dig > 0) throw std::runtime_error("基礎の底を掘り下げられません：この室の下に架構がありません。先に架構と基礎を作ります");
    check(m.setAttribute({roomId}, kLowShape, storedShape(s).dump()));
    layFloor(m, s, room, *opened, result);
  } catch (const std::exception& e) {
    m.history().abortTo(openBefore);
    return R::failure(e.what());
  }
  m.history().endGroup();
  if (crawl) tellCrawl(*crawl, m.document(), result);
  if (finish.ceilingHeight > 0) {
    // Lane lowerfix1: what is said of the ceiling is what the boards do now (they follow the one height, CeilingHeight.h).
    const double under = ceilingUndersideZ(s.floorZ, finish.floorOffset, finish.ceilingHeight);
    int boards = 0, apart = 0;
    for (const Object& o : m.document().objects()) {
      if (o.isContainer() || attribute(m.document(), o, "kind") != "ceiling" || attribute(m.document(), o, "room") != roomId || finish.slopedCeiling) continue;
      const Bnd_Box b = m.document().worldBounds(o);
      if (b.IsVoid()) continue;
      ++(std::abs(b.CornerMin().Z() - under) < 1.0 ? boards : apart);
    }
    if (keepCeiling)
      result["notes"].push_back("天井はそのままの高さなので、この室の天井高は " + mm(finish.ceilingHeight) + " mm になりました。");
    else
      result["notes"].push_back("天井高 " + mm(finish.ceilingHeight) + " mm のまま床を下げたので、天井も床と一緒に下がりました" + (boards ? "（天井の板も下げました）。" : "。"));
    if (apart)
      result["notes"].push_back("天井の板 " + std::to_string(apart) + " 枚は、手で直してあるか室の天井高と違う高さなので、動かしていません（要確認）。");
  }
  const json now = json::parse(loweredFloorsJson(m.document()));
  for (const auto& e : now.at("lowered_floors"))
    if (e.at("room") == roomId) {
      result["checks"] = e.at("checks"), result["problems"] = e.at("problems");
      if (e.contains("misfits")) result["misfits"] = e.at("misfits");
    }
  result["text"] = "室「" + s.name + "」の床を " + mm(drop) + " mm 下げました（" + flText(-drop) + "）。" + rowsText(result);
  return result.dump();
}

Result<std::string> restoreFloor(Modeler& m, const std::string& argsJson) {
  using R = Result<std::string>;
  const json a = json::parse(argsJson, nullptr, false);
  if (!a.is_object() || !a.contains("room") || !a.at("room").is_string()) return R::failure("床を戻す室（room: 室の id）を指定します");
  for (const auto& [key, value] : a.items())
    if (key != "room" && key != "on_modified") return R::failure("不明な項目: " + key);
  bool preserve = false;
  if (!readPreserve(a, preserve)) return R::failure(kPreserveWords);
  const ObjectId roomId = a.at("room").get<std::string>();
  const Object* marker = m.document().find(roomId);
  const auto kept = marker ? loweredFloorOf(m.document(), *marker) : std::nullopt;
  if (!kept) {  // lane lowerfix1: its room was taken away and the frame kept it
    const auto all = loweredFloorsGone(m.document());
    const auto gone = std::find_if(all.begin(), all.end(), [&](const LoweredFloorGone& g) { return g.shape.room == roomId; });
    if (gone != all.end()) return restoreGone(m, *gone, preserve);
    return R::failure("この室の床は下げてありません: " + roomId);
  }
  if (marker->locked) return R::failure("室「" + marker->name + "」はロックされています");
  RoomFinish finish = roomFinishOf(*marker);
  finish.floorOffset = kept->offsetBefore;
  if (finish.ceilingHeight - kept->ceilingAdded > 0) finish.ceilingHeight -= kept->ceilingAdded;
  json result = {{"room", roomId}, {"name", kept->name}, {"notes", json::array()}};
  const int openBefore = m.history().groupDepth();
  m.history().beginGroup("Restore Floor");
  try {
    const auto check = [](const Status& st) {
      if (!st) throw std::runtime_error(st.message());
    };
    dropTrial(m, stepsOf(m.document(), roomId));
    dropTrial(m, slabsOf(m.document(), roomId));
    if (kept->upper()) raiseFixtures(m, *kept, result);  // lane upperfloor1
    check(m.setRoomFinish(roomId, finish));
    check(m.setAttribute({roomId}, kLowShape, ""));
    const auto closed = m.setEarthFloorOpenings(roomId, {}, kept->floorZ);
    if (!closed) throw std::runtime_error(closed.error());
    result["floors_closed"] = *closed;
    bool unused = false;
    remakeLow(m, roomId, nullptr, kept->upper(), true, true, preserve, result, unused);
    tellPutBack(m.document(), roomId, result);  // lane lowerfix2
  } catch (const std::exception& e) {
    m.history().abortTo(openBefore);
    return R::failure(e.what());
  }
  m.history().endGroup();
  result["text"] = "室「" + kept->name + "」の床を元の高さに戻しました。" + rowsText(result);
  return result.dump();
}

std::string loweredFloorsJson(const Document& document) {
  json out = {{"lowered_floors", json::array()}, {"not_shaped", json::array()}};
  const std::vector<RoomInfo> rooms = Modeler::roomsIn(document);
  std::set<ObjectId> have;
  bool anyFrame = false;
  for (const Object& o : document.objects())
    if (const auto* g = std::get_if<GroupNode>(&o.recipe.base)) anyFrame |= !g->constructionFrame.empty();
  const auto shapes = loweredFloorsIn(document);
  std::vector<OpeningRow> openings;
  if (!shapes.empty()) openings = openingSchedule(document).rows;
  const std::vector<LeftByHand> left = leftByHand(document);  // lane lowerfix2
  for (const LoweredFloorShape& s : shapes) {
    have.insert(s.room);
    json problems = json::array(), checks = json::array();
    const auto add = [&](const char* item, const char* status, const std::string& text) {
      checks.push_back({{"item", item}, {"status", status}, {"text", text}});
    };
    const std::string again = "もう一度「床を下げる」（lower_floor）で作り直します。";
    const RoomInfo* room = findRoom(rooms, s.room);
    if (s.upper() && openedAll(document, s))  // lane lowerfix1
      problems.push_back("室の床が全部開口（吹抜け）になっているので、下げた床組はありません。「元の高さに戻す」（restore_floor）で、床の高さと天井高の入力も戻します。");
    if (!room || !room->closed) problems.push_back("室が壁や線で閉じていません（下げた床の範囲を確かめられません）。");
    else if (!sameOutline(s.outline, room->centre)) problems.push_back("室の形が、床を下げた時から変わっています。" + again);
    const Object* marker = document.find(s.room);
    const auto offset = marker ? roomFinishOf(*marker).floorOffset : std::nullopt;
    if (!offset || std::abs(*offset + s.drop) > 0.5) problems.push_back("室の「床の高さ」が、下げた床の形（" + flText(-s.drop) + "）と違います。" + again);
    const auto slabs = slabsOf(document, s.room);
    for (const ObjectId& id : slabs)
      if (std::abs(document.worldBounds(*document.find(id)).CornerMax().Z() - s.top()) > 1.0)
        problems.push_back("下げた床の板の高さが、室の床の高さと違います（階の高さが変わった）。" + again);
    std::vector<const LeftByHand*> byHand;  // lane lowerfix2 (one of the storey's own height within the room is told below)
    for (const LeftByHand& r : left)
      if (!r.put && r.room == s.room) byHand.push_back(&r);
    if (!byHand.empty()) problems.push_back(otherHeightWords(document, byHand));
    json misfits = json::array();
    if (s.upper()) {  // lane upperfloor1
      const UpperFraming u = upperFramingOf(document, s);
      if (u.ordinary > 0) problems.push_back("下げた床の所に、階の高さの床組が " + std::to_string(u.ordinary) + " 本残っています（未評価）。手で直して残した材なら、選んで消すか、下げた高さに合わせます。ほかは、" + again);
      const bool finishOnly = s.method == "layers" && u.own.empty();
      add("床組", !anyFrame ? "未評価" : "要確認",
          !anyFrame ? std::string("架構がまだありません。架構を作ってから、もう一度下げます。")
                    : loweredFloorWay(s.method) + "形（人の選び）。" +
                          (finishOnly ? std::string("床組は変えていません。") : "下げた梁 " + std::to_string(u.beams) + " 本・根太と受け材 " + std::to_string(u.joists) + " 本。") +
                          "断面・たわみ・受け金物は、この点検では確かめていません。" +
                          (s.method == "beams" ? "梁の端を 1 階の柱が受ける所は、周りの梁との仕口も決めます。" : ""));
      if (anyFrame && !finishOnly && u.own.empty() && !openedAll(document, s)) problems.push_back("架構に、下げた床の床組がありません。" + again);
      add("水平構面", "要確認",
          s.method == "layers" ? "この室だけ床の層が違います。隣の床とつながるか（合板の継ぎ方・釘）を確かめるまで、床の固さが足りるとは見ません（未評価）。"
                               : "床の合板が段差で切れます。平28国交告691号 二は、横架材と根太等の上端の高さをそろえて板材を打つ基準なので、段差をまたいで一枚の床とは"
                                 "見ません。床の固さが足りるかは未評価です（段差の所で力を受け渡す納まりを、構造計算などで決めます）。");
      for (const auto& w : upperFloorMisfits(document))
        if (std::find(w.ids.begin(), w.ids.end(), s.room) != w.ids.end()) misfits.push_back(w.text + "。" + w.todo + "。");
      if (!s.fixtures.empty()) add("器具", "要確認", "室の中の器具 " + std::to_string(s.fixtures.size()) + " 点を、床と同じだけ下げてあります。");
      int wired = 0;
      for (const Modeler::DeviceInfo& dev : Modeler::devicesIn(document))
        wired += dev.position.Z() > s.top() && dev.position.Z() < s.floorZ + 2600 && inside(s.outline, dev.position.X(), dev.position.Y());
      if (wired) add("コンセント・機器", "要確認", "この室の機器 " + std::to_string(wired) + " 点の取付け高さは、階の FL からのままです（下げた床からは " + mm(s.drop) + " mm 高くなります）。");
    }
    const Framing f = s.upper() ? Framing{} : framingOf(document, s);
    if (f.ordinary > 0)
      problems.push_back("下げた床の所に、階の高さの床組が " + std::to_string(f.ordinary) + " 本残っています（下げた床の床組は未評価）。" +
                         (f.own > 0 ? "作り直しても残る時は、架構の外で入れた大引・根太なので、選んで消すか切ります。" : again));
    if (f.own > 0) {
      auto low = concreteUnder(document, s.outline, s.floorZ);
      if (low)
        for (const DeepFoundation& deep : deepFoundations(document))
          if (deep.room == s.room) *low -= deep.depth;
      add("床組", "要確認", "大引 " + std::to_string(f.girders) + " 本・床束 " + std::to_string(f.posts) + " か所。土台・立上りには掛けず、床束だけで受けます。");
      add("水平構面", "未評価", "階の床の合板が段差で切れます。床の固さ（床倍率）としては見ていません。隅の火打土台は、床の上に出るので入れていません。");
      if (low)
        add("床束の高さ", "要確認", "大引の下から下のコンクリートまで " + mm(f.girderLow - *low) + " mm。使う床束の製品の調整範囲と照らします（土台・柱・床束の支えの点検）。");
      else add("床束の高さ", "未評価", "下のコンクリート（耐圧盤・防湿コンクリート）がモデルにありません。基礎に入れてから、もう一度下げます。");
    } else if (!s.upper()) {
      add("床組", "未評価", anyFrame ? "架構に、下げた床の床組がありません。" : "架構がまだありません。架構を作ってから、もう一度下げます。");
    }
    // Lane refbuild6: the foundation under it.
    std::size_t dug = 0;
    for (const DeepFoundation& deep : deepFoundations(document)) {
      if (deep.room != s.room) continue;
      ++dug;
      if (std::abs(deep.depth - s.dig) > 0.5) problems.push_back("基礎の底の掘り下げ（" + mm(deep.depth) + " mm）が、床を下げた時の値（" + mm(s.dig) + " mm）と違います。" + again);
      if (!sameOutline(s.outline, deep.outline)) problems.push_back("基礎の底を掘り下げた範囲が、下げた床の範囲と違います。" + again);
      add("基礎の底", "要確認", "ふだんの底盤より " + mm(deep.depth) + " mm 掘り下げています。" + deepQuantityWords(document, deep) + "。境の斜めの打ち増しの幅 " + mm(deep.slope) + " mm は作図用の寸法です。");
      add("基礎の段差", "未評価", "段差の壁が受ける土の圧力、配筋・定着・打ち継ぎ、止水は確かめていません。下げた床の下へ入る口（段差の壁の人通口・床下点検口）も、入り方を決めます。");
    }
    if (s.dig > 0 && dug == 0) problems.push_back("基礎の底の掘り下げが、今の基礎に入っていません。" + again);
    // 令第23条: the riser of a dwelling's stair. Whether one step in a room is a 階段 is not in the text: told, not judged.
    add("段差", "要確認",
        "段差 " + mm(s.drop) + " mm" +
            (s.drop > 230 ? "。住宅の階段の蹴上げの上限 23 cm（令第23条第1項ただし書き）より高いので、間に踏み段を入れるか確かめます。"
                          : "（住宅の階段の蹴上げの上限 23 cm 以下。令第23条第1項ただし書き）。") +
            "室の中の 1 段の段差が階段に当たるかは条文に書かれていないので、判定していません。");
    int doors = 0;
    for (const OpeningRow& o : openings)
      if (o.kind == "door" && std::abs(o.bottom - s.floorZ) < 60 &&
          (inside(s.outline, o.center.X(), o.center.Y()) || toOutline(s.outline, o.center.X(), o.center.Y()) < 200))
        ++doors;
    if (doors)
      add("戸の所の段差", "要確認", "この室に面する戸 " + std::to_string(doors) + " か所は階の FL の高さのままで、下げた床との間に " + mm(s.drop) + " mm の段差があります。");
    out["lowered_floors"].push_back({{"room", s.room}, {"name", s.name}, {"drop", s.drop}, {"dig", s.dig}, {"top_z", s.top()}, {"outline", points(s.outline)},
                                     {"area_m2", std::round(std::abs(area2(s.outline)) / 2 / 1e4) / 100},
                                     {"floor", slabs.empty() ? json() : json(slabs.front())}, {"girders", f.girders}, {"posts", f.posts},
                                     {"steps", stepsOf(document, s.room).size()}, {"checks", checks}, {"problems", problems}});
    if (s.upper()) out["lowered_floors"].back()["method"] = s.method, out["lowered_floors"].back()["misfits"] = misfits;
  }
  // Lane lowerfix1: a floor still let down in a frame with its room gone: told with the way back.
  for (const LoweredFloorGone& g : loweredFloorsGone(document)) {
    if (!have.insert(g.shape.room).second) continue;
    json row = {{"room", g.shape.room}, {"name", g.shape.name}, {"room_gone", true}, {"frame", g.frame}, {"drop", g.shape.drop}, {"dig", g.shape.dig},
                {"top_z", g.shape.top()}, {"outline", points(g.shape.outline)}, {"area_m2", std::round(g.areaM2 * 100) / 100}, {"floor", json()},
                {"girders", 0}, {"posts", 0}, {"steps", 0}, {"checks", json::array()},
                {"problems", json::array({"室が消えていますが、架構の床組は " + mm(g.shape.drop) + " mm 下げたままです（床の板は階の高さに戻っています）。「床を下げる」の窓で、室の一覧からこの室を選んで「元の高さに戻す」を押すか、"
                              "restore_floor（room: " + g.shape.room + "）で戻します。"})}};
    if (g.shape.upper()) row["method"] = g.shape.method, row["misfits"] = json::array();
    out["lowered_floors"].push_back(row);
  }
  // Lane lowerfix2: what is left of a floor put back, and the members of the storey's own height that lie elsewhere.
  {
    std::map<ObjectId, std::vector<const LeftByHand*>> put;
    std::vector<const LeftByHand*> others;
    for (const LeftByHand& r : left) {
      if (r.put) {
        put[r.room].push_back(&r);
        continue;
      }
      if (!r.room.empty()) continue;
      const Bnd_Box b = document.worldBounds(*r.part);
      const gp_Pnt lo = b.CornerMin(), hi = b.CornerMax();
      if (std::none_of(shapes.begin(), shapes.end(), [&](const LoweredFloorShape& s) {
            return hi.Z() > s.top() - 500 && hi.Z() < s.floorZ + 500 && (inside(s.outline, (lo.X() + hi.X()) / 2, (lo.Y() + hi.Y()) / 2) || runsThrough(document, *r.part, s.outline));
          }))
        others.push_back(&r);
    }
    const auto row = [&](const ObjectId& room, const std::vector<const LeftByHand*>& list, const std::string& text) {
      const Object* marker = room.empty() ? nullptr : document.find(room);
      json ids = json::array();
      for (const LeftByHand* r : list) ids.push_back(r->part->id);
      const std::string name = marker ? marker->name : std::string();
      out["not_shaped"].push_back({{"room", room}, {"name", name}, {"by_hand", ids}, {"text", (name.empty() ? std::string() : "室「" + name + "」：") + text}});
    };
    for (const auto& [room, list] : put) row(room, list, putBackWords(document, list));
    if (!others.empty()) row({}, others, otherHeightWords(document, others));
  }
  // Lane refbuild6: a place still dug down with no floor let down over it (its room deleted).
  for (const DeepFoundation& deep : deepFoundations(document))
    if (!deep.room.empty() && !have.count(deep.room))
      out["not_shaped"].push_back({{"room", deep.room}, {"name", deep.roomName},
                                   {"text", "基礎に、上の床が下がっていない掘り下げ（" + mm(deep.depth) + " mm）が残っています。generate_foundation の deep_zones を null にして作り直すと消えます。"}});
  // A floor height given to a room with no shape made for it: the model has the ordinary floor there.
  const double lowest = lowestFloor(rooms);
  for (const RoomInfo& r : rooms) {
    const Object* marker = document.find(r.id);
    if (!marker || have.count(r.id) || earthFloorOf(document, *marker)) continue;
    const auto offset = roomFinishOf(*marker).floorOffset;
    if (!offset || std::abs(*offset) < 1) continue;
    const bool upper = r.at.Z() > lowest + 1.0;
    if (!upper && *offset < 0) continue;  // EarthFloor.cpp tells it (土間にするか、床を下げるか)
    out["not_shaped"].push_back({{"room", r.id}, {"name", r.name},
                                 {"text", "室「" + r.name + "」の床の高さは " + flText(*offset) + " ですが、" +
                                              (upper && *offset < 0 ? std::string("床と床組は階の高さのままです（未評価）。「床を下げる」（lower_floor）で下げ方を選ぶと、形も下がります。")
                                                                    : std::string("床を上げる形はまだ作れないので、床と床組は階の高さのままです（未評価）。"))}});
  }
  // Lane digdetail1: the bars and the earth of the places dug down, per foundation.
  std::set<ObjectId> plans;
  for (const DeepFoundation& deep : deepFoundations(document))
    if (plans.insert(deep.plan).second) out["deep_work"].push_back(deepWorkJson(document, deep.plan));
  const std::size_t n = out["lowered_floors"].size();
  out["text"] = n ? "床を下げた室 " + std::to_string(n) + "。" : std::string("床を下げた室はありません。");
  return out.dump();
}

std::vector<UpperFloorMisfit> upperFloorMisfits(const Document& document) {
  std::vector<UpperFloorMisfit> out;
  std::vector<LoweredFloorShape> shapes = loweredFloorsIn(document);
  shapes.erase(std::remove_if(shapes.begin(), shapes.end(), [](const LoweredFloorShape& s) { return !s.upper(); }), shapes.end());
  if (shapes.empty()) return out;
  const auto rooms = Modeler::roomsIn(document);
  const auto middle = [](const std::vector<gp_Pnt>& p, double z) {
    gp_XYZ sum(0, 0, 0);
    for (const gp_Pnt& q : p) sum += q.XYZ();
    sum /= static_cast<double>(p.size());
    return gp_Pnt(sum.X(), sum.Y(), z);
  };
  for (const LoweredFloorShape& s : shapes) {
    const std::string head = "下げた床「" + s.name + "」";
    const UpperFraming u = upperFramingOf(document, s);
    const gp_Pnt at = middle(s.outline, s.floorZ);
    const RoomInfo* own = findRoom(rooms, s.room);
    // The rooms below: their ceilings against the lowest member over each.
    for (const RoomInfo& r : rooms) {
      if (r.at.Z() > s.floorZ - 1500 || !r.closed || r.centre.size() < 3) continue;
      double low = 1e300;
      for (const Object* o : u.own)
        if (runsThrough(document, *o, r.centre)) low = std::min(low, document.worldBounds(*o).CornerMin().Z());
      if (low > 1e299) continue;
      const Object* marker = document.find(r.id);
      const RoomFinish finish = marker ? roomFinishOf(*marker) : RoomFinish{};
      const double floor = r.at.Z() + finish.floorOffset.value_or(0.0);
      const double room = std::floor(low - floor + 1e-6);
      double top = finish.ceilingHeight > 0 && !finish.noCeiling ? floor + finish.ceilingHeight : -1e300;
      std::vector<ObjectId> ids{s.room, r.id};
      for (const Object& o : document.objects()) {
        if (o.isContainer() || attribute(document, o, "kind") != "ceiling") continue;
        const Bnd_Box b = document.worldBounds(o);
        if (b.IsVoid() || b.CornerMax().Z() < floor || b.CornerMax().Z() > s.floorZ || !runsThrough(document, o, s.outline) || !runsThrough(document, o, r.centre)) continue;
        if (b.CornerMax().Z() > low + 0.5) ids.push_back(o.id), top = std::max(top, b.CornerMax().Z());
      }
      if (top < low + 0.5) continue;
      out.push_back({"lowered_floor_ceiling", head + "の一番低い材の下端が、下の「" + r.name + "」の天井（床から " + mm(top - floor) + " mm）より " + mm(top - low) + " mm 低い",
                     "「" + r.name + "」の天井高を " + mm(room) + " mm より低くするか（下地と仕上げの厚さも引く）、2 階の下げる寸法を小さくします", ids, gp_Pnt(r.at.X(), r.at.Y(), s.floorZ)});
    }
    // Lane lowerfix1: what stands under a lowered beam's end (its top at the beam's underside, or passing by it), and the posts
    // whose heads the beam still lies in (kept by hand, or holding up a beam that is all over the lowered one).
    std::vector<ObjectId> bitten{s.room};
    double deepest = 0;
    const auto standsUnder = [&](const gp_Pnt& p, double underside) {
      for (const Object& e : document.objects()) {
        if (e.isContainer()) continue;
        const std::string kind = attribute(document, e, "kind");
        const bool post = kind == "column" || kind == "through_column";
        if (!post && !((kind == "floor_beam" || kind == "rim_beam") && attribute(document, e, kLowRoom).empty())) continue;
        const Bnd_Box g = document.worldBounds(e);
        if (g.IsVoid()) continue;
        const gp_Pnt a = g.CornerMin(), c = g.CornerMax();
        if (p.X() < a.X() - 2 || p.X() > c.X() + 2 || p.Y() < a.Y() - 2 || p.Y() > c.Y() + 2) continue;
        if (std::abs(c.Z() - underside) < 1.5 || (kind == "through_column" && a.Z() < underside && c.Z() > underside)) return true;
      }
      return false;
    };
    for (const Object& e : document.objects()) {
      if (e.isContainer() || attribute(document, e, "kind") != "column") continue;
      const Bnd_Box g = document.worldBounds(e);
      if (g.IsVoid() || g.CornerMin().Z() > s.floorZ - 1500 || g.CornerMax().Z() < u.lowest + 1 || g.CornerMax().Z() > s.floorZ) continue;
      double in = 0;
      for (const Object* o : u.own) {
        if (attribute(document, *o, "kind") != "floor_beam") continue;
        const Bnd_Box b = document.worldBounds(*o);
        const gp_Pnt lo = b.CornerMin(), hi = b.CornerMax(), a = g.CornerMin(), c = g.CornerMax();
        if (std::min(hi.X(), c.X()) - std::max(lo.X(), a.X()) < 1 || std::min(hi.Y(), c.Y()) - std::max(lo.Y(), a.Y()) < 1) continue;
        in = std::max(in, std::min(hi.Z(), c.Z()) - lo.Z());
      }
      if (in > 1) bitten.push_back(e.id), deepest = std::max(deepest, in);
    }
    if (bitten.size() > 1)
      out.push_back({"lowered_floor_column", "1 階の柱 " + std::to_string(bitten.size() - 1) + " 本の頭が、" + head + "の梁に当たる（最大 " + mm(deepest) + " mm）",
                     "下げる寸法を小さくして周りの梁と横に並ぶ高さにするか、その柱を梁の無い所へ移します（周りの梁を受けている柱なので、短くするだけでは周りの梁の支えが無くなります）", bitten, at});
    // The beams round it that are not deep enough to carry the lowered ones.
    std::map<std::string, std::pair<const Object*, double>> shallow;  // the beam, the depth it would need
    for (const Object* o : u.own) {
      if (attribute(document, *o, "kind") != "floor_beam") continue;
      const Bnd_Box b = document.worldBounds(*o);
      const gp_Pnt lo = b.CornerMin(), hi = b.CornerMax();
      const bool alongX = hi.X() - lo.X() >= hi.Y() - lo.Y();
      for (const bool end : {false, true}) {
        const gp_Pnt p = alongX ? gp_Pnt(end ? hi.X() : lo.X(), (lo.Y() + hi.Y()) / 2, 0) : gp_Pnt((lo.X() + hi.X()) / 2, end ? hi.Y() : lo.Y(), 0);
        if (standsUnder(p, lo.Z())) continue;
        for (const Object& e : document.objects()) {
          if (e.isContainer() || e.attributes.count(kLowRoom)) continue;
          const std::string kind = attribute(document, e, "kind");
          if (kind != "floor_beam" && kind != "rim_beam") continue;
          const Bnd_Box g = document.worldBounds(e);
          if (g.IsVoid()) continue;
          const gp_Pnt a = g.CornerMin(), c = g.CornerMax();
          if ((c.X() - a.X() >= c.Y() - a.Y()) == alongX || std::abs(c.Z() - s.floorZ) > 200) continue;
          if (p.X() < a.X() - 2 || p.X() > c.X() + 2 || p.Y() < a.Y() - 2 || p.Y() > c.Y() + 2 || a.Z() <= lo.Z() + 0.5) continue;
          auto& mine = shallow.emplace(e.id, std::make_pair(&e, 0.0)).first->second;
          mine.second = std::max(mine.second, c.Z() - lo.Z());
        }
      }
    }
    if (!shallow.empty()) {
      double need = 0, have = 1e300;
      std::vector<ObjectId> ids{s.room};
      for (const auto& [id, e] : shallow) {
        ids.push_back(id);
        const Bnd_Box g = document.worldBounds(*e.first);
        need = std::max(need, e.second), have = std::min(have, g.CornerMax().Z() - g.CornerMin().Z());
      }
      out.push_back({"lowered_floor_beam", head + "の梁が、受ける周りの梁 " + std::to_string(shallow.size()) + " 本の下端より下に出る（受ける梁の成は小さい物で " + mm(have) + " mm）",
                     "受ける梁の成を " + mm(std::ceil(need - 0.01)) + " mm 以上にする（架構の部材の断面）か、下げる寸法を小さくするか、梁の端の下に柱を立てます。断面は構造の計算で決めます", ids, at});
    }
    // The braces of the storey below whose heads the lowered beams' ends run into.
    std::vector<ObjectId> braces{s.room};
    for (const Object& o : document.objects()) {
      if (s.method == "layers" || o.isContainer() || attribute(document, o, "kind") != "brace") continue;
      const Bnd_Box b = document.worldBounds(o);
      if (b.IsVoid() || b.CornerMin().Z() > s.floorZ - 1500 || b.CornerMax().Z() < u.lowest + 1) continue;
      for (const Object* low : u.own) {
        const Bnd_Box l = document.worldBounds(*low);
        if (attribute(document, *low, "kind") == "floor_sheathing" || l.IsVoid() || b.IsOut(l)) continue;
        double volume = 0;
        try {
          KeptArguments<BRepAlgoAPI_Common> shared(document.worldShape(o), document.worldShape(*low));
          GProp_GProps props;
          if (shared.IsDone() && !shared.Shape().IsNull()) BRepGProp::VolumeProperties(shared.Shape(), props);
          volume = std::abs(props.Mass());
        } catch (...) {
          volume = 0;  // (not read: check_frame's COM-01 says so of the pair)
        }
        if (volume < 1000) continue;
        braces.push_back(o.id);
        break;
      }
    }
    if (braces.size() > 1)
      out.push_back({"lowered_floor_brace", head + "の梁の端が、1 階の筋かい " + std::to_string(braces.size() - 1) + " 本の頭に当たる",
                     "下げる寸法を小さくするか、その筋かいを別の壁へ移します（移した後の壁量・N 値も確かめます）", braces, at});
    // The walls of the storey below that would come up through it.
    std::vector<ObjectId> walls{s.room};
    std::string names;
    for (const Object& o : document.objects()) {
      if (s.method == "layers" || o.isContainer() || attribute(document, o, "kind") != "wall") continue;
      const Bnd_Box b = document.worldBounds(o);
      if (b.IsVoid() || b.CornerMin().Z() > s.floorZ - 1500 || b.CornerMax().Z() < s.top() + 1 || b.CornerMax().Z() > s.floorZ + 500 || !runsThrough(document, o, s.outline)) continue;
      walls.push_back(o.id);
      if (walls.size() <= 5) names += (names.empty() ? "「" : "・「") + o.name + "」";
    }
    if (walls.size() > 1)
      out.push_back({"lowered_floor_wall", "1 階の壁" + names + (walls.size() > 5 ? "ほか" : "") + "の上端が、" + head + "より上に出る",
                     "その壁の高さを " + mm(s.drop) + " mm 低くします（室の外へ続く壁は、室の外周の所で分けてから低くします）", walls, at});
    // Lane lowerfix1: "hung" takes the storey's beams out of the room: the studs under them have only joists over them.
    if (s.method == "hung") {
      std::vector<ObjectId> studs{s.room};
      for (const Object& o : document.objects()) {
        if (o.isContainer() || attribute(document, o, "kind") != "stud") continue;
        const Bnd_Box b = document.worldBounds(o);
        if (b.IsVoid() || b.CornerMin().Z() > s.floorZ - 1500 || b.CornerMax().Z() < s.floorZ - 1000 || b.CornerMax().Z() > s.floorZ) continue;
        const double x = (b.CornerMin().X() + b.CornerMax().X()) / 2, y = (b.CornerMin().Y() + b.CornerMax().Y()) / 2;
        if (!inside(s.outline, x, y) || toOutline(s.outline, x, y) <= 60) continue;
        const bool held = std::any_of(document.objects().begin(), document.objects().end(), [&](const Object& e) {
          const std::string kind = e.isContainer() ? std::string() : attribute(document, e, "kind");
          if (kind != "floor_beam" && kind != "rim_beam") return false;
          const Bnd_Box g = document.worldBounds(e);
          return !g.IsVoid() && x > g.CornerMin().X() - 1 && x < g.CornerMax().X() + 1 && y > g.CornerMin().Y() - 1 && y < g.CornerMax().Y() + 1 &&
                 std::abs(g.CornerMin().Z() - b.CornerMax().Z()) < 1.5;
        });
        if (!held) studs.push_back(o.id);
      }
      if (studs.size() > 1)
        out.push_back({"lowered_floor_wall", "1 階の間柱 " + std::to_string(studs.size() - 1) + " 本の頭の上に梁が無い（" + head + "は梁の間に落とし込む形）",
                       "その壁の上に頭つなぎ（横架材）を入れて間柱の頭を留めるか、下げ方を「梁を下げる」に替えます。その壁を耐力壁に数えている時は、上に横架材が要ります", studs, at});
    }
    // A stair that comes up to it with no wall between.
    for (const auto& h : Modeler::stairFloorHoles(document, s.floorZ)) {
      const double x0 = h.x0 - 150, y0 = h.y0 - 150, x1 = h.x1 + 150, y1 = h.y1 + 150;
      bool meets = false;
      for (int i = 0; i <= 12 && !meets; ++i)
        for (int j = 0; j <= 12 && !meets; ++j) meets = inside(s.outline, x0 + (x1 - x0) * i / 12, y0 + (y1 - y0) * j / 12);
      const auto holds = [&](const RoomInfo& r) { return r.closed && std::abs(r.at.Z() - s.floorZ) < 1 && inside(r.centre, (h.x0 + h.x1) / 2, (h.y0 + h.y1) / 2); };
      const bool open = own && (holds(*own) || std::any_of(own->openTo.begin(), own->openTo.end(), [&](const RoomInfo::OpenTo& o) {
                                  const RoomInfo* r = findRoom(rooms, o.id);
                                  return r && holds(*r);
                                }));
      if (meets && open)
        out.push_back({"lowered_floor_stair", "階段「" + h.name + "」は階の FL まで上がり、" + head + "の横に着く（段差 " + mm(s.drop) + " mm）",
                       "階段の着く所を FL のまま残して線で分けるか、階段の高さ・段数を決め直します", {s.room, h.stair}, at});
    }
    // Pipes and ducts drawn through the depth the floor now takes.
    std::vector<ObjectId> runs{s.room};
    for (const PipeRun& r : pipeRunsIn(document)) {
      bool hit = false;
      for (std::size_t i = 0; i + 1 < r.points.size() && !hit; ++i)
        for (int k = 0; k <= 20 && !hit; ++k) {
          const gp_Pnt p(r.points[i].XYZ() * (1 - k / 20.0) + r.points[i + 1].XYZ() * (k / 20.0));
          hit = inside(s.outline, p.X(), p.Y()) && p.Z() < s.floorZ + 1 && p.Z() > (u.lowest < 1e299 ? u.lowest : s.top()) - 1;
        }
      if (hit) runs.push_back(r.id);
    }
    if (runs.size() > 1)
      out.push_back({"lowered_floor_pipe", "配管・ダクトの経路 " + std::to_string(runs.size() - 1) + " 本が、" + head + "の床組の高さを通る",
                     "経路を引き直すか、梁をよける高さに変えます（器具は床と一緒に下がりますが、経路は動きません）", runs, at});
  }
  return out;
}

std::vector<std::string> loweredFloorIssues(const Document& document) {
  std::vector<std::string> out;
  const json now = json::parse(loweredFloorsJson(document));
  for (const auto& e : now.at("lowered_floors")) {
    const std::string head = "下げた床「" + e.value("name", std::string()) + "」：";
    for (const auto& p : e.at("problems")) out.push_back(head + p.get<std::string>());
    for (const auto& c : e.at("checks"))
      if (c.at("status") == "未評価" || (e.contains("method") && c.at("item") == "水平構面")) out.push_back(head + c.at("item").get<std::string>() + "は" + c.at("status").get<std::string>() + "。" + c.at("text").get<std::string>());
  }
  for (const auto& e : now.at("not_shaped")) out.push_back(e.at("text").get<std::string>());
  return out;
}

}  // namespace sbr::doc
