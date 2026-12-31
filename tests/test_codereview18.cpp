// docs/lanes/codereview18.md: what came in after base516, looked at where two branches meet.
#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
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
