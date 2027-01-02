// Lane perf7 (docs/lanes/perf7.md): what a drawing set and its check work out several times is worked out once while the
// model stays, the last sets of a model are kept by what they were asked for, the 展開図's looks and the sheets' check go
// several at once. The answers are the same as without all that, and nothing old is given after a change or an undo.
#include <gtest/gtest.h>

#include <Bnd_Box.hxx>

#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>
#include <nlohmann/json.hpp>
#include <sstream>
#include <string>
#include <vector>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/BeamCheck.h"
#include "sbr/doc/BuildUps.h"
#include "sbr/doc/ConstructionSet.h"
#include "sbr/doc/FireSpread.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/NativeFormat.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SiteFit.h"
#include "sbr/draw/Drawing.h"
#include "sbr/draw/SheetCheck.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {

#ifdef SBR_HLR_WORKER_PATH
const std::string kWorker = SBR_HLR_WORKER_PATH;
#else
const std::string kWorker;
#endif

struct Shared {  // how many work on it, while alive
  explicit Shared(int threads) : before(draw::drawingThreads()) {
    draw::setDrawingThreads(threads);
    draw::setHiddenLineWorker(threads > 1 ? kWorker : std::string());
  }
  ~Shared() {
    draw::setDrawingThreads(before);
    draw::setHiddenLineWorker(kWorker);
  }
  int before;
};

struct House {
  Modeler m;
  api::CommandApi api{m};
  json walls;
  std::string living;
  json ok(const std::string& command, const json& args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 400);
    return r.value("result", json());
  }
  std::string southWall() {  // the wall along y = 0
    std::string best;
    double nearest = 1e300;
    for (const auto& id : walls) {
      double x0, y0, z0, x1, y1, z1;
      m.document().worldBounds(*m.document().find(id.get<std::string>())).Get(x0, y0, z0, x1, y1, z1);
      const double away = std::abs((y0 + y1) / 2) + std::abs((x0 + x1) / 2 - 3640);
      if (away < nearest) nearest = away, best = id.get<std::string>();
    }
    return best;
  }
  // A framed house of two rooms with openings, a floor and a roof, on a site.
  House() {
    ok("generate_frame", {{"system", "timber"}, {"recipe", "post_beam_2storey"},
                          {"inputs", {{"x_bays", 8}, {"y_bays", 4}, {"module", 910}, {"storeys", 2}, {"roof", "gable"}, {"ridge_axis", "x"}}},
                          {"preview", false}, {"expected_revision", m.history().revision()}});
    json levels = json::array({{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 600}}, {{"name", "2FL"}, {"elevation", 3500}}});
    for (const auto& l : m.levels()) levels.push_back(json{{"id", l.id}, {"name", l.name}, {"elevation", l.elevation}});  // the frame's own stay (lane fuzz1)
    ok("set_levels", {{"levels", levels}});
    walls = ok("create_wall", {{"points", {{0, 0}, {7280, 0}, {7280, 3640}, {0, 3640}, {0, 0}}}, {"type", "exterior_siding"}, {"height", 2800}, {"base", 600}})["ids"];
    ok("create_wall", {{"points", {{3640, 0}, {3640, 3640}}}, {"type", "interior_board"}, {"height", 2800}, {"base", 600}});
    ok("place_openings", {{"host", southWall()}, {"face_normal", {0, -1, 0}}, {"at", {1820, 0, 2050}}, {"sill", 900}, {"width", 1650}, {"height", 1100}});
    ok("create_slab", {{"outline", {{0, 0}, {7280, 0}, {7280, 3640}, {0, 3640}}}, {"top", 600}, {"thickness", 150}});
    living = ok("create_room", {{"at", {1800, 1800}}, {"base", 600}, {"name", "居間"}})["id"];
    ok("create_roof", {{"outline", {{0, 0}, {7280, 0}, {7280, 3640}, {0, 3640}}}, {"kind", "gable"}, {"height", 6200}, {"pitch", 4}, {"eave", 600}});
    const auto outline = ok("create_polygon", {{"points", {{-3000, -3500, 0}, {10500, -3500, 0}, {10500, 7000, 0}, {-3000, 7000, 0}}}})["id"];
    ok("set_site_boundary", {{"outline", outline}, {"source", "架空"}});
  }
};

void put(std::ostringstream& o, const draw::Table& t) {
  o << t.title << "\n";
  for (const auto& r : t.rows) {
    for (const auto& c : r) o << c << "|";
    o << "\n";
  }
}
// What is kept with the document since this lane, in words.
std::string answersOf(const Document& d) {
  std::ostringstream o;
  o.precision(17);
  for (const RoomInfo& r : Modeler::roomsIn(d)) o << r.id << "|" << r.name << "|" << r.closed << "|" << r.at.X() << "," << r.at.Y() << "," << r.at.Z() << "\n";
  const RoomSchedule rooms = roomSchedule(d);
  o << "rooms " << rooms.rows.size() << " " << rooms.centreTotal << "\n";
  const AreaTable areas = areaTable(d);
  o << "areas " << areas.rows.size() << " " << areas.enclosedTotal << " " << areas.legalTotal << " " << areas.buildingArea << " " << areas.slabTotal << "\n";
  for (const auto& n : areas.legalNotes) o << n << "\n";
  for (const SiteFit& f : siteFits(d)) o << f.kind << "|" << f.text << "|" << f.todo << "|" << f.at.X() << "," << f.at.Y() << "," << f.at.Z() << "|" << f.storey << "\n";
  const BuildUps codes = buildUps(d);
  o << "build-ups " << codes.list.size() << "\n";
  for (const auto& [id, code] : codes.ofObject) o << id << "=" << code << "\n";
  o << "ventilation " << ventilationPaths(d).size() << "\n";
  for (const bool contours : {true, false})
    for (const bool openings : {true, false}) put(o, fireSpreadTable(fireSpreadStudy(d, contours, openings)));
  o << allBeamChecks(d) << "\n";
  return o.str();
}
// The same model in a document that has kept nothing.
std::string afresh(const Document& d) {
  Document other;
  const Status read = deserializeDocument(serializeDocument(d), other);
  EXPECT_TRUE(read) << read.message();
  return answersOf(other);
}

std::string textOf(const DrawingSet& set) {
  std::ostringstream o;
  o.precision(17);
  for (std::size_t i = 0; i < set.sheets.size(); ++i) {
    const draw::Sheet& s = set.sheets[i];
    o << "#" << set.numbers[i] << "|" << set.names[i] << "|" << s.paper << "|" << s.scale << "|" << s.title << "\n";
    for (const auto& n : s.notes) o << "note " << n << "\n";
    for (const draw::Item& it : s.items) {
      o << static_cast<int>(it.kind) << " " << static_cast<int>(it.pen) << " " << it.closed << " " << it.text << " " << it.height << " "
        << it.angle << " " << it.centre.X() << "," << it.centre.Y() << " " << it.radius << " " << it.start << " " << it.sweep;
      for (const auto& p : it.points) o << " " << p.X() << "," << p.Y();
      for (const auto& h : it.holes)
        for (const auto& p : h) o << " h" << p.X() << "," << p.Y();
      o << "\n";
    }
  }
  for (const auto& n : set.notes) o << n << "\n";
  return o.str();
}
DrawingSetSpec asked(const std::string& purpose, std::shared_ptr<DrawingSetCache> cache) {
  DrawingSetSpec spec;
  spec.title.date = "2026-12-25";
  spec.purpose = purpose;
  if (cache) spec.cache = std::move(cache);
  else spec.nothingKept = true;
  return spec;
}
std::string made(const Document& d, const std::string& purpose, std::shared_ptr<DrawingSetCache> cache) {
  const auto set = drawingSet(d, asked(purpose, std::move(cache)));
  EXPECT_TRUE(set) << set.error();
  return set ? textOf(*set) : std::string();
}

}  // namespace

// After every change, an undo and a redo, what is given is what a document that kept nothing gives.
TEST(Perf7, NothingOldIsGivenAfterAChangeOrAnUndo) {
  House h;
  const Document& d = h.m.document();
  std::string last = answersOf(d);
  EXPECT_EQ(last, afresh(d));
  EXPECT_EQ(last, answersOf(d)) << "asked again";
  const std::string first = last;
  EXPECT_FALSE(areaTable(d).rows.empty());
  EXPECT_GT(areaTable(d).slabTotal, 0.0);
  const auto changed = [&](const char* what, const std::function<void()>& change) {
    change();
    const std::string now = answersOf(d);
    EXPECT_TRUE(now != last) << what << ": nothing of it is in the answers";
    EXPECT_TRUE(now == afresh(d)) << what;
    last = now;
  };
  changed("a room more", [&] { h.ok("create_room", {{"at", {5400, 1800}}, {"base", 600}, {"name", "台所"}}); });
  changed("a room's name", [&] { h.ok("rename", {{"id", h.living}, {"name", "食堂"}}); });
  changed("a floor more", [&] {
    h.ok("create_slab", {{"outline", {{7280, 0}, {9100, 0}, {9100, 1820}, {7280, 1820}}}, {"top", 600}, {"thickness", 150}});
  });
  changed("the beams' timber (an input, no object)", [&] {
    h.ok("set_beam_timber", {{"roles", {{"default", {{"row", "machine/sugi/E70"}}}}}});
  });
  for (int k = 0; k < 4; ++k) changed("an undo", [&] { h.ok("undo"); });
  EXPECT_EQ(last, first);
  changed("a redo", [&] { h.ok("redo"); });
}

// The sets of one model asked for in turn: each as made alone; after a change none of them is given again.
TEST(Perf7, TheSetsAskedForInTurnAreEachTheirOwn) {
  House h;
  const Document& d = h.m.document();
  const auto cache = newDrawingSetCache();
  const std::string submit = made(d, "submit", nullptr), work = made(d, kConstructionPurpose, nullptr);
  ASSERT_NE(submit, work);
  for (int round = 0; round < 2; ++round) {
    EXPECT_TRUE(made(d, "submit", cache) == submit) << round;
    EXPECT_TRUE(made(d, kConstructionPurpose, cache) == work) << round;
  }
  h.ok("rename", {{"id", h.living}, {"name", "食堂"}});
  const std::string submitAfter = made(d, "submit", nullptr);
  ASSERT_NE(submitAfter, submit);
  EXPECT_TRUE(made(d, "submit", cache) == submitAfter);
  EXPECT_TRUE(made(d, kConstructionPurpose, cache) == made(d, kConstructionPurpose, nullptr));
  h.ok("undo");
  EXPECT_TRUE(made(d, "submit", cache) == submit);
  EXPECT_TRUE(made(d, kConstructionPurpose, cache) == work);
}

// The construction set (its 展開図's looks at once, its framing plans ahead) however many work on it.
TEST(Perf7, TheConstructionSetIsTheSameHoweverManyWorkOnIt) {
  House h;
  const Document& d = h.m.document();
  const auto by = [&](int threads) {
    const Shared shared(threads);
    const auto cache = newDrawingSetCache();
    return made(d, kConstructionPurpose, cache);
  };
  const std::string model = serializeDocument(d);
  const std::string one = by(1);
  EXPECT_NE(one.find("展開図"), std::string::npos);
  EXPECT_NE(one.find("伏図"), std::string::npos);
  for (const int n : {2, 4, 8}) EXPECT_TRUE(by(n) == one) << n;
  EXPECT_EQ(serializeDocument(d), model) << "the model's shapes are not changed by drawing them";
}

// The sheets' check, several at once: each sheet's findings are those of checkSheet, in its order.
TEST(Perf7, TheSheetsAreCheckedAsOneByOne) {
  House h;
  auto set = drawingSet(h.m.document(), asked("all", newDrawingSetCache()));
  ASSERT_TRUE(set) << set.error();
  std::vector<draw::Sheet> sheets = set->sheets;
  ASSERT_GT(sheets.size(), 4u);
  for (std::size_t i = 0; i < sheets.size(); i += 2)  // something to find: a word on itself, and one off the paper
    for (const draw::Item& item : std::vector<draw::Item>(sheets[i].items))
      if (item.kind == draw::Item::Kind::Text && !item.points.empty()) {
        draw::Item again = item;
        again.text = "重なる字";
        sheets[i].items.push_back(again);
        again.points[0].SetX(-1e6);
        sheets[i].items.push_back(again);
        break;
      }
  const auto words = [](const std::vector<draw::SheetFinding>& all) {
    std::ostringstream o;
    o.precision(17);
    for (const auto& f : all) o << f.kind << "|" << f.text << "|" << f.other << "|" << f.at.X() << "," << f.at.Y() << "|" << f.height << "\n";
    return o.str();
  };
  std::vector<char> which(sheets.size(), 1);
  which[1] = 0;
  std::size_t found = 0;
  for (const int n : {1, 4, 16}) {
    const Shared shared(n);
    const auto all = draw::checkSheets(sheets, which);
    ASSERT_EQ(all.size(), sheets.size());
    EXPECT_TRUE(all[1].empty());
    for (std::size_t i = 0; i < sheets.size(); ++i) {
      if (!which[i]) continue;
      EXPECT_EQ(words(all[i]), words(draw::checkSheet(sheets[i], static_cast<std::size_t>(std::numeric_limits<int>::max())))) << n << " sheet " << i;
      found += all[i].size();
    }
  }
  EXPECT_GT(found, 0u);
}
