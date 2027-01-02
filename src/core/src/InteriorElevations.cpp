// docs/lanes/kanabakari.md (A6-6, stage 2): the 展開図 of the drawing set, from the model: the four walls of a room seen
// from inside it, a, b, c, d (looking at the plan's top, right, bottom, left: 作成基準 3.1 (6) 3), 資料 (13)).
#include "sbr/doc/SectionDetails.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <map>
#include <set>

#include <Bnd_Box.hxx>

#include "sbr/doc/Document.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SlopedCeiling.h"  // lane nobori4
#include "InteriorRooms.h"
#include "sbr/doc/Fixtures.h"            // lane interior1

namespace sbr::doc {
using ElevationRoom = interior::Room;
namespace {
using Room = ElevationRoom;

constexpr double kBeside = 250.0;  // how much of the walls, floor and ceiling round the room is drawn
const char* const kLetters[4] = {"a", "b", "c", "d"};
// The way each looks, in plan: a the plan's top (+Y), b its right (+X), c its bottom, d its left.
const double kLook[4][2] = {{0, 1}, {1, 0}, {0, -1}, {-1, 0}};

std::string kindOf(const Object& o) {
  const auto k = o.attributes.find("kind");
  return k == o.attributes.end() ? std::string() : k->second;
}

std::string mm(double v) {
  char text[32];
  std::snprintf(text, sizeof text, "%.0f", v);
  std::string d = text;
  const std::size_t first = !d.empty() && d[0] == '-' ? 1 : 0;
  for (int i = static_cast<int>(d.size()) - 3; i > static_cast<int>(first); i -= 3) d.insert(static_cast<std::size_t>(i), ",");
  return d;
}

bool inOutline(const std::vector<gp_Pnt>& outline, double x, double y) {
  bool in = false;
  for (std::size_t i = 0, j = outline.size() - 1; i < outline.size(); j = i++) {
    const gp_Pnt& a = outline[i];
    const gp_Pnt& b = outline[j];
    if ((a.Y() > y) != (b.Y() > y) && x < (b.X() - a.X()) * (y - a.Y()) / (b.Y() - a.Y()) + a.X()) in = !in;
  }
  return in;
}

draw::Item textItem(const gp_Pnt2d& at, const std::string& words, double height) {
  draw::Item i;
  i.kind = draw::Item::Kind::Text;
  i.pen = draw::Pen::Text;
  i.points = {at};
  i.text = words;
  i.height = height;
  i.hAlign = 1;
  i.vAlign = 1;
  return i;
}

// Lane nobori4: the room's sloped ceiling as the views need it: drawn up to its highest (the model's board is seen cut along
// the walls), its height given as the average.
void takeSlopedCeiling(const Document& document, Room& r) {
  if (!r.finish.slopedCeiling) return;
  r.sloped = slopedCeiling(document, r.info, r.finish);
  if (!r.sloped) return;
  r.ceiling = r.sloped->floorZ + r.sloped->average;
  r.top = r.sloped->floorZ + r.sloped->highest + 10.0;
}

std::vector<FloorLevel> floorLevels(const Document& document) {
  std::vector<FloorLevel> out;
  for (const FloorLevel& l : document.settings().levels)
    if (isFloorLevelName(l.name)) out.push_back(l);
  std::sort(out.begin(), out.end(), [](const FloorLevel& a, const FloorLevel& b) { return a.elevation < b.elevation; });
  return out;
}

std::optional<Room> readRoom(const Document& document, const RoomInfo& info) {
  Room r;
  r.info = info;
  r.inner = info.inner.size() >= 3;
  r.outline = r.inner ? info.inner : info.centre;
  if (r.outline.size() < 3) return std::nullopt;
  r.floor = info.at.Z();
  double next = 1e300;
  const auto levels = floorLevels(document);
  for (std::size_t i = 0; i < levels.size(); ++i) {
    const double above = i + 1 < levels.size() ? levels[i + 1].elevation : 1e300;
    if (info.at.Z() < levels[i].elevation - 1.0 || info.at.Z() >= above - 1.0) continue;
    r.floor = levels[i].elevation;
    r.level = levels[i].name;
    next = above;
  }
  if (const Object* marker = document.find(info.id)) r.finish = roomFinishOf(*marker);
  if (r.finish.floorOffset) r.floor += *r.finish.floorOffset;
  for (const Object& o : document.objects()) {
    if (kindOf(o) != "ceiling" || o.shape.IsNull() || !document.isVisible(o.id)) continue;
    const auto room = o.attributes.find("room");
    if (room == o.attributes.end() || room->second != info.id) continue;
    double x0, y0, z0, x1, y1, z1;
    document.worldBounds(o).Get(x0, y0, z0, x1, y1, z1);
    r.ceiling = z0;
    r.board = true;
  }
  if (!r.ceiling && r.finish.ceilingHeight > 0) r.ceiling = r.floor + r.finish.ceilingHeight;
  if (r.ceiling) {
    r.top = *r.ceiling;
  } else {
    // No ceiling in the model: up to the top of the room's walls (under the next storey's floor at most).
    double top = r.floor;
    for (const ObjectId& id : info.walls) {
      const Object* w = document.find(id);
      if (!w || w->shape.IsNull()) continue;
      double x0, y0, z0, x1, y1, z1;
      document.worldBounds(*w).Get(x0, y0, z0, x1, y1, z1);
      top = std::max(top, z1);
    }
    r.top = std::min(top, next);
    if (r.top < r.floor + 500.0) r.top = r.floor + 500.0;
  }
  takeSlopedCeiling(document, r);  // lane nobori4: a sloped ceiling's average and highest instead
  return r;
}

// The rooms asked for, in the order asked (those still rooms of the model).
std::vector<Room> roomsAsked(const Document& document) {
  std::vector<Room> out;
  const DetailDrawings asked = detailDrawingsOf(document);
  if (asked.elevationRooms.empty()) return out;
  const auto all = Modeler::roomsIn(document);
  for (const ObjectId& id : asked.elevationRooms)
    for (const RoomInfo& info : all)
      if (info.id == id)
        if (auto r = readRoom(document, info)) out.push_back(std::move(*r));
  return out;
}

void move(draw::View& view, double du, double dv) {
  const auto shift = [&](gp_Pnt2d& p) { p.SetCoord(p.X() + du, p.Y() + dv); };
  for (draw::Item& i : view.items) {
    for (gp_Pnt2d& p : i.points) shift(p);
    for (auto& hole : i.holes)
      for (gp_Pnt2d& p : hole) shift(p);
    shift(i.centre);
    shift(i.labelAnchor);
  }
  for (auto& d : view.dimensions) {
    shift(d.a);
    shift(d.b);
  }
  for (auto& m : view.members) {
    shift(m.at);
    for (auto& p : m.body) shift(p);
  }
  for (auto& m : view.bracingMarks) shift(m.at);
  for (auto& b : view.blanks) {
    shift(b.first);
    shift(b.second);
  }
}

// An opening of the room's walls as one of the four views sees it.
struct Seen {
  double u0 = 0, u1 = 0;  // its edges across the view
  double bottom = 0, height = 0;
  std::string name;
  double dropLeft = 0, dropRight = 0;  // lane slopewin1: of its top edge, as seen here
  OpeningShape shape() const { return {u1 - u0, height, dropLeft, dropRight}; }
};

struct Made {
  draw::View view;
  double u0 = 0, u1 = 0;  // the room's extent across the view
  std::vector<Seen> openings;
  bool hoods = false;  // lane housefix2
};

// One of the four: the model cut through the room's marker, looking `k`'s way, as far as the room's far wall face.
Result<Made> lookAt(const Document& document, const Room& r, int k, double scale) {
  using R = Result<Made>;
  const gp_Vec look(kLook[k][0], kLook[k][1], 0);
  const gp_Pnt c(r.info.at.X(), r.info.at.Y(), 0);
  draw::ViewSpec spec = draw::sectionView(c, gp_Dir(-look));
  spec.paperScale = scale;
  spec.hatchScale = scale;
  spec.annotations = false;
  spec.grid = false;
  spec.levels = false;
  const gp_Vec right(spec.frame.XDirection());
  double u0 = 1e300, u1 = -1e300, far = 0.0;
  for (const gp_Pnt& p : r.outline) {
    const gp_Vec d(c, gp_Pnt(p.X(), p.Y(), 0));
    u0 = std::min(u0, d.Dot(right));
    u1 = std::max(u1, d.Dot(right));
    far = std::max(far, d.Dot(look));
  }
  spec.sectionDepth = far + 40.0;  // to just past the far wall's face: its openings' edges are seen
  spec.window = std::array<double, 4>{u0 - kBeside, r.floor - kBeside, u1 + kBeside, r.top + kBeside};
  auto view = draw::makeView(document, spec);
  if (!view) return R::failure(view.error());
  Made out;
  out.view = std::move(*view);
  out.u0 = u0;
  out.u1 = u1;
  // Lane plainplan1: the room's inner outline thick, what the walls and the floors are made of off the drawing.
  {
    std::vector<gp_Pnt2d> outline{gp_Pnt2d(u0, r.floor), gp_Pnt2d(u1, r.floor)};
    if (r.sloped) {
      const auto at = [&](double u) {
        const gp_Pnt p = c.Translated(right * std::clamp(u, u0 + 0.5, u1 - 0.5) + look * (far - 0.5));
        return slopedCeilingZ(*r.sloped, p.X(), p.Y()).value_or(r.top);
      };
      const int n = std::max(1, static_cast<int>((u1 - u0) / 100.0));
      for (int i = n; i >= 0; --i) outline.push_back(gp_Pnt2d(u0 + (u1 - u0) * i / n, at(u0 + (u1 - u0) * i / n)));
    } else {
      outline.push_back(gp_Pnt2d(u1, r.top)), outline.push_back(gp_Pnt2d(u0, r.top));
    }
    interior::faceOnly(out.view, outline, {});
  }
  // ... and its fixtures, plain, the nearer before the farther.
  {
    struct Body {
      std::string kind;
      interior::FixtureSide side;
      double u0, u1, z0, z1, d0;
    };
    std::vector<Body> bodies;
    for (const FixtureInfo& f : fixturesIn(document)) {
      if (!f.product || f.product->height <= 0 || f.kind == "unit_bath" || std::abs(f.position.Z() - r.floor) > 700.0 || !inOutline(r.outline, f.position.X(), f.position.Y())) continue;
      Body b{f.kind, interior::FixtureSide::Front, 1e300, -1e300, f.position.Z(), f.position.Z() + f.product->height, 1e300};
      double d1 = -1e300;
      for (const gp_Pnt& p : f.outline()) {
        const gp_Vec d(c, gp_Pnt(p.X(), p.Y(), 0));
        b.u0 = std::min(b.u0, d.Dot(right)), b.u1 = std::max(b.u1, d.Dot(right));
        b.d0 = std::min(b.d0, d.Dot(look)), d1 = std::max(d1, d.Dot(look));
      }
      if (d1 < 1.0) continue;  // behind the marker
      const gp_Vec faces(f.front);
      b.side = faces.Dot(look) < -0.7 ? interior::FixtureSide::Front : faces.Dot(look) > 0.7 ? interior::FixtureSide::Back
               : faces.Dot(right) > 0 ? interior::FixtureSide::BackLeft : interior::FixtureSide::BackRight;
      bodies.push_back(std::move(b));
    }
    for (const Body& b : bodies)
      for (const auto& run : interior::fixtureFace(b.kind, b.side, b.u1 - b.u0, b.z1 - b.z0))
        for (std::size_t i = 0; i + 1 < run.size(); ++i) {
          std::vector<std::pair<gp_Pnt2d, gp_Pnt2d>> parts{{gp_Pnt2d(b.u0 + run[i].X(), b.z0 + run[i].Y()), gp_Pnt2d(b.u0 + run[i + 1].X(), b.z0 + run[i + 1].Y())}};
          for (const Body& n : bodies) {
            if (&n == &b || n.d0 > b.d0 - 1.0) continue;
            std::vector<std::pair<gp_Pnt2d, gp_Pnt2d>> left;
            for (const auto& p : parts)
              for (const auto& q : interior::partsOf(p.first, p.second, {gp_Pnt2d(n.u0, n.z0 - 1), gp_Pnt2d(n.u1, n.z0 - 1), gp_Pnt2d(n.u1, n.z1), gp_Pnt2d(n.u0, n.z1)}, false)) left.push_back(q);
            parts = std::move(left);
          }
          for (const auto& p : parts) {
            draw::Item line;
            line.kind = draw::Item::Kind::Line;
            line.pen = draw::Pen::Visible;
            line.width = 0.13;
            line.points = {p.first, p.second};
            out.view.items.push_back(std::move(line));
          }
        }
  }
  // The openings of the room's walls that face this way, beyond the marker.
  for (const ObjectId& id : r.info.walls) {
    const auto made = Modeler::openingsIn(document, id);
    if (!made) continue;
    for (const auto& o : *made) {
      if (std::abs(gp_Vec(o.normal).Dot(look)) < 0.7) continue;
      const gp_Vec d(c, gp_Pnt(o.center.X(), o.center.Y(), 0));
      if (d.Dot(look) <= 0) continue;
      const double u = d.Dot(right);
      if (u + o.width / 2 < u0 || u - o.width / 2 > u1) continue;
      if (o.bottom + o.height < r.floor || o.bottom > r.top) continue;
      out.openings.push_back({u - o.width / 2, u + o.width / 2, o.bottom, o.height, o.name});
      if (o.shape().raked()) {  // lane slopewin1: its left and right as seen here
        const bool same = gp_Vec(gp::DZ().Crossed(o.normal)).Dot(right) > 0;
        out.openings.back().dropLeft = same ? o.dropLeft : o.dropRight;
        out.openings.back().dropRight = same ? o.dropRight : o.dropLeft;
      }
    }
  }
  std::sort(out.openings.begin(), out.openings.end(), [](const Seen& a, const Seen& b) { return a.u0 < b.u0; });
  // Lane housefix2: the range hood on this wall (the nearest to it of the four): the plan had it, its elevation did not. Its
  // size is not given: its middle is marked, with its name.
  for (const Modeler::DeviceInfo& d : Modeler::devicesIn(document)) {
    if (d.kind != "range_hood" || d.position.Z() < r.floor || d.position.Z() > r.top || !document.isVisible(d.id)) continue;
    if (interior::nearestSide(r.outline, d.position.X(), d.position.Y()) != k) continue;  // not in the room, or another wall's
    const double u = gp_Vec(c, gp_Pnt(d.position.X(), d.position.Y(), 0)).Dot(right), z = d.position.Z(), arm = 2.0 * scale;
    for (const auto& [du, dz] : {std::pair{arm, 0.0}, std::pair{0.0, arm}}) {
      draw::Item cross;
      cross.kind = draw::Item::Kind::Line;
      cross.pen = draw::Pen::Visible;
      cross.points = {gp_Pnt2d(u - du, z - dz), gp_Pnt2d(u + du, z + dz)};
      out.view.items.push_back(std::move(cross));
    }
    out.view.items.push_back(textItem(gp_Pnt2d(u, z + arm + 2.0 * scale), "レンジフード H=" + mm(z - r.floor), 2.5));
    out.hoods = true;
  }
  return out;
}

InteriorElevationDrawing drawingOf(const Document& document, const Room& r, const std::string& name, double scale) {
  InteriorElevationDrawing out;
  out.name = name;
  out.room = r.info.id;
  out.roomName = r.info.name;
  out.scale = scale;
  const double sp = scale;  // model mm per paper mm
  draw::View& all = out.view;
  std::array<std::vector<Seen>, 4> seen;
  std::array<double, 4> widths{};
  // Two rows of two: a, b over c, d (a and c are as wide as each other, b and d too).
  const double height = r.top - r.floor + 2 * kBeside;
  const double gapU = 26.0 * sp, gapV = 30.0 * sp;
  std::array<double, 2> columnWidth{};
  std::array<std::optional<Made>, 4> made;
  for (int k = 0; k < 4; ++k) {
    auto one = lookAt(document, r, k, scale);
    if (!one) {
      all.notes.push_back(name + " " + kLetters[k] + ": " + one.error());
      continue;
    }
    made[k] = std::move(*one);
    widths[k] = made[k]->u1 - made[k]->u0;
    columnWidth[k % 2] = std::max(columnWidth[k % 2], widths[k] + 2 * kBeside);
  }
  bool first = true;
  for (int k = 0; k < 4; ++k) {
    if (!made[k]) continue;
    Made& m = *made[k];
    draw::View& v = m.view;
    // On this view: the ceiling height, the room's width, the openings' sizes and sills, its letter.
    const double left = m.u0, rightEdge = m.u1;
    if (r.ceiling && *r.ceiling > r.floor + 1.0)
      v.dimensions.push_back({gp_Pnt2d(rightEdge + kBeside, r.floor), gp_Pnt2d(rightEdge + kBeside, *r.ceiling), gp_Vec2d(5.0 * sp, 0),
                              (r.sloped ? "平均CH=" : "CH=") + mm(*r.ceiling - r.floor)});
    v.dimensions.push_back({gp_Pnt2d(left, r.floor - kBeside), gp_Pnt2d(rightEdge, r.floor - kBeside), gp_Vec2d(0, -5.0 * sp), mm(rightEdge - left)});
    for (const Seen& o : m.openings) {
      const double head = o.bottom + o.height;
      v.dimensions.push_back({gp_Pnt2d(o.u0, head), gp_Pnt2d(o.u1, head), gp_Vec2d(0, 3.0 * sp), mm(o.u1 - o.u0)});
      if (o.bottom > r.floor + 50.0)
        v.dimensions.push_back({gp_Pnt2d(o.u0, r.floor), gp_Pnt2d(o.u0, o.bottom), gp_Vec2d(3.0 * sp, 0), mm(o.bottom - r.floor)});
      if (const OpeningShape shape = o.shape(); shape.raked()) {  // lane slopewin1: the height at each end (none at a triangle's point)
        if (shape.leftHeight() > 1.0)
          v.dimensions.push_back({gp_Pnt2d(o.u0, o.bottom), gp_Pnt2d(o.u0, o.bottom + shape.leftHeight()), gp_Vec2d(3.0 * sp, 0), mm(shape.leftHeight())});
        if (shape.rightHeight() > 1.0)
          v.dimensions.push_back({gp_Pnt2d(o.u1, o.bottom), gp_Pnt2d(o.u1, o.bottom + shape.rightHeight()), gp_Vec2d(-3.0 * sp, 0), mm(shape.rightHeight())});
        continue;
      }
      v.dimensions.push_back({gp_Pnt2d(o.u0, o.bottom), gp_Pnt2d(o.u0, head), gp_Vec2d(3.0 * sp, 0), mm(o.height)});
    }
    v.items.push_back(textItem(gp_Pnt2d((left + rightEdge) / 2, r.floor - kBeside - 14.0 * sp), r.info.name + "　" + kLetters[k], 3.5));
    seen[static_cast<std::size_t>(k)] = m.openings;
    // Its place among the four.
    const double columnU = k % 2 == 0 ? 0.0 : columnWidth[0] + gapU;
    const double rowV = k < 2 ? height + gapV : 0.0;
    move(v, columnU - (left - kBeside), rowV - (r.floor - kBeside));
    if (first) {
      all.spec = v.spec;
      first = false;
    }
    all.items.insert(all.items.end(), v.items.begin(), v.items.end());
    all.dimensions.insert(all.dimensions.end(), v.dimensions.begin(), v.dimensions.end());
    all.members.insert(all.members.end(), v.members.begin(), v.members.end());
    all.blanks.insert(all.blanks.end(), v.blanks.begin(), v.blanks.end());
    all.hatchPatterns.insert(v.hatchPatterns.begin(), v.hatchPatterns.end());
    all.symbols.insert(v.symbols.begin(), v.symbols.end());
    all.objects += v.objects;
  }
  all.spec.title = name;
  all.spec.window.reset();
  all.minU = all.minV = 1e300;
  all.maxU = all.maxV = -1e300;
  for (const draw::Item& i : all.items)
    for (const gp_Pnt2d& p : i.points) {
      all.minU = std::min(all.minU, p.X());
      all.maxU = std::max(all.maxU, p.X());
      all.minV = std::min(all.minV, p.Y());
      all.maxV = std::max(all.maxV, p.Y());
    }
  if (all.minU > all.maxU) all.minU = all.minV = all.maxU = all.maxV = 0;
  all.minV -= 8.0 * sp;  // the lower views' names: the sheet's caption comes under them

  // The table: the finishes (下地材 are not written: 資料 (13)), the ceiling height, the room's size, the openings.
  draw::Table& t = out.table;
  t.title = name + "　仕上げ・開口部";
  t.headers = {"項目", "内容"};
  const auto word = [](const std::string& w) { return w.empty() ? std::string("未入力") : w; };
  t.rows.push_back({"室名", r.info.name + (r.level.empty() ? "" : "（" + r.level + "）")});
  t.rows.push_back({"床", word(r.finish.floor)});
  t.rows.push_back({"壁", word(r.finish.wall)});
  t.rows.push_back({"天井", word(r.finish.ceiling)});
  t.rows.push_back({"天井高", r.sloped ? "勾配天井 平均 " + mm(*r.ceiling - r.floor) + "（" + mm(r.sloped->lowest) + "〜" +
                                           mm(r.sloped->highest) + "、令21条2項）"
                    : r.ceiling ? mm(*r.ceiling - r.floor)
                                : "未入力（壁の上端まで描いています）"});
  if (made[0] && made[1])
    t.rows.push_back({r.inner ? "大きさ（内法）" : "大きさ（壁芯）", mm(widths[0]) + " × " + mm(widths[1])});
  for (std::size_t k = 0; k < 4; ++k) {
    if (!made[k]) continue;
    const std::string face = std::string(kLetters[k]) + " の開口部";
    if (seen[k].empty()) t.rows.push_back({face, "なし"});
    for (std::size_t i = 0; i < seen[k].size(); ++i) {
      const Seen& o = seen[k][i];
      t.rows.push_back({i == 0 ? face : "", "幅 " + mm(o.u1 - o.u0) + " × 高さ " + (o.shape().raked() ? o.shape().heightWords() : mm(o.height)) +
                                                (o.bottom > r.floor + 50.0 ? "（床から " + mm(o.bottom - r.floor) + "）" : "")});
    }
  }
  // Short lines: the table stands beside the four views.
  t.notes = {"室の中から四方の壁を見た図。a・b・c・d は",
             "平面図の展開記号の向き（a：平面図の上、",
             "b：右、c：下、d：左を見る）。",
             "キッチン・洗面化粧台・便器などは略図。"};
  if (std::any_of(made.begin(), made.end(), [](const auto& one) { return one && one->hoods; })) {
    t.notes.push_back("＋：レンジフードの中心（床からの高さ）。");
    t.notes.push_back("大きさは未入力（製品で決める）。");
  }
  return out;
}

}  // namespace

int interior::nearestSide(const std::vector<gp_Pnt>& outline, double x, double y) {
  std::array<double, 4> reach{};
  for (std::size_t way = 0; way < 4; ++way)
    while (reach[way] < 20000.0 && inOutline(outline, x + kLook[way][0] * reach[way], y + kLook[way][1] * reach[way])) reach[way] += 50.0;
  const auto nearest = std::min_element(reach.begin(), reach.end());
  return *nearest <= 0.0 ? -1 : static_cast<int>(nearest - reach.begin());
}

std::optional<interior::Room> interior::roomOf(const Document& document, const RoomInfo& info) { return readRoom(document, info); }

std::vector<InteriorElevationRoom> interiorElevationCandidates(const Document& document) {
  std::vector<InteriorElevationRoom> out;
  for (const RoomInfo& info : Modeler::roomsIn(document)) {
    if (info.id.empty()) continue;
    const auto r = readRoom(document, info);
    if (!r) continue;
    out.push_back({info.id, info.name, r->level});
  }
  return out;
}

std::string interiorElevationProblem(const Document& document, const std::vector<ObjectId>& rooms) {
  std::set<ObjectId> seen;
  const auto candidates = interiorElevationCandidates(document);
  for (const ObjectId& id : rooms) {
    const auto at = std::find_if(candidates.begin(), candidates.end(), [&](const InteriorElevationRoom& c) { return c.id == id; });
    if (at == candidates.end()) return "展開図：壁で囲まれた室（室の印）が見つかりません: " + id;
    if (!seen.insert(id).second) return "展開図：同じ室が 2 回あります: " + (at->name.empty() ? id : at->name);
  }
  return {};
}

std::vector<InteriorElevationDrawing> interiorElevationDrawings(const Document& document, const std::string& paper) {
  std::vector<InteriorElevationDrawing> out;
  const std::vector<Room> rooms = roomsAsked(document);
  // The sheets' names: the room's; with its level, then a number, when another room asked for has the same.
  std::vector<std::string> names;
  for (const Room& r : rooms) {
    const auto same = [&](bool withLevel) {
      return std::count_if(rooms.begin(), rooms.end(), [&](const Room& o) {
        return o.info.name == r.info.name && (!withLevel || o.level == r.level);
      });
    };
    std::string name = "展開図（" + r.info.name + (same(false) > 1 && !r.level.empty() ? "・" + r.level : "") + "）";
    if (same(true) > 1) {
      int n = 1;
      for (const Room& o : rooms) {
        if (&o == &r) break;
        n += o.info.name == r.info.name && o.level == r.level;
      }
      name += " " + std::to_string(n);
    }
    names.push_back(name);
  }
  for (std::size_t i = 0; i < rooms.size(); ++i) {
    // 1:30 when the drawing and its table fit the paper so (作成基準 4.2: 1/30 又は 1/50), else 1:50.
    InteriorElevationDrawing drawing = drawingOf(document, rooms[i], names[i], 30.0);
    bool fits = paper == "auto";
    if (!fits) {
      draw::SheetSpec sheet;
      sheet.scale = 30.0;
      sheet.paper = paper;
      const auto laid = draw::layoutSheetWithTables(drawing.view, {drawing.table}, sheet);
      fits = laid && !laid->overflows;
    }
    if (!fits) drawing = drawingOf(document, rooms[i], names[i], 50.0);
    out.push_back(std::move(drawing));
  }
  return out;
}

void markInteriorElevations(const Document& document, draw::View& view) {
  if (view.spec.kind != draw::ViewKind::Plan) return;
  const std::string& title = view.spec.title;
  const std::string plan = "平面図";
  if (title != plan && (title.size() < plan.size() + 1 || title.compare(title.size() - plan.size() - 1, plan.size() + 1, " " + plan) != 0)) return;
  const std::vector<Room> rooms = roomsAsked(document);
  if (rooms.empty()) return;
  const double cut = view.spec.frame.Location().Z();
  const double low = view.spec.depth > 0 ? cut - view.spec.depth : -1e300;
  const double sp = view.spec.paperScale > 0 ? view.spec.paperScale : 100.0;
  bool any = false;
  for (const Room& r : rooms) {
    const gp_Pnt& at = r.info.at;
    if (r.floor > cut || r.floor < low) continue;  // the room's floor in what this plan shows
    // Beside the room's name, in the room, clear of the words already there (the room's name, area and ceiling
    // height, the openings' marks): under it, else right, left or over it, nearer first.
    const double reach = 6.0 * sp;
    const auto clear = [&](double x, double y) {
      for (const draw::Item& i : view.items) {
        if (i.kind != draw::Item::Kind::Text || i.points.empty() || i.text.empty()) continue;
        // The word's box, generously (every character as wide as it is high), whatever way it is turned.
        std::size_t letters = 0;
        for (unsigned char ch : i.text) letters += (ch & 0xC0) != 0x80;
        const double h = i.height * sp, w = static_cast<double>(letters) * h;
        const double half = std::abs(std::cos(i.angle)) > 0.7 ? w : h, tall = std::abs(std::cos(i.angle)) > 0.7 ? h : w;
        const double cx = i.points[0].X() + (std::abs(std::cos(i.angle)) > 0.7 ? (1 - i.hAlign) * w / 2 : 0.0);
        if (std::abs(x - cx) < reach + half / 2 + sp && std::abs(y - i.points[0].Y()) < reach + tall + sp) return false;
      }
      return true;
    };
    gp_Pnt2d centre(at.X(), at.Y() - 16.0 * sp);
    bool placed = false;
    for (double far : {10.0, 16.0, 22.0, 30.0, 40.0}) {
      const double offsets[4][2] = {{0, -far}, {far, 0}, {-far, 0}, {0, far}};
      for (const auto& o : offsets) {
        const double x = at.X() + o[0] * sp, y = at.Y() + o[1] * sp;
        if (placed || !clear(x, y)) continue;
        if (inOutline(r.outline, x - reach, y - reach) && inOutline(r.outline, x + reach, y - reach) &&
            inOutline(r.outline, x + reach, y + reach) && inOutline(r.outline, x - reach, y + reach)) {
          centre = gp_Pnt2d(x, y);
          placed = true;
        }
      }
    }
    draw::Item circle;
    circle.kind = draw::Item::Kind::Arc;
    circle.pen = draw::Pen::Text;
    circle.centre = centre;
    circle.radius = 2.4 * sp;
    circle.start = 0.0;
    circle.sweep = 2 * M_PI;
    view.items.push_back(circle);
    const double d = circle.radius * std::sqrt(0.5);
    for (int s : {-1, 1}) {
      draw::Item line;
      line.kind = draw::Item::Kind::Line;
      line.pen = draw::Pen::Text;
      line.points = {gp_Pnt2d(centre.X() - d, centre.Y() - s * d), gp_Pnt2d(centre.X() + d, centre.Y() + s * d)};
      view.items.push_back(line);
    }
    for (int k = 0; k < 4; ++k)
      view.items.push_back(textItem(gp_Pnt2d(centre.X() + kLook[k][0] * 4.4 * sp, centre.Y() + kLook[k][1] * 4.4 * sp), kLetters[k], 2.5));
    any = true;
  }
  if (any) view.calculationNotes.push_back("○に a・b・c・d：展開図の向き（その室の展開図を見る向き。a：図の上、b：右、c：下、d：左）");
}

}  // namespace sbr::doc
