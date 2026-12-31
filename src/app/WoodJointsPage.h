// Lane stdspec3 (docs/lanes/stdspec3.md): the 「継手・仕口」 page of 構造・材料の入力: how the timber joints are cut, as the person has it.
#pragma once
#include <functional>

#include "sbr/doc/WoodJoints.h"

class QWidget;
namespace sbr::doc {
class Document;
}
namespace sbr::app {
struct WoodJointsPage {
  QWidget* widget = nullptr;
  std::function<doc::WoodJoints()> given;
};
WoodJointsPage woodJointsPage(const doc::Document& document);
}  // namespace sbr::app
