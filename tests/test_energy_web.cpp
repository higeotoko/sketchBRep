// docs/lanes/energy4.md (lane energy4): A3-2 段3, the envelope's values for the national web program — the XML (外皮の XML
// 仕様書 Ver.3.11.0) from the input table, what is missing before it can go, the API's answer read (made-up answers: the
// network is never used here), the result kept in the project outline with its time and version, stage 9's row
// (none on 仕様基準), and the AI's energy_web_info / export_envelope_xml.
#include <gtest/gtest.h>

#include <fstream>
#include <sstream>
#include <string>

#include <nlohmann/json.hpp>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/EnergyWeb.h"
#include "sbr/doc/EnvelopeInputs.h"
#include "sbr/doc/EnvelopePerformance.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"

using json = nlohmann::json;
using sbr::api::CommandApi;
using namespace sbr::doc;

namespace {

EnvelopePart general(const std::string& part, const std::string& name, double area, const std::string& direction,
                     const std::string& adjacent, const std::string& method, double thickness, double conductivity) {
  EnvelopePart p;
  p.part = part;
  p.id = name;
  p.name = name;
  p.level = "1FL";
  p.areaM2 = area;
  p.direction = direction;
  p.adjacent = adjacent;
  p.method = method;
  p.material = "断熱材";
  p.thickness = thickness;
  p.conductivity = conductivity;
  p.placement = "fill";
  p.ventilated = part == "wall";
  return p;
}

// The box of docs/lanes/energy2b.md (6 地域): walls with a ventilated layer, two south windows, a 剛床 floor, a ceiling,
// an earth floor (the room is called 玄関: the name must not go out).
EnvelopeInputs box() {
  EnvelopeInputs in;
  in.northGiven = true;
  in.region = "6";
  in.parts = {general("wall", "北の壁", 24.00, "N", "outside", "pillar", 105, 0.038),
              general("wall", "南の壁", 20.16, "S", "outside", "pillar", 105, 0.038),
              general("floor", "LDKの床", 44.00, "bottom", "close", "rigid", 65, 0.028),
              general("ceiling", "天井", 48.00, "top", "open", "beam", 155, 0.038)};
  for (const char* name : {"S1", "S2"}) {
    EnvelopePart w;
    w.part = "window";
    w.id = "南の壁";
    w.openingId = w.name = name;
    w.level = "1FL";
    w.areaM2 = 1.92;
    w.direction = "S";
    w.adjacent = "outside";
    w.uValue = 2.33;
    w.solarGain = 0.40;
    w.shade = "none";
    in.parts.push_back(w);
  }
  EnvelopePart earth;
  earth.part = "earth_floor";
  earth.id = earth.name = "玄関";
  earth.level = "1FL";
  earth.areaM2 = 4.00;
  earth.perimeterM = 4.0;
  earth.heightOverGround = 400.0;
  earth.earthTopGiven = true;
  earth.direction = "bottom";
  earth.adjacent = "outside";
  in.parts.push_back(earth);
  return in;
}

bool has(const std::string& s, const std::string& w) { return s.find(w) != std::string::npos; }

std::string elementNamed(const std::string& xml, const std::string& name) {
  const std::size_t at = xml.find("Name=\"" + name + "\"");
  if (at == std::string::npos) return {};
  const std::size_t start = xml.rfind('<', at);
  const std::size_t end = xml.find("\n  <", at);  // the next element (or closing tag) at the top level
  return xml.substr(start, (end == std::string::npos ? xml.size() : end) - start);
}

}  // namespace

// The box as XML: the elements and attributes the specification asks for, in its units and decimals.
TEST(EnergyWeb, TheBoxAsTheProgramsXml) {
  EnvelopeInputs in = box();
  EnvelopeXml xml = envelopeXmlOf(envelopePerformanceOf(in, 6));
  // windows without 枠の種類 (SashSpec is required): not written, said in words
  EXPECT_FALSE(xml.complete());
  ASSERT_EQ(xml.rows.size(), in.parts.size());
  EXPECT_TRUE(has(xml.missing.front(), "枠の種類")) << xml.missing.front();
  EXPECT_FALSE(has(xml.body, "<Window"));
  for (EnvelopePart& p : in.parts)
    if (p.part == "window") p.frame = "wood_resin";
  xml = envelopeXmlOf(envelopePerformanceOf(in, 6));
  ASSERT_TRUE(xml.complete()) << (xml.missing.empty() ? "" : xml.missing.front());
  EXPECT_EQ(xml.written(), 7);
  EXPECT_EQ(xml.body.rfind("<Envelope Version=\"3\" Region=\"6\">", 0), 0u) << xml.body;
  EXPECT_EQ(xml.file.rfind("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<Envelope", 0), 0u);
  // no room names, no project: the row number, the part, the level and the direction
  EXPECT_FALSE(has(xml.body, "玄関"));
  EXPECT_FALSE(has(xml.body, "LDK"));
  EXPECT_EQ(xml.rows[0].name, "01 外壁 1FL・北");
  // the wall: 面積比率法 (Simple), 軸組・柱・間柱間, a ventilated layer (Outside No), γ 1, m to 4 decimals, λ 3
  const std::string wall = elementNamed(xml.body, "01 外壁 1FL・北");
  for (const char* a : {"Adjacent=\"Outside\"", "Direction=\"N\"", "Area=\"24.00\"", "GammaH=\"1.000\"", "GammaC=\"1.000\"",
                        "Method=\"Simple\"", "Type=\"ExternalWall\"", "Outside=\"No\"", "ConstructionMethod=\"FrameWall\"",
                        "InsulationPlace=\"PillarInterval\"", "<GeneralPart><SolidLayer Thickness=\"0.1050\" LambdaValue=\"0.038\"",
                        "<HeatBridge><SolidLayer Thickness=\"0.1050\" Material=\"Wood\"/>"})
    EXPECT_TRUE(has(wall, a)) << a << "\n" << wall;
  // the floor over the 床裏: Close, no Direction, 剛床 without InsulationPlace; the ceiling: no ConstructionMethod
  const std::string floor = elementNamed(xml.body, "03 床 1FL・下面");
  for (const char* a : {"Adjacent=\"Close\"", "Type=\"Floor\"", "Outside=\"No\"", "ConstructionMethod=\"FrameRigidFloor\"",
                        "Thickness=\"0.0650\" LambdaValue=\"0.028\""})
    EXPECT_TRUE(has(floor, a)) << a << "\n" << floor;
  EXPECT_FALSE(has(floor, "Direction="));
  EXPECT_FALSE(has(floor, "InsulationPlace="));
  EXPECT_FALSE(has(floor, "GammaH="));
  const std::string ceiling = elementNamed(xml.body, "04 天井 1FL・上面");
  EXPECT_TRUE(has(ceiling, "Adjacent=\"Open\"")) << ceiling;
  EXPECT_TRUE(has(ceiling, "InsulationPlace=\"RoofBeamInterval\""));
  EXPECT_FALSE(has(ceiling, "ConstructionMethod="));
  // the window: WindowPart with the sash, U to 3 decimals, the sash's η both seasons (FrameRef No), no overhang
  const std::string window = elementNamed(xml.body, "05 窓 1FL・南");
  for (const char* a : {"<Window Name=\"05 窓 1FL・南\" Adjacent=\"Outside\" Direction=\"S\">", "IsSetWindow=\"No\"", "Area=\"1.92\"",
                        "SashSpec=\"WoodenOrResin\"", "UValue=\"2.330\"", "SolarHeatGainCoefficientHeating=\"0.400\"",
                        "SolarHeatGainCoefficientCooling=\"0.400\"", "FrameRef=\"No\"", "FcMethod=\"Simple\"", "HasShade=\"No\""})
    EXPECT_TRUE(has(window, a)) << a << "\n" << window;
  // the earth floor: Foundation, the perimeter and Ψ of 表13 (400 mm over the ground: 0.99) to 2 decimals
  const std::string earth = elementNamed(xml.body, "07 土間床等 1FL・下面");
  for (const char* a : {"<Foundation", "Adjacent=\"Outside\"", "Area=\"4.00\"", "OuterLength=\"4.00\"", "PsiF=\"0.99\""})
    EXPECT_TRUE(has(earth, a)) << a << "\n" << earth;
  // the hash follows the values
  const std::string hash = xml.hash;
  EXPECT_EQ(hash.size(), 16u);
  EXPECT_EQ(envelopeXmlOf(envelopePerformanceOf(in, 6)).hash, hash);
  in.parts[0].thickness = 120;
  EXPECT_NE(envelopeXmlOf(envelopePerformanceOf(in, 6)).hash, hash);
}

// What the XML decides and what stops it, in words: the region, R without λ, 外張断熱 (U given directly), an overhang,
// a sash η against a glass η, attachments, a door.
TEST(EnergyWeb, WhatIsMissingAndWhatTheXmlDecides) {
  EnvelopeInputs in = box();
  for (EnvelopePart& p : in.parts)
    if (p.part == "window") p.frame = "composite";
  // no region: nothing can go
  EnvelopeXml xml = envelopeXmlOf(envelopePerformanceOf(in, 0));
  EXPECT_FALSE(xml.complete());
  EXPECT_TRUE(has(xml.missing.front(), "地域の区分")) << xml.missing.front();
  EXPECT_FALSE(has(xml.body, "Region="));
  // R and the thickness: λ = d / R, with where it came from
  in.parts[0].conductivity = 0;
  in.parts[0].resistance = 2.5;
  xml = envelopeXmlOf(envelopePerformanceOf(in, 6));
  EXPECT_TRUE(has(elementNamed(xml.body, "01 外壁 1FL・北"), "LambdaValue=\"0.042\"")) << xml.body;
  EXPECT_TRUE(has(elementNamed(xml.body, "01 外壁 1FL・北"), "R 2.50 と厚さから"));
  // 外張断熱: the reference calculation's U goes directly, and the preview and notes say so
  in.parts[1].method = "outside";
  in.parts[1].placement = "outside";
  xml = envelopeXmlOf(envelopePerformanceOf(in, 6));
  ASSERT_TRUE(xml.complete());
  const std::string south = elementNamed(xml.body, "02 外壁 1FL・南");
  EXPECT_TRUE(has(south, "Method=\"Direct\"")) << south;
  EXPECT_TRUE(has(south, "UValueInfo=\"SketchBRep 参考計算：外張断熱"));
  EXPECT_TRUE(xml.rows[1].direct);
  bool noted = false;
  for (const auto& n : xml.notes) noted = noted || has(n, "U を直接");
  EXPECT_TRUE(noted);
  // a window under an eave (y1 y2 z in whole mm), a glass η (FrameRef Yes), 和障子 (U's attachment)
  in.parts[4].z = 504.4;
  in.parts[4].y1 = 459.6;
  in.parts[4].y2 = 1100;
  in.parts[5].solarGain = -1;
  in.parts[5].glassSolarGain = 0.49;
  in.parts[5].shading = "shoji";
  xml = envelopeXmlOf(envelopePerformanceOf(in, 6));
  const std::string w1 = elementNamed(xml.body, "05 窓 1FL・南"), w2 = elementNamed(xml.body, "06 窓 1FL・南");
  for (const char* a : {"FcMethod=\"Simple\"", "HasShade=\"Yes\"", "WindowTopToEaveHeight=\"460\"", "WindowHeight=\"1100\"",
                        "EaveDepth=\"504\"", "SashSpec=\"Mix\""})
    EXPECT_TRUE(has(w1, a)) << a << "\n" << w1;
  for (const char* a : {"FrameRef=\"Yes\"", "SolarHeatGainCoefficientCooling=\"0.490\"", "AttachmentForUValue=\"Shoji\""})
    EXPECT_TRUE(has(w2, a)) << a << "\n" << w2;
  // a window with nothing for its η, facing out: missing
  in.parts[5].glassSolarGain = -1;
  xml = envelopeXmlOf(envelopePerformanceOf(in, 6));
  EXPECT_FALSE(xml.complete());
  EXPECT_FALSE(xml.rows[5].written());
  // a door: DoorPart with U, HasShade No
  EnvelopePart door;
  door.part = "door";
  door.id = "北の壁";
  door.name = "D1";
  door.level = "1FL";
  door.areaM2 = 1.89;
  door.direction = "N";
  door.adjacent = "outside";
  door.uValue = 2.33;
  in.parts.push_back(door);
  in.parts[5].glassSolarGain = 0.49;
  xml = envelopeXmlOf(envelopePerformanceOf(in, 6));
  ASSERT_TRUE(xml.complete()) << xml.missing.front();
  const std::string d = elementNamed(xml.body, "08 ドア 1FL・北");
  for (const char* a : {"<Door Name=\"08 ドア 1FL・北\" Adjacent=\"Outside\" Direction=\"N\">", "<DoorPart Area=\"1.89\"",
                        "UValue=\"2.330\"", "HasShade=\"No\"", "Attachment=\"No\""})
    EXPECT_TRUE(has(d, a)) << a << "\n" << d;
  // a door without U
  in.parts.back().uValue = -1;
  xml = envelopeXmlOf(envelopePerformanceOf(in, 6));
  EXPECT_FALSE(xml.rows.back().written());
  EXPECT_TRUE(has(xml.rows.back().missing.front(), "熱貫流率 U"));
}

// The API's answers (made up in the shape of API 仕様書 Ver.3.11.0 §4.11; nothing is sent): the values, the parts,
// and the errors in people's words with the way to the XML file.
TEST(EnergyWeb, TheAnswerRead) {
  const std::string ok =
      "<?xml version=\"1.0\"?>\n<CalcResult xmlns:xsi=\"http://www.w3.org/2001/XMLSchema-instance\" BuildingName=\"\" "
      "Region=\"R6\" UA=\"0.52\" UAStandard=\"0.87\" EaterAC=\"1.4\" EaterACStandard=\"2.8\" EaterAH=\"2.1\" q=\"81.2\" "
      "TotalArea=\"171.84\">\n <Components>\n  <ComponentResult xsi:type=\"WallSimple1Result\" Name=\"01 外壁 1FL・北\" "
      "U=\"0.5171197607508098\" Area=\"24\"/>\n  <ComponentResult xsi:type=\"FoundationResult\" Name=\"07 土間床等 &amp; 1FL\" "
      "Psi=\"0.99\"/>\n </Components>\n</CalcResult>";
  EnvelopeWebResult r = parseEnvelopeWebResult(200, ok, "");
  ASSERT_TRUE(r.ok) << r.error;
  EXPECT_DOUBLE_EQ(*r.ua, 0.52);
  EXPECT_DOUBLE_EQ(*r.uaStandard, 0.87);
  EXPECT_DOUBLE_EQ(*r.etaAC, 1.4);
  EXPECT_DOUBLE_EQ(*r.etaACStandard, 2.8);
  EXPECT_DOUBLE_EQ(*r.etaAH, 2.1);
  EXPECT_DOUBLE_EQ(*r.totalArea, 171.84);
  ASSERT_EQ(r.parts.size(), 2u);
  EXPECT_EQ(r.parts[0].name, "01 外壁 1FL・北");
  EXPECT_NEAR(*r.parts[0].u, 0.51712, 1e-5);
  EXPECT_EQ(r.parts[1].name, "07 土間床等 & 1FL");
  EXPECT_DOUBLE_EQ(*r.parts[1].psi, 0.99);
  // 400 with the program's messages
  r = parseEnvelopeWebResult(400, "<response><error><Message>「面積」の値は小さすぎます。</Message></error>"
                                  "<error><Message>Region がありません</Message></error></response>", "");
  EXPECT_FALSE(r.ok);
  EXPECT_TRUE(has(r.error, "HTTP 400")) << r.error;
  EXPECT_TRUE(has(r.error, "「面積」の値は小さすぎます。\nRegion がありません"));
  EXPECT_TRUE(has(r.error, "XML を書き出す"));
  // 503 with a page
  r = parseEnvelopeWebResult(503, "<html><body><h1>Service Unavailable</h1></body></html>", "");
  EXPECT_TRUE(has(r.error, "Service Unavailable")) << r.error;
  EXPECT_TRUE(has(r.error, "相手の側の都合"));
  // nothing came back
  r = parseEnvelopeWebResult(0, "", "Host not found");
  EXPECT_TRUE(has(r.error, "届きませんでした（Host not found）")) << r.error;
  EXPECT_TRUE(has(r.error, "インターネット"));
  EXPECT_TRUE(has(r.error, "XML を書き出す"));
  // 200 but not a result
  r = parseEnvelopeWebResult(200, "<CalcResultX/>", "");
  EXPECT_FALSE(r.ok);
  EXPECT_TRUE(has(r.error, "CalcResult")) << r.error;
  r = parseEnvelopeWebResult(200, "<CalcResult Region=\"R6\"/>", "");
  EXPECT_FALSE(r.ok);
  EXPECT_TRUE(has(r.error, "UA がありません")) << r.error;
}

namespace {
struct EnergyWebModel : testing::Test {
  Modeler modeler;
  CommandApi api{modeler};
  std::string south, slab, entrance, ldk;
  json walls;
  json call(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    json r = call(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump();
    return r.value("result", json());
  }
  void SetUp() override {
    ASSERT_TRUE(modeler.setLevels({{"", "GL", -500}, {"", "1FL", 0}, {"", "2FL", 3000}}));
    walls = ok("create_wall", {{"points", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}, {0, 0}}}, {"thickness", 200}, {"height", 3000}})["ids"];
    south = walls[0];
    ok("create_wall", {{"points", {{2000, 0}, {2000, 6000}}}, {"thickness", 100}, {"height", 3000}});
    ok("place_openings", {{"host", south}, {"face_normal", {0, -1, 0}}, {"count", 2}, {"width", 1600}, {"height", 1200}, {"sill", 900}});
    ok("set_opening_fittings", {{"host", south}, {"fitting", {{"type", "sliding_double"}}}});
    slab = ok("create_slab", {{"outline", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}}}, {"top", 0}, {"thickness", 200}})["id"];
    entrance = ok("create_room", {{"at", {1000, 3000}}, {"name", "玄関"}})["id"];
    ldk = ok("create_room", {{"at", {5000, 3000}}, {"name", "LDK"}})["id"];
    const std::string outline = ok("create_polygon", {{"points", {{-2000, -2000, 0}, {14000, -2000, 0}, {14000, 10000, 0}, {-2000, 10000, 0}}}})["id"];
    ok("set_site_boundary", {{"outline", outline}, {"source", "架空の測量図"}});
    ok("set_energy_route", {{"route", "performance"}, {"region", 6}, {"source", "架空の案内"}});
    ok("set_site_north", {{"angle", 0}, {"source", "架空の測量図"}});
    ok("set_insulation", {{"ids", walls}, {"material", "高性能グラスウール 16K"}, {"thickness_mm", 105}, {"conductivity", 0.038},
                          {"placement", "fill"}, {"source", "架空のカタログ"}});
    ok("set_insulation", {{"ids", {slab}}, {"material", "押出法ポリスチレンフォーム 3種"}, {"thickness_mm", 65},
                          {"conductivity", 0.028}, {"placement", "fill"}, {"source", "架空のカタログ"}});
    ok("set_envelope_inputs", {{"items", {{{"id", slab}, {"method", "rigid"}}}}});
    ok("set_opening_performance", {{"host", south}, {"u_value", 2.33}, {"solar_gain", 0.40}, {"source", "架空のカタログ"}});
    ok("set_room_finish", {{"id", entrance}, {"floor_offset", -180}});
    // lane lawsafe1 E4: UA of a house with no roof is not evaluated
    const std::string roof = ok("create_roof", {{"outline", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}}}, {"kind", "gable"}, {"height", 3000}, {"pitch", 4}, {"eave", 600}})["id"];
    ok("set_insulation", {{"ids", {roof}}, {"material", "フェノールフォーム"}, {"thickness_mm", 90}, {"conductivity", 0.020},
                       {"placement", "fill"}, {"source", "架空のカタログ"}});
  }
  std::map<std::string, json> stage9() {
    std::map<std::string, json> out;
    for (const json& r : ok("permit_checks", {{"stage", 9}}).value("rows", json::array())) out[r["item"]] = r;
    return out;
  }
  EnvelopeWebResult answer(double ua, double etaAC) {
    EnvelopeWebResult r;
    r.ok = true;
    r.httpStatus = 200;
    r.ua = ua;
    r.uaStandard = 0.87;
    r.etaAC = etaAC;
    r.etaACStandard = 2.8;
    r.etaAH = 2.0;
    r.totalArea = 150.0;
    return r;
  }
};
}  // namespace

// From the model: what is missing (the windows' 枠), then everything goes; the AI's read; the file; the result kept in
// the project outline (one undo step) and on stage 9, getting old when the model changes; 仕様基準 shows nothing.
TEST_F(EnergyWebModel, FromTheModelToTheRecordAndStageNine) {
  json info = ok("energy_web_info");
  EXPECT_FALSE(info["can_send"].get<bool>());
  EXPECT_EQ(info["url"], "https://api.lowenergy.mlit.go.jp/envelope/1/v3110/eval");
  EXPECT_EQ(info["version"], "3.11.0");
  EXPECT_TRUE(has(info["credit"].get<std::string>(), "判定プログラムAPI機能を使用しています"));
  bool frame = false;
  for (const json& m : info["missing"]) frame = frame || has(m.get<std::string>(), "枠の種類");
  EXPECT_TRUE(frame) << info["missing"].dump(1);
  EXPECT_EQ(stage9()["国の Web プログラム（外皮）"]["state"], "未送信");
  EXPECT_TRUE(has(stage9()["国の Web プログラム（外皮）"]["details"].get<std::string>(), "まだ送れません"));
  ok("set_envelope_inputs", {{"items", {{{"id", south}, {"index", 1}, {"frame", "wood_resin"}}, {{"id", south}, {"index", 2}, {"frame", "wood_resin"}}}}});
  info = ok("energy_web_info");
  ASSERT_TRUE(info["can_send"].get<bool>()) << info["missing"].dump(1);
  EXPECT_FALSE(has(info["xml"].get<std::string>(), "玄関"));
  EXPECT_FALSE(has(info["xml"].get<std::string>(), "LDK"));
  EXPECT_TRUE(info["last_result"].is_null());
  EXPECT_FALSE(ok("energy_web_info", {{"xml", false}}).contains("xml"));
  // every written row is one element of its kind
  int wallCount = 0, windows = 0, foundations = 0;
  for (const json& r : info["rows"]) {
    EXPECT_TRUE(r["written"].get<bool>()) << r.dump();
    const std::string e = r["element"];
    wallCount += e == "Wall";
    windows += e == "Window";
    foundations += e == "Foundation";
  }
  const std::string body = info["xml"];
  const auto count = [&](const std::string& tag) {
    int n = 0;
    for (std::size_t at = body.find(tag); at != std::string::npos; at = body.find(tag, at + 1)) ++n;
    return n;
  };
  EXPECT_EQ(count("<Wall "), wallCount);
  EXPECT_EQ(count("<Window "), windows);
  EXPECT_EQ(count("<Foundation "), foundations);
  EXPECT_EQ(windows, 2);
  EXPECT_GE(foundations, 1);
  // the file (nothing sent): the same XML with the declaration
  const std::string path = ::testing::TempDir() + "/envelope_energy4.xml";
  const json written = ok("export_envelope_xml", {{"replace", true}, {"path", path}});
  EXPECT_TRUE(written["complete"].get<bool>());
  std::ifstream file(path, std::ios::binary);
  std::stringstream text;
  text << file.rdbuf();
  EXPECT_EQ(text.str(), "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n" + body);
  EXPECT_FALSE(call("export_envelope_xml", {{"replace", true}, {"path", ::testing::TempDir() + "/x.txt"}}).value("ok", true));
  // the program's parts matched to the reference calculation by their Name (the row)
  {
    EnvelopeWebResult web = answer(0.52, 1.4);
    web.parts = {{info["rows"][0]["name"].get<std::string>(), 0.5, std::nullopt}, {"知らない名前", 0.4, std::nullopt}};
    const auto parts = compareEnergyWebParts(modeler.document(), web);
    ASSERT_EQ(parts.size(), 2u);
    EXPECT_TRUE(parts[0].matched);
    EXPECT_EQ(parts[0].inputRow, info["rows"][0]["input_row"].get<std::size_t>());
    EXPECT_TRUE(parts[0].refU.has_value());
    EXPECT_FALSE(parts[1].matched);
  }
  // a result kept: the outline's line, stage 9 「結果あり」 with the reference calculation, the AI's last_result
  const EnvelopeXml xml = envelopeXml(modeler.document());
  ASSERT_TRUE(recordEnvelopeWebResult(modeler, xml, answer(0.52, 1.4), "2026-12-03T15:20:00", kEnvelopeEvalUrl));
  const auto outline = projectOutline(modeler.document());
  ASSERT_TRUE(outline.count("energy_web_result"));
  EXPECT_EQ(outline.at("energy_web_result"), "外皮 UA 0.52（基準 0.87）・ηAC 1.4（基準 2.8）・ηAH 2.0／Ver.3.11.0／2026-12-03 15:20");
  json row = stage9()["国の Web プログラム（外皮）"];
  EXPECT_EQ(row["state"], "結果あり");
  EXPECT_TRUE(has(row["details"].get<std::string>(), "参考計算（今）：UA 0."));
  info = ok("energy_web_info");
  EXPECT_TRUE(info["last_result"]["current"].get<bool>());
  EXPECT_DOUBLE_EQ(info["last_result"]["ua"].get<double>(), 0.52);
  EXPECT_EQ(info["last_result"]["sent_at"], "2026-12-03T15:20:00");
  EXPECT_TRUE(info["last_result"]["reference_when_sent"]["ua"].is_number());
  // 計画概要 (table 10) has the line; where the PDF is: set_project_outline
  ok("set_project_outline", {{"items", {{"energy_report", "C:/架空/外皮計算結果.pdf"}}}});
  bool line = false, report = false;
  for (const auto& r : scheduleTable(modeler.document(), 10).rows) {
    line = line || (r[0] == "省エネ計算の結果（外皮）" && has(r[1], "UA 0.52"));
    report = report || (r[0] == "省エネ計算書（PDF）の在りか" && r[1] == "C:/架空/外皮計算結果.pdf");
  }
  EXPECT_TRUE(line);
  EXPECT_TRUE(report);
  EXPECT_TRUE(has(stage9()["国の Web プログラム（外皮）"]["details"].get<std::string>(), "計算書の在りか：C:/架空/外皮計算結果.pdf"));
  // the outline dialog's save keeps the record (only the fields it is given change)
  ok("set_project_outline", {{"items", {{"client", "架空の建築主"}}}});
  EXPECT_TRUE(energyWebRecord(modeler.document()).has_value());
  // the model changes: 古い結果
  ok("set_insulation", {{"ids", walls}, {"material", "高性能グラスウール 16K"}, {"thickness_mm", 120}, {"conductivity", 0.038},
                        {"placement", "fill"}, {"source", "架空のカタログ"}});
  EXPECT_EQ(stage9()["国の Web プログラム（外皮）"]["state"], "古い結果");
  EXPECT_FALSE(ok("energy_web_info")["last_result"]["current"].get<bool>());
  // over the standard: 要確認
  ASSERT_TRUE(recordEnvelopeWebResult(modeler, envelopeXml(modeler.document()), answer(0.91, 1.4), "2026-12-03T15:30:00", kEnvelopeEvalUrl));
  EXPECT_EQ(stage9()["国の Web プログラム（外皮）"]["state"], "要確認");
  // one undo step: back to the first record
  ASSERT_TRUE(modeler.undo());
  EXPECT_DOUBLE_EQ(*energyWebRecord(modeler.document())->ua, 0.52);
  // an answer without UA is not kept
  EnvelopeWebResult bad;
  EXPECT_FALSE(recordEnvelopeWebResult(modeler, xml, bad, "2026-12-03T15:40:00", kEnvelopeEvalUrl));
  // 仕様基準: no row (the stages stay as they were)
  ok("set_energy_route", {{"route", "spec"}, {"region", 6}, {"source", "架空の案内"}});
  EXPECT_FALSE(stage9().count("国の Web プログラム（外皮）"));
}

// The AI's commands: energy_web_info reads, export_envelope_xml writes a file, send_envelope_xml (the app's) names its
// read-back.
TEST_F(EnergyWebModel, TheCommandsAsTheAiSeesThem) {
  CommandApi withApp{modeler};
  for (CommandApi::Extension e : CommandApi::appCommandSpecs()) withApp.addExtension(std::move(e));
  const json list = json::parse(withApp.schemaJson());
  std::map<std::string, json> by;
  for (const json& c : list) by[c["name"]] = c;
  ASSERT_TRUE(by.count("energy_web_info"));
  EXPECT_EQ(by["energy_web_info"]["effect"], "read");
  EXPECT_EQ(by["export_envelope_xml"]["effect"], "external_io");
  ASSERT_TRUE(by.count("send_envelope_xml"));
  EXPECT_EQ(by["send_envelope_xml"]["effect"], "model_write");
  EXPECT_EQ(by["send_envelope_xml"]["read_back"], "energy_web_info");
  EXPECT_TRUE(by["send_envelope_xml"]["input_schema"]["properties"].contains("confirm"));
}
