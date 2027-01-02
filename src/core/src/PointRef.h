// Lane pointref (docs/lanes/pointref.md): points, vectors and directions in AI commands named by what is in the
// model ("this wall's corner", "the middle of edge 3", "grid X1/Y2 on 2FL") instead of world coordinates the AI
// works out itself; the edges and corners get_object lists, and measure. Internal to the command API: the
// selection of faces / edges, grid crossings, levels and bounds come from CommandApi.cpp through Hooks, so a
// reference names a face or an edge exactly as every other command does.
#pragma once

#include <functional>
#include <optional>
#include <string>

#include <gp_Pnt.hxx>
#include <gp_Vec.hxx>
#include <TopoDS_Edge.hxx>
#include <TopoDS_Face.hxx>
#include <TopoDS_Shape.hxx>
#include <nlohmann/json.hpp>

namespace sbr::api::pointref {

struct Hooks {
  std::function<TopoDS_Shape(const std::string& id)> shape;                         // world shape of an object
  std::function<std::pair<gp_Pnt, gp_Pnt>(const std::string& id)> bounds;           // world bounds (min, max)
  std::function<TopoDS_Face(const std::string& id, const nlohmann::json& sel)> face;  // as get_object numbers them
  std::function<TopoDS_Edge(const std::string& id, const nlohmann::json& sel)> edge;
  std::function<gp_Pnt(const std::string& crossing)> grid;  // "X1/Y2": the crossing (z of the grid)
  std::function<double(const std::string& level)> level;    // a level's name or id: its height
};

// A point written as an object: {"id", "corner"}, {"id", "vertex"}, {"id", "face"[, "at": "center"]},
// {"id", "edge"[, "at" | "t"]}, {"grid"}, {"from", "to"[, "t"]}; each may add "level" / "z" / "offset".
// Failures (std::runtime_error) say what is missing; nothing is guessed.
gp_Pnt point(const nlohmann::json& ref, const Hooks& hooks, const char* key);
// [x, y, z] or a reference.
gp_Pnt pointOrArray(const nlohmann::json& v, const Hooks& hooks, const char* key);
// A vector / direction written as an object: {"from", "to"} (to - from), {"id", "edge"} (start to end of the
// edge), {"id", "face"} (a planar face's outward normal, length 1); "length" scales it to that length,
// "reverse": true turns it round.
gp_Vec vector(const nlohmann::json& ref, const Hooks& hooks, const char* key);

// get_object: the object's edges (index, start, end, mid, length, straight) and corners (index, point), numbered
// as the edge / vertex selectors number them. At most `limit` of each ("edges_more" / "corners_more" tell how
// many were left out).
void describeElements(const TopoDS_Shape& world, nlohmann::json& out, int limit);

// measure: the shortest distance between two things (points, objects, faces, edges), the points where it is
// taken, the difference of those points and, for two straight edges / planar faces, the angle between them.
nlohmann::json measure(const nlohmann::json& a, const nlohmann::json& b, const Hooks& hooks);

// rotate from_direction / to_direction: the signed angle (radians) about `axis` that turns `from` onto `to`
// as seen along the axis (both projected onto the plane across it). Throws when either lies along the axis.
double turnAngle(const gp_Vec& from, const gp_Vec& to, const gp_Vec& axis);

// Whether an argument of that name is a vector / direction (a reference to it is read by vector()).
bool isVectorKey(const char* key);

// The JSON schema a point may have when references are allowed (for the command schemas).
nlohmann::json pointSchema();
// Widens a command's input schema: the point / vector properties also take a reference (pointSchema()).
void widenSchema(nlohmann::json& inputSchema);

}  // namespace sbr::api::pointref
