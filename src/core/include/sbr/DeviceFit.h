// Lane wallsfirst2 (docs/lanes/wallsfirst2.md): the devices put where the program's own checks want them, so that the one who asks
// needs no coordinates: a 給気口・換気扇 whose hole meets a column, a stud, a brace or a window moved along its wall; a 住宅用防災機器
// too near a wall, a beam or an outlet moved within its room; one proposed in each place the law or the ordinance asks for and none
// is. Every place given is tried on a copy with deviceHoleIssues() and homeFireAlarms(): the values are theirs.
#pragma once
#include <nlohmann/json.hpp>

namespace sbr::doc { class Modeler; }

namespace sbr::construction {
// {preview (true), expected_revision, ids?, alarms (true: propose the missing ones)} -> {moves, adds, left, apply | -}.
// Throws std::runtime_error in Japanese.
nlohmann::json fitDevices(doc::Modeler& m, const nlohmann::json& args);
}  // namespace sbr::construction
