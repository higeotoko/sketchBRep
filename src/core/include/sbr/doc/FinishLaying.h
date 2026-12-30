// Lane fitout1 (docs/lanes/fitout1.md): the way a floor's and a boarded ceiling's boards run and where the laying starts, as a
// person gives them (RoomFinish), drawn as an arrow and a ring on the construction set's 平面詳細図 and 天井伏図.
#pragma once

#include <functional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include <gp_Pnt.hxx>
#include <gp_Pnt2d.hxx>
#include <gp_Trsf.hxx>

#include "sbr/draw/Drawing.h"

namespace sbr::doc {
struct RoomFinish;

// The words a start is kept by, and as people say them: {"bottom_left", "左下の隅"} …
const std::vector<std::pair<std::string, std::string>>& layingStarts();
// An angle as it is kept: 0 "x", 90 "y", else degrees in [0, 180) ("45").
std::string layingAngleWord(double degrees);
double layingAngle(const std::string& direction);  // degrees; "x" 0, "y" 90
std::string layingDirectionLabel(const std::string& direction);  // 「図の左右」「図の上下」「斜め 45°」
std::string finishLayingProblem(const RoomFinish& finish);       // why it cannot be kept; empty: it can
// Lane codereview15: a room's "room_finish" (its JSON) as it is in the mirrored plan: a slanted way slants the other way, a corner is the
// other one. `mirror`: in the world, across an upright plane.
std::string mirroredLaying(const std::string& finish, const gp_Trsf& mirror);
// Whether the words of a finish are of boards with a direction (フローリング, 縁甲板, 羽目板 …).
bool boardedFinish(const std::string& words, bool ceiling);

struct LayingRoom {
  std::string name, finish, direction, start;
  std::vector<gp_Pnt> outline;  // world, the walls' faces
};
// Draws each room's clear of what is `around`; `keep` takes the items (kept clear of from then on). The notes for the
// sheet: what the marks mean, the rooms whose boards have no direction or start given, those with no place for the marks.
std::vector<std::string> addLayingMarks(const std::vector<LayingRoom>& rooms, bool ceiling, double unit,
                                        const std::function<gp_Pnt2d(const gp_Pnt&)>& uv,
                                        const std::function<std::vector<draw::Item>(const gp_Pnt2d&, const gp_Pnt2d&)>& around,  // what is drawn in a box
                                        const std::function<void(std::vector<draw::Item>&&)>& keep);
}  // namespace sbr::doc
