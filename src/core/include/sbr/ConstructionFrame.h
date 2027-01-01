#pragma once
#include <gp_Ax1.hxx>
#include <nlohmann/json.hpp>
#include <optional>
#include <vector>
#include "sbr/doc/Document.h"

namespace sbr::doc {
class Modeler;
}

namespace sbr::construction {
// World reference line of a known wall-tool recipe (including subtracts).
// Unknown edited recipes are not inferred from their bounding box.
std::optional<gp_Ax1> wallReferenceLine(const doc::Object& wall, const doc::Document& document);
// Expands a single-member placement to its design recipe (including its own
// dimensions and anchor). No hierarchy or document state is changed.
// Lane outerface1: inputs.outer_beams: "centre" (the middles of the outline's 横架材 on the grid line) or "column_face" (their outer faces
// at the columns'). Lane outerdefault1 (docs/406 その 44): a new frame without a value is made at the faces, and keeps the value in its
// inputs; a frame made before that says nothing of it, stands on the lines and stays there when it is made again (not a row of
// frameDefaultChanges(): it is not moved by a default).
inline constexpr const char* kOuterBeamsDefault = "column_face";
inline constexpr const char* kOuterBeamsUnsaid = "centre";  // of a frame whose stored inputs do not say
// Lane subfloor1 (docs/lanes/subfloor1.md): inputs.edge_joists: where the joist at a wall along the joists is: "beside_wall" (a 際根太 under
// the boards' edge) or "on_line" (on the wall's line). Kept as outer_beams is: a frame made before that says nothing of it stays.
inline constexpr const char* kEdgeJoistsDefault = "beside_wall";
inline constexpr const char* kEdgeJoistsUnsaid = "on_line";
// Lane frameends1 (docs/lanes/frameends1.md): inputs.verge_beams ("through": the 桁 run on to the verge as one timber, "split": a piece of
// its own from the corner's column) and inputs.opening_beams ("one": the beam over an opening that takes up the floor beams is in
// their own plane, "under": a 受け梁 under them). A frame that says nothing was made before and stays as it was.
inline constexpr const char* kVergeBeamsDefault = "through";
inline constexpr const char* kVergeBeamsUnsaid = "split";
inline constexpr const char* kOpeningBeamsDefault = "one";
inline constexpr const char* kOpeningBeamsUnsaid = "under";
// Its axis is on the line the plan has it on (the grid line). Lane outerface1: a 横架材 whose outer face is set to the columns' stands
// beside that line (member_anchor_side); as_it_stands: its axis where the timber is, for what makes a shape of it or measures one.
std::optional<doc::Object> frameMemberObject(const doc::Document& document, const doc::Object& instance, bool as_it_stands = false);
// Fingerprints editable state, never a cached B-rep or the frame's manifest.
std::string frameFingerprint(const doc::Object& object);
std::string frameDefinitionFingerprint(const doc::ComponentDefinition& definition);
// Lane frameinputs (抜-1, docs/lanes/frameinputs.md): the 基礎パッキン of the generated frame that holds `id` (the
// frame's group or any part in it): its lowest sill's underside minus the frame's 基礎天端 level. None when `id` is in
// no generated frame or the frame has no sill. A foundation plan made from the frame takes it as its packing_mm.
std::optional<double> framePacking(const doc::Document& document, const doc::ObjectId& id);
// Lane smallfix10 (frameinputs 聞く事 2): the levels after the generated frame holding `id` is given the 基礎パッキン
// `packing`: its 土台天端 and every level of its own above that (1FL, 2FL, 軒高 ...) up or down by the difference from
// the gap it has now (GL and 基礎天端 stay), so the storeys keep their heights. `moved` gets [{id, name, from, to}].
// None when the frame is not one or the gap is already that.
std::optional<std::vector<doc::FloorLevel>> levelsForPacking(const doc::Document& document, const doc::ObjectId& id,
                                                             double packing, nlohmann::json& moved);
// Lane frame5 (N1-01): the generated frames whose 基礎天端 is less than 300 mm over their GL. 平成12年建設省告示第1347号 第一
// 第3項三号（べた基礎。布基礎は第4項一号で同じ）：「立上り部分の高さは地上部分で三十センチメートル以上」（国土交通省の告示本文
// https://www.mlit.go.jp/notice/noticedata/pdf/201703/00006441.pdf、2026-12-20 に画像にして読んだ）。The levels are read as the
// frame's record binds them (foundation_top, gl, first_fl), as they are now.
struct FoundationRiseIssue {
  std::string frameId, frame, firstFlName;
  double rise = 0, shortfall = 0, firstFl = 0;
};
constexpr double kFoundationRiseMm = 300.0;
std::vector<FoundationRiseIssue> foundationRiseIssues(const doc::Document& document);
// The sentence for a person (stage 8, check_drawing_set, the frame's preview), with the source and the way out.
std::string foundationRiseText(const FoundationRiseIssue& issue);
// Lane frame5b (N3-02): the walls (a storey high, X・Y direction) that no generated frame has a column, sill or stud near:
// a wall drawn after the frame was made, or left out of its plan. Only when the document has a generated frame (a model
// with none is told elsewhere). `beyond` is how far the wall's plan reaches past the frame's members (mm).
struct WallWithoutFrame {
  std::string wall, name, frameId, frame;
  double beyond = 0;
};
std::vector<WallWithoutFrame> wallsWithoutFrame(const doc::Document& document);
// Lane frameinputs (抜-2): the generated frame and the frame keys of the given parts (generated, not hand-edited
// placements of one frame). Throws a message for the person when a part is not one.
std::pair<doc::ObjectId, std::vector<std::string>> frameMemberKeys(const doc::Document& document,
                                                                  const std::vector<doc::ObjectId>& ids);
// Lane nobori1 (docs/lanes/nobori1.md): the 登り梁 of the generated frames (all, or the one holding `frame`): per frame
// its roof_framing per zone and the noboribari choices, and per 登り梁 (role sloped_beam) its id, key, section, pitch,
// run, the tops of its two ends (天端, world mm), what each end meets (eave / ridge / hip / valley / wall / edge), the
// 仕口 forms and products, and its mark prefix. JSON text; throws a message for a person when `frame` is not one.
std::string slopedBeams(const doc::Document& document, const std::string& frame);
// Level / grid following for a generated shared part. The caller supplies
// world endpoint displacements and this placement's current world frame.
Status moveFrameInstance(doc::Object& object, const doc::Document& document, const gp_Trsf& world,
                         const gp_Vec& start, const gp_Vec& end);
// Lane persona1a (F-11・F-12, ペルソナ点検 若手・平屋): what the window 木造 › 木造架構を作成 starts a new frame from,
// read off the model: the grid (the model's only grid, when none is picked) and its bays, the storeys (the model's own
// floor levels named …FL, not a frame's: 1 → 平屋), the 最上階FL→桁天端 (a level named 軒高 / 桁天端 over the top floor
// level), and opening_hosts (the walls with openings, so the frame cuts its studs there and puts in まぐさ・窓台, as the
// AI's frame_from_walls does, with omit_columns_in_openings). {grid?, x_bays?, y_bays?, storeys?, eave_height?,
// opening_hosts: [...], omit_columns_in_openings?, notes: [...]}.
nlohmann::json frameStartFromModel(const doc::Modeler& modeler, const std::string& pickedGrid);
}  // namespace sbr::construction
