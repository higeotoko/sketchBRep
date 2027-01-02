#include <gtest/gtest.h>
#include <nlohmann/json.hpp>
#include "sbr/ConstructionFoundation.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/NativeFormat.h"
#include "sbr/doc/FoundationGround.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SectionDetailSheets.h"
#include "sbr/doc/PermitIntake.h"
#include <set>
#include <cstdlib>
#include "sbr/geom/Measure.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;
namespace {
// Mat foundation (べた基礎): stems under the sills on a slab filling their outline.
// Ring 3000×2000 on 120 sills, bottom at Z=420; defaults stem 150×400, slab 150, packing 20.
struct FoundationMat : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  std::vector<ObjectId> ids;
  ObjectId sill(gp_Pnt a, gp_Pnt b) {
    Modeler::MemberSpec spec; spec.start=a; spec.end=b;
    spec.section.width=spec.section.depth=120; spec.up=gp::DZ(); spec.anchor.up=1;
    spec.role="sill"; spec.materialClass="timber";
    auto id=m.createMember(spec); EXPECT_TRUE(id); if(!id) return {};
    ids.push_back(*id); return *id;
  }
  void ring(double x=0, double y=0) {
    sill({x,y,540},{x+3000,y,540}); sill({x+3000,y,540},{x+3000,y+2000,540});
    sill({x+3000,y+2000,540},{x,y+2000,540}); sill({x,y+2000,540},{x,y,540});
  }
  json inputs(json extra=json::object()) { json in={{"type","mat"},{"sources",ids}}; in.merge_patch(extra); return in; }
  json generate(json args=json::object()) {
    if(!args.contains("inputs") && !args.contains("replace")) args["inputs"]=inputs();
    auto r=m.generateFoundation(args.dump()); EXPECT_TRUE(r) << r.error();
    return r?json::parse(*r):json::object();
  }
  std::string refused(json args) {
    const auto before=serializeDocument(m.document()); const auto steps=m.history().undoCount();
    auto r=m.generateFoundation(args.dump()); EXPECT_FALSE(r);
    EXPECT_EQ(serializeDocument(m.document()),before); EXPECT_EQ(m.history().undoCount(),steps);
    return r?std::string():r.error();
  }
  json check(const std::string& id) {
    auto r=construction::checkFoundation(m.document(),json{{"foundation",id}}.dump());
    EXPECT_TRUE(r) << r.error(); return r?json::parse(*r)["plans"][0]:json::object();
  }
  Bnd_Box bounds(const std::string& id) { return geom::exactBounds(m.document().worldShape(*m.document().find(id))); }
};
}

TEST_F(FoundationMat, RingMakesStemsOnASlabFillingTheOutlineInOneUndo) {
  ring(); const auto before=serializeDocument(m.document()); const auto undo=m.history().undoCount();
  const auto r=generate(); const std::string root=r.at("foundation");
  EXPECT_EQ(r["name"],"べた基礎計画");
  EXPECT_NEAR(r["top_z"].get<double>(),400,1e-6);
  EXPECT_NEAR(r["quantities"]["foundation_stem"]["volume_m3"].get<double>(),1.5*.4,1e-8);
  EXPECT_NEAR(r["quantities"]["foundation_slab"]["volume_m3"].get<double>(),3.15*2.15*.15,1e-8);
  EXPECT_FALSE(r["quantities"].contains("foundation_footing"));
  // 根入れ部 300 wide, 150 below the slab, under the outer stems: centre-line 10 m × 0.3 × 0.15.
  EXPECT_NEAR(r["quantities"]["foundation_edge_footing"]["volume_m3"].get<double>(),10*.3*.15,1e-8);
  const auto edge=bounds(r["quantities"]["foundation_edge_footing"]["id"]);
  EXPECT_NEAR(edge.CornerMin().Z(),-300,1e-6); EXPECT_NEAR(edge.CornerMax().Z(),-150,1e-6);
  EXPECT_NEAR(edge.CornerMin().X(),-150,1e-6); EXPECT_NEAR(edge.CornerMax().Y(),2150,1e-6);
  const auto slab=bounds(r["quantities"]["foundation_slab"]["id"]);
  EXPECT_NEAR(slab.CornerMin().Z(),-150,1e-6); EXPECT_NEAR(slab.CornerMax().Z(),0,1e-6);
  EXPECT_NEAR(slab.CornerMin().X(),-75,1e-6); EXPECT_NEAR(slab.CornerMax().Y(),2075,1e-6);
  const auto stem=bounds(r["quantities"]["foundation_stem"]["id"]);
  EXPECT_NEAR(stem.CornerMin().Z(),0,1e-6); EXPECT_NEAR(stem.CornerMax().Z(),400,1e-6);
  EXPECT_EQ(m.history().undoCount(),undo+1);
  auto c=check(root); EXPECT_EQ(c["status"],"current"); EXPECT_FALSE(c["verified"]);
  EXPECT_EQ(c["inputs"]["type"],"mat");
  for(const auto& [role,q]:c["quantities"].items()) EXPECT_EQ(q["solids"],1) << role;
  for(const auto& source:c["sources"]) EXPECT_EQ(source["packing_gap_matches"],true);
  ASSERT_TRUE(m.undo()); EXPECT_EQ(serializeDocument(m.document()),before);
  ASSERT_TRUE(m.redo()); EXPECT_EQ(check(root)["status"],"current");
}

TEST_F(FoundationMat, InteriorSillAddsAStemButNotSlab) {
  ring(); sill({0,1000,540},{3000,1000,540});
  const auto r=generate();
  // lane floorfound (D-13): one 人通口 (600 × 330 from the slab) through the interior run joins the two underfloors
  EXPECT_NEAR(r["quantities"]["foundation_stem"]["volume_m3"].get<double>(),(1.5+2.85*.15)*.4-.6*.15*.33,1e-8);
  EXPECT_NEAR(r["quantities"]["foundation_slab"]["volume_m3"].get<double>(),3.15*2.15*.15,1e-8);
  // The inner run is not outer: no 根入れ部 under it.
  EXPECT_NEAR(r["quantities"]["foundation_edge_footing"]["volume_m3"].get<double>(),10*.3*.15,1e-8);
}

TEST_F(FoundationMat, LShapedOutlineFollowsTheSills) {
  // 3000×2000 with a 1000×1000 corner cut out (an L): slab follows the outer edge of the stems.
  sill({0,0,540},{3000,0,540}); sill({3000,0,540},{3000,1000,540}); sill({3000,1000,540},{2000,1000,540});
  sill({2000,1000,540},{2000,2000,540}); sill({2000,2000,540},{0,2000,540}); sill({0,2000,540},{0,0,540});
  const auto r=generate();
  const double outer=3.15*2.15-1.0*1.0; // the notch shifts with the stem faces but keeps 1000×1000
  EXPECT_NEAR(r["quantities"]["foundation_slab"]["volume_m3"].get<double>(),outer*.15,1e-8);
  // Rectilinear loop: the band area is centre-line length × width (10 m here as well).
  EXPECT_NEAR(r["quantities"]["foundation_edge_footing"]["volume_m3"].get<double>(),10*.3*.15,1e-8);
  EXPECT_EQ(check(r["foundation"])["quantities"]["foundation_edge_footing"]["solids"],1);
}

TEST_F(FoundationMat, EdgeFootingCanBeOmittedOrResizedButNotNarrowerThanTheStem) {
  ring();
  auto r=generate({{"inputs",inputs({{"edge_depth",0}})}});
  EXPECT_FALSE(r["quantities"].contains("foundation_edge_footing"));
  EXPECT_EQ(r["inputs"]["edge_depth"],0);
  r=generate({{"replace",r["foundation"]},{"inputs",{{"edge_depth",250},{"edge_width",450}}}});
  EXPECT_NEAR(r["quantities"]["foundation_edge_footing"]["volume_m3"].get<double>(),10*.45*.25,1e-8);
  EXPECT_EQ(check(r["foundation"])["status"],"current");
  refused({{"replace",r["foundation"]},{"inputs",{{"edge_width",100}}}});
}

TEST_F(FoundationMat, PassageCutsOneInteriorStem) {
  ring(); sill({0,1000,540},{3000,1000,540});
  const auto r=generate({{"inputs",inputs({{"passages",{{{"at",{1500,1000}}}}}})}});
  EXPECT_NEAR(r["quantities"]["foundation_stem"]["volume_m3"].get<double>(),(1.5+2.85*.15)*.4-.6*.15*.33,1e-8);
  EXPECT_EQ(r["inputs"]["passages"][0]["width"],600); EXPECT_EQ(r["inputs"]["passages"][0]["height"],330);
  EXPECT_EQ(check(r["foundation"])["quantities"]["foundation_stem"]["solids"],1);
}

TEST_F(FoundationMat, PassageOnOuterStemJunctionOrNoStemIsRefused) {
  ring(); sill({0,1000,540},{3000,1000,540});
  EXPECT_NE(refused({{"inputs",inputs({{"passages",{{{"at",{1500,0}}}}}})}}).find("外周"),std::string::npos);
  EXPECT_NE(refused({{"inputs",inputs({{"passages",{{{"at",{300,1000}}}}}})}}).find("交差部"),std::string::npos);
  EXPECT_NE(refused({{"inputs",inputs({{"passages",{{{"at",{1500,500}}}}}})}}).find("立上りがありません"),std::string::npos);
  refused({{"inputs",inputs({{"passages",{{{"at",{1500,1000}},{"height",400}}}}})}});
  refused({{"inputs",inputs({{"passages",{{{"at",{1400,1000}}},{{"at",{1800,1000}}}}}})}});
}

TEST_F(FoundationMat, OpenOrSplitSillsAreRefused) {
  sill({0,0,540},{3000,0,540}); sill({3000,0,540},{3000,2000,540}); sill({3000,2000,540},{0,2000,540});
  EXPECT_NE(refused({{"inputs",inputs()}}).find("閉じた外周"),std::string::npos);
  ids.clear(); ring(0,0); ring(5000,0);
  EXPECT_NE(refused({{"inputs",inputs()}}).find("つながっていません"),std::string::npos);
}

TEST_F(FoundationMat, StripOptionsAreNotAcceptedAndTypeIsKeptOnReplace) {
  ring();
  refused({{"inputs",inputs({{"footing_width",450}})}});
  const auto r=generate(); const std::string root=r["foundation"];
  refused({{"replace",root},{"inputs",{{"type","strip"}}}});
  const auto again=generate({{"replace",root},{"inputs",{{"slab_thickness",200}}}});
  EXPECT_EQ(again["foundation"],root);
  EXPECT_NEAR(again["quantities"]["foundation_slab"]["volume_m3"].get<double>(),3.15*2.15*.2,1e-8);
  EXPECT_TRUE(generate({{"inputs",inputs({{"slab_thickness",200}})}})["unchanged"]);
}

TEST_F(FoundationMat, StripPlanOnTheSameSillsAsksToRemoveOne) {
  ring();
  ASSERT_TRUE(m.generateFoundation(json{{"inputs",{{"sources",ids}}}}.dump()));
  EXPECT_NE(refused({{"inputs",inputs()}}).find("別の種別"),std::string::npos);
}

TEST_F(FoundationMat, ReopenedPlanIsCurrentAndSillMoveAsksForRegeneration) {
  ring(); sill({1500,0,540},{1500,2000,540});
  const auto r=generate({{"inputs",inputs({{"passages",{{{"at",{1500,1000}},{"width",450},{"height",300}}}}})}});
  const std::string root=r["foundation"];
  Document reopened; ASSERT_TRUE(deserializeDocument(serializeDocument(m.document()),reopened));
  const auto c=construction::checkFoundation(reopened); ASSERT_TRUE(c);
  EXPECT_EQ(json::parse(*c)["plans"][0]["status"],"current");
  for(const auto& o:reopened.objects()) if(o.parent==root) EXPECT_FALSE(checkRecipe(o,reopened.regenContext()).has_value());
  gp_Trsf move; move.SetTranslation(gp_Vec(100,0,0)); ASSERT_TRUE(m.transform({ids[4]},move,"Move Inner Sill"));
  EXPECT_EQ(check(root)["status"],"needs_regeneration");
  // One sill raised: mixed heights are not one mat (same rule as strip footings).
  move.SetTranslation(gp_Vec(0,0,30)); ASSERT_TRUE(m.transform({ids[0]},move,"Raise Sill"));
  EXPECT_EQ(check(root)["status"],"source_missing_or_unsupported");
}

TEST_F(FoundationMat, FloorPostStandingOnTheSlabIsDetected) {
  ring(); generate();
  Modeler::MemberSpec s; s.start={1500,1000,0}; s.end={1500,1000,400}; s.section.width=s.section.depth=90;
  s.role="floor_post"; s.materialClass="timber";
  auto post=m.createMember(s); ASSERT_TRUE(post);
  auto r=construction::foundationSupports(m.document(),json{{"ids",{*post}}}.dump()); ASSERT_TRUE(r) << r.error();
  const auto row=json::parse(*r)["rows"][0];
  EXPECT_EQ(row["status"],"detected") << row.dump(); EXPECT_FALSE(row["verified"]);
}

// docs/lanes/permit-gaps.md: the 鋼製束 the frame leaves as marks get a product (values and their source, given by the
// person); the support check then compares the height from the slab to the 大引 with the product's range.
// Lane houses3 (家 D-6): a steel floor post 1,225 over its slab, within the product's range or past it, has its support told
// (over 1,000 it was "missing").
TEST_F(FoundationMat, ASteelFloorPostHighOverTheSlabHasItsSupport) {
  auto frame=m.generateFrame(R"({"inputs":{"x_bays":4,"y_bays":4}})"); ASSERT_TRUE(frame) << frame.error();
  generate({{"inputs",{{"type","mat"},{"frame",json::parse(*frame)["frame"]}}}});
  ObjectId post;
  for(const auto& o:m.document().objects()) if(post.empty() && Modeler::isSteelFloorPost(m.document(),o)) post=o.id;
  ASSERT_FALSE(post.empty());
  const json product={{"name","架空の鋼製束 H"},{"adjust_min_mm",100},{"adjust_max_mm",500},{"load_kn",10},{"source","架空のカタログ p.3"}};
  ASSERT_TRUE(json::parse(api.execute(json{{"command","set_floor_post_products"},{"args",{{"products",{product}},{"use","架空の鋼製束 H"}}}}.dump()))["ok"]);
  gp_Trsf up; up.SetTranslation(gp_Vec(0,0,800)); std::vector<ObjectId> raised={post};  // with the 大引 it holds up
  for(const auto& o:m.document().objects()) {const auto k=o.attributes.find("kind");if(k!=o.attributes.end() && k->second=="floor_girder") raised.push_back(o.id);}
  ASSERT_TRUE(m.transform(raised,up,"Raise Posts"));
  const auto status=[&](json args) {
    args["ids"]={post};
    auto r=construction::foundationSupports(m.document(),args.dump()); EXPECT_TRUE(r) << r.error();
    return json::parse(*r)["rows"][0]["status"].get<std::string>();
  };
  EXPECT_EQ(status(json::object()),"out_of_range");
  EXPECT_EQ(status({{"search_depth_mm",1000}}),"missing");  // as asked for
}

TEST_F(FoundationMat, SteelFloorPostsTakeTheProductChosenAndItsHeightRange) {
  auto frame=m.generateFrame(R"({"inputs":{"x_bays":4,"y_bays":4}})"); ASSERT_TRUE(frame) << frame.error();
  const std::string id=json::parse(*frame)["frame"];
  generate({{"inputs",{{"type","mat"},{"frame",id}}}});
  std::vector<ObjectId> posts;
  for(const auto& o:m.document().objects()) if(Modeler::isSteelFloorPost(m.document(),o)) posts.push_back(o.id);
  ASSERT_FALSE(posts.empty());
  const auto rowsOf=[&] {
    auto r=construction::foundationSupports(m.document(),json{{"ids",posts}}.dump()); EXPECT_TRUE(r) << r.error();
    return r?json::parse(*r)["rows"]:json::array();
  };
  const auto stage8=[&] {
    for(const auto& c:permitFoundationChecks(m.document())) if(c.item=="鋼製束の製品") return c;
    return PermitCheck{};
  };
  // None chosen: not evaluated, and the row says what to do and selects the posts.
  for(const auto& row:rowsOf()) {
    EXPECT_EQ(row["status"],"not_evaluated");
    EXPECT_NE(row["reason"].get<std::string>().find("鋼製束の製品が未選定"),std::string::npos) << row.dump();
  }
  EXPECT_EQ(stage8().state,"未入力");
  EXPECT_EQ(stage8().targets.size(),posts.size());
  EXPECT_NE(stage8().details.find("構造・材料の入力 › 鋼製束"),std::string::npos);
  // The source is required; a range the wrong way round is refused; nothing changes.
  const auto call=[&](const std::string& command,json args) {
    return json::parse(api.execute(json{{"command",command},{"args",args}}.dump()));
  };
  EXPECT_FALSE(call("set_floor_post_products",{{"products",{{{"name","A"},{"adjust_min_mm",100},{"adjust_max_mm",900},{"source",""}}}}})["ok"]);
  EXPECT_FALSE(call("set_floor_post_products",{{"products",{{{"name","A"},{"adjust_min_mm",900},{"adjust_max_mm",100},{"source","s"}}}}})["ok"]);
  EXPECT_FALSE(call("set_floor_post_products",{{"products",json::array()},{"use","A"}})["ok"]);
  EXPECT_EQ(m.document().settings().floorPostProducts,"{}");
  // A wide one for all: every post stands on the slab within its range.
  const json wide={{"name","架空の鋼製束 W"},{"adjust_min_mm",10},{"adjust_max_mm",1500},{"load_kn",10},{"source","架空のカタログ p.1"}};
  const json narrow={{"name","架空の鋼製束 N"},{"adjust_min_mm",1000},{"adjust_max_mm",1200},{"source","架空のカタログ p.2"}};
  auto done=call("set_floor_post_products",{{"products",{wide,narrow}},{"use","架空の鋼製束 W"}});
  ASSERT_TRUE(done["ok"]) << done.dump();
  for(const auto& row:rowsOf()) {
    EXPECT_EQ(row["status"],"detected") << row.dump();
    EXPECT_EQ(row["product"],"架空の鋼製束 W");
    EXPECT_GT(row["post_height_mm"].get<double>(),10);
  }
  EXPECT_EQ(stage8().state,"入力済み");
  EXPECT_NE(stage8().details.find("架空のカタログ p.1"),std::string::npos);
  // One post its own (too short) product: out of the range, said in words; read back by floor_post_products.
  done=call("set_floor_post_product",{{"ids",{posts[0]}},{"product","架空の鋼製束 N"}});
  ASSERT_TRUE(done["ok"]) << done.dump();
  const auto read=call("floor_post_products",json::object());
  ASSERT_TRUE(read["ok"]);
  EXPECT_EQ(read["result"]["use"],"架空の鋼製束 W");
  EXPECT_EQ(read["result"]["unchosen"],0);
  int own=0;for(const auto& p:read["result"]["posts"]) if(p["own"]==true) {++own;EXPECT_EQ(p["product"],"架空の鋼製束 N");}
  EXPECT_EQ(own,1);
  bool outside=false;
  for(const auto& row:rowsOf()) if(row["id"]==posts[0]) outside=row["status"]=="out_of_range";
  EXPECT_TRUE(outside);
  bool said=false;
  for(const auto& c:permitFoundationChecks(m.document()))
    if(c.item=="土台・柱の支え") said=c.details.find("調整できる高さの外")!=std::string::npos;
  EXPECT_TRUE(said);
  // Kept in the file; each choice one undo step.
  Document reopened; ASSERT_TRUE(deserializeDocument(serializeDocument(m.document()),reopened));
  EXPECT_EQ(Modeler::floorPostProductsOf(reopened).posts.size(),1u);
  EXPECT_EQ(Modeler::floorPostProductsOf(reopened).products.size(),2u);
  ASSERT_TRUE(m.undo());
  EXPECT_TRUE(Modeler::floorPostProductsOf(m.document()).posts.empty());
  ASSERT_TRUE(m.undo());
  EXPECT_EQ(m.document().settings().floorPostProducts,"{}");
}

TEST_F(FoundationMat, PreviewIsReadOnlyAndRevisionIsRequiredToApply) {
  ring(); const auto before=serializeDocument(m.document());
  auto request=json{{"command","generate_foundation"},{"args",{{"inputs",inputs()}}}};
  auto response=json::parse(api.execute(request.dump())); ASSERT_TRUE(response["ok"]) << response.dump();
  EXPECT_TRUE(response["result"]["preview"]); EXPECT_EQ(serializeDocument(m.document()),before);
  request["args"]["preview"]=false; EXPECT_FALSE(json::parse(api.execute(request.dump()))["ok"]);
  request["args"]["expected_revision"]=m.history().revision(); EXPECT_TRUE(json::parse(api.execute(request.dump()))["ok"]);
}

TEST_F(FoundationMat, GeneratedTwoStoreyFrameRotatedGivesOneSlabUnderItsOutline) {
  auto frame=m.generateFrame(R"({"inputs":{"x_bays":2,"y_bays":2}})"); ASSERT_TRUE(frame) << frame.error();
  const std::string id=json::parse(*frame)["frame"];
  gp_Trsf rotation; rotation.SetRotation(gp_Ax1(gp::Origin(),gp::DZ()),.4);
  ASSERT_TRUE(m.transform({id},rotation,"Rotate Frame"));
  const auto r=generate({{"inputs",{{"type","mat"},{"frame",id}}}});
  const auto c=check(r["foundation"]);
  EXPECT_EQ(c["status"],"current");
  EXPECT_EQ(c["quantities"]["foundation_slab"]["solids"],1);
  EXPECT_EQ(c["quantities"]["foundation_stem"]["solids"],1);
  EXPECT_GT(c["quantities"]["foundation_slab"]["volume_m3"].get<double>(),0);
}

TEST_F(FoundationMat, GroundBeamsUnderInteriorStemsAreClippedAndDoNotOverlapTheEdge) {
  ring(); sill({0,1000,540},{3000,1000,540});
  // Off by default.
  auto r=generate();
  EXPECT_FALSE(r["quantities"].contains("foundation_ground_beam"));
  EXPECT_EQ(r["inputs"]["inner_depth"],0);
  // 300×200 under the inner run, clipped to the slab (x −75…3075), minus the 300×150 edge footing at both ends.
  r=generate({{"replace",r["foundation"]},{"inputs",{{"inner_depth",200}}}});
  EXPECT_NEAR(r["quantities"]["foundation_ground_beam"]["volume_m3"].get<double>(),3.15*.3*.2-2*.225*.3*.15,1e-8);
  const auto beam=bounds(r["quantities"]["foundation_ground_beam"]["id"]);
  EXPECT_NEAR(beam.CornerMin().Z(),-350,1e-6); EXPECT_NEAR(beam.CornerMax().Z(),-150,1e-6);
  EXPECT_NEAR(beam.CornerMin().X(),-75,1e-6); EXPECT_NEAR(beam.CornerMax().X(),3075,1e-6);
  const auto c=check(r["foundation"]); EXPECT_EQ(c["status"],"current");
  EXPECT_EQ(c["quantities"]["foundation_ground_beam"]["solids"],1);
  // Without the edge footing nothing is taken out.
  r=generate({{"replace",r["foundation"]},{"inputs",{{"edge_depth",0}}}});
  EXPECT_NEAR(r["quantities"]["foundation_ground_beam"]["volume_m3"].get<double>(),3.15*.3*.2,1e-8);
  refused({{"replace",r["foundation"]},{"inputs",{{"inner_width",100}}}});
}

TEST_F(FoundationMat, RingWithoutInteriorStemsHasNoGroundBeam) {
  ring();
  const auto r=generate({{"inputs",inputs({{"inner_depth",200}})}});
  EXPECT_FALSE(r["quantities"].contains("foundation_ground_beam"));
}

// docs/308: the 基礎・地盤説明書 sets the survey's results and the mat's figures beside 告示1347号.
TEST_F(FoundationMat, FoundationGroundStatementComparesWithTheNotice) {
  ring();
  generate();
  const auto resultOf = [&](const std::string& item) {
    for (const auto& r : foundationGroundStudy(m.document()).rows)
      if (r.item == item && r.part != "地盤") return r.result;
    return std::string("(none)");
  };
  // Nothing given: the ground rows ask for input; the kind cannot be compared yet.
  EXPECT_EQ(resultOf("種類"), "未入力");
  EXPECT_EQ(resultOf("立上りの厚さ"), "規定内");   // 150 >= 120
  EXPECT_EQ(resultOf("底盤の厚さ"), "規定内");     // 150 >= 120
  EXPECT_EQ(resultOf("根入れの深さ"), "未入力");   // no GL
  EXPECT_EQ(resultOf("配筋"), "未入力");  // docs/lanes/rebarloft.md: rebar is an input now (generate_foundation inputs.rebar)
  ASSERT_TRUE(m.setLevels({{"gl", "GL", 0.0}, {"1fl", "1FL", 540.0}}));
  FoundationGround g;
  g.surveyMethod = "スクリューウエイト貫入試験";
  g.allowableKNm2 = 25;
  g.frostDepthMm = 350;
  EXPECT_FALSE(m.setFoundationGround(g));  // the survey report is required
  g.source = "架空の地盤調査報告書";
  ASSERT_TRUE(m.setFoundationGround(g));
  EXPECT_EQ(resultOf("種類"), "規定内");                    // べた基礎 at 20 or more
  EXPECT_EQ(resultOf("立上りの地上部分の高さ"), "規定内");  // 400 >= 300
  EXPECT_EQ(resultOf("根入れの深さ"), "規定内");            // 300 >= 120
  EXPECT_EQ(resultOf("凍結深度との比較"), "規定外");        // 300 < 350
  g.allowableKNm2 = 15;
  ASSERT_TRUE(m.setFoundationGround(g));
  EXPECT_EQ(resultOf("種類"), "規定外");  // under 20: piles
  // On one sheet of A3 or smaller.
  const auto sheet = draw::tableSheet(foundationGroundTable(foundationGroundStudy(m.document())), draw::SheetSpec{});
  ASSERT_TRUE(sheet) << sheet.error();
  EXPECT_TRUE(sheet->paper == "A4" || sheet->paper == "A3") << sheet->paper;
  EXPECT_TRUE(sheet->notes.empty());
  // Through MCP, and saved with the model.
  const auto table = json::parse(api.execute(R"({"command":"foundation_ground_table"})"));
  ASSERT_TRUE(table.value("ok", false)) << table.dump();
  EXPECT_TRUE(table["result"]["has_foundation"].get<bool>());
  Modeler loaded;
  const std::string path = ::testing::TempDir() + "foundation-ground.sbr";
  ASSERT_TRUE(m.save(path));
  ASSERT_TRUE(loaded.load(path));
  EXPECT_EQ(foundationGroundOf(loaded.document()).allowableKNm2, 15.0);
  ASSERT_TRUE(m.undo());
  EXPECT_EQ(foundationGroundOf(m.document()).allowableKNm2, 25.0);
}

// docs/309: the mat's section detail at 1:20, from the plan's figures, with GL and the depth under it.
TEST_F(FoundationMat, SectionDetailIsDrawnFromThePlan) {
  EXPECT_FALSE(foundationDetailView(m.document()));
  ring();
  generate();
  ASSERT_TRUE(m.setLevels({{"gl", "GL", 0.0}, {"1fl", "1FL", 540.0}}));
  const auto view = foundationDetailView(m.document());
  ASSERT_TRUE(view);
  EXPECT_EQ(view->spec.title, "構造詳細図（べた基礎の断面）");
  std::set<std::string> dims;
  for (const auto& d : view->dimensions) dims.insert(d.text);
  for (const char* want : {"150", "400", "300"}) EXPECT_TRUE(dims.count(want)) << want;  // stem, rise, edge / depth
  bool ground = false, sill = false;
  for (const auto& item : view->items) {
    ground |= item.pen == draw::Pen::Ground;
    sill |= item.kind == draw::Item::Kind::Text && item.text == "土台 120×120";
  }
  EXPECT_TRUE(ground);
  EXPECT_TRUE(sill);
  // In the drawing set, after the statement, laid out at 1:10 (lane rebardraw1).
  const auto set = drawingSet(m.document(), {});
  ASSERT_TRUE(set) << set.error();
  bool found = false;
  for (std::size_t i = 0; i < set->names.size(); ++i)
    if (set->names[i] == "構造詳細図（べた基礎の断面）") {
      found = true;
      EXPECT_DOUBLE_EQ(set->sheets[i].scale, 10.0);
    }
  EXPECT_TRUE(found);
  // The intake check (docs/286) finds both the detail and the statement in the set.
  // docs/391: the rows are the site's region's intake forms (横浜市 from the 地名地番).
  ASSERT_TRUE(m.setProjectOutline({{"address", "横浜市架空区1-2-3"}}));
  const auto intake = intakeReview(m.document(), &*set, "", false);
  ASSERT_FALSE(intake.rows.empty());
  int checkedKinds = 0;
  for (const auto& row : intake.rows)
    if (row.kind == "構造詳細図" || row.kind == "基礎・地盤説明書") {
      EXPECT_EQ(row.state, "図面あり") << row.kind;
      ++checkedKinds;
    }
  EXPECT_GE(checkedKinds, 3);  // 構造詳細図 on 様式1-2 and 様式2, 基礎・地盤説明書 on 様式2
  // SBR_FOUNDATION_SBR: where to save this model, to look at its drawing set (reviewDrawingSetOfAModel).
  if (const char* out = std::getenv("SBR_FOUNDATION_SBR")) {
    FoundationGround g;
    g.surveyMethod = "スクリューウエイト貫入試験";
    g.allowableKNm2 = 30;
    g.source = "架空の地盤調査報告書";
    ASSERT_TRUE(m.setFoundationGround(g));
    EXPECT_TRUE(m.save(out));
  }
}

// docs/lanes/smallfix3.md: a strip foundation with its 防湿コンクリート (土間): it fills the stems' outline from the
// footing top by its thickness, the stems taken out; a floor post standing on it is supported; 0 or absent = none.
// Ring sills bottom 420, packing 20 → top 400, stem 600 → footing top −200.
TEST_F(FoundationMat, StripDampProofSlabFillsInsideTheStemsAndCarriesAFloorPost) {
  ring();
  const json strip={{"sources",ids},{"damp_proof_thickness",60}};
  const auto r=generate({{"inputs",strip}});
  ASSERT_TRUE(r["quantities"].contains("foundation_damp_proof")) << r.dump();
  EXPECT_NEAR(r["quantities"]["foundation_damp_proof"]["volume_m3"].get<double>(),2.85*1.85*.06,1e-8);
  const auto damp=bounds(r["quantities"]["foundation_damp_proof"]["id"]);
  EXPECT_NEAR(damp.CornerMin().Z(),-200,1e-6); EXPECT_NEAR(damp.CornerMax().Z(),-140,1e-6);
  EXPECT_NEAR(damp.CornerMin().X(),75,1e-6); EXPECT_NEAR(damp.CornerMax().Y(),1925,1e-6);
  bool told=false; for(const auto& w:r["warnings"]) told=told || w.get<std::string>().find("防湿コンクリート")!=std::string::npos;
  EXPECT_TRUE(told);
  const auto c=check(r["foundation"]); EXPECT_EQ(c["status"],"current");
  EXPECT_EQ(c["quantities"]["foundation_damp_proof"]["solids"],1);
  Modeler::MemberSpec s; s.start={1500,1000,-140}; s.end={1500,1000,400}; s.section.width=s.section.depth=90;
  s.role="floor_post"; s.materialClass="timber";
  auto post=m.createMember(s); ASSERT_TRUE(post);
  auto supports=construction::foundationSupports(m.document(),json{{"ids",{*post}}}.dump()); ASSERT_TRUE(supports) << supports.error();
  EXPECT_EQ(json::parse(*supports)["rows"][0]["status"],"detected") << *supports;
  // Taken out again (merge-patch null) on replace: no 土間, the same plan.
  const auto again=generate({{"replace",r["foundation"]},{"inputs",{{"damp_proof_thickness",nullptr}}}});
  EXPECT_EQ(again["foundation"],r["foundation"]);
  EXPECT_FALSE(again["quantities"].contains("foundation_damp_proof"));
  // Not a mat option, and not as thick as the stem.
  EXPECT_NE(refused({{"inputs",inputs({{"damp_proof_thickness",60}})}}).find("damp_proof_thickness"),std::string::npos);
  EXPECT_NE(refused({{"replace",r["foundation"]},{"inputs",{{"damp_proof_thickness",600}}}}).find("防湿コンクリート"),std::string::npos);
}

// Lane drawreview5: the 防湿コンクリート by its name and thickness: a row of the 基礎・地盤説明書, on the foundation's section and on
// a section through the house; none of them without it.
TEST_F(FoundationMat, StripDampProofSlabIsNamedOnTheSheets) {
  ring();
  const auto told=[&] {
    std::set<std::string> where;
    for(const auto& r:foundationGroundStudy(m.document()).rows)
      if(r.item=="防湿コンクリート（土間）の厚さ" && r.value.rfind("60 mm",0)==0) where.insert("table");
    const auto detail=foundationDetailView(m.document()); EXPECT_TRUE(detail);
    if(detail) for(const auto& k:detail->items) if(k.text.rfind("防湿コンクリート（土間） 60",0)==0) where.insert("detail");  // a leader's name (lane rebardraw1)
    draw::View cut; cut.spec.kind=draw::ViewKind::Section;
    cut.spec.frame=gp_Ax3(gp_Pnt(1500,1000,0),gp_Dir(0,-1,0),gp::DX());
    for(const auto& k:sectionDetailMarks(m.document(),cut))
      if(k.text=="防湿コンクリート（土間） 60") {
        where.insert("section"); EXPECT_NEAR(k.at.Y(),-170,1); EXPECT_GT(k.at.X(),-1425); EXPECT_LT(k.at.X(),1425);
      }
    return where;
  };
  const auto r=generate({{"inputs",{{"sources",ids},{"damp_proof_thickness",60}}}});
  EXPECT_EQ(told(),(std::set<std::string>{"table","detail","section"}));
  generate({{"replace",r["foundation"]},{"inputs",{{"damp_proof_thickness",nullptr}}}});
  EXPECT_TRUE(told().empty());
}
