#pragma once
// Lane rebardraw1 (docs/lanes/rebardraw1.md): the pieces the foundation's section details (構造詳細図, 1:10) are put together from,
// the same for the outer and the interior stems, the step, the posts' footings and the 人通口: the stem with its bars, what
// stands on it, what lies under it, the ground, and the sizes on the left with the names on the right.

#include <optional>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "SectionInk.h"
#include "sbr/doc/FoundationSections.h"
#include "sbr/doc/Object.h"

namespace sbr::doc {
class Document;

// An anchor bolt: where and how thick the model has it, else as anchorSpecOf says for every sheet (lane jointdraw1).
struct AnchorBolt {
  double dia = 0, low = 0, high = 0;  // world z of its ends
  double washerThick = 4.5, washerWide = 40;
  double sunkEmbed = 0, sunkLow = 0;             // its lower end where it is sunk in the sill (lane anchorseat1)
  bool sunk = false;                  // the model's are, most of them
  std::string embed, washer;          // 「埋込み 250（未入力のため標準の例）」, 「角座金 W4.5×40（入力）」; empty: not known
};
std::optional<AnchorBolt> anchorBoltOf(const Document& document, double stemTop, double seat);
// The bolt at `u` seen along its foot, its washer and nut on `seat` (the sill's top), in the joints' details' own shapes.
void drawAnchorBolt(draw::SectionInk& ink, double u, const AnchorBolt& bolt, double seat);
// Lane anchorseat1: with its washer and nut in a hole in the sill's top; where they sit.
double drawSunkAnchorBolt(draw::SectionInk& ink, double u, AnchorBolt bolt, double sillTop);
bool anchorsSunk(const Document& document);  // most of the model's

// What is laid under the concrete (地業), as given on the 特記仕様書's window. Only for the construction set.
struct GroundLayer {
  std::string name;                   // as written on the sheet
  double thickness = 0;               // as drawn; 0: a sheet (防湿シート)
  bool standard = false;              // the usual one, nothing given (lane basestd1)
  draw::SectionInk::Material material = draw::SectionInk::Material::None;
};
std::vector<GroundLayer> groundLayers(const Document& document, double scale);
// Lane plainframe1 (6): on the application's sheet only those given; and what to ask about the others, "" when all are given.
std::vector<GroundLayer> groundLayersGiven(const Document& document, double scale);
std::string groundLayersToAsk(const Document& document, bool drawnAsUsual);

struct StemParts {
  double sillW = 0, sillD = 0, packing = 0;
  std::string sillName, packingName;
  double insulation = 0;             // its thickness; 0: none
  bool insulationOutside = false;
  std::string insulationName;
  double damp = 0, dampRaise = 0;    // strip: the 防湿コンクリート and how far over the footing it lies
  std::string dampName;
  std::optional<AnchorBolt> bolt;
  std::optional<double> ground;      // the GL
  std::vector<GroundLayer> layers;
  std::string stemName, baseName;
};

// Lane partshape1: the first strip or mat plan (`only`: this one), its stems and what belongs to them. `parts.layers` is the caller's.
struct FoundationFigure {
  std::string id;                    // the plan's object
  nlohmann::json manifest, rebar;
  StemPiece outer, inner;
  bool hasInner = false;
  StemParts parts;
};
std::optional<FoundationFigure> foundationFigure(const Document& document, const ObjectId& only = {});

// A dimension drawn close: a line with ticks at `a` and `b`, its words at `words` (out of the way of the part).
void closeDimension(draw::SectionInk& ink, const gp_Pnt2d& a, const gp_Pnt2d& b, const gp_Pnt2d& words, const std::string& text, int hAlign);
std::string coverWords(double cover, bool given);

// The stem and what belongs to it. The names go into `names` (SectionInk::names lays them on the right).
void drawStem(draw::SectionInk& ink, const StemPiece& piece, const StemBars& bars, const StemParts& parts, const nlohmann::json& rebar,
              std::vector<draw::SectionInk::Name>& names);
// The ground outside an outer stem: its line from `from` to the stem's face, and the 根切り線 (`dug`).
void drawOutside(draw::SectionInk& ink, const StemPiece& piece, const StemParts& parts, double from, bool dug);
double layersDepth(const std::vector<GroundLayer>& layers);

// The layers under a stepped or sloped underside (left to right), upright faces left out; their names at the right end.
void drawLayers(draw::SectionInk& ink, const std::vector<gp_Pnt2d>& underside, const std::vector<GroundLayer>& layers, std::vector<draw::SectionInk::Name>& names);

// The height the drawing set's levels are written from (its one ±0), told in the view's notes when it is not the GL.
double setLevelDatum(const Document& document, draw::View& view);

// The bars' names as given: 「縦筋 D10@300（フックつき）」.
std::string barWords(const nlohmann::json& rebar, const std::string& role);

// How many lines the notes over a drawing take, and whether a drawing of this size goes on A3 at this scale.
bool fitsA3(double width, double height, double scale, const std::vector<std::string>& notes);

}  // namespace sbr::doc
