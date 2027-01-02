// Lane workset3 (docs/lanes/workset3.md): the inside of the examples H, E and K read as a carpenter, the finishers, the joiner and the
// plumber would: what is asked for a material that has no such thing, what is on one sheet and not on the next, what is written on it.
#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <nlohmann/json.hpp>
#include <set>
#include <string>
#include <vector>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/BuildUpPictures.h"
#include "sbr/doc/BuildUps.h"
#include "sbr/doc/CeilingPlan.h"
#include "sbr/doc/FinishMaterials.h"
#include "sbr/doc/FurnishingSheets.h"
#include "sbr/doc/InteriorDetailSheets.h"
#include "sbr/doc/JoineryElevations.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/NativeFormat.h"
#include "sbr/doc/PartialDetails.h"
#include "sbr/doc/SectionDetails.h"
#include "sbr/doc/SiteFit.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;
using draw::Item;

namespace {
bool has(const std::string& s, const std::string& part) { return s.find(part) != std::string::npos; }
const FinishField& field(const std::string& key) {
  for (const FinishField& f : finishFields())
    if (key == f.key) return f;
  ADD_FAILURE() << key;
  return finishFields().front();
}
struct Workset3 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json ok(const std::string& command, json args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 1500);
    return r.value("result", json::object());
  }
  void open(const std::string& name) {
    const Status s = loadDocument(m.document(), std::string(SBR_SOURCE_DIR) + "/examples/example_" + name + ".sbr");
    ASSERT_TRUE(s) << s.message();
  }
  void house(const char* floor, const char* wall, const char* skirting) {
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", -600}}, {{"name", "1FL"}, {"elevation", 0}}}}});
    ok("create_wall", {{"points", {{0, 0}, {3640, 0}, {3640, 3640}, {0, 3640}, {0, 0}}}, {"type", "exterior_siding"}, {"height", 2700}});
    const json id = ok("create_room", {{"at", {1800, 1800}}, {"name", "居間・食堂"}})["id"];
    ok("set_room_finish", {{"id", id}, {"floor", floor}, {"wall", wall}, {"ceiling", wall}, {"skirting", skirting}, {"ceiling_height", 2400}});
  }
  std::optional<FinishRow> row(const std::string& material) const {
    for (const FinishRow& r : finishList(m.document()).rows)
      if (r.material == material) return r;
    ADD_FAILURE() << material;
    return std::nullopt;
  }
  std::set<std::string> missing(const std::string& material) {
    const json said = ok("finish_materials");
    for (const json& r : said["materials"])
      if (r.value("material", std::string()) == material) return r["missing"].get<std::set<std::string>>();
    ADD_FAILURE() << material;
    return {};
  }
  static std::string words(const draw::View& v) {
    std::string out;
    for (const Item& i : v.items)
      if (i.kind == Item::Kind::Text) out += i.text + "\n";
    return out;
  }
};
}  // namespace

// ---- 1. the list of the finishes
TEST_F(Workset3, OnlyWhatThatKindOfMaterialHasIsAsked) {
  for (const char* unpainted : {"ビニルクロス", "本畳 厚 55", "磁器質タイル 300角", "クッションフロア", "ソフト巾木 H60", "珪藻土", "樹脂製廻り縁"})
    EXPECT_FALSE(finishAsks(unpainted, field("coat"))) << unpainted;
  for (const char* painted : {"木製巾木", "複合フローリング 厚 12", "シナ合板 塗装", "クロス下地の上 艶消し塗装", "見た事の無い材"})
    EXPECT_TRUE(finishAsks(painted, field("coat"))) << painted;
  EXPECT_FALSE(finishAsks("ビニルクロス", field("size")));
  EXPECT_TRUE(finishAsks("磁器質タイル", field("size")));
  for (const char* key : {"maker", "product", "color"}) EXPECT_TRUE(finishAsks("ビニルクロス", field(key))) << key;
}

TEST_F(Workset3, TheThicknessInAMaterialsNameIsNotAskedAgain) {
  house("複合フローリング 厚 12", "ビニルクロス", "木製巾木 H60");
  const auto floor = row("複合フローリング 厚 12"), cloth = row("ビニルクロス"), skirting = row("木製巾木 H60");
  ASSERT_TRUE(floor && cloth && skirting);
  EXPECT_EQ(floor->thickness, std::vector<double>{12.0});
  EXPECT_FALSE(has(floor->cell(field("size")), "未入力")) << floor->cell(field("size"));
  EXPECT_EQ(cloth->cell(field("coat")), "―");
  EXPECT_EQ(cloth->cell(field("size")), "―");
  EXPECT_EQ(cloth->cell(field("color")), "未入力");
  // Its height is not its thickness.
  EXPECT_TRUE(skirting->thickness.empty());
  EXPECT_EQ(skirting->cell(field("size")), "H60、厚さ 未入力");
  // The commands' word for what is missing is the table's.
  EXPECT_EQ(missing("ビニルクロス"), (std::set<std::string>{"maker", "product", "color"}));
  EXPECT_FALSE(missing("複合フローリング 厚 12").count("size"));
  EXPECT_TRUE(missing("木製巾木 H60").count("size"));
  // What a person gives is written, asked or not.
  ok("set_finish_materials", {{"materials", {{{"material", "ビニルクロス"}, {"coat", "織物調"}}}}});
  EXPECT_EQ(row("ビニルクロス")->cell(field("coat")), "織物調");
}

// ---- 2. the build-ups
TEST_F(Workset3, AFloorsInsulationUnderItsBoardsIsOnItsPicture) {
  open("k");
  const auto all = buildUps(m.document()).list;
  const auto fs1 = std::find_if(all.begin(), all.end(), [](const BuildUp& b) { return b.code == "FS1"; });
  ASSERT_NE(fs1, all.end());
  EXPECT_NEAR(fs1->insulationUnder, 65.0, 1e-6);
  std::string said;
  for (const auto& p : buildUpPictures(m.document())) said += words(p.view);
  said.erase(std::remove(said.begin(), said.end(), '\n'), said.end());  // (a leader's words are on several lines)
  EXPECT_TRUE(has(said, "床板の下、床組の間（厚さの計に入れない）")) << said;
  EXPECT_TRUE(has(said, "廻り縁")) << said;  // C2 and C3 differ by it alone
  EXPECT_TRUE(has(said, "（厚さは仕上材の一覧）")) << said;
  EXPECT_FALSE(has(said, "フローリング（厚さ 未入力）")) << said;
}

TEST_F(Workset3, TheKanabakariHasThatInsulationToo) {
  open("k");
  const auto drawings = kanabakariDrawings(m.document(), "A3", true);
  ASSERT_FALSE(drawings.empty());
  const draw::View& v = drawings.front().view;
  EXPECT_TRUE(v.hatchPatterns.count(6));  // the foam's, in the legend
  // Its lower face 65 mm under the 大引's top, stopping at each 大引: level lines 0.13 wide.
  // (Lane plainelev1: the lists' leaders and what is laid under the slab are as thin: the foam's are the level with a 大引 90 wide
  // between each two.)
  std::map<long, std::vector<std::pair<double, double>>> levels;
  for (const Item& i : v.items)
    if (i.kind == Item::Kind::Line && std::abs(i.width - 0.13) < 1e-9 && i.points.size() == 2 && std::abs(i.points[0].Y() - i.points[1].Y()) < 1e-6)
      levels[std::lround(i.points[0].Y())].push_back({std::min(i.points[0].X(), i.points[1].X()), std::max(i.points[0].X(), i.points[1].X())});
  int foam = 0;
  for (auto& [y, under] : levels) {
    std::sort(under.begin(), under.end());
    bool stops = under.size() >= 2;
    for (std::size_t i = 1; i < under.size(); ++i) stops = stops && under[i].first - under[i - 1].second >= 80.0 && under[i].first - under[i - 1].second <= 100.0;
    foam += stops ? 1 : 0;
  }
  EXPECT_EQ(foam, 1);
}

TEST_F(Workset3, RoomsOfOneNameOnTwoStoreysAreToldApart) {
  open("k");
  std::map<std::string, int> times;
  for (const auto& [id, name] : roomPlaceNames(m.document())) ++times[name];
  for (const auto& [name, n] : times)
    if (has(name, "FL）")) {
      EXPECT_EQ(n, 1) << name;
    }
  EXPECT_TRUE(times.count("トイレ（1FL）") && times.count("トイレ（2FL）"));
}

// ---- 3. the interior elevations
TEST_F(Workset3, AThingBehindTheUnitBathIsNotNamedOnIt) {
  open("e");
  int looks = 0, behind = 0;
  for (const auto& sheet : interiorDetailSheets(m.document()))
    for (const Item& i : sheet.view.items)
      if (i.kind == Item::Kind::Text) looks += has(i.text, "ユニットバス"), behind += has(i.text, "洗濯機パン");
  EXPECT_GT(looks, 0);
  // The laundry pan is seen from the other sides, and not through the bath.
  EXPECT_GT(behind, 0);
  EXPECT_LT(behind, 4);
}

// Each opening's mark is in its opening and no height's value is on a mark: H and K had them led out across each other.
TEST_F(Workset3, AnOpeningsMarkAndItsHeightAreBothInIt) {
  for (const char* name : {"h", "k"}) {
    open(name);
    for (const auto& sheet : interiorDetailSheets(m.document())) {
      const double sp = sheet.scale;
      std::vector<const Item*> marks;
      for (const Item& i : sheet.view.items)
        if (i.kind == Item::Kind::Text && i.text.size() <= 4 && (i.text.rfind("WD", 0) == 0 || i.text.rfind("AW", 0) == 0 || i.text.rfind("AD", 0) == 0)) marks.push_back(&i);
      for (const auto& d : sheet.view.dimensions) {
        if (std::abs(d.a.X() - d.b.X()) > 0.5 || has(d.text, "CH")) continue;
        const double line = d.a.X() + d.offset.X(), y0 = std::min(d.a.Y(), d.b.Y()), y1 = std::max(d.a.Y(), d.b.Y());
        for (const Item* t : marks)
          if (t->points[0].Y() > y0 && t->points[0].Y() < y1) {
            EXPECT_GT(std::abs(t->points[0].X() - line), 1.5 * sp) << name << " " << sheet.name << " " << t->text << " on " << d.text;
          }
      }
    }
  }
}

// The small window (600 wide) of H's 2階 toilet, where the mark and the height have no room together: the mark is in it.
TEST_F(Workset3, ASmallWindowKeepsItsMark) {
  open("h");
  int marks = 0;
  for (const auto& sheet : interiorDetailSheets(m.document()))
    for (const Item& i : sheet.view.items)
      if (i.kind == Item::Kind::Text && i.text == "AW1") {
        ++marks;
        const bool in = std::any_of(sheet.view.dimensions.begin(), sheet.view.dimensions.end(), [&](const auto& d) {
          return std::abs(std::abs(d.a.X() - d.b.X()) - 600.0) < 1.0 && i.points[0].X() > std::min(d.a.X(), d.b.X()) && i.points[0].X() < std::max(d.a.X(), d.b.X());
        });
        EXPECT_TRUE(in) << sheet.name;
      }
  EXPECT_GT(marks, 0);
}

// H's 2階 ホール: the floor's symbol pointed at the stair's hole. Its foot is over boards that are cut.
TEST_F(Workset3, TheFloorsSymbolIsAtAFloor) {
  open("h");
  int feet = 0;
  for (const auto& sheet : interiorDetailSheets(m.document())) {
    if (!has(sheet.name, "2FL")) continue;
    const auto& items = sheet.view.items;
    for (std::size_t k = 0; k + 1 < items.size(); ++k) {
      if (items[k].kind != Item::Kind::Line || items[k].pen != draw::Pen::Text || items[k + 1].kind != Item::Kind::Fill || items[k + 1].points.size() != 12) continue;
      const gp_Pnt2d foot = items[k].points[0];
      if (items[k].points[1].Y() < foot.Y()) continue;  // the ceiling's
      ++feet;
      // The boards' top as cut, under the finish: over the hole there is only the floor's own line.
      const bool floor = std::any_of(items.begin(), items.end(), [&](const Item& i) {
        if (i.kind != Item::Kind::Line || i.pen != draw::Pen::Cut) return false;
        const gp_Pnt2d &p = i.points[0], &q = i.points[1];
        return std::max(p.Y(), q.Y()) < foot.Y() - 3.0 && std::min(p.Y(), q.Y()) > foot.Y() - 30.0 && std::min(p.X(), q.X()) <= foot.X() && std::max(p.X(), q.X()) >= foot.X();
      });
      EXPECT_TRUE(floor) << sheet.name << " x " << foot.X();
    }
  }
  EXPECT_GT(feet, 5);
}

TEST_F(Workset3, AnOpeningThroughTheCeilingIsMeasuredToIt) {
  open("h");
  int past = 0;
  for (const auto& sheet : interiorDetailSheets(m.document())) {
    std::vector<std::array<double, 3>> rooms;  // the ceiling heights' dimensions
    for (const auto& d : sheet.view.dimensions)
      if (has(d.text, "CH=")) rooms.push_back({std::max(d.a.Y(), d.b.Y()), std::min(d.a.Y(), d.b.Y()), d.a.X()});
    for (const auto& d : sheet.view.dimensions) {
      if (std::abs(d.a.X() - d.b.X()) > 0.5 || has(d.text, "CH=")) continue;
      const double y1 = std::max(d.a.Y(), d.b.Y()), y0 = std::min(d.a.Y(), d.b.Y());
      for (const auto& r : rooms)
        if (y0 >= r[1] - 1.0 && y0 < r[0] && r[2] > d.a.X() && r[2] - d.a.X() < 4000.0) past += y1 > r[0] + 1.0;
    }
  }
  EXPECT_EQ(past, 0);
}

TEST_F(Workset3, TheCeilingsSymbolIsAtTheCeilingAndTheVoidIsSaid) {
  open("k");
  int said = 0;
  for (const auto& sheet : interiorDetailSheets(m.document()))
    for (const Item& i : sheet.view.items) said += i.kind == Item::Kind::Text && i.text == "吹抜け";
  EXPECT_GE(said, 1);
}

TEST_F(Workset3, AFittingsHeightIsWrittenOnceInItsRow) {
  open("e");
  auto spec = draw::planView(2000);
  int rows = 0;
  for (double z = 1500.0; z < 6500.0; z += 1000.0) {
    spec.frame = gp_Ax3(gp_Pnt(0, 0, z), gp::DZ(), gp::DX());
    for (const auto& t : ceilingPlanTables(m.document(), spec))
      if (has(t.title, "器具表"))
        for (const auto& r : t.rows) {
          ++rows;
          EXPECT_FALSE(has(r[3], "2,100") && has(r[5], "FL+2100")) << r[5];
        }
  }
  EXPECT_GT(rows, 0);
}

TEST_F(Workset3, ALightAtACeilingHatchIsTold) {
  const auto told = [](const Document& d) {
    std::vector<std::string> out;
    for (const SiteFit& f : siteFits(d))
      if (f.kind == "ceiling_hatch_light") out.push_back(f.text);
    return out;
  };
  ASSERT_TRUE(m.placeDevice("ceiling_hatch", gp_Pnt(1000, 1000, 2400), gp_Dir(0, 0, -1), "450×450"));
  ASSERT_TRUE(m.placeDevice("downlight", gp_Pnt(1400, 1000, 2400), gp_Dir(0, 0, -1), ""));
  ASSERT_TRUE(m.placeDevice("downlight", gp_Pnt(1000, 1000, 5400), gp_Dir(0, 0, -1), ""));  // the next storey's
  EXPECT_TRUE(told(m.document()).empty());
  ASSERT_TRUE(m.placeDevice("downlight", gp_Pnt(1000, 727, 2400), gp_Dir(0, 0, -1), ""));
  const auto near = told(m.document());
  ASSERT_EQ(near.size(), 1u);
  EXPECT_TRUE(has(near[0], "ダウンライト") && has(near[0], "縁から 48 mm")) << near[0];
}

// 例題K: the 1FL's hatch, 500 mm under the 2FL, was told on the 2FL's 天井伏図 and not on its own.
TEST_F(Workset3, ACeilingsMisfitIsOnItsOwnStoreysSheet) {
  open("k");
  const auto notes = [&](const char* sheet) {
    std::string all;
    for (const std::string& n : siteFitNotes(siteFits(m.document()), sheet)) all += n + "\n";
    return all;
  };
  const std::string first = notes("1FL 天井伏図"), second = notes("2FL 天井伏図");
  EXPECT_TRUE(has(first, "ダウンライト（X6・Y11）") && has(first, "天井点検口（Y11 通り X6〜X7）")) << first;
  EXPECT_FALSE(has(first, "Y3 通り X1〜X2")) << first;
  EXPECT_TRUE(has(second, "天井点検口（Y3 通り X1〜X2）")) << second;
  EXPECT_FALSE(has(second, "Y11")) << second;
}

// A list of rooms in a note is told apart from a room named 「玄関・ホール」.
TEST_F(Workset3, TheRoomsOfANoteAreToldApart) {
  open("k");
  std::string notes;
  for (const std::string& n : furnishingTable(m.document()).notes) notes += n + "\n";
  EXPECT_TRUE(has(notes, "押入、玄関・ホール、")) << notes;
}

// ---- 4. the joinery
// 「戸 WD2」 pointed at the wall's line beside the leaf, and the gap from the door's foot down to the boards had no word.
TEST_F(Workset3, AnInnerDoorsDetailPointsAtTheLeafAndTellsTheFloor) {
  open("h");
  bool door = false, floor = false;
  for (const auto& d : partialDetails(m.document())) {
    if (!has(d.name, "室内の戸まわり")) continue;
    for (const auto& k : d.view.members) {
      if (k.text.rfind("戸 WD", 0) == 0) {
        door = true;
        EXPECT_GT(std::abs(k.at.X()), 15.0) << k.text;
      }
      floor = floor || (has(k.text, "床の仕上げ フローリング") && has(k.text, "下地まで 16"));
    }
  }
  EXPECT_TRUE(door);
  EXPECT_TRUE(floor);
}

// 例題K has the floor's mark there too: one leader with both, not two to the same board.
TEST_F(Workset3, TheFloorUnderAnInnerDoorHasOneLeader) {
  open("k");
  std::vector<std::string> floor;
  for (const auto& d : partialDetails(m.document()))
    if (has(d.name, "室内の戸まわり"))
      for (const auto& k : d.view.members)
        if (has(k.text, "床の仕上げ")) floor.push_back(k.text);
  ASSERT_EQ(floor.size(), 1u);
  EXPECT_TRUE(has(floor[0], "FF3 床の仕上げ フローリング") && has(floor[0], "下地まで 12")) << floor[0];
}

TEST_F(Workset3, NoLineOfAJoinerysWordsBeginsWithItsComma) {
  for (const char* name : {"h", "e"}) {
    open(name);
    for (const auto& sheet : joineryElevationSheets(m.document()))
      for (const Item& i : sheet.view.items) {
        if (i.kind != Item::Kind::Text) continue;
        for (const std::string closing : {"、", "。", "）", "・"}) EXPECT_NE(i.text.rfind(closing, 0), 0u) << i.text;
        const std::string opening = "（";  // nor ends with what opens the next
        EXPECT_FALSE(i.text.size() >= opening.size() && i.text.compare(i.text.size() - opening.size(), opening.size(), opening) == 0) << i.text;
      }
  }
}
