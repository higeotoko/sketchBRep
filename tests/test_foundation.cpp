#include <gtest/gtest.h>
#include <nlohmann/json.hpp>
#include "sbr/ConstructionFoundation.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/NativeFormat.h"
#include "sbr/geom/Measure.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;
namespace {
struct Foundation : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  std::vector<ObjectId> ids;
  ObjectId sill(gp_Pnt a, gp_Pnt b) {
    Modeler::MemberSpec spec; spec.start=a; spec.end=b;
    spec.section.width=spec.section.depth=120; spec.up=gp::DZ(); spec.anchor.up=1;
    spec.role="sill"; spec.materialClass="timber";
    auto id=m.createMember(spec); EXPECT_TRUE(id); if(!id) return {};
    ids.push_back(*id);return *id;
  }
  void ring() {
    sill({0,0,540},{3000,0,540}); sill({3000,0,540},{3000,2000,540});
    sill({3000,2000,540},{0,2000,540}); sill({0,2000,540},{0,0,540});
  }
  json inputs() { return {{"sources",ids}}; }
  json call(const char* command,json args=json::object()) {
    return json::parse(api.execute(json{{"command",command},{"args",args}}.dump()));
  }
  json generate(json args=json::object()) {
    if(!args.contains("inputs") && !args.contains("replace")) args["inputs"]=inputs();
    auto r=m.generateFoundation(args.dump()); EXPECT_TRUE(r) << r.error();
    return r?json::parse(*r):json::object();
  }
  json check(const std::string& id) {
    auto r=construction::checkFoundation(m.document(),json{{"foundation",id}}.dump());
    EXPECT_TRUE(r) << r.error();return r?json::parse(*r)["plans"][0]:json::object();
  }
};
}

TEST_F(Foundation, RingUsesNetVolumesAndOneUndo) {
  ring(); const auto before=serializeDocument(m.document()); const auto undo=m.history().undoCount();
  const auto r=generate(); const std::string root=r.at("foundation");
  EXPECT_NEAR(r["top_z"].get<double>(),400,1e-6);
  EXPECT_NEAR(r["quantities"]["foundation_stem"]["volume_m3"].get<double>(),.9,1e-8);
  EXPECT_NEAR(r["quantities"]["foundation_footing"]["volume_m3"].get<double>(),.675,1e-8);
  EXPECT_EQ(m.history().undoCount(),undo+1); EXPECT_EQ(m.document().objects().size(),7u);
  auto c=check(root); EXPECT_EQ(c["status"],"current"); EXPECT_FALSE(c["verified"]);
  for(const auto& [role,q]:c["quantities"].items()) EXPECT_EQ(q["solids"],1);
  for(const auto& source:c["sources"]) EXPECT_EQ(source["packing_gap_matches"],true);
  ASSERT_TRUE(m.undo()); EXPECT_EQ(serializeDocument(m.document()),before);
  ASSERT_TRUE(m.redo()); EXPECT_EQ(check(root)["status"],"current");
}

// Lane houses2: the insulation given to a stem with the outside it faces is not a hand edit of the foundation (before: "modified").
TEST_F(Foundation, InsulationWithItsExposureIsNotAHandEdit) {
  ring(); const std::string root=generate().at("foundation");
  std::string stem;
  for(const auto& o:m.document().objects()) if(o.attributes.count("kind")&&o.attributes.at("kind")=="foundation_stem") stem=o.id;
  ASSERT_FALSE(stem.empty());
  const auto r=call("set_insulation",{{"ids",{stem}},{"material","押出法ポリスチレンフォーム 3種bA"},{"thickness_mm",50},{"conductivity",0.028},
      {"placement","inside"},{"exposure","outside_air"},{"source","試し"}});
  ASSERT_TRUE(r["ok"]) << r.dump(); EXPECT_EQ(check(root)["status"],"current");
}

TEST_F(Foundation, TeeAndReversedDuplicateHaveNoDoubleVolume) {
  ring(); sill({0,1000,540},{3000,1000,540}); sill({3000,1000,540},{0,1000,540});
  const auto r=generate();
  // lane floorfound (D-13): the interior run parts the underfloor in two: one 人通口 (600 × 330 from the top) joins them
  EXPECT_NEAR(r["generated_parts_volume_m3"].get<double>(),2.003625-.6*.15*.33,1e-8);
  EXPECT_EQ(r["underfloor_passages"]["added"].size(),1u);
}

TEST_F(Foundation, PreviewIsReadOnlyApplyNeedsRevisionAndBatchUndoesTogether) {
  ring(); const auto before=serializeDocument(m.document());const auto undo=m.history().undoCount();
  const auto p=call("generate_foundation",{{"inputs",inputs()}});
  ASSERT_TRUE(p["ok"]) << p.dump(); EXPECT_TRUE(p["result"]["preview"]);
  EXPECT_EQ(serializeDocument(m.document()),before);EXPECT_EQ(m.history().undoCount(),undo);
  EXPECT_FALSE(call("generate_foundation",{{"inputs",inputs()},{"preview",false}})["ok"]);
  auto stale=call("generate_foundation",{{"inputs",inputs()},{"preview",false},{"expected_revision",0}});
  EXPECT_FALSE(stale["ok"]);
  auto applied=call("batch",{{"commands",json::array({{{"command","generate_foundation"},
      {"args",{{"inputs",inputs()},{"preview",false}}}}})}});
  ASSERT_TRUE(applied["ok"])<<applied.dump(); EXPECT_EQ(m.history().undoCount(),undo+1);
  auto revision=m.history().revision();ASSERT_TRUE(call("check_foundation")["ok"]);
  EXPECT_EQ(m.history().revision(),revision);
  ASSERT_TRUE(m.undo());EXPECT_EQ(serializeDocument(m.document()),before);
}

TEST_F(Foundation, IdenticalRunIsIdempotentProfileChangeRequiresReplace) {
  ring();auto r=generate();const std::string root=r["foundation"];const auto undo=m.history().undoCount();
  EXPECT_TRUE(generate()["unchanged"]); EXPECT_EQ(m.history().undoCount(),undo);
  auto in=inputs();in["stem_width"]=180;
  EXPECT_FALSE(m.generateFoundation(json{{"inputs",in}}.dump()));
  r=generate({{"replace",root},{"inputs",{{"stem_width",180}}}});
  EXPECT_EQ(r["foundation"],root);EXPECT_EQ(m.history().undoCount(),undo+1);
  EXPECT_NEAR(r["quantities"]["foundation_stem"]["volume_m3"].get<double>(),1.08,1e-8);
  ASSERT_TRUE(m.undo());EXPECT_NEAR(check(root)["quantities"]["foundation_stem"]["volume_m3"].get<double>(),.9,1e-8);
}

TEST_F(Foundation, SourceMoveMarksStaleRegenerationFollowsAndPersistsRecipes) {
  ring(); const auto r=generate();const std::string root=r["foundation"];
  gp_Trsf move; move.SetTranslation(gp_Vec(123,456,100)); ASSERT_TRUE(m.transform(ids,move,"Move Sills"));
  auto c=check(root);EXPECT_EQ(c["status"],"needs_regeneration");
  for(const auto& s:c["sources"]) EXPECT_TRUE(s["packing_gap_matches"].is_null());
  const auto fresh=generate({{"replace",root}});EXPECT_NEAR(fresh["top_z"].get<double>(),500,1e-6);
  Document reopened;ASSERT_TRUE(deserializeDocument(serializeDocument(m.document()),reopened));
  auto result=construction::checkFoundation(reopened);ASSERT_TRUE(result);
  EXPECT_EQ(json::parse(*result)["plans"][0]["status"],"current");
  for(const auto& o:reopened.objects()) if(o.parent==root) EXPECT_FALSE(checkRecipe(o,reopened.regenContext()).has_value());
}

// docs/lanes/exampleh.md: 基礎断熱 on the stems (set_insulation, set_envelope_inputs) is not a hand edit of the foundation; moving it still is.
TEST_F(Foundation, StemInsulationIsNotAManualEdit) {
  ring();auto r=generate();const std::string root=r["foundation"],part=r["quantities"]["foundation_stem"]["id"];
  EXPECT_EQ(check(root)["status"],"current");
  ASSERT_TRUE(m.setInsulation({part},"押出法ポリスチレンフォーム 3種bA",50,0.028,0,"inside","test"));
  EXPECT_EQ(check(root)["status"],"current");
  const auto scope=call("set_envelope_inputs",{{"items",json::array({{{"id",part},{"foundation","whole"}}})}});
  ASSERT_TRUE(scope["ok"]) << scope.dump();
  EXPECT_EQ(check(root)["status"],"current");
  gp_Trsf move;move.SetTranslation(gp_Vec(50,0,0)); ASSERT_TRUE(m.transform({part},move,"Manual Edit"));
  EXPECT_EQ(check(root)["status"],"modified");
}

// Lane gridframe (例題H の抜け 8): made again, the stems keep the insulation and the envelope inputs put on them.
TEST_F(Foundation, StemInsulationIsCarriedWhenMadeAgain) {
  ring();auto r=generate();const std::string root=r["foundation"],part=r["quantities"]["foundation_stem"]["id"];
  ASSERT_TRUE(m.setInsulation({part},"押出法ポリスチレンフォーム 3種bA",50,0.028,0,"inside","test"));
  const auto scope=call("set_envelope_inputs",{{"items",json::array({{{"id",part},{"foundation","whole"}}})}});
  ASSERT_TRUE(scope["ok"]) << scope.dump();
  const std::string insulation=m.document().find(part)->attributes.at("insulation"),envelope=m.document().find(part)->attributes.at("envelope");
  auto again=generate({{"replace",root},{"inputs",{{"stem_height",500}}}});
  const std::string stem=again["quantities"]["foundation_stem"]["id"];
  ASSERT_NE(m.document().find(stem),nullptr);
  EXPECT_EQ(m.document().find(stem)->attributes.at("insulation"),insulation);
  EXPECT_EQ(m.document().find(stem)->attributes.at("envelope"),envelope);
  ASSERT_EQ(again["carried"].size(),1u) << again.dump();
  EXPECT_EQ(again["carried"][0]["kind"],"foundation_stem");
  EXPECT_EQ(check(root)["status"],"current");  // carried inputs are not a hand edit
  // A foundation with nothing on it carries nothing.
  ASSERT_TRUE(m.undo());ASSERT_TRUE(m.undo());ASSERT_TRUE(m.undo());
  auto plain=generate({{"replace",root},{"inputs",{{"stem_height",500}}}});
  EXPECT_FALSE(plain.contains("carried"));
}

TEST_F(Foundation, ManualConcreteAndRootEditsAreProtected) {
  ring();auto r=generate();const std::string root=r["foundation"],part=r["quantities"]["foundation_stem"]["id"];
  gp_Trsf move;move.SetTranslation(gp_Vec(50,0,0)); ASSERT_TRUE(m.transform({part},move,"Manual Edit"));
  EXPECT_EQ(check(root)["status"],"modified");const auto before=serializeDocument(m.document());
  EXPECT_FALSE(m.generateFoundation(json{{"replace",root}}.dump()));EXPECT_EQ(serializeDocument(m.document()),before);
  generate({{"replace",root},{"on_modified","replace"}});EXPECT_EQ(check(root)["status"],"current");
  ASSERT_TRUE(m.transform({root},move,"Manual Root Move"));EXPECT_EQ(check(root)["status"],"modified");
  EXPECT_FALSE(m.generateFoundation(json{{"replace",root}}.dump()));
}

TEST_F(Foundation, InvalidSourcesFailWithoutMutation) {
  ring();const auto before=serializeDocument(m.document());
  auto bad=inputs();bad["footing_width"]=100;EXPECT_FALSE(m.generateFoundation(json{{"inputs",bad}}.dump()));
  EXPECT_FALSE(m.generateFoundation(R"({"inputs":{"sources":["missing"]}})"));
  EXPECT_FALSE(m.generateFoundation(R"({"inputs":{"sources":[],"typo":2}})"));
  EXPECT_EQ(serializeDocument(m.document()),before);
  gp_Trsf move;move.SetTranslation(gp_Vec(0,0,100));ASSERT_TRUE(m.transform({ids[0]},move,"Step"));
  const auto stepped=serializeDocument(m.document());EXPECT_FALSE(m.generateFoundation(json{{"inputs",inputs()}}.dump()));
  EXPECT_EQ(serializeDocument(m.document()),stepped);
}

TEST_F(Foundation, SharedFrameSillsAndRotatedParentAreSupported) {
  auto frame=m.generateFrame(R"({"inputs":{"x_bays":2,"y_bays":2,"storeys":1}})");ASSERT_TRUE(frame)<<frame.error();
  const std::string id=json::parse(*frame)["frame"];
  gp_Trsf rotation;rotation.SetRotation(gp_Ax1(gp::Origin(),gp::DZ()),.4);
  ASSERT_TRUE(m.transform({id},rotation,"Rotate Frame"));
  auto r=generate({{"inputs",{{"frame",id}}}});const std::string root=r.at("foundation");
  auto c=check(root);EXPECT_EQ(c["status"],"current");EXPECT_GT(c["sources"].size(),3u);
  EXPECT_NEAR(c["top_z"].get<double>(),400,1e-6);
  for(const auto& s:c["sources"]) EXPECT_EQ(s["packing_gap_matches"],true);
  EXPECT_FALSE(m.levels().empty());
}

TEST_F(Foundation, ManualTopReportsPackingMismatchAndCanReturnToAutomatic) {
  ring();auto r=generate({{"inputs",{{"sources",ids},{"top_z",300}}}});const std::string root=r["foundation"];
  const auto checked=check(root);
  for(const auto& s:checked["sources"]) EXPECT_EQ(s["packing_gap_matches"],false);
  r=generate({{"replace",root},{"inputs",{{"top_z",nullptr}}}});
  EXPECT_NEAR(r["top_z"].get<double>(),400,1e-6);
  EXPECT_FALSE(r["inputs"].contains("top_z"));
}

TEST_F(Foundation, DeletedPartNeverClaimsCompleteVolumeAndSourceDeletionIsReported) {
  ring();auto r=generate();const std::string root=r["foundation"],part=r["quantities"]["foundation_stem"]["id"];
  ASSERT_TRUE(m.remove({part}));auto c=check(root);EXPECT_EQ(c["status"],"modified");
  EXPECT_TRUE(c["generated_parts_volume_m3"].is_null());EXPECT_NEAR(c["known_parts_volume_m3"].get<double>(),.675,1e-8);
  EXPECT_FALSE(m.generateFoundation(json{{"replace",root}}.dump()));
  generate({{"replace",root},{"on_modified","replace"}});EXPECT_EQ(check(root)["status"],"current");
  ASSERT_TRUE(m.remove({ids[0]}));EXPECT_EQ(check(root)["status"],"source_missing_or_unsupported");
  const auto before=serializeDocument(m.document());EXPECT_FALSE(m.generateFoundation(json{{"replace",root}}.dump()));
  EXPECT_EQ(serializeDocument(m.document()),before);
}

TEST_F(Foundation, FrameRegenerationUsesNewSillsWithoutChangingLevelsOrFrame) {
  auto frame=m.generateFrame(R"({"inputs":{"x_bays":2,"y_bays":2,"storeys":1}})");ASSERT_TRUE(frame);
  const std::string id=json::parse(*frame)["frame"];
  const auto r=generate({{"inputs",{{"frame",id}}}});const std::string root=r["foundation"];
  frame=m.generateFrame(json{{"replace",id},{"inputs",{{"x_bays",3}}}}.dump());ASSERT_TRUE(frame)<<frame.error();
  EXPECT_EQ(check(root)["status"],"needs_regeneration");
  const auto count=m.levels().size(),objects=m.document().objects().size();
  generate({{"replace",root}});EXPECT_EQ(m.levels().size(),count);EXPECT_EQ(m.document().objects().size(),objects);
  EXPECT_EQ(check(root)["status"],"current");
}

TEST_F(Foundation, ApiEffectsPreserveReadOnlyInspectionAndDefaultPreview) {
  EXPECT_EQ(api.effectOf(R"({"command":"check_foundation"})"),api::CommandApi::Effect::Read);
  EXPECT_EQ(api.effectOf(R"({"command":"generate_foundation"})"),api::CommandApi::Effect::Read);
  EXPECT_EQ(api.effectOf(R"({"command":"generate_foundation","args":{"preview":false}})"),api::CommandApi::Effect::ModelWrite);
}

// docs/200: the permit workflow's stage 8 (基礎) reads the same checks: the plan and whether it
// is current, the sills found on it, and what is not assessed.
#include "sbr/doc/Schedules.h"
TEST_F(Foundation, PermitStageReadsThePlanAndTheSupports) {
  auto rowOf = [&](const std::string& item) {
    for (const auto& c : doc::permitFoundationChecks(m.document()))
      if (c.item == item) return c;
    ADD_FAILURE() << "no row " << item;
    return doc::PermitCheck{};
  };
  EXPECT_EQ(rowOf("基礎").state, "未入力");
  EXPECT_EQ(rowOf("土台・柱の支え").state, "未評価");  // nothing to rest on anything yet
  ring();
  EXPECT_EQ(rowOf("土台・柱の支え").state, "要確認");  // sills with no foundation under them
  const auto r = generate();
  const std::string root = r.at("foundation");
  const std::string name = m.document().find(root)->name;
  auto plan = rowOf(name);
  EXPECT_EQ(plan.state, "入力済み") << plan.details;
  EXPECT_NE(plan.details.find("立上り"), std::string::npos) << plan.details;
  ASSERT_EQ(plan.targets.size(), 1u);
  EXPECT_EQ(plan.targets[0], root);
  EXPECT_EQ(rowOf("土台・柱の支え").state, "形の上で支えあり") << rowOf("土台・柱の支え").details;
  EXPECT_NE(rowOf("まだ確かめていない事").details.find("地盤"), std::string::npos);
  // A sill moved: the plan no longer matches it.
  ASSERT_TRUE(m.move({ids[0]}, gp_Vec(0, -100, 0)));
  plan = rowOf(name);
  EXPECT_EQ(plan.state, "要確認");
  EXPECT_NE(plan.details.find("作り直します"), std::string::npos) << plan.details;
}
