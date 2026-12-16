// Lane floorfound (docs/lanes/floorfound.md, docs/453 D-18・D-24): what the framing plans (伏図) draw besides the members
// of their own tag.
// - D-24: the 1階床伏図 draws the sills (土台) under the floor and the columns standing on them (管柱 a crossed square, 通し柱
//   in its ring), as a 1階床伏図 is drawn by hand: the floor framing read against the sills and the columns. The sills are
//   outlined (their own tag is the 基礎・土台伏図's; drawn as members of this plan they would be hidden under the joists).
// - D-18: every framing plan marks the joints (継手) of its horizontal members (土台・大引・胴差・床梁・桁・小屋梁・棟木・母屋)
//   where the frame placed them (the frame's joint marks, keyed "<member key>/joint/..."): the same ▽ beside the member as
//   the 基礎・土台伏図's sill joints (docs/364). Joists and rafters (根太・垂木: many, each on a support) are not marked.
#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <string>
#include <vector>

#include <Bnd_Box.hxx>
#include <gp_Trsf.hxx>
#include <gp_Vec.hxx>

#include <nlohmann/json.hpp>

#include "DrawingInternal.h"
#include "sbr/doc/Document.h"
#include "sbr/draw/SheetCheck.h"

namespace sbr::draw::detail {
namespace {

std::string attribute(const doc::Object& o, const char* key) {
  const auto it = o.attributes.find(key);
  return it == o.attributes.end() ? std::string() : it->second;
}

struct Plan2d {
  gp_Trsf toLocal;
  explicit Plan2d(const gp_Ax3& frame) { toLocal.SetTransformation(frame); }
  gp_Pnt2d uv(const gp_Pnt& p) const {
    const gp_Pnt l = p.Transformed(toLocal);
    return gp_Pnt2d(l.X(), l.Y());
  }
};

Item segment(const gp_Pnt2d& a, const gp_Pnt2d& b) {
  Item i;
  i.kind = Item::Kind::Line;
  i.pen = Pen::Visible;
  i.points = {a, b};
  return i;
}

bool inScope(const doc::Document& document, const ViewSpec& spec, const doc::Object& o) {
  if (!spec.includeHidden && !document.isVisible(o.id)) return false;
  return spec.within.empty() || o.id == spec.within || document.isAncestor(spec.within, o.id);
}

// The roles whose joints a framing plan marks (horizontal members; not 根太・垂木).
const std::set<std::string>& jointRoles() {
  static const std::set<std::string> roles = {"sill",      "floor_girder", "rim_beam", "floor_beam",
                                              "eave_beam", "roof_beam",    "ridge",    "purlin"};
  return roles;
}

}  // namespace

std::set<std::string> floorFramingRolesMarked() { return jointRoles(); }

void addFloorFramingMarks(const doc::Document& document, const ViewSpec& spec, const std::set<doc::ObjectId>& drawn, View& view) {
  if (spec.kind != ViewKind::Plan || spec.pilePlan) return;
  const std::string& preset = spec.framingPreset;
  const double paper = spec.paperScale > 0 ? spec.paperScale : 100.0;
  const Plan2d proj(spec.frame);
  // D-12: the 基礎・土台伏図 names a 玄関's cut (the foundation plan's entrances): beside it, outside the building.
  if (preset == "foundation") {
    for (const doc::Object& root : document.objects()) {
      const auto stored = root.attributes.find("foundation_plan");
      if (stored == root.attributes.end() || !inScope(document, spec, root)) continue;
      const auto manifest = nlohmann::json::parse(stored->second, nullptr, false);
      if (!manifest.is_object() || !manifest.contains("entrances")) continue;
      const Bnd_Box all = document.worldBounds(root);
      if (all.IsVoid()) continue;
      const gp_Pnt middle((all.CornerMin().XYZ() + all.CornerMax().XYZ()) / 2);
      for (const auto& e : manifest.at("entrances")) {
        const gp_Pnt a(e.at("from")[0].get<double>(), e.at("from")[1].get<double>(), 0),
                     b(e.at("to")[0].get<double>(), e.at("to")[1].get<double>(), 0);
        gp_Vec along(a, b);
        if (along.Magnitude() < 1) continue;
        along.Normalize();
        gp_Vec out(-along.Y(), along.X(), 0);
        const gp_Pnt mid((a.XYZ() + b.XYZ()) / 2);
        if (gp_Vec(gp_Pnt(middle.X(), middle.Y(), 0), mid).Dot(out) < 0) out.Reverse();
        Item text;
        text.kind = Item::Kind::Text;
        text.pen = Pen::Text;
        text.height = 2.0;
        text.hAlign = std::abs(out.X()) > 0.5 ? (out.X() > 0 ? 0 : 2) : 1;
        text.vAlign = 1;
        text.text = "玄関：土台なし・立上り下げ";
        text.points = {proj.uv(mid.Translated(out * (6.0 * paper)))};
        view.items.push_back(std::move(text));
      }
    }
    return;
  }
  if (preset != "first_floor" && preset != "second_floor" && preset != "roof") return;
  // D-24: the 1階床伏図's sills and the columns on them.
  std::set<std::string> sillKeys;  // the sills outlined here (their joints are marked too)
  if (preset == "first_floor") {
    double sillTop = -1e300;
    int sills = 0;
    for (const doc::Object& o : document.objects()) {
      if (attribute(o, "kind") != "sill" || attribute(o, "display_only") == "true" || o.shape.IsNull() || !inScope(document, spec, o))
        continue;
      const Bnd_Box b = document.worldBounds(o);
      if (b.IsVoid()) continue;
      double x0, y0, z0, x1, y1, z1;
      b.Get(x0, y0, z0, x1, y1, z1);
      const gp_Pnt2d c00 = proj.uv(gp_Pnt(x0, y0, z1)), c10 = proj.uv(gp_Pnt(x1, y0, z1)), c11 = proj.uv(gp_Pnt(x1, y1, z1)),
                     c01 = proj.uv(gp_Pnt(x0, y1, z1));
      Item box;
      box.kind = Item::Kind::Polyline;
      box.pen = Pen::Visible;
      box.closed = true;
      box.points = {c00, c10, c11, c01};
      view.items.push_back(std::move(box));
      sillTop = std::max(sillTop, z1);
      if (const std::string key = attribute(o, "frame_key"); !key.empty()) sillKeys.insert(key);
      ++sills;
    }
    if (sills > 0) {
      view.symbols.insert("floor_plan_sill");
      // The columns standing on the sills (their feet within a storey's reach over the sill tops): the plans' symbols.
      for (const doc::Object& o : document.objects()) {
        const std::string kind = attribute(o, "kind");
        if ((kind != "column" && kind != "through_column") || o.shape.IsNull() || !inScope(document, spec, o)) continue;
        const Bnd_Box b = document.worldBounds(o);
        if (b.IsVoid()) continue;
        double x0, y0, z0, x1, y1, z1;
        b.Get(x0, y0, z0, x1, y1, z1);
        if (z0 < sillTop - 300.0 || z0 > sillTop + 300.0) continue;  // not a first-storey column on a sill
        const gp_Pnt2d c00 = proj.uv(gp_Pnt(x0, y0, z0)), c10 = proj.uv(gp_Pnt(x1, y0, z0)), c11 = proj.uv(gp_Pnt(x1, y1, z0)),
                       c01 = proj.uv(gp_Pnt(x0, y1, z0));
        for (const auto& [p, q] : {std::pair{c00, c10}, std::pair{c10, c11}, std::pair{c11, c01}, std::pair{c01, c00},
                                   std::pair{c00, c11}, std::pair{c01, c10}})
          view.items.push_back(segment(p, q));
        if (kind == "through_column") {
          Item ring;
          ring.kind = Item::Kind::Arc;
          ring.pen = Pen::Visible;
          ring.centre = proj.uv(gp_Pnt((x0 + x1) / 2, (y0 + y1) / 2, z0));
          ring.radius = 0.5 * std::hypot(x1 - x0, y1 - y0) * 1.08;
          ring.start = 0;
          ring.sweep = 2 * std::acos(-1.0);
          view.items.push_back(std::move(ring));
          view.symbols.insert("through_column");
        } else {
          view.symbols.insert("column_cut");
        }
      }
    }
  }
  // D-18: the joints of the horizontal members drawn here (or outlined: the 1階床伏図's sills).
  std::map<std::string, const doc::Object*> members;  // frame key -> member
  for (const doc::Object& o : document.objects()) {
    if (attribute(o, "display_only") == "true") continue;
    const std::string key = attribute(o, "frame_key");
    if (key.empty() || !jointRoles().count(attribute(o, "kind"))) continue;
    if (!drawn.count(o.id) && !sillKeys.count(key)) continue;
    members[key] = &o;
  }
  if (members.empty()) return;
  int marked = 0;
  for (const doc::Object& o : document.objects()) {
    if (attribute(o, "kind") != "joint" || !inScope(document, spec, o)) continue;
    const std::string key = attribute(o, "frame_key");
    const auto at = key.find("/joint/");
    if (at == std::string::npos) continue;
    const std::string owner = key.substr(0, at);
    // the member is keyed as the joint's prefix, or (a member cut into pieces: by floor openings) starts with it
    const doc::Object* member = nullptr;
    if (const auto it = members.find(owner); it != members.end()) member = it->second;
    for (auto it = members.lower_bound(owner + "/"); !member && it != members.end() && it->first.rfind(owner + "/", 0) == 0; ++it)
      member = it->second;
    if (!member) continue;
    const Bnd_Box jb = document.worldBounds(o), mb = document.worldBounds(*member);
    if (jb.IsVoid() || mb.IsVoid()) continue;
    double x0, y0, z0, x1, y1, z1, mx0, my0, mz0, mx1, my1, mz1;
    jb.Get(x0, y0, z0, x1, y1, z1);
    mb.Get(mx0, my0, mz0, mx1, my1, mz1);
    const bool alongX = mx1 - mx0 >= my1 - my0;
    // the joint on the member's centre line, at its top
    const gp_Pnt centre(alongX ? (x0 + x1) / 2 : (mx0 + mx1) / 2, alongX ? (my0 + my1) / 2 : (y0 + y1) / 2, mz1);
    const gp_Pnt2d c = proj.uv(centre);
    const gp_Vec2d side = alongX ? gp_Vec2d(0, 1) : gp_Vec2d(-1, 0);
    const double half = 0.5 * (alongX ? my1 - my0 : mx1 - mx0);
    const double s = 1.2 * paper, gap = half + 60;
    const gp_Pnt2d tip = c.Translated(side * gap), back = tip.Translated(side * (2 * s));
    const gp_Vec2d across(side.Y(), -side.X());
    Item mark;
    mark.kind = Item::Kind::Polyline;
    mark.pen = Pen::Visible;
    mark.closed = true;
    mark.points = {tip, back.Translated(across * s), back.Translated(-across * s)};
    view.items.push_back(std::move(mark));
    ++marked;
  }
  if (marked > 0) view.symbols.insert("member_joint");
}

void addPassageMarks(std::vector<Item> marks, const ViewSpec& spec, View& view) {
  const double sp = spec.paperScale > 0 ? spec.paperScale : 100.0;
  std::vector<Item> bars;
  for (Item& i : marks) {
    if (i.kind != Item::Kind::Text) {
      bars.push_back(i);
      view.items.push_back(std::move(i));
      continue;
    }
    // the two bars before it: the passage's middle and its direction along the stem
    if (bars.size() < 2 || i.points.empty()) {
      view.items.push_back(std::move(i));
      continue;
    }
    const Item& a = bars[bars.size() - 2];
    const Item& b = bars[bars.size() - 1];
    bars.clear();
    const gp_Pnt2d ma((a.points[0].XY() + a.points[1].XY()) / 2), mb((b.points[0].XY() + b.points[1].XY()) / 2);
    const gp_Pnt2d c((ma.XY() + mb.XY()) / 2);
    gp_Vec2d along(ma, mb);
    if (along.Magnitude() < 1e-9) {
      view.items.push_back(std::move(i));
      continue;
    }
    along.Normalize();
    const gp_Pnt2d at = i.points[0];
    std::vector<Item> tries;
    const gp_Vec2d out(c, at);  // from the stem's middle to the words' point
    for (double away : {1.0, 2.5, 4.0})
      for (int side = 0; side < 2; ++side)
        for (double shift : {0.0, 1.0, -1.0, 2.0, -2.0, 3.0, -3.0}) {
          Item t = i;
          gp_Pnt2d p = c.Translated(out * away);
          if (side == 1) {
            p = c.Translated(-out * away);
            t.hAlign = i.hAlign == 1 ? 1 : 2 - i.hAlign;
            t.vAlign = i.vAlign == 1 ? 1 : 2 - i.vAlign;
          }
          t.points = {p.Translated(along * (shift * 4.0 * sp))};
          tries.push_back(std::move(t));
        }
    Item chosen = i;
    for (const Item& t : tries)
      if (textIsClear(t, view.items, sp, 0.3)) {
        chosen = t;
        break;
      }
    view.items.push_back(std::move(chosen));
  }
}

}  // namespace sbr::draw::detail
