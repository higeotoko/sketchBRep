#pragma once
// Lane sitefix1 (docs/lanes/sitefix1.md; the site people's reading of the sheets, docs/lanes/review8.md): what does not fit
// when the house is built as it is drawn. Found from the model alone, for any house, and told in two places: by
// check_drawing_set (every purpose) and on the sheets of every set (docs/406 その 30; the 実施図 alone before).
// Nothing is moved or decided here, and none of it is a check against the law.
//
//   column_in_passage      a column on the stem's opening for people (人通口): there is no concrete under it
//   bolt_beside_passage    an anchor bolt less than kPassageEdgeMm from such an opening's edge
//   floor_over_level       a room's floor (finish + base, as given) thicker than what is between the FL and the 大引・土台 (or
//                          the floor beams) under it
//   door_off_earth_floor   a door in an outer wall over an earth floor (土間) whose foot is not at the earth floor's height
//   sill_across_entrance   a sill (土台) running on across such a door over the earth floor's top
//   kitchen_on_earth_floor a kitchen, a cooker or a hood standing over the part of a room that is an earth floor
//   underfloor_unreached   a part of the underfloor with no 床下点検口 in it and no 人通口 to one that has (UnderfloorReach.h)
//   step_passage           a 人通口 in the wall of a foundation's step that is not made any more, or that boards hang in (FoundationStepPassage.h)
//   underfloor_no_hatch    no 床下点検口 in the model at all
// Lane examplefix2 (SiteFitPlaces.cpp), a thing put where another one is:
//   hatch_over_framing     a 床下点検口 (its note's size, else 600 square) over a 大引, a 土台 or a 床束; the nearest free place
//   fixture_before_door    a fixture within 300 mm of a door's wall, over 150 mm or more of its width (an opening without a leaf is not one)
//   drain_under_porch      a drain (set_site_drainage) under a porch's floor or steps
//   hood_off_wall          a レンジフード over 350 mm from the wall it blows to, with no duct given
//   stair_hole_wide        the frame's floor hole 300 mm or more past the stair in it, where the plan has a room's floor
// Lane stairfix1 (docs/lanes/stairfix1.md):
//   stair_hole_floor       a slab, or a wall on it, 300 mm or more inside the frame's hole over a stair: no beam is under it
//   stair_through_ceiling  a room under a stair (not the one it starts in) with a flat ceiling the steps come through
//   stair_meets_frame      the steps of a stair (not its handrail) in a beam, a column or a wall, with how far
//   stair_rail_loose       (lane stairrail1) a stair's handrail with neither a wall nor balusters over 900 mm or more
//   joint_under_post       a 胴差・床梁・桁's joint at the foot of a post standing on it
//   column_through_beam    lane framefix3: a column whose foot is under the top of a beam that runs on past it (how far it is in it)
//   header_off_beam        a 受け梁 and the beam crossing over it 1 to 80 mm apart or in each other, with no column under that beam there
// Lane upperfloor1 (LoweredFloor.h upperFloorMisfits), what a lowered floor of the second storey meets:
//   lowered_floor_ceiling, lowered_floor_beam, lowered_floor_brace, lowered_floor_wall, lowered_floor_stair, lowered_floor_pipe
// Lane drawpolish4 (SiteFitWork.cpp), for the construction set's sheets only:
//   stud_short, short_piece, over_stock, joint_in_cantilever, joint_at_eaves   the frame's timbers as they are to be cut
//   floor_edge_loose       (lane subfloor1) the edges of the floor boards at walls along the joists with no timber under them
//   board_in_joists, insulation_over_joist, joist_across_entrance, balcony_beam_over_floor            heights that do not go together
//   slab_outline (a mat whose outline cannot be read: its corners' bars are not drawn, docs/lanes/codereview17.md),
//   slab_bars (the mat's bars in its thickness), vent_hole (a hole through a timber), unit_bath (larger than its room),
//   device_off_wall (a fan, a vent, a board fixed to a wall drawn away from every wall)
// Lane workset2 (SiteFitFraming.cpp), for the construction set's sheets only:
//   column_short           a column cut to the deeper beam whose end it takes, 5 to 150 mm under the beam that runs on over it
//   stud_no_top            a 間柱 with no timber within 150 mm over it; opening_no_post: a まぐさ・窓台 with neither a column nor a 間柱 at an end
//   opening_frame_room     (lane roughopen1) a window's or a door's frame with less room than it asks for between the timbers round it
//   stub_beam              a beam of 1 m or less held by the side of a through column only
//   rafter_span            a rafter's span between its supports 1.5 times the roof's usual one or more (a 母屋 left out)
//   beam_over_receiver     a 下屋's 小屋梁 higher than the 胴差 or 床梁 it goes into
//   ceiling_hatch_beam     a 天井点検口 with a beam within 450 mm over it that leaves less than 400 mm open
//   ceiling_hatch_light    (lane workset3) a light in the ceiling whose middle is less than 75 mm from a 天井点検口's edge
//   stair_edge_open        600 mm or more of a stair hole's edge on the second floor with no wall and no rail (not where the stair comes up)
//   tatami_thickness, ceiling_at_beams, insulation_no_layer   a thickness that is not given or has no place
// Lane worklist1 (SiteFitOutside.cpp), for the construction set's sheets and the check only; the distances and the sizes taken are the
// drawing's guide, no law's nor maker's:
//   outdoor_unit_meets     a 室外機・給湯器・メーター over a step or a porch, a ます's cover or a 竪樋; `to`: along its wall, clear of them
//   pipe_through_steps     a pipe (set_pipe_run) in a porch's, a stair's or a balcony's body, or 200 mm or more under a porch
//   ceiling_light_framing  a downlight's middle under 75 mm from a wall's or a post's face, or a beam within 100 mm over it; `to`: in its room
// and, already told by the check under its own name, for the sheets only:
//   bolt_in_passage (FoundationRebar.h), insulation_over_layer (SheetAgreement.h)

#include <optional>
#include <string>
#include <vector>

#include <gp_Pnt.hxx>

#include "sbr/doc/Object.h"

namespace sbr::doc {
class Document;

// The least concrete left between a bolt and a 人通口's end: the distance the app itself keeps when it places one
// (ConstructionFoundation.cpp); the drawing's guide, not a law's value.
inline constexpr double kPassageEdgeMm = 50.0;
// Lane examplefix2: a beam's joint this far or more from the face of a post standing on the beam (the frame's own joints keep it,
// ConstructionFrame.cpp), and how high over the beam's top such a post may begin (on the boards). The drawing's guide, not a law's.
inline constexpr double kJointFromPostMm = 90.0;
inline constexpr double kPostOverBeamMm = 120.0;

struct SiteFit {
  std::string kind;
  std::string text;   // where and what, in the drawings' words (one sentence without its 「。」)
  std::string todo;   // what a person can change, for the check
  std::vector<ObjectId> ids;
  gp_Pnt at;          // the place in the model
  bool elsewhere = false;  // told by another check already
  bool workOnly = false;   // lane examplefix2: for the work: on the construction set's sheets and in the check, not on the application's
  std::optional<gp_Pnt> to;  // lane sitefix1b: where its thing would go, when that can be worked out (SiteFitFix.h tries it first)
  // Lane drawfix2, for 「着工前に確かめる事」: the ones of one kind are one row there (`kinds`: the row's words, one of each kind it
  // is of; empty: a row of its own) with their names (`name`: 「S3」); `table`: the title of the table they are rows of.
  std::vector<std::string> kinds = {};
  std::string name = {}, table = {};
  int storey = 0;          // the storey it is on (floorLevelStorey: 1, 2 …); 0: not of one storey, or not known
};
std::vector<SiteFit> siteFits(const Document& document);
void siteFitsOfTheFrame(const Document& document, std::vector<SiteFit>& out);  // its part of SiteFitWork.cpp
void siteFitsOfThePlaces(const Document& document, std::vector<SiteFit>& out);  // SiteFitPlaces.cpp
void siteFitsOfTheFraming(const Document& document, std::vector<SiteFit>& out);  // lane workset2: SiteFitFraming.cpp
void siteFitsOfTheOutside(const Document& document, std::vector<SiteFit>& out);  // lane worklist1: SiteFitOutside.cpp

// Lane sitefix1b: one line for each in stage 3's list (the ones another check's row tells left out, but not a bolt in a 人通口:
// no row had it); a name for it that lasts while it is there (its kind and its place); a short title; and whether the program can
// work out how to put it right (tried only when asked, SiteFitFix.h).
bool siteFitListed(const SiteFit& fit);
std::vector<std::string> siteFitKeys(const std::vector<SiteFit>& fits);
std::string siteFitTitle(const Document& document, const SiteFit& fit);
bool siteFitFixable(const SiteFit& fit);

// The notes of one sheet (「要確認：…。」), by its name; the ones of one kind in one note, a storey's
// sheet with that storey's only.
std::vector<std::string> siteFitNotes(const std::vector<SiteFit>& fits, const std::string& sheet);
// Whether a sheet of this name has any of them to say.
bool siteFitSheet(const std::string& sheet);
// Whether a sheet of this name is one for its kind (its storey's, when it is one storey's).
bool siteFitBelongs(const SiteFit& fit, const std::string& sheet);
// The notes of the fits none of `sheets` says (the application set has no 平面詳細図, 部位の構成表 or, of some houses, 伏図).
std::vector<std::string> siteFitNotesLeft(const std::vector<SiteFit>& fits, const std::vector<std::string>& sheets);

// Lane drawreview5: the inner walls whose build-up has 間柱 (「柱・間柱 105」) with none in the model, for the sheets that count the
// 間柱; empty without a frame, or when every such wall has some.
std::string innerStudsNote(const Document& document);

// What the construction set says is not in the model, by name, so nobody looks for it on the drawing:
// the eaves' parts (軒天・鼻隠し・破風・軒樋), each with its words in the 外部仕上表 or 「未入力」; empty without a roof.
std::string absentEavesNote(const Document& document);
// An outer wall with a 通気層 but no 防水紙 among its layers: what the structure's specifications say of it, or 「未入力」;
// empty when every such wall has the layer.
std::string waterproofSheetNote(const Document& document);

// A finish's thickness as its words give it (「スタイロ畳 55」「構造用合板 24mm」「合板12＋フローリング12」): the sum of what
// is said to be a thickness; 0 when none is. Densities (16K), sizes (45×45), pitches (@303) and grades (3種) are not.
// `whole`: every part of the words had one.
double givenThickness(const std::string& words, bool* whole = nullptr);

// The place on the grid: 「Y5 通り X2〜X3」, 「X4 通り Y3」 (on both: 「X4・Y3」); the coordinates when there is no grid.
std::string gridPlace(const Document& document, const gp_Pnt& at);
}  // namespace sbr::doc
