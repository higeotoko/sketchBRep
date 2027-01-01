// Lane subfloor1 (docs/lanes/subfloor1.md): the edges of the floor boards lie on timber: a 際根太 beside each 土台 that runs along the
// joists, and 受け材 under a lowered floor's edges. A file made before is not moved until the person says so. Nothing but the joists changes.
#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <map>
#include <nlohmann/json.hpp>
#include <set>
#include <string>
#include <vector>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910;
using Box = std::array<double, 6>;
struct House {
  Modeler m;
  api::CommandApi api{m};
  json ok(const std::string& command, const json& args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 1500);
    return r.value("result", json::object());
  }
  json make(const std::string& command, json args) {
    args["preview"] = true;
    args["expected_revision"] = ok(command, args).value("revision", -1), args["preview"] = false;
    return ok(command, args);
  }
  const Object* frame() const {
    for (const auto& o : m.document().objects())
      if (const auto* g = std::get_if<GroupNode>(&o.recipe.base); g && !g->constructionFrame.empty()) return &o;
    return nullptr;
  }
  std::string how() const {
    return json::parse(std::get<GroupNode>(frame()->recipe.base).constructionFrame).at("inputs").value("edge_joists", std::string());
  }
  // The file as one made before this lane: its frame says nothing of its joists at the walls.
  void forget() {
    Object old = *frame();
    auto& group = std::get<GroupNode>(old.recipe.base);
    json manifest = json::parse(group.constructionFrame);
    manifest.at("inputs").erase("edge_joists");
    group.constructionFrame = manifest.dump();
    m.document().replace(old);
  }
  Box box(const Object& o) const {
    Box b{};
    m.document().worldBounds(o).Get(b[0], b[1], b[2], b[3], b[4], b[5]);
    return b;
  }
  std::map<std::string, std::string> places(bool joists, bool withoutKeys = true) const {
    std::map<std::string, std::string> all;
    for (const auto& o : m.document().objects()) {
      if (o.shape.IsNull() || o.isContainer() || m.document().worldBounds(o).IsVoid()) continue;
      const auto key = o.attributes.find("frame_key"), kind = o.attributes.find("kind");
      if (!withoutKeys && (key == o.attributes.end() || key->second.rfind("grid/", 0) == 0)) continue;  // (two files: their ids differ)
      // Nor the 土台's bolts: with no joist over them their nuts are on the 土台, not let into it (lane anchorseat1).
      if (!joists && kind != o.attributes.end() && kind->second == "anchor_bolt") continue;
      if (!joists && ((kind != o.attributes.end() && kind->second == "joist") || (key != o.attributes.end() && key->second.rfind("floor/1/joists/", 0) == 0))) continue;  // (and their own splices)
      std::string at;
      for (const double v : box(o)) at += std::to_string(std::llround(v * 100)) + " ";
      all[key == o.attributes.end() ? o.id : key->second] = at;
    }
    return all;
  }
  std::vector<Box> of(const std::set<std::string>& kinds) const {
    std::vector<Box> out;
    for (const auto& o : m.document().objects())
      if (const auto k = o.attributes.find("kind"); k != o.attributes.end() && kinds.count(k->second) && !o.shape.IsNull() && !o.isContainer()) out.push_back(box(o));
    return out;
  }
  // The edges of the boards that end at nothing: no board beside them, and more than 430 mm between what holds them by 20 mm or more.
  std::vector<std::string> loose() const {
    const auto boards = of({"floor_sheathing"}), timbers = of({"sill", "floor_girder", "joist", "floor_beam", "rim_beam"});
    std::vector<std::string> out;
    for (const Box& b : boards)
      for (int side = 0; side < 4; ++side) {
        const int ax = side / 2, by = 1 - ax;
        const bool high = side % 2;
        const double e = high ? b[ax + 3] : b[ax];
        std::vector<std::pair<double, double>> held;
        for (const Box& c : boards)
          if (std::abs(c[5] - b[5]) < 1 && std::abs((high ? c[ax] : c[ax + 3]) - e) < 2) held.push_back({c[by], c[by + 3]});
        for (const Box& t : timbers)
          if (std::abs(t[5] - b[2]) < 1.5 && (high ? t[ax + 3] >= e - 1 && t[ax] <= e - 19.9 : t[ax] <= e + 1 && t[ax + 3] >= e + 19.9)) held.push_back({t[by], t[by + 3]});
        std::sort(held.begin(), held.end());
        held.push_back({b[by + 3], b[by + 3]});
        double from = b[by];
        for (const auto& [lo, hi] : held) {
          if (std::min(lo, b[by + 3]) - from > 430)
            out.push_back((ax ? "Y " : "X ") + std::to_string(std::lround(e)) + " : " + std::to_string(std::lround(from)) + "-" + std::to_string(std::lround(std::min(lo, b[by + 3]))) + " z" + std::to_string(std::lround(b[2])));
          from = std::max(from, hi);
        }
      }
    return out;
  }
  // The joists in another timber that stands or lies there at their own height (the ends on a 土台 or a 大引 are under them).
  int joistsInPosts() const {
    int n = 0;
    for (const Box& j : of({"joist"}))
      for (const Box& p : of({"column", "through_column", "stud"}))
        n += std::min({j[3] - p[0], p[3] - j[0], j[4] - p[1], p[4] - j[1], j[5] - p[2], p[5] - j[2]}) > 0.5;
    return n;
  }
  int joistsInJoists() const {
    int n = 0;
    const auto all = of({"joist"});
    for (std::size_t a = 0; a < all.size(); ++a)
      for (std::size_t b = a + 1; b < all.size(); ++b) {
        const Box &j = all[a], &p = all[b];
        n += std::min({j[3] - p[0], p[3] - j[0], j[4] - p[1], p[4] - j[1], j[5] - p[2], p[5] - j[2]}) > 0.5;
      }
    return n;
  }
  std::map<std::string, int> checks() {
    std::map<std::string, int> out;
    const json all = ok("check_frame");
    for (const auto& r : all.at("results")) ++out[r.at("rule").get<std::string>() + " " + r.at("status").get<std::string>()];
    return out;
  }
};
std::string joined(const std::vector<std::string>& list) {
  std::string s;
  for (const auto& t : list) s += t + "\n";
  return s;
}
// What is not the same in the two (gtest shows the first few alone).
std::string differ(const std::map<std::string, std::string>& a, const std::map<std::string, std::string>& b) {
  std::string s;
  for (const auto& [k, at] : a)
    if (const auto it = b.find(k); it == b.end()) s += k + " gone\n";
    else if (it->second != at) s += k + " " + at + "-> " + it->second + "\n";
  for (const auto& [k, at] : b)
    if (!a.count(k)) s += k + " new " + at + "\n";
  return s;
}
// Two storeys of 8 x 6 bays (an L above its lower part) from its walls, with rooms, a bath and a foundation.
void build(House& h, const char* outer = nullptr) {
  const double f1 = 600, f2 = 3500, top = 6200;
  const json ring = json::array({{0, 0}, {8 * M, 0}, {8 * M, 6 * M}, {0, 6 * M}, {0, 0}});
  h.ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", f1}}, {{"name", "2FL"}, {"elevation", f2}}}}});
  h.ok("create_grid", {{"origin", {0, 0, 0}}, {"x_spacings", {M, M, M, M, M, M, M, M}}, {"y_spacings", {M, M, M, M, M, M}}});
  h.ok("create_wall", {{"points", ring}, {"type", "exterior_siding"}, {"base", f1}, {"height", f2 - f1}});
  h.ok("create_wall", {{"points", ring}, {"type", "exterior_siding"}, {"base", f2}, {"height", top - f2}});
  for (const double z : {f1, f2}) {
    h.ok("create_wall", {{"points", json::array({{4 * M, 0}, {4 * M, 6 * M}})}, {"type", "interior_board"}, {"base", z}, {"height", 2600}});
    h.ok("create_wall", {{"points", json::array({{4 * M, 3 * M}, {8 * M, 3 * M}})}, {"type", "interior_board"}, {"base", z}, {"height", 2600}});
    h.ok("create_slab", {{"outline", json::array({{0, 0}, {8 * M, 0}, {8 * M, 6 * M}, {0, 6 * M}})}, {"top", z}, {"thickness", 24}});
    h.ok("create_room", {{"at", {2 * M, 3 * M}}, {"base", z}, {"name", "居間"}});
    h.ok("create_room", {{"at", {6 * M, 1.5 * M}}, {"base", z}, {"name", "台所"}});
    h.ok("create_room", {{"at", {6 * M, 4.5 * M}}, {"base", z}, {"name", "寝室"}});
  }
  json inputs = json::object();
  if (outer) inputs["outer_beams"] = outer;
  const json frame = h.make("generate_frame", {{"from_walls", true}, {"inputs", inputs}});
  h.make("generate_foundation", {{"inputs", {{"frame", frame.at("frame")}}}});
}
// What must not move with the joists.
json figures(House& h) {
  json out;
  for (const char* c : {"area_table", "room_schedule", "interior_area_table", "envelope_performance", "envelope_inputs", "load_inputs", "check_wall_quantity", "column_n_values"}) {
    out[c] = h.ok(c);
    if (out[c].is_object()) out[c].erase("revision");
  }
  return out;
}
std::string temp(const char* name) { return (std::filesystem::temp_directory_path() / name).string(); }
}  // namespace

TEST(Subfloor1, ANewFloorsBoardsLieOnTimberAllRound) {
  for (const char* outer : {"column_face", "centre"}) {
    SCOPED_TRACE(outer);
    House h;
    build(h, outer);
    EXPECT_EQ(h.how(), "beside_wall");
    EXPECT_EQ(joined(h.loose()), "");
    EXPECT_EQ(h.joistsInJoists(), 0);
    // Both sides of the wall between the rooms.
    int west = 0, east = 0;
    for (const Box& j : h.of({"joist"})) west += std::abs(j[3] - (4 * M - 60)) < 7.6, east += std::abs(j[0] - (4 * M + 60)) < 7.6;
    EXPECT_GT(west, 0);
    EXPECT_GT(east, 0);
    const int posts = h.joistsInPosts();
    h.make("generate_frame", {{"replace", h.frame()->id}, {"inputs", {{"edge_joists", "on_line"}}}});
    EXPECT_LT(posts, h.joistsInPosts());  // (the joist on the wall's line goes through the 柱 and 間柱; an end across a wall is as before)
  }
}

TEST(Subfloor1, AFileFromBeforeStaysUntilItIsAskedFor) {
  House h;
  build(h);
  h.make("generate_frame", {{"replace", h.frame()->id}, {"inputs", {{"edge_joists", "on_line"}}}});
  h.forget();
  const auto was = h.places(true);
  ASSERT_GT(h.loose().size(), 8u);
  const std::string path = temp("sbr_subfloor1_old.sbr");
  h.ok("save", {{"path", path}});

  House old;
  old.ok("open", {{"path", path}});
  EXPECT_EQ(differ(was, old.places(true)), "");
  EXPECT_EQ(old.how(), "");
  old.make("generate_frame", {{"replace", old.frame()->id}});
  EXPECT_EQ(differ(was, old.places(true)), "");
  EXPECT_EQ(old.how(), "on_line");
  // A preview only reads; asked for, the joists alone move.
  const auto revision = old.m.history().revision();
  old.ok("support_floor_edges");
  EXPECT_EQ(old.m.history().revision(), revision);
  const auto rest = old.places(false);
  const json before = figures(old);
  const auto checks = old.checks();
  const int clashes = static_cast<int>(old.ok("check_interference").value("pairs", json::array()).size());
  old.make("support_floor_edges", json::object());
  EXPECT_EQ(joined(old.loose()), "");
  EXPECT_EQ(differ(rest, old.places(false)), "");  // the boards too: as many, as large, where they were
  EXPECT_NE(old.places(true), was);
  const json after = figures(old);
  for (const auto& [name, value] : before.items()) EXPECT_EQ(after.at(name), value) << name;
  for (const auto& [name, n] : old.checks())
    if (name.find(" fail") != std::string::npos) EXPECT_LE(n, checks.count(name) ? checks.at(name) : 0) << name;
  EXPECT_LE(static_cast<int>(old.ok("check_interference").value("pairs", json::array()).size()), clashes);
  // And back.
  old.make("support_floor_edges", {{"edge_joists", "on_line"}});
  EXPECT_EQ(differ(was, old.places(true)), "");
  std::filesystem::remove(path);
}

// 工程の「納まらない所」: told, and put right there as one step.
TEST(Subfloor1, TheStagesListTellsItAndPutsItRight) {
  House h;
  build(h);
  const auto row = [&] {
    const json all = h.ok("site_fit_fixes");
    for (const auto& f : all.at("fits"))
      if (f.at("fit").get<std::string>().rfind("floor_edge_loose", 0) == 0) return f;
    return json();
  };
  EXPECT_TRUE(row().is_null()) << row().dump();
  h.make("generate_frame", {{"replace", h.frame()->id}, {"inputs", {{"edge_joists", "on_line"}}}});
  const json told = row();
  ASSERT_TRUE(told.is_object());
  ASSERT_TRUE(told.at("proposal").is_object()) << told.dump();
  const auto was = h.places(true);
  h.ok("apply_site_fit_fix", {{"fit", told.at("fit")}});
  EXPECT_TRUE(row().is_null());
  EXPECT_EQ(joined(h.loose()), "");
  h.ok("undo");
  EXPECT_EQ(differ(was, h.places(true)), "");
}

TEST(Subfloor1, TheOtherFloorsToo) {
  const json l = {{"outline", {{0, 0}, {10, 0}, {10, 8}, {6, 8}, {6, 6}, {0, 6}}}};
  const std::vector<std::pair<std::string, json>> cases = {
      {"an L", {{"first_floor", l}}},
      {"a lower roof", {{"first_floor", l}, {"second_floor", {{"outline", {{0, 0}, {6, 0}, {6, 6}, {0, 6}}}}}}},
      {"an earth floor", {{"earth_floors", {{{"x", {3, 6}}, {"y", {0, 2}}}}}}},
      {"a bath", {{"bath_floors", {{{"x", {7, 9}}, {"y", {4, 6}}}}}}},
      {"openings", {{"floor_openings", {{{"storey", 1}, {"x", {2, 3}}, {"y", {2, 4}}}, {{"storey", 2}, {"x", {2, 4}}, {"y", {1, 3}}}}}}},
      {"walls on half a bay's 大引", {{"interior_sills", {{{"from", {4, 1}}, {"to", {4, 2}}}, {{"from", {7, 3}}, {"to", {7, 7}}}, {{"from", {4, 2}}, {"to", {7, 2}}}}}}},
      {"a brace in a wall across", {{"interior_sills", {{{"from", {4, 3}}, {"to", {8, 3}}}}}, {"braces", {{{"storey", 1}, {"from", {4, 3}}, {"to", {5, 3}}}, {{"storey", 1}, {"from", {7, 3}}, {"to", {8, 3}}}, {{"storey", 1}, {"from", {0, 0}}, {"to", {1, 0}}}}}}},
      {"lowered", {{"low_floors", {{{"x", {2, 5}}, {"y", {2, 5}}, {"drop", 150}}}}}},
      {"lowered by its beams", {{"low_floors", {{{"storey", 2}, {"x", {6, 8}}, {"y", {0, 2}}, {"drop", 60}, {"method", "beams"}}}}}},
      {"lowered between the beams", {{"low_floors", {{{"storey", 2}, {"x", {6, 8}}, {"y", {0, 2}}, {"drop", 60}, {"method", "hung"}}}}}},
      {"joistless", {{"first_floor_system", "joistless"}}},
  };
  for (const auto& [name, more] : cases)
    for (const char* outer : {"column_face", "centre"}) {
      SCOPED_TRACE(name + " " + outer);
      json inputs = {{"x_bays", 10}, {"y_bays", 8}, {"storeys", 2}, {"stock_length", 12000}, {"outer_beams", outer}};
      inputs.update(more);
      House was, h;
      json old = inputs;
      old["edge_joists"] = "on_line";
      was.make("generate_frame", {{"inputs", old}});
      h.make("generate_frame", {{"inputs", inputs}});
      if (name != "joistless") EXPECT_GT(was.loose().size(), 0u);
      EXPECT_EQ(joined(h.loose()), "");
      EXPECT_EQ(differ(was.places(false, false), h.places(false, false)), "");
      if (name == "joistless") EXPECT_EQ(differ(was.places(true, false), h.places(true, false)), "");
      EXPECT_LE(h.joistsInPosts(), was.joistsInPosts());
      EXPECT_EQ(h.joistsInJoists(), 0);
      const auto before = was.checks();
      for (const auto& [rule, n] : h.checks())
        if (rule.find(" fail") != std::string::npos) EXPECT_LE(n, before.count(rule) ? before.at(rule) : 0) << rule;
    }
}
