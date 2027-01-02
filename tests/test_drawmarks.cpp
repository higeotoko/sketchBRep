// Lane drawmarks (docs/lanes/drawmarks.md, M-8 の残り): the members' marks on a drawing, by one rule on any drawing:
// - MK-1: a mark's leader keeps off the other members' lines (it may run inside its own member only), and the words
//   keep off the other words;
// - MK-2: where no place beside the member allows that, the words are written on the member itself, with no leader;
// - MK-3 (B-05「どこから見ても同じ物」): a member has the same mark on every drawing and in every take-off, whatever
//   each one shows (the marks are numbered over the whole model).
// On a drawing made up here and on a small generated frame (not the examples).
#include <gtest/gtest.h>

#include <gp.hxx>
#include <gp_Ax3.hxx>

#include <algorithm>
#include <cmath>
#include <map>
#include <nlohmann/json.hpp>
#include <set>
#include <string>
#include <vector>

#include "sbr/ConstructionQuantity.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
using Segment = std::pair<gp_Pnt2d, gp_Pnt2d>;

double orient(const gp_Pnt2d& a, const gp_Pnt2d& b, const gp_Pnt2d& c) {
  return (b.X() - a.X()) * (c.Y() - a.Y()) - (b.Y() - a.Y()) * (c.X() - a.X());
}
bool inside(const gp_Pnt2d& p, const std::vector<gp_Pnt2d>& poly, double grow) {
  if (poly.size() < 3) return false;
  double x0 = 1e300, y0 = 1e300, x1 = -1e300, y1 = -1e300;
  for (const auto& q : poly) {
    x0 = std::min(x0, q.X()), y0 = std::min(y0, q.Y()), x1 = std::max(x1, q.X()), y1 = std::max(y1, q.Y());
  }
  if (p.X() < x0 - grow || p.X() > x1 + grow || p.Y() < y0 - grow || p.Y() > y1 + grow) return false;
  // Within `grow` of the convex outline: inside it, or near an edge.
  int sign = 0;
  bool in = true;
  for (std::size_t k = 0; k < poly.size(); ++k) {
    const double c = orient(poly[k], poly[(k + 1) % poly.size()], p);
    if (std::abs(c) < 1e-9) continue;
    const int here = c > 0 ? 1 : -1;
    if (sign != 0 && here != sign) in = false;
    sign = here;
  }
  if (in) return true;
  for (std::size_t k = 0; k < poly.size(); ++k) {
    const gp_Pnt2d& a = poly[k];
    const gp_Pnt2d& b = poly[(k + 1) % poly.size()];
    const gp_Vec2d ab(a, b), ap(a, p);
    const double t = std::clamp(ab.Dot(ap) / std::max(ab.SquareMagnitude(), 1e-12), 0.0, 1.0);
    if (gp_Pnt2d(a.XY() + ab.XY() * t).Distance(p) <= grow) return true;
  }
  return false;
}
// Where p-q crosses a-b (none: nullopt).
std::optional<gp_Pnt2d> crossing(const gp_Pnt2d& p, const gp_Pnt2d& q, const gp_Pnt2d& a, const gp_Pnt2d& b) {
  if (!(orient(p, q, a) * orient(p, q, b) < 0 && orient(a, b, p) * orient(a, b, q) < 0)) return std::nullopt;
  const double t = orient(a, b, p) / (orient(a, b, p) - orient(a, b, q));
  return gp_Pnt2d(p.XY() + (q.XY() - p.XY()) * t);
}
std::vector<Segment> memberLines(const draw::Sheet& sheet) {
  std::vector<Segment> out;
  for (const auto& i : sheet.items) {
    if (i.pen != draw::Pen::Visible && i.pen != draw::Pen::Cut && i.pen != draw::Pen::Hidden) continue;
    if (i.kind != draw::Item::Kind::Line && i.kind != draw::Item::Kind::Polyline) continue;
    for (std::size_t k = 0; k + 1 < i.points.size(); ++k) out.push_back({i.points[k], i.points[k + 1]});
    if (i.kind == draw::Item::Kind::Polyline && i.closed && i.points.size() > 2) out.push_back({i.points.back(), i.points.front()});
  }
  return out;
}
// The point a member's words name, as their key keeps it (the view's millimetres, rounded).
gp_Pnt2d keyAnchor(const std::string& key) {
  const auto bar = key.rfind('|');
  const auto comma = key.find(',', bar);
  return gp_Pnt2d(std::stod(key.substr(bar + 1, comma - bar - 1)), std::stod(key.substr(comma + 1)));
}

struct Findings {
  int marks = 0, onMember = 0, withLeader = 0;
  std::vector<std::string> crossings, overlaps;
};
// Each member mark of the sheet against MK-1 / MK-2: its leader (the text pen's lines just before its words) crosses no
// member line outside its own member (its body grown by `root` on paper); words with no leader lie on their member.
Findings look(const draw::Sheet& sheet, const draw::View& view, double scale) {
  Findings f;
  const auto lines = memberLines(sheet);
  std::vector<std::pair<std::string, std::array<double, 4>>> boxes;
  for (std::size_t k = 0; k < sheet.items.size(); ++k) {
    const auto& w = sheet.items[k];
    if (w.kind != draw::Item::Kind::Text || w.labelKey.find("|member|") == std::string::npos) continue;
    ++f.marks;
    const gp_Pnt2d at = keyAnchor(w.labelKey);
    const gp_Vec2d shift(gp_Pnt2d(std::round(at.X()), std::round(at.Y())), w.labelAnchor);
    // Its member in the view (the same words at that point).
    std::vector<gp_Pnt2d> body;
    bool beside = false;
    for (const auto& mk : view.members)
      if (mk.at.Distance(at) < 1.0 && w.text.rfind(mk.text.substr(0, mk.text.find(' ')), 0) == 0) {
        for (const auto& p : mk.body) body.push_back(p.Translated(shift));
        beside = mk.beside;
        break;
      }
    std::vector<Segment> leader;
    for (std::size_t j = k; j-- > 0;) {
      const auto& i = sheet.items[j];
      if (i.kind != draw::Item::Kind::Line || i.pen != draw::Pen::Text) break;
      leader.push_back({i.points[0], i.points[1]});
    }
    const double height = w.height * scale, width = w.text.size() * 0.45 * height;  // about (CJK counted by bytes)
    boxes.push_back({w.text, {w.points[0].X(), w.points[0].Y(), w.points[0].X() + width, w.points[0].Y() + height}});
    if (leader.empty()) {
      ++f.onMember;
      const gp_Pnt2d middle(w.points[0].X(), w.points[0].Y() + height / 2);
      // lane plainframe1: a beam's section is written beside the beam (within 6 mm on paper), not in it
      if (beside && inside(middle, body, 6.0 * scale)) continue;
      // lane drawlabels (D-27): within its member, not over the member's sides (its middle inside the outline itself)
      if (!inside(middle, body, 0.0)) f.crossings.push_back(w.text + ": no leader, not within its member");
      continue;
    }
    ++f.withLeader;
    for (const auto& [p, q] : leader)
      for (const auto& [a, b] : lines)
        if (const auto x = crossing(p, q, a, b); x && !inside(*x, body, 0.8 * scale) && x->Distance(w.labelAnchor) > 0.8 * scale)
          f.crossings.push_back(w.text + " crosses a member's line at " + std::to_string(std::lround(x->X())) + "," +
                                std::to_string(std::lround(x->Y())));
  }
  (void)boxes;
  return f;
}
}  // namespace

// MK-1・MK-2 on a drawing made up here: a wall's members in 910 bays, every bay closed by its columns and beams, a stud in
// each bay with its mark: a leader out of a bay crosses a member, so each mark finds a place in its own bay, or is
// written on its stud.
TEST(DrawMarks, LeadersStayInTheirBaysOrTheWordsGoOnTheMember) {
  draw::View view;
  view.spec.kind = draw::ViewKind::Section;
  view.spec.title = "試しの軸組図";
  view.spec.grid = view.spec.levels = false;
  const auto box = [&](double x0, double y0, double x1, double y1) {
    draw::Item i;
    i.kind = draw::Item::Kind::Polyline;
    i.pen = draw::Pen::Visible;
    i.closed = true;
    i.points = {{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}};
    view.items.push_back(i);
    return std::vector<gp_Pnt2d>{{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}};
  };
  const int bays = 6;
  const double bay = 910, height = 2700, beam = 240, column = 105, stud = 30;
  box(0, -beam, bays * bay, 0);                // the sill
  box(0, height, bays * bay, height + beam);   // the beam
  for (int k = 0; k <= bays; ++k) {
    const auto body = box(k * bay - column / 2, 0, k * bay + column / 2, height);
    view.members.push_back({gp_Pnt2d(k * bay, height / 2), "C01 105×105", body});
  }
  for (int k = 0; k < bays; ++k) {
    const double x = k * bay + bay / 2;
    const auto body = box(x - stud / 2, 0, x + stud / 2, height);
    view.members.push_back({gp_Pnt2d(x, height / 2 + (k % 2) * 300), "S01 30×105", body});
  }
  // A sill (窓台) across every other bay, its mark at the middle of its top face (as the take-off's axis puts it): on
  // its outline, the leader leaves it at once.
  for (int k = 0; k < bays; k += 2) {
    const double x0 = k * bay + column / 2, x1 = (k + 1) * bay - column / 2;
    const auto body = box(x0, 1695, x1, 1800);
    view.members.push_back({gp_Pnt2d((x0 + x1) / 2, 1800), "MD01 105×105", body});
  }
  view.members.push_back({gp_Pnt2d(bays * bay / 2, height + beam / 2), "B01 105×240",
                          {{0, height}, {bays * bay, height}, {bays * bay, height + beam}, {0, height + beam}}});
  view.minU = -500, view.maxU = bays * bay + 500, view.minV = -500, view.maxV = height + 500;
  draw::SheetSpec spec;
  spec.scale = 50;
  const auto crowdedNote = [](const draw::Sheet& s) {
    return std::any_of(s.notes.begin(), s.notes.end(), [](const std::string& n) { return n.find("部材符号が混み合っています") == 0; });
  };
  // With their sections ("S01 30×105", wider than a bay at 1:50): a mark with no place by the rule is told (the
  // drawing set then writes the symbols only, with the 部材符号表).
  const auto sheet = draw::layoutSheet(view, spec);
  ASSERT_TRUE(sheet) << sheet.error();
  const Findings f = look(*sheet, view, 50);
  EXPECT_EQ(f.marks, static_cast<int>(view.members.size()));
  EXPECT_TRUE(f.crossings.empty() || crowdedNote(*sheet)) << f.crossings.front();
  // The symbols only (as memberMarksAsTable leaves them): every mark by the rule, nothing told.
  draw::View shortMarks = view;
  for (auto& mk : shortMarks.members) mk.text = mk.text.substr(0, mk.text.find(' '));
  const auto again = draw::layoutSheet(shortMarks, spec);
  ASSERT_TRUE(again) << again.error();
  const Findings g = look(*again, shortMarks, 50);
  EXPECT_EQ(g.marks, static_cast<int>(view.members.size()));
  EXPECT_GT(g.withLeader, 0);
  // (lane drawlabels D-27: words on a member only within its outline - the beam's, when no place beside it is clear;
  // look() checks every such word lies within its member)
  // Lane drawlabels (docs/453 D-27): words are no longer written over a narrow member's sides (a column's, the lines white
  // under them); where no place in a bay is clear the leader may cross a member, and the sheet says it is crowded.
  EXPECT_TRUE(g.crossings.empty() || crowdedNote(*again)) << g.crossings.size() << " e.g. " << (g.crossings.empty() ? "" : g.crossings.front());
}

namespace {
struct DrawMarksFrame : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json made;
  json run(const std::string& command, const json& args) {
    const auto r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 800);
    return r.value("result", json::object());
  }
  json frame(json args) {
    args["preview"] = false;
    args["expected_revision"] = m.history().revision();
    return run("generate_frame", args);
  }
  double elevation(const std::string& level) const {
    const std::string id = made.at("levels").at(level);
    for (const auto& l : m.document().settings().levels)
      if (l.id == id) return l.elevation;
    return 0;
  }
  // 8 x 4 bays of 910, two storeys; the south wall of the first storey with a window and a door, framed again with them.
  void SetUp() override {
    made = frame({{"inputs", {{"x_bays", 8}, {"y_bays", 4}, {"roof", "gable"}, {"ridge_axis", "x"},
                              {"through_columns", "perimeter"}}}});  // lane posts (D-15): the through columns as before (the default is key now)
    const double fl = elevation("first_fl");
    const auto walls = m.createWalls({{0, 0, fl}, {7280, 0, fl}}, 120, 2400);
    ASSERT_TRUE(walls) << walls.error();
    for (const auto& o : std::vector<std::array<double, 4>>{{2275, 1650, 1100, 900}, {5005, 800, 2000, 0}}) {
      const auto placed = m.placeOpeningAt(walls->front(), gp::DY().Reversed(), gp_Pnt(o[0], 0, fl + o[3] + o[2] / 2), o[1], o[2], o[3]);
      ASSERT_TRUE(placed) << placed.error();
    }
    frame({{"replace", made.at("frame")}, {"inputs", {{"opening_hosts", {walls->front()}}, {"omit_columns_in_openings", true}}}});
  }
  // The Y1 line's 軸組図 as the drawing set makes it (Schedules.cpp: seen from the south, 150 either side, at 1:50).
  draw::ViewSpec southFrame() const {
    draw::ViewSpec s = draw::sectionView(gp_Pnt(0, -150, 0), gp_Dir(0, -1, 0));
    s.sectionDepth = 300;
    s.tags = {"基礎・土台", "1階床組", "1階軸組", "2階床組", "2階軸組", "小屋組"};
    s.memberLabels = true;
    s.fill = false;
    s.title = "Y1通り軸組図";
    return s;
  }
  std::map<std::string, std::string> marksOf(const json& options) const {
    const auto taken = construction::takeOff(m.document(), options.dump());
    EXPECT_TRUE(taken) << taken.error();
    std::map<std::string, std::string> out;
    if (!taken) return out;
    const json report = json::parse(*taken);
    for (const auto& part : report.at("parts")) out[part.at("id").get<std::string>()] = part.at("mark").get<std::string>();
    return out;
  }
};
}  // namespace

// MK-1・MK-2 on a generated frame's 軸組図 (studs, braces, lintels and sills crowd it).
TEST_F(DrawMarksFrame, FrameElevationLeadersCrossNoMember) {
  const auto view = draw::makeView(m.document(), southFrame());
  ASSERT_TRUE(view) << view.error();
  ASSERT_FALSE(view->members.empty());
  for (const auto& mk : view->members) EXPECT_GE(mk.body.size(), 3u) << mk.text;
  // Lane plainframe1 (8): the rafters seen on their ends over the eaves' line are not on this line's 軸組図 (before: a row of
  // crossed squares).
  EXPECT_FALSE(view->symbols.count("member_cut"));
  draw::SheetSpec spec;
  spec.scale = 50;
  const auto sheet = draw::layoutSheet(*view, spec);
  ASSERT_TRUE(sheet) << sheet.error();
  const Findings f = look(*sheet, *view, 50);
  EXPECT_EQ(f.marks, static_cast<int>(view->members.size()));
  EXPECT_GT(f.onMember, 0) << "the beams' sections beside them, without a leader (lane plainframe1 (3))";
  // Lane drawlabels (docs/453 D-27): a leader across a member only on a sheet told crowded (the set then writes the marks
  // short with the 部材符号表), never words over a member's sides.
  const bool crowded = std::any_of(sheet->notes.begin(), sheet->notes.end(), [](const std::string& n) { return n.find("部材符号が混み合っています") == 0; });
  EXPECT_TRUE(f.crossings.empty() || crowded) << f.crossings.size() << " e.g. " << (f.crossings.empty() ? "" : f.crossings.front());
}

// MK-3 (B-05): the same member, the same mark, in a take-off of the whole and of any part (a 伏図's one tag, a 軸組図's
// tags, the visible ones), so on the 伏図, the 軸組図 and the tables alike.
TEST_F(DrawMarksFrame, AMemberHasOneMarkWhateverTheFilter) {
  const auto whole = marksOf(json::object());
  ASSERT_FALSE(whole.empty());
  std::set<std::string> letters;
  for (const auto& [id, mark] : whole) letters.insert(mark.substr(0, mark.find_first_of("0123456789")));
  EXPECT_TRUE(letters.count("MG") && letters.count("MD")) << "lintels and sills";
  for (const json& options : {json{{"tags", {"2階床組"}}}, json{{"tags", {"1階軸組"}}}, json{{"tags", {"小屋組"}}},
                              json{{"tags", southFrame().tags}, {"visible_only", true}}}) {
    const auto part = marksOf(options);
    EXPECT_FALSE(part.empty()) << options.dump();
    int differ = 0;
    for (const auto& [id, mark] : part)
      if (whole.at(id) != mark) ++differ;
    EXPECT_EQ(differ, 0) << options.dump();
  }
  // And the drawing's words: the 2階床伏図 (seen from above: its points are the plan's x, y) writes each member's mark as
  // the whole take-off has it for the member at that point.
  const auto taken = construction::takeOff(m.document(), "{}");
  ASSERT_TRUE(taken);
  std::vector<std::pair<gp_Pnt2d, std::string>> at;
  const json report = json::parse(*taken);
  for (const auto& part : report.at("parts"))
    if (part.contains("position") && part.at("position").is_array())
      at.push_back({gp_Pnt2d(part.at("position")[0].get<double>(), part.at("position")[1].get<double>()), part.at("mark")});
  const auto plan = draw::framingView(m.document(), "second_floor", "", false, {});
  ASSERT_TRUE(plan) << plan.error();
  const auto view = draw::makeView(m.document(), *plan);
  ASSERT_TRUE(view) << view.error();
  int compared = 0;
  // lane plainframe1: the marks are for the 部材符号表 (`parts`); the drawing itself writes the sections beside the beams
  for (const auto& mk : view->parts) {
    const std::string mark = mk.text.substr(0, mk.text.find(' '));
    std::set<std::string> there;
    for (const auto& [p, own] : at)
      if (p.Distance(mk.at) < 1.0) there.insert(own);
    if (there.empty()) continue;
    ++compared;
    EXPECT_TRUE(there.count(mark)) << mk.text << " at " << mk.at.X() << "," << mk.at.Y() << ": " << *there.begin();
  }
  EXPECT_GT(compared, 3);
}

// §11 (the owner's answer 2026-12-14「1:50 にそろえて」): a framing plan (伏図) keeps its scale (1:50, or the one the person
// chose) on the set's paper: one too large for A3 at 1:50 is cut into parts at a grid line, each a sheet at 1:50 with a
// note saying so; it is never made smaller without a word. A plan the person chose 1:100 for is drawn at 1:100 whole.
namespace {
struct LongFrame : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json run(const std::string& command, const json& args) {
    const auto r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 800);
    return r.value("result", json::object());
  }
  // 24 x 4 bays of 910 (21.84 m: 437 mm at 1:50, longer than an A3), two storeys; `more` inputs (floor_openings).
  json frame;
  void make(json more = json::object()) {
    json inputs = {{"x_bays", 24}, {"y_bays", 4}, {"roof", "gable"}, {"ridge_axis", "x"}};
    inputs.update(more);
    json args = {{"preview", false}, {"expected_revision", m.history().revision()}, {"inputs", inputs}};
    if (frame.contains("frame")) args["replace"] = frame.at("frame");
    frame = run("generate_frame", args);
  }
  void SetUp() override { make(); }
  struct Framing {
    std::string name;
    double scale = 0;
    std::string paper;
    bool noted = false;
    std::vector<std::string> words;  // the sheet's words
  };
  std::vector<Framing> framings() const {
    doc::DrawingSetSpec spec;
    spec.paper = "A3";
    const auto set = doc::drawingSet(m.document(), spec);
    EXPECT_TRUE(set) << set.error();
    std::vector<Framing> out;
    if (!set) return out;
    for (std::size_t k = 0; k < set->sheets.size(); ++k) {
      const std::string& name = set->names[k];
      if (name.find("伏図") == std::string::npos || name.find("部材符号表") != std::string::npos || name.find("杭") != std::string::npos)
        continue;
      Framing f{name, set->sheets[k].scale, set->sheets[k].paper};
      for (const auto& i : set->sheets[k].items)
        if (i.kind == draw::Item::Kind::Text) {
          f.words.push_back(i.text);
          if (i.text.find("縮尺を下げずに") != std::string::npos) f.noted = true;
        }
      // lane plainframe1 (10): why a plan was parted is for the check's list, not for the paper
      for (const std::string& w : set->sheets[k].leftOutWords) {
        f.words.push_back(w);
        if (w.find("縮尺を下げずに") != std::string::npos) f.noted = true;
      }
      out.push_back(f);
    }
    return out;
  }
};
}  // namespace

TEST_F(LongFrame, FramingPlansStayAtTheirScaleInParts) {
  const auto all = framings();
  ASSERT_FALSE(all.empty());
  int parts = 0;
  for (const auto& f : all) {
    EXPECT_DOUBLE_EQ(f.scale, 50.0) << f.name;
    EXPECT_EQ(f.paper, "A3") << f.name;
    if (f.name.find("（1/") != std::string::npos || f.name.find("（2/") != std::string::npos) {
      ++parts;
      EXPECT_TRUE(f.noted) << f.name << ": the note says it was cut, not made smaller";
    }
  }
  EXPECT_GE(parts, 2) << "a plan of 21.84 m is cut into parts at 1:50 on A3";
}

TEST_F(LongFrame, TheScaleThePersonChoseComesFirst) {
  run("set_sheet_scales", {{"scales", {{"framing", 100}}}});
  const auto all = framings();
  ASSERT_FALSE(all.empty());
  for (const auto& f : all) {
    EXPECT_DOUBLE_EQ(f.scale, 100.0) << f.name;
    EXPECT_EQ(f.name.find("（1/"), std::string::npos) << f.name << ": whole at the scale chosen";
    EXPECT_FALSE(f.noted) << f.name;
  }
}

// §12 (the convention of a plan drawn in parts): each part has a key plan (the whole outline, this part in a thick line, the
// others named); a cut does not run through a void (吹抜け, the frame's floor_openings) when a grid line near it does not.
namespace {
bool says(const std::vector<std::string>& words, const std::string& text) {
  return std::any_of(words.begin(), words.end(), [&](const std::string& w) { return w.find(text) != std::string::npos; });
}
}  // namespace

TEST_F(LongFrame, EachPartHasAKeyPlan) {
  int parts = 0;
  for (const auto& f : framings()) {
    if (f.name.find("（1/") == std::string::npos && f.name.find("（2/") == std::string::npos) continue;
    ++parts;
    EXPECT_TRUE(says(f.words, "キープラン")) << f.name;
    // The other part's name in it: 「2/2」 on the first part, 「1/2」 on the second.
    const std::string other = f.name.find("（1/") != std::string::npos ? "2/" : "1/";
    EXPECT_TRUE(std::any_of(f.words.begin(), f.words.end(), [&](const std::string& w) { return w.rfind(other, 0) == 0 && w.size() <= 5; }))
        << f.name;
  }
  EXPECT_GE(parts, 2);
}

TEST_F(LongFrame, ACutGoesRoundAVoid) {
  // A void across the middle grid line (X13, index 12) of the second floor: the 2階床伏図 is cut at a grid line beside it.
  make({{"floor_openings", {{{"storey", 2}, {"x", {11, 13}}, {"y", {1, 3}}}}}});
  int seen = 0;
  for (const auto& f : framings()) {
    if (f.name.find("2階床伏図") == std::string::npos || f.name.find("（1/") == std::string::npos) continue;
    ++seen;
    EXPECT_EQ(f.name.find("X13）"), std::string::npos) << f.name << ": not cut through the void";
    EXPECT_FALSE(says(f.words, "開口を横切りますが")) << f.name;
  }
  EXPECT_EQ(seen, 1);
}

TEST_F(LongFrame, ACutThroughAVoidIsTold) {
  // A void over nearly the whole length: no grid line off it gives parts that fit; cut through it, with the note.
  make({{"floor_openings", {{{"storey", 2}, {"x", {1, 23}}, {"y", {1, 3}}}}}});
  int seen = 0;
  for (const auto& f : framings()) {
    if (f.name.find("2階床伏図") == std::string::npos || f.name.find("（1/") == std::string::npos) continue;
    ++seen;
    EXPECT_TRUE(says(f.words, "開口を横切りますが")) << f.name;
  }
  EXPECT_EQ(seen, 1);
}
