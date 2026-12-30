// Lane finishspec1 (docs/lanes/finishspec1.md): the 「決まった項目」 of the 特記仕様書の入力: each usual item with the sentences to tick and their blanks.
#pragma once
#include <functional>

#include <QString>

#include "sbr/doc/SpecClauses.h"

class QWidget;
namespace sbr::app {
struct SpecClausesPage {
  QWidget* widget = nullptr;
  std::function<doc::SpecChoices()> chosen;
  std::function<bool(const QString& work, const QString& item)> show;  // false: not one of these
};
SpecClausesPage specClausesPage(const doc::SpecChoices& now);
}  // namespace sbr::app
