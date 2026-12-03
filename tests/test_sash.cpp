// docs/lanes/sash.md: the sash catalog built in from the wood-sash-library (LIXIL wood-house sashes), the choice of a
// product made whole and checked against the fire certificate, and the product put on an opening as one undo step: its
// size (w×h), fitting type, 品番, U and η with the RWG sheet, the ventilation area and the 防火設備 record; the same for
// the AI (sash_catalog / set_opening_sash / opening_sashes).
#include <gtest/gtest.h>
#include <nlohmann/json.hpp>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/SashCatalog.h"
#include "sbr/doc/Schedules.h"

using json = nlohmann::json;
using sbr::api::CommandApi;

namespace {
constexpr const char* kFireWindow = "lixil-fgh-sliding-zairai-mado-07407";      // 防火戸FG-H 単体引違い窓 マド 07407
constexpr const char* kPlainWindow = "lixil-thermos2h-sliding-zairai-mado-08307";  // サーモスⅡ-H 単体引違い窓 マド 08307

struct Sash : testing::Test {
  sbr::doc::Modeler modeler;
  CommandApi api{modeler};
  std::string wall;
  json call(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    json r = call(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump();
    return r.value("result", json());
  }
  void SetUp() override {
    wall = ok("create_wall", {{"points", {{0, 0}, {4000, 0}}}, {"thickness", 120}, {"height", 2700}})["ids"][0];
    ok("place_openings", {{"host", wall}, {"face_normal", {0, -1, 0}}, {"count", 1}, {"width", 1000}, {"height", 1000}, {"sill", 900}});
  }
  const sbr::doc::OpeningRow* row() {
    static sbr::doc::OpeningSchedule schedule;
    schedule = sbr::doc::openingSchedule(modeler.document());
    for (const auto& r : schedule.rows)
      if (r.host == wall && r.index == 1) return &r;
    return nullptr;
  }
};
}  // namespace

TEST_F(Sash, CatalogFromTheLibrary) {
  const auto& all = sbr::doc::sashCatalog();
  ASSERT_GE(all.size(), 40u);
  const sbr::doc::SashFamily* f = nullptr;
  const auto* p = sbr::doc::sashProduct(kFireWindow, &f);
  ASSERT_NE(p, nullptr);
  EXPECT_EQ(f->series, "防火戸FG-H");
  EXPECT_EQ(f->library, "wood-sash-library");
  EXPECT_FALSE(f->libraryCommit.empty());
  EXPECT_DOUBLE_EQ(p->W, 780);
  EXPECT_DOUBLE_EQ(p->w, 740);
  EXPECT_DOUBLE_EQ(p->h, 700);
  EXPECT_EQ(p->productNo, "防火戸FG-H 07407");
  EXPECT_TRUE(p->fireRated());
  EXPECT_NEAR(p->ventilationM2, 0.248, 1e-9);
  ASSERT_TRUE(f->frames.count("ブリッジ枠"));
  const auto& g = f->frames.at("ブリッジ枠").front();
  // The sheet's column order kept; the glass-centre U is not a column of the window.
  ASSERT_FALSE(g.uByAccessory.empty());
  EXPECT_EQ(g.uByAccessory.front().first, "付属部材無し");
  for (const auto& [k, v] : g.uByAccessory) EXPECT_EQ(k.find("ガラス中央部"), std::string::npos);
  EXPECT_GT(g.glassCentreU, 0);
}

TEST_F(Sash, ChoicesResolvedAndRefusedByTheCertificate) {
  sbr::doc::SashChoice c;
  c.product = kFireWindow;
  auto r = sbr::doc::resolveSash(c);
  EXPECT_NE(r.refused.find("ガラスの種類（認定）を選びます"), std::string::npos) << r.refused;
  c.grade = "網入り";
  r = sbr::doc::resolveSash(c);
  EXPECT_NE(r.refused.find("枠（性能の区分）を選びます"), std::string::npos) << r.refused;
  c.frame = "ブリッジ枠";
  c.glass = 0;
  r = sbr::doc::resolveSash(c);
  ASSERT_TRUE(r.refused.empty()) << r.refused;
  EXPECT_DOUBLE_EQ(r.u, 2.18);
  EXPECT_DOUBLE_EQ(r.eta, 0.34);
  EXPECT_EQ(r.fire->certification, "EB-2718-1");
  EXPECT_DOUBLE_EQ(r.width, 740);
  EXPECT_DOUBLE_EQ(r.height, 700);
  // A 網入り glass is not 耐熱強化: refused with the reason.
  c.grade = "耐熱強化";
  r = sbr::doc::resolveSash(c);
  EXPECT_NE(r.refused.find("は耐熱強化ではない"), std::string::npos) << r.refused;
  // The accessory columns.
  c.grade = "網入り";
  c.accessory = "シャッター・雨戸付";
  r = sbr::doc::resolveSash(c);
  EXPECT_DOUBLE_EQ(r.u, 1.99);
  c.accessory = "ガラス中央部の熱貫流率（以下）";
  EXPECT_FALSE(sbr::doc::resolveSash(c).refused.empty());
  // A plain window takes no grade.
  sbr::doc::SashChoice plain;
  plain.product = kPlainWindow;
  plain.frame = "ブリッジ枠";
  plain.glass = 0;
  plain.grade = "網入り";
  EXPECT_NE(sbr::doc::resolveSash(plain).refused.find("防火設備ではありません"), std::string::npos);
}

TEST_F(Sash, PutOnAnOpeningAsOneUndoStep) {
  sbr::doc::SashChoice c;
  c.product = kFireWindow;
  c.grade = "網入り";
  c.frame = "ブリッジ枠";
  c.glass = 0;
  ASSERT_TRUE(sbr::doc::applySash(modeler, wall, 1, c));
  const auto* r = row();
  ASSERT_NE(r, nullptr);
  EXPECT_DOUBLE_EQ(r->width, 740);
  EXPECT_DOUBLE_EQ(r->height, 700);
  EXPECT_EQ(r->product, "防火戸FG-H 07407");
  EXPECT_DOUBLE_EQ(r->uValue, 2.18);
  EXPECT_DOUBLE_EQ(r->solarGain, 0.34);
  EXPECT_NEAR(r->ventilationM2, 0.248, 1e-9);
  EXPECT_EQ(r->fireCertification, "EB-2718-1");
  EXPECT_NE(r->performanceSource.find("RWG158"), std::string::npos) << r->performanceSource;
  const auto sashes = sbr::doc::openingSashes(modeler.document(), wall);
  ASSERT_EQ(sashes.size(), 1u);
  EXPECT_EQ(sashes[0].label, "防火戸FG-H 単体引違い窓 マド 07407");
  EXPECT_FALSE(sashes[0].stale);
  // One Ctrl+Z: everything back.
  ASSERT_TRUE(modeler.undo());
  r = row();
  EXPECT_DOUBLE_EQ(r->width, 1000);
  EXPECT_LT(r->uValue, 0);
  EXPECT_TRUE(r->fireCertification.empty());
  EXPECT_TRUE(sbr::doc::openingSashes(modeler.document(), wall).empty());
  ASSERT_TRUE(modeler.redo());
  // A plain window after it: the fire record of the other product goes.
  sbr::doc::SashChoice plain;
  plain.product = kPlainWindow;
  plain.frame = "ブリッジ枠";
  plain.glass = 0;
  ASSERT_TRUE(sbr::doc::applySash(modeler, wall, 1, plain));
  r = row();
  EXPECT_DOUBLE_EQ(r->width, 830);
  EXPECT_TRUE(r->fireCertification.empty());
  EXPECT_DOUBLE_EQ(r->uValue, 1.78);
  // A refused choice changes nothing.
  c.grade = "耐熱強化";
  EXPECT_FALSE(sbr::doc::applySash(modeler, wall, 1, c));
  EXPECT_DOUBLE_EQ(row()->width, 830);
}

TEST_F(Sash, TheAiDoesTheSame) {
  auto families = ok("sash_catalog")["families"];
  EXPECT_GE(families.size(), 40u);
  auto product = ok("sash_catalog", {{"product", kFireWindow}});
  ASSERT_TRUE(product["frames"].contains("ブリッジ枠"));
  EXPECT_TRUE(product["frames"]["ブリッジ枠"][0]["refused_by_grade"]["網入り"].is_null());
  EXPECT_TRUE(product["frames"]["ブリッジ枠"][0]["refused_by_grade"]["耐熱強化"].is_string());
  auto r = ok("set_opening_sash", {{"host", wall}, {"index", 1}, {"product", kFireWindow}, {"grade", "網入り"},
                                   {"frame", "ブリッジ枠"}, {"glass", 0}});
  ASSERT_EQ(r["openings"].size(), 1u);
  EXPECT_EQ(r["openings"][0]["certification"], "EB-2718-1");
  EXPECT_DOUBLE_EQ(r["openings"][0]["U"].get<double>(), 2.18);
  // A refusal answers in words, nothing changed.
  const auto refused = call("set_opening_sash", {{"host", wall}, {"index", 1}, {"product", kFireWindow}, {"grade", "耐熱強化"},
                                                 {"frame", "ブリッジ枠"}, {"glass", 0}});
  EXPECT_FALSE(refused.value("ok", true));
  EXPECT_NE(refused.dump().find("耐熱強化"), std::string::npos);
  EXPECT_EQ(ok("opening_sashes", {{"host", wall}})["openings"][0]["grade"], "網入り");
  // The read-back is declared, and clear takes the record away (the values stay).
  for (const json& c : json::parse(api.schemaJson()))
    if (c.at("name") == "set_opening_sash") EXPECT_EQ(c.value("read_back", std::string()), "opening_sashes");
  r = ok("set_opening_sash", {{"host", wall}, {"index", 1}, {"clear", true}});
  EXPECT_TRUE(r["openings"].empty());
  EXPECT_DOUBLE_EQ(row()->uValue, 2.18);
}
