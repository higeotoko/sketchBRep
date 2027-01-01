// Lane drawpolish4 (docs/lanes/drawpolish4.md): what does not fit when the frame, the slab's bars, the holes and the unit baths
// are made as they are drawn, for the construction set's sheets and its 「着工前に確かめる事」. See SiteFit.h.
#include <algorithm>
#include <cmath>
#include <map>
#include <optional>
#include <set>
#include <tuple>

#include <BRepBuilderAPI_MakeEdge.hxx>
#include <BRepExtrema_DistShapeShape.hxx>
#include <BRep_Tool.hxx>
#include <Bnd_Box.hxx>
#include <TopExp_Explorer.hxx>
#include <TopoDS.hxx>
#include <TopoDS_Edge.hxx>
#include <TopoDS_Vertex.hxx>
#include <nlohmann/json.hpp>

#include "FoundationStems.h"  // docs/lanes/codereview17.md
#include "PrecutTables.h"
#include "ThicknessText.h"
#include "sbr/doc/Counted.h"  // lane lowerfix2
#include "sbr/ConstructionQuantity.h"
#include "sbr/doc/BuildUps.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/Fixtures.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SheetAgreement.h"
#include "sbr/doc/SiteFit.h"

namespace sbr::doc {
namespace {
using nlohmann::json;

std::string attr(const Object& o, const char* key) {
  const auto it = o.attributes.find(key);
  return it == o.attributes.end() ? std::string() : it->second;
}
std::string whole(double v) { return std::to_string(std::llround(v)); }

const std::map<std::string, std::string>& names() {
  static const std::map<std::string, std::string> kNames = {
      {"sill", "土台"},         {"floor_girder", "大引"}, {"joist", "根太"},      {"floor_beam", "床梁"}, {"rim_beam", "胴差"},
      {"eave_beam", "桁"},      {"roof_beam", "小屋梁"},  {"ridge", "棟木"},      {"purlin", "母屋"},     {"lintel", "まぐさ"},
      {"window_sill", "窓台"},  {"rafter", "垂木"},       {"floor_sheathing", "床下地合板"}};
  return kNames;
}

struct Member {
  const Object* o = nullptr;
  std::string kind;
  double lo[3] = {0, 0, 0}, hi[3] = {0, 0, 0};
  int way() const { return hi[0] - lo[0] >= hi[1] - lo[1] ? 0 : 1; }  // the plan axis it runs along
  double length() const { return hi[way()] - lo[way()]; }
  bool under(double x, double y) const { return x > lo[0] - 2.0 && x < hi[0] + 2.0 && y > lo[1] - 2.0 && y < hi[1] + 2.0; }
};

// The places of some things, each once, the first few.
std::string places(const Document& document, const std::vector<gp_Pnt>& at) {
  std::vector<std::string> each;
  for (const gp_Pnt& p : at)
    if (const std::string w = gridPlace(document, p); !w.empty() && std::find(each.begin(), each.end(), w) == each.end()) each.push_back(w);
  std::string out;
  for (std::size_t k = 0; k < each.size() && k < 4; ++k) out += (k ? "・" : "") + each[k];
  return out + (each.size() > 4 ? " ほか" : "");
}

SiteFit made(const char* kind, const gp_Pnt& at, std::string text, std::string todo, std::vector<ObjectId> ids) {
  SiteFit f;
  f.kind = kind, f.at = at, f.text = std::move(text), f.todo = std::move(todo), f.ids = std::move(ids);
  f.elsewhere = true;  // the construction set's sheets only
  return f;
}

// --- the studs: cut to their given length they do not reach the timber over (under) them ---
void studFits(const Document& document, const std::vector<Member>& members, std::vector<SiteFit>& out) {
  static const std::set<std::string> kOver = {"sill", "floor_girder", "floor_beam", "rim_beam", "eave_beam", "roof_beam", "lintel", "window_sill", "ridge"};
  struct Group {
    std::vector<ObjectId> ids;
    std::vector<gp_Pnt> at;
  };
  std::map<std::tuple<bool, std::string, long long>, Group> groups;
  for (const Member& s : members) {
    if (s.kind != "stud" || s.hi[2] - s.lo[2] < 150.0) continue;
    const double x = (s.lo[0] + s.hi[0]) / 2, y = (s.lo[1] + s.hi[1]) / 2;
    for (const bool top : {true, false}) {
      const double end = top ? s.hi[2] : s.lo[2];
      double gap = 1e300;
      std::string to;
      for (const Member& m : members) {
        if ((!kOver.count(m.kind) && (top || m.kind != "floor_sheathing")) || !m.under(x, y)) continue;
        if (end > m.lo[2] - 5.0 && end < m.hi[2] + 5.0) {
          gap = 0;
          break;
        }
        const double g = top ? m.lo[2] - end : end - m.hi[2];
        if (g > 0 && g < gap) gap = g, to = m.kind;
      }
      if (gap < 5.0 || gap > 150.0) continue;  // (farther: under a rafter, on a roof beam not of this line)
      Group& g = groups[{top, to, std::llround(gap)}];
      g.ids.push_back(s.o->id);
      g.at.push_back(gp_Pnt(x, y, s.lo[2]));  // (of the storey it stands on)
    }
  }
  for (const auto& [key, g] : groups) {
    const auto& [top, to, gap] = key;
    const std::string n = std::to_string(g.ids.size());
    out.push_back(made("stud_short", g.at.front(),
                       "間柱 " + n + " 本（" + places(document, g.at) + "）の" + (top ? "上端が、上の" : "下端が、下の") + names().at(to) + "に " + std::to_string(gap) +
                           " mm 届いていない（符号表の長さで刻むと短い）",
                       "間柱の長さを、受ける材の面まで延ばします", g.ids));
  }
}

// Lane drawreview5: a rafter's underside from end to end: its lowest corner in each half along it.
struct Underside {
  double t0 = 0, z0 = 1e300, t1 = 0, z1 = 1e300;
  double at(double t) const { return std::abs(t1 - t0) < 1.0 ? z0 : z0 + (z1 - z0) * (t - t0) / (t1 - t0); }
};
Underside undersideOf(const Document& document, const Member& m) {
  Underside u;
  const int along = m.way();
  const double middle = (m.lo[along] + m.hi[along]) / 2;
  for (TopExp_Explorer e(document.worldShape(*m.o), TopAbs_VERTEX); e.More(); e.Next()) {
    const gp_Pnt p = BRep_Tool::Pnt(TopoDS::Vertex(e.Current()));
    const double t = p.Coord(along + 1);
    if (t < middle && p.Z() < u.z0) u.t0 = t, u.z0 = p.Z();
    if (t >= middle && p.Z() < u.z1) u.t1 = t, u.z1 = p.Z();
  }
  return u;
}
// Lane drawreview5: whether something takes the end itself (the 棟木, a 垂木掛け, a 隅木 or 谷木, a 桁 with next to no eaves):
// the piece out to it then rests at both its ends and is no short piece standing out.
bool endRests(const Document& document, const std::vector<Member>& members, const Member& rafter, const Underside& under, bool low) {
  static const std::set<std::string> kLevel = {"floor_beam", "rim_beam", "eave_beam", "roof_beam", "ridge", "purlin", "rafter_hanger"};
  constexpr double kNear = 200.0, kHigh = 300.0;
  const int along = rafter.way(), across = 1 - along;
  const double t = low ? rafter.lo[along] : rafter.hi[along], c = (rafter.lo[across] + rafter.hi[across]) / 2, z = under.at(t);
  for (const Member& m : members) {
    if (m.hi[2] < z - kHigh || m.lo[2] > z + kHigh) continue;
    if (kLevel.count(m.kind)) {
      if (m.way() == across && t > m.lo[along] - kNear && t < m.hi[along] + kNear && c > m.lo[across] - 2.0 && c < m.hi[across] + 2.0) return true;
    } else if (m.kind == "hip_rafter" || m.kind == "valley_rafter") {
      // It runs across the plan: by its line, from its lowest corner to its highest.
      gp_Pnt a(0, 0, 1e300), b(0, 0, -1e300);
      for (TopExp_Explorer e(document.worldShape(*m.o), TopAbs_VERTEX); e.More(); e.Next()) {
        const gp_Pnt p = BRep_Tool::Pnt(TopoDS::Vertex(e.Current()));
        if (p.Z() < a.Z()) a = p;
        if (p.Z() > b.Z()) b = p;
      }
      const double x = along == 0 ? t : c, y = along == 0 ? c : t, dx = b.X() - a.X(), dy = b.Y() - a.Y(), d2 = dx * dx + dy * dy;
      if (d2 < 1.0) continue;
      const double k = std::clamp(((x - a.X()) * dx + (y - a.Y()) * dy) / d2, 0.0, 1.0);
      if (std::hypot(x - a.X() - k * dx, y - a.Y() - k * dy) < kNear) return true;
    }
  }
  return false;
}

// --- the joints (継手): in a part standing out past its last support, a rafter's at the eaves; the very short pieces; none in
// a timber longer than what is usually to be had ---
void jointFits(const Document& document, const std::vector<Member>& members, std::vector<SiteFit>& out) {
  static const std::set<std::string> kLong = {"floor_girder", "floor_beam", "rim_beam", "eave_beam", "roof_beam", "ridge", "purlin", "rafter", "joist"};
  static const std::set<std::string> kCarry = {"floor_girder", "floor_beam", "rim_beam", "eave_beam", "roof_beam", "ridge", "purlin", "column", "through_column"};
  constexpr double kStock = 6000.0, kShort = 300.0, kStub = 100.0;
  const auto joints = jointsInMembers(document);
  struct Group {
    std::vector<ObjectId> ids;
    std::vector<gp_Pnt> at;
    double least = 1e300, most = 0;
  };
  std::map<std::string, Group> cantilever, offcut, unjoined, stub;
  // Lane drawreview5: the rafters' by what is under the joint, which way the short piece stands out (-1 down to the eaves, 1 up,
  // 0 level) and the roof (the 下屋's apart: another sheet).
  std::map<std::tuple<std::string, int, bool>, Group> eaves;
  std::map<std::string, double> lengths;  // by member, taken off once when one is asked for
  bool taken = false;
  const auto takenOff = [&](const ObjectId& id) {
    if (!taken) {
      taken = true;
      const auto report = construction::takeOff(document, "{}");
      const json parts = report ? json::parse(*report, nullptr, false).value("parts", json::array()) : json::array();
      for (const json& p : parts)
        if (p.contains("length_mm") && p.at("length_mm").is_number()) lengths[p.value("id", std::string())] = p.at("length_mm").get<double>();
    }
    const auto it = lengths.find(id);
    return it == lengths.end() ? 0.0 : it->second;
  };
  const auto add = [](Group& g, const Member& m, const gp_Pnt& p, double v) {
    g.ids.push_back(m.o->id), g.at.push_back(p);
    g.least = std::min(g.least, v), g.most = std::max(g.most, v);
  };
  for (const Member& m : members) {
    const int along = m.way(), across = 1 - along;
    const double length = m.length(), middle = (m.lo[across] + m.hi[across]) / 2, z = (m.lo[2] + m.hi[2]) / 2;
    const auto point = [&](double t) { return along == 0 ? gp_Pnt(t, middle, z) : gp_Pnt(middle, t, z); };
    if ((kLong.count(m.kind) || m.kind == "sill" || m.kind == "lintel" || m.kind == "window_sill") && length < 200.0 &&
        m.hi[across] - m.lo[across] < 200.0)  // about as short as it is wide: its length as the take-off has it
      if (const double real = takenOff(m.o->id); real > 0 && real < kStub) add(stub[m.kind], m, point((m.lo[along] + m.hi[along]) / 2), std::max(real, 1.0));
    if (!kLong.count(m.kind)) continue;
    std::vector<double> cuts;
    if (const auto it = joints.find(m.o->id); it != joints.end())
      for (const gp_Pnt& p : it->second)
        if (const double t = p.Coord(along + 1); t > m.lo[along] + 5.0 && t < m.hi[along] - 5.0) cuts.push_back(t);
    if (cuts.empty()) {
      if (length > kStock + 1.0 && m.kind != "rafter") add(unjoined[m.kind], m, point((m.lo[along] + m.hi[along]) / 2), length);
      continue;
    }
    std::sort(cuts.begin(), cuts.end());
    if (m.kind != "rafter")
      for (const auto& [t, piece] : {std::pair{cuts.front(), cuts.front() - m.lo[along]}, std::pair{cuts.back(), m.hi[along] - cuts.back()}})
        if (piece < kShort) add(offcut[m.kind], m, point(t), piece);
    // What carries it, by its place along: the columns under it, the timbers across it.
    // Lane drawreview5: a rafter's are the timbers its underside lies on (its box, as high as the roof, holds others too).
    struct Held {
      double t;
      const Member* by;
    };
    const bool rafter = m.kind == "rafter";
    const Underside under = rafter ? undersideOf(document, m) : Underside();
    std::vector<Held> held;
    for (const Member& c : members) {
      if (&c == &m || !kCarry.count(c.kind)) continue;
      const bool post = c.kind == "column" || c.kind == "through_column";
      if (post ? rafter : c.way() == along) continue;
      if (middle < c.lo[across] - 2.0 || middle > c.hi[across] + 2.0) continue;
      if (c.hi[2] < m.lo[2] - 5.0 || c.lo[2] > m.hi[2] + 5.0) continue;
      const double t = (c.lo[along] + c.hi[along]) / 2;
      if (rafter && std::abs(c.hi[2] - under.at(t)) > 60.0) continue;
      if (t > m.lo[along] - 60.0 && t < m.hi[along] + 60.0) held.push_back({t, &c});
    }
    for (const bool low : {true, false}) {
      // From this end inwards.
      std::vector<Held> from;
      std::vector<double> cut;
      for (const Held& h : held) from.push_back({low ? h.t - m.lo[along] : m.hi[along] - h.t, h.by});
      for (const double t : cuts) cut.push_back(low ? t - m.lo[along] : m.hi[along] - t);
      std::stable_sort(from.begin(), from.end(), [](const Held& a, const Held& b) { return a.t < b.t; });
      std::sort(cut.begin(), cut.end());
      from.erase(std::remove_if(from.begin(), from.end(), [](const Held& h) { return h.t < 200.0; }), from.end());  // (a 鼻先の梁 at the end: it is carried, not carrying)
      if (from.empty()) continue;
      const double stands = from.front().t;
      if (rafter) {
        const double rise = low ? under.z1 - under.z0 : under.z0 - under.z1;  // from this end inwards
        const int out = rise > 5.0 ? -1 : rise < -5.0 ? 1 : 0;
        if (cut.front() < stands + 60.0 && !endRests(document, members, m, under, low))
          add(eaves[{from.front().by->kind, out, attr(*m.o, "roof_zone") == "lower"}], m, point(low ? m.lo[along] + cut.front() : m.hi[along] - cut.front()), stands);
        continue;
      }
      if (stands < 500.0 || m.kind == "purlin" || m.kind == "ridge") continue;  // (those are carried by the 小屋束, not looked at here)
      // Standing out: the outermost of what is under it a column or a timber of the storey's edge, and nothing under the end.
      const bool endHeld = std::any_of(members.begin(), members.end(), [&](const Member& c) {
        if (c.kind != "column" && c.kind != "through_column") return false;
        const double t = (c.lo[along] + c.hi[along]) / 2, e = low ? m.lo[along] : m.hi[along];
        return std::abs(t - e) < 200.0 && middle > c.lo[across] - 2.0 && middle < c.hi[across] + 2.0 && c.hi[2] > m.lo[2] - 5.0 && c.lo[2] < m.lo[2];
      });
      if (endHeld || !attr(*m.o, "frame_key").size()) continue;
      // Over the open: its end under a balcony.
      const gp_Pnt tip = point(low ? m.lo[along] + 100.0 : m.hi[along] - 100.0);
      bool outside = false;
      for (const Object& o : document.objects()) {
        if (attr(o, "kind") != "balcony") continue;
        const Bnd_Box b = document.worldBounds(o);
        if (b.IsVoid()) continue;
        // Lane drawreview5: under its floor (a 小屋梁 a storey over the balcony, on the 桁 at its end, was told as reaching out).
        const json given = json::parse(attr(o, "balcony"), nullptr, false);
        const bool top = given.is_object() && given.contains("top") && given.at("top").is_number();
        if (m.lo[2] > (top ? given.at("top").get<double>() : b.CornerMax().Z())) continue;
        outside = outside || (tip.X() > b.CornerMin().X() - 200.0 && tip.X() < b.CornerMax().X() + 200.0 && tip.Y() > b.CornerMin().Y() - 200.0 && tip.Y() < b.CornerMax().Y() + 200.0);
      }
      if (outside && cut.front() < std::min(2 * stands, stands + 910.0))
        add(cantilever[m.kind], m, point(low ? m.lo[along] + cut.front() : m.hi[along] - cut.front()), std::abs(cut.front() - stands));
    }
  }
  for (const auto& [kind, g] : cantilever)
    out.push_back(made("joint_in_cantilever", g.at.front(),
                       "跳ね出す" + names().at(kind) + " " + std::to_string(g.ids.size()) + " 本（" + places(document, g.at) + "）の継手が、支点のすぐそば（" + whole(g.least) +
                           (g.most - g.least > 1.0 ? "〜" + whole(g.most) : "") + " mm）にあり、跳ね出す側が短い別の材になる",
                       "継手を、支点から跳ね出しの長さより奥へ動かすか、1 本物にします", g.ids));
  for (const auto& [key, g] : eaves) {
    const auto& [by, way, lower] = key;
    (void)lower;
    const std::string on = by == "eave_beam" ? std::string("軒桁") : names().at(by), to = way < 0 ? "軒先へ" : way > 0 ? "水上側の先へ" : "先へ";
    out.push_back(made("joint_at_eaves", g.at.front(),
                       "垂木 " + std::to_string(g.ids.size()) + " 本（" + places(document, g.at) + "）の継手が" + on + "の上にあり、" + to + "出る短い材が 1 点でしか載らない",
                       "継手を 1 つ奥の受ける材の上へ動かします", g.ids));
  }
  for (const auto& [kind, g] : unjoined)
    out.push_back(made("over_stock", g.at.front(),
                       "長さ " + whole(kStock / 1000) + " m を超えて継手の無い" + names().at(kind) + " " + std::to_string(g.ids.size()) + " 本（" + places(document, g.at) + "、最長 " + whole(g.most) +
                           " mm）を、1 本物で頼むか継ぐかが決まっていない",
                       "1 本物で手配できるかを確かめるか、継手の位置を決めます", g.ids));
  for (const auto& [kind, g] : offcut)
    out.push_back(made("short_piece", g.at.front(),
                       names().at(kind) + "（" + places(document, g.at) + "）は、継手で分けると端の 1 本が " + whole(g.least) + " mm しかない",
                       "継手の位置をずらして、短い材を無くします", g.ids));
  for (const auto& [kind, g] : stub)
    out.push_back(made("short_piece", g.at.front(),
                       "長さ 100 mm に満たない" + names().at(kind) + " " + std::to_string(g.ids.size()) + " 本（" + places(document, g.at) + "、" + whole(g.least) + " mm）がある",
                       "隣の材と 1 本にするか、継手の位置をずらします", g.ids));
}

// --- the floor's boards and the joists that carry them at one height ---
void boardFits(const Document& document, const std::vector<Member>& members, std::vector<SiteFit>& out) {
  for (const Object& o : document.objects()) {
    if (attr(o, "kind") != "slab" || o.shape.IsNull() || !document.isVisible(o.id)) continue;
    const Bnd_Box b = document.worldBounds(o);
    if (b.IsVoid()) continue;
    const gp_Pnt lo = b.CornerMin(), hi = b.CornerMax();
    if (hi.Z() - lo.Z() > 150.0) continue;
    double top = -1e300, deep = 0;
    std::vector<ObjectId> ids{o.id};
    int joists = 0;
    for (const Member& m : members) {
      if (m.kind != "joist") continue;
      const double x = (m.lo[0] + m.hi[0]) / 2, y = (m.lo[1] + m.hi[1]) / 2;
      if (x < lo.X() || x > hi.X() || y < lo.Y() || y > hi.Y() || m.hi[2] < lo.Z() - 2.0 || m.hi[2] > hi.Z() + 5.0) continue;
      deep = std::max(deep, m.hi[2] - m.lo[2]);
      if (m.hi[2] > lo.Z() + 2.0) top = std::max(top, m.hi[2]), ++joists;
    }
    const json insulation = json::parse(attr(o, "insulation"), nullptr, false);
    if (deep > 0 && insulation.is_object() && insulation.contains("thickness_mm") && insulation.at("thickness_mm").is_number())
      if (const double t = insulation.at("thickness_mm").get<double>(); t > deep + 0.5)
        out.push_back(made("insulation_over_joist", gp_Pnt((lo.X() + hi.X()) / 2, (lo.Y() + hi.Y()) / 2, hi.Z()),
                           "床の断熱「" + insulation.value("material", std::string()) + "」" + thicknessText(t) + " mm が、根太の高さ " + thicknessText(deep) + " mm より厚く、根太の間に納まらない",
                           "大引の間に入れるか、断熱の厚さを変えます", ids));
    if (!joists) continue;
    std::string level;
    double nearest = 100.0;
    for (const FloorLevel& l : document.settings().levels)
      if (isFloorLevelName(l.name) && std::abs(l.elevation - hi.Z()) < nearest) nearest = std::abs(l.elevation - hi.Z()), level = l.name;
    out.push_back(made("board_in_joists", gp_Pnt((lo.X() + hi.X()) / 2, (lo.Y() + hi.Y()) / 2, hi.Z()),
                       (level.empty() ? std::string() : level + " の") + "床板（厚さ " + thicknessText(hi.Z() - lo.Z()) + " mm）と根太が " + thicknessText(top - lo.Z()) +
                           " mm 重なる（根太の上に床板を張ると、床がその分 FL より上がる）",
                       "根太と大引を床板の厚さだけ下げます", std::move(ids)));
  }
}

// --- lane subfloor1: the edges of the first storey's floor boards along the joists (at a wall) with no timber under them ---
// The 20 mm is the boards' hold of 公共建築木造工事標準仕様書 5.8.7. Across the joists they lie on each of these: not told.
void boardEdgeFits(const Document& document, const std::vector<Member>& members, std::vector<SiteFit>& out) {
  static const std::set<std::string> kBearers = {"sill", "floor_girder", "joist", "floor_beam", "rim_beam"};
  const auto level = [](double a, double b) { return std::abs(a - b) < 1.5; };
  std::vector<ObjectId> ids;
  std::vector<gp_Pnt> at;
  double length = 0;
  for (const Member& b : members) {
    if (b.kind != "floor_sheathing" || attr(*b.o, "frame_key").empty()) continue;
    std::vector<const Member*> under, beside;
    bool onJoists = false;
    for (const Member& m : members) {
      if (m.hi[0] < b.lo[0] - 50 || m.lo[0] > b.hi[0] + 50 || m.hi[1] < b.lo[1] - 50 || m.lo[1] > b.hi[1] + 50) continue;
      if (kBearers.count(m.kind) && level(m.hi[2], b.lo[2])) under.push_back(&m), onJoists = onJoists || m.kind == "joist";
      else if (m.kind == "floor_sheathing" && &m != &b && level(m.hi[2], b.hi[2])) beside.push_back(&m);
    }
    // A joistless floor lies on its 土台 and 胴差 all round; where a door to an earth floor cuts the 土台 its edge is the 上がり框's (例題I).
    if (!onJoists && attr(*b.o, "low_floor").empty()) continue;
    bool any = false;
    for (int side = 0; side < 4; ++side) {
      const int ax = side / 2, by = 1 - ax;
      const bool high = side % 2 == 1;
      const double edge = high ? b.hi[ax] : b.lo[ax];
      // Across the joists: each of them has the edge.
      if (onJoists && std::none_of(under.begin(), under.end(), [&](const Member* m) { return m->kind == "joist" && m->way() == by; })) continue;
      std::vector<std::pair<double, double>> held;
      for (const Member* m : under)
        if (high ? m->hi[ax] >= edge - 1 && m->lo[ax] <= edge - 20 + 0.1 : m->lo[ax] <= edge + 1 && m->hi[ax] >= edge + 20 - 0.1) held.push_back({m->lo[by], m->hi[by]});
      for (const Member* m : beside)
        if (std::abs((high ? m->lo[ax] : m->hi[ax]) - edge) < 2) held.push_back({m->lo[by], m->hi[by]});  // (a seam: not an edge of the floor)
      std::sort(held.begin(), held.end());
      held.push_back({b.hi[by], b.hi[by]});
      double from = b.lo[by];
      for (const auto& [lo, hi] : held) {
        if (std::min(lo, b.hi[by]) - from > 430.0) {  // (between two joists, or beside a column: no edge of its own)
          length += std::min(lo, b.hi[by]) - from;
          const double mid = (from + std::min(lo, b.hi[by])) / 2;
          at.push_back(ax == 0 ? gp_Pnt(edge, mid, b.hi[2]) : gp_Pnt(mid, edge, b.hi[2]));
          any = true;
        }
        from = std::max(from, hi);
      }
    }
    if (any) ids.push_back(b.o->id);
  }
  if (at.empty()) return;
  SiteFit f = made("floor_edge_loose", at.front(),
                   "床下地合板の端（" + places(document, at) + "、合わせて " + thicknessText(std::round(length / 100) / 10) + " m）の下に、受ける根太が無い（壁ぎわの根太が壁の芯にあり、合板は土台の面で止まる）",
                   "壁ぎわに際根太を入れて、合板の端を 20 mm 以上載せます", std::move(ids));
  f.elsewhere = false, f.workOnly = true;
  out.push_back(std::move(f));
}

// --- the balcony's beams over its floor ---
void balconyFits(const Document& document, const std::vector<Member>& members, std::vector<SiteFit>& out) {
  for (const Object& o : document.objects()) {
    if (attr(o, "kind") != "balcony" || !document.isVisible(o.id)) continue;
    const json given = json::parse(attr(o, "balcony"), nullptr, false);
    const Bnd_Box b = document.worldBounds(o);
    if (!given.is_object() || b.IsVoid()) continue;
    std::optional<double> floor;
    if (given.contains("top") && given.at("top").is_number()) floor = given.at("top").get<double>();
    if (!floor) continue;
    double over = 0;
    std::vector<ObjectId> ids{o.id};
    for (const Member& m : members) {
      if (m.kind != "floor_beam" && m.kind != "rim_beam") continue;
      // of its length some part well under the balcony
      const double x0 = std::max(m.lo[0], b.CornerMin().X()), x1 = std::min(m.hi[0], b.CornerMax().X());
      const double y0 = std::max(m.lo[1], b.CornerMin().Y()), y1 = std::min(m.hi[1], b.CornerMax().Y());
      if (x1 - x0 < 60.0 || y1 - y0 < 60.0 || std::max(x1 - x0, y1 - y0) < 400.0 || m.lo[2] > *floor || m.hi[2] < *floor + 2.0) continue;
      over = std::max(over, m.hi[2] - *floor);
      ids.push_back(m.o->id);
    }
    if (over > 0)
      out.push_back(made("balcony_beam_over_floor", gp_Pnt((b.CornerMin().X() + b.CornerMax().X()) / 2, (b.CornerMin().Y() + b.CornerMax().Y()) / 2, *floor),
                         "バルコニーの梁の上端が、バルコニーの床より " + whole(over) + " mm 高い", "バルコニーの梁を下げるか、床の高さを変えます", std::move(ids)));
  }
}

// --- the mat's bars in its thickness ---
void slabBarFits(const Document& document, std::vector<SiteFit>& out) {
  for (const Object& root : document.objects()) {
    const json plan = json::parse(attr(root, "foundation_plan"), nullptr, false);
    if (!plan.is_object() || !plan.contains("inputs") || !plan.at("inputs").is_object()) continue;
    const json& in = plan.at("inputs");
    if (in.value("type", std::string("strip")) != "mat" || !in.contains("rebar") || !in.at("rebar").is_object()) continue;
    const json& r = in.at("rebar");
    if (!r.contains("slab") || !r.at("slab").is_object() || !r.contains("cover_base") || !r.at("cover_base").is_number()) continue;
    const json& s = r.at("slab");
    const std::string bar = s.value("bar", std::string());
    double d = 0;
    for (const char c : bar)
      if (c >= '0' && c <= '9') d = d * 10 + (c - '0');
    const int rows = s.value("layers", 1) * (s.value("both_ways", false) ? 2 : 1);
    const double thick = in.value("slab_thickness", 150.0), cover = r.at("cover_base").get<double>(), upper = r.value("cover_stem", 40.0);
    if (d <= 0 || rows * d <= thick - cover - upper) continue;
    const Bnd_Box b = document.worldBounds(root);
    out.push_back(made("slab_bars", b.IsVoid() ? gp_Pnt() : b.CornerMin(),
                       "底盤の厚さ " + whole(thick) + " mm から、かぶり（下 " + whole(cover) + "・上 " + whole(upper) + "）を引いた残り " + whole(thick - cover - upper) + " mm に、" + bar + " の " +
                           std::to_string(rows) + " 段（" + whole(rows * d) + " mm）が入らない",
                       "底盤を厚くするか、鉄筋の段数・かぶりを設計で決めます", {root.id}));
  }
}

// --- docs/lanes/codereview17.md: the mat's corners that are not drawn, since its outline cannot be read ---
void slabOutlineFits(const Document& document, std::vector<SiteFit>& out) {
  for (const Object& root : document.objects()) {
    const json plan = json::parse(attr(root, "foundation_plan"), nullptr, false);
    if (!plan.is_object() || !plan.contains("inputs") || !plan.at("inputs").is_object()) continue;
    const json& in = plan.at("inputs");
    if (in.value("type", std::string("strip")) != "mat" || !in.contains("rebar") || !in.at("rebar").is_object() || in.at("rebar").empty()) continue;  // (no bars: no such drawing)
    const int n = unreadMatCorners(document, root.id);
    if (n == 0) continue;
    const Bnd_Box b = document.worldBounds(root);
    out.push_back(made("slab_outline", b.IsVoid() ? gp_Pnt() : b.CornerMin(),
                       "耐圧盤の外形が読み取れない（耐圧盤の形が無く、外周の立上りがひと回りつながっていない）ため、耐圧盤の隅の配筋図を描いていない（隅 " + std::to_string(n) + " か所）",
                       "基礎を作り直すか、耐圧盤と外周の立上りの形を直します", {root.id}));
  }
}

// --- the holes through the walls against the timbers, the 筋かい too ---
void holeFits(const Document& document, const std::vector<Member>& members, std::vector<SiteFit>& out) {
  std::set<ObjectId> told;
  for (const DeviceHoleIssue& i : deviceHoleIssues(document)) {
    const Object* d = document.find(i.device);
    const Bnd_Box b = d ? document.worldBounds(*d) : Bnd_Box();
    gp_Pnt at = b.IsVoid() ? gp_Pnt() : gp_Pnt((b.CornerMin().XYZ() + b.CornerMax().XYZ()) / 2);
    for (const auto& device : Modeler::devicesIn(document))
      if (device.id == i.device) at = device.position;
    std::string text = i.text;
    if (const std::string end = "掛かります"; text.size() > end.size() && text.compare(text.size() - end.size(), end.size(), end) == 0) text.replace(text.size() - end.size(), end.size(), "掛かる");
    out.push_back(made("vent_hole", at, text, "換気扇・給気口を、柱や梁の無い所へずらします", {i.device, i.other}));
    told.insert(i.device);
  }
  static const std::map<std::string, std::string> kDevices = {{"exhaust_fan", "換気扇（排気）"}, {"supply_vent", "給気口"}};
  for (const auto& d : Modeler::devicesIn(document)) {
    if (!kDevices.count(d.kind) || d.mount == "ceiling" || told.count(d.id)) continue;
    // Lane drawreview6 (例題N A-19: a 給気口 on Y1's wall told to run into the 筋かい of X5's, which it does not go through): the wall
    // it is on, and only the braces in a wall that runs the same way.
    int through = -1;  // the axis across that wall
    double nearest = 250.0 + 1e-9;
    for (const Object& o : document.objects()) {
      if (attr(o, "kind") != "wall" || o.shape.IsNull()) continue;
      const Bnd_Box b = document.worldBounds(o);
      if (b.IsVoid()) continue;
      const gp_Pnt lo = b.CornerMin(), hi = b.CornerMax();
      const int across = hi.X() - lo.X() < hi.Y() - lo.Y() ? 1 : 2, along = 3 - across;
      const auto at = [&](int axis) { return d.position.Coord(axis); };
      if (at(3) < lo.Z() - 1.0 || at(3) > hi.Z() + 1.0 || at(along) < lo.Coord(along) - 1.0 || at(along) > hi.Coord(along) + 1.0) continue;
      const double away = std::max({lo.Coord(across) - at(across), at(across) - hi.Coord(across), 0.0});
      if (away < nearest) nearest = away, through = across - 1;
    }
    for (const Member& m : members) {
      if (m.kind != "brace") continue;
      const int along = m.way(), across = 1 - along;
      if (through >= 0 && across != through) continue;
      const double p[3] = {d.position.X(), d.position.Y(), d.position.Z()};
      if (p[along] < m.lo[along] - 60.0 || p[along] > m.hi[along] + 60.0 || p[2] < m.lo[2] - 60.0 || p[2] > m.hi[2] + 60.0) continue;
      if (p[across] < m.lo[across] - 250.0 || p[across] > m.hi[across] + 250.0) continue;
      gp_Pnt a = d.position, b = d.position;
      a.SetCoord(across + 1, m.lo[across]), b.SetCoord(across + 1, m.hi[across]);
      const TopoDS_Edge hole = BRepBuilderAPI_MakeEdge(a, b).Edge();
      const BRepExtrema_DistShapeShape far(hole, document.worldShape(*m.o));
      if (!far.IsDone() || far.Value() > 49.0) continue;  // (a 100φ hole, the drawings' own when none is given)
      std::string level;
      double floor = -1e300;
      for (const FloorLevel& l : document.settings().levels)
        if (isFloorLevelName(l.name) && l.elevation <= p[2] && (l.elevation > floor + 1.0 || (l.elevation > floor - 1.0 && l.name.size() < level.size()))) floor = l.elevation, level = l.name;
      out.push_back(made("vent_hole", d.position, (level.empty() ? "" : level + "の") + kDevices.at(d.kind) + "（" + gridPlace(document, d.position) + "）の穴 φ100 が、筋かいに掛かる",
                         "換気扇・給気口を、筋かいの無い所へずらします", {d.id, m.o->id}));
      break;
    }
  }
}
// --- what is fixed to a wall and drawn away from every wall ---
void wallDevices(const Document& document, std::vector<SiteFit>& out) {
  static const std::map<std::string, std::string> kOnWall = {{"exhaust_fan", "換気扇（排気）"}, {"supply_vent", "給気口"}, {"distribution_board", "分電盤"}};
  std::vector<Bnd_Box> walls;
  for (const Object& o : document.objects())
    if (attr(o, "kind") == "wall" && !o.shape.IsNull() && document.isVisible(o.id))
      if (const Bnd_Box b = document.worldBounds(o); !b.IsVoid()) walls.push_back(b);
  if (walls.empty()) return;
  for (const auto& d : Modeler::devicesIn(document)) {
    const auto name = kOnWall.find(d.kind);
    if (name == kOnWall.end() || d.mount == "ceiling" || d.mount == "floor") continue;
    double far = 1e300;
    for (const Bnd_Box& b : walls) {
      const gp_Pnt lo = b.CornerMin(), hi = b.CornerMax();
      if (d.position.Z() < lo.Z() || d.position.Z() > hi.Z() + 300.0) continue;
      const double dx = std::max({lo.X() - d.position.X(), d.position.X() - hi.X(), 0.0}), dy = std::max({lo.Y() - d.position.Y(), d.position.Y() - hi.Y(), 0.0});
      far = std::min(far, std::hypot(dx, dy));
    }
    if (far < 150.0 || far > 1e200) continue;
    out.push_back(made("device_off_wall", d.position, name->second + "（" + gridPlace(document, d.position) + "）が、いちばん近い壁から " + whole(far) + " mm 離れた所にある",
                       "壁に付けるなら壁の面へ、天井に付けるなら天井付けにします", {d.id}));
  }
}
}  // namespace

void siteFitsOfTheFrame(const Document& document, std::vector<SiteFit>& out) {
  static const std::set<std::string> kKinds = {"stud",      "column",     "through_column", "sill",   "floor_girder", "joist",      "floor_beam",     "rim_beam",
                                               "eave_beam", "roof_beam",  "ridge",          "purlin", "rafter",       "lintel",     "window_sill",    "floor_sheathing",
                                               "brace",     "hip_rafter", "valley_rafter",  "rafter_hanger"};
  std::vector<Member> members;
  for (const Object& o : document.objects()) {
    Member m{&o, attr(o, "kind")};
    if (!kKinds.count(m.kind) || o.shape.IsNull() || !counted(document, o) || attr(o, "display_only") == "true") continue;
    const Bnd_Box b = document.worldBounds(o);
    if (b.IsVoid()) continue;
    for (int k = 0; k < 3; ++k) m.lo[k] = b.CornerMin().Coord(k + 1), m.hi[k] = b.CornerMax().Coord(k + 1);
    members.push_back(std::move(m));
  }
  if (!members.empty()) {
    boardFits(document, members, out);
    boardEdgeFits(document, members, out);
    studFits(document, members, out);
    jointFits(document, members, out);
    balconyFits(document, members, out);
  }
  slabBarFits(document, out);
  slabOutlineFits(document, out);
  holeFits(document, members, out);
  wallDevices(document, out);
  for (const FixtureCheck& c : fixtureChecks(document)) {
    if (c.state != "要確認" || c.text.find("据付必要寸法") == std::string::npos) continue;
    std::string text = c.text.substr(0, c.text.find("。"));
    if (const std::string words = " を照らしました："; text.find(words) != std::string::npos) text.replace(text.find(words), words.size(), "：");
    const Object* o = document.find(c.fixture);
    const Bnd_Box b = o ? document.worldBounds(*o) : Bnd_Box();
    out.push_back(made("unit_bath", b.IsVoid() ? gp_Pnt() : b.CornerMin(), text, "室を広げるか、小さいサイズにします", {c.fixture, c.room}));
  }
}

std::string innerStudsNote(const Document& document) {
  std::vector<Bnd_Box> studs;
  bool frame = false;
  for (const Object& o : document.objects()) {
    const std::string kind = attr(o, "kind"), key = attr(o, "frame_key");
    if (o.shape.IsNull() || !counted(document, o) || attr(o, "display_only") == "true") continue;
    frame = frame || (!key.empty() && (kind == "column" || kind == "through_column"));
    if (kind != "stud" || key.rfind("opening/", 0) == 0) continue;  // (an opening's まぐさ受け is no wall's 間柱)
    if (const Bnd_Box b = document.worldBounds(o); !b.IsVoid()) studs.push_back(b);
  }
  if (!frame) return {};
  const BuildUps parts = buildUps(document);
  std::set<std::string> inner;
  for (const BuildUp& b : parts.list)
    if (b.part == "内壁" && b.layers.find("間柱") != std::string::npos) inner.insert(b.code);
  if (inner.empty()) return {};
  constexpr double kRun = 455.0;  // half a 910 bay, where the frame's own walls have theirs: less between openings needs none
  int walls = 0;
  std::map<double, std::pair<std::string, int>> storeys;
  for (const Object& o : document.objects()) {
    const auto code = parts.ofObject.find(o.id);
    if (attr(o, "kind") != "wall" || code == parts.ofObject.end() || !inner.count(code->second)) continue;
    const Bnd_Box b = document.worldBounds(o);
    if (b.IsVoid()) continue;
    const gp_Pnt lo = b.CornerMin(), hi = b.CornerMax();
    if (std::any_of(studs.begin(), studs.end(), [&](const Bnd_Box& s) {
          const gp_XYZ c = (s.CornerMin().XYZ() + s.CornerMax().XYZ()) / 2;
          return c.X() > lo.X() - 2.0 && c.X() < hi.X() + 2.0 && c.Y() > lo.Y() - 2.0 && c.Y() < hi.Y() + 2.0 && c.Z() > lo.Z() && c.Z() < hi.Z();
        }))
      continue;
    const int along = hi.X() - lo.X() >= hi.Y() - lo.Y() ? 1 : 2;
    std::vector<std::pair<double, double>> gaps;
    if (const auto openings = Modeler::openingsIn(document, o.id))
      for (const auto& opening : *openings) gaps.push_back({opening.center.Coord(along) - opening.along / 2, opening.center.Coord(along) + opening.along / 2});
    std::sort(gaps.begin(), gaps.end());
    double from = lo.Coord(along), longest = 0;
    for (const auto& [a, z] : gaps) longest = std::max(longest, a - from), from = std::max(from, z);
    if (std::max(longest, hi.Coord(along) - from) < kRun) continue;
    ++walls;
    const FloorLevel* on = nullptr;
    for (const FloorLevel& l : document.settings().levels)
      if (isFloorLevelName(l.name) && l.elevation <= lo.Z() + 600.0 && (!on || l.elevation > on->elevation)) on = &l;
    if (on) {
      auto& [name, count] = storeys[on->elevation];
      name = levelLabel(document, on->name), ++count;
    }
  }
  if (!walls) return {};
  std::string where;
  for (const auto& [z, storey] : storeys) where += (where.empty() ? "" : "・") + storey.first + " " + std::to_string(storey.second);
  return "要確認：内壁 " + std::to_string(walls) + " 枚" + (where.empty() ? "" : "（" + where + "）") + "の間柱は、このモデルに入れていない（間柱の本数にも入っていない）。";
}
}  // namespace sbr::doc
