#pragma once
// Lane rebarcorner1: what the bars' details (RebarDetails.h) are put together with: one small drawing (a panel) with its bars,
// its names on its right and its caption over it; and the laying of panels on A3 sheets.

#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>

#include "SectionInk.h"
#include "sbr/doc/FoundationRebar.h"
#include "sbr/doc/RebarDetails.h"

namespace sbr::doc::rebar {
using nlohmann::json;

std::string figure(double v);
std::string joined(const std::vector<std::string>& words, const std::string& between);
void addOnce(std::vector<std::string>& list, const std::string& word);

// A foundation plan with bars given, as its sections have it (v 0: the slab's or the footing's top).
struct Plan {
  std::string id, name;
  json manifest, in, bars;
  bool mat = false;
  double base = 0;                   // world z of v 0
  double coverStem = 40, coverBase = 60;
  StemPiece outer, inner;
  StemBars outerBars, innerBars;
  std::optional<double> number(const char* key) const;
  std::optional<RebarBar> bar(const char* key) const;
  // `times` the bar's diameter (lap, anchorage) in mm; none when not given.
  std::optional<double> length(const char* key, double dia) const;
  std::string lengthWords(const char* what, const char* key, double dia) const;  // 「重ね 40d＝520」「重ね 未入力」
  double bend(double dia) const;     // the bends' inner radius, as the sections draw it
  bool isOuter(double width) const { return std::abs(width - outer.stem) <= std::abs(width - inner.stem); }
  const StemPiece& piece(double width) const { return isOuter(width) ? outer : inner; }
  const StemBars& made(double width) const { return isOuter(width) ? outerBars : innerBars; }
};
std::vector<Plan> plansWithBars(const Document& document);
// How deep the bars of a role lie from the stem's face on the 縦筋's side, in the section.
std::vector<double> depthsOf(const StemPiece& piece, const StemBars& bars, const std::string& role);
draw::BarShape straightBar(const RebarBar& bar, std::vector<gp_Pnt2d> points, double bend, bool ribs);

class Panel {
 public:
  Panel(double scale, std::string caption) : ink(scale), caption_(std::move(caption)) { detail.view.spec.paperScale = scale; }
  double U(double paper) const { return ink.paper(paper); }
  bool ribs() const { return ink.scale() < 15; }
  // Kept when it is in the concrete, out of the opening and none run through (else told, not drawn: `name`; empty: only left out).
  bool put(const std::string& role, draw::BarShape shape, const std::string& name);
  void name(const gp_Pnt2d& at, const std::string& words) { names_.push_back({at, words}); }
  // A bar nobody gave: where it would be, as a broken line.
  void wanted(const std::vector<gp_Pnt2d>& line, const gp_Pnt2d& tip, const std::string& words);
  void dimension(const gp_Pnt2d& a, const gp_Pnt2d& b, const gp_Vec2d& offset, const std::string& text) { dimensions.push_back({a, b, offset, text}); }
  // The bars, in front of what is drawn after.
  void drawBars();
  void breakOpen();                  // the break lines of the concrete's open edges
  void finish(double namesAt, double top, double bottom, double namesWide = 62);

  draw::SectionInk ink;
  BarDetail detail;
  std::vector<draw::DimensionMark> dimensions;
  std::vector<std::string> below;    // lines under the caption
  std::vector<std::string> unset, check, notes;
  std::vector<draw::Item> items;     // after finish()
  double x0 = 0, y0 = 0, x1 = 0, y1 = 0;

 private:
  std::string caption_;
  std::vector<draw::SectionInk::Name> names_;
  struct Wanted {
    std::vector<gp_Pnt2d> line;
  };
  std::vector<Wanted> wanted_;
};
using Make = std::function<std::optional<Panel>(double scale)>;
// Laid in rows on A3, at 1:10 each that goes on one, else 1:20.
void laySheets(const std::string& title, const std::vector<Make>& makes, const std::vector<std::string>& notes, std::vector<RebarSheet>& out);

// The groups, each its own file.
void stemJointPanels(const Document& document, const Plan& plan, std::vector<Make>& out);
std::vector<std::string> jointNotes(const Document& document, const Plan& plan);  // the joints that cannot be drawn, told
void basePanels(const Document& document, const Plan& plan, std::vector<Make>& out);
void openingPanels(const Document& document, const Plan& plan, bool first, std::vector<Make>& out, std::vector<std::string>& notes);
void earthFloorPanels(const Document& document, const Plan& plan, std::vector<Make>& out);
// 「斜め 4-D13・縦 2-D13」: the bars round a sleeve as written; `rest`: what cannot be read as one.
struct SleeveBar {
  char way = 'd';                    // d 斜め, v 縦, h 横
  int count = 0;
  RebarBar bar;
};
std::vector<SleeveBar> sleeveBarsOf(const std::string& words, std::string* rest = nullptr);
}  // namespace sbr::doc::rebar
