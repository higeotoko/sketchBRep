#pragma once
// Lane gui2 (docs/453 §2.3, docs/lanes/gui2.md): what the screen tells of a timber frame's member when it is clicked,
// and of a frame made from walls when the walls changed since. The same reading answers the AI (member_info's
// frame_notes, frame_from_walls), so the screen and the AI say the same thing.
//
// The notes of a member come from what the frame was made with (never worked out again from the shape):
// - the frame's member_notes (generate_frame keeps them by frame key: an interior wall's stud with no 横架材 over its
//   head, no_head);
// - a frame made from walls: the beams under a second storey's column or wall over a room (sizeWallFrameBeams: the
//   section chosen from the table, or 要確認 and why);
// - the bearing wall (add_bearing_wall) the member was made for, which the panel offers to take away.
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "sbr/doc/Document.h"

namespace sbr::doc { class Modeler; }

namespace sbr::construction {
// For each selected object that is a member of a timber frame (or holds a bearing wall's tag):
// [{id, frame, key?, bearing_wall?, notes: [{code, status, text}]}]. Objects with nothing to tell are left out.
nlohmann::json frameMemberNotes(const doc::Document& d, const std::vector<doc::ObjectId>& selection);
// The frame (the group with the construction frame) an object belongs to, or empty.
doc::ObjectId frameRootOf(const doc::Document& d, const doc::ObjectId& id);
// frame_from_walls' staleness, kept while the document stays the same (Document::kept): {frames: [{frame, name, stale,
// changed?, text?}]}, one row for each frame made from walls.
nlohmann::json wallFramesStale(const doc::Modeler& m);
// The part of the frame a generate_frame input the walls decide stands for, said in Japanese (stale's changed keys).
std::string frameInputPartName(const std::string& key);
}  // namespace sbr::construction
