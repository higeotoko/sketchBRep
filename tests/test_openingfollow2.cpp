// Lane codereview16, 2nd round (docs/lanes/codereview16.md): the frame that goes along with a window (OpeningFollow.cpp) on its
// dangerous side: answers of before the move read after it; the columns that hold corners where a wall is slanted; the same after
// saving, on mirrored walls, for several openings at once.
#include <gtest/gtest.h>

#include <Bnd_Box.hxx>
#include <gp.hxx>

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <nlohmann/json.hpp>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/FoundationRebar.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/NativeFormat.h"
#include "sbr/doc/OpeningFollow.h"
#include "sbr/doc/Schedules.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
struct House {
  Modeler m;
  api::CommandApi api{m};
  explicit House(const char* letter = nullptr) {
    if (letter) EXPECT_TRUE(m.load(std::string(SBR_SOURCE_DIR) + "/examples/example_" + letter + ".sbr"));
  }
  json answer(const std::string& command, const json& args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, const json& args = json::object()) {
    const json r = answer(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 800);
    return r.value("result", json::object());
  }
  Bnd_Box box(const ObjectId& id) const { return m.document().worldBounds(*m.document().find(id)); }
  gp_Pnt middle(const ObjectId& id) const {
    const Bnd_Box b = box(id);
    return gp_Pnt((b.CornerMin().XYZ() + b.CornerMax().XYZ()) / 2);
  }
  std::vector<OpeningRow> openings() const {
    std::vector<OpeningRow> out;
    for (const auto& r : openingSchedule(m.document()).rows)
      if (std::abs(r.normal.Z()) < 1e-6) out.push_back(r);
    return out;
  }
  Status slide(const OpeningRow& r, double by) { return m.moveOpening(r.host, r.index, gp_Vec(gp::DZ().Crossed(r.normal)) * by); }
  std::string text() const { return serializeDocument(m.document()); }
  static const char* attr(const Object& o, const char* key) {
    const auto it = o.attributes.find(key);
    return it == o.attributes.end() ? "" : it->second.c_str();
  }
};
// The model as its file has it.
bool reopened(const House& from, House& to) {
  const auto file = std::filesystem::temp_directory_path() / "sbr_openingfollow2.sbr";
  std::ofstream(file, std::ios::binary) << from.text();
  const bool read = static_cast<bool>(to.m.load(file.string()));
  std::filesystem::remove(file);
  return read;
}
// Without what is of the asking, not of the model.
void plain(json& j) {
  if (j.is_object())
    for (const char* key : {"revision", "elapsed_ms", "sequence"}) j.erase(key);
  if (j.is_structured())
    for (json& one : j) plain(one);
}
// What the model says of its frame and foundation; the same model read from its file has no answer kept.
const std::vector<const char*> kAsked{"column_n_values", "check_wall_quantity", "check_frame", "check_foundation", "check_foundation_supports",
                                      "check_beams", "check_upper_column_beams", "column_table"};
std::map<std::string, std::string> said(House& h) {
  std::map<std::string, std::string> out;
  const auto ask = [&](const std::string& as, const std::string& command, const json& args) {
    json r = h.answer(command, args);
    plain(r);
    out[as] = r.dump(-1, ' ', false, json::error_handler_t::replace);
  };
  for (const char* c : kAsked) ask(c, c, json::object());
  for (const int stage : {3, 7, 8}) ask("permit " + std::to_string(stage), "permit_checks", {{"stage", stage}});
  return out;
}
void sameAsRead(House& h, const std::string& what) {
  House fresh;
  ASSERT_TRUE(reopened(h, fresh)) << what;
  const auto a = said(h), b = said(fresh);
  for (const auto& [command, answer] : a) {
    if (answer == b.at(command)) continue;
    std::size_t i = 0;
    while (i < answer.size() && i < b.at(command).size() && answer[i] == b.at(command)[i]) ++i;
    ADD_FAILURE() << what << ": " << command << " is not what the model read again says\n  kept: " << answer.substr(i > 80 ? i - 80 : 0, 240)
                  << "\n  read: " << b.at(command).substr(i > 80 ? i - 80 : 0, 240);
  }
}
void answersFollow(const char* letter) {
  House h(letter);
  const auto before = said(h);
  const std::string was = h.text();
  std::vector<OpeningRow> upper, lower;
  for (const auto& r : h.openings()) (r.center.Z() > 3500 ? upper : lower).push_back(r);
  int moved = 0;
  for (const auto* list : {&lower, &upper}) {
    int here = 0;
    for (const auto& r : *list) {
      if (here >= 2) break;
      const auto steps = h.m.history().undoCount();
      if (!h.slide(r, 227.5)) continue;
      const auto told = h.m.takeFrameFollowed();
      if (told.empty() || told.front().plan->changes.empty()) {
        h.m.history().undo();
        continue;
      }
      EXPECT_EQ(h.m.history().undoCount(), steps + 1);
      ++here, ++moved;
    }
  }
  ASSERT_GE(moved, 2);
  sameAsRead(h, std::string("example ") + letter);
  while (h.m.history().canUndo()) h.m.history().undo();
  EXPECT_EQ(h.text(), was);
  EXPECT_TRUE(said(h) == before);
}
}  // namespace

TEST(OpeningFollow2, NoAnswerOfBeforeIsReadAfterH) { answersFollow("h"); }
TEST(OpeningFollow2, NoAnswerOfBeforeIsReadAfterE) { answersFollow("e"); }

// 図3-35 の照合は、基礎を作った日の柱でなく、今の柱で。
TEST(OpeningFollow2, APassageIsHeldAgainstTheColumnsAsTheyStand) {
  House h("h");
  const auto passages = [&] {
    json out = json::array();
    const json said = h.ok("check_foundation");
    for (const json& p : said.contains("plans") ? said["plans"] : json::array({said}))
      for (const json& c : p.value("passage_checks", json::array())) out.push_back(c);
    return out;
  };
  const json was = passages();
  ASSERT_FALSE(was.empty());
  // The columns nearest the first of them (that is told a distance), gone.
  int tried = 0;
  for (std::size_t i = 0; i < was.size() && tried < 1; ++i) {
    if (!was[i].contains("near_mm") || !was[i].contains("span_mm")) continue;
    ++tried;
    const double x = was[i]["at"][0], y = was[i]["at"][1];
    std::vector<ObjectId> gone;
    for (const auto& o : h.m.document().objects()) {
      const std::string kind = House::attr(o, "kind");
      if (kind != "column" && kind != "through_column") continue;
      if (h.box(o.id).CornerMin().Z() > 1500) continue;
      const gp_Pnt p = h.middle(o.id);
      if (std::hypot(p.X() - x, p.Y() - y) < 1400) gone.push_back(o.id);
    }
    ASSERT_FALSE(gone.empty());
    ASSERT_TRUE(h.m.remove(gone));
    const json now = passages();
    ASSERT_EQ(now.size(), was.size());
    EXPECT_NE(now[i].value("near_mm", -1.0), was[i].value("near_mm", -1.0)) << now[i].dump();
    EXPECT_NE(now[i].value("span_mm", -1.0), was[i].value("span_mm", -1.0)) << now[i].dump();
    EXPECT_NE(now[i].value("status", ""), "ok") << now[i].dump();
    // The same everywhere it is said.
    const auto guide = passageGuideReport(h.m.document());
    bool found = false;
    for (const json& p : guide.passages) found |= p["at"] == now[i]["at"] && p.value("status", "") == now[i].value("status", "") && p.value("near_mm", -1.0) == now[i].value("near_mm", -1.0);
    EXPECT_TRUE(found) << guide.passages.dump();
    h.m.history().undo();
    EXPECT_EQ(passages(), was);
  }
  EXPECT_EQ(tried, 1);
}

namespace {
// Two walls meeting at the first one's right end, at `turn` degrees from it, the whole turned `all` degrees about the origin; a
// window whose right side is the corner's column. The window goes left: does the corner's column go along?
void cornerStays(double turn, double all, const std::string& what) {
  House h;
  const auto at = [&](double x, double y, double z) {
    const double c = std::cos(all * M_PI / 180), s = std::sin(all * M_PI / 180);
    return json::array({x * c - y * s, x * s + y * c, z});
  };
  const auto plan = [&](double x, double y) { const json p = at(x, y, 0); return json::array({p[0], p[1]}); };
  const double L = 5460, r = turn * M_PI / 180;
  h.ok("create_wall", {{"points", {plan(0, 0), plan(L, 0), plan(L + 3640 * std::cos(r), 3640 * std::sin(r))}}, {"thickness", 150}, {"height", 2800}});
  const auto post = [&](double x, double y) {
    return h.ok("create_member", {{"section", {{"kind", "rectangle"}, {"width", 105}, {"depth", 105}}}, {"start", at(x, y, 105)}, {"end", at(x, y, 2600)},
                                  {"role", "column"}, {"material_class", "timber"}, {"up", at(0, 1, 0)}})["id"].get<std::string>();
  };
  const auto beam = [&](double z, double depth, const char* role) {
    h.ok("create_member", {{"section", {{"kind", "rectangle"}, {"width", 105}, {"depth", depth}}}, {"start", at(-52.5, 0, z)}, {"end", at(L + 52.5, 0, z)},
                           {"role", role}, {"material_class", "timber"}});
  };
  beam(52.5, 105, "sill"), beam(2720, 240, "girder");
  post(0, 0);
  const std::string left = post(L - 52.5 - 100 - 900 - 52.5, 0), corner = post(L, 0);
  h.ok("place_openings", {{"at", at(L - 52.5 - 100 - 450, 0, 1300)}, {"count", 1}, {"width", 900}, {"height", 1000}, {"sill", 900}, {"frame_follows", false}});
  ASSERT_EQ(h.openings().size(), 1u) << what;
  const gp_Pnt a = h.middle(left), b = h.middle(corner);
  const auto w = h.openings().front();
  const double by = gp_Vec(gp::DZ().Crossed(w.normal)).Dot(gp_Vec(std::cos(all * M_PI / 180), std::sin(all * M_PI / 180), 0)) > 0 ? -455 : 455;
  ASSERT_TRUE(h.slide(w, by)) << what;
  EXPECT_NEAR(h.middle(left).Distance(a), 455, 1) << what;  // (the window's own column does)
  EXPECT_NEAR(h.middle(corner).Distance(b), 0, 1) << what << ": the column of the corner went with the window";
}
}  // namespace
TEST(OpeningFollow2, TheCornersColumnStaysAtARightCorner) { cornerStays(90, 0, "square"); }
TEST(OpeningFollow2, TheCornersColumnStaysWhereASlantedWallMeetsIt) { cornerStays(60, 0, "60 degrees"), cornerStays(118, 0, "118 degrees"); }
TEST(OpeningFollow2, TheCornersColumnStaysOnASlantedWall) { cornerStays(90, 30, "all turned 30 degrees"), cornerStays(70, 25, "70 degrees, turned 25"); }

// Saved and opened between there and back: where it was.
TEST(OpeningFollow2, ThereSavedOpenedAndBack) {
  House h("h");
  std::optional<OpeningRow> w;
  for (const auto& r : h.openings()) if (r.mark == "AW4" && std::abs(r.center.Y()) < 200 && std::abs(r.center.X() - 1820) < 30) w = r;
  ASSERT_TRUE(w);
  const auto places = [](House& of) {
    std::map<std::string, std::string> out;
    for (const auto& o : of.m.document().objects()) {
      const std::string key = House::attr(o, "frame_key");
      if (key.empty() || o.shape.IsNull()) continue;
      const Bnd_Box b = of.box(o.id);
      char s[200];
      std::snprintf(s, sizeof s, "%.0f %.0f %.0f %.0f %.0f %.0f", b.CornerMin().X(), b.CornerMin().Y(), b.CornerMin().Z(), b.CornerMax().X(), b.CornerMax().Y(), b.CornerMax().Z());
      out[key] = s;
    }
    return out;
  };
  const auto was = places(h);
  ASSERT_TRUE(h.slide(*w, 455));
  House again;
  ASSERT_TRUE(reopened(h, again));
  std::optional<OpeningRow> now;
  for (const auto& r : again.openings()) if (r.host == w->host && r.index == w->index) now = r;
  ASSERT_TRUE(now);
  ASSERT_TRUE(again.slide(*now, -455));
  EXPECT_FALSE(again.m.takeFrameFollowed().empty());
  const auto is = places(again);
  for (const auto& [key, at] : was) {
    const auto it = is.find(key);
    if (it == is.end()) ADD_FAILURE() << key << " is gone";
    else EXPECT_EQ(it->second, at) << key;
  }
  EXPECT_EQ(is.size(), was.size());
}

// A mirrored frame's parts are not the shared ones: none goes along, and each column that comes to stand in the window is told
// (its line was not read: it was no column to the wall, and nothing was said).
TEST(OpeningFollow2, OnMirroredWalls) {
  House over("h");
  ASSERT_TRUE(over.m.setWallCalculation("{}"));  // (its walls are by their places: no mirror moves them)
  std::vector<ObjectId> walls, frame;
  for (const auto& o : over.m.document().objects()) {
    if (!o.parent.empty()) continue;
    if (std::string(House::attr(o, "kind")) == "wall") walls.push_back(o.id);
    const auto* g = std::get_if<GroupNode>(&o.recipe.base);
    if (g && !g->constructionFrame.empty()) frame.push_back(o.id);
  }
  ASSERT_FALSE(walls.empty());
  ASSERT_FALSE(frame.empty());
  std::vector<ObjectId> all = walls;
  all.insert(all.end(), frame.begin(), frame.end());
  over.answer("unpin_from_grid", {{"ids", walls}});  // (a mirror moves no wall that follows its grid lines)
  const json r = over.answer("mirror", {{"ids", all}, {"line", {{4000, 0, 0}, {4000, 1000, 0}}}});
  if (!r.value("ok", false)) GTEST_SKIP() << r.dump().substr(0, 400);
  int told = 0;
  for (const auto& a : over.openings()) {
    if (std::abs(a.normal.X()) > 0.5) continue;
    const auto in = [&](double x) {  // the columns in the window with its middle at x
      std::set<ObjectId> out;
      for (const auto& o : over.m.document().objects()) {
        const std::string kind = House::attr(o, "kind");
        if ((kind != "column" && kind != "through_column") || o.shape.IsNull()) continue;
        const Bnd_Box box = over.box(o.id);
        const gp_Pnt lo = box.CornerMin(), hi = box.CornerMax();
        if (std::abs((lo.Y() + hi.Y()) / 2 - a.center.Y()) < 150 && lo.Z() < a.center.Z() && hi.Z() > a.center.Z() && lo.X() < x + a.width / 2 - 20 && hi.X() > x - a.width / 2 + 20)
          out.insert(o.id);
      }
      return out;
    };
    const auto before = in(a.center.X());
    if (!over.slide(a, 455)) continue;
    std::optional<OpeningRow> now;
    for (const auto& r2 : over.openings()) if (r2.host == a.host && r2.index == a.index) now = r2;
    ASSERT_TRUE(now);
    const auto plans = over.m.takeFrameFollowed();
    for (const ObjectId& id : in(now->center.X())) {
      if (before.count(id)) continue;
      bool said = false;
      for (const auto& p : plans)
        for (const auto& s : p.plan->stays) said |= s.id == id && s.inTheWay;
      EXPECT_TRUE(said) << a.hostName << " " << over.m.document().find(id)->name;
      told += said;
    }
    over.m.history().undo();
  }
  EXPECT_GE(told, 2);
}

// Two windows of a wall made narrower in one call, and two moved in a batch: one step, both followed.
TEST(OpeningFollow2, SeveralAtOnce) {
  House h("h");
  std::map<ObjectId, std::vector<OpeningRow>> by;
  for (const auto& r : h.openings()) by[r.host].push_back(r);
  const std::string was = h.text();
  int done = 0;
  for (const auto& [host, list] : by) {
    if (list.size() < 2 || done >= 3) continue;
    const auto steps = h.m.history().undoCount();
    json commands = json::array();
    for (int i = 0; i < 2; ++i) commands.push_back({{"command", "set_opening_size"}, {"args", {{"host", host}, {"openings", {list[i].index}}, {"width", list[i].width - 100}}}});
    const json r = h.answer("batch", {{"commands", commands}});
    if (!r.value("ok", false)) continue;
    ++done;
    EXPECT_EQ(h.m.history().undoCount(), steps + 1);
    std::map<std::string, std::string> one;
    for (const auto& o : h.m.document().objects())
      if (const std::string key = House::attr(o, "frame_key"); !key.empty() && !o.shape.IsNull()) {
        const gp_Pnt p = h.middle(o.id);
        one[key] = std::to_string(std::lround(p.X())) + "," + std::to_string(std::lround(p.Y())) + "," + std::to_string(std::lround(p.Z()));
      }
    h.m.history().undo();
    EXPECT_EQ(h.text(), was);
    ASSERT_TRUE(h.answer("batch", {{"commands", {commands[1], commands[0]}}}).value("ok", false));  // the other way round: the same
    for (const auto& o : h.m.document().objects())
      if (const std::string key = House::attr(o, "frame_key"); !key.empty() && !o.shape.IsNull()) {
        const gp_Pnt p = h.middle(o.id);
        const std::string at = std::to_string(std::lround(p.X())) + "," + std::to_string(std::lround(p.Y())) + "," + std::to_string(std::lround(p.Z()));
        if (!one.count(key)) ADD_FAILURE() << key;
        else EXPECT_EQ(one[key], at) << key << " of " << list[0].hostName;
      }
    h.m.history().undo();
  }
  EXPECT_GE(done, 1);
}
