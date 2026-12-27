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

// docs/lanes/sash.md (owner 2026-12-04: 開口を置く時に製品を選べるように、よく使う物はいくつか選べる形で): the usual
// products all resolve to a real catalog choice, and place_openings with 'sash' puts the opening at the product's size
// with the product on it, as one undo step; a refused choice places nothing.
TEST_F(Sash, UsualProductsAndPlacingWithAProduct) {
  const auto& common = sbr::doc::sashCommonChoices();
  ASSERT_GE(common.size(), 8u);
  int fire = 0;
  for (const auto& c : common) {
    const auto r = sbr::doc::resolveSash(c.choice);
    EXPECT_TRUE(r.refused.empty()) << c.label << ": " << r.refused;
    if (r.fire) ++fire;
    // Kept and read back the same.
    const auto back = sbr::doc::sashChoiceFromJson(sbr::doc::sashChoiceJson(c.choice));
    ASSERT_TRUE(back);
    EXPECT_EQ(back->product, c.choice.product);
    EXPECT_EQ(back->grade, c.choice.grade);
  }
  EXPECT_GE(fire, 3);
  const json listed = ok("sash_catalog", {{"common", true}})["common"];
  ASSERT_EQ(listed.size(), common.size());
  EXPECT_FALSE(listed[0].contains("refused"));

  const int steps = modeler.history().undoCount();
  json r = ok("place_openings", {{"host", wall}, {"at", {3000, 0, 1000}}, {"face_normal", {0, -1, 0}}, {"sill", 900},
                                 {"sash", {{"product", kFireWindow}, {"frame", "ブリッジ枠"}, {"glass", 0}, {"grade", "網入り"}}}});
  EXPECT_EQ(modeler.history().undoCount(), steps + 1);
  ASSERT_EQ(r["sashes"]["openings"].size(), 1u);
  EXPECT_EQ(r["sashes"]["openings"][0]["index"], 2);
  EXPECT_EQ(r["sashes"]["openings"][0]["certification"], "EB-2718-1");
  const auto list = modeler.openings(wall);
  ASSERT_TRUE(list);
  ASSERT_EQ(list->size(), 2u);
  EXPECT_NEAR(list->back().width, 740, 0.5);  // 内法基準寸法 740×700
  EXPECT_NEAR(list->back().height, 700, 0.5);
  // A refused choice: nothing placed.
  const json refused = call("place_openings", {{"host", wall}, {"at", {1000, 0, 1000}}, {"face_normal", {0, -1, 0}},
                                               {"sash", {{"product", kFireWindow}, {"frame", "ブリッジ枠"}, {"glass", 0}, {"grade", "耐熱強化"}}}});
  EXPECT_FALSE(refused.value("ok", true));
  EXPECT_EQ(modeler.openings(wall)->size(), 2u);
  // One undo takes the opening and its product away.
  ASSERT_TRUE(modeler.undo());
  EXPECT_EQ(modeler.openings(wall)->size(), 1u);
  // Without 'sash', width and height are still asked for.
  EXPECT_FALSE(call("place_openings", {{"host", wall}, {"at", {3000, 0, 1000}}}).value("ok", true));
}

// docs/lanes/sash.md (3): the entrance door (ジエスタ2防火戸: the design group names the certificate), the interior
// fittings (ラシッサ: size and kind only, no U, η or 防火設備) and the maker's hand (L / R) as SketchBRep's hinge / slide
// where it is checked, kept and said where it is not.
TEST_F(Sash, EntranceDoorsInteriorFittingsAndHands) {
  constexpr const char* kDoor = "lixil-giesta2-fire-k2-katabiraki-9242330";
  constexpr const char* kInterior = "lixil-interior-rashissa-door-standard-hata-07720";
  sbr::doc::SashChoice d;
  d.product = kDoor;
  d.glass = 0;
  auto r = sbr::doc::resolveSash(d);
  ASSERT_TRUE(r.refused.empty()) << r.refused;
  EXPECT_EQ(r.fire->certification, "EB-1988-9");
  EXPECT_DOUBLE_EQ(r.u, 1.79);
  EXPECT_DOUBLE_EQ(r.width, 924);
  d.glass = 1;
  r = sbr::doc::resolveSash(d);
  ASSERT_TRUE(r.refused.empty()) << r.refused;
  EXPECT_EQ(r.fire->certification, "EB-1989-9");
  EXPECT_DOUBLE_EQ(r.u, 2.23);
  d.grade = "採光なし";  // the 採光あり design is not under the 採光なし certificate
  EXPECT_FALSE(sbr::doc::resolveSash(d).refused.empty());
  d.grade.clear();
  // smallfix5: the maker's 左右 is checked for this door (MAM-932G: 右吊元・左吊元 seen from outside), L is taken.
  d.hand = "L";
  EXPECT_TRUE(sbr::doc::resolveSash(d).refused.empty()) << sbr::doc::resolveSash(d).refused;
  EXPECT_TRUE(sbr::doc::sashHandConfirmed(*sbr::doc::resolveSash(d).family, *sbr::doc::resolveSash(d).product));

  // Left out, the hand stays the opening's (まとめ役の決め 4), said with the maker's letter.
  json placed = ok("place_openings", {{"host", wall}, {"at", {700, 0, 1165}}, {"face_normal", {0, -1, 0}}, {"sill", 0},
                                      {"sash", {{"product", kDoor}, {"glass", 0}}}});
  ASSERT_EQ(placed["sashes"]["openings"].size(), 1u);
  EXPECT_EQ(placed["sashes"]["openings"][0]["certification"], "EB-1988-9");
  EXPECT_NE(placed.value("hand_note", std::string()).find("勝手は開口のまま"), std::string::npos) << placed.dump();
  EXPECT_EQ(placed.value("hand_note", std::string()).find("確かめていない"), std::string::npos) << placed.dump();
  EXPECT_NEAR(modeler.openings(wall)->back().width, 924, 0.5);

  // ラシッサ 077: the size and kind, no performance; L is the hinge on the left seen from the side it opens to.
  placed = ok("place_openings", {{"host", wall}, {"at", {3300, 0, 1100}}, {"face_normal", {0, -1, 0}}, {"sill", 0},
                                 {"sash", {{"product", kInterior}, {"hand", "L"}}}});
  const json last = placed["sashes"]["openings"].back();
  EXPECT_EQ(last["product"], kInterior);
  EXPECT_TRUE(last.value("interior", false));
  EXPECT_EQ(last["hand"], "L");
  EXPECT_TRUE(last["U"].is_null() || last["U"].get<double>() < 0);
  const std::size_t index = last["index"].get<std::size_t>();
  const auto fitting = [&] {
    return json::parse(modeler.document().find(wall)->attributes.at("opening_fittings"))
        .at(modeler.openings(wall)->back().id);
  };
  EXPECT_EQ(fitting().value("hinge", std::string()), "left");
  // R: the hinge goes right, said.
  json r2 = ok("set_opening_sash", {{"host", wall}, {"index", index}, {"product", kInterior}, {"hand", "R"}});
  EXPECT_EQ(fitting().value("hinge", std::string()), "right");
  EXPECT_NE(r2.value("hand_note", std::string()).find("変えました"), std::string::npos) << r2.dump();
  EXPECT_EQ(sbr::doc::sashHandFitting("sliding_single", "L"), R"({"slide":"right"})");
  EXPECT_EQ(sbr::doc::sashHandOf(R"({"type":"sliding_single","slide":"left"})"), "R");
}

// smallfix5 (勝手口の調べ物 §0 の 3): the back doors open outwards whatever the opening had, their L / R is LIXIL's
// 外観 (seen from outside, the side they open to) as SketchBRep's hinge, the サーモスⅡ-H 採風勝手口ドアFS opens at its
// 内法基準寸法 (600 / 690 / 740, IS9000 p.278), and the usual products have the back doors.
TEST_F(Sash, BackDoorsOpenOutwardsWithTheirHand) {
  constexpr const char* kBack = "lixil-thermos2h-doors-zairai-back_door-07420";
  constexpr const char* kSaifu = "lixil-thermos2h-saifu-door-zairai-standard-06920";
  constexpr const char* kFireSaifu = "lixil-fgh-saifu-door-zairai-standard-07420";
  constexpr const char* kTerrace = "lixil-thermos2h-doors-zairai-terrace_door-07420";
  // Every outside 片開き door of the catalog opens outwards.
  int doors = 0;
  for (const auto& f : sbr::doc::sashCatalog())
    for (const auto& p : f.products) {
      const json fit = json::parse(p.fitting);
      if (p.interior() || fit.value("type", std::string()) != "swing_single") continue;
      ++doors;
      EXPECT_EQ(fit.value("swing", std::string()), "out") << p.id;
    }
  EXPECT_GT(doors, 100);
  // The hand: checked for the 勝手口ドア and 採風勝手口ドア (with the source); lane smallfix6: the テラスドア too (IS9000 p.275).
  const sbr::doc::SashFamily* f = nullptr;
  for (const char* id : {kBack, kSaifu, kFireSaifu}) {
    const auto* p = sbr::doc::sashProduct(id, &f);
    ASSERT_TRUE(p) << id;
    EXPECT_TRUE(sbr::doc::sashHandConfirmed(*f, *p)) << id;
    EXPECT_NE(p->handSource.find("外観"), std::string::npos) << id;
  }
  const auto* terrace = sbr::doc::sashProduct(kTerrace, &f);
  ASSERT_TRUE(terrace);
  EXPECT_TRUE(sbr::doc::sashHandConfirmed(*f, *terrace));
  EXPECT_NE(terrace->handSource.find("p.275"), std::string::npos);
  // 採風勝手口ドアFS: 069 [066] is 690 wide (内法基準寸法), the frame 730.
  const auto* saifu = sbr::doc::sashProduct(kSaifu, &f);
  ASSERT_TRUE(saifu);
  EXPECT_DOUBLE_EQ(saifu->w, 690);
  EXPECT_DOUBLE_EQ(saifu->W, 730);
  EXPECT_EQ(saifu->nominal, "06920");

  // An opening drawn as an inward door, left hinge: the product makes it outward (said), the hinge stays.
  json placed = ok("place_openings", {{"host", wall}, {"at", {3300, 0, 1015}}, {"face_normal", {0, -1, 0}},
                                      {"width", 740}, {"height", 2000}, {"sill", 0}});
  const auto list = modeler.openings(wall);
  ASSERT_TRUE(list);
  const std::size_t index = list->back().index;
  const std::string id = list->back().id;
  ok("set_opening_fittings", {{"host", wall}, {"openings", {index}},
                              {"fitting", {{"type", "swing_single"}, {"hinge", "left"}, {"swing", "in"}}}});
  const auto fitting = [&] {
    return json::parse(modeler.document().find(wall)->attributes.at("opening_fittings")).at(id);
  };
  json r = ok("set_opening_sash", {{"host", wall}, {"index", index}, {"product", kBack}, {"frame", "全面ガラス"}, {"glass", 0}});
  EXPECT_EQ(fitting().value("swing", std::string()), "out");
  EXPECT_EQ(fitting().value("hinge", std::string()), "left");
  const std::string note = r.value("hand_note", std::string());
  EXPECT_NE(note.find("左吊元・外開き（左（L））"), std::string::npos) << r.dump();
  EXPECT_NE(note.find("外開きなので"), std::string::npos) << r.dump();
  // R: LIXIL's 右吊元 seen from outside = the hinge on the right seen from the side it opens to.
  r = ok("set_opening_sash", {{"host", wall}, {"index", index}, {"product", kBack}, {"frame", "全面ガラス"}, {"glass", 0},
                              {"hand", "R"}});
  EXPECT_EQ(fitting().value("hinge", std::string()), "right");
  EXPECT_EQ(fitting().value("swing", std::string()), "out");
  EXPECT_NE(r.value("hand_note", std::string()).find("右吊元・外開き"), std::string::npos) << r.dump();
  const json read = ok("opening_sashes", {{"host", wall}});
  bool seen = false;
  for (const auto& s : read["openings"])
    if (s.value("product", std::string()) == kBack) {
      seen = true;
      EXPECT_EQ(s.value("hand", std::string()), "R") << s.dump();
    }
  EXPECT_TRUE(seen) << read.dump();
  const json one = ok("sash_catalog", {{"product", kBack}});
  EXPECT_TRUE(one.value("hand_confirmed", false));
  EXPECT_NE(one.value("hand_source", std::string()).find("IS9000"), std::string::npos);

  // The usual products: the back doors and the 防火設備 one (EB-2743-1).
  int back = 0;
  for (const auto& c : sbr::doc::sashCommonChoices()) {
    if (c.choice.product != kBack && c.choice.product != kFireSaifu &&
        c.choice.product != "lixil-thermos2h-doors-zairai-back_door_mid_rail-07420")
      continue;
    ++back;
    const auto rr = sbr::doc::resolveSash(c.choice);
    ASSERT_TRUE(rr.refused.empty()) << c.label << ": " << rr.refused;
    EXPECT_DOUBLE_EQ(rr.width, 740) << c.label;
    if (c.choice.product == kFireSaifu) {
      ASSERT_TRUE(rr.fire);
      EXPECT_EQ(rr.fire->certification, "EB-2743-1");
    }
  }
  EXPECT_EQ(back, 3);
}

// smallfix5 (docs/431 の気づいた事): a door whose product has no glass (ジエスタ2 採光なし) is no 「採光のための窓その他の
// 開口部」 (法 28 条 1 項): left out of the room's daylight area (said in the text), still counted for ventilation; the
// same door with glass (採光あり) counts; a door without a product stays a candidate as before.
TEST_F(Sash, ADoorWithoutGlassGivesNoDaylight) {
  constexpr const char* kDoor = "lixil-giesta2-fire-k2-katabiraki-9242330";
  ok("create_wall", {{"points", {{4000, 0}, {4000, 3000}, {0, 3000}, {0, 0}}}, {"thickness", 120}, {"height", 2700}});
  const std::string room = ok("create_room", {{"at", {2000, 1500}}, {"name", "LDK"}})["id"];
  ok("set_room_daylight", {{"id", room}, {"kind", "dwelling"}});
  ok("place_openings", {{"host", wall}, {"at", {3400, 0, 1165}}, {"face_normal", {0, -1, 0}}, {"sill", 0},
                        {"sash", {{"product", kDoor}, {"glass", 0}}}});
  ok("set_opening_daylight", {{"host", wall}, {"factor", 1.0}, {"basis", "D/H"}, {"ventilation_m2", 0.5}});
  const auto inputs = [&] {
    const json all = ok("room_opening_inputs");
    for (const auto& r : all["rooms"])
      if (r["id"] == room) return r;
    return json();
  };
  json r = inputs();
  ASSERT_EQ(r["opening_candidates"].size(), 2u) << r.dump();
  int without = 0;
  for (const auto& o : r["opening_candidates"])
    if (!o.value("no_daylight", std::string()).empty()) {
      ++without;
      EXPECT_NE(o["no_daylight"].get<std::string>().find("採光なし"), std::string::npos);
    }
  EXPECT_EQ(without, 1);
  const auto check = [&] {
    for (const auto& in : sbr::doc::roomOpeningInputs(modeler.document()).rooms)
      if (in.room.id == room) return in;
    return sbr::doc::RoomOpeningInput{};
  };
  auto in = check();
  EXPECT_NEAR(in.daylightArea, 1000.0 * 1000.0, 1.0);    // the 1000 × 1000 window only
  EXPECT_NEAR(in.ventilationArea, 2 * 0.5 * 1e6, 1.0);   // both, door included
  EXPECT_EQ(in.noDaylightIndices.size(), 1u);
  const std::string text = r["daylight_comparison"]["text"];
  EXPECT_NE(text.find("ガラスの無い扉 1 は採光に数えない"), std::string::npos) << text;

  // The 採光あり design group (glass): counted.
  const auto list = modeler.openings(wall);
  ok("set_opening_sash", {{"host", wall}, {"index", list->back().index}, {"product", kDoor}, {"glass", 1}});
  in = check();
  EXPECT_TRUE(in.noDaylightIndices.empty());
  EXPECT_NEAR(in.daylightArea, 1000.0 * 1000.0 + 924.0 * 2330.0, 1.0);
  // No product: a candidate as before.
  ok("set_opening_sash", {{"host", wall}, {"index", list->back().index}, {"clear", true}});
  in = check();
  EXPECT_TRUE(in.noDaylightIndices.empty());
  EXPECT_NEAR(in.daylightArea, 1000.0 * 1000.0 + 924.0 * 2330.0, 1.0);
}

// Lane comparefix1: a window given another type by its name takes that product's size, 品番 and performance with it, in one undo
// step; a size typed by hand is named in the answer; the type of no product, a product left behind, is told on the spot and in
// the check of stage 3.
TEST_F(Sash, AnotherTypeBringsItsSizeAndProduct) {
  ok("place_openings", {{"host", wall}, {"at", {3000, 0, 1000}}, {"face_normal", {0, -1, 0}}, {"sill", 900}, {"width", 700}, {"height", 700}});
  const auto check = [&] {
    const json checks = ok("permit_checks", {{"stage", 3}});
    for (const json& r : checks["rows"])
      if (r["item"] == "建具の型・寸法と製品") return r["details"].get<std::string>();
    return std::string();
  };
  const json glass = {{"host", wall}, {"product", kPlainWindow}, {"frame", "ブリッジ枠"}, {"glass", 0}};
  json one = glass, two = glass;
  one["index"] = 1;
  two["index"] = 2, two["product"] = kFireWindow, two["grade"] = "網入り";
  ok("set_opening_sash", one);
  ok("set_opening_sash", two);
  const std::string plain = "サーモスⅡ-H 単体引違い窓 マド 08307", fire = "防火戸FG-H 単体引違い窓 マド 07407";
  ASSERT_EQ(ok("opening_sashes", {{"host", wall}})["openings"][0]["label"], plain);
  EXPECT_EQ(check(), "");
  ok("set_opening_size", {{"host", wall}, {"openings", {1}}, {"width", 900}});
  EXPECT_NE(check().find("寸法は 900×"), std::string::npos) << check();

  const int steps = modeler.history().undoCount();
  json r = ok("change_opening_type", {{"only", {{"host", wall}, {"opening", 1}}}, {"type_name", fire}});
  EXPECT_EQ(modeler.history().undoCount(), steps + 1);
  EXPECT_EQ(r["changed"], 1);
  const std::string said = r["said"];
  EXPECT_NE(said.find("→ 740×700"), std::string::npos) << said;
  EXPECT_NE(said.find("手で変えてあった"), std::string::npos) << said;
  EXPECT_FALSE(r.contains("misfits")) << r.dump();
  EXPECT_DOUBLE_EQ(row()->width, 740);
  EXPECT_DOUBLE_EQ(row()->height, 700);
  EXPECT_EQ(row()->product, "防火戸FG-H 07407");
  EXPECT_EQ(row()->fireCertification, "EB-2718-1");
  EXPECT_EQ(check(), "");
  ASSERT_TRUE(modeler.undo());
  EXPECT_DOUBLE_EQ(row()->width, 900);
  EXPECT_EQ(row()->product, "サーモスⅡ-H 08307");

  // A type of one's own, of no product: its registered size; the product stays, and is told.
  ok("define_fitting_type", {{"name", "窓A"}, {"fitting", {{"type", "sliding_double"}}}, {"opening_size", {{"width", 1200}, {"height", 900}, {"sill", 900}}}});
  r = ok("change_opening_type", {{"only", {{"host", wall}, {"opening", 1}}}, {"fitting", {{"type_name", "窓A"}}}});
  EXPECT_DOUBLE_EQ(row()->width, 1200);
  EXPECT_DOUBLE_EQ(row()->height, 900);
  if (!ok("opening_sashes", {{"host", wall}})["openings"].empty() && r.contains("misfits")) {
    EXPECT_NE(r["said"].get<std::string>().find("合っていません"), std::string::npos) << r.dump();
    EXPECT_NE(check().find("窓A"), std::string::npos) << check();
  } else {
    EXPECT_NE(row()->product, "サーモスⅡ-H 08307") << r.dump();  // of another kind: the product went with the fitting
  }
  // One that does not fit changes nothing; an unknown type is refused in words.
  ok("define_fitting_type", {{"name", "大窓"}, {"fitting", {{"type", "window"}}}, {"opening_size", {{"width", 3900}, {"height", 900}, {"sill", 900}}}});
  EXPECT_FALSE(call("change_opening_type", {{"only", {{"host", wall}, {"opening", 1}}}, {"type_name", "大窓"}}).value("ok", true));
  EXPECT_FALSE(call("change_opening_type", {{"only", {{"host", wall}, {"opening", 1}}}, {"type_name", "無い型"}}).value("ok", true));
  EXPECT_DOUBLE_EQ(row()->width, 1200);
}
