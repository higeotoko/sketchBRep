// Lane perf4 (docs/lanes/perf4.md): what the drawing set works out once is never a value of another state. Each result now
// kept (ひさし・軒等, the envelope's inputs, the building's outlines for the 見付面積, the guide's sections) and the set
// itself are checked against the same worked out afresh on a copy of the document (a copy keeps nothing), after an edit,
// after its undo and with a second document through the same cache; the sets of the three purposes made one after another
// through one cache as each made afresh; a set given no cache as the set with nothing kept.
#include <gtest/gtest.h>

#include <limits>
#include <nlohmann/json.hpp>
#include <sstream>
#include <string>

#include "sbr/ConstructionAssist.h"
#include "sbr/ConstructionGuide.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/EnvelopeInputs.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/PermitChanges.h"
#include "sbr/doc/Schedules.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910, FL1 = 600, FL2 = 3500, PLATE = 6200;

// Everything a set's sheets carry, as text (two sets are the same when this is).
std::string textOf(const DrawingSet& set) {
  std::ostringstream o;
  o.precision(17);
  for (std::size_t i = 0; i < set.sheets.size(); ++i) {
    const draw::Sheet& s = set.sheets[i];
    o << "#" << set.numbers[i] << "|" << set.names[i] << "|" << s.paper << "|" << s.scale << "|" << s.paperWidth << "x"
      << s.paperHeight << "|" << s.title << "|" << s.overflows << "\n";
    for (const auto& n : s.notes) o << "note " << n << "\n";
    for (const draw::Item& it : s.items) {
      o << static_cast<int>(it.kind) << " " << static_cast<int>(it.pen) << " " << it.closed << " " << it.text << " " << it.height
        << " " << it.angle << " " << it.hAlign << it.vAlign << " " << it.labelKey << " " << it.labelLine << it.byHand << " "
        << it.rgb << " " << it.width << " " << it.dash << " " << it.legend << " " << it.aside << " " << it.centre.X() << ","
        << it.centre.Y() << " " << it.radius << " " << it.start << " " << it.sweep << " " << it.imageWidth << "x" << it.imageHeight;
      for (const auto& p : it.points) o << " " << p.X() << "," << p.Y();
      for (const auto& h : it.holes)
        for (const auto& p : h) o << " h" << p.X() << "," << p.Y();
      o << "\n";
    }
  }
  for (const auto& n : set.notes) o << "set note " << n << "\n";
  return o.str();
}

// The results kept with the document, as text.
std::string keptText(const Document& d) {
  std::ostringstream o;
  o.precision(17);
  for (const bool sliding : {false, true})
    for (const OverhangCheck& c : overhangChecks(d, sliding))
      o << sliding << c.host << c.openingId << c.index << c.mark << "|" << c.verdict << "|" << c.problem << "|" << c.points << ","
        << c.covered << "," << c.meeting << "|" << c.depth << "," << c.height << "|" << c.over << "\n";
  o << envelopeInputsJson(d) << "\n";
  for (const bool alongX : {true, false})
    for (const auto& polygon : construction::windOutlines(d, alongX, FL1 + 1350, std::numeric_limits<double>::infinity())) {
      for (const auto& [h, z] : polygon) o << h << "," << z << " ";
      o << "\n";
    }
  // (without the count of the document's changes, which a copy has too)
  const auto assist = construction::structureAssist(d);
  o << (assist ? *assist : assist.error()) << "\n";
  return o.str();
}

struct House {
  Modeler m;
  api::CommandApi api{m};
  std::string south, partition, roof;
  json ok(const std::string& command, const json& args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 1200);
    return r.value("result", json::object());
  }
  // A 2-storey house of `bays` × 4 bays, a window in the south wall, an inside partition, a gable roof with eaves.
  explicit House(int bays = 6) {
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", FL1}}, {{"name", "2FL"}, {"elevation", FL2}}}}});
    south = ok("create_wall", {{"points", json::array({{0, 0}, {bays * M, 0}})}, {"type", "exterior_siding"}, {"base", FL1},
                               {"height", PLATE - FL1}})["ids"][0].get<std::string>();
    ok("create_wall", {{"points", json::array({{bays * M, 0}, {bays * M, 4 * M}, {0, 4 * M}, {0, 0}})}, {"type", "exterior_siding"},
                       {"base", FL1}, {"height", PLATE - FL1}});
    partition = ok("create_wall", {{"points", json::array({{3 * M, 0}, {3 * M, 4 * M}})}, {"type", "interior_board"}, {"base", FL1},
                                   {"height", FL2 - FL1}})["ids"][0].get<std::string>();
    ok("place_openings", {{"host", south}, {"face_normal", {0, -1, 0}}, {"at", {1.5 * M, 0, FL2 + 800 + 550}}, {"width", 1690}, {"height", 1100}});
    ok("create_room", {{"at", {1.5 * M, 2 * M}}, {"base", FL1}, {"name", "居間"}});
    roof = ok("create_roof", {{"outline", json::array({{0, 0}, {bays * M, 0}, {bays * M, 4 * M}, {0, 4 * M}})}, {"kind", "gable"},
                              {"height", PLATE}, {"pitch", 4}, {"eave", 600}, {"gable_eave", 450}, {"gable_sides", {1, 3}}})
               .at("id")
               .get<std::string>();
  }
  // As worked out afresh on a copy (twice: as made, and as kept).
  std::string kept(const char* when) {
    const Document fresh = m.document();
    const std::string expected = keptText(fresh);
    EXPECT_EQ(keptText(m.document()), expected) << when;
    EXPECT_EQ(keptText(m.document()), expected) << when << ", again";
    return expected;
  }
};

DrawingSetSpec purposeSpec(const char* purpose) {
  DrawingSetSpec spec;
  spec.title.date = "2026-12-22";
  spec.purpose = purpose;
  return spec;
}
// The set through `cache` (none: a cache of its own), checked against the one with nothing kept, made of a copy.
std::string setAsAfresh(const Document& document, const char* purpose, const std::shared_ptr<DrawingSetCache>& cache,
                        const std::string& when) {
  DrawingSetSpec spec = purposeSpec(purpose);
  spec.cache = cache;
  const auto made = drawingSet(document, spec);
  DrawingSetSpec afresh = purposeSpec(purpose);
  afresh.nothingKept = true;
  const Document copy = document;
  const auto expected = drawingSet(copy, afresh);
  EXPECT_TRUE(made && expected) << when;
  if (!made || !expected) return {};
  const std::string a = textOf(*made), b = textOf(*expected);
  EXPECT_FALSE(made->sheets.empty()) << when;
  EXPECT_TRUE(a == b) << when << " (" << purpose << "): another set than the one made afresh";
  return a;
}
bool hasSheet(const std::string& set, const std::string& name) { return set.find("|" + name) != std::string::npos; }
}  // namespace

TEST(Perf4, TheKeptResultsFollowAnEditItsUndoAndAreEachDocumentsOwn) {
  House h;
  const std::string first = h.kept("as made");
  // the roof hidden: no eave over the window, a lower outline
  h.ok("hide", {{"ids", {h.roof}}});
  const std::string noRoof = h.kept("the roof hidden");
  EXPECT_NE(noRoof, first);
  h.ok("undo");
  h.kept("the roof shown again");
  // a wall moved
  h.ok("move", {{"ids", {h.partition}}, {"vector", {M, 0, 0}}});
  h.kept("a partition moved");
  h.ok("undo");
  h.kept("the move undone");
  // a second document beside it, each asked in turn
  House other(8);
  const std::string second = other.kept("the second document");
  EXPECT_NE(second, first);
  other.ok("hide", {{"ids", {other.roof}}});
  other.kept("the second document changed");
  h.kept("the first one after the second one's change");
}

TEST(Perf4, TheGuidesSectionsAreOfTheOverridesGiven) {
  const auto patch = [](double width) {
    return json{{"source", {{"name", "試験"}, {"version", "1"}, {"date", "2026-12-22"}, {"url", "https://example.com/"}}},
                {"normative", "user"},
                {"sections", {{"entries", {{"TIMBER-105x105", {{"width", width}}}}}}}}
        .dump();
  };
  const json guide = json::parse(construction::guideData("timber", "{}"));
  ASSERT_TRUE(guide.at("sections").at("entries").contains("TIMBER-105x105")) << guide.at("sections").at("entries").dump().substr(0, 400);
  const double builtin = construction::section("TIMBER-105x105", "{}").width;
  // Two projects' overrides in turn, more of them than are kept, and the built-in guide between them.
  for (int round = 0; round < 2; ++round)
    for (int k = 0; k < 12; ++k) {
      EXPECT_DOUBLE_EQ(construction::section("TIMBER-105x105", patch(106 + k)).width, 106 + k);
      EXPECT_DOUBLE_EQ(construction::section("TIMBER-105x105", "{}").width, builtin);
    }
  // What cannot be read fails every time, not only the first.
  for (int k = 0; k < 2; ++k) {
    EXPECT_ANY_THROW(construction::section("TIMBER-105x105", "{\"unknown\":1}"));
    EXPECT_ANY_THROW(construction::section("no_such_section", "{}"));
  }
}

// A component definition put, changed or removed is a change of the document (what is kept of it is made again), and two
// copies of one document changed once each in their own way are two models (the drawing set's cache tells them apart).
TEST(Perf4, ADefinitionsChangeAndCopiesThatPartAreOtherStates) {
  Document d;
  const auto count = [](const Document& of) {
    return of.kept<std::string>("perf4:definitions", [&] {
      std::string names;
      for (const auto& def : of.definitions()) names += def.name + ";";
      return names;
    });
  };
  EXPECT_EQ(count(d), "");
  ComponentDefinition def;
  def.id = "d1";
  def.name = "窓";
  std::uint64_t stamp = d.modelStamp();
  d.putDefinition(def);
  EXPECT_EQ(count(d), "窓;");
  EXPECT_NE(d.modelStamp(), stamp);
  stamp = d.modelStamp();
  def.name = "戸";
  d.putDefinition(def);
  EXPECT_EQ(count(d), "戸;");
  EXPECT_NE(d.modelStamp(), stamp);
  stamp = d.modelStamp();

  Document a = d, b = d;
  EXPECT_EQ(a.modelStamp(), b.modelStamp()) << "a copy is the same model until one changes";
  def.name = "甲";
  a.putDefinition(def);
  def.name = "乙";
  b.putDefinition(def);
  EXPECT_NE(a.modelStamp(), b.modelStamp());
  EXPECT_EQ(count(a), "甲;");
  EXPECT_EQ(count(b), "乙;");
  EXPECT_EQ(count(d), "戸;");

  d.removeDefinition("d1");
  EXPECT_EQ(count(d), "");
  EXPECT_NE(d.modelStamp(), stamp);
}

// One cache for the three purposes, an edit, its undo and a second document: each set as made afresh. The 軽微な変更説明書
// is of the whole and the kept set only: the application set after the kept one has none, and the other way round.
TEST(Perf4, SetsThroughOneCacheAreTheSetsMadeAfresh) {
  House h;
  const auto cache = newDrawingSetCache();
  const std::string keep = setAsAfresh(h.m.document(), "keep", cache, "first");
  setAsAfresh(h.m.document(), "submit", cache, "after the kept set");
  EXPECT_EQ(setAsAfresh(h.m.document(), "keep", nullptr, "no cache given"), keep);

  // Frozen as permitted, then a partition moved: the kept set explains the change.
  h.ok("freeze_permit_set", {{"date", "2026-12-21"}, {"number", "第1号"}});
  h.ok("move", {{"ids", {h.partition}}, {"vector", {M, 0, 0}}});
  const draw::Table changes = permitChangeTable(h.m.document());
  ASSERT_FALSE(changes.rows.empty());
  EXPECT_TRUE(hasSheet(setAsAfresh(h.m.document(), "keep", cache, "changed"), changes.title));
  EXPECT_FALSE(hasSheet(setAsAfresh(h.m.document(), "submit", cache, "changed, after the kept set"), changes.title));
  EXPECT_TRUE(hasSheet(setAsAfresh(h.m.document(), "all", cache, "changed, after the application set"), changes.title));

  House other(8);
  EXPECT_NE(setAsAfresh(other.m.document(), "keep", cache, "a second document"), keep);
  h.ok("undo");
  setAsAfresh(h.m.document(), "submit", cache, "the move undone, after the second document");
  h.ok("undo");
  EXPECT_EQ(setAsAfresh(h.m.document(), "keep", cache, "as at first"), keep);
}
