// Lane owner-small (docs/lanes/owner-small.md): 屋根ふき材の種別 on the 矩計図, the 構造詳細図 (外壁・軒先) and the 構造詳細図
// （仕様）tables, from the structure's specifications (roofing) or the roof's build-up (屋根の構成, roof_type): the one
// given, saying which; both: the specifications', saying the build-up agrees, or 要確認 when they disagree or cannot be
// compared. Example E had the build-up only and the 矩計図 said 未入力（構造の仕様）.
#include <gtest/gtest.h>

#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/ColumnCheck.h"
#include "sbr/doc/EnvelopeDetails.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Roofing.h"
#include "sbr/doc/SectionDetails.h"
#include "sbr/draw/Drawing.h"

using json = nlohmann::json;
using sbr::api::CommandApi;

namespace {
struct OwnerSmallRoofing : testing::Test {
  sbr::doc::Modeler modeler;
  CommandApi api{modeler};
  std::string roof;
  json ok(const std::string& command, json args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump();
    return r.value("result", json());
  }
  // One storey 6000 x 4000 under a gable roof bearing at 2700 (as tests/test_roof_layers.cpp).
  void SetUp() override {
    ASSERT_TRUE(modeler.setLevels({{"", "1FL", 0}}));
    ok("create_wall", {{"points", {{0, -3000}, {6000, -3000}, {6000, 1000}, {0, 1000}, {0, -3000}}},
                       {"type", "exterior_siding"}, {"height", 2700}});
    roof = ok("create_roof", {{"outline", {{-450, -3450}, {6450, -3450}, {6450, 1450}, {-450, 1450}}}, {"kind", "gable"},
                              {"height", 2700}})["id"];
  }
  static const std::vector<std::string>* row(const sbr::draw::Table& t, const std::string& part) {
    for (const auto& r : t.rows)
      if (!r.empty() && r[0] == part) return &r;
    return nullptr;
  }
  // The row 屋根ふき材の種別 of each table: {words, the last column}.
  struct Rows {
    std::vector<std::string> eave, kanabakari, specs;
  };
  Rows rows() {
    Rows out;
    if (const auto e = sbr::doc::eaveDetail(modeler.document()))
      if (const auto* r = row(e->table, "屋根ふき材の種別")) out.eave = *r;
    for (const auto& k : sbr::doc::kanabakariDrawings(modeler.document()))
      if (const auto* r = row(k.table, "屋根ふき材の種別")) {
        out.kanabakari = *r;
        break;
      }
    const sbr::draw::Table specs = sbr::doc::structuralSpecTable(modeler.document());
    if (const auto* r = row(specs, "屋根ふき材の種別")) out.specs = *r;
    return out;
  }
};
}  // namespace

TEST(OwnerSmallRoofingWords, KindAndWay) {
  using sbr::doc::roofingKind;
  using sbr::doc::roofingWay;
  EXPECT_EQ(roofingKind("ガルバリウム鋼板 立平葺き（架空）"), "金属板");
  EXPECT_EQ(roofingKind("金属板（立平葺き）"), "金属板");
  EXPECT_EQ(roofingKind("化粧スレート"), "化粧スレート");
  EXPECT_EQ(roofingKind("粘土瓦（桟瓦）"), "瓦");
  EXPECT_EQ(roofingKind("特注の屋根材"), "");
  EXPECT_EQ(roofingWay("ガルバリウム鋼板 立平葺き"), "立平");
  EXPECT_EQ(roofingWay("金属板（横葺き）"), "横葺");
  EXPECT_EQ(roofingWay("化粧スレート"), "");
}

// Nothing given: 未入力 everywhere. The build-up only: its roofing, from the build-up (the 矩計図 said 未入力 before).
TEST_F(OwnerSmallRoofing, TheBuildUpAloneGivesTheRoofing) {
  Rows r = rows();
  ASSERT_FALSE(r.eave.empty());
  ASSERT_FALSE(r.kanabakari.empty());
  ASSERT_FALSE(r.specs.empty());
  EXPECT_EQ(r.kanabakari[1], "未入力（構造の仕様、又は屋根の構成）");
  EXPECT_EQ(r.specs[3], "未入力");
  ok("set_roof_type", {{"ids", {roof}}, {"type", "metal_standing_seam"}});
  r = rows();
  EXPECT_EQ(r.eave[1], "金属板（立平葺き）（屋根の構成から）");
  EXPECT_EQ(r.kanabakari[1], "金属板（立平葺き）（屋根の構成から）");
  EXPECT_EQ(r.kanabakari[3], "");
  EXPECT_EQ(r.specs[1], "金属板（立平葺き）（屋根の構成から）");
  EXPECT_EQ(r.specs[3], "入力済み");
}

// Both given and alike: the specifications' words, saying the build-up agrees. Unlike (another kind, another way, words
// it cannot read): 要確認 with why, in the last column (the 矩計図 and eave detail) or the state (構造詳細図（仕様）).
TEST_F(OwnerSmallRoofing, BothGivenAgreeOrAreLookedAt) {
  ok("set_roof_type", {{"ids", {roof}}, {"type", "metal_standing_seam"}});
  ok("set_structural_specs", {{"roofing", "ガルバリウム鋼板 立平葺き（架空）"}, {"source", "架空の仕様書"}});
  Rows r = rows();
  for (const auto* words : {&r.eave, &r.kanabakari, &r.specs}) {
    ASSERT_FALSE(words->empty());
    EXPECT_EQ((*words)[1], "ガルバリウム鋼板 立平葺き（架空）（構造の仕様。屋根の構成「金属板（立平葺き）」と合う）");
  }
  EXPECT_EQ(r.kanabakari[3], "");
  EXPECT_EQ(r.specs[3], "入力済み");
  for (const std::string given : {"粘土瓦 桟瓦葺き", "ガルバリウム鋼板 横葺き", "特注の屋根材"}) {
    ok("set_structural_specs", {{"roofing", given}, {"source", "架空の仕様書"}});
    r = rows();
    EXPECT_EQ(r.eave[1], given + "（構造の仕様）") << given;
    EXPECT_EQ(r.kanabakari[1], given + "（構造の仕様）") << given;
    EXPECT_EQ(r.kanabakari[3].rfind("要確認：", 0), 0u) << given << ": " << r.kanabakari[3];
    EXPECT_EQ(r.eave[3].rfind("要確認：", 0), 0u) << given;
    EXPECT_EQ(r.specs[3], "要確認") << given;
    EXPECT_NE(r.specs[1].find("金属板（立平葺き）"), std::string::npos) << r.specs[1];
  }
  // The specifications alone: as before (their words).
  ok("set_roof_type", {{"ids", {roof}}, {"type", ""}});
  ok("set_structural_specs", {{"roofing", "ガルバリウム鋼板 立平葺き（架空）"}, {"source", "架空の仕様書"}});
  r = rows();
  EXPECT_EQ(r.kanabakari[1], "ガルバリウム鋼板 立平葺き（架空）");
  EXPECT_EQ(r.specs[3], "入力済み");
}
