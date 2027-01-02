// Lane floor1 (docs/lanes/structurecalc.md): ツール › 木造 › 水平構面（床・屋根）の検定: the inputs (how the floors and roofs are made,
// the wall lines' shares, the joints), the bays' check with the Q and M diagrams, the joints' pull and the working
// (sbr/doc/FloorDiaphragm.h: the same as the AI's floor_diaphragm). 「入れた値で計算」 is one undo step.
#pragma once

#include <QDialog>
#include <QWidget>
#include <nlohmann/json.hpp>
#include <string>

class QComboBox;
class QLabel;
class QLineEdit;
class QTableWidget;
class QTabWidget;
class QTextBrowser;

namespace sbr::app {
class MainWindow;

// The shear of one direction and case along the plane, with ±Qa of each bay (dashed), the lines' names below; M under it.
class DiaphragmDiagram : public QWidget {
  Q_OBJECT
 public:
  explicit DiaphragmDiagram(QWidget* parent = nullptr);
  void show(const nlohmann::json& direction, const QString& loadCase);  // "k" | "w"
  bool drawn() const { return drawn_; }

 protected:
  void paintEvent(QPaintEvent* event) override;

 private:
  nlohmann::json direction_;
  std::string case_ = "k";
  bool drawn_ = false;
};

class FloorDiaphragmDialog : public QDialog {
  Q_OBJECT
 public:
  explicit FloorDiaphragmDialog(MainWindow* window);
  bool applyInputs();  // what is on the window into the model; false: refused, told in the status

 private:
  void reload();
  void showDiagram();
  nlohmann::json changes() const;

  MainWindow* window_;
  nlohmann::json report_;
  QTabWidget* tabs_;
  QTableWidget *surfaces_, *lines_, *joints_, *bays_, *pulls_;
  QComboBox *plate_, *which_;
  QLineEdit *unit_, *unitSource_, *friction_, *frictionSource_;
  QComboBox* reverse_;
  DiaphragmDiagram* diagram_;
  QTextBrowser* working_;
  QLabel* status_;
};

}  // namespace sbr::app
