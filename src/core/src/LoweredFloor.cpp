// Lane refbuild3 (docs/lanes/refbuild3.md): a room's timber floor under its storey's. See sbr/doc/LoweredFloor.h.
#include "sbr/doc/LoweredFloor.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <stdexcept>

#include <Bnd_Box.hxx>
#include <nlohmann/json.hpp>

#include "EarthFloorParts.h"
#include "sbr/ConstructionFoundation.h"
#include "sbr/doc/EarthFloor.h"
#include "sbr/doc/FoundationStepPassage.h"
#include "sbr/doc/FoundationDeep.h"
#include "sbr/doc/FoundationDeepWork.h"  // docs/lanes/digdetail1.md
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/FoundationRebar.h"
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
// The outline `d` further in on every side; empty when nothing sensible is left.
std::vector<gp_Pnt> inward(const std::vector<gp_Pnt>& outline, double d) {
  if (d < 1e-6) return outline;
  const auto sides = sidesOf(outline);
  std::vector<gp_Pnt> out;
  for (std::size_t i = 0; i < sides.size(); ++i) {
    const Side &p = sides[(i + sides.size() - 1) % sides.size()], &q = sides[i];
    const double cross = p.ux * q.uy - p.uy * q.ux;
    if (std::abs(cross) < 1e-3) return {};
    const gp_Pnt a = p.at(0, d), b = q.at(0, d);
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
void remakeLow(Modeler& m, const ObjectId& room, LoweredFloorShape* shape, bool frames, bool foundations, json& result, bool& made) {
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
      for (const auto& e : list) {
        const json in = foundationInputs(m.document(), e.value("foundation", std::string()));
        stem = std::max({stem, in.value("stem_width", 150.0), in.value("inner_stem_width", 0.0)});
      }
      shape->inset = (stem > 0 ? stem : 150.0) / 2;
      const auto support = concreteUnder(m.document(), shape->outline, shape->floorZ);
      for (const auto& r : rects) {
        json e = {{"x", {r[0], r[1]}}, {"y", {r[2], r[3]}}, {"room", room}, {"drop", shape->drop}, {"inset", shape->inset}};
        if (support) e["support_z"] = std::round((*support - shape->dig) * 1000) / 1000;
        next.push_back(e);
      }
    }
    if (shape && !why.empty()) {
      row["status"] = "off_grid";
      row["text"] = "室「" + shape->name + "」の外周が架構「" + f.name + "」の通り芯に乗っていないので、床組は下げていません（未評価）。"
                    "室を分ける線を通り芯に合わせるか、そこに補助の通り芯を足して架構を作り直してから、もう一度下げます。";
    }
    const bool same = next == now;
    if (!same) {
      const auto done = m.generateFrame(json{{"replace", f.frame}, {"inputs", {{"low_floors", next}}}}.dump());
      if (!done) throw std::runtime_error("架構「" + f.name + "」を作り直せません: " + done.error());
    }
    if (shape && why.empty()) made = true;
    if (!row.contains("status")) {
      row["status"] = same ? "unchanged" : "remade";
      row["text"] = same    ? "架構「" + f.name + "」の下げた床は前と同じです（作り直していません）。"
                    : shape ? "架構「" + f.name + "」を作り直しました：室の周りに土台を入れ、中に下げた大引・床束・厚物合板を入れました。"
                            : "架構「" + f.name + "」を作り直しました：床組を元の高さに戻しました。";
    }
    result["frames"].push_back(row);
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

// The lowered floor itself, the step's nosing and the upright boards round the drop.
void layFloor(Modeler& m, const LoweredFloorShape& s, const RoomInfo& room, const std::vector<ObjectId>& opened, json& result) {
  const auto check = [](const Status& st) {
    if (!st) throw std::runtime_error(st.message());
  };
  const std::vector<gp_Pnt> outline = tidy(s.outline), edge = inward(outline, s.inset);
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
  if (!s.step) return;
  const auto sides = sidesOf(outline);
  const auto runs = openRuns(m.document(), room, sides);
  const double all = s.inset + kBoard;
  std::map<std::size_t, double> nosing;  // each run's depth
  bool unfitted = false;
  for (std::size_t k = 0; k < runs.size(); ++k) {
    const Side& side = sides[runs[k].side];
    const double middle = (runs[k].from + runs[k].to) / 2;
    double sillTop = 0, sillWidth = 0;
    const gp_Pnt mid = side.at(middle, 0);
    const bool sill = sillUnder(m.document(), mid.X(), mid.Y(), s.floorZ, sillTop, sillWidth);
    Modeler::MemberSpec spec;
    spec.section.width = std::max(all, 30.0);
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
      gp_Pnt p = side.at(a, s.inset + kBoard / 2), q = side.at(b, s.inset + kBoard / 2);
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

Result<std::string> lowerFloor(Modeler& m, const std::string& argsJson) {
  using R = Result<std::string>;
  const json a = json::parse(argsJson, nullptr, false);
  if (!a.is_object() || !a.contains("room") || !a.at("room").is_string()) return R::failure("床を下げる室（room: 室の id）を指定します");
  for (const auto& [key, value] : a.items()) {
    static const std::set<std::string> flags = {"keep_ceiling", "step", "frame", "foundation"};
    if (key != "room" && key != "drop" && key != "dig" && !flags.count(key)) return R::failure("不明な項目: " + key);
    if (flags.count(key) && !value.is_boolean()) return R::failure(key + " は true / false です");
  }
  const ObjectId roomId = a.at("room").get<std::string>();
  const Object* marker = m.document().find(roomId);
  if (!marker || !isRoom(*marker)) return R::failure("室ツールで作った室を指定します: " + roomId);
  if (marker->locked) return R::failure("室「" + marker->name + "」はロックされています");
  const std::vector<RoomInfo> rooms = m.rooms();
  const RoomInfo* found = findRoom(rooms, roomId);
  if (!found || !found->closed || found->centre.size() < 3)
    return R::failure("室「" + (found ? found->name : roomId) + "」が壁で閉じていません。壁か、室を分ける線で囲んでから床を下げます");
  const RoomInfo room = *found;
  if (room.at.Z() > lowestFloor(rooms) + 1.0)
    return R::failure("床を下げられるのは一番下の階の室だけです。室「" + room.name + "」は上の階で、下の階の天井と梁に当たるため、まだ作れません");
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
  const bool keepCeiling = a.value("keep_ceiling", kept ? kept->ceilingAdded > 0 : true);
  const double plain = finish.ceilingHeight - (kept ? kept->ceilingAdded : 0.0);
  if (finish.ceilingHeight > 0 && plain > 0) {
    s.ceilingAdded = keepCeiling ? drop : 0;
    finish.ceilingHeight = plain + s.ceilingAdded;
  }
  finish.floorOffset = -drop;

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
    check(m.setRoomFinish(roomId, finish));
    const auto opened = m.setEarthFloorOpenings(roomId, s.outline, s.floorZ);
    if (!opened) throw std::runtime_error(opened.error());
    result["floors_opened"] = *opened;
    bool framed = false;
    remakeLow(m, roomId, &s, a.value("frame", true), a.value("foundation", true), result, framed);
    if (!framed) s.inset = 0;
    if (!framed && s.dig > 0) throw std::runtime_error("基礎の底を掘り下げられません：この室の下に架構がありません。先に架構と基礎を作ります");
    check(m.setAttribute({roomId}, kLowShape, storedShape(s).dump()));
    layFloor(m, s, room, *opened, result);
  } catch (const std::exception& e) {
    m.history().abortTo(openBefore);
    return R::failure(e.what());
  }
  m.history().endGroup();
  if (crawl) tellCrawl(*crawl, m.document(), result);
  if (s.ceilingAdded > 0)
    result["notes"].push_back("天井はそのままの高さなので、この室の天井高は " + mm(finish.ceilingHeight) + " mm になりました。");
  else if (finish.ceilingHeight > 0)
    result["notes"].push_back("天井高 " + mm(finish.ceilingHeight) + " mm のまま床を下げました（天井も同じだけ下がる扱い。天井の板は動かしていません）。");
  const json now = json::parse(loweredFloorsJson(m.document()));
  for (const auto& e : now.at("lowered_floors"))
    if (e.at("room") == roomId) result["checks"] = e.at("checks"), result["problems"] = e.at("problems");
  result["text"] = "室「" + s.name + "」の床を " + mm(drop) + " mm 下げました（" + flText(-drop) + "）。" + rowsText(result);
  return result.dump();
}

Result<std::string> restoreFloor(Modeler& m, const std::string& argsJson) {
  using R = Result<std::string>;
  const json a = json::parse(argsJson, nullptr, false);
  if (!a.is_object() || !a.contains("room") || !a.at("room").is_string() || a.size() != 1) return R::failure("床を戻す室（room: 室の id）を指定します");
  const ObjectId roomId = a.at("room").get<std::string>();
  const Object* marker = m.document().find(roomId);
  const auto kept = marker ? loweredFloorOf(m.document(), *marker) : std::nullopt;
  if (!kept) return R::failure("この室の床は下げてありません: " + roomId);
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
    check(m.setRoomFinish(roomId, finish));
    check(m.setAttribute({roomId}, kLowShape, ""));
    const auto closed = m.setEarthFloorOpenings(roomId, {}, kept->floorZ);
    if (!closed) throw std::runtime_error(closed.error());
    result["floors_closed"] = *closed;
    bool unused = false;
    remakeLow(m, roomId, nullptr, true, true, result, unused);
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
  for (const LoweredFloorShape& s : shapes) {
    have.insert(s.room);
    json problems = json::array(), checks = json::array();
    const auto add = [&](const char* item, const char* status, const std::string& text) {
      checks.push_back({{"item", item}, {"status", status}, {"text", text}});
    };
    const std::string again = "もう一度「床を下げる」（lower_floor）で作り直します。";
    const RoomInfo* room = findRoom(rooms, s.room);
    if (!room || !room->closed) problems.push_back("室が壁や線で閉じていません（下げた床の範囲を確かめられません）。");
    else if (!sameOutline(s.outline, room->centre)) problems.push_back("室の形が、床を下げた時から変わっています。" + again);
    const Object* marker = document.find(s.room);
    const auto offset = marker ? roomFinishOf(*marker).floorOffset : std::nullopt;
    if (!offset || std::abs(*offset + s.drop) > 0.5) problems.push_back("室の「床の高さ」が、下げた床の形（" + flText(-s.drop) + "）と違います。" + again);
    const auto slabs = slabsOf(document, s.room);
    for (const ObjectId& id : slabs)
      if (std::abs(document.worldBounds(*document.find(id)).CornerMax().Z() - s.top()) > 1.0)
        problems.push_back("下げた床の板の高さが、室の床の高さと違います（階の高さが変わった）。" + again);
    const Framing f = framingOf(document, s);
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
    } else {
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
                                              (upper ? "上の階の床の高さを変える形" : "床を上げる形") +
                                              "はまだ作れないので、床と床組は階の高さのままです（未評価）。"}});
  }
  // Lane digdetail1: the bars and the earth of the places dug down, per foundation.
  std::set<ObjectId> plans;
  for (const DeepFoundation& deep : deepFoundations(document))
    if (plans.insert(deep.plan).second) out["deep_work"].push_back(deepWorkJson(document, deep.plan));
  const std::size_t n = out["lowered_floors"].size();
  out["text"] = n ? "床を下げた室 " + std::to_string(n) + "。" : std::string("床を下げた室はありません。");
  return out.dump();
}

std::vector<std::string> loweredFloorIssues(const Document& document) {
  std::vector<std::string> out;
  const json now = json::parse(loweredFloorsJson(document));
  for (const auto& e : now.at("lowered_floors")) {
    const std::string head = "下げた床「" + e.value("name", std::string()) + "」：";
    for (const auto& p : e.at("problems")) out.push_back(head + p.get<std::string>());
    for (const auto& c : e.at("checks"))
      if (c.at("status") == "未評価") out.push_back(head + c.at("item").get<std::string>() + "は未評価。" + c.at("text").get<std::string>());
  }
  for (const auto& e : now.at("not_shaped")) out.push_back(e.at("text").get<std::string>());
  return out;
}

}  // namespace sbr::doc
