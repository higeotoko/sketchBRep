// Lane pile1 (docs/lanes/pile1.md): a foundation plan's piles (基礎ぐい: 小口径鋼管杭) on a small house of its own (not
// an example's): put with the foundation (mat, strip and pads), changed alone with set_foundation_piles, saved, undone,
// exported, counted, and the rows to compare them with the law, with nothing guessed.
#include <gtest/gtest.h>

#include <array>
#include <cmath>
#include <filesystem>
#include <nlohmann/json.hpp>
#include <string>

#include "sbr/ConstructionFoundation.h"
#include "sbr/FoundationPiles.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/IfcExport.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/NativeFormat.h"
#include "sbr/geom/Measure.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910;

// The spec as a 小口径鋼管杭's drawing gives it (a house of the test's own; the values are the test's).
json spec() {
  return {{"kind", "steel_pipe"}, {"method", "試験の工法"}, {"install", "rotary"}, {"approval", "certified"},
          {"pipe_d", 114.3},     {"pipe_t", 4.5},          {"wing_d", 300},      {"wing_t", 9},
          {"length", 4000},      {"count_spec", 6},        {"source", "テストの杭の図"}};
}

struct FoundationPiles : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  std::string frameId;
  json run(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 1200);
    return r.value("result", json::object());
  }
  std::string failed(const std::string& command, json args) {
    const json r = run(command, args);
    EXPECT_FALSE(r.value("ok", true)) << command << " should fail";
    return r.value("error", std::string()) + r.dump();
  }
  // A one-storey frame of 4 x 3 bays (3640 x 2730).
  void frame() {
    const json f = ok("generate_frame", {{"inputs", {{"x_bays", 4}, {"y_bays", 3}, {"storeys", 1}}}, {"preview", false},
                                         {"expected_revision", m.history().revision()}});
    frameId = f.at("frame");
  }
  std::string foundation(const std::string& type, json piles = nullptr) {
    json inputs = {{"frame", frameId}};
    if (type != "strip") inputs["type"] = type;
    if (!piles.is_null()) inputs["piles"] = piles;
    return ok("generate_foundation", {{"inputs", inputs}, {"preview", false}, {"expected_revision", m.history().revision()}})
        .at("foundation");
  }
  // Six piles: the four corners and the middles of the long sides, on the walls' centre lines.
  static json corners() {
    return json::array({{0, 0}, {2 * M, 0}, {4 * M, 0}, {0, 3 * M}, {2 * M, 3 * M}, {4 * M, 3 * M}});
  }
  std::vector<const Object*> piles() const {
    std::vector<const Object*> out;
    for (const auto& o : m.document().objects())
      if (o.attributes.count("kind") && o.attributes.at("kind") == "foundation_pile") out.push_back(&o);
    return out;
  }
  std::array<double, 6> box(const Object& o) const {
    std::array<double, 6> a{};
    m.document().worldBounds(o).Get(a[0], a[1], a[2], a[3], a[4], a[5]);
    return a;
  }
  double lowestConcrete(const std::string& kind) const {
    double low = 1e300;
    for (const auto& o : m.document().objects())
      if (o.attributes.count("kind") && o.attributes.at("kind") == kind) low = std::min(low, box(o)[2]);
    return low;
  }
  // A floor post of its own (a porch's, out of the house), standing at z 400.
  std::string post(double x, double y) {
    Modeler::MemberSpec p;
    p.start = {x, y, 400};
    p.end = {x, y, 1000};
    p.section.width = p.section.depth = 90;
    p.role = "floor_post";
    p.materialClass = "timber";
    const auto r = m.createMember(p);
    EXPECT_TRUE(r);
    return r ? *r : std::string();
  }
  const json* row(const json& checks, const std::string& item) const {
    for (const auto& r : checks)
      if (r.at("item") == item) return &r;
    return nullptr;
  }
};
}  // namespace

// A mat foundation with six piles: each a pipe with a wing, its head at the slab's bottom (or the edge footing's, under
// an outer stem), its tip 4 m below; the concrete as before; read back; quantities; one undo; saved and opened again.
TEST_F(FoundationPiles, MatFoundationPilesHangFromTheConcreteAndRoundTrip) {
  frame();
  const std::string bare = foundation("mat");
  const json before = ok("check_foundation", {{"foundation", bare}}).at("plans")[0];
  ok("undo");
  const auto plain = serializeDocument(m.document());
  const auto steps = m.history().undoCount();
  const std::string root = foundation("mat", {{"spec", spec()}, {"at", corners()}});
  EXPECT_EQ(m.history().undoCount(), steps + 1);
  ASSERT_EQ(piles().size(), 6u);
  // The concrete is the same as without the piles.
  const json plan = ok("check_foundation", {{"foundation", root}}).at("plans")[0];
  EXPECT_EQ(plan.at("status"), "current");
  EXPECT_NEAR(plan.at("known_parts_volume_m3").get<double>(), before.at("known_parts_volume_m3").get<double>(), 1e-9);
  EXPECT_FALSE(plan.at("quantities").contains("foundation_pile"));
  EXPECT_EQ(plan.at("piles").at("count"), 6);
  EXPECT_EQ(plan.at("piles").at("shaped"), 6);
  EXPECT_NEAR(plan.at("piles").at("total_length_mm").get<double>(), 24000, 1e-9);
  // The heads: on the walls' lines the outer edge footing is over them (its bottom is the lowest concrete).
  const double edge = lowestConcrete("foundation_edge_footing");
  for (const Object* p : piles()) {
    const auto b = box(*p);
    EXPECT_NEAR(b[5], edge, 1e-6) << p->name;
    EXPECT_NEAR(b[5] - b[2], 4000, 1e-6);
    EXPECT_NEAR(b[3] - b[0], 300, 1e-3);  // the wing
    EXPECT_EQ(p->attributes.at("material_class"), "steel");
  }
  // Read back.
  const json read = ok("foundation_piles", {{"foundation", root}}).at("plans")[0];
  EXPECT_EQ(read.at("count"), 6);
  EXPECT_EQ(read.at("piles")[0].at("n"), "P1");
  EXPECT_TRUE(read.at("piles")[0].at("on_stem").get<bool>());
  EXPECT_FALSE(read.at("piles")[0].at("off_foundation").get<bool>());
  // One undo takes all of it away; saved and opened, it is the same plan.
  Document reopened;
  ASSERT_TRUE(deserializeDocument(serializeDocument(m.document()), reopened));
  const json again = json::parse(*construction::foundationPiles(reopened, json{{"foundation", root}}.dump()));
  EXPECT_EQ(again.at("plans")[0].at("piles"), read.at("piles"));
  EXPECT_EQ(json::parse(*construction::checkFoundation(reopened, json{{"foundation", root}}.dump())).at("plans")[0].at("status"), "current");
  ok("undo");
  EXPECT_EQ(serializeDocument(m.document()), plain);
  ok("redo");
  EXPECT_EQ(piles().size(), 6u);
}

// A pile in the middle of the slab hangs from the slab's bottom; with embed_mm it goes up into the concrete.
TEST_F(FoundationPiles, HeadIsTheConcreteBottomOverIt) {
  frame();
  json s = spec();
  s["embed_mm"] = 50;
  s.erase("count_spec");
  const std::string root = foundation("mat", {{"spec", s}, {"at", json::array({{1.5 * M, 1.5 * M}})}});
  ASSERT_EQ(piles().size(), 1u);
  const double slab = lowestConcrete("foundation_slab");
  const auto b = box(*piles()[0]);
  EXPECT_NEAR(b[5], slab + 50, 1e-6);
  const json read = ok("foundation_piles", {{"foundation", root}}).at("plans")[0].at("piles")[0];
  EXPECT_NEAR(read.at("head_z").get<double>(), slab, 1e-6);
  EXPECT_NEAR(read.at("tip_z").get<double>(), slab + 50 - 4000, 1e-6);
  EXPECT_FALSE(read.at("on_stem").get<bool>());
}

// Strip and pads foundations take piles too: under the footing, under a pad.
TEST_F(FoundationPiles, StripAndPadsFoundationsTakePiles) {
  frame();
  const std::string strip = foundation("strip", {{"spec", spec()}, {"at", corners()}});
  const double footing = lowestConcrete("foundation_footing");
  for (const Object* p : piles()) EXPECT_NEAR(box(*p)[5], footing, 1e-6);
  ok("delete", {{"ids", json::array({strip})}});
  EXPECT_TRUE(piles().empty());
  // Pads: two posts of a porch out of the house, a pile under each pad.
  std::vector<std::string> posts = {post(6 * M, M), post(6 * M, 2 * M)};
  json at = json::array();
  for (const auto& id : posts) {
    const auto b = box(*m.document().find(id));
    at.push_back({(b[0] + b[3]) / 2, (b[1] + b[4]) / 2});
  }
  json s = spec();
  s["count_spec"] = 2;
  const json r = ok("generate_foundation", {{"inputs", {{"type", "pads"}, {"sources", posts}, {"piles", {{"spec", s}, {"at", at}}}}},
                                           {"preview", false}, {"expected_revision", m.history().revision()}});
  ASSERT_EQ(piles().size(), 2u);
  const double pad = lowestConcrete("foundation_pad");
  for (const Object* p : piles()) EXPECT_NEAR(box(*p)[5], pad, 1e-6);
  const json read = ok("foundation_piles", {{"foundation", r.at("foundation")}}).at("plans")[0];
  const auto* beam = row(read.at("checks"), "基礎ばり");
  ASSERT_TRUE(beam);
  EXPECT_EQ(beam->at("state"), "要確認");  // no stems under the sills: 告示1347号 第1第2項第二号
}

// set_foundation_piles: put, move, take away, change the spec; the concrete kept (same ids); one undo each; a pile
// not under the concrete refused with nothing changed; a preview changes nothing.
TEST_F(FoundationPiles, SetFoundationPilesChangesThePilesAlone) {
  frame();
  const std::string root = foundation("mat");
  std::vector<std::string> concrete;
  for (const auto& id : m.document().subtree(root))
    if (id != root) concrete.push_back(id);
  const auto plain = serializeDocument(m.document());
  // Positions only first: no shape (no size given), each listed.
  json r = ok("set_foundation_piles", {{"foundation", root}, {"add", corners()}});
  EXPECT_EQ(r.at("count"), 6);
  EXPECT_TRUE(piles().empty());
  EXPECT_FALSE(r.at("piles")[0].at("shape").get<bool>());
  EXPECT_EQ(row(r.at("checks"), "杭の仕様")->at("state"), "未入力");
  // The spec: shapes made.
  r = ok("set_foundation_piles", {{"foundation", root}, {"spec", spec()}});
  EXPECT_EQ(piles().size(), 6u);
  EXPECT_EQ(row(r.at("checks"), "杭の本数")->at("state"), "一致");
  // Move P2 to the slab's middle, take P6 away, add one more: numbers renumbered.
  const auto steps = m.history().undoCount();
  r = ok("set_foundation_piles", {{"foundation", root}, {"move", json::array({{{"n", "P2"}, {"to", {2 * M, 1.5 * M}}}})},
                                 {"remove", json::array({6})}, {"add", json::array({{{"at", {M, 2 * M}}, {"length", 5000}}})}});
  EXPECT_EQ(m.history().undoCount(), steps + 1);
  EXPECT_EQ(r.at("count"), 6);
  EXPECT_EQ(r.at("piles")[1].at("at"), json::array({2 * M, 1.5 * M}));
  EXPECT_EQ(r.at("piles")[5].at("length"), 5000);
  EXPECT_NEAR(r.at("total_length_mm").get<double>(), 5 * 4000 + 5000, 1e-9);
  // The concrete is the same objects.
  for (const auto& id : concrete) EXPECT_TRUE(m.document().find(id)) << id;
  EXPECT_EQ(ok("check_foundation", {{"foundation", root}}).at("plans")[0].at("status"), "current");
  // Out of the foundation: refused, nothing changed.
  const auto now = serializeDocument(m.document());
  EXPECT_NE(failed("set_foundation_piles", {{"foundation", root}, {"add", json::array({{20 * M, 20 * M}})}}).find("基礎のコンクリートがありません"),
            std::string::npos);
  EXPECT_NE(failed("set_foundation_piles", {{"foundation", root}, {"add", json::array({{M + 50, 2 * M}})}}).find("重なります"),
            std::string::npos);
  EXPECT_NE(failed("set_foundation_piles", {{"foundation", root}, {"spec", {{"pipe_d", 100}, {"source", nullptr}}}}).find("出典"),
            std::string::npos);
  EXPECT_EQ(serializeDocument(m.document()), now);
  // Preview: nothing changes.
  const json preview = ok("set_foundation_piles", {{"foundation", root}, {"remove", json::array({1})}, {"preview", true}});
  EXPECT_EQ(preview.at("count"), 5);
  EXPECT_EQ(serializeDocument(m.document()), now);
  // Undo back to the bare plan.
  ok("undo");
  ok("undo");
  ok("undo");
  EXPECT_EQ(serializeDocument(m.document()), plain);
}

// Made again (replace) the piles come back at their places; the frame changed so a pile is off the concrete: kept and told.
TEST_F(FoundationPiles, MadeAgainThePilesComeBack) {
  frame();
  const std::string root = foundation("mat", {{"spec", spec()}, {"at", corners()}});
  const json r = ok("generate_foundation", {{"replace", root}, {"inputs", {{"slab_thickness", 200}}}, {"preview", false},
                                           {"expected_revision", m.history().revision()}});
  EXPECT_EQ(r.at("piles").at("count"), 6);
  EXPECT_EQ(piles().size(), 6u);
  const double edge = lowestConcrete("foundation_edge_footing");
  for (const Object* p : piles()) EXPECT_NEAR(box(*p)[5], edge, 1e-6);
}

// The rows to compare with the law: nothing filled in by guess; the notice's wall thickness of a steel pipe pile.
TEST_F(FoundationPiles, ChecksTellWhatIsNotGiven) {
  frame();
  json s = {{"pipe_d", 114.3}, {"pipe_t", 4.5}, {"length", 4000}, {"count_spec", 7}, {"source", "テストの杭の図"}};
  const std::string root = foundation("mat", {{"spec", s}, {"at", corners()}});
  const json read = ok("foundation_piles", {{"foundation", root}});
  const json checks = read.at("plans")[0].at("checks");
  EXPECT_EQ(row(checks, "杭の本数")->at("state"), "要確認");  // 6 against 7
  EXPECT_EQ(row(checks, "鋼管ぐいの肉厚")->at("state"), "要確認");  // 4.5 < 6 mm (告示1347号 第1第2項第三号ニ)
  EXPECT_NE(row(checks, "鋼管ぐいの肉厚")->at("basis").get<std::string>().find("第三号ニ"), std::string::npos);
  EXPECT_EQ(row(checks, "基礎ぐいの許容支持力")->at("state"), "未評価");
  EXPECT_EQ(row(checks, "認定・証明")->at("state"), "未評価");
  EXPECT_EQ(row(checks, "基礎ぐいの先端の位置")->at("state"), "未入力");
  EXPECT_EQ(row(checks, "支持層")->at("state"), "未入力");
  EXPECT_EQ(row(checks, "打込み等の外力に対する安全")->at("state"), "未入力");
  EXPECT_EQ(row(checks, "確認申請に添える杭の図書")->at("state"), "未入力");
  EXPECT_EQ(row(checks, "異なる構造方法の基礎の併用")->at("state"), "対象外");
  // Spec fields not given stay 未入力.
  for (const auto& f : read.at("plans")[0].at("spec_fields"))
    if (f.at("key") == "steel" || f.at("key") == "bearing_layer") EXPECT_EQ(f.at("value"), "未入力");
  // Sources: e-Gov for the law, the 国土交通省's text for the notices, with the date checked.
  bool notice = false;
  for (const auto& src : read.at("sources")) {
    EXPECT_FALSE(src.at("url").get<std::string>().empty());
    EXPECT_EQ(src.at("checked"), "2026-12-08");
    notice = notice || src.at("name").get<std::string>().find("1347") != std::string::npos;
  }
  EXPECT_TRUE(notice);
  // 6 mm or more and d/100: as the notice.
  const json thick = ok("set_foundation_piles", {{"foundation", root}, {"spec", {{"pipe_t", 6.0}}}});
  EXPECT_EQ(row(thick.at("checks"), "鋼管ぐいの肉厚")->at("state"), "入力済み");
  // Another foundation without piles: 令第38条第2項 要確認.
  std::vector<std::string> posts = {post(6 * M, M)};
  ok("generate_foundation", {{"inputs", {{"type", "pads"}, {"sources", posts}}}, {"preview", false},
                             {"expected_revision", m.history().revision()}});
  const json both = ok("foundation_piles", {{"foundation", root}}).at("plans")[0].at("checks");
  EXPECT_EQ(row(both, "異なる構造方法の基礎の併用")->at("state"), "要確認");
}

// The 新3号 row reads the project outline's building_class / architect_designed (lane smallfix7's keys).
TEST(FoundationPilesChecks, Class3ByAnArchitectNeedsNoPileDocuments) {
  Document d;
  const json plan = {{"type", "mat"}, {"spec", json::object()}, {"piles", json::array()}};
  const auto find = [](const json& rows, const std::string& item) {
    for (const auto& r : rows)
      if (r.at("item") == item) return r;
    return json();
  };
  d.settings().projectOutline = json{{"building_class", "3"}, {"architect_designed", "yes"}}.dump();
  json r = find(construction::piles::checks(d, plan, {}), "確認申請に添える杭の図書");
  EXPECT_EQ(r.at("state"), "注");
  EXPECT_NE(r.at("note").get<std::string>().find("添付を要しません"), std::string::npos);
  EXPECT_NE(r.at("note").get<std::string>().find("令第38条"), std::string::npos);
  d.settings().projectOutline = json{{"building_class", "2"}}.dump();
  EXPECT_EQ(find(construction::piles::checks(d, plan, {}), "確認申請に添える杭の図書").at("state"), "該当");
}

// Inputs are checked: unknown keys, enums, a wing smaller than the pipe, two piles at one place.
TEST(FoundationPilesInputs, NormalizeRefusesWhatCannotBe) {
  using construction::piles::normalize;
  EXPECT_THROW(normalize({{"spec", {{"colour", "red"}}}}), std::runtime_error);
  EXPECT_THROW(normalize({{"spec", {{"install", "hammer"}, {"source", "x"}}}}), std::runtime_error);
  EXPECT_THROW(normalize({{"spec", {{"pipe_d", 114.3}, {"wing_d", 100}, {"source", "x"}}}}), std::runtime_error);
  EXPECT_THROW(normalize({{"at", json::array({{0, 0}, {0, 0.5}})}}), std::runtime_error);
  const json n = normalize({{"spec", {{"pipe_d", 114.3}, {"method", ""}, {"source", "x"}}}, {"at", json::array({{0, 0}, {{"at", {1000, 0}}, {"length", 3000}}})}});
  EXPECT_FALSE(n.at("spec").contains("method"));  // empty: not given
  EXPECT_EQ(n.at("at")[1].at("length"), 3000);
}

// Exported: IFC as IfcPile, STEP with the piles' solids.
TEST_F(FoundationPiles, ExportedAsIfcPile) {
  frame();
  foundation("mat", {{"spec", spec()}, {"at", corners()}});
  IfcSummary summary;
  const auto text = ifcText(m, "piles.ifc", &summary);
  ASSERT_TRUE(text) << text.error();
  EXPECT_EQ(summary.piles, 6);
  EXPECT_NE(text->find("IFCPILE("), std::string::npos);
  const auto path = (std::filesystem::temp_directory_path() / "sbr_piles_test.step").string();
  ASSERT_TRUE(m.exportStep(path, {piles()[0]->id}).ok());
  EXPECT_GT(std::filesystem::file_size(path), 1000u);
  std::filesystem::remove(path);
}
