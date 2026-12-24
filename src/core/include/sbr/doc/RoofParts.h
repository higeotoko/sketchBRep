// The parts on a roof (docs/lanes/roofparts1.md): 軒樋・竪樋・雪止め・トップライト・換気棟 as objects of the model.
//
// Each part is an object of its own that names its roof (attribute roof_part_of) and keeps its sizes (roof_part, JSON in
// the roof's own coordinates). Its shape is worked out from the roof's lines and slopes as they stand (RoofPlan.h), so it
// goes with the roof: made again when the roof is changed, joined, moved or cut; gone with the roof. Where the roof no
// longer has the line or the slope it is on, the part stays as it is with the reason (roof_part_lost) and is not drawn on
// the 屋根伏図, until the roof has it again.
//
// A トップライト cuts its roof (attribute roof_openings on the roof: the openings' plan). A 竪樋 that reaches the ground is
// one of the site's downspouts (siteDrainageOf), so it is held once.
//
// The sizes given when none are asked for are for drawing, not values of a law or of a product.
#pragma once

#include <array>
#include <functional>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include <TopoDS_Face.hxx>
#include <gp_Pnt.hxx>
#include <gp_Trsf.hxx>
#include <nlohmann/json.hpp>

#include "sbr/Types.h"
#include "sbr/doc/Object.h"

namespace sbr::doc {
class Document;

inline constexpr const char* kRoofPartOf = "roof_part_of";
inline constexpr const char* kRoofPart = "roof_part";
inline constexpr const char* kRoofPartMade = "roof_part_made";  // what was made of it (its plan, length, number, foot)
inline constexpr const char* kRoofPartLost = "roof_part_lost";  // why it has no place on its roof now
inline constexpr const char* kRoofOpenings = "roof_openings";   // on a roof: the plans of the openings cut in it

struct RoofPartSpec {
  std::string kind;                 // roof_gutter | downspout | snow_guard | skylight | ridge_vent
  std::array<double, 2> at{};       // plan point (mm): on the line it is along, or a skylight's centre
  std::string line;                 // eave | high | ridge (empty for a skylight)
  std::array<double, 2> way{};      // the line's way out (eave, high) or along it (ridge)
  std::string shape;                // gutter: half | box; downspout: round | square; snow_guard: angle | clip
  double width = 0, height = 0;     // of its section (a ridge vent: its width on each side; a skylight: across the fall, its rise)
  double length = 0;                // a skylight: along the slope; a ridge vent: along the ridge (0: all of it)
  double start = 0, end = 0;        // gutter, snow guard: kept off the line's ends
  double up = 0;                    // snow guard: from the eave, along the slope
  int rows = 1;                     // snow guard
  double rowPitch = 0, spacing = 0;  // snow guard: from row to row along the slope; from clip to clip
  std::optional<double> offset;     // downspout: from the eave's edge in to its centre (none: to the wall it finds)
  std::string mark, product, note;  // as given
  // skylight: the room it lights and its 採光補正係数 as the person gives it (0–3.0); both or it is not counted.
  std::string room;
  std::optional<double> daylightFactor;
  std::optional<double> ventArea;   // ridge vent: 有効開口面積 (cm2) as its papers give it
};

const std::vector<std::string>& roofPartKinds();
const char* roofPartWord(const std::string& kind);  // 軒樋 …
bool isRoofPartKind(const std::string& kind);
RoofPartSpec roofPartDefaults(const std::string& kind);
nlohmann::json roofPartJson(const RoofPartSpec& spec);
// The keys given change `base`; a key that is not of its kind, or a size that cannot be used, is refused with the reason.
Result<RoofPartSpec> roofPartFrom(const nlohmann::json& given, const RoofPartSpec& base);

struct PlacedRoofPart {
  ObjectId id, roof;
  std::string name;
  RoofPartSpec spec;  // `at` and `way` in the world
  std::string lost;
  struct Plan {
    std::vector<gp_Pnt> points;  // world
    bool closed = false;
  };
  std::vector<Plan> plan;
  double length = 0;  // mm, along the roof (gutter, guards, vent) or down (downspout)
  int count = 0;      // rows' clips
  std::optional<gp_Pnt> foot;  // downspout
  bool ground = false;         // downspout: down to the ground (else onto a lower roof)
  // 「半丸 105 mm・延べ 12.7 m」
  std::string words() const;
};
// The parts of the model in its order; `all`: hidden ones too.
std::vector<PlacedRoofPart> roofParts(const Document& document, bool all = false);
std::optional<PlacedRoofPart> roofPartOf(const Document& document, const Object& object);

// The lines of a roof a part of that kind can be along, each once (world), with the way kept for it.
struct RoofPartLine {
  std::string line;
  gp_Pnt a, b;
  std::array<double, 2> way{};
};
std::vector<RoofPartLine> roofPartLines(const Document& document, const ObjectId& roof, const std::string& kind);

// The parts of `roof` made again for the roof as it stands in `document`. `moved`: the parts whose own place in the
// document says where they are to be (moved by hand, copied): their point goes there. Only what changes is returned
// (recipes set, shapes not rebuilt). `openings`: what the roof is to have as roof_openings ("" for none), and `cut` takes
// them out of a roof solid without any (in the roof's own coordinates; null when that cannot be done).
struct RoofPartsFit {
  std::vector<Object> parts;
  std::string openings;
  std::function<TopoDS_Shape(const TopoDS_Shape&)> cut;
};
RoofPartsFit fitRoofParts(const Document& document, const ObjectId& roof, const std::set<ObjectId>& moved);

// The slope area of the openings cut in a roof (mm2), and their plan area.
std::pair<double, double> roofOpeningAreas(const Object& roof);
// A side of such an opening (one of them faces up a little: no part of the roof's upper face). `world`: where `face` is,
// from the roof's own coordinates.
bool roofOpeningSide(const Object& roof, const TopoDS_Face& face, const gp_Trsf& world = gp_Trsf());

// 採光: the トップライト said to light a room: by its id, or by its name when only one room has it.
std::vector<PlacedRoofPart> skylightsOf(const Document& document, const ObjectId& room, const std::string& name);
// Σ width × length × 採光補正係数 of those with a factor given (mm2).
double skylightDaylight(const Document& document, const ObjectId& room, const std::string& name);
}  // namespace sbr::doc
