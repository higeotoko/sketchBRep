// Lane perfdrawings2 (docs/lanes/perfdrawings2.md): the drawing set made again after a small change makes only what
// changed (the hidden lines and cuts of the same bodies, the papers of the same views and tables are the ones kept), and
// what it gives is the set made afresh, sheet by sheet, item by item.
//  - Always: a small house with a timber frame, through the changes (nothing, a beam moved, a room renamed, a sheet's
//    scale, the drawings' pen, a word moved by hand, undo).
//  - Measurement (SBR_PERFDRAWINGS2_FILES="a.sbr;b.sbr", copies of the examples): the same changes on each, the seconds
//    before and after, every sheet checked against the set made afresh (SBR_PERFDRAWINGS2_COMPARE=0: not checked).
//    SBR_PERFDRAWINGS2_DUMP=<folder>: the set made afresh written as text there (to compare two builds).
#include <gtest/gtest.h>

#include <Bnd_Box.hxx>

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <nlohmann/json.hpp>
#include <optional>
#include <sstream>
#include <string>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
// The set made afresh: no view, cut or paper of it given again, even within it (lane perf4).
Result<DrawingSet> afreshSet(const Document& document, DrawingSetSpec spec) {
  spec.nothingKept = true;
  return drawingSet(document, spec);
}

// Everything a sheet carries, as text (two sheets are the same when this is).
std::string textOf(const DrawingSet& set, std::size_t i) {
  std::ostringstream o;
  o.precision(17);
  const draw::Sheet& s = set.sheets[i];
  o << "#" << set.numbers[i] << "|" << set.names[i] << "|" << s.paper << "|" << s.scale << "|" << s.paperWidth << "x"
    << s.paperHeight << "|" << s.title << "|" << s.overflows << "\n";
  for (const auto& n : s.notes) o << "note " << n << "\n";
  for (const int p : s.hatchPatterns) o << "hatch " << p << "\n";
  for (const auto& p : s.symbols) o << "symbol " << p << "\n";
  for (const draw::Item& it : s.items) {
    o << static_cast<int>(it.kind) << " " << static_cast<int>(it.pen) << " " << it.closed << " " << it.text << " " << it.height
      << " " << it.angle << " " << it.hAlign << it.vAlign << " " << it.labelKey << " " << it.labelLine << it.byHand << " "
      << it.rgb << " " << it.width << " " << it.dash << " " << it.legend << " " << it.aside << " " << it.centre.X() << ","
      << it.centre.Y() << " " << it.radius << " " << it.start << " " << it.sweep << " " << it.imageWidth << "x" << it.imageHeight
      << " " << it.labelAnchor.X() << "," << it.labelAnchor.Y() << " " << (it.rgba ? it.rgba->size() : 0);
    for (const auto& p : it.points) o << " " << p.X() << "," << p.Y();
    for (const auto& h : it.holes) {
      o << " h";
      for (const auto& p : h) o << " " << p.X() << "," << p.Y();
    }
    o << "\n";
  }
  return o.str();
}
std::string textOf(const DrawingSet& set) {
  std::string out;
  for (std::size_t i = 0; i < set.sheets.size(); ++i) out += textOf(set, i);
  for (const auto& n : set.notes) out += "set note " + n + "\n";
  return out;
}
// The sheets of `a` that are not as in `b` (by number and name), and how many there are.
std::string differences(const DrawingSet& a, const DrawingSet& b) {
  std::string out;
  if (a.sheets.size() != b.sheets.size()) out += std::to_string(a.sheets.size()) + " sheets, not " + std::to_string(b.sheets.size()) + "; ";
  for (std::size_t i = 0; i < a.sheets.size() && i < b.sheets.size(); ++i)
    if (textOf(a, i) != textOf(b, i)) out += a.numbers[i] + " " + a.names[i] + "; ";
  if (a.notes != b.notes) out += "the set's notes; ";
  return out;
}

double seconds(const std::chrono::steady_clock::time_point& since) {
  return std::chrono::duration<double>(std::chrono::steady_clock::now() - since).count();
}

struct Changes {
  Modeler m;
  api::CommandApi api{m};
  json call(const std::string& command, const json& args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, const json& args = json::object()) {
    const json r = call(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 400);
    return r.value("result", json());
  }
  const Object* firstOf(const std::vector<std::string>& kinds) const {
    for (const std::string& kind : kinds)
      for (const Object& o : m.document().objects()) {
        const auto k = o.attributes.find("kind");
        if (k != o.attributes.end() && k->second == kind && !o.shape.IsNull() && m.document().isVisible(o.id)) return &o;
      }
    return nullptr;
  }
};

}  // namespace

TEST(PerfDrawings2, Profile) {
  const char* files = std::getenv("SBR_PERFDRAWINGS2_FILES");
  if (!files) GTEST_SKIP() << "SBR_PERFDRAWINGS2_FILES not given";
  const char* dump = std::getenv("SBR_PERFDRAWINGS2_DUMP");
  std::stringstream in(files);
  std::string path;
  int n = 0;
  while (std::getline(in, path, ';')) {
    Changes c;
    c.ok("open", {{"path", path}});
    DrawingSetSpec spec;
    spec.title.date = "2026-12-11";
    const auto t0 = std::chrono::steady_clock::now();
    const auto set = afreshSet(c.m.document(), spec);
    ASSERT_TRUE(set) << set.error();
    std::fprintf(stderr, "SET|%s|%zu sheets|%.1f s\n", path.c_str(), set->sheets.size(), seconds(t0));
    if (dump) {
      std::ofstream out(std::string(dump) + "/set" + std::to_string(++n) + ".txt", std::ios::binary);
      out << textOf(*set);
    }
  }
}

namespace {

// The seconds of a step and what was made / given again in it.
struct Step {
  double cached = 0, afresh = 0;
  draw::DrawingsKept made;
  std::string differs;
  std::size_t sheets = 0;
};
draw::DrawingsKept minus(const draw::DrawingsKept& a, const draw::DrawingsKept& b) {
  return {a.viewsMade - b.viewsMade,           a.viewsKept - b.viewsKept,     a.hiddenLinesMade - b.hiddenLinesMade,
          a.hiddenLinesKept - b.hiddenLinesKept, a.cutsMade - b.cutsMade,     a.cutsKept - b.cutsKept,
          a.papersMade - b.papersMade,         a.papersKept - b.papersKept};
}

struct Through : Changes {
  std::shared_ptr<DrawingSetCache> cache = newDrawingSetCache();
  DrawingSetSpec spec;
  bool compare = true;
  std::optional<DrawingSet> last;
  Through() { spec.title.date = "2026-12-11"; }
  // The set made through the cache (timed, with what was made for it), checked against the set made afresh.
  Step step() {
    Step out;
    DrawingSetSpec cached = spec;
    cached.cache = cache;
    const draw::DrawingsKept before = drawingSetKept(cache, m.document(), cached);
    auto t = std::chrono::steady_clock::now();
    const auto a = drawingSet(m.document(), cached);
    out.cached = seconds(t);
    EXPECT_TRUE(a) << a.error();
    if (!a) return out;
    out.made = minus(drawingSetKept(cache, m.document(), cached), before);
    out.sheets = a->sheets.size();
    last = *a;
    if (compare) {
      t = std::chrono::steady_clock::now();
      const auto b = afreshSet(m.document(), spec);
      out.afresh = seconds(t);
      EXPECT_TRUE(b) << b.error();
      if (b) out.differs = differences(*a, *b);
    }
    return out;
  }
  std::string sheetNamed(const std::string& part) const {
    if (last)
      for (const std::string& name : last->names)
        if (name.find(part) != std::string::npos) return name;
    return {};
  }
  // A word of a plan that can be moved by hand (its key).
  std::string movableWord() const {
    if (!last) return {};
    for (std::size_t i = 0; i < last->sheets.size(); ++i) {
      if (last->names[i].find("平面図") == std::string::npos) continue;
      for (const char* kind : {"|room|", "|mark|", "|level|", "|dimension|", "|"})
        for (const draw::Item& item : last->sheets[i].items)
          if (item.kind == draw::Item::Kind::Text && item.labelLine == 0 && item.labelKey.find(kind) != std::string::npos &&
              item.labelKey.find("|view|") == std::string::npos)
            return item.labelKey;
    }
    return {};
  }
};

struct PerfDrawings2House : Through, testing::Test {
  std::string beam;
  void SetUp() override {
    // A small house: its walls, two rooms and a beam over them on the floor framing's tag (left out of the plans).
    ASSERT_TRUE(m.setLevels({{"", "GL", 0}, {"", "1FL", 500}}));
    ok("create_wall", {{"points", {{0, 0}, {7280, 0}, {7280, 5460}, {0, 5460}, {0, 0}}}, {"thickness", 120}, {"height", 2800}, {"base", 500}});
    ok("create_wall", {{"points", {{3640, 0}, {3640, 5460}}}, {"thickness", 105}, {"height", 2800}, {"base", 500}});
    ok("create_room", {{"at", {1800, 2700}}, {"base", 500}, {"name", "居間"}});
    ok("create_room", {{"at", {5400, 2700}}, {"base", 500}, {"name", "寝室"}});
    beam = ok("create_member", {{"section", {{"kind", "rectangle"}, {"width", 120}, {"depth", 240}}},
                                {"start", {0, 2730, 3200}},
                                {"end", {7280, 2730, 3200}},
                                {"role", "beam"}})["id"].get<std::string>();
    ok("set_tag", {{"id", beam}, {"tag", "2階床組"}});
  }
};

}  // namespace

TEST_F(PerfDrawings2House, OnlyWhatChangedIsMadeAndTheSetIsAsMadeAfresh) {
  Step s = step();
  EXPECT_EQ(s.differs, "") << "first";
  EXPECT_GT(s.made.hiddenLinesMade, 0);
  EXPECT_GT(s.made.viewsKept, 0) << "a drawing asked for twice in one set (to choose its paper, then with its number) is made once";
  const int views = s.made.viewsMade, hiddenLines = s.made.hiddenLinesMade;

  s = step();
  EXPECT_EQ(s.differs, "") << "nothing changed";
  EXPECT_EQ(s.made.viewsMade + s.made.viewsKept + s.made.papersMade + s.made.papersKept, 0) << "the set as it was";

  // A beam moved 10 mm: the plans (which do not see it) keep their hidden lines; the drawings that see it make theirs
  // again.
  ok("move", {{"ids", {beam}}, {"vector", {0, 0, 10}}});
  s = step();
  EXPECT_EQ(s.differs, "") << "a beam moved";
  EXPECT_GT(s.made.hiddenLinesMade, 0);
  EXPECT_LT(s.made.hiddenLinesMade, hiddenLines);
  EXPECT_GT(s.made.hiddenLinesKept, 0);
  EXPECT_GT(s.made.papersKept, 0);
  // Undone and done again: the bodies as they were a moment ago, their hidden lines still kept.
  ok("undo");
  s = step();
  EXPECT_EQ(s.differs, "") << "the beam back";
  EXPECT_EQ(s.made.hiddenLinesMade, 0);
  ok("redo");
  s = step();
  EXPECT_EQ(s.differs, "") << "the beam moved again";
  EXPECT_EQ(s.made.hiddenLinesMade, 0);

  // A room renamed: no body changed, so no hidden lines are worked out; the papers that name the room are laid out again.
  const Object* room = firstOf({"room"});
  ASSERT_TRUE(room);
  ok("rename", {{"id", room->id}, {"name", "食堂"}});
  s = step();
  EXPECT_EQ(s.differs, "") << "a room renamed";
  EXPECT_EQ(s.made.hiddenLinesMade, 0);
  EXPECT_GT(s.made.papersMade, 0);
  EXPECT_GT(s.made.papersKept, 0);

  // One sheet's scale: that drawing alone is made again (to choose its paper, and with its number).
  const std::string plan = sheetNamed("平面図");
  ASSERT_FALSE(plan.empty());
  ok("set_sheet_scales", {{"scales", {{plan, 50}}}});
  s = step();
  EXPECT_EQ(s.differs, "") << "a sheet's scale";
  EXPECT_EQ(s.made.hiddenLinesMade, 0);
  EXPECT_GE(s.made.viewsMade, 1);
  EXPECT_LE(s.made.viewsMade, 3);
  EXPECT_LT(s.made.viewsMade, views);

  // The drawings' pen (the 断熱ライン): the views are made again (they read the drawing style), their hidden lines kept.
  ok("set_drawing_pen", {{"line", "insulation"}, {"color", "#e60012"}, {"width", 0.7}});
  s = step();
  EXPECT_EQ(s.differs, "") << "the drawings' pen";
  EXPECT_EQ(s.made.hiddenLinesMade, 0);

  // A word moved by hand: no view is made; the papers are laid out with it.
  const std::string word = movableWord();
  ASSERT_FALSE(word.empty());
  ok("set_label_position", {{"key", word}, {"by", {6, 4}}});
  s = step();
  EXPECT_EQ(s.differs, "") << "a word moved by hand";
  EXPECT_EQ(s.made.viewsMade, 0);
  EXPECT_EQ(s.made.hiddenLinesMade, 0);

  // Back through it all: each state's set as made afresh.
  for (const char* when : {"word undone", "pen undone", "scale undone", "name undone", "beam undone"}) {
    ok("undo");
    s = step();
    EXPECT_EQ(s.differs, "") << when;
  }
}

// One sheet asked for alone (drawingSetSheet) is the sheet of the whole set, by its name and by its number.
TEST_F(PerfDrawings2House, ASheetAskedForAloneIsTheSetsSheet) {
  const auto textOfOne = [](const DrawingSetSheet& one) {
    DrawingSet s;
    s.sheets = {one.sheet};
    s.numbers = {one.number};
    s.names = {one.name};
    return textOf(s, 0);
  };
  const auto whole = afreshSet(m.document(), spec);
  ASSERT_TRUE(whole) << whole.error();
  int alone = 0;
  for (std::size_t i = 0; i < whole->sheets.size(); ++i) {
    const auto one = drawingSetSheet(m.document(), spec, whole->names[i]);
    ASSERT_TRUE(one) << whole->names[i] << ": " << one.error();
    EXPECT_EQ(one->number, whole->numbers[i]) << whole->names[i];
    EXPECT_EQ(textOfOne(*one), textOf(*whole, i)) << whole->names[i];
    alone += one->whole ? 0 : 1;
  }
  EXPECT_GT(alone, 3) << "the drawings (the site plan apart: no site here) were given without the whole set";
  EXPECT_LT(alone, static_cast<int>(whole->sheets.size())) << "the cover and the list are of all the sheets";
  // By its place (1, 2, ...): from the whole set.
  const auto second = drawingSetSheet(m.document(), spec, "2");
  ASSERT_TRUE(second);
  EXPECT_TRUE(second->whole);
  EXPECT_EQ(second->name, whole->names[1]);
  EXPECT_FALSE(drawingSetSheet(m.document(), spec, "Z-99"));
  EXPECT_FALSE(drawingSetSheet(m.document(), spec, "無い図"));

  // Through a cache, after the model changed: by its number (the name it had in the set made before), with what the
  // views and papers kept; a number with no set before is given from the whole set.
  const Object* room = firstOf({"room"});
  ASSERT_TRUE(room);
  for (const char* part : {"平面図", "南立面図", "A-A 断面図", "室"}) {
    std::size_t at = whole->names.size();
    for (std::size_t i = 0; i < whole->names.size() && at == whole->names.size(); ++i)
      if (whole->names[i].find(part) != std::string::npos) at = i;
    if (at == whole->names.size()) continue;
    DrawingSetSpec cached = spec;
    cached.cache = newDrawingSetCache();
    ASSERT_TRUE(drawingSet(m.document(), cached));
    ok("rename", {{"id", room->id}, {"name", "食堂"}});
    const auto changed = afreshSet(m.document(), spec);
    ASSERT_TRUE(changed);
    ASSERT_EQ(changed->names[at], whole->names[at]);
    const auto one = drawingSetSheet(m.document(), cached, whole->numbers[at]);
    ASSERT_TRUE(one) << part << ": " << one.error();
    EXPECT_EQ(one->number, changed->numbers[at]) << part;
    EXPECT_EQ(textOfOne(*one), textOf(*changed, at)) << part;
    // And the whole set made after it through the same cache is the set made afresh.
    const auto after = drawingSet(m.document(), cached);
    ASSERT_TRUE(after);
    EXPECT_EQ(differences(*after, *changed), "") << part;
    ok("undo");
  }
  DrawingSetSpec fresh = spec;
  fresh.cache = newDrawingSetCache();
  const auto numbered = drawingSetSheet(m.document(), fresh, whole->numbers[3]);
  ASSERT_TRUE(numbered);
  EXPECT_TRUE(numbered->whole);
  EXPECT_EQ(textOfOne(*numbered), textOf(*whole, 3));
}

TEST(PerfDrawings2, ExamplesThroughSmallChanges) {
  const char* files = std::getenv("SBR_PERFDRAWINGS2_FILES");
  if (!files) GTEST_SKIP() << "SBR_PERFDRAWINGS2_FILES not given (measurement only)";
  const char* compare = std::getenv("SBR_PERFDRAWINGS2_COMPARE");
  std::stringstream in(files);
  std::string path;
  while (std::getline(in, path, ';')) {
    Through t;
    t.compare = !(compare && std::string(compare) == "0");
    t.ok("open", {{"path", path}});
    const auto say = [&](const char* what, const Step& s) {
      std::fprintf(stderr,
                   "STEP|%s|%s|%zu sheets|through the cache %.1f s|afresh %.1f s|views made %d kept %d|hidden lines made %d kept %d|"
                   "cuts made %d kept %d|papers made %d kept %d|%s\n",
                   path.c_str(), what, s.sheets, s.cached, s.afresh, s.made.viewsMade, s.made.viewsKept, s.made.hiddenLinesMade,
                   s.made.hiddenLinesKept, s.made.cutsMade, s.made.cutsKept, s.made.papersMade, s.made.papersKept,
                   !t.compare ? "not compared" : s.differs.empty() ? "the same as afresh" : ("DIFFERS: " + s.differs).c_str());
      EXPECT_EQ(s.differs, "") << what;
    };
    say("first", t.step());
    const char* onesOnly = std::getenv("SBR_PERFDRAWINGS2_ONES");  // "1": only the sheets asked for alone are measured
    const bool steps = !(onesOnly && std::string(onesOnly) == "1");
    if (steps) say("(a) nothing changed", t.step());
    if (const Object* beam = steps ? t.firstOf({"floor_beam", "beam", "girder", "lintel", "joist"}) : nullptr) {
      std::fprintf(stderr, "INFO|beam: %s (%s)\n", beam->name.c_str(), beam->attributes.at("kind").c_str());
      t.ok("move", {{"ids", {beam->id}}, {"vector", {0, 0, 10}}});
      say("(b) a beam moved 10 mm", t.step());
    }
    if (const Object* room = steps ? t.firstOf({"room"}) : nullptr) {
      t.ok("rename", {{"id", room->id}, {"name", room->name + "２"}});
      say("(c) a room renamed", t.step());
    }
    if (const std::string plan = steps ? t.sheetNamed("平面図") : std::string(); !plan.empty()) {
      t.ok("set_sheet_scales", {{"scales", {{plan, 50}}}});
      say("(d) one sheet's scale", t.step());
    }
    if (steps) {
      t.ok("set_drawing_pen", {{"line", "insulation"}, {"color", "#e60012"}, {"width", 0.7}});
      say("(e) the drawings' pen", t.step());
    }
    if (const std::string word = steps ? t.movableWord() : std::string(); !word.empty()) {
      t.ok("set_label_position", {{"key", word}, {"by", {6, 4}}});
      say("(f) a word moved by hand", t.step());
    }
    // One sheet asked for alone, each with a cache of its own (nothing kept): the seconds, and the sheet checked against
    // the whole set's.
    if (t.compare && t.last) {
      const auto afresh = afreshSet(t.m.document(), t.spec);
      ASSERT_TRUE(afresh) << afresh.error();
      for (const char* part : {"配置図", "平面図", "A-A 断面図", "南立面図", "耐力壁配置図", "伏図", "軸組図", "求積図"}) {
        std::size_t at = afresh->names.size();
        for (std::size_t i = 0; i < afresh->names.size() && at == afresh->names.size(); ++i)
          if (afresh->names[i].find(part) != std::string::npos) at = i;
        if (at == afresh->names.size()) continue;
        DrawingSetSpec alone = t.spec;
        alone.cache = newDrawingSetCache();
        const auto t0 = std::chrono::steady_clock::now();
        const auto one = drawingSetSheet(t.m.document(), alone, afresh->names[at]);
        const double took = seconds(t0);
        ASSERT_TRUE(one) << afresh->names[at] << ": " << one.error();
        DrawingSet s;
        s.sheets = {one->sheet}, s.numbers = {one->number}, s.names = {one->name};
        const bool same = textOf(s, 0) == textOf(*afresh, at);
        std::fprintf(stderr, "ONE|%s|%s %s|%.1f s|%s|%s\n", path.c_str(), afresh->numbers[at].c_str(), afresh->names[at].c_str(), took,
                     one->whole ? "from the whole set" : "alone", same ? "the same as in the set" : "DIFFERS");
        EXPECT_TRUE(same) << afresh->names[at];
      }
    }
    if (const Object* wall = steps ? t.firstOf({"wall"}) : nullptr) {
      t.ok("move", {{"ids", {wall->id}}, {"vector", {0, 0, 10}}});
      say("(g) a wall moved 10 mm", t.step());
      t.ok("undo");
      say("(h) the wall back (undo)", t.step());
    }
  }
}
