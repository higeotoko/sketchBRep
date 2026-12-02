// C9-1 (docs/lanes/ux4.md): the plan's drawing grid and work axis (WorkGrid.h).
#include "sbr/doc/WorkGrid.h"

#include <cmath>
#include <stdexcept>

#include <nlohmann/json.hpp>

#include "sbr/doc/CommandStack.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/Modeler.h"

namespace sbr::doc {

namespace {
constexpr double kPi = 3.14159265358979323846;
}

bool WorkGrid::rotated() const { return std::abs(axisAngle) > 1e-9 || originX != 0.0 || originY != 0.0; }

WorkGrid workGridOf(const Document& document) {
  try {
    return parseWorkGrid(document.settings().workGrid);
  } catch (const std::exception&) {
    return {};
  }
}

std::string workGridJson(const WorkGrid& grid) {
  const WorkGrid d;
  nlohmann::json j = nlohmann::json::object();
  if (grid.snap != d.snap) j["snap"] = grid.snap;
  if (grid.pitch != d.pitch) j["pitch"] = grid.pitch;
  if (grid.axisAngle != d.axisAngle) j["axis_angle"] = grid.axisAngle;
  if (grid.originX != d.originX || grid.originY != d.originY) j["origin"] = nlohmann::json::array({grid.originX, grid.originY});
  return j.dump();
}

WorkGrid parseWorkGrid(const std::string& text) {
  const auto j = nlohmann::json::parse(text);
  if (!j.is_object()) throw std::runtime_error("workGrid: not an object");
  WorkGrid g;
  if (j.contains("snap")) g.snap = j.at("snap").get<bool>();
  if (j.contains("pitch")) g.pitch = j.at("pitch").get<double>();
  if (j.contains("axis_angle")) g.axisAngle = j.at("axis_angle").get<double>();
  if (j.contains("origin")) {
    const auto& o = j.at("origin");
    if (!o.is_array() || o.size() != 2) throw std::runtime_error("workGrid: origin is [x, y]");
    g.originX = o.at(0).get<double>();
    g.originY = o.at(1).get<double>();
  }
  if (const std::string problem = workGridProblem(g); !problem.empty()) throw std::runtime_error("workGrid: " + problem);
  return g;
}

std::string workGridProblem(const WorkGrid& g) {
  if (!std::isfinite(g.pitch) || g.pitch < kWorkGridMinPitch || g.pitch > kWorkGridMaxPitch)
    return "グリッドのピッチは 10〜100000 mm で指定してください";
  if (!std::isfinite(g.axisAngle) || std::abs(g.axisAngle) > 360.0) return "作業軸の角度は -360〜360 度で指定してください";
  if (!std::isfinite(g.originX) || !std::isfinite(g.originY) || std::abs(g.originX) > 1e7 || std::abs(g.originY) > 1e7)
    return "作業軸の原点が遠すぎます";
  return {};
}

Status setWorkGrid(Modeler& modeler, const WorkGrid& grid) {
  if (!std::isfinite(grid.axisAngle)) return Status::failure("作業軸の角度が数ではありません");
  WorkGrid normalized = grid;
  // One turn is the same axis: keep the angle in (-180, 180].
  normalized.axisAngle = std::remainder(grid.axisAngle, 360.0);
  if (normalized.axisAngle <= -180.0) normalized.axisAngle += 360.0;
  if (std::abs(normalized.axisAngle) < 1e-12) normalized.axisAngle = 0.0;
  if (const std::string problem = workGridProblem(normalized); !problem.empty()) return Status::failure(problem);
  const PersistentSettings before = PersistentSettings::of(modeler.document().settings());
  PersistentSettings after = before;
  after.workGrid = workGridJson(normalized);
  if (after == before) return Status::success();
  modeler.history().execute(Command{"Work Grid", {}, {}, {}, SettingsDelta{before, after}});
  return Status::success();
}

std::string workGridReport(const Document& document) {
  const WorkGrid g = workGridOf(document);
  return nlohmann::json{{"snap", g.snap},
                        {"pitch", g.pitch},
                        {"axis_angle", g.axisAngle},
                        {"origin", nlohmann::json::array({g.originX, g.originY})},
                        {"presets", nlohmann::json::array({910, 455, 303, 1000, 500})},
                        {"note", "The grid and the work axis only steer where points snap in the plan and which way "
                                 "the red / green axes run; the model, true north and the drawings do not turn."}}
      .dump();
}

std::string applyWorkGridArgs(Modeler& modeler, const std::string& argsJson) {
  const auto a = nlohmann::json::parse(argsJson, nullptr, false);
  if (!a.is_object()) throw std::invalid_argument("args: an object");
  WorkGrid g = workGridOf(modeler.document());
  const auto number = [&](const char* key) {
    if (!a.at(key).is_number()) throw std::invalid_argument(std::string("'") + key + "': a number");
    return a.at(key).get<double>();
  };
  if (a.contains("snap")) {
    if (!a.at("snap").is_boolean()) throw std::invalid_argument("'snap': true or false");
    g.snap = a.at("snap").get<bool>();
  }
  if (a.contains("pitch")) g.pitch = number("pitch");
  if (a.contains("axis_angle")) g.axisAngle = number("axis_angle");
  if (a.contains("origin")) {
    const auto& o = a.at("origin");
    if (!o.is_array() || o.size() < 2 || !o.at(0).is_number() || !o.at(1).is_number())
      throw std::invalid_argument("'origin': [x, y] in mm");
    g.originX = o.at(0).get<double>();
    g.originY = o.at(1).get<double>();
  }
  if (a.value("reset_axis", false)) g.axisAngle = 0.0, g.originX = 0.0, g.originY = 0.0;
  if (const Status s = setWorkGrid(modeler, g); !s) throw std::invalid_argument(s.message());
  return workGridReport(modeler.document());
}

gp_Ax3 workAxisFrame(const WorkGrid& grid, double z) {
  const double a = grid.axisAngle * kPi / 180.0;
  return gp_Ax3(gp_Pnt(grid.originX, grid.originY, z), gp_Dir(0, 0, 1), gp_Dir(std::cos(a), std::sin(a), 0));
}

gp_Pnt nearestGridNode(const WorkGrid& grid, const gp_Pnt& p) {
  const gp_Ax3 f = workAxisFrame(grid, p.Z());
  const gp_Vec v(f.Location(), p);
  const double u = v.Dot(gp_Vec(f.XDirection())), w = v.Dot(gp_Vec(f.YDirection()));
  const double ru = std::round(u / grid.pitch) * grid.pitch, rw = std::round(w / grid.pitch) * grid.pitch;
  return f.Location().Translated(gp_Vec(f.XDirection()) * ru + gp_Vec(f.YDirection()) * rw);
}

}  // namespace sbr::doc
