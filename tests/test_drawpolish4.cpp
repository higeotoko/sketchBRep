// Lane drawpolish4 (docs/lanes/drawpolish4.md): what does not fit when the frame, the slab's bars and the wall's devices are
// made as they are drawn, told on the construction set's sheets only; the 種類の表 with every slope there is.
#include <gtest/gtest.h>
#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SiteFit.h"
#include "sbr/draw/Drawing.h"

using json = nlohmann::json;
namespace doc = sbr::doc;
namespace draw = sbr::draw;

namespace {
bool has(const std::string& s, const std::string& part) { return s.find(part) != std::string::npos; }

struct Polish4 : testing::Test {
  doc::Modeler m;
  sbr::api::CommandApi api{m};
  json ok(const std::string& command, json args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 800);
    return r.value("result", json());
  }
  doc::ObjectId member(const char* role, const gp_Pnt& a, const gp_Pnt& b, double width, double depth) {
    doc::Modeler::MemberSpec s;
    s.start = a, s.end = b;
    s.section.width = width, s.section.depth = depth;
    s.role = role;
    s.materialClass = "timber";
    const auto r = m.createMember(s);
    EXPECT_TRUE(r) << (r ? "" : r.error());
    return r ? *r : "";
  }
  std::vector<doc::SiteFit> of(const std::string& kind) {
    std::vector<doc::SiteFit> out;
    for (doc::SiteFit& f : doc::siteFits(m.document()))
      if (f.kind == kind) out.push_back(std::move(f));
    return out;
  }
};
}  // namespace

TEST_F(Polish4, AStudThatDoesNotReachItsBeamIsTold) {
  member("sill", {0, 0, 60}, {3000, 0, 60}, 120, 120);     // top 120
  member("eave_beam", {0, 0, 2900}, {3000, 0, 2900}, 120, 200);  // underside 2,800
  member("stud", {500, 0, 120}, {500, 0, 2760}, 45, 105);   // 40 short
  member("stud", {1000, 0, 120}, {1000, 0, 2800}, 45, 105);  // reaches
  const auto fits = of("stud_short");
  ASSERT_EQ(fits.size(), 1u);
  EXPECT_TRUE(has(fits.front().text, "間柱 1 本") && has(fits.front().text, "上の桁に 40 mm")) << fits.front().text;
  EXPECT_TRUE(fits.front().elsewhere);
}

TEST_F(Polish4, ALongTimberWithNoJointAndAStubAreTold) {
  member("roof_beam", {0, 0, 2900}, {8226, 0, 2900}, 120, 240);
  member("roof_beam", {0, 910, 2900}, {5400, 910, 2900}, 120, 240);
  member("sill", {0, 0, 60}, {36, 0, 60}, 105, 105);
  const auto fits = of("over_stock");
  ASSERT_EQ(fits.size(), 1u);
  EXPECT_TRUE(has(fits.front().text, "小屋梁 1 本") && has(fits.front().text, "8226 mm")) << fits.front().text;
  const auto stubs = of("short_piece");
  ASSERT_EQ(stubs.size(), 1u);
  EXPECT_TRUE(has(stubs.front().text, "土台") && has(stubs.front().text, "36 mm")) << stubs.front().text;
}

TEST_F(Polish4, ABoardInTheJoistsAndAFanAwayFromTheWallsAreTold) {
  ok("set_levels", {{"levels", json::array({{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 600}}})}});
  ok("create_slab", {{"outline", {{0, 0}, {3000, 0}, {3000, 3000}, {0, 3000}}}, {"top", 600}, {"thickness", 24}});
  member("joist", {500, 100, 570}, {500, 2900, 570}, 45, 60);  // its top at 1FL
  const auto fits = of("board_in_joists");
  ASSERT_EQ(fits.size(), 1u);
  EXPECT_TRUE(has(fits.front().text, "1FL") && has(fits.front().text, "24 mm 重なる")) << fits.front().text;
  EXPECT_TRUE(of("insulation_over_joist").empty());
  std::vector<std::string> slabs;
  for (const doc::Object& o : m.document().objects())
    if (const auto k = o.attributes.find("kind"); k != o.attributes.end() && k->second == "slab") slabs.push_back(o.id);
  ok("set_insulation", {{"ids", slabs}, {"material", "押出法ポリスチレンフォーム 3種"}, {"thickness_mm", 65}, {"conductivity", 0.028}, {"placement", "fill"}, {"source", "確認用"}});
  EXPECT_EQ(of("insulation_over_joist").size(), 1u);
  // base501: the 矩計図 names that insulation, and says it does not go in.
  std::string onSection;
  for (const std::string& n : siteFitNotes(siteFits(m.document()), "矩計図")) onSection += n;
  EXPECT_TRUE(has(onSection, "根太の高さ") && has(onSection, "24 mm 重なる")) << onSection;
  ok("create_wall", {{"points", {{0, 0}, {3000, 0}}}, {"thickness", 120}, {"base", 600}, {"height", 2400}});
  ASSERT_TRUE(m.placeDevice("exhaust_fan", gp_Pnt(1000, 60, 2700), gp_Dir(0, -1, 0), ""));
  EXPECT_TRUE(of("device_off_wall").empty());
  ASSERT_TRUE(m.placeDevice("exhaust_fan", gp_Pnt(1000, 900, 2700), gp_Dir(0, -1, 0), ""));
  EXPECT_EQ(of("device_off_wall").size(), 1u);
}

TEST_F(Polish4, TheSlabsBarsMustGoInItsThickness) {
  const json box = ok("create_box", {{"origin", {0, 0, 0}}, {"width", 1000}, {"depth", 1000}, {"height", 150}});
  const auto plan = [&](double thickness, int layers) {
    json p;
    p["inputs"] = {{"type", "mat"}, {"slab_thickness", thickness},
                   {"rebar", {{"cover_base", 60}, {"cover_stem", 40}, {"slab", {{"bar", "D13"}, {"pitch", 300}, {"both_ways", true}, {"layers", layers}}}}}};
    EXPECT_TRUE(m.setAttribute({box.at("id").get<std::string>()}, "foundation_plan", p.dump()));
  };
  plan(150, 2);
  ASSERT_EQ(of("slab_bars").size(), 1u);
  EXPECT_TRUE(has(of("slab_bars").front().text, "52 mm")) << of("slab_bars").front().text;
  plan(200, 2);
  EXPECT_TRUE(of("slab_bars").empty());
  plan(150, 1);
  EXPECT_TRUE(of("slab_bars").empty());
}

TEST_F(Polish4, TheTypesTableHasEverySlope) {
  const json a = ok("create_roof", {{"outline", {{0, 0}, {6000, 0}, {6000, 4000}, {0, 4000}}}, {"height", 3000}, {"pitch", 4}, {"kind", "hip"}});
  const json b = ok("create_roof", {{"outline", {{0, 6000}, {6000, 6000}, {6000, 8000}, {0, 8000}}}, {"height", 2500}, {"pitch", 1.5}, {"kind", "shed"}});
  ASSERT_TRUE(m.setAttribute({a.at("id").get<std::string>(), b.at("id").get<std::string>()}, "type_name", "金属屋根"));
  const draw::Table t = doc::scheduleTable(m.document(), 4);
  // (a row for each: lane housefix1)
  std::string slopes;
  for (const auto& r : t.rows) slopes += r[4] + "/";
  EXPECT_TRUE(has(slopes, "4.0") && has(slopes, "1.5")) << slopes;
}

// Lane drawreview5 (例題E・K・N): a 垂木's joint is told only where the short piece stands out past its last support, by the
// name of what is under it, and on the 伏図 of that roof (the 小屋伏図 or the 下屋伏図).
TEST_F(Polish4, ARaftersJointIsToldByItsSupportOnItsOwnSheet) {
  const auto framed = [&](const doc::ObjectId& id, const std::string& key) {
    ASSERT_TRUE(m.setAttribute({id}, "frame_key", key));
    ok("set_tag", {{"id", id}, {"tag", "小屋組"}});
  };
  // A slope of 4/10 up from the 桁 (its top 6,200 at Y 0) to the 棟木 at Y 3,640; the 桁 stops at X 2,200.
  framed(member("eave_beam", {0, 0, 6080}, {2200, 0, 6080}, 120, 240), "eave");
  framed(member("purlin", {0, 910, 6511.5}, {3000, 910, 6511.5}, 105, 105), "purlin/1");
  framed(member("purlin", {0, 2730, 7239.5}, {3000, 2730, 7239.5}, 105, 105), "purlin/2");
  framed(member("ridge", {0, 3640, 7603.5}, {3000, 3640, 7603.5}, 105, 105), "ridge");
  const auto rafter = [&](const std::string& key, double x, double jointAt) {
    const auto axis = [&](double y) { return gp_Pnt(x, y, 6232.3 + 0.4 * y); };
    const doc::ObjectId id = member("rafter", axis(-600), axis(3640), 45, 60);
    framed(id, key);
    const gp_Pnt p = axis(jointAt);
    framed(member("joint", p, {p.X(), p.Y(), p.Z() + 20}, 20, 20), key + "/joint/0");
    return id;
  };
  const doc::ObjectId eaves = rafter("r1", 1000, 0);  // over the 桁: 600 stands out
  rafter("r2", 2000, 2730);                           // up to the 棟木: rests at both ends
  rafter("r3", 2600, 910);                            // past the 桁's end: over the 母屋
  const auto fits = of("joint_at_eaves");
  ASSERT_EQ(fits.size(), 2u);
  EXPECT_TRUE(has(fits[0].text, "垂木 1 本") && has(fits[0].text, "軒桁の上") && has(fits[0].text, "軒先へ")) << fits[0].text;
  EXPECT_TRUE(has(fits[1].text, "垂木 1 本") && has(fits[1].text, "母屋の上") && has(fits[1].text, "軒先へ")) << fits[1].text;
  // The first is the 下屋's: on the 下屋伏図 only, the other on the 小屋伏図 only.
  ASSERT_TRUE(m.setAttribute({eaves}, "roof_zone", "lower"));
  const auto notes = [&](const char* zone, const char* title) {
    const auto roof = draw::framingView(m.document(), "roof", "", false, {});
    EXPECT_TRUE(roof.ok());
    if (!roof.ok()) return std::string();
    draw::ViewSpec spec = *roof;
    spec.forWork = true, spec.roofZone = zone, spec.title = title;
    const auto view = draw::makeView(m.document(), spec);
    EXPECT_TRUE(view.ok());
    std::string all;
    if (view.ok()) {
      for (const std::string& n : view->calculationNotes) all += n + "\n";
      for (const std::string& n : view->leftOutWords) all += n + "\n";  // lane plainframe1 (10): what is to be checked is in the check's list
    }
    return all;
  };
  const std::string upper = notes("main", "小屋伏図"), lower = notes("lower", "下屋伏図");
  EXPECT_TRUE(has(upper, "母屋の上にあり") && !has(upper, "軒桁の上にあり")) << upper;
  EXPECT_TRUE(has(lower, "軒桁の上にあり") && !has(lower, "母屋の上にあり")) << lower;
}

// Lane drawreview5 (例題E・F・G): the 受け梁 is the beam that runs on under the upper column, not one stopping at its foot; the
// 窓柱・戸の柱 left without the marks are told, on the 2階床伏図 and the 軸組図 alike.
TEST_F(Polish4, TheBeamUnderAnUpperColumnIsTheOneThatRunsOn) {
  const auto tagged = [&](const doc::ObjectId& id, const char* tag, std::vector<std::pair<const char*, const char*>> attributes) {
    ok("set_tag", {{"id", id}, {"tag", tag}});
    for (const auto& [key, value] : attributes) ASSERT_TRUE(m.setAttribute({id}, key, value));
  };
  tagged(member("rim_beam", {0, 0, 3352}, {3640, 0, 3352}, 120, 240), "2階床組", {{"carries_column", "c"}});
  tagged(member("floor_beam", {1820, 0, 3352}, {1820, 1820, 3352}, 120, 240), "2階床組", {{"carries_column", "c"}});
  tagged(member("column", {1820, 0, 3472}, {1820, 0, 5960}, 105, 105), "2階軸組", {{"upper_column_on_beam", "1階の開口の上"}});
  tagged(member("column", {900, 0, 3472}, {900, 0, 5960}, 105, 105), "2階軸組", {{"opening_post", "窓柱"}});
  const auto plan = draw::framingView(m.document(), "second_floor", "", false, {});
  ASSERT_TRUE(plan.ok());
  const auto view = draw::makeView(m.document(), *plan);
  ASSERT_TRUE(view.ok());
  int alongX = 0, alongY = 0;
  for (const auto& i : view->items) {
    if (i.kind != draw::Item::Kind::Line || i.pen != draw::Pen::Cut || i.points.size() != 2) continue;
    alongX += std::abs(i.points[0].X() - i.points[1].X()) > 3000;
    alongY += std::abs(i.points[0].Y() - i.points[1].Y()) > 1000;
  }
  EXPECT_EQ(alongX, 1);
  EXPECT_EQ(alongY, 0);
  const auto told = [](const draw::View& v) {
    // lane plainframe1 (10): told in the check's list, not on the paper (the two sentences apart)
    const auto& left = v.leftOutWords;
    return std::any_of(left.begin(), left.end(), [](const std::string& n) { return has(n, "窓柱・戸の柱"); }) &&
           std::any_of(left.begin(), left.end(), [](const std::string& n) { return has(n, "1 本"); });
  };
  EXPECT_TRUE(told(*view));
  draw::ViewSpec s = draw::sectionView(gp_Pnt(1820, -150, 0), gp_Dir(0, -1, 0));
  s.sectionDepth = 300;
  s.tags = {"2階床組", "2階軸組"};
  s.memberLabels = true;
  s.fill = false;
  const auto elevation = draw::makeView(m.document(), s);
  ASSERT_TRUE(elevation.ok()) << elevation.error();
  EXPECT_EQ(std::count_if(elevation->bracingMarks.begin(), elevation->bracingMarks.end(), [](const auto& b) { return b.text == "上階柱"; }), 1);
  EXPECT_EQ(std::count_if(elevation->bracingMarks.begin(), elevation->bracingMarks.end(), [](const auto& b) { return b.text == "受け梁"; }), 1);
  EXPECT_TRUE(told(*elevation));
}

// Lane drawreview5 (例題G・N): an inner wall of 「柱・間柱」 with no 間柱 in the model is told; with one in it, not.
TEST_F(Polish4, AnInnerWallWithNoStudsIsTold) {
  // The outer walls round it: a wall by itself is an outer one.
  ok("create_wall", {{"points", {{-3000, -3000}, {6000, -3000}, {6000, 3000}, {-3000, 3000}, {-3000, -3000}}}, {"thickness", 120}, {"base", 600}, {"height", 2400}});
  ok("create_wall", {{"points", {{0, 0}, {3000, 0}}}, {"type", "interior_board"}, {"base", 600}, {"height", 2400}});
  EXPECT_TRUE(doc::innerStudsNote(m.document()).empty());  // no frame: nothing counted
  ASSERT_TRUE(m.setAttribute({member("column", {0, 0, 540}, {0, 0, 3200}, 105, 105)}, "frame_key", "column/0/0/1"));
  EXPECT_TRUE(has(doc::innerStudsNote(m.document()), "内壁 1 枚")) << doc::innerStudsNote(m.document());
  member("stud", {1500, 0, 540}, {1500, 0, 3200}, 30, 105);
  EXPECT_TRUE(doc::innerStudsNote(m.document()).empty()) << doc::innerStudsNote(m.document());
}
