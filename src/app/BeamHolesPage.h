// Lane finishspec1 (docs/lanes/finishspec1.md): the 「梁の孔」 page of 構造・材料の入力: the rule for holes through the beams, as the person has it.
#pragma once
#include <functional>

#include "sbr/doc/BeamHoles.h"

class QWidget;
namespace sbr::app {
struct BeamHolesPage {
  QWidget* widget = nullptr;
  std::function<doc::BeamHoles()> given;
};
BeamHolesPage beamHolesPage(const doc::BeamHoles& now);
}  // namespace sbr::app
