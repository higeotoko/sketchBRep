// Lane detailrest3 (docs/lanes/detailrest3.md): what is round a door (the gap under it, 敷居・沓摺, ケーシング, the frame's material), a 擁壁 and
// a fence's footing cut, the bath's 追焚きの口 and its pipe, the pipes against the structure. Small houses; every figure is a test's own.
#include <gtest/gtest.h>

#include <BRepBndLib.hxx>
#include <Bnd_Box.hxx>
#include <algorithm>
#include <cmath>
#include <nlohmann/json.hpp>
#include <string>

#include "sbr/OpeningSymbols.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/ExteriorWorks.h"
#include "sbr/doc/Fixtures.h"
#include "sbr/doc/Mep.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/PartialDetails.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SiteFence.h"

using namespace sbr;
using nlohmann::json;
using draw::Item;

namespace {
bool has(const std::string& s, const std::string& part) { return s.find(part) != std::string::npos; }

struct DetailRest3 : testing::Test {
  doc::Modeler m;
  api::CommandApi api{m};
  json run(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 1200);
    return r.value("result", json::object());
  }
  doc::DrawingSet set(const std::string& purpose) {
    doc::DrawingSetSpec spec;
    spec.purpose = purpose;
    const auto made = doc::drawingSet(m.document(), spec);
    EXPECT_TRUE(made) << made.error();
    return made ? *made : doc::DrawingSet{};
  }
  static std::string words(const doc::DrawingSet& of, const std::string& name) {
    std::string out;
    for (std::size_t i = 0; i < of.names.size(); ++i)
      if (has(of.names[i], name))
        for (const Item& t : of.sheets[i].items)
          if (t.kind == Item::Kind::Text) out += t.text + "\n";
    return out;
  }
};

// ---- 1. round a door
struct DetailRest3Door : DetailRest3 {
  std::string wall;
  void house() {
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", -600}}, {{"name", "1FL"}, {"elevation", 0}}}}});
    ok("create_wall", {{"points", {{0, 0}, {5460, 0}, {5460, 3640}, {0, 3640}, {0, 0}}}, {"type", "exterior_siding"}, {"height", 2700}});
    wall = ok("create_wall", {{"points", {{2730, 0}, {2730, 3640}}}, {"type", "interior_board"}, {"height", 2700}}).at("ids").at(0);
    ok("create_room", {{"at", {1000, 1000}}, {"name", "居間"}});
    ok("create_room", {{"at", {4000, 1000}}, {"name", "洋室"}});
    ok("place_openings", {{"host", wall}, {"at", {2730, 1800, 1000}}, {"width", 780}, {"height", 2000}, {"sill", 0}});
  }
  json give(json more) {
    json f{{"type", "swing_single"}};
    f.update(more);
    return run("set_opening_fittings", {{"host", wall}, {"openings", {1}}, {"fitting", f}});
  }
  std::string door() {
    std::string out;
    for (const auto& d : doc::partialDetails(m.document()))
      if (std::any_of(d.table.rows.begin(), d.table.rows.end(), [](const auto& r) { return r[0] == "ケーシング"; })) {
        for (const auto& r : d.table.rows) out += r[0] + "=" + r[1] + "\n";
        for (const auto& n : d.table.notes) out += n + "\n";
      }
    return out;
  }
  // The leaf's and the frame's lowest, from the fitting drawn.
  double lowest(const std::string& part) {
    double z = 1e9;
    for (const auto& p : draw::fittingSolids(m.document()))
      if (p.part == part) {
        Bnd_Box b;
        BRepBndLib::Add(p.shape, b);
        double x0, y0, z0, x1, y1, z1;
        b.Get(x0, y0, z0, x1, y1, z1);
        z = std::min(z, z0);
      }
    return z;
  }
};

TEST_F(DetailRest3Door, WhatIsNotGivenIsSaidAndWhatIsIsDrawn) {
  house();
  ASSERT_TRUE(give(json::object()).value("ok", false));
  const double plain = lowest("leaf");
  std::string said = door();
  for (const char* row : {"戸の下のすき間=標準（図のとおり）", "敷居・沓摺=なし（標準）", "ケーシング=標準（図のとおり）"}) EXPECT_TRUE(has(said, row)) << said;
  const json r = give({{"frame_material", "スプルス"}, {"undercut", 10}, {"threshold", "kutsuzuri"}, {"threshold_height", 5}, {"threshold_width", 120},
                       {"casing", "yes"}, {"casing_width", 60}, {"casing_thickness", 12}});
  ASSERT_TRUE(r.value("ok", false)) << r.dump();
  EXPECT_NEAR(lowest("leaf"), plain + 15.0, 0.1);  // over the 沓摺 and the gap
  said = door();
  EXPECT_TRUE(has(said, "材 スプルス")) << said;
  EXPECT_TRUE(has(said, "戸の下のすき間=10")) << said;
  EXPECT_TRUE(has(said, "敷居・沓摺=沓摺（床からの高さ 5・見込み 120）")) << said;
  EXPECT_TRUE(has(said, "ケーシング=見付 60・厚さ 12")) << said;
  EXPECT_FALSE(has(said, "未入力なので描いていません")) << said;
  // The construction set's schedule of the doors, never the application's.
  EXPECT_TRUE(has(words(set("construction"), "建具表"), "スプルス"));
  EXPECT_FALSE(has(words(set("submit"), "建具表"), "スプルス"));
}

TEST_F(DetailRest3Door, WhatCannotBeIsRefused) {
  house();
  EXPECT_FALSE(give({{"undercut", 200}}).value("ok", true));
  EXPECT_FALSE(give({{"threshold", "step"}}).value("ok", true));
  EXPECT_FALSE(give({{"threshold_height", 10}}).value("ok", true));                     // of what is not said to be there
  EXPECT_FALSE(give({{"casing", "none"}, {"casing_width", 60}}).value("ok", true));
  EXPECT_FALSE(give({{"type", "window"}, {"undercut", 5}}).value("ok", true));
  EXPECT_FALSE(give({{"frame_material", "a\nb"}}).value("ok", true));
  EXPECT_TRUE(give({{"threshold", "none"}, {"casing", "none"}, {"undercut", 0}, {"frame_material", nullptr}}).value("ok", false));
  const std::string said = door();
  EXPECT_TRUE(has(said, "敷居・沓摺=なし")) << said;
  EXPECT_TRUE(has(said, "戸の下のすき間=0")) << said;  // given as none: not 未入力
}

// ---- 2. the 擁壁 and a fence alone
TEST_F(DetailRest3, ARetainingWallIsCutByItsHeightAlone) {
  ok("set_levels", {{"levels", json::array({{{"name", "GL"}, {"elevation", -500}}, {{"name", "1FL"}, {"elevation", 0}}})}});
  const auto site = m.createPolygon({gp_Pnt(-3000, -6000, -500), gp_Pnt(12000, -6000, -500), gp_Pnt(12000, 12000, -500), gp_Pnt(-3000, 12000, -500)}, "敷地");
  ASSERT_TRUE(site);
  ASSERT_TRUE(m.setSiteBoundary(doc::SiteBoundary{*site, "架空の測量図"}));
  ok("create_wall", {{"points", {{0, 0}, {5460, 0}, {5460, 3640}, {0, 3640}, {0, 0}}}, {"type", "exterior_siding"}, {"height", 2700}});
  ok("set_site_drainage", {{"retaining_walls", {{{"points", {{-2900, -5900}, {-2900, 11000}}}, {"height_mm", 1500}, {"structure", "RC造"}},
                                                {{"points", {{-2900, 11000}, {11000, 11000}}}, {"structure", "間知ブロック積み"}}}}, {"source", "架空"}});
  const auto sheets = doc::exteriorSectionSheets(m.document());
  ASSERT_EQ(sheets.size(), 1u);
  EXPECT_EQ(sheets[0].name, "塀・門・擁壁の断面図");
  std::string said, notes, sizes;
  for (const Item& i : sheets[0].view.items)
    if (i.kind == Item::Kind::Text) {
      said += i.text;
      EXPECT_GE(i.height, 2.5) << i.text;
    }
  for (const auto& d : sheets[0].view.dimensions) sizes += d.text + ";";
  for (const auto& n : sheets[0].view.calculationNotes) notes += n + "\n";
  EXPECT_TRUE(has(said, "擁壁1")) << said;
  EXPECT_TRUE(has(said, "未入力：") && has(said, "底版")) << said;
  EXPECT_TRUE(has(sizes, "1,500")) << sizes;
  EXPECT_TRUE(has(notes, "未評価")) << notes;
  EXPECT_TRUE(has(notes, "擁壁2")) << notes;  // without its height: not drawn, and named
  const auto work = set("construction");
  EXPECT_TRUE(has(words(work, "外構表"), "擁壁1"));
  EXPECT_TRUE(words(set("submit"), "断面図").find("擁壁1") == std::string::npos);
}

TEST_F(DetailRest3, AFenceAloneHasItsFooting) {
  json fence = {{"points", {{0, 0}, {5000, 0}}}, {"structure", "fence"}, {"fence_height_mm", 1200}};
  ok("set_site_fences", {{"fences", {fence}}});
  const auto rows = doc::fenceSpecificationRows(m.document()).size();
  fence["footing_depth_mm"] = 450;
  ok("set_site_fences", {{"fences", {fence}}});
  const auto now = doc::fenceSpecificationRows(m.document());
  ASSERT_EQ(now.size(), rows + 1);
  EXPECT_TRUE(std::any_of(now.begin(), now.end(), [](const auto& r) { return r[1] == "基礎" && has(r[2], "丈 450") && has(r[2], "幅 未入力"); }));
}

// ---- 3. the 追焚き
struct DetailRest3Bath : DetailRest3 {
  std::string bath;
  void house() {
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", -600}}, {{"name", "1FL"}, {"elevation", 0}}}}});
    ok("create_wall", {{"points", {{0, 0}, {3640, 0}, {3640, 3640}, {0, 3640}, {0, 0}}}, {"type", "exterior_siding"}, {"height", 2700}});
    ok("create_room", {{"at", {1800, 600}}, {"name", "浴室"}});
    ok("place_fixture", {{"product", "lidea-1616"}, {"position", {1800, 1800, 0}}, {"front", {0, -1}}});
    bath = doc::fixturesIn(m.document()).front().id;
    ok("place_device", {{"kind", "water_heater"}, {"position", {-300, 1800, 600}}});
  }
};

TEST_F(DetailRest3Bath, ThePipeGoesToThePlaceGiven) {
  house();
  json told = ok("propose_pipe_routes");
  EXPECT_FALSE(has(told["runs"].dump(), "\"reheat\""));
  EXPECT_TRUE(has(told["notes"].dump(), "追焚きの口の位置が未入力")) << told["notes"].dump();
  ok("set_fixture_plumbing", {{"id", bath}, {"reheat_outlet", {{"side_mm", 300}, {"back_mm", 200}, {"height_mm", 350}}}});
  const auto d = doc::fixtureDetails(m.document(), doc::fixturesIn(m.document()).front());
  ASSERT_TRUE(d.reheatAt);
  EXPECT_NEAR(d.reheatAt->Z(), 350, 0.1);
  ok("apply_pipe_routes");
  const auto reheat = [&] {
    for (const doc::PipeRun& r : doc::pipeRunsIn(m.document()))
      if (r.system == "reheat") return r;
    ADD_FAILURE() << "no 追焚き管";
    return doc::PipeRun{};
  };
  ASSERT_FALSE(reheat().points.empty());
  EXPECT_LT(reheat().points.back().Distance(*d.reheatAt), 1.0);
  const int undo = m.history().undoCount();
  ok("set_fixture_plumbing", {{"id", bath}, {"reheat_outlet", {{"side_mm", 0}}}});  // moved: its pipe's end too, in one step
  EXPECT_EQ(m.history().undoCount(), undo + 1);
  EXPECT_LT(reheat().points.back().Distance(*doc::fixtureDetails(m.document(), doc::fixturesIn(m.document()).front()).reheatAt), 1.0);
  const auto t = doc::fixtureTable(m.document());
  EXPECT_TRUE(has(t.rows.at(0).at(7), "追焚きの口")) << t.rows.at(0).at(7);
  EXPECT_TRUE(has(ok("plumbing_info").dump(), "reheat_outlet"));
}

TEST_F(DetailRest3Bath, OnlyABathHasOne) {
  house();
  ok("place_fixture", {{"product", "pf-6464"}, {"position", {3000, 3000, 0}}, {"front", {0, -1}}});
  for (const auto& f : doc::fixturesIn(m.document()))
    if (f.id != bath) EXPECT_FALSE(run("set_fixture_plumbing", {{"id", f.id}, {"reheat_outlet", {{"side_mm", 0}}}}).value("ok", true));
}

// ---- 4. the pipes and the structure
struct DetailRest3Clash : DetailRest3 {
  struct Box {
    std::string id;
    double x0, y0, z0, x1, y1, z1;
  };
  void frame() {
    const json f = ok("generate_frame", {{"inputs", {{"x_bays", 6}, {"y_bays", 4}, {"storeys", 1}}}, {"preview", false}, {"expected_revision", m.history().revision()}});
    ok("generate_foundation", {{"inputs", {{"type", "mat"}, {"frame", f.at("frame")}}}, {"preview", false}, {"expected_revision", m.history().revision()}});
  }
  Box of(const std::string& kind) {
    for (const auto& o : m.document().objects()) {
      const auto k = o.attributes.find("kind");
      if (k == o.attributes.end() || k->second != kind || o.isContainer()) continue;
      Box b{o.id, 0, 0, 0, 0, 0, 0};
      m.document().worldBounds(o).Get(b.x0, b.y0, b.z0, b.x1, b.y1, b.z1);
      return b;
    }
    ADD_FAILURE() << "no " << kind;
    return {};
  }
  void pipe(std::vector<gp_Pnt> points, const std::string& size) {
    json pts = json::array();
    for (const gp_Pnt& p : points) pts.push_back({p.X(), p.Y(), p.Z()});
    json a{{"system", "drain"}, {"points", pts}};
    if (!size.empty()) a["size"] = size;
    ok("set_pipe_run", a);
  }
};

TEST_F(DetailRest3Clash, AStemAColumnAndASillAreNamed) {
  frame();
  EXPECT_TRUE(doc::pipeClashes(m.document()).empty());
  const Box stem = of("foundation_stem"), column = of("column");
  const double x = stem.x0 + 400.0, z = stem.z1 - 60.0;  // across the front stem, off the corner
  pipe({{x, stem.y0 - 800, z}, {x, stem.y0 + 800, z}}, "75φ");
  auto hits = doc::pipeClashes(m.document());
  ASSERT_EQ(hits.size(), 1u) << doc::pipeClashSummary(hits, 20);
  EXPECT_EQ(hits[0].kind, "stem");
  EXPECT_EQ(hits[0].name(), "S1");  // lane drawfix2: the foundation's own number
  EXPECT_GT(hits[0].inside, 50.0);
  EXPECT_FALSE(hits[0].place.empty());
  // Up through a column.
  const double cx = (column.x0 + column.x1) / 2, cy = (column.y0 + column.y1) / 2, cz = (column.z0 + column.z1) / 2;
  pipe({{cx - 600, cy, cz}, {cx + 600, cy, cz}}, "");
  // Beside it by less than its radius: the size given only.
  pipe({{cx - 600, column.y1 + 20, cz + 500}, {cx + 600, column.y1 + 20, cz + 500}}, "75φ");
  pipe({{cx - 600, column.y1 + 20, cz + 900}, {cx + 600, column.y1 + 20, cz + 900}}, "");
  hits = doc::pipeClashes(m.document());
  const auto columns = std::count_if(hits.begin(), hits.end(), [](const auto& h) { return h.kind == "column"; });
  EXPECT_EQ(columns, 2) << doc::pipeClashSummary(hits, 20);
  EXPECT_EQ(std::count_if(hits.begin(), hits.end(), [](const auto& h) { return h.kind == "column" && h.inside == 0; }), 1);
  // Told in the list, by the command, in the construction set; the pipes stay as drawn.
  const json listed = ok("list_pipe_runs");
  EXPECT_EQ(listed["clashes"].size(), hits.size());
  EXPECT_TRUE(has(doc::mepReviewJson(m.document()), "配管と、基礎の立上り・柱・梁・耐力壁の当たり"));
  const auto t = doc::pipeClashTable(m.document());
  EXPECT_EQ(t.rows.size(), hits.size());
  EXPECT_TRUE(has(words(set("construction"), doc::kPipeClashTitle), "基礎の立上り"));
  EXPECT_TRUE(words(set("submit"), doc::kPipeClashTitle).empty());
}

TEST_F(DetailRest3Clash, ASillIsNamedAndAPipeClearOfAllIsNot) {
  frame();
  const Box sill = of("sill");
  const double x = sill.x0 + 0.4 * (sill.x1 - sill.x0), y = (sill.y0 + sill.y1) / 2;
  const bool alongX = sill.x1 - sill.x0 > sill.y1 - sill.y0;
  const double px = alongX ? x : (sill.x0 + sill.x1) / 2, py = alongX ? y : sill.y0 + 0.4 * (sill.y1 - sill.y0);
  pipe({{px, py, sill.z1 + 5}, {px, py, sill.z0 + 5}}, "");
  const auto hits = doc::pipeClashes(m.document());
  ASSERT_FALSE(hits.empty());
  EXPECT_TRUE(std::any_of(hits.begin(), hits.end(), [](const auto& h) { return h.memberWords == "土台"; })) << doc::pipeClashSummary(hits, 20);
  ASSERT_TRUE(m.undo());
  pipe({{-3000, -3000, 100}, {-3000, 5000, 100}}, "75φ");
  EXPECT_TRUE(doc::pipeClashes(m.document()).empty());
}

TEST_F(DetailRest3Clash, TheServicesPlanRingsAndNumbersThem) {
  frame();
  const Box stem = of("foundation_stem");
  const double x = stem.x0 + 400.0, z = stem.z1 - 60.0;
  pipe({{x, stem.y0 - 800, z}, {x, stem.y0 + 800, z}}, "75φ");
  const auto view = [&](bool full) {
    draw::ViewSpec spec = draw::planView(stem.z1 + 1500);
    spec.depth = 2500, spec.mep = true, spec.paperScale = 50, spec.workInFull = full;
    const auto made = draw::makeView(m.document(), spec);
    EXPECT_TRUE(made) << made.error();
    return made ? *made : draw::View{};
  };
  const auto told = [](const draw::View& v) {
    return std::count_if(v.calculationNotes.begin(), v.calculationNotes.end(), [](const std::string& n) { return has(n, "要確認：配管が構造に当たる所"); });
  };
  const auto work = view(true);
  EXPECT_EQ(told(work), 1);
  bool marked = false;
  for (const Item& i : work.items) marked = marked || (i.kind == Item::Kind::Text && i.text == "S1" && i.height >= 2.5);
  for (const auto& b : work.bracingMarks) marked = marked || (b.text == "S1" && b.height >= 2.5);
  EXPECT_TRUE(marked);
  EXPECT_TRUE(std::any_of(work.items.begin(), work.items.end(), [](const Item& i) { return i.kind == Item::Kind::Arc && i.rgb == 0xD00000 && i.radius > 0; }));
  EXPECT_EQ(told(view(false)), 0);  // the application's plan as before
  // Another beside it: one ring, both numbers.
  pipe({{x + 40, stem.y0 - 800, z}, {x + 40, stem.y0 + 800, z}}, "50φ");
  const auto two = view(true);
  EXPECT_EQ(std::count_if(two.items.begin(), two.items.end(), [](const Item& i) { return i.kind == Item::Kind::Arc && i.rgb == 0xD00000; }), 1);
  EXPECT_TRUE(std::any_of(two.items.begin(), two.items.end(), [](const Item& i) { return i.text == "S1・S2"; }) ||
              std::any_of(two.bracingMarks.begin(), two.bracingMarks.end(), [](const auto& b) { return b.text == "S1・S2"; }));
}
}  // namespace
