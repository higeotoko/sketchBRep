#pragma once
// Lane wallframe (M-6, docs/lanes/wallframe.md, docs/lanes/framerules.md §5.5.4): the timber frame made from the walls
// drawn. The walls' lines, corners, T and cross junctions and openings are read into generate_frame's inputs - the grid
// (the walls' lines, filled at the module; an existing grid is used as it is), the first storey's plan (the cells the
// outer walls close), the second storey's, the columns at the interior walls' junctions, free ends and along long
// walls, the interior sills under the first storey's interior walls, the openings (G-1〜G-7 as generate_frame), and the
// points of the second storey's outline over a room of the first (the column there stands on the beam) - so the frame
// is made by the same generator, with the same rules, as one from a grid. The beams that carry a second storey's column
// over a room are sized from the section table by the reference check (check_upper_column_beams) when the timber is
// known, else told as 要確認.
#include <vector>
#include <nlohmann/json.hpp>
#include <string>

#include "sbr/doc/Document.h"

namespace sbr::doc { class Modeler; }

namespace sbr::construction {
// generate_frame's from_walls (true or {walls?, module?, column_pitch?, interior_sills?, size_beams?, grid?}):
// {inputs: generate_frame inputs, report: what was read from which wall, warnings}. Throws std::runtime_error with
// the reason and how to put it right when the walls do not make a frame (not closed, a second storey that is not a
// rectangle or reaches past the first, more than two storeys).
nlohmann::json wallFrameInputs(const doc::Modeler& m, const nlohmann::json& options, const std::string& replacing = {});
// The beams that carry a second storey's column over a room of the first, sized on a scratch copy: a deeper section of
// the role's table (roles.json) while the reference check says over, member_sections added to `args.inputs`. Writes
// `report.beams` (each beam: key, role, section, status chosen | within | 要確認 and why).
void sizeWallFrameBeams(const doc::Modeler& m, nlohmann::json& args, nlohmann::json& report);
// What the frame `frame` has on each wall of the report: the members standing on its line in its storey, by role, and
// its columns' grid points.
nlohmann::json wallFrameMembers(const doc::Document& d, const std::string& frame, const nlohmann::json& report);
// frame_from_walls (read back): each frame made from walls: its record, the members per wall now, and whether the walls
// still read as they did (stale: what changed).
nlohmann::json frameFromWalls(const doc::Modeler& m);
// Lane guide2: the frames made from the walls that agree with them now (frameFromWalls' stale false); and one's record with the
// walls as they are, "" when it cannot be read: an opening whose columns went along leaves the frame in step with its walls.
std::vector<std::string> framesInStepWithWalls(const doc::Modeler& m);
std::string frameRecordInStep(const doc::Modeler& m, const std::string& frame);
}  // namespace sbr::construction
