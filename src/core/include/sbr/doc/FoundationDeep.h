#pragma once
// Lane refbuild6 (docs/lanes/refbuild6.md): the foundation dug down under a timber floor let down (lower_floor's dig).
//
// The plan's input deep_zones [{room, outline, depth, slope}] makes it (ConstructionFoundation.cpp); this reads what was
// made. The parts of a dug place have the kinds of the usual ones (foundation_slab, foundation_footing, foundation_damp_proof,
// foundation_edge_footing, foundation_ground_beam) and the attribute kFoundationDeep, its number: who reads the usual
// foundation's heights leaves them out. foundation_step is the wall between the two heights with the sloped concrete.
// No soil pressure, rebar, anchorage or water-tightness is judged: 未評価.

#include <optional>
#include <string>
#include <vector>

#include <gp_Pnt.hxx>
#include <gp_Trsf.hxx>

#include "sbr/doc/Document.h"
#include "sbr/draw/Drawing.h"

namespace sbr::doc {
constexpr const char* kFoundationDeep = "foundation_deep";
constexpr const char* kFoundationDeepDepth = "foundation_deep_depth";
constexpr const char* kFoundationStep = "foundation_step";

struct DeepFoundation {
  ObjectId plan, room;
  std::string roomName;
  int no = 0;
  bool mat = false, damp = false;  // べた基礎; a strip with the 防湿コンクリート
  bool inner = false;  // a side of it is inside the house (the usual foundation goes on beyond it)
  std::vector<gp_Pnt> outline;
  double depth = 0, slope = 0;  // mm
  double baseZ = 0, bottomZ = 0;  // the lowered slab's (footing's) top; the lowest concrete
  double areaM2 = 0, slopeAreaM2 = 0, stepM3 = 0, excavationM3 = 0;
};
std::vector<DeepFoundation> deepFoundations(const Document& document);
inline bool isDeepPart(const Object& o) { return o.attributes.count(kFoundationDeep) > 0; }

// The digging that is more than for the usual foundation and what is laid under it, in one line: the blinding and the gravel
// by the thickness given on the 特記仕様書's window, 未入力 without one.
std::string deepQuantityWords(const Document& document, const DeepFoundation& deep);
// For a foundation or a section sheet's notes: how much lower, the lowest concrete from the GL, what is 未評価. Empty: none dug.
std::vector<std::string> deepFoundationNotes(const Document& document);
// On the 基礎伏図, over the place (its shape is drawn from the model): 「耐圧盤を 600 下げる」(底盤 for a strip). Empty: the room has none.
std::string deepFoundationWords(const Document& document, const ObjectId& room);
// Does a side of a place dug down run through the point (plan, world)? The usual section of the foundation is not the one there.
// `sloped`: or where the sloped concrete goes beside it.
bool onDeepEdge(const std::vector<DeepFoundation>& all, double x, double y, bool sloped = false);
// The section through the step between the two heights, at its view's spec.paperScale (1:10 where it goes on A3: lane rebardraw1); `works`: with what is laid under it (the construction set's).
std::optional<draw::View> foundationStepDetailView(const Document& document, bool works);
struct BarDetail;  // FoundationSections.h: with the bars it is drawn from
std::optional<BarDetail> foundationStepDetail(const Document& document, bool works);
}  // namespace sbr::doc
