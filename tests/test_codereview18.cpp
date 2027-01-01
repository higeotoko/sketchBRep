// docs/lanes/codereview18.md: what came in after base516, looked at where two branches meet.
#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <BRepBndLib.hxx>
#include <Bnd_Box.hxx>
#include <nlohmann/json.hpp>
#include <sstream>
#include <string>
#include <vector>

#include "ExampleHouse.h"
#include "sbr/OpeningSymbols.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/PartialDetails.h"
#include "sbr/doc/SashSection.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SmokeWindowless.h"
#include "sbr/doc/WoodJoints.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
struct House {
  Modeler m;
  api::CommandApi api{m};
  std::vector<json> answers;
  std::string failed;  // every call that did not go through

  json run(const std::string& command, const json& args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, const json& args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 1500);
    return r.value("result", json::object());
  }
  // "$revision", or "$<call>.<path>": the answer of an earlier call.
  json filled(const json& v) {
    if (v.is_string() && v.get_ref<const std::string&>().rfind("$", 0) == 0) {
      const std::string s = v.get<std::string>().substr(1);
      if (s == "revision") return m.history().revision();
      std::stringstream in(s);
      std::string part;
      std::getline(in, part, '.');
      json at = answers.at(std::stoul(part));
      while (std::getline(in, part, '.')) at = at.is_array() ? json(at.at(std::stoul(part))) : json(at.at(part));
      return at;
    }
    if (!v.is_structured()) return v;
    json out = v;
    for (auto& x : out) x = filled(x);
    return out;
  }
  void make(const std::string& name) {
    std::ifstream in(std::string(SBR_SOURCE_DIR) + "/tools/examples/shapes3/house_" + name + "_calls.json", std::ios::binary);
    if (!in) {
      failed = "no calls";
      return;
    }
    const json calls = json::parse(in);
    for (const auto& c : calls) {
      const std::string which = "call " + std::to_string(answers.size()) + " " + c.at("tool").get<std::string>() + ": ";
      json r;
      try {
        r = run(c.at("tool"), filled(c.at("args")));
        if (!r.value("ok", false)) failed += which + r.value("error", std::string()).substr(0, 400) + "\n";
      } catch (const std::exception& e) {
        failed += which + "an earlier answer has no " + e.what() + "\n";
      }
      answers.push_back(r.value("result", json::object()));
    }
  }
};

// The outline's timbers on the grid lines, or their outer faces at the columns'.
void outer(House& h, const char* where) {
  const json preview = h.ok("align_outer_beams", {{"outer_beams", where}});
  h.ok("align_outer_beams", {{"outer_beams", where}, {"preview", false}, {"expected_revision", preview.value("revision", h.m.history().revision())}});
}
// The answers that go by the lines of the plan: every way down of an upper column, every beam under one.
std::string byTheLines(House& h) {
  std::string out;
  const json down = h.ok("check_foundation_supports"), beams = h.ok("check_upper_column_beams");
  for (const auto& r : down.at("rows"))
    if (const std::string path = r.value("path", std::string()); !path.empty()) out += r.at("id").get<std::string>() + " " + path + "\n";
  for (const auto& b : beams.at("beams")) out += b.value("text", std::string()) + "\n";
  return out;
}
std::string firstDifference(const std::string& a, const std::string& b) {
  std::stringstream x(a), y(b);
  std::string p, q;
  while (std::getline(x, p) && std::getline(y, q))
    if (p != q) return p + "\n  -> " + q;
  return a == b ? std::string() : "one is longer";
}
std::string fails(House& h) {
  std::string out;
  const json frame = h.ok("check_frame", {{"brief", true}});
  for (const auto& r : frame.value("results", json::array()))
    if (r.value("status", std::string()) == "fail" && out.size() < 1500) out += r.dump() + "\n";
  return out;
}
}  // namespace

// lane outerface1 x supports2: the columns were taken by their lines, the beams between them where they stand: a 胴差 round the outline
// had its supports 1,812 apart in check_upper_column_beams and 1,820 in check_beams.
TEST(CodeReview18, TheBeamsUnderAnUpperColumnGoByTheirLinesToo) {
  House h;
  test::exampleHouse(h.m, "h");
  outer(h, "centre");
  const std::string centre = byTheLines(h);
  outer(h, "column_face");
  EXPECT_EQ(firstDifference(centre, byTheLines(h)), "");
}

// lanes shapes3 x outerface1: roofs of two heights, and a court: the outline's timbers set to the columns' faces.
TEST(CodeReview18, SteppedRoofsAndACourtTakeTheOutersFaces) {
  for (const char* name : {"c", "f"}) {
    SCOPED_TRACE(name);
    House h;
    h.make(name);
    ASSERT_EQ(h.failed, "");
    const std::string centre = byTheLines(h);
    const json clashes = h.ok("check_interference");
    outer(h, "column_face");
    EXPECT_EQ(fails(h), "");
    EXPECT_EQ(firstDifference(centre, byTheLines(h)), "");
    const json now = h.ok("check_interference");
    std::cout << name << " clashes " << clashes.value("count", -1) << " -> " << now.value("count", -1) << "\n";
  }
}

// lanes sashshape1 x roughopen1: a 掃き出し whose maker counts the sill under the floor in its H (EW: H = h + 70, the others h + 30) was drawn
// 40 mm too low: the frame through the floor, and the floor's boards beside it not found.
TEST(CodeReview18, ATerraceSashStandsAtTheFloorWhateverItsMakerCounts) {
  const auto reach = [](double sunk) {
    SashAsk ask;
    ask.W = 1690, ask.H = 2030, ask.toFloor = true, ask.sunk = sunk;
    std::pair<double, double> out{1e9, -1e9};
    for (const auto& p : sashSection(ask, true, false).profiles)
      for (const auto& q : p.outline) out = {std::min(out.first, q.X()), std::max(out.second, q.X())};
    return out;
  };
  EXPECT_EQ(reach(0), reach(40));
  EXPECT_LT(reach(40).first, -40 + 1);  // its sill under the floor
  House h;
  h.ok("open", {{"path", std::string(SBR_SOURCE_DIR) + "/examples/example_e.sbr"}});  // read only
  const auto said = [&] {
    std::string out;
    for (const auto& d : partialDetails(h.m.document()))
      if (d.name.find("掃き出し") != std::string::npos)
        for (const auto& i : d.view.items)
          if (!i.text.empty()) out += i.text + "\n";
    for (const auto& d : partialDetails(h.m.document()))
      if (d.name.find("掃き出し") != std::string::npos)
        for (const auto& i : d.view.dimensions) out += i.text + "\n";
    return out;
  };
  const std::string was = said();
  ASSERT_NE(was.find("床下地合板"), std::string::npos) << was;
  int put = 0;
  const auto schedule = openingSchedule(h.m.document());
  for (const auto& r : schedule.rows)
    if (r.sill < 1 && std::abs(r.width - 1650) < 1 && std::abs(r.height - 2000) < 1) {
      h.ok("set_opening_sash", {{"host", r.host}, {"opening_id", r.openingId}, {"product", "lixil-ew-sliding-zairai-terrace-16520"}, {"frame", "トリプルガラス（アルゴンガス入り）・サーモクライン"}, {"glass", 0}});
      ++put;
    } else if (r.sill < 1 && r.width > 2500) {
      h.ok("set_opening_sash", {{"host", r.host}, {"opening_id", r.openingId}, {"product", "lixil-ew-sliding-zairai-terrace-25620"}, {"frame", "トリプルガラス（アルゴンガス入り）・サーモクライン"}, {"glass", 0}});
      ++put;
    }
  ASSERT_GE(put, 2);
  const std::string now = said();
  EXPECT_NE(now.find("床下地合板"), std::string::npos) << now;
  EXPECT_NE(now.find("2,070"), std::string::npos) << now;  // the maker's own H
}

// The same in the model: the frame's top and bottom are where they are for a maker that counts its H from the floor.
TEST(CodeReview18, ATerraceSashStandsAtTheFloorInTheModelToo) {
  const auto reach = [](const std::string& product, const std::string& frame) {
    House h;
    const json w = h.ok("create_wall", {{"points", json::array({{0, 0}, {0, 7280}, {9100, 7280}, {9100, 0}, {0, 0}})}, {"type", "exterior_siding"}, {"thickness", 120}, {"base", 500}, {"height", 2700}});
    const std::string south = w.at("ids")[3];
    h.ok("place_openings", {{"host", south}, {"face_normal", {0, -1, 0}}, {"at", {4550, 0, 1500}}, {"width", 1650}, {"height", 2000}, {"sill", 0}, {"fitting", {{"type", "sliding_double"}}}});
    const json args{{"host", south}, {"index", 1}, {"product", product}, {"frame", frame}, {"glass", 0}};
    h.ok("set_opening_sash", args);
    Bnd_Box box;
    for (const auto& s : draw::fittingSolids(h.m.document())) BRepBndLib::AddOptimal(s.shape, box, false, false);
    EXPECT_FALSE(box.IsVoid()) << product;
    return box.IsVoid() ? std::pair{0.0, 0.0} : std::pair{box.CornerMin().Z(), box.CornerMax().Z()};
  };
  const auto usual = reach("lixil-thermos2h-sliding-zairai-terrace-16520", "ブリッジ枠");
  const auto sunk = reach("lixil-ew-sliding-zairai-terrace-16520", "トリプルガラス（アルゴンガス入り）・サーモクライン");
  EXPECT_NEAR(usual.first, sunk.first, 1);
  EXPECT_NEAR(usual.second, sunk.second, 1);
}

// An opening made as large as the sash's frame lets in no more light and air than one of the inner size with the same sash: the area
// counted was the frame's (1.69 x 1.17 for a 1.65 x 1.10 window: 9 % too much).
TEST(CodeReview18, AnOpeningAsLargeAsItsFrameCountsWhatIsInsideIt) {
  const auto counted = [](const std::string& size) {
    House h;
    const json w = h.ok("create_wall", {{"points", json::array({{0, 0}, {0, 3640}, {3640, 3640}, {3640, 0}, {0, 0}})}, {"type", "exterior_siding"}, {"thickness", 120}, {"base", 0}, {"height", 2700}});
    const std::string south = w.at("ids")[3];
    h.ok("place_openings", {{"host", south}, {"face_normal", {0, -1, 0}}, {"at", {1820, 0, 1450}}, {"width", 1650}, {"height", 1100}, {"sill", 900}, {"fitting", {{"type", "sliding_double"}}}});
    h.ok("set_opening_sash", {{"host", south}, {"index", 1}, {"product", "lixil-fgh-sliding-zairai-mado-16511"}, {"grade", "網入り"}, {"frame", "ブリッジ枠"}, {"glass", 0}, {"size", size}});
    const std::string room = h.ok("create_room", {{"at", {1820, 1820}}, {"base", 0}, {"name", "居間"}, {"use", "ldk"}}).at("id");
    h.ok("set_room_daylight", {{"id", room}, {"kind", "dwelling"}, {"ventilation", "window"}});
    h.ok("set_room_finish", {{"id", room}, {"ceiling_height", 2400}});
    h.ok("set_opening_daylight", {{"host", south}, {"indices", {1}}, {"factor", 2.0}, {"basis", "試験"}});
    const auto schedule = openingSchedule(h.m.document());
    const auto rooms = roomOpeningInputs(h.m.document());
    double light = 0, half = 0, smoke = 0;
    for (const auto& r : rooms.rooms) light += r.daylightArea / 1e6;
    for (const auto& r : schedule.rows) half += r.daylightMm2() / 1e6;
    const auto smoked = smokeWindowlessReview(h.m.document());
    for (const auto& r : smoked.rooms)
      for (const auto& o : r.openings) smoke += o.width * o.inBand / 1e6;  // (what of it opens is not given here)
    return std::array<double, 5>{schedule.rows.at(0).width, light, half, smoke, schedule.rows.at(0).bottom + schedule.rows.at(0).frameFoot};
  };
  const auto inner = counted("inner"), outer = counted("outer");
  EXPECT_NEAR(inner[0], 1650, 0.1);
  EXPECT_NEAR(outer[0], 1690, 0.1);
  EXPECT_NEAR(inner[1], 1.65 * 1.10 * 2, 1e-3);
  EXPECT_NEAR(outer[1], inner[1], 1e-3);
  EXPECT_NEAR(outer[2], inner[2], 1e-3);
  EXPECT_GT(inner[3], 0.1);
  EXPECT_LE(outer[3], 1.65 * (outer[4] + 1100 - 1600) / 1000 + 1e-6);
}

namespace {
bool says(const std::string& text, const std::string& word) { return text.find(word) != std::string::npos; }
std::string joined(const std::vector<std::string>& lines) {
  std::string out;
  for (const auto& l : lines) out += l + "\n";
  return out;
}
}  // namespace

// A part that is hidden is not compared with the height limits: the permit's check said so, the answer to the AI and the evidence's
// tables did not.
TEST(CodeReview18, AHiddenPartIsSaidWhereTheHeightsAreCompared) {
  House h;
  const json w = h.ok("create_wall", {{"points", json::array({{0, 0}, {0, 3640}, {3640, 3640}, {3640, 0}, {0, 0}})}, {"type", "exterior_siding"}, {"thickness", 120}, {"base", 0}, {"height", 2700}});
  h.ok("set_site_boundary", {{"points", {{-3000, -3000}, {12000, -3000}, {12000, 12000}, {-3000, 12000}}}, {"source", "架空の測量図"}});
  h.ok("set_height_study", {{"ground_z", 0}, {"neighbor", {{"rise_m", 20}, {"slope", 1.25}}}, {"boundaries", {{{-3000, 12000, 0}, {12000, 12000, 0}}}}});
  const auto notes = [&] {
    const auto made = savedHeightEvidence(h.m.document(), {}, false, std::nullopt);
    EXPECT_TRUE(made) << made.error();
    std::string out;
    if (made)
      for (const auto& t : made->tables) out += joined(t.notes);
    return out;
  };
  EXPECT_FALSE(says(notes(), "隠している部分"));
  h.ok("hide", {{"ids", {w.at("ids")[0]}}});
  EXPECT_TRUE(says(notes(), "隠している部分 1")) << notes();
  const json compared = h.ok("compare_combined_height");
  EXPECT_TRUE(says(compared.dump(), "隠している部分 1")) << compared.dump().substr(0, 800);
}

// The timbers off the grid lines are told on the application's 伏図 too, not only on the construction set's.
TEST(CodeReview18, TheOutersFacesAreToldOnTheApplicationsPlansToo) {
  House h;
  test::exampleHouse(h.m, "h");
  const auto told = [&](const char* preset, bool works) {
    draw::ViewSpec spec = *draw::framingView(h.m.document(), preset, "", false, {});
    spec.workInFull = works;
    const auto view = draw::makeView(h.m.document(), spec);
    EXPECT_TRUE(view) << preset;
    int n = 0;
    if (view)
      for (const auto& note : view->calculationNotes) n += says(note, "外の面をほかの柱の外の面にそろえている");
    return n;
  };
  outer(h, "centre");
  EXPECT_EQ(told("second_floor", false), 0);
  outer(h, "column_face");
  for (const char* preset : {"foundation", "second_floor", "roof"}) {
    EXPECT_EQ(told(preset, false), 1) << preset;
    EXPECT_EQ(told(preset, true), 1) << preset;
  }
}

// A column and the 横架材 across at its head are one support: a 桁 run out past them had 「内側の支点間 0 mm」.
TEST(CodeReview18, ARunOutsBackSpanIsBetweenTwoPlaces) {
  House h;
  test::exampleHouse(h.m, "h");
  int seen = 0;
  const json checked = h.ok("check_frame", {{"rules", {"COM-02", "TMB-02"}}});
  for (const auto& r : checked.at("results")) {
    if (!r.at("measured").is_object() || !r.at("measured").contains("back_span")) continue;
    ++seen;
    EXPECT_GT(r.at("measured").at("back_span").get<double>(), 200) << r.dump().substr(0, 500);
  }
  EXPECT_GT(seen, 0);
}

// A short piece that lengthens a 桁 to the verge stands over one place: neither a run-out over two, nor a timber with nothing under it.
TEST(CodeReview18, APieceThatLengthensABeamIsNotEvaluated) {
  House h;
  const auto add = [&](const char* role, double ax, double ay, double az, double bx, double by, double bz, double depth) {
    json args = {{"role", role}, {"start", {ax, ay, az}}, {"end", {bx, by, bz}}, {"section", {{"kind", "rectangle"}, {"width", 120}, {"depth", depth}}}, {"material_class", "timber"}};
    if (std::string(role) != "column") args["anchor"] = {{"across", "center"}, {"up", "top"}};
    h.ok("create_member", args);
  };
  add("column", 0, 0, 0, 0, 0, 2760, 120);
  add("column", 3640, 0, 0, 3640, 0, 2760, 120);
  add("eave_beam", 0, 0, 3000, 3640, 0, 3000, 240);
  add("eave_beam", 0, 0, 3000, -450, 0, 3000, 240);
  const json checked = h.ok("check_frame", {{"rules", {"COM-02"}}});
  int told = 0;
  for (const auto& r : checked.at("results"))
    if (r.value("reason_code", std::string()) == "cantilever_one_support") told += r.at("status") == "not_evaluated";
  EXPECT_EQ(told, 1) << checked.dump().substr(0, 3000);
}

// What is given joint by joint is given, with the one line of the structure's specification left empty.
TEST(CodeReview18, JointsGivenOneByOneAreNotUnanswered) {
  House h;
  EXPECT_EQ(jointFormWords(h.m.document()).state, "未入力");
  h.ok("set_wood_joints", {{"values", {{"sill_splice_kind", "腰掛け鎌継ぎ"}, {"beam_end_kind", "大入れ蟻掛け"}, {"beam_end_housing", 14}}},
                           {"sources", {{"sill_splice", "架空の加工図"}, {"beam_end", "架空の加工図"}}}});
  const auto words = jointFormWords(h.m.document());
  EXPECT_TRUE(says(words.content, "腰掛け鎌継ぎ") && says(words.content, "大入れ蟻掛け")) << words.content;
  EXPECT_EQ(words.state, "入力済み") << words.content;
}

// Two foundations with bars of two standards: the 指定建築材料 of both (the first one's stood for the house's).
TEST(CodeReview18, EveryFoundationsMaterialsAreTold) {
  House h;
  h.ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", -600}}, {{"name", "1FL"}, {"elevation", 0}}}}});
  const auto make = [&](double x, const std::string& source) {
    const json f = h.ok("generate_frame", {{"inputs", {{"x_bays", 4}, {"y_bays", 4}, {"storeys", 1}, {"origin", {x, 0, 0}}}}, {"preview", false}, {"expected_revision", h.m.history().revision()}});
    json rebar{{"grade", "SD295"}, {"source", source}, {"top", {{"bar", "D13"}, {"count", 1}}}, {"bottom", {{"bar", "D13"}, {"count", 1}}}, {"vertical", {{"bar", "D10"}, {"pitch", 300}}}};
    h.ok("generate_foundation", {{"inputs", {{"type", "strip"}, {"frame", f.at("frame")}, {"rebar", rebar}}}, {"preview", false}, {"expected_revision", h.m.history().revision()}});
  };
  make(0, "架空の仕様書：JIS A 5308、JIS G 3112");
  make(20000, "架空の仕様書：JIS A 5308");
  const std::string rows = h.ok("foundation_ground_table").dump();
  EXPECT_TRUE(says(rows, "適合する規格 JIS G 3112")) << rows.substr(0, 1500);
  EXPECT_TRUE(says(rows, "例「JIS G 3112」") || says(rows, "特例により添付不要")) << rows.substr(0, 1500);
}

// base520: a door of a maker whose top rail is deeper than the drawing used to go into the opening: the rail was left out whole. And what
// stands in the room clear of the frame (the closer) is no part of the section. The shapes are made up for this test.
TEST(CodeReview18, AMakersDeepTopRailIsDrawnWholeAndItsCloserIsNot) {
  namespace fs = std::filesystem;
  struct Env {
    static void put(const std::string& v) {
#ifdef _WIN32
      _putenv_s("SBR_SASH_SECTIONS_DIR", v.c_str());
#else
      v.empty() ? unsetenv("SBR_SASH_SECTIONS_DIR") : setenv("SBR_SASH_SECTIONS_DIR", v.c_str(), 1);
#endif
    }
    std::string was;
    Env() { if (const char* e = std::getenv("SBR_SASH_SECTIONS_DIR")) was = e; }
    ~Env() { put(was); }
  } env;
  const fs::path folder = fs::temp_directory_path() / "sbr_deep_rail_sections";
  fs::create_directories(folder);
  // five corners: a box has four, and is taken for a flush leaf that runs on
  const auto piece = [](const char* side, const char* role, double a0, double a1, double d0, double d1, int leaf) {
    json p{{"side", side}, {"role", role}, {"outline", {{a0, d0}, {(a0 + a1) / 2, d0}, {a1, d0}, {a1, d1}, {a0, d1}}}, {"holes", json::array()}};
    if (leaf >= 0) p["leaf"] = leaf;
    return p;
  };
  const json glass{{"leaf", 0}, {"outside", 80.0}, {"panes", {3.0, 3.0}}, {"gaps", {16.0}}, {"from", {{"side", "low"}, {"a", -10.0}}}, {"to", {{"side", "high"}, {"a", 139.0}}}};
  const json drawing{{"schema", "sbr-sash-section/1"}, {"drawing", "MADE-UP-H"}, {"axis", "H"}, {"depth", 103.0}, {"fin", 52.0}, {"inset_low", 0.0}, {"inset_high", 30.0},
                     {"profiles", {piece("low", "frame", -60, -3, 3, 103, -1), piece("low", "sash", -29, 0, 52, 90, 0), piece("high", "frame", 0, 57, 15, 103, -1),
                                   piece("high", "sash", 27, 149, 54, 90, 0), piece("high", "other", 30, 123, -98, 0, -1)}},
                     {"glass", {glass}}};
  std::ofstream(folder / "made_up_h.json", std::ios::binary) << drawing.dump();
  std::ofstream(folder / "index.json", std::ios::binary)
      << json{{"schema", "sbr-sash-sections/1"}, {"families", {{"thermos2h-doors-zairai", {{{"file", "made_up_h.json"}, {"axis", "H"}, {"note", ""}, {"spec", ""}}}}}}}.dump();
  Env::put(folder.u8string());
  Modeler m;
  test::exampleHouse(m, "h");
  bool seen = false, whole = false, closer = false;
  for (const auto& d : partialDetails(m.document())) {
    if (d.name.find("勝手口") == std::string::npos) continue;
    seen = true;
    for (const auto& i : d.view.items) {
      if (i.points.size() < 5) continue;
      double lo = 1e300, hi = -1e300;
      for (const auto& q : i.points) lo = std::min(lo, q.Y()), hi = std::max(hi, q.Y());
      whole = whole || std::abs(hi - lo - 122) < 0.01;
      closer = closer || std::abs(hi - lo - 93) < 0.01;
    }
  }
  EXPECT_TRUE(seen);
  EXPECT_TRUE(whole);
  EXPECT_FALSE(closer);
}
