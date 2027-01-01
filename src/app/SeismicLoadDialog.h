#pragma once
// Lane seismic1 (docs/lanes/seismic1.md): ツール › 木造 › 建物の重さと地震力…: the building's weight taken off by part and storey,
// the 地震力 Qi of 令第88条 worked out from it (sbr/doc/SeismicLoad.h, the same values as the AI's seismic_load), and the
// inputs it needs that have no other window.
#include "InputLinks.h"

#include <cstdint>
#include <nlohmann/json_fwd.hpp>
#include <string>

class QComboBox;
class QLabel;
class QLineEdit;
class QTableWidget;
class QTabWidget;
class QTextBrowser;

namespace sbr::app {
class MainWindow;

class SeismicLoadDialog : public InputDialog {
  Q_OBJECT
 public:
  explicit SeismicLoadDialog(MainWindow* window);
  void showInputs();  // lane blankwalk5: opened at 「足りない値の入力」
  // What is in the fields put into the model (one undo step) and worked out again. False, with why on the window, when refused.
  bool applyInputs();
  // The tables from the model as it stands (the fields too).
  void reload();

 private:
  nlohmann::json changes() const;
  void goTo(const QString& target);  // a missing input's link (InputLinks.h)
  MainWindow* window_;
  QTabWidget* tabs_;
  QTableWidget *result_, *parts_, *others_, *storeys_;
  QLabel *factors_, *status_;
  QTextBrowser* working_;
  QComboBox *soil_, *soft_, *snow_;
  QLineEdit *soilSource_, *height_, *snowSource_;
};

}  // namespace sbr::app
