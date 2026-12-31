// docs/lanes/codereview17.md (the second time): concrete whose bars nobody gave is neither reinforced nor plain on the drawings; two
// foundations are not drawn as one; a corner detail that cannot be made is told. Houses of its own, no example's.
#include <gtest/gtest.h>

#include <algorithm>
#include <string>
#include <vector>

#include <BRepAlgoAPI_Cut.hxx>
#include <BRepPrimAPI_MakeBox.hxx>
#include <nlohmann/json.hpp>

#include "../src/core/src/MaterialMark.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/FoundationGround.h"
#include "sbr/doc/JointDetails.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/RebarDetails.h"
#include "sbr/doc/SiteFit.h"

using namespace sbr;
using nlohmann::json;

namespace {
constexpr double M = 910;
const json kBars = {{"top", {{"bar", "D13"}, {"count", 1}}}, {"bottom", {{"bar", "D13"}, {"count", 1}}}, {"vertical", {{"bar", "D10"}, {"pitch", 300}}}, {"cover_stem", 40}, {"cover_base", 60}};
const char* const kOpen = "コンクリートの切り口（配筋は未入力）";
bool has(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }
// The words of a drawing, those of its legend too.
std::string said(const draw::View& v) {
  std::string out;
  for (const auto& i : v.items) out += i.text + "\n";
  for (const auto& n : v.calculationNotes) out += n + "\n";
  for (const int p : v.hatchPatterns) out += std::string("凡例：") + draw::markName(draw::markOfPattern(p)) + "\n";
  return out;
}

struct Review17 : testing::Test {
  doc::Modeler m;
  api::CommandApi api{m};
  std::string plan;
  json ok(const std::string& command, const json& args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 1500);
    return r.value("result", json::object());
  }
  void house(json inputs) {
    m.newDocument();
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", -600}}, {{"name", "1FL"}, {"elevation", 0}}}}});
    const json f = ok("generate_frame", {{"inputs", {{"x_bays", 6}, {"y_bays", 4}, {"storeys", 1}}}, {"preview", false}, {"expected_revision", m.history().revision()}});
    inputs["frame"] = f.at("frame"), inputs["passages_auto"] = false;
    plan = ok("generate_foundation", {{"inputs", inputs}, {"preview", false}, {"expected_revision", m.history().revision()}}).at("foundation");
  }
  std::string section() {  // through the front stem, 1:50
    draw::ViewSpec spec = draw::sectionView(gp_Pnt(1500, 0, 0), gp_Dir(-1, 0, 0));
    spec.paperScale = spec.hatchScale = 50;
    spec.fill = true;
    const auto v = draw::makeView(m.document(), spec);
    EXPECT_TRUE(v);
    return v ? said(*v) : std::string();
  }
  std::string rows() {
    std::string out;
    const json all = ok("foundation_ground_table");
    for (const auto& r : all.at("rows")) out += r.dump() + "\n";
    // The unit weight asked for is named by the material, whatever bars there are: it does not say this one is reinforced.
    const std::string unit = "鉄筋コンクリートの単位の重さ";
    for (auto at = out.find(unit); at != std::string::npos; at = out.find(unit)) out.erase(at, unit.size());
    return out;
  }
  std::string joints() {
    std::string out;
    for (const auto& v : doc::jointDetailViews(m.document())) out += said(v);
    return out;
  }
  // The plan once more, as a copied foundation has it, with other inputs.
  void second(const json& inputs) {
    doc::Object o = *m.document().find(plan);
    o.id = "second-foundation", o.name = "離れの基礎";
    json manifest = json::parse(o.attributes.at("foundation_plan"));
    for (const auto& [key, value] : inputs.items())
      if (value.is_null()) manifest["inputs"].erase(key);
      else manifest["inputs"][key] = value;
    o.attributes["foundation_plan"] = manifest.dump();
    m.document().insert(std::move(o));
  }
};
}  // namespace

TEST_F(Review17, ConcreteWithoutBarsIsNotCalledReinforced) {
  for (const char* type : {"mat", "strip"}) {
    // Nothing given, or only what is not a bar.
    for (const json& rebar : {json::object(), json{{"grade", "SD295"}, {"concrete_fc", 24}}}) {
      house({{"type", type}, {"rebar", rebar}});
      const auto detail = doc::foundationDetailView(m.document());
      ASSERT_TRUE(detail) << type;
      for (const std::string& s : {said(*detail), section(), rows()}) {
        EXPECT_FALSE(has(s, "鉄筋コンクリート")) << type << "\n" << s;
        EXPECT_TRUE(has(s, "配筋は未入力")) << type << "\n" << s;
      }
      EXPECT_TRUE(has(said(*detail), std::string("凡例：") + kOpen)) << said(*detail);
      EXPECT_TRUE(has(joints(), kOpen)) << type;
    }
    json bars = kBars;
    house({{"type", type}, {"rebar", bars}});
    const auto detail = doc::foundationDetailView(m.document());
    ASSERT_TRUE(detail) << type;
    for (const std::string& s : {said(*detail), section(), rows()}) {
      EXPECT_TRUE(has(s, "鉄筋コンクリート")) << type << "\n" << s;
      EXPECT_FALSE(has(s, "配筋は未入力")) << type << "\n" << s;
    }
    EXPECT_FALSE(has(joints(), "配筋は未入力")) << type;
  }
}

// The mark itself is the reinforced one's three lines: what is not known is said by the legend, not by another hatching.
TEST_F(Review17, TheOpenConcretesMarkIsTheSameThreeLines) {
  const std::vector<draw::MarkLoop> part{{{0, 0}, {900, 0}, {900, 150}, {0, 150}}};
  draw::MarkOf open = draw::MarkOf::None;
  for (const int p : draw::markPatterns())
    if (std::string(draw::markName(draw::markOfPattern(p))) == kOpen) open = draw::markOfPattern(p);
  ASSERT_NE(open, draw::MarkOf::None);
  const auto a = draw::materialMark(part, open, 10), b = draw::materialMark(part, draw::MarkOf::Concrete, 10);
  ASSERT_EQ(a.size(), b.size());
  ASSERT_FALSE(a.empty());
  for (std::size_t k = 0; k < a.size(); ++k) EXPECT_TRUE(a[k].first.IsEqual(b[k].first, 1e-9) && a[k].second.IsEqual(b[k].second, 1e-9));
  const auto x = draw::markSample(open, 0, 0, 80, 40, 10), y = draw::markSample(draw::MarkOf::Concrete, 0, 0, 80, 40, 10);
  ASSERT_EQ(x.size(), y.size());
  for (std::size_t k = 0; k < x.size(); ++k) EXPECT_EQ(x[k].width, y[k].width);
}

// A porch has its own bars (porch_floor), a floor on the ground its own (earth_floor): the house's foundation's are not theirs.
TEST_F(Review17, APorchsConcreteIsAskedOfItsOwnBars) {
  const auto porch = [&](const json& rebar) {
    house({{"type", "mat"}, {"rebar", rebar}});
    const std::string id = ok("create_box", {{"origin", {0, -2000, -600}}, {"width", 1500}, {"depth", 1000}, {"height", 400}}).at("id");
    ok("set_attribute", {{"ids", json::array({id})}, {"key", "kind"}, {"value", "porch"}});
    draw::ViewSpec spec = draw::sectionView(gp_Pnt(700, -1500, 0), gp_Dir(-1, 0, 0));
    spec.paperScale = spec.hatchScale = 20;
    spec.fill = true;
    const auto v = draw::makeView(m.document(), spec);
    EXPECT_TRUE(v);
    return v ? said(*v) : std::string();
  };
  json bars = kBars;
  EXPECT_TRUE(has(porch(bars), "配筋は未入力"));
  bars["porch_floor"] = {{"bar", "D10"}, {"pitch", 200}};
  EXPECT_FALSE(has(porch(bars), "配筋は未入力"));
}

TEST_F(Review17, TwoFoundationsAreNotDrawnAsOne) {
  json bars = kBars;
  bars["concrete_fc"] = 24;
  house({{"type", "mat"}, {"stem_width", 150}, {"stem_height", 400}, {"rebar", bars}});
  EXPECT_FALSE(has(joints(), "基礎が 2 つ"));
  second(json::object());  // the same in all the figures need
  EXPECT_FALSE(has(joints(), "基礎が 2 つ")) << joints();
  m.document().remove("second-foundation");
  bars["concrete_fc"] = 21, bars["vertical"]["pitch"] = 250;
  second({{"stem_width", 180}, {"stem_height", 500}, {"rebar", bars}});
  const std::string s = joints();
  EXPECT_TRUE(has(s, "基礎が 2 つ")) << s;
  for (const char* part : {"離れの基礎", "幅 180（図は 150）", "高さ 500（図は 400）", "D10@250（図は D10@300）", "Fc 21（図は 24）"}) EXPECT_TRUE(has(s, part)) << part << "\n" << s;
  EXPECT_FALSE(has(s, "上端主筋 1-D13（図は")) << s;  // the same in both
  // One without its bars: said, not left as if they were the same.
  m.document().remove("second-foundation");
  second({{"rebar", nullptr}});
  EXPECT_TRUE(has(joints(), "縦筋 未入力（図は D10@300）")) << joints();
}

// The slab's outline cannot be read (its body taken away, the outer stem cut through): the corners' drawing is not made, and that is told.
TEST_F(Review17, AMatWhoseOutlineCannotBeReadIsTold) {
  json bars = kBars;
  bars["slab"] = {{"bar", "D13"}, {"pitch", 200}, {"both_ways", true}};
  house({{"type", "mat"}, {"rebar", bars}});
  const auto notes = [&] {
    std::string out;
    for (const auto& s : doc::rebarDetailSheets(m.document()))
      for (const auto& n : s.view.calculationNotes) out += n + "\n";
    return out;
  };
  const auto drawn = [&] {
    std::string out;
    for (const auto& s : doc::rebarDetailSheets(m.document()))
      for (const auto& i : s.view.items) out += i.text + "\n";
    return out;
  };
  const auto fits = [&] {
    std::vector<doc::SiteFit> out;
    for (const auto& f : doc::siteFits(m.document()))
      if (f.kind == "slab_outline") out.push_back(f);
    return out;
  };
  EXPECT_FALSE(has(notes(), "耐圧盤の外形")) << notes();
  EXPECT_TRUE(fits().empty());
  EXPECT_TRUE(has(drawn(), "耐圧盤の隅")) << drawn();
  std::vector<std::string> slabs, stems;
  for (const auto& o : m.document().objects())
    if (const auto k = o.attributes.find("kind"); k != o.attributes.end()) {
      if (k->second == "foundation_slab") slabs.push_back(o.id);
      if (k->second == "foundation_stem") stems.push_back(o.id);
    }
  ASSERT_FALSE(slabs.empty() || stems.empty());
  for (const auto& id : slabs) m.document().remove(id);
  for (const auto& id : stems) {  // through the middle of the front stem
    doc::Object o = *m.document().find(id);
    const TopoDS_Shape cut = BRepAlgoAPI_Cut(m.document().worldShape(o), BRepPrimAPI_MakeBox(gp_Pnt(2.2 * M, -400, -3000), gp_Pnt(2.6 * M, 400, 3000)).Shape()).Shape();
    o.shape = cut;
    m.document().replace(o);
  }
  EXPECT_FALSE(has(drawn(), "耐圧盤の隅")) << drawn();
  EXPECT_TRUE(has(notes(), "耐圧盤の外形") && has(notes(), "描いていません")) << notes();
  ASSERT_EQ(fits().size(), 1u);
  EXPECT_TRUE(has(fits()[0].text, "耐圧盤の外形")) << fits()[0].text;
  EXPECT_FALSE(fits()[0].todo.empty());
}
