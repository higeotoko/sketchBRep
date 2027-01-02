#pragma once
// Lane wallasd1 (docs/lanes/structurecalc.md): 木造 › 鉛直構面の検討: what check_wall_lines gives as tables (each line, each storey, each
// wall, what is missing) and the inputs it asks of the person (set_wall_line_inputs), saved as one undo step.
#include <QDialog>
#include <nlohmann/json.hpp>
#include <string>

#include "sbr/Types.h"

class QCheckBox;
class QLabel;
class QLineEdit;
class QTableWidget;
class QTabWidget;
class QTextBrowser;
namespace sbr::app {
class MainWindow;
class WallLineDialog : public QDialog {
  Q_OBJECT
 public:
  explicit WallLineDialog(MainWindow* window);
  void reload();         // the inputs and the results from the model
  Status applyInputs();  // the inputs into the model (one undo step), then the results again
  const std::string& reportJson() const { return report_; }

 private:
  Status inputs(std::string& out) const;
  void showResults();
  void addBeam(const nlohmann::json& beam);
  MainWindow* window_;
  std::string report_;
  QTabWidget* tabs_;
  QLabel* status_;
  QTableWidget *lines_, *storeys_, *walls_, *forces_, *braces_, *beams_;
  QTextBrowser *missing_, *notes_;
  QLineEdit *driftBoard_, *driftLath_, *driftSource_, *lengthStandard_, *lengthC_, *lengthT_, *lengthSource_, *section_, *sectionSource_, *postsBasis_;
  QCheckBox *posts_, *windTorsion_;
};
}  // namespace sbr::app
