// Lane precut1 (docs/lanes/precut1.md): the construction set's (実施図) structure sheets read by who cuts the timber and who
// builds the foundation, on a small two-storey house of these tests' own; the other sets have none of it but the counts of the
// 部材符号表 and the rows of the 接合金物の一覧 (lane drawreview5).
#include <gtest/gtest.h>
#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include <Bnd_Box.hxx>
#include <gp_Pnt.hxx>
#include <gp_Trsf.hxx>

#include "../src/core/src/PrecutTables.h"
#include "ExampleHouse.h"
#include "sbr/ConstructionQuantity.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/ConstructionSet.h"
#include "sbr/doc/JointDetails.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SubmissionSet.h"
#include "sbr/draw/Drawing.h"

using nlohmann::json;
namespace api = sbr::api;
namespace doc = sbr::doc;
namespace draw = sbr::draw;
using draw::Item;

namespace {
constexpr double M = 910, FL1 = 600, FL2 = 3500, PLATE = 6200;
bool has(const std::string& s, const std::string& part) { return s.find(part) != std::string::npos; }
std::string attr(const doc::Object& o, const char* key) {
  const auto it = o.attributes.find(key);
  return it == o.attributes.end() ? std::string() : it->second;
}

struct House {
  doc::Modeler m;
  api::CommandApi api{m};
  std::map<std::string, doc::DrawingSet> made;
  json ok(const std::string& command, json args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 1500);
    return r.value("result", json::object());
  }
  House() {
    // 8 by 4 bays: the long sides are longer than the stock, so their members are joined
    const json outline = json::array({{0, 0}, {0, 4 * M}, {8 * M, 4 * M}, {8 * M, 0}, {0, 0}});
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", FL1}}, {{"name", "2FL"}, {"elevation", FL2}}}}});
    ok("create_grid", {{"origin", {0, 0, 0}}, {"x_spacings", {M, M, M, M, M, M, M, M}}, {"y_spacings", {M, M, M, M}}});
    ok("create_wall", {{"points", outline}, {"type", "exterior_siding"}, {"base", FL1}, {"height", FL2 - FL1}});
    ok("create_wall", {{"points", outline}, {"type", "exterior_siding"}, {"base", FL2}, {"height", PLATE - FL2}});
    ok("create_wall", {{"points", json::array({{3 * M, 0}, {3 * M, 4 * M}})}, {"type", "interior_board"}, {"base", FL1}, {"height", FL2 - FL1}});
    // a door in the inner wall: its lintel is on no outer line; a window whose sides stand off the grid lines
    ok("place_openings", {{"at", {3 * M, 1.5 * M, FL1 + 1000}}, {"width", 780}, {"height", 2000}, {"sill", 0}});
    ok("place_openings", {{"at", {1.5 * M, 0, FL1 + 1000}}, {"width", 1200}, {"height", 1100}, {"sill", 900}});
    ok("place_openings", {{"at", {5.5 * M, 0, FL2 + 1000}}, {"width", 1200}, {"height", 1100}, {"sill", 900}});
    ok("create_roof", {{"outline", json::array({{0, 0}, {8 * M, 0}, {8 * M, 4 * M}, {0, 4 * M}})}, {"kind", "gable"}, {"height", PLATE},
                       {"pitch", 4}, {"eave", 600}, {"gable_eave", 450}, {"gable_sides", {1, 3}}});
    for (const double z : {FL1, FL2}) ok("create_room", {{"at", {5.5 * M, 2 * M}}, {"base", z}, {"name", "居間"}});
    json args = {{"from_walls", true}};
    args["expected_revision"] = ok("generate_frame", args).value("revision", -1);
    args["preview"] = false;
    const json frame = ok("generate_frame", args);
    ok("generate_foundation", {{"inputs", {{"frame", frame.value("frame", std::string())}}}, {"preview", false}, {"expected_revision", m.history().revision()}});
    ok("place_device", {{"devices", {{{"kind", "floor_hatch"}, {"position", {5 * M, 2 * M, FL1}}}}}});
  }
  const doc::DrawingSet& set(const std::string& purpose) {
    if (const auto it = made.find(purpose); it != made.end()) return it->second;
    doc::DrawingSetSpec spec;
    spec.purpose = purpose;
    spec.paper = "A3";
    const auto drawn = doc::drawingSet(m.document(), spec);
    EXPECT_TRUE(drawn) << drawn.error();
    return made[purpose] = drawn ? *drawn : doc::DrawingSet{};
  }
};

struct Precut1 : testing::Test {
  static inline std::unique_ptr<House> house;
  static void SetUpTestSuite() { house = std::make_unique<House>(); }
  static void TearDownTestSuite() { house.reset(); }
  static const doc::Document& document() { return house->m.document(); }
  // Every sheet whose name has `name` (a plan in parts, a table in pages), as words.
  static std::string words(const std::string& purpose, const std::string& name) {
    const doc::DrawingSet& set = house->set(purpose);
    std::string out;
    for (std::size_t k = 0; k < set.names.size(); ++k) {
      if (!has(set.names[k], name)) continue;
      for (const Item& i : set.sheets[k].items)
        if (i.kind == Item::Kind::Text) out += i.text + "\n";
      for (const std::string& n : set.sheets[k].notes) out += n + "\n";
    }
    return out;
  }
  static std::string work(const std::string& name) { return words(doc::kConstructionPurpose, name); }
  static json parts() { return json::parse(*sbr::construction::takeOff(document(), json{{"visible_only", true}}.dump())).at("parts"); }
  static draw::Table empty(const std::string& mark, const std::string& name, const std::string& section) {
    draw::Table t;
    t.headers = {"符号", "名称", "断面 (mm)", "長さ (mm)", "本数", "樹種等", "等級", "間隔"};
    t.rows = {{mark, name, section, "1", "1", "すぎ", "無等級", ""}};
    return t;
  }
  draw::View framing(const std::string& preset, bool inFull) {
    auto spec = *draw::framingView(document(), preset, "", false, {});
    spec.paperScale = 50;
    spec.workInFull = inFull;
    const auto view = draw::makeView(document(), spec);
    EXPECT_TRUE(view) << view.error();
    return view ? *view : draw::View{};
  }
  static std::string notes(const draw::View& v) {
    std::string out;
    for (const std::string& n : v.calculationNotes) out += n + "\n";
    return out;
  }
};
}  // namespace

// Every member of the names in the table is counted, on whichever sheet it is drawn; the marks no sheet has get their rows.
TEST_F(Precut1, MarksTableCountsTheWholeModel) {
  std::map<std::string, std::map<std::string, int>> model;  // name -> mark -> members
  std::map<std::string, std::string> section;
  for (const json& p : parts()) ++model[p.at("role_name")][p.at("mark")], section[p.at("mark")] = p.at("section");
  for (const char* name : {"火打梁", "間柱", "まぐさ", "垂木", "管柱"}) {
    ASSERT_FALSE(model[name].empty()) << name;
    const std::string first = model[name].begin()->first;
    draw::Table t = empty(first, name, section[first]);
    doc::completeMemberMarks(document(), t);
    std::map<std::string, int> read;
    for (const auto& row : t.rows) read[row[0]] = std::stoi(row[4]);
    EXPECT_EQ(read, model[name]) << name;
  }
  // and in the set: the sheet's row of the 火打梁 has the number of all the floors'
  const int braces = model["火打梁"].begin()->second;
  EXPECT_GT(braces, 4);
  const doc::DrawingSet& set = house->set(doc::kConstructionPurpose);
  bool found = false;
  for (std::size_t k = 0; k < set.names.size(); ++k) {
    if (!has(set.names[k], "部材符号表")) continue;
    for (const Item& mark : set.sheets[k].items) {
      if (mark.kind != Item::Kind::Text || mark.text != model["火打梁"].begin()->first) continue;
      for (const Item& n : set.sheets[k].items)
        found = found || (n.kind == Item::Kind::Text && std::abs(n.points[0].Y() - mark.points[0].Y()) < 0.5 && n.text == std::to_string(braces));
    }
  }
  EXPECT_TRUE(found) << work("部材符号表");
  EXPECT_TRUE(has(work("部材符号表"), "本数は建物の全部の数です"));
}

// Lane drawreview5: the application set's table counts the whole model too (the 火打梁 had the first 伏図's 4).
TEST_F(Precut1, TheApplicationSetsMarksTableCountsTheWholeModel) {
  std::map<std::string, int> model;  // mark -> members
  std::string brace;
  for (const json& p : parts()) {
    ++model[p.at("mark")];
    if (p.at("role_name") == "火打梁") brace = p.at("mark");
  }
  ASSERT_GT(model[brace], 4);
  const doc::DrawingSet& set = house->set("submit");
  int rows = 0;
  for (std::size_t k = 0; k < set.names.size(); ++k) {
    if (set.names[k].rfind("部材符号表", 0) != 0) continue;
    for (const Item& mark : set.sheets[k].items) {
      if (mark.kind != Item::Kind::Text || mark.text != brace) continue;
      ++rows;
      EXPECT_TRUE(std::any_of(set.sheets[k].items.begin(), set.sheets[k].items.end(), [&](const Item& n) {
        return n.kind == Item::Kind::Text && std::abs(n.points[0].Y() - mark.points[0].Y()) < 0.5 && n.text == std::to_string(model[brace]);
      })) << words("submit", "部材符号表");
    }
  }
  EXPECT_EQ(rows, 1) << words("submit", "部材符号表");
  EXPECT_TRUE(has(words("submit", "部材符号表"), "本数は建物の全部の数です"));
}

// 「7280（…＋…）」: the pieces between the joints add up to the member, and are none longer than the stock.
TEST_F(Precut1, JoinedMembersHaveTheirPieces) {
  std::map<std::string, std::size_t> joints;
  for (const auto& [id, at] : doc::jointsInMembers(document())) joints[id] = at.size();
  int joined = 0;
  for (const json& p : parts()) {
    if (p.at("role") != "rim_beam" || !joints.count(p.at("id"))) continue;
    draw::Table t = empty(p.at("mark"), p.at("role_name"), p.at("section"));
    doc::completeMemberMarks(document(), t);
    const std::string& cell = t.rows[0][3];
    ASSERT_TRUE(has(cell, "（") && has(cell, "＋")) << cell;
    // (lane plainframe1 (3): one mark for a section whatever the lengths: 「3640×2本・7280×2本（3790＋3490）」)
    const std::size_t start = cell.rfind("・", cell.find("（"));
    const long long whole = std::stoll(cell.substr(start == std::string::npos ? 0 : start + std::string("・").size()));
    long long sum = 0;
    std::size_t pieces = 1;
    std::string rest = cell.substr(cell.find("（") + std::string("（").size());
    for (std::size_t at = 0;;) {
      const long long piece = std::stoll(rest.substr(at));
      EXPECT_LE(piece, 4000) << cell;
      sum += piece;
      const auto next = rest.find("＋", at);
      if (next == std::string::npos) break;
      at = next + std::string("＋").size(), ++pieces;
    }
    EXPECT_NEAR(static_cast<double>(sum), static_cast<double>(whole), 2.0) << cell;
    EXPECT_EQ(pieces, joints[p.at("id")] + 1) << cell;
    ++joined;
  }
  EXPECT_GE(joined, 2);
}

// 「R01ほか」 is several marks: no count of one of them by it.
TEST_F(Precut1, RowOfSeveralMarksHasNoCountOfItsOwn) {
  std::string mark, section;
  for (const json& p : parts())
    if (p.at("role") == "rafter") mark = p.at("mark"), section = p.at("section");
  ASSERT_FALSE(mark.empty());
  draw::Table t = empty(mark + "ほか", "垂木", section);
  doc::completeMemberMarks(document(), t);
  EXPECT_EQ(t.rows[0][4], "");
  EXPECT_EQ(t.rows[0][3], "符号ごとの行");
  EXPECT_TRUE(std::any_of(t.rows.begin(), t.rows.end(), [&](const auto& r) { return r[0] == mark && !r[4].empty(); }));
}

// Every column, lintel, window sill and brace is on a 軸組図 (within its 150 mm).
TEST_F(Precut1, EveryWallMemberIsOnAFrameElevation) {
  const doc::DrawingSet& set = house->set(doc::kConstructionPurpose);
  std::set<std::string> lines;
  for (const std::string& n : set.names)
    if (const auto at = n.find("通り軸組図"); at != std::string::npos) lines.insert(n.substr(0, at));
  EXPECT_TRUE(lines.count("X4")) << "the inner wall's lintel";
  int members = 0;
  for (const doc::Object& o : document().objects()) {
    const std::string kind = attr(o, "kind");
    if (kind != "column" && kind != "through_column" && kind != "lintel" && kind != "window_sill" && kind != "brace") continue;
    if (attr(o, "display_only") == "true") continue;
    const Bnd_Box b = document().worldBounds(o);
    const gp_Pnt c((b.CornerMin().XYZ() + b.CornerMax().XYZ()) / 2);
    bool on = false;
    for (int k = 0; k <= 8; ++k) on = on || (lines.count("X" + std::to_string(k + 1)) && std::abs(c.X() - k * M) <= 150);
    for (int k = 0; k <= 4; ++k) on = on || (lines.count("Y" + std::to_string(k + 1)) && std::abs(c.Y() - k * M) <= 150);
    EXPECT_TRUE(on) << kind << " " << c.X() << " " << c.Y();
    ++members;
  }
  EXPECT_GT(members, 20);
  // nothing more is asked for when every line has one
  std::vector<double> x, y;
  std::set<std::pair<int, std::size_t>> all;
  for (std::size_t k = 0; k <= 8; ++k) x.push_back(static_cast<double>(k) * M), all.insert({0, k});
  for (std::size_t k = 0; k <= 4; ++k) y.push_back(static_cast<double>(k) * M), all.insert({1, k});
  EXPECT_TRUE(doc::linesNotShown(document(), x, y, gp_Trsf(), 150.0, all).empty());
  EXPECT_FALSE(doc::linesNotShown(document(), x, y, gp_Trsf(), 150.0, {}).empty());
}

// The ▽: how far from the grid line, on the plans; the same sign on the 軸組図.
TEST_F(Precut1, JointsHaveTheirPlaceOnThePlansAndTheElevations) {
  for (const char* preset : {"foundation", "first_floor", "second_floor", "roof"}) {
    EXPECT_TRUE(has(notes(framing(preset, true)), "継手（▽）の位置：近い通り芯から ")) << preset << "\n" << notes(framing(preset, true));
    EXPECT_FALSE(has(notes(framing(preset, false)), "継手（▽）の位置")) << preset;
  }
  EXPECT_TRUE(has(notes(framing("foundation", true)), "継手から 200 の所に M12 がある側の材が上木"));
  EXPECT_TRUE(has(notes(framing("roof", true)), "垂木の継手（印は描いていない）") ||
              std::none_of(document().objects().begin(), document().objects().end(), [&](const doc::Object& o) {
                return attr(o, "kind") == "joint" && has(attr(o, "frame_key"), "/rafter/");
              }));
  auto spec = draw::sectionView(gp_Pnt(0, -150, 0), gp_Dir(0, -1, 0));  // along Y1
  spec.sectionDepth = 300;
  spec.memberLabels = true;
  spec.paperScale = 50;
  const auto usual = draw::makeView(document(), spec);
  spec.workInFull = true;
  const auto full = draw::makeView(document(), spec);
  ASSERT_TRUE(usual && full);
  EXPECT_FALSE(usual->symbols.count("member_joint"));
  EXPECT_TRUE(full->symbols.count("member_joint"));
  // and no mark is written over a sign: the joints on the drawn line, and the middles of the members' marks there
  int signs = 0;
  for (const auto& [id, points] : doc::jointsInMembers(document())) {
    const doc::Object* o = document().find(id);
    if (!o || (attr(*o, "kind") != "rim_beam" && attr(*o, "kind") != "eave_beam")) continue;
    const Bnd_Box b = document().worldBounds(*o);
    if (std::abs(b.CornerMin().Y() + b.CornerMax().Y()) > 20) continue;
    gp_Trsf toLocal;
    toLocal.SetTransformation(spec.frame);
    for (const gp_Pnt& j : points) {
      const gp_Pnt at = j.Transformed(toLocal);
      for (const auto& m : full->members)
        if (m.role == attr(*o, "kind") && std::abs(m.at.Y() - at.Y()) < 200) EXPECT_GT(std::abs(m.at.X() - at.X()), 5.0 * spec.paperScale) << m.text;
      ++signs;
    }
  }
  EXPECT_GE(signs, 2);
}

// The first storey's columns off the grid lines are measured, on the 1階床伏図.
TEST_F(Precut1, FirstStoreyColumnsOffTheGridAreMeasured) {
  std::vector<double> off;
  for (const doc::Object& o : document().objects()) {
    if (attr(o, "kind") != "column") continue;
    const Bnd_Box b = document().worldBounds(o);
    if (b.CornerMin().Z() > FL1 + 300) continue;
    const double x = (b.CornerMin().X() + b.CornerMax().X()) / 2, d = x - std::round(x / M) * M;
    if (std::abs(d) > 5) off.push_back(std::abs(d));
  }
  ASSERT_FALSE(off.empty());
  const draw::View v = framing("first_floor", true);
  EXPECT_TRUE(has(notes(v), "通り芯から外れた 1 階の柱（□）は、近い通り芯からの寸法")) << notes(v);
  for (const double d : off) {
    const std::string figure = std::to_string(std::llround(d));
    EXPECT_TRUE(has(notes(v), figure) || std::any_of(v.items.begin(), v.items.end(), [&](const Item& i) { return i.kind == Item::Kind::Text && i.text == figure; })) << figure;
  }
  EXPECT_FALSE(has(notes(framing("first_floor", false)), "1 階の柱"));
}

// The 小屋伏図: the tops of the 桁・小屋梁・母屋・棟木, the overhangs, the 火打梁's ends.
TEST_F(Precut1, RoofPlanHasTheTopsAndTheOverhangs) {
  const std::string n = notes(framing("roof", true));
  double ridge = 0;
  for (const doc::Object& o : document().objects())
    if (attr(o, "kind") == "ridge") ridge = document().worldBounds(o).CornerMax().Z();
  ASSERT_GT(ridge, PLATE);
  EXPECT_TRUE(has(n, "天端の高さ（軸組図の高さの印と同じ ±0 から）：桁 +")) << n;
  EXPECT_TRUE(has(n, "母屋 +")) << n;
  std::string figure = std::to_string(std::llround(ridge));
  figure.insert(figure.size() - 3, ",");
  EXPECT_TRUE(has(n, "棟木 +" + figure + "（Y3 通り）")) << n;
  EXPECT_TRUE(has(n, "左 X1−450・右 X9+450・下 Y1−600・上 Y5+600")) << n;
  EXPECT_TRUE(has(n, "火打梁の芯の両端（通り芯の交点から）：隅から X 方向 ")) << n;
  EXPECT_TRUE(has(n, "X1・Y1、")) << n;  // the corners told apart
  EXPECT_FALSE(has(notes(framing("roof", false)), "母屋 +"));
}

// The 床下点検口 on the 1階床伏図, and the 大引 or 根太 right under it.
TEST_F(Precut1, FloorHatchIsOnTheFloorFramingWithWhatItCuts) {
  const draw::View floor = framing("first_floor", true);
  const std::string n = notes(floor);
  std::string left;  // lane plainframe1 (10): what does not fit is told by the check, not on the paper
  for (const std::string& w : floor.leftOutWords) left += w + "\n";
  EXPECT_TRUE(has(n, "床下点検口（二重の□に×。大きさは記号）の中心：X6・Y3")) << n;
  bool girder = false;
  for (const doc::Object& o : document().objects()) {
    if (attr(o, "kind") != "floor_girder" && attr(o, "kind") != "joist" && attr(o, "kind") != "sill") continue;
    const Bnd_Box b = document().worldBounds(o);
    girder = girder || (b.CornerMin().X() < 5 * M && b.CornerMax().X() > 5 * M && b.CornerMin().Y() < 2 * M && b.CornerMax().Y() > 2 * M);
  }
  EXPECT_EQ(girder, has(left, "床下点検口 X6・Y3 の真下に")) << left;
  EXPECT_FALSE(has(notes(framing("first_floor", false)), "床下点検口"));
}

// The hardware list says the signs the drawings have; the bolt beside a column is from its middle on the detail too.
TEST_F(Precut1, HardwareListAndDetailAgreeWithThePlans) {
  draw::Table t = doc::jointHardwareTable(document());
  const draw::Table before = t;
  doc::hardwareForWork(document(), t);
  const auto row = [](const draw::Table& table, const std::string& what, const std::string& part = {}) {
    for (const auto& r : table.rows)
      if (r[1].rfind(what, 0) == 0 && (part.empty() || r[0] == part)) return r;
    return std::vector<std::string>(5);
  };
  EXPECT_TRUE(has(row(before, "アンカーボルト")[4], "伏図の印（凡例のアンカーボルト）"));
  EXPECT_TRUE(has(row(t, "アンカーボルト M12")[4], "伏図の○"));
  if (const auto joist = row(t, "継手", "根太"); !joist[0].empty()) EXPECT_TRUE(has(joist[4], "伏図に印は描いていない"));
  EXPECT_TRUE(has(row(t, "継手", "胴差")[4], "位置は伏図の継手の印"));
  // Lane drawreview5: the other sets' 伏図 have neither the mark nor the note
  draw::Table submitted = before;
  doc::hardwareForWork(document(), submitted, false);
  EXPECT_TRUE(has(row(submitted, "アンカーボルト M12")[4], "伏図の○"));
  if (const auto joist = row(submitted, "継手", "根太"); !joist[0].empty()) EXPECT_TRUE(has(joist[4], "位置は実施図の伏図の注"));
  EXPECT_TRUE(has(row(submitted, "継手", "胴差")[4], "位置は伏図の継手の印"));

  const auto dims = [](const std::vector<draw::View>& views) {
    std::string out;
    for (const draw::View& v : views)
      for (const Item& i : v.items) out += i.text + "\n";
    return out;
  };
  EXPECT_TRUE(has(dims(doc::jointDetailViews(document())), "柱の芯から 200（国交省マニュアル 図3-41）"));  // docs/406 その 30: every set
}

// Two pieces of a beam's line that meet over nothing are said, with their place; not the ends over a column or in a beam that
// runs through; only in the construction set.
TEST(Precut1LooseEnds, EndsMeetingOverNothingAreSaid) {
  doc::Modeler m;
  api::CommandApi api{m};
  const auto ok = [&](const std::string& command, const json& args) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 800);
  };
  ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", FL1}}, {{"name", "2FL"}, {"elevation", FL2}}}}});
  ok("create_grid", {{"origin", {0, 0, 0}}, {"x_spacings", {M, M, M, M}}, {"y_spacings", {M, M}}});
  const auto beam = [&](const char* role, double x0, double y0, double x1, double y1) {
    ok("create_member", {{"section", {{"kind", "rectangle"}, {"width", 120}, {"depth", 240}}}, {"role", role}, {"material_class", "timber"},
                         {"start", {x0, y0, FL2 - 28}}, {"end", {x1, y1, FL2 - 28}}, {"anchor", {{"across", "center"}, {"up", "top"}}}});
  };
  const auto view = [&](bool inFull) {
    std::vector<std::string> tags;  // these members have no frame's layer: all of theirs
    for (const doc::Object& o : m.document().objects()) tags.push_back(o.layer);
    auto spec = *draw::framingView(m.document(), "second_floor", "", false, tags);
    spec.paperScale = 50;
    spec.workInFull = inFull;
    const auto v = draw::makeView(m.document(), spec);
    EXPECT_TRUE(v) << v.error();
    std::string out;
    if (v) for (const std::string& n : v->calculationNotes) out += n + "\n";
    if (v && inFull) for (const std::string& n : v->leftOutWords) out += n + "\n";  // lane plainframe1 (10): told by the check
    return out;
  };
  // on Y1: ends at X2 (a column under them), X3 (nothing), X4 (a beam that only ends there)
  for (int k = 0; k < 4; ++k) beam("rim_beam", k * M, 0, (k + 1) * M, 0);
  beam("floor_beam", 3 * M, 0, 3 * M, 2 * M);
  // on Y2: the ends go into the beam of X4, which runs on through
  beam("floor_beam", 2 * M, M, 3 * M, M);
  beam("floor_beam", 3 * M, M, 4 * M, M);
  ok("create_member", {{"section", {{"kind", "rectangle"}, {"width", 105}, {"depth", 105}}}, {"role", "column"}, {"material_class", "timber"},
                       {"start", {M, 0, FL1}}, {"end", {M, 0, FL2 - 268}}});
  const std::string n = view(true);
  EXPECT_TRUE(has(n, "胴差の端どうしが、下に柱も受ける梁も無い所で突き付けになっている（Y1 通りの X3、Y1 通りの X4）")) << n;
  EXPECT_FALSE(has(n, "床梁の端どうしが")) << n;
  EXPECT_FALSE(has(view(false), "端どうしが"));
}

// A column with nothing on its head, and a window sill in the place of the 土台, are said on their line's 軸組図.
TEST(Precut1Clashes, BareColumnHeadAndSillInTheFoundationSillAreSaid) {
  doc::Modeler m;
  api::CommandApi api{m};
  const auto ok = [&](const std::string& command, const json& args) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 800);
  };
  ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", FL1}}}}});
  ok("create_grid", {{"origin", {0, 0, 0}}, {"x_spacings", {M, M, M, M}}, {"y_spacings", {M, M}}});
  const auto beam = [&](const char* role, double x0, double x1, double top, double depth) {
    ok("create_member", {{"section", {{"kind", "rectangle"}, {"width", 105}, {"depth", depth}}}, {"role", role}, {"material_class", "timber"},
                         {"start", {x0, 0, top}}, {"end", {x1, 0, top}}, {"anchor", {{"across", "center"}, {"up", "top"}}}});
  };
  const auto column = [&](double x) {
    ok("create_member", {{"section", {{"kind", "rectangle"}, {"width", 105}, {"depth", 105}}}, {"role", "column"}, {"material_class", "timber"},
                         {"start", {x, 0, FL1}}, {"end", {x, 0, 3200}}});
  };
  beam("sill", 0, 4 * M, FL1 - 35, 105);
  beam("eave_beam", 0, 3 * M, 3440, 240);
  for (int k = 0; k <= 4; ++k) column(k * M);          // X5: past the 桁's end
  beam("window_sill", M + 60, 2 * M - 60, FL1, 105);        // of an opening down to the floor
  beam("window_sill", 2 * M + 60, 3 * M - 60, FL1 + 900, 105);
  std::string left;
  const auto view = [&](bool inFull) {
    auto spec = draw::sectionView(gp_Pnt(0, -150, 0), gp_Dir(0, -1, 0));
    spec.sectionDepth = 300;
    spec.memberLabels = true;
    spec.paperScale = 50;
    spec.workInFull = inFull;
    const auto v = draw::makeView(m.document(), spec);
    EXPECT_TRUE(v) << v.error();
    std::string out;
    left.clear();
    if (v) for (const std::string& n : v->leftOutWords) left += n + "\n";
    if (v) for (const std::string& n : v->calculationNotes) out += n + "\n";
    return out;
  };
  const std::string n = view(true) + left;  // lane plainframe1 (10): told by the check, not on the paper
  EXPECT_TRUE(has(n, "柱の頭に載る梁・桁がモデルに無い：X5・Y1。")) << n;
  EXPECT_TRUE(has(n, "窓台が土台と同じ所にある（床までの開口。まん中の位置：X3−455・Y1）") || has(n, "窓台が土台と同じ所にある（床までの開口。まん中の位置：X2+455・Y1）")) << n;
  EXPECT_FALSE(has(view(false), "要確認"));
}

// Example F has a 玄関, hold-downs and a beam under the others: the lowered stem, the columns with an M16 and their metal (the
// same number in the hardware list), and whose top the height written apart is.
TEST(Precut1ExampleF, TheStemTheHoldDownsAndTheLowBeamAreTold) {
  doc::Modeler m;
  sbr::test::exampleHouse(m, "f");
  const auto view = [&](const char* preset, bool inFull) {
    auto spec = *draw::framingView(m.document(), preset, "", false, {});
    spec.paperScale = 50;
    spec.workInFull = inFull;
    const auto v = draw::makeView(m.document(), spec);
    EXPECT_TRUE(v) << v.error();
    std::string out;
    if (v) {
      for (const std::string& n : v->calculationNotes) out += n + "\n";
      for (const Item& i : v->items) out += i.text + "\n";
    }
    return out;
  };
  const std::string base = view("foundation", true), usual = view("foundation", false);
  EXPECT_TRUE(has(base, "玄関：土台なし・立上りを下げる：X13 通りの ")) << base;
  EXPECT_TRUE(has(base, "（基礎天端より ")) << base;
  EXPECT_TRUE(has(base, "△（M16）の柱と柱脚の金物：")) << base;
  EXPECT_FALSE(has(usual, "△（M16）の柱と柱脚の金物：") || has(usual, "基礎天端より "));
  draw::Table t = doc::jointHardwareTable(m.document());
  doc::hardwareForWork(m.document(), t);
  const auto row = std::find_if(t.rows.begin(), t.rows.end(), [](const auto& r) { return has(r[1], "アンカーボルト M16"); });
  ASSERT_NE(row, t.rows.end());
  EXPECT_GT(std::stoi((*row)[2]), 0);
  // Lane reviewfix1: 「土台と基礎の緊結」 (令第42条第2項) is of the 土台's own bolts, not of the M16's row after them.
  const draw::Table list = doc::jointHardwareTable(m.document());
  const auto own = std::find_if(list.rows.begin(), list.rows.end(), [](const auto& r) { return r[1] == "アンカーボルト"; });
  ASSERT_NE(own, list.rows.end());
  // once: lanes review10 and housefix2 each made the row (lane housemerge1 keeps one)
  EXPECT_EQ(std::count_if(list.rows.begin(), list.rows.end(), [](const auto& r) { return has(r[1], "アンカーボルト M16"); }), 1);
  const auto spec = doc::framingSpecificationRows(m.document());
  const auto tie = std::find_if(spec.begin(), spec.end(), [](const auto& r) { return has(r[1], "土台と基礎の緊結"); });
  ASSERT_NE(tie, spec.end());
  EXPECT_EQ((*tie)[2].rfind("アンカーボルト " + (*own)[2] + " 本（", 0), 0u) << (*tie)[2];
  EXPECT_FALSE(has((*tie)[2], "M16")) << (*tie)[2];
  draw::Table submitted = doc::jointHardwareTable(m.document());  // lane drawreview5: the same M16 row in the other sets
  doc::hardwareForWork(m.document(), submitted, false);
  EXPECT_NE(std::find(submitted.rows.begin(), submitted.rows.end(), *row), submitted.rows.end());
  // Lane frameends1: a new frame has one beam over the opening, at the floor beams' height; the low one is the form before (under).
  EXPECT_FALSE(has(view("second_floor", true), "天端 2FL−280"));
  api::CommandApi api{m};
  const auto under = [&](json args) {
    return json::parse(api.execute(json{{"command", "merge_opening_beams"}, {"args", std::move(args)}}.dump()));
  };
  const json preview = under({{"opening_beams", "under"}, {"on_modified", "preserve"}});
  ASSERT_TRUE(preview.value("ok", false)) << preview.dump().substr(0, 800);
  ASSERT_TRUE(under({{"opening_beams", "under"}, {"on_modified", "preserve"}, {"preview", false}, {"expected_revision", preview.at("result").at("revision")}}).value("ok", false));
  const std::string floor = view("second_floor", true);
  EXPECT_TRUE(has(floor, "Y5 通りの床梁 天端 2FL−280")) << floor.substr(0, 3000);
}

// Lane drawreview5: 「@」 is the step from one 大引 to the one beside it. Three in one line with gaps between them, and three
// with a 土台 between two of them, have none; three side by side keep theirs.
TEST(Precut1Pitch, GirdersInOneLineOrWithASillBetweenHaveNoPitch) {
  const auto texts = [](bool sill) {
    doc::Modeler m;
    const auto put = [&](const char* role, double size, gp_Pnt a, gp_Pnt b) {
      doc::Modeler::MemberSpec s;
      s.start = a, s.end = b;
      s.section.width = s.section.depth = size;
      s.up = gp::DZ();
      s.role = role;
      s.materialClass = "timber";
      const auto made = m.createMember(s);
      EXPECT_TRUE(made) << (made ? "" : made.error());
    };
    for (const double x : {0.0, 3640.0, 7280.0}) put("floor_girder", 90, {x, 0, 500}, {x + 1820, 0, 500});           // in one line
    for (const double y : {4000.0, 5820.0, 7640.0}) put("floor_girder", 90, {0, y, 500}, {700, y, 500});             // 1820 apart
    for (const double y : {12000.0, 12910.0, 13820.0}) put("floor_girder", 90, {0, y, 500}, {1200, y, 500});         // 910 apart
    if (sill) put("sill", 105, {0, 4910, 500}, {700, 4910, 500});
    draw::ViewSpec spec = draw::planView(1000);
    spec.hidden = spec.memberLabels = spec.workInFull = true;
    spec.framingPreset = "first_floor";
    spec.paperScale = 50;
    const auto view = draw::makeView(m.document(), spec);
    EXPECT_TRUE(view) << (view ? "" : view.error());
    std::string out;
    if (view)
      for (const auto& mark : view->parts) out += mark.text + "\n";  // lane plainframe1: the 部材符号表's marks
    return out;
  };
  const std::string open = texts(false), between = texts(true);
  EXPECT_FALSE(has(open, "@3640")) << open;
  EXPECT_TRUE(has(open, "@1820")) << open;
  EXPECT_TRUE(has(open, "@910")) << open;
  EXPECT_FALSE(has(between, "@1820")) << between;
  EXPECT_TRUE(has(between, "@910")) << between;
}
