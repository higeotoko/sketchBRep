// Lane nobori1 (docs/406 その 22, docs/lanes/nobori1.md): the 小屋組 of the timber frame dialog, per roof zone 和小屋
// or 登り梁 (two buttons with pictures), and the 登り梁's choices with a small side view of how they sit.
#pragma once

#include <functional>
#include <string>
#include <nlohmann/json.hpp>

class QWidget;

namespace sbr::app {

struct RoofFramingEditor {
  QWidget* widget = nullptr;
  // Writes roof_framing, noboribari and sections.sloped_beam into the frame's inputs (null when replacing an older
  // frame that had them and they are back to 和小屋).
  std::function<void(nlohmann::json& inputs, bool replacing)> write;
  // Lane nobori2 (nobori1 の聞く事 5): the letters the 登り梁's marks start with, as typed (A-Z, 1 to 3), or empty
  // when no 登り梁 is chosen. The dialog puts it in the project's construction overrides when it changes.
  std::function<std::string()> markPrefix;
};

// `initial`: the frame's inputs (defaults merged); `guide`: the timber guide data (roles, sections).
RoofFramingEditor makeRoofFramingEditor(QWidget* parent, const nlohmann::json& initial, const nlohmann::json& guide);

}  // namespace sbr::app
