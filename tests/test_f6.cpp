// Lane f6 (docs/lanes/f6.md, docs/428 §3 F6): the paper's layout finished by hand: every word has a key and can be moved,
// words are broken where the person says, the bent leader's angle and side are chosen, a drawing is moved on its paper
// and put in order on a shared one; all kept over saving and making the drawings again, each change one undo step, and
// nothing changes on a paper that was not touched. The house is of none of the examples' shapes (a U with a row of
// closets too small for their names, as lane layout's).
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <map>
#include <nlohmann/json.hpp>
#include <set>
#include <string>
#include <optional>
#include <vector>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/LabelEdits.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/NativeFormat.h"
#include "sbr/doc/Schedules.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {

constexpr double kPi = 3.14159265358979323846;

struct PaperByHand : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json call(const std::string& command, const json& args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, const json& args = json::object()) {
    const json r = call(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump();
    return r.value("result", json());
  }
  void SetUp() override {
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", -400}}, {{"name", "1FL"}, {"elevation", 0}}, {{"name", "2FL"}, {"elevation", 2800}}}}});
    ok("create_wall", {{"points", {{0, 0}, {2730, 0}, {2730, 3640}, {5460, 3640}, {5460, 0}, {8190, 0}, {8190, 6370}, {0, 6370}, {0, 0}}},
                       {"thickness", 120}, {"height", 2800}});
    ok("create_wall", {{"points", {{0, 5460}, {8190, 5460}}}, {"thickness", 105}, {"height", 2800}});
    for (const double x : {910.0, 1820.0, 2730.0, 3640.0})
      ok("create_wall", {{"points", {{x, 5460}, {x, 6370}}}, {"thickness", 105}, {"height", 2800}});
    for (int k = 0; k < 4; ++k) ok("create_room", {{"at", {455 + 910 * k, 5915}}, {"name", "物入" + std::to_string(k + 1)}});
    ok("create_room", {{"at", {6800, 3000}}, {"name", "居間"}});
    ok("create_roof", {{"outline", {{0, 0}, {8190, 0}, {8190, 6370}, {0, 6370}}}, {"base", 2800}, {"pitch", 4}, {"eave", 455}});
  }
  DrawingSet set(bool combine = false) {
    DrawingSetSpec spec;
    spec.combineViews = combine;
    const auto made = drawingSet(m.document(), spec);
    EXPECT_TRUE(made) << (made ? "" : made.error());
    return made ? *made : DrawingSet{};
  }
  static const draw::Sheet* sheetNamed(const DrawingSet& s, const std::string& part) {
    for (std::size_t i = 0; i < s.names.size(); ++i)
      if (s.names[i].find(part) != std::string::npos) return &s.sheets[i];
    return nullptr;
  }
  // The words of a sheet by key (the first line of broken words).
  static std::map<std::string, const draw::Item*> words(const draw::Sheet& sheet) {
    std::map<std::string, const draw::Item*> out;
    for (const draw::Item& i : sheet.items)
      if (i.kind == draw::Item::Kind::Text && !i.labelKey.empty() && i.labelLine == 0) out.emplace(i.labelKey, &i);
    return out;
  }
  static std::string kindOf(const std::string& key) { return labelKeyKind(key); }
};

}  // namespace

TEST_F(PaperByHand, EveryWordHasAKeyAndAnUntouchedPaperIsAsItWas) {
  const DrawingSet made = set();
  ASSERT_FALSE(made.sheets.empty());
  std::set<std::string> kinds;
  for (std::size_t s = 0; s < made.sheets.size(); ++s) {
    std::set<std::string> keys;
    for (const draw::Item& i : made.sheets[s].items) {
      EXPECT_FALSE(i.byHand) << made.names[s];
      if (i.kind != draw::Item::Kind::Text || i.text.empty()) continue;
      EXPECT_FALSE(i.labelKey.empty()) << made.names[s] << ": 「" << i.text << "」 has no key";
      EXPECT_TRUE(keys.insert(i.labelKey).second) << made.names[s] << ": two words with the key " << i.labelKey;
      kinds.insert(kindOf(i.labelKey));
    }
  }
  // The drawing's own words, the paper's notes and captions, the tables' cells, the drawings themselves.
  for (const char* kind : {"text", "note", "cell", "view", "dimension"}) EXPECT_TRUE(kinds.count(kind)) << kind;
}

TEST_F(PaperByHand, AnyWordIsMovedAndStaysOverSavingAndMakingAgain) {
  const DrawingSet before = set();
  const draw::Sheet* plan = sheetNamed(before, "1FL 平面図");
  ASSERT_NE(plan, nullptr);
  // A word of the drawing that had no key before this lane (kind text), a note of the paper and a table's cell.
  std::vector<std::string> moved;
  for (const char* kind : {"text", "note"})
    for (const auto& [key, item] : words(*plan))
      if (kindOf(key) == kind && item->pen != draw::Pen::TitleBlock) {
        moved.push_back(key);
        break;
      }
  ASSERT_EQ(moved.size(), 2u);
  const auto was = words(*plan);
  const double s = plan->scale;
  ok("set_label_position", {{"key", moved[0]}, {"offset", {12.0, -8.0}}});
  ok("set_label_position", {{"key", moved[1]}, {"by", {-5.0, 3.0}}});
  const auto check = [&](const Document& document) {
    DrawingSetSpec spec;
    const auto made = drawingSet(document, spec);
    ASSERT_TRUE(made);
    const draw::Sheet* again = sheetNamed(*made, "1FL 平面図");
    ASSERT_NE(again, nullptr);
    const auto now = words(*again);
    ASSERT_TRUE(now.count(moved[0]) && now.count(moved[1]));
    EXPECT_NEAR(now.at(moved[0])->points.front().X() - was.at(moved[0])->points.front().X(), 12.0 * s, 1e-6);
    EXPECT_NEAR(now.at(moved[0])->points.front().Y() - was.at(moved[0])->points.front().Y(), -8.0 * s, 1e-6);
    EXPECT_NEAR(now.at(moved[1])->points.front().X() - was.at(moved[1])->points.front().X(), -5.0 * s, 1e-6);
    EXPECT_NEAR(now.at(moved[1])->points.front().Y() - was.at(moved[1])->points.front().Y(), 3.0 * s, 1e-6);
    EXPECT_TRUE(now.at(moved[0])->byHand);
    // Only those two moved: every other word is where it was (the drawing is not laid out again round them).
    for (const auto& [key, item] : was) {
      if (key == moved[0] || key == moved[1]) continue;
      ASSERT_TRUE(now.count(key)) << key;
      EXPECT_LT(now.at(key)->points.front().Distance(item->points.front()), 1e-6) << key;
      EXPECT_FALSE(now.at(key)->byHand) << key;
    }
  };
  check(m.document());
  // Saved and read again.
  Document again;
  ASSERT_TRUE(deserializeDocument(serializeDocument(m.document()), again));
  check(again);
  // The AI's list says which are by hand; one of them back to automatic; one undo step each.
  const json listed = ok("drawing_labels", {{"sheet", "1FL 平面図"}, {"by_hand", true}});
  ASSERT_EQ(listed["sheets"].size(), 1u);
  EXPECT_EQ(listed["sheets"][0]["by_hand"], 2);
  EXPECT_EQ(listed["sheets"][0]["labels"].size(), 2u);
  ok("set_label_position", {{"key", moved[1]}, {"auto", true}});
  EXPECT_EQ(labelsByHand(m.document()).size(), 1u);
  ASSERT_TRUE(m.undo());
  EXPECT_EQ(labelsByHand(m.document()).size(), 2u);
  ok("set_label_position", {{"keys", moved}});
  EXPECT_TRUE(labelsByHand(m.document()).empty());
  ASSERT_TRUE(m.undo());
  EXPECT_EQ(labelsByHand(m.document()).size(), 2u);
}

TEST_F(PaperByHand, WordsAreBrokenWhereThePersonSays) {
  const DrawingSet before = set();
  const draw::Sheet* plan = sheetNamed(before, "1FL 平面図");
  ASSERT_NE(plan, nullptr);
  // The longest note of the paper (several characters).
  std::string key;
  const draw::Item* note = nullptr;
  for (const auto& [k, item] : words(*plan))
    if (kindOf(k) == "note" && (!note || item->text.size() > note->text.size())) key = k, note = item;
  ASSERT_NE(note, nullptr);
  const std::string text = note->text;
  ASSERT_GE(text.size(), 9u);
  // After its second character (UTF-8: whole characters).
  std::size_t cut = 0;
  for (int n = 0; n < 2; ++n) {
    ++cut;
    while (cut < text.size() && (static_cast<unsigned char>(text[cut]) & 0xC0) == 0x80) ++cut;
  }
  const std::string broken = text.substr(0, cut) + "\n" + text.substr(cut);
  // Other words are refused: the drawing says what the model says.
  json refused = call("set_label_position", {{"key", key}, {"text", "ちがう字"}});
  EXPECT_FALSE(refused.value("ok", false));
  refused = call("set_label_position", {{"key", key}, {"text", text + "\n"}});
  EXPECT_FALSE(refused.value("ok", false));
  EXPECT_TRUE(labelsByHand(m.document()).empty());
  ok("set_label_position", {{"key", key}, {"text", broken}});
  {
    Document again;
    ASSERT_TRUE(deserializeDocument(serializeDocument(m.document()), again));
    const auto made = drawingSet(again, DrawingSetSpec{});
    ASSERT_TRUE(made);
    const draw::Sheet* now = sheetNamed(*made, "1FL 平面図");
    ASSERT_NE(now, nullptr);
    std::vector<const draw::Item*> lines;
    for (const draw::Item& i : now->items)
      if (i.labelKey == key) lines.push_back(&i);
    ASSERT_EQ(lines.size(), 2u);
    EXPECT_EQ(lines[0]->text, text.substr(0, cut));
    EXPECT_EQ(lines[1]->text, text.substr(cut));
    EXPECT_EQ(lines[1]->labelLine, 1);
    EXPECT_TRUE(lines[0]->byHand);
    // One under the other, 1.4 heights apart, starting at the same place across.
    EXPECT_NEAR(lines[0]->points.front().X(), lines[1]->points.front().X(), 1e-6);
    EXPECT_NEAR(lines[0]->points.front().Y() - lines[1]->points.front().Y(), 1.4 * note->height * now->scale, 1e-6);
    for (const draw::Item& i : now->items) EXPECT_EQ(i.text.find('\n'), std::string::npos);
  }
  const json listed = ok("drawing_labels", {{"sheet", "1FL 平面図"}, {"by_hand", true}});
  ASSERT_EQ(listed["sheets"][0]["labels"].size(), 1u);
  EXPECT_EQ(listed["sheets"][0]["labels"][0]["text"], broken);
  // Unbroken again; one undo step brings the break back.
  ok("set_label_position", {{"key", key}, {"text", nullptr}});
  EXPECT_TRUE(labelsByHand(m.document()).empty());
  ASSERT_TRUE(m.undo());
  EXPECT_EQ(labelsByHand(m.document()).size(), 1u);
}

TEST_F(PaperByHand, TheBentLeadersAngleAndSideAreChosen) {
  const DrawingSet before = set();
  const draw::Sheet* plan = sheetNamed(before, "1FL 平面図");
  ASSERT_NE(plan, nullptr);
  // A closet's name, laid out of its room with a bent leader (lane layout; lane drawlabels D-28: close by, not
  // necessarily in the margin's column).
  std::string key;
  const draw::Item* name = nullptr;
  for (const auto& [k, item] : words(*plan))
    if (!name && item->text.find("物入") != std::string::npos && item->labelAnchor.Distance(item->points.front()) > 2.0 * plan->scale)
      key = k, name = item;
  ASSERT_NE(name, nullptr) << "no closet's name led out of its room";
  const gp_Pnt2d point = name->labelAnchor;
  const double s = plan->scale;
  // The slanted part of the leader from the point named: its angle from the horizontal, in degrees.
  const auto slant = [&](const draw::Sheet& sheet, const gp_Pnt2d& from) -> std::optional<std::pair<double, double>> {
    for (const draw::Item& i : sheet.items)
      if (i.kind == draw::Item::Kind::Line && i.pen == draw::Pen::Text && i.points.size() == 2)
        for (int e = 0; e < 2; ++e)
          if (i.points[e].Distance(from) < 0.5 * s) {
            const gp_Pnt2d& other = i.points[1 - e];
            if (other.Distance(from) < 1e-6) continue;
            return std::make_pair(std::atan2(std::abs(other.Y() - from.Y()), std::abs(other.X() - from.X())) * 180.0 / kPi,
                                  other.X() - from.X());
          }
    return std::nullopt;
  };
  // Put 20 mm up and 70 mm to the right of its point by hand (room for a slant of 30 degrees), the leader at 30 degrees.
  ok("set_label_position", {{"key", key}, {"offset", {70.0, 20.0}}, {"angle", 30}});
  EXPECT_FALSE(call("set_label_position", {{"key", key}, {"angle", 40}}).value("ok", false));  // not on offer
  {
    const DrawingSet made = set();
    const draw::Sheet* now = sheetNamed(made, "1FL 平面図");
    ASSERT_NE(now, nullptr);
    const auto found = words(*now);
    ASSERT_TRUE(found.count(key));
    const gp_Pnt2d anchor = found.at(key)->labelAnchor;
    EXPECT_NEAR(found.at(key)->points.front().X() - anchor.X(), 70.0 * s, 1e-6);
    const auto line = slant(*now, anchor);
    ASSERT_TRUE(line.has_value());
    EXPECT_NEAR(line->first, 30.0, 0.5);
    EXPECT_GT(line->second, 0.0);  // towards the words, on the right
  }
  // Out of the words' right end (away from the point): the slant runs on past the words, the straight part comes back.
  ok("set_label_position", {{"key", key}, {"angle", nullptr}, {"side", "right"}});
  {
    const DrawingSet made = set();
    const draw::Sheet* now = sheetNamed(made, "1FL 平面図");
    const auto found = words(*now);
    const draw::Item* word = found.at(key);
    bool fromRightEnd = false;
    for (const draw::Item& i : now->items)
      if (i.kind == draw::Item::Kind::Line && i.pen == draw::Pen::Text && i.points.size() == 2 && i.byHand)
        for (const gp_Pnt2d& p : i.points)
          fromRightEnd = fromRightEnd || (p.X() > word->points.front().X() && std::abs(p.Y() - word->points.front().Y()) < 1e-6);
    EXPECT_TRUE(fromRightEnd);
  }
  // No leader at all.
  ok("set_label_position", {{"key", key}, {"side", nullptr}, {"leader", "off"}});
  {
    const DrawingSet made = set();
    const draw::Sheet* now = sheetNamed(made, "1FL 平面図");
    const auto found = words(*now);
    EXPECT_FALSE(slant(*now, found.at(key)->labelAnchor).has_value());
    // Saved and read again: all of it kept.
    Document again;
    ASSERT_TRUE(deserializeDocument(serializeDocument(m.document()), again));
    const auto edits = labelEditsOf(again);
    ASSERT_TRUE(edits.count(key));
    EXPECT_EQ(edits.at(key).leader, 2);
    EXPECT_EQ(labelPlacementsOf(again).count(key), 1u);
  }
  // A word of the drawing with no leader of its own gets one when asked (from where it was written).
  std::string plain;
  for (const auto& [k, item] : words(*plan))
    if (kindOf(k) == "text" && plain.empty()) plain = k;
  ASSERT_FALSE(plain.empty());
  ok("set_label_position", {{"key", plain}, {"offset", {25.0, 15.0}}, {"leader", "on"}});
  {
    const DrawingSet made = set();
    const draw::Sheet* now = sheetNamed(made, "1FL 平面図");
    const auto found = words(*now);
    EXPECT_TRUE(slant(*now, found.at(plain)->labelAnchor).has_value());
  }
  (void)point;
}

TEST_F(PaperByHand, ADrawingIsMovedOnItsPaperAndPutInOrder) {
  const DrawingSet before = set();
  const draw::Sheet* plan = sheetNamed(before, "1FL 平面図");
  ASSERT_NE(plan, nullptr);
  std::string key;
  for (const auto& [k, item] : words(*plan))
    if (kindOf(k) == "view") key = k;
  ASSERT_FALSE(key.empty());
  const auto was = words(*plan);
  const double s = plan->scale;
  ok("set_label_position", {{"key", key}, {"offset", {-15.0, 10.0}}});
  {
    const DrawingSet made = set();
    const draw::Sheet* now = sheetNamed(made, "1FL 平面図");
    ASSERT_NE(now, nullptr);
    EXPECT_EQ(now->paper, plan->paper);
    int drawing = 0, paper = 0;
    for (const auto& [k, item] : words(*now)) {
      ASSERT_TRUE(was.count(k)) << k;
      const gp_Vec2d by(was.at(k)->points.front(), item->points.front());
      const std::string kind = kindOf(k);
      if (kind == "note" || kind == "cell") {  // the paper's own words stay
        EXPECT_LT(by.Magnitude(), 1e-6) << k;
        ++paper;
      } else {  // the drawing's go with it
        EXPECT_NEAR(by.X(), -15.0 * s, 1e-6) << k;
        EXPECT_NEAR(by.Y(), 10.0 * s, 1e-6) << k;
        ++drawing;
      }
    }
    EXPECT_GT(drawing, 5);
    EXPECT_GT(paper, 3);
  }
  ASSERT_TRUE(m.undo());
  // On a shared sheet (the storeys' plans side by side): the second drawing put first.
  const DrawingSet shared = set(true);
  const draw::Sheet* both = nullptr;
  for (const draw::Sheet& sheet : shared.sheets) {
    int views = 0;
    for (const auto& [k, item] : words(sheet)) views += kindOf(k) == "view" ? 1 : 0;
    if (views >= 2 && !both) both = &sheet;
  }
  ASSERT_NE(both, nullptr) << "no sheet with two drawings";
  // In the order they are read: the two plans side by side, from the left. (Lane drawfix2: not by the captions' rows: the
  // upper storey's plan, the roof seen from above, is not as tall as the ground floor's, and its caption under it stood
  // higher in the same row.)
  const auto reading = [&](const draw::Sheet& sheet) {
    std::vector<std::pair<std::pair<double, double>, std::string>> captions;
    for (const auto& [k, item] : words(sheet))
      if (kindOf(k) == "view") captions.push_back({{0.0, item->points.front().X()}, k});
    std::sort(captions.begin(), captions.end());
    std::vector<std::string> keys;
    for (const auto& c : captions) keys.push_back(c.second);
    return keys;
  };
  const std::string second = reading(*both)[1];
  ok("set_label_position", {{"key", second}, {"order", 1}});
  {
    const DrawingSet made = set(true);
    const draw::Sheet* now = nullptr;
    for (const draw::Sheet& sheet : made.sheets)
      if (words(sheet).count(second)) now = &sheet;
    ASSERT_NE(now, nullptr);
    EXPECT_EQ(reading(*now).front(), second);
  }
}

// The drawing set made again after the papers' hand work changed gives the views as they were (not computed again),
// and says the same as a set made from nothing; a change to the model makes them anew.
TEST_F(PaperByHand, TheViewsAreKeptWhileOnlyThePapersChange) {
  DrawingSetSpec kept;
  kept.cache = newDrawingSetCache();
  const auto describe = [](const DrawingSet& s) {
    std::vector<std::string> out;
    for (std::size_t i = 0; i < s.sheets.size(); ++i)
      for (const draw::Item& item : s.sheets[i].items) {
        std::string line = s.names[i] + "/" + std::to_string(static_cast<int>(item.kind)) + "/" + item.text + "/" + item.labelKey;
        for (const gp_Pnt2d& p : item.points) line += "/" + std::to_string(std::llround(p.X())) + "," + std::to_string(std::llround(p.Y()));
        out.push_back(std::move(line));
      }
    return out;
  };
  const std::uint64_t stamp = m.document().modelStamp();
  const auto first = drawingSet(m.document(), kept);
  ASSERT_TRUE(first);
  EXPECT_EQ(describe(*first), describe(set()));
  // A word moved by hand: the model's stamp stays, and the set made with the kept views is the set made from nothing.
  const draw::Sheet* plan = sheetNamed(*first, "1FL 平面図");
  ASSERT_NE(plan, nullptr);
  std::string key;
  for (const auto& [k, item] : words(*plan))
    if (kindOf(k) == "text" && key.empty()) key = k;
  ok("set_label_position", {{"key", key}, {"offset", {9.0, 4.0}}});
  EXPECT_EQ(m.document().modelStamp(), stamp);
  const auto second = drawingSet(m.document(), kept);
  ASSERT_TRUE(second);
  EXPECT_EQ(describe(*second), describe(set()));
  EXPECT_NE(describe(*second), describe(*first));
  ASSERT_TRUE(m.undo());
  EXPECT_EQ(m.document().modelStamp(), stamp);
  // The model changed (a wall more): the set made with the same cache is the set made from nothing, not the old one.
  ok("create_wall", {{"points", {{6000, 1000}, {7500, 1000}}}, {"thickness", 105}, {"height", 2800}});
  EXPECT_NE(m.document().modelStamp(), stamp);
  const auto third = drawingSet(m.document(), kept);
  ASSERT_TRUE(third);
  EXPECT_EQ(describe(*third), describe(set()));
  EXPECT_NE(describe(*third), describe(*first));
}
