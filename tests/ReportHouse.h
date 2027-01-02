// Lane report1 (docs/lanes/structurecalc.md): a small two-storey timber house made by hand for the 構造計算書's tests (core and
// screen): 6 x 4 bays of 910 mm, a gable roof, braces at the four corners of each storey, a 布基礎, the wall calculation,
// the beams' timber and the weights of the floors, ceilings and roof. Not a real building.
#pragma once

#include <functional>
#include <nlohmann/json.hpp>
#include <string>

#include "sbr/doc/Modeler.h"

namespace sbr::test {

// `call`: a command that must succeed, giving its result.
inline void reportHouse(doc::Modeler& m, const std::function<nlohmann::json(const std::string&, nlohmann::json)>& call) {
  using nlohmann::json;
  constexpr double M = 910;
  const auto br = [](int storey, int i, int j, int u, int v) { return json{{"storey", storey}, {"from", {i, j}}, {"to", {u, v}}}; };
  const json inputs = {{"x_bays", 6}, {"y_bays", 4}, {"roof", "gable"}, {"ridge_axis", "x"},
                       {"braces", json::array({br(1, 0, 0, 1, 0), br(1, 5, 4, 6, 4), br(1, 0, 0, 0, 1), br(1, 6, 3, 6, 4), br(2, 0, 0, 1, 0),
                                               br(2, 5, 4, 6, 4), br(2, 0, 0, 0, 1), br(2, 6, 3, 6, 4)})}};
  const json made = call("generate_frame", {{"inputs", inputs}, {"preview", false}, {"expected_revision", m.history().revision()}});
  call("generate_foundation", {{"inputs", {{"frame", made.value("frame", std::string())}}}, {"preview", false}, {"expected_revision", m.history().revision()}});
  const auto floor = [](const char* id, double weight) {
    return json{{"id", id}, {"name", std::string(id) + "階"}, {"area_m2", 19.87}, {"weight_kn", weight}, {"wind_x_m2", 12}, {"wind_y_m2", 12},
                {"walls_complete", true}, {"plan", {{"x", {0, 6 * M}}, {"y", {0, 4 * M}}}}};
  };
  const auto wall = [](const char* id, const char* storey, const char* direction, json start, json end) {
    return json{{"id", id}, {"floor", storey}, {"direction", direction}, {"spec", "brace_45x90"}, {"start", start}, {"end", end}, {"height_mm", 2700},
                {"verified", true}};
  };
  call("set_wall_calculation",
       {{"inputs",
         {{"height_m", 6.5}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50}, {"input_basis", "計算テストの仮想入力（実建物ではない）"},
          {"floors", {floor("1", 40), floor("2", 20)}},
          {"walls", {wall("a", "1", "X", {0, 0}, {M, 0}), wall("b", "1", "X", {5 * M, 4 * M}, {6 * M, 4 * M}), wall("c", "1", "Y", {0, 0}, {0, M}),
                     wall("d", "1", "Y", {6 * M, 3 * M}, {6 * M, 4 * M}), wall("e", "2", "X", {0, 0}, {M, 0}), wall("f", "2", "X", {5 * M, 4 * M}, {6 * M, 4 * M}),
                     wall("g", "2", "Y", {0, 0}, {0, M}), wall("h", "2", "Y", {6 * M, 3 * M}, {6 * M, 4 * M})}}}}});
  call("set_load_inputs", {{"parts", {{"ceiling", {{"row", "ceiling_board"}}}}}});
  call("set_beam_timber", {{"roles", {{"default", {{"row", "machine/sugi/E70"}}}}}});
  call("set_project_outline", {{"items", {{"project_name", "計算書テストの家"}, {"structure", "木造"}, {"structural_method", "calculation"}}}});
}

}  // namespace sbr::test
