// Lane sillwall (docs/lanes/sillwall.md): an outer wall over a frame's 土台 has its outer layers carried down past
// the sill to the foundation's top, with a 水切り; the wall stays the wall as drawn (foot, height, openings); the
// skirt follows the wall; walls drawn before the frame are told and fitted by fit_walls_to_sill.
#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <iostream>
#include <map>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <functional>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include <Bnd_Box.hxx>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/NativeFormat.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910;

struct SillWall : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json run(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 600);
    return r.value("result", json::object());
  }
  double level(const json& frame, const char* key) const {
    const std::string id = frame.at("levels").at(key);
    for (const auto& l : m.levels())
      if (l.id == id) return l.elevation;
    ADD_FAILURE() << key;
    return 0;
  }
  json frame() {
    return ok("generate_frame", {{"inputs", {{"x_bays", 6}, {"y_bays", 4}, {"storeys", 1}}}, {"preview", false},
                                 {"expected_revision", m.history().revision()}});
  }
  json walls(double base, const char* type = "exterior_siding") {
    return ok("create_wall", {{"points", json::array({{0, 0}, {0, 4 * M}, {6 * M, 4 * M}, {6 * M, 0}, {0, 0}})}, {"type", type},
                              {"height", 2400}, {"base", base}}).at("ids");
  }
  std::array<double, 6> box(const std::string& id) const {
    std::array<double, 6> a{};
    m.document().worldBounds(*m.document().find(id)).Get(a[0], a[1], a[2], a[3], a[4], a[5]);
    return a;
  }
  json fitOf(const std::string& id) {
    const json all = ok("wall_sill_fits");
    for (const auto& w : all.at("walls"))
      if (w.at("id") == id) return w;
    return json();
  }
  double sillUnderside() const {
    double z = 1e300;
    for (const auto& o : m.document().objects())
      if (o.attributes.count("kind") && o.attributes.at("kind") == "sill" && !o.shape.IsNull())
        z = std::min(z, m.document().worldBounds(o).CornerMin().Z());
    return z;
  }
};
}  // namespace

// Outer walls drawn over the frame's sills come down past them as they are made: their solid reaches the sill's
// underside, 20 beyond the outer face at its foot (the 水切り), and the wall is still the wall drawn from the floor.
TEST_F(SillWall, OuterWallsDrawnOverSillsComeDownFromTheStart) {
  const json f = frame();
  const double fl = level(f, "first_fl"), under = sillUnderside();
  ASSERT_LT(under, fl - 100);
  const auto revision = m.history().revision();
  const json ids = walls(fl);
  ASSERT_EQ(ids.size(), 4u);
  for (const auto& id : ids) {
    const std::string wall = id;
    const json fit = fitOf(wall);
    EXPECT_EQ(fit.at("status"), "fitted") << fit.dump();
    EXPECT_NEAR(fit.at("drop_mm").get<double>(), fl - under, 0.01);
    EXPECT_NEAR(box(wall)[2], under, 0.01) << wall;
    EXPECT_NEAR(box(wall)[5], fl + 2400, 0.01);
    // Still the wall as drawn: its height from its foot, read as a wall.
    const json info = ok("member_info", {{"id", wall}});
    bool height = false;
    for (const auto& field : info.value("fields", json::array()))
      if (field.value("key", std::string()) == "height") height = std::abs(field.value("value", 0.0) - 2400) < 1e-6;
    EXPECT_TRUE(height) << info.dump().substr(0, 500);
  }
  // The west wall (x = 0, outside to the west): its outer face at -(core/2 + outer layers), the 水切り 20 beyond it.
  const auto west = box(ids[0]);
  const double thick = west[3] - west[0];
  EXPECT_GT(thick, 100);
  // One undo step takes the walls away with their skirts.
  ASSERT_TRUE(m.undo());
  EXPECT_EQ(m.history().revision(), revision);
  EXPECT_TRUE(ok("wall_sill_fits").at("walls").empty());
  // An inner wall type is left alone.
  const json inner = walls(fl, "interior_board");
  for (const auto& id : inner) EXPECT_NEAR(box(id.get<std::string>())[2], fl, 0.01);
}

// base503: at a detail's scale the wall's 柱・間柱 layer goes on down from its foot at the FL to the 土台 it stands on (it was a
// white gap there); at 1:100 the wall is drawn as it is.
TEST_F(SillWall, TheStudsAreDrawnDownToTheSill) {
  const double fl = level(frame(), "first_fl");
  walls(fl);
  double top = -1e300;
  for (const auto& o : m.document().objects())
    if (o.attributes.count("kind") && o.attributes.at("kind") == "sill" && !o.shape.IsNull()) top = std::max(top, m.document().worldBounds(o).CornerMax().Z());
  ASSERT_GT(fl - top, 10.0);
  auto spec = draw::sectionView(gp_Pnt(1.5 * M, 2 * M, fl), gp_Dir(1, 0, 0));
  for (const double scale : {20.0, 100.0}) {
    spec.hatchScale = scale;
    const auto view = draw::makeView(m.document(), spec);
    ASSERT_TRUE(view);
    const double at = -view->spec.frame.Location().Z();
    std::vector<double> xs;  // the uprights from the sill's top to the wall's foot
    for (const auto& i : view->items) {
      if (i.points.size() != 2 || i.pen != draw::Pen::Visible || std::abs(i.points[0].X() - i.points[1].X()) > 0.01) continue;
      const double lo = std::min(i.points[0].Y(), i.points[1].Y()), hi = std::max(i.points[0].Y(), i.points[1].Y());
      if (std::abs(lo - (top + at)) < 0.1 && std::abs(hi - (fl + at)) < 0.1) xs.push_back(i.points[0].X());
    }
    std::sort(xs.begin(), xs.end());
    if (scale > 50.0) {
      EXPECT_TRUE(xs.empty());
      continue;
    }
    ASSERT_EQ(xs.size(), 4u);  // the two faces of the 柱・間柱 of the two walls cut
    EXPECT_NEAR(xs[1] - xs[0], 105.0, 0.1);
    EXPECT_NEAR(xs[3] - xs[2], 105.0, 0.1);
  }
}

// Walls drawn before the frame: told as open (by wall_sill_fits and the drawing check), fitted by the command,
// following the wall when it is made longer, and released again.
TEST_F(SillWall, WallsDrawnBeforeTheFrameAreToldFittedFollowedAndReleased) {
  const json first = frame();
  const double fl = level(first, "first_fl"), under = sillUnderside();
  ASSERT_TRUE(m.undo());
  const json ids = walls(fl);
  for (const auto& id : ids) EXPECT_EQ(fitOf(id).at("status"), "no_sill") << fitOf(id).dump();
  // Asked for by name with no sill: refused, with why.
  const json refused = run("fit_walls_to_sill", {{"walls", json::array({ids[0]})}});
  EXPECT_FALSE(refused.value("ok", true));
  EXPECT_NE(refused.value("error", std::string()).find("土台"), std::string::npos) << refused.dump();
  frame();
  for (const auto& id : ids) EXPECT_EQ(fitOf(id).at("status"), "open") << fitOf(id).dump();
  json checked = ok("check_drawing_set");
  bool told = false;
  for (const auto& mfinding : checked.at("model"))
    told = told || (mfinding.at("kind") == "wall_above_sill" && mfinding.at("walls").size() == 4);
  EXPECT_TRUE(told) << checked.at("model").dump();
  const auto before = serializeDocument(m.document());
  const json fitted = ok("fit_walls_to_sill");
  EXPECT_EQ(fitted.at("fitted"), 4);
  for (const auto& id : ids) {
    EXPECT_EQ(fitOf(id).at("status"), "fitted");
    EXPECT_NEAR(box(id.get<std::string>())[2], under, 0.01);
  }
  checked = ok("check_drawing_set");
  for (const auto& mfinding : checked.at("model")) EXPECT_NE(mfinding.at("kind"), "wall_above_sill");
  ASSERT_TRUE(m.undo());
  EXPECT_EQ(serializeDocument(m.document()), before);
  ASSERT_TRUE(m.redo());
  // An opening in a fitted wall: the wall is still cut, and keeps its skirt.
  std::string south;  // the wall along y = 0
  for (const auto& id : ids) {
    const auto b = box(id.get<std::string>());
    if (b[4] < 500 && b[3] - b[0] > 3000) south = id;
  }
  ASSERT_FALSE(south.empty());
  ok("place_openings", {{"host", south}, {"face_normal", {0, -1, 0}}, {"count", 1}, {"width", 1600}, {"height", 1100}, {"sill", 900}});
  EXPECT_EQ(fitOf(south).at("status"), "fitted");
  EXPECT_NEAR(box(south)[2], under, 0.01);
  // Released: back to the floor.
  ok("release_walls_from_sill", {{"walls", json::array({south})}});
  EXPECT_EQ(fitOf(south).at("status"), "open");
  EXPECT_NEAR(box(south)[2], fl, 0.01);
  ok("release_walls_from_sill");
  for (const auto& id : ids) EXPECT_NEAR(box(id.get<std::string>())[2], fl, 0.01);
}

// Lane partshape1: the 水切り is not one block with the wall's outer layers: cut across, the finish ends 12 over a thin sheet that comes
// out past it and down; behind them only what is on the 土台. A file made with the block is made again as it is opened.
TEST_F(SillWall, TheFlashingIsASheetOfItsOwnUnderTheFinish) {
  const double fl = level(frame(), "first_fl"), under = sillUnderside();
  const json ids = walls(fl);
  const std::string west = ids[0];
  const auto outline = [&] {
    std::vector<std::pair<double, double>> out;  // the solid's runs along x at a height, y in the wall's middle
    const auto spec = draw::sectionView(gp_Pnt(0, 2 * M, 0), gp_Dir(0, 1, 0));
    const auto view = draw::makeView(m.document(), spec);
    EXPECT_TRUE(view);
    // the level edges at the drip: the shelf's top and the finish's end
    for (const auto& i : view->items)
      for (std::size_t k = 0; k + 1 < i.points.size(); ++k) {
        const auto &p = i.points[k], &q = i.points[k + 1];
        if (i.pen != draw::Pen::Cut || std::abs(p.Y() - q.Y()) > 0.01 || p.Distance(q) < 10) continue;
        out.push_back({p.Y() + view->spec.frame.Location().Z(), p.Distance(q)});
      }
    return out;
  };
  const auto at = [&](double z) { const auto o = outline(); return std::any_of(o.begin(), o.end(), [&](const auto& e) { return std::abs(e.first - z) < 0.05; }); };
  EXPECT_TRUE(at(under + 30));  // the shelf
  EXPECT_TRUE(at(under + 42));  // the finish's lower end
  // The envelope's areas are the walls' as drawn: the skirt changes nothing of them.
  const auto areas = [&] {
    std::map<std::string, double> out;
    const json given = ok("envelope_inputs");
    for (const auto& p : given.at("parts"))
      if (p.value("part", "") == "wall") out[p.at("id")] = p.value("area_m2", 0.0);
    return out;
  };
  const auto with = areas();
  ok("release_walls_from_sill");
  const auto without = areas();
  ok("undo");
  ASSERT_EQ(with.size(), 4u);
  for (const auto& [id, area] : without) EXPECT_NEAR(with.at(id), area, 0.011) << id;
  const auto now = box(west);
  // The mark taken off, as an older file has it: read again, the wall is as it is now.
  json file = json::parse(serializeDocument(m.document()));
  int old = 0;
  std::function<void(json&)> strip = [&](json& j) {
    if (j.is_object() && j.contains("sill_skirt") && j["sill_skirt"].is_string()) {
      json s = json::parse(j["sill_skirt"].get<std::string>());
      EXPECT_EQ(s.value("form", 0), 2);
      s.erase("form"), j["sill_skirt"] = s.dump(), ++old;
    }
    for (auto& one : j) if (one.is_structured()) strip(one);
  };
  strip(file);
  ASSERT_EQ(old, 4);
  const auto path = std::filesystem::temp_directory_path() / "sbr_partshape1_old.sbr";
  { std::ofstream out(path, std::ios::binary); out << file.dump(); }
  std::vector<std::string> warnings;
  ASSERT_TRUE(m.load(path.string(), &warnings, false));
  std::filesystem::remove(path);
  EXPECT_EQ(json::parse(m.document().find(west)->attributes.at("sill_skirt")).value("form", 0), 2);
  const auto again = box(west);
  for (int k = 0; k < 6; ++k) EXPECT_NEAR(again[k], now[k], 0.01) << k;
  EXPECT_FALSE(m.history().canUndo());
}

// Mitred corners (the wall tool's way; create_wall mitre: true): the skirts and the 水切り end on the mitre lines, so
// they go round the corners with the walls: the south wall's skirt reaches as far west as the west wall's.
TEST_F(SillWall, SkirtsGoRoundMitredCorners) {
  const json f = frame();
  const double fl = level(f, "first_fl"), under = sillUnderside();
  const json ids = ok("create_wall", {{"points", json::array({{0, 0}, {0, 4 * M}, {6 * M, 4 * M}, {6 * M, 0}, {0, 0}})},
                                      {"type", "exterior_siding"}, {"height", 2400}, {"base", fl}, {"mitre", true}}).at("ids");
  ASSERT_EQ(ids.size(), 4u);
  double west = 1e300, east = -1e300, south = 1e300, north = -1e300;
  for (const auto& id : ids) {
    const std::string wall = id;
    EXPECT_EQ(fitOf(wall).at("status"), "fitted") << fitOf(wall).dump();
    const auto b = box(wall);
    EXPECT_NEAR(b[2], under, 0.01);
    west = std::min(west, b[0]);
    east = std::max(east, b[3]);
    south = std::min(south, b[1]);
    north = std::max(north, b[4]);
  }
  // Every wall along x reaches both the west and the east outer edge (水切り included), every wall along y the south
  // and the north one: no corner is left open.
  for (const auto& id : ids) {
    const auto b = box(id.get<std::string>());
    if (b[3] - b[0] > b[4] - b[1]) {
      EXPECT_NEAR(b[0], west, 0.01);
      EXPECT_NEAR(b[3], east, 0.01);
    } else {
      EXPECT_NEAR(b[1], south, 0.01);
      EXPECT_NEAR(b[4], north, 0.01);
    }
  }
  // Squared again: the skirts follow (square ends).
  ok("mitre_wall_corners", {{"walls", ids}, {"on", false}});
  for (const auto& id : ids) EXPECT_EQ(fitOf(id.get<std::string>()).at("status"), "fitted");
  int reaching = 0;
  for (const auto& id : ids) {
    const auto b = box(id.get<std::string>());
    if (b[3] - b[0] > b[4] - b[1] && std::abs(b[0] - west) < 0.01 && std::abs(b[3] - east) < 0.01) ++reaching;
  }
  EXPECT_LT(reaching, 2);  // butt joints: one of each pair runs past the other
}
