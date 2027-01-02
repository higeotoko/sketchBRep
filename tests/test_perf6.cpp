// Lane perf6 (docs/lanes/perf6.md): the walls of an edit made side by side, the walls made for the shadow of a move taken by the
// move itself, the roof's cutting shape kept by its sizes, and the permitted set frozen with what the drawing set has kept.
// The answers are the same, bit by bit, as without them; nothing old is given after a change, an undo, a file opened again.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <nlohmann/json.hpp>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

#include <BinTools.hxx>
#include <TopExp_Explorer.hxx>
#include <gp_Trsf.hxx>

#include "../src/core/src/WallShapes.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/NativeFormat.h"
#include "sbr/doc/PermitChanges.h"
#include "sbr/doc/Schedules.h"
#include "sbr/draw/SheetCheck.h"
#include "sbr/geom/Progress.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {

struct House {
  Modeler m;
  api::CommandApi api{m};
  std::vector<ObjectId> walls;
  std::string roof;
  json ok(const std::string& command, const json& args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 400);
    return r.value("result", json());
  }
  // Outer walls, two partitions between them, openings, and a gable roof the walls are cut to.
  House() {
    const auto run = [&](const json& points) {
      const auto made = ok("create_wall", {{"points", points}, {"thickness", 120}, {"height", 3200}, {"base", 0}});
      if (made.contains("ids") && made["ids"].is_array())
        for (const auto& id : made["ids"]) walls.push_back(id);
      else walls.push_back(made["id"]);
    };
    run({{0, 0}, {7280, 0}, {7280, 5460}, {0, 5460}, {0, 0}});
    run({{3640, 0}, {3640, 5460}});
    run({{0, 2730}, {3640, 2730}});
    ok("place_openings", {{"host", walls[0]}, {"face_normal", {0, -1, 0}}, {"at", {1500, 0, 1300}}, {"width", 1650}, {"height", 1100}, {"sill", 800}, {"type", "sliding"}});
    ok("place_openings", {{"host", walls[1]}, {"face_normal", {1, 0, 0}}, {"at", {7280, 1800, 1000}}, {"width", 800}, {"height", 2000}, {"sill", 0}, {"type", "door"}});
    roof = ok("create_roof", {{"outline", {{0, 0}, {7280, 0}, {7280, 5460}, {0, 5460}}}, {"kind", "gable"}, {"height", 2800}, {"pitch", 4}, {"eave", 600}})["id"];
    ok("fit_walls_to_roof", {{"roof", roof}, {"walls", walls}});
  }
};

gp_Trsf by(double x, double y) {
  gp_Trsf t;
  t.SetTranslation(gp_Vec(x, y, 0));
  return t;
}
std::string bits(const TopoDS_Shape& shape) {
  std::ostringstream o(std::ios::out | std::ios::binary);
  BinTools::Write(shape, o, Standard_False, Standard_False, BinTools_FormatVersion_CURRENT);
  return o.str();
}
std::string shapesOf(const Document& d) {
  std::string out;
  for (const Object& o : d.objects()) out += o.name + "\n" + (o.shape.IsNull() ? "-" : bits(o.shape)) + "\n";
  return out;
}

struct Threads {
  explicit Threads(int n) : before(wallshapes::threads()) { wallshapes::setThreads(n); }
  ~Threads() { wallshapes::setThreads(before); }
  int before;
};

class Break : public geom::CancellableProgress {
 protected:
  Standard_Boolean UserBreak() override { return Standard_True; }
  void Show(const Message_ProgressScope&, const Standard_Boolean) override {}
};

}  // namespace

TEST(Perf6, TheWallsAreTheSameHoweverManyThreadsMakeThem) {
  House h;
  ASSERT_EQ(h.walls.size(), 6u);
  const std::string start = shapesOf(h.m.document());
  for (const std::size_t w : {std::size_t{0}, std::size_t{1}, std::size_t{4}}) {
    std::string one;
    for (const int n : {1, 2, 4, 8}) {
      const Threads threads(n);
      wallshapes::forgetTrial();
      ASSERT_TRUE(h.m.transform({h.walls[w]}, w == 0 ? by(0, -455) : by(455, 0), "move"));
      const std::string made = shapesOf(h.m.document());
      EXPECT_NE(made, start);
      if (n == 1) one = made;
      EXPECT_TRUE(made == one) << "wall " << w << " by " << n << " threads";
      ASSERT_TRUE(h.m.undo());
      EXPECT_TRUE(shapesOf(h.m.document()) == start) << "undone";
    }
  }
}

TEST(Perf6, TheMoveTakesTheWallsItsShadowMadeAndNoOthers) {
  House h;
  const auto moved = [&](const std::vector<gp_Trsf>& shadows, const gp_Trsf& delta, bool elsewhere = false) {
    wallshapes::forgetTrial();
    for (const gp_Trsf& s : shadows) {
      const auto shadow = [&] { EXPECT_FALSE(h.m.followPreview({h.walls[4]}, s).IsNull()); };
      if (elsewhere) std::thread(shadow).join();
      else shadow();
    }
    const long long before = wallshapes::taken();
    EXPECT_TRUE(h.m.transform({h.walls[4]}, delta, "move"));
    const std::string out = shapesOf(h.m.document());
    const long long taken = wallshapes::taken() - before;
    EXPECT_TRUE(h.m.undo());
    return std::make_pair(out, taken);
  };
  const auto alone = moved({}, by(455, 0));
  EXPECT_EQ(alone.second, 0);
  const auto same = moved({by(455, 0)}, by(455, 0));
  EXPECT_GT(same.second, 0);
  EXPECT_TRUE(same.first == alone.first);
  const auto beside = moved({by(300, 0), by(455, 0)}, by(455, 0), true);  // as the window makes them: on another thread
  EXPECT_GT(beside.second, 0);
  EXPECT_TRUE(beside.first == alone.first);
  EXPECT_TRUE(moved({by(454, 0)}, by(455, 0)).first == alone.first) << "the shadow of another place";
  EXPECT_TRUE(moved({by(455.0000001, 0)}, by(455, 0)).first == alone.first) << "a hair beside it";
}

// A plain room, no openings, no roof: walls that are one solid each. Being shown in the shadow leaves no mark on them (they
// were marked as parts of the shadow's compound: a byte apart in the file).
TEST(Perf6, TheShadowLeavesNoMarkOnTheWalls) {
  Modeler m;
  const auto walls = m.createWalls({gp_Pnt(0, 0, 0), gp_Pnt(6000, 0, 0), gp_Pnt(6000, 4000, 0), gp_Pnt(0, 4000, 0), gp_Pnt(0, 0, 0)}, 200, 3000, 0);
  ASSERT_TRUE(walls);
  wallshapes::forgetTrial();
  ASSERT_TRUE(m.transform({walls->front()}, by(0, -455), "move"));
  const std::string plain = shapesOf(m.document());
  ASSERT_TRUE(m.undo());
  const long long before = wallshapes::taken();
  EXPECT_FALSE(m.followPreview({walls->front()}, by(0, -455)).IsNull());
  ASSERT_TRUE(m.transform({walls->front()}, by(0, -455), "move"));
  EXPECT_GT(wallshapes::taken(), before);
  EXPECT_TRUE(shapesOf(m.document()) == plain);
}

// The shadow made, then the model changed (an opening, a height, the roof), undone, or opened again: the move is of the model as it is.
TEST(Perf6, NothingOldAfterAChangeAnUndoOrOpeningAgain) {
  House h;
  const gp_Trsf delta = by(455, 0);
  const auto both = [&](Modeler& m, const std::string& when) {
    ASSERT_TRUE(m.transform({h.walls[4]}, delta, "move")) << when;
    const std::string with = shapesOf(m.document());
    ASSERT_TRUE(m.undo());
    wallshapes::forgetTrial();
    ASSERT_TRUE(m.transform({h.walls[4]}, delta, "move")) << when;
    EXPECT_TRUE(shapesOf(m.document()) == with) << when;
    ASSERT_TRUE(m.undo());
  };
  const std::string start = shapesOf(h.m.document());
  const auto shadow = [&] { EXPECT_FALSE(h.m.followPreview({h.walls[4]}, delta).IsNull()); };
  shadow();
  EXPECT_TRUE(shapesOf(h.m.document()) == start) << "a shadow changes nothing";
  h.ok("place_openings", {{"host", h.walls[2]}, {"face_normal", {0, 1, 0}}, {"at", {5000, 5460, 1300}}, {"width", 900}, {"height", 900}, {"sill", 850}, {"type", "sliding"}});
  const std::string opened = shapesOf(h.m.document());
  EXPECT_NE(opened, start);
  both(h.m, "an opening more");
  EXPECT_TRUE(shapesOf(h.m.document()) == opened);
  shadow();
  ASSERT_TRUE(h.m.undo());
  EXPECT_TRUE(shapesOf(h.m.document()) == start);
  both(h.m, "the opening undone");
  shadow();
  h.ok("change_roof", {{"id", h.roof}, {"pitch", 5}});
  const std::string steeper = shapesOf(h.m.document());
  EXPECT_NE(steeper, start);
  both(h.m, "a steeper roof");
  shadow();
  ASSERT_TRUE(h.m.undo());
  EXPECT_TRUE(shapesOf(h.m.document()) == start);
  both(h.m, "the roof undone");
  shadow();
  Modeler again;
  ASSERT_TRUE(deserializeDocument(serializeDocument(h.m.document()), again.document()));
  both(again, "opened again");
}

// Stopped by the user while its walls are made: no move at all, and the next one is whole.
TEST(Perf6, AMoveStoppedLeavesTheModel) {
  House h;
  const std::string start = shapesOf(h.m.document());
  for (const int n : {1, 4}) {
    const Threads threads(n);
    wallshapes::forgetTrial();
    geom::setProgressIndicator(new Break());
    const Status s = h.m.transform({h.walls[4]}, by(455, 0), "move");
    geom::setProgressIndicator(nullptr);
    if (s) ASSERT_TRUE(h.m.undo());
    EXPECT_TRUE(shapesOf(h.m.document()) == start) << n;
  }
}

// The permitted set frozen with the drawing set's kept drawings: the sheets as drawn afresh, after a change too.
TEST(Perf6, TheFrozenSetIsThatOfTheModelAsItIs) {
  House h;
  // The whole set as the window and the check make it (with what is kept) and afresh, item by item.
  const auto drawn = [&](bool afresh) {
    DrawingSetSpec spec;
    spec.title.date = "2026-12-24";
    if (afresh) spec.nothingKept = true;
    else spec.cache = sharedDrawingSetCache();
    const auto set = drawingSet(h.m.document(), spec);
    EXPECT_TRUE(set);
    std::ostringstream o;
    o.precision(17);
    for (std::size_t i = 0; set && i < set->sheets.size(); ++i) {
      o << "#" << set->numbers[i] << " " << set->names[i] << "\n";
      for (const draw::Item& it : set->sheets[i].items) {
        o << static_cast<int>(it.kind) << " " << static_cast<int>(it.pen) << " " << it.text << " " << it.height << " " << it.angle;
        for (const auto& p : it.points) o << " " << p.X() << "," << p.Y();
        o << "\n";
      }
    }
    return o.str();
  };
  const auto sheetsAfresh = [&] {
    DrawingSetSpec spec;
    spec.nothingKept = true;
    const auto set = drawingSet(h.m.document(), spec);
    EXPECT_TRUE(set);
    json out = json::array();
    for (std::size_t i = 0; set && i < set->names.size(); ++i) out.push_back({set->numbers[i], set->names[i]});
    return out;
  };
  const auto frozen = [&] { return json::parse(permitSnapshot(h.m.document(), true)).at("sheets"); };
  const json first = frozen();
  EXPECT_FALSE(first.empty());
  EXPECT_EQ(first, sheetsAfresh());
  EXPECT_EQ(frozen(), first) << "kept";
  h.ok("create_room", {{"at", {5000, 2000}}, {"base", 0}, {"name", "居間"}});
  h.ok("create_slab", {{"outline", {{0, 0}, {7280, 0}, {7280, 5460}, {0, 5460}}}, {"thickness", 150}, {"top", 0}});
  EXPECT_EQ(frozen(), sheetsAfresh()) << "changed";
  ASSERT_TRUE(h.m.undo());
  ASSERT_TRUE(h.m.undo());
  EXPECT_EQ(frozen(), first) << "undone";
  h.ok("freeze_permit_set", {{"date", "2026-12-24"}, {"number", "架空-1"}});
  EXPECT_TRUE(permitChanges(h.m.document()).empty());
  EXPECT_TRUE(drawn(false) == drawn(true)) << "frozen";
  ASSERT_TRUE(h.m.transform({h.walls[4]}, by(455, 0), "move"));
  EXPECT_FALSE(permitChanges(h.m.document()).empty());
  EXPECT_TRUE(drawn(false) == drawn(true)) << "changed since";
  h.ok("unfreeze_permit_set");
  EXPECT_TRUE(drawn(false) == drawn(true)) << "unfrozen";
  h.ok("freeze_permit_set", {{"date", "2026-12-25"}, {"number", "架空-2"}});  // another one, of the model as it is now
  EXPECT_TRUE(permitChanges(h.m.document()).empty());
  EXPECT_TRUE(drawn(false) == drawn(true)) << "frozen again";
}

// A word against the lines and words round it (the set's words look for their places with it): as every line and word of it
// worked through, wherever it is and however it is turned.
TEST(Perf6, WordsAreClearOfWhatTheyWereClearOf) {
  using draw::Item;
  std::vector<Item> items;
  const auto line = [&](std::vector<gp_Pnt2d> points, bool closed) {
    Item i;
    i.kind = Item::Kind::Polyline;
    i.points = std::move(points);
    i.closed = closed;
    items.push_back(i);
  };
  line({{0, 0}, {4000, 0}, {4000, 3000}, {0, 3000}}, true);
  line({{-2000, 5000}, {6000, -2500}}, false);
  Item arc;
  arc.kind = Item::Kind::Arc;
  arc.centre = {2500, 1200}, arc.radius = 700, arc.start = 0.3, arc.sweep = 4.0;
  items.push_back(arc);
  Item word;
  word.kind = Item::Kind::Text;
  word.text = "居間 LDK", word.points = {{1200, 2200}}, word.angle = 0.6, word.height = 3.5;
  items.push_back(word);
  // By many points along the lines and all over the word: whether one is in the label's box, made `more` mm wider all round.
  std::vector<gp_Pnt2d> points;
  const auto along = [&](const gp_Pnt2d& p, const gp_Pnt2d& q) {
    for (int k = 0; k <= 3000; ++k) points.emplace_back(p.X() + (q.X() - p.X()) * k / 3000, p.Y() + (q.Y() - p.Y()) * k / 3000);
  };
  for (int k = 0; k < 4; ++k) along(items[0].points[k], items[0].points[(k + 1) % 4]);
  along(items[1].points[0], items[1].points[1]);
  for (int k = 0; k <= 3000; ++k) {
    const double t = 0.3 + 4.0 * k / 3000;
    points.emplace_back(2500 + 700 * std::cos(t), 1200 + 700 * std::sin(t));
  }
  for (int x = 0; x <= 100; ++x)  // "居間 LDK": 2 full widths and 4 of 0.6, 350 high
    for (int y = 0; y <= 40; ++y) {
      const double u = 350 * (2 + 4 * 0.6) * x / 100, v = 350.0 * y / 40;
      points.emplace_back(1200 + u * std::cos(0.6) - v * std::sin(0.6), 2200 + u * std::sin(0.6) + v * std::cos(0.6));
    }
  const auto hit = [&](const Item& label, double more) {
    const double w = 500, h = 250, air = 50 + more, c = std::cos(label.angle), s = std::sin(label.angle);  // 台所 at 2.5, 1:100
    const double left = label.hAlign * -w / 2, low = label.vAlign * -h / 2;
    return std::any_of(points.begin(), points.end(), [&](const gp_Pnt2d& p) {
      const double dx = p.X() - label.points[0].X(), dy = p.Y() - label.points[0].Y(), u = dx * c + dy * s, v = -dx * s + dy * c;
      return u > left - air && u < left + w + air && v > low - air && v < low + h + air;
    });
  };
  int clear = 0, met = 0;
  for (int k = 0; k < 4000; ++k) {
    Item label;
    label.kind = Item::Kind::Text;
    label.text = "台所";
    label.height = 2.5;
    label.points = {{-2500.0 + 137.0 * (k % 67), -2800.0 + 149.0 * (k % 59)}};
    label.angle = 0.7 * (k % 9);
    label.hAlign = k % 3, label.vAlign = (k / 3) % 3;
    const bool now = draw::textIsClear(label, items, 100.0, 0.5);
    if (hit(label, -10)) EXPECT_FALSE(now) << k;
    if (!hit(label, 10)) EXPECT_TRUE(now) << k;
    // checkSheet sees no more than textIsClear (its boxes are smaller): a clear word has nothing found on it.
    draw::Sheet sheet;
    sheet.scale = 100.0, sheet.paperWidth = 1e6, sheet.paperHeight = 1e6;
    sheet.items = items;
    sheet.items.push_back(label);
    bool found = false;
    for (const auto& f : draw::checkSheet(sheet, 100))
      found = found || ((f.kind == "text_on_text" || f.kind == "line_through_text") && (f.text == label.text || f.other == label.text));
    if (now) EXPECT_FALSE(found) << k;
    (now ? clear : met) += 1;
  }
  EXPECT_GT(clear, 500);
  EXPECT_GT(met, 500);
}
