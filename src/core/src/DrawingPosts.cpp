// Lane posts (docs/lanes/posts.md, docs/453 D-5・D-15・D-16): what the framing drawings say about the posts besides the
// members of their own tag.
// - D-5: a second-storey column with no first-storey column under it stands on a beam (the frame marks it
//   upper_column_on_beam, and the beams under it carries_column). The 2階床伏図 draws it (its square, the words 上階柱)
//   and names the beam under it 受け梁; a 軸組図 seeing it says 上階柱 at its foot and 受け梁 under the beam.
// - D-15: a 軸組図 draws a through column (通し柱) as one member past the 胴差・床梁 (they frame into its sides): its two
//   sides drawn on across the beams' band, so it does not read as a pair of 管柱 (the plans ring it: docs/327).
// - D-16: the 床伏図 name the members reaching out under a balcony or a bay window (跳ね出し梁・持ち出し材), from the frame's
//   attribute overhang_of (the part they carry).
#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <string>
#include <vector>

#include <Bnd_Box.hxx>
#include <gp_Trsf.hxx>
#include <gp_Vec.hxx>

#include "DrawingInternal.h"
#include "sbr/FrameLine.h"  // lane outerface1: by the line a timber belongs to
#include "sbr/doc/Document.h"

namespace sbr::draw::detail {
namespace {

std::string attribute(const doc::Object& o, const char* key) {
  const auto it = o.attributes.find(key);
  return it == o.attributes.end() ? std::string() : it->second;
}

bool inScope(const doc::Document& document, const ViewSpec& spec, const doc::Object& o) {
  if (!spec.includeHidden && !document.isVisible(o.id)) return false;
  return spec.within.empty() || o.id == spec.within || document.isAncestor(spec.within, o.id);
}

Item words(const gp_Pnt2d& at, const std::string& s, double height, int h, int v) {
  Item i;
  i.kind = Item::Kind::Text;
  i.pen = Pen::Text;
  i.points = {at};
  i.text = s;
  i.height = height;
  i.hAlign = h;
  i.vAlign = v;
  return i;
}

Item segment(const gp_Pnt2d& a, const gp_Pnt2d& b) {
  Item i;
  i.kind = Item::Kind::Line;
  i.pen = Pen::Visible;
  i.points = {a, b};
  return i;
}

struct Box {
  double x0, y0, z0, x1, y1, z1;
};
std::optional<Box> boxOf(const doc::Document& document, const doc::Object& o) {
  if (o.shape.IsNull()) return std::nullopt;
  const Bnd_Box b = construction::lineBounds(document, o);
  if (b.IsVoid()) return std::nullopt;
  Box r{};
  b.Get(r.x0, r.y0, r.z0, r.x1, r.y1, r.z1);
  return r;
}

bool column(const std::string& kind) { return kind == "column" || kind == "through_column"; }

// Lane drawreview5: the 受け梁 told alike on the 伏図 and the 軸組図. A beam the frame marks (carries_column) that only stops at
// the column's foot (a 小梁 framed into the beam it stands on) is no 受け梁 while another runs on under the foot.
struct Carrier {
  const doc::Object* o;
  Box box;
};
bool underFoot(const Box& beam, const Box& post) {
  const double x = (post.x0 + post.x1) / 2, y = (post.y0 + post.y1) / 2;
  return x >= beam.x0 - 1 && x <= beam.x1 + 1 && y >= beam.y0 - 1 && y <= beam.y1 + 1 && std::abs(beam.z1 - post.z0) < 2;
}
bool runsOnUnder(const Box& beam, const Box& post) {
  if (!underFoot(beam, post)) return false;
  const bool alongX = beam.x1 - beam.x0 >= beam.y1 - beam.y0;
  return alongX ? beam.x0 < post.x0 - 5 && beam.x1 > post.x1 + 5 : beam.y0 < post.y0 - 5 && beam.y1 > post.y1 + 5;
}
bool carries(const Carrier& beam, const Box& post, const std::vector<Carrier>& all) {
  return runsOnUnder(beam.box, post) ||
         (underFoot(beam.box, post) && std::none_of(all.begin(), all.end(), [&](const Carrier& c) { return runsOnUnder(c.box, post); }));
}
std::vector<Carrier> carriersOf(const doc::Document& document, const ViewSpec& spec) {
  std::vector<Carrier> out;
  for (const doc::Object& o : document.objects())
    if (!attribute(o, "carries_column").empty() && !column(attribute(o, "kind")) && inScope(document, spec, o))
      if (const auto b = boxOf(document, o)) out.push_back({&o, *b});
  return out;
}
// The uprights beside an opening (窓柱・戸の柱) on a 胴差 or a floor beam with no column under them: left without the marks on
// purpose (ConstructionFrame.cpp upperColumnsOnBeams, the owner's rule), so the drawing says so.
std::vector<Box> openingPostsOnBeams(const doc::Document& document, const ViewSpec& spec) {
  std::vector<Box> posts, columns, beams, out;
  for (const doc::Object& o : document.objects()) {
    const std::string kind = attribute(o, "kind");
    const bool beam = kind == "rim_beam" || kind == "floor_beam";
    if ((!beam && !column(kind)) || !inScope(document, spec, o)) continue;
    const auto b = boxOf(document, o);
    if (!b) continue;
    (beam ? beams : columns).push_back(*b);
    if (!beam && !attribute(o, "opening_post").empty() && attribute(o, "upper_column_on_beam").empty()) posts.push_back(*b);
  }
  for (const Box& p : posts) {
    const auto below = [&](const Box& c) {
      return std::abs(c.x0 + c.x1 - p.x0 - p.x1) < 2 && std::abs(c.y0 + c.y1 - p.y0 - p.y1) < 2 && c.z1 <= p.z0 + 1 && c.z1 >= p.z0 - 800;
    };
    if (std::any_of(beams.begin(), beams.end(), [&](const Box& b) { return underFoot(b, p); }) && std::none_of(columns.begin(), columns.end(), below))
      out.push_back(p);
  }
  return out;
}

}  // namespace

void addPostMarks(const doc::Document& document, const ViewSpec& spec, View& view) {
  gp_Trsf toLocal;
  toLocal.SetTransformation(spec.frame);
  const auto local = [&](const gp_Pnt& p) { return p.Transformed(toLocal); };
  const auto uv = [&](const gp_Pnt& p) {
    const gp_Pnt l = local(p);
    return gp_Pnt2d(l.X(), l.Y());
  };
  const double paper = spec.paperScale > 0 ? spec.paperScale : 100.0;
  // The 2階床伏図: the upper columns on beams, and the 受け梁 under them.
  if (spec.kind == ViewKind::Plan && spec.framingPreset == "second_floor") {
    const std::vector<Carrier> carriers = carriersOf(document, spec);
    std::vector<Box> uppers;
    for (const doc::Object& o : document.objects()) {
      if (!column(attribute(o, "kind")) || attribute(o, "upper_column_on_beam").empty() || !inScope(document, spec, o)) continue;
      const auto b = boxOf(document, o);
      if (!b) continue;
      const gp_Pnt2d c00 = uv(gp_Pnt(b->x0, b->y0, b->z0)), c10 = uv(gp_Pnt(b->x1, b->y0, b->z0)),
                     c11 = uv(gp_Pnt(b->x1, b->y1, b->z0)), c01 = uv(gp_Pnt(b->x0, b->y1, b->z0));
      // Lane structdraw: drawn as every column of the storey above (a double square, S3 の凡例「2階柱」) by
      // addStructureColumnMarks; its beam is the 受け梁 (the thick line below).
      (void)c00, (void)c10, (void)c11, (void)c01;
      // Lane structdraw (A-4): no words by it (the legend names the symbol; the words floated in the bays).
      view.symbols.insert("upper_column");
      uppers.push_back(*b);
    }
    for (const Carrier& carrier : carriers) {
      const Box* b = &carrier.box;
      if (std::any_of(uppers.begin(), uppers.end(), [&](const Box& p) { return underFoot(*b, p); }) &&
          std::none_of(uppers.begin(), uppers.end(), [&](const Box& p) { return carries(carrier, p, carriers); }))
        continue;  // lane drawreview5
      const gp_Pnt2d a = uv(gp_Pnt(b->x0, b->y0, b->z1)), c = uv(gp_Pnt(b->x1, b->y1, b->z1));
      const gp_Pnt2d mid((a.X() + c.X()) / 2, (a.Y() + c.Y()) / 2);
      const bool alongU = std::abs(c.X() - a.X()) >= std::abs(c.Y() - a.Y());
      // Lane structdraw (A-4): the beam itself marked, a thick line along its middle (words beside it read as another
      // member's), told in the legend.
      Item thick;
      thick.kind = Item::Kind::Line;
      thick.pen = Pen::Cut;
      thick.points = alongU ? std::vector<gp_Pnt2d>{gp_Pnt2d(std::min(a.X(), c.X()), mid.Y()), gp_Pnt2d(std::max(a.X(), c.X()), mid.Y())}
                            : std::vector<gp_Pnt2d>{gp_Pnt2d(mid.X(), std::min(a.Y(), c.Y())), gp_Pnt2d(mid.X(), std::max(a.Y(), c.Y()))};
      view.items.push_back(std::move(thick));
      view.symbols.insert("upper_column");
    }
    if (const auto left = openingPostsOnBeams(document, spec); !left.empty())  // lane drawreview5
      view.calculationNotes.push_back("「受け梁」の太線は、窓・戸の脇の2階の柱（窓柱・戸の柱）を数えずに付けた。下に1階の柱が無い窓柱・戸の柱が " +
                                      std::to_string(left.size()) + " 本あり、梁の断面を確かめる時は、それを受ける梁も見る。");
  }
  // D-16: the members reaching out (the floor framing plans).
  if (spec.kind == ViewKind::Plan && (spec.framingPreset == "first_floor" || spec.framingPreset == "second_floor")) {
    struct Told {
      gp_Pnt2d at;
      std::string words;
      gp_Pnt2d target;  // lane drawreview6: on the member, for the leader (it ended on the bare paper by its corner)
    };
    std::map<std::string, Told> told;  // one word per part carried
    for (const doc::Object& o : document.objects()) {
      const std::string of = attribute(o, "overhang_of"), what = attribute(o, "overhang_member");
      if (of.empty() || what.empty() || !inScope(document, spec, o)) continue;
      if (std::find(spec.tags.begin(), spec.tags.end(), o.layer) == spec.tags.end() && !spec.tags.empty()) continue;
      const auto b = boxOf(document, o);
      if (!b) continue;
      const gp_Pnt2d a = uv(gp_Pnt(b->x0, b->y0, b->z1)), c = uv(gp_Pnt(b->x1, b->y1, b->z1));
      const std::string key = of + "|" + what;
      if (told.count(key)) continue;
      // Lane sitefix2 (B-14): on the construction set's sheet its point is the part reaching out, not the long beam's corner.
      gp_Pnt2d target((a.X() + c.X()) / 2, (a.Y() + c.Y()) / 2);
      bool onIt = false;
      if (const doc::Object* part = document.find(of))
        if (const auto p = boxOf(document, *part)) {
          const double rx0 = std::max(b->x0, p->x0), ry0 = std::max(b->y0, p->y0), rx1 = std::min(b->x1, p->x1), ry1 = std::min(b->y1, p->y1);
          if (rx0 < rx1 && ry0 < ry1) {
            target = uv(gp_Pnt((rx0 + rx1) / 2, (ry0 + ry1) / 2, b->z1));
            onIt = spec.workInFull;
          }
        }
      told[key] = {onIt ? target : gp_Pnt2d(std::max(a.X(), c.X()) + 1.5 * paper, std::max(a.Y(), c.Y()) + 1.5 * paper), what, target};
    }
    for (const auto& [key, at] : told) {
      view.bracingMarks.push_back({at.at, at.words, 2.5});  // lane drawcheck: 2.5 mm (was 1.8)
      view.bracingMarks.back().target = at.target;
    }
  }
  // A 軸組図 (a section with member labels, seeing a thin slice along one grid line).
  if (spec.kind != ViewKind::Section || !spec.memberLabels || spec.sectionDepth <= 0) return;
  const double near = spec.sectionDepth;  // in front of the plane (the slice it sees)
  const auto seen = [&](const Box& b) {
    const gp_Pnt c((b.x0 + b.x1) / 2, (b.y0 + b.y1) / 2, (b.z0 + b.z1) / 2);
    const double d = local(c).Z();
    return d <= 1.0 && d >= -near;
  };
  const std::vector<Carrier> carriers = carriersOf(document, spec);
  const auto left = openingPostsOnBeams(document, spec);
  if (const auto n = std::count_if(left.begin(), left.end(), seen); n > 0)  // lane drawreview5
    view.calculationNotes.push_back("「上階柱」「受け梁」の印は、窓・戸の脇の2階の柱（窓柱・戸の柱）には付けていない。この図では " + std::to_string(n) +
                                    " 本が、下に1階の柱が無く、胴差・床梁に立つ。");
  std::vector<Box> beams;  // the level members the band is made of
  for (const doc::Object& o : document.objects()) {
    const std::string kind = attribute(o, "kind");
    if ((kind != "rim_beam" && kind != "floor_beam" && kind != "eave_beam") || !inScope(document, spec, o)) continue;
    if (const auto b = boxOf(document, o); b && seen(*b)) beams.push_back(*b);
  }
  for (const doc::Object& o : document.objects()) {
    const std::string kind = attribute(o, "kind");
    if (!column(kind) || !inScope(document, spec, o)) continue;
    const auto b = boxOf(document, o);
    if (!b || !seen(*b)) continue;
    const gp_Pnt mid((b->x0 + b->x1) / 2, (b->y0 + b->y1) / 2, b->z0);
    // D-15: the through column's sides drawn on across the beams that frame into it.
    if (kind == "through_column") {
      // its sides on this view: the extreme u of its box's corners
      double u0 = 1e300, u1 = -1e300;
      for (double x : {b->x0, b->x1})
        for (double y : {b->y0, b->y1}) {
          const double u = uv(gp_Pnt(x, y, b->z0)).X();
          u0 = std::min(u0, u), u1 = std::max(u1, u);
        }
      bool any = false;
      for (const auto& beam : beams) {
        // a beam at this column (its plan box touches the column's): the band it makes across it
        if (beam.x1 < b->x0 - 1 || beam.x0 > b->x1 + 1 || beam.y1 < b->y0 - 1 || beam.y0 > b->y1 + 1) continue;
        if (beam.z1 >= b->z1 - 1 || beam.z0 <= b->z0 + 1) continue;  // its top (桁) or below its foot: not across it
        const double v0 = uv(gp_Pnt(mid.X(), mid.Y(), beam.z0)).Y(), v1 = uv(gp_Pnt(mid.X(), mid.Y(), beam.z1)).Y();
        view.items.push_back(segment(gp_Pnt2d(u0, v0), gp_Pnt2d(u0, v1)));
        view.items.push_back(segment(gp_Pnt2d(u1, v0), gp_Pnt2d(u1, v1)));
        any = true;
      }
      if (any) view.symbols.insert("through_column_elevation");
      continue;
    }
    if (attribute(o, "upper_column_on_beam").empty()) continue;
    // D-5: 上階柱 at its foot, 受け梁 under the beam it stands on.
    const gp_Pnt2d foot = uv(mid);
    view.bracingMarks.push_back(View::BracingMark::led(gp_Pnt2d(foot.X() + 1.2 * paper, foot.Y() + 3.0 * paper), foot, "上階柱", 2.5));  // lane drawcheck: 2.5 mm (was 1.8)
    // Lane drawreview5: the same beam as the 2階床伏図's thick line, also when it crosses this line (its cut end is seen).
    double under = foot.Y(), aside = 1.5 * paper;
    for (const Carrier& c : carriers) {
      if (!carries(c, *b, carriers)) continue;
      const gp_Pnt2d p = uv(gp_Pnt(c.box.x0, c.box.y0, c.box.z0)), q = uv(gp_Pnt(c.box.x1, c.box.y1, c.box.z0));
      if (p.Y() < under) under = p.Y(), aside = std::min(1.5 * paper, std::max(0.0, std::max(p.X(), q.X()) - foot.X()));
    }
    if (under == foot.Y())  // (none marked)
      for (const auto& beam : beams)
        if (underFoot(beam, *b)) under = std::min(under, uv(gp_Pnt(mid.X(), mid.Y(), beam.z0)).Y());
    if (!spec.workInFull) view.bracingMarks.push_back(View::BracingMark::led(gp_Pnt2d(foot.X() + 1.2 * paper, under - 1.5 * paper), gp_Pnt2d(foot.X(), under), "受け梁", 2.5));
    else view.bracingMarks.push_back(View::BracingMark::led(gp_Pnt2d(foot.X() + 6.0 * paper, under - 3.0 * paper),
                                                            gp_Pnt2d(foot.X() + aside, under), "受け梁", 2.5));  // lane drawpolish3: on the beam's lower line, off the grid line
    // (lane drawpolish4: not the plan's legend on the construction set: the thick line of a 軸組図 is the floor's boards)
    if (!spec.workInFull) view.symbols.insert("upper_column");
  }
}

}  // namespace sbr::draw::detail
