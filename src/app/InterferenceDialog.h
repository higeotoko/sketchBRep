#pragma once
// Lane smalltools (docs/lanes/smalltools.md): the interference check's window (sbr/Interference.h). A list of the places
// where solids overlap, each drawn as a box in the 3D view; a row clicked selects the two objects and goes there.
// Read-only: nothing here changes the model. A model change clears the list until it is checked again.
#include <QDialog>
#include <QPointer>
#include <cstdint>
#include <string>
#include <vector>

class QLabel;
class QTableWidget;
class QCheckBox;

namespace sbr::app {
class MainWindow;
class Viewport;

class InterferenceDialog : public QDialog {
  Q_OBJECT
 public:
  explicit InterferenceDialog(MainWindow* window);
  ~InterferenceDialog() override;
  // Checks `ids` (empty: the whole model) and lists what it finds.
  void check(const std::vector<std::string>& ids);
  const std::string& resultJson() const { return result_; }
  QTableWidget* table() const { return table_; }

 private:
  void showRow(int row);
  void showAll();
  void clear(const QString& why);
  MainWindow* window_;
  QPointer<Viewport> viewport_;
  QLabel* scope_;
  QLabel* status_;
  QCheckBox* hidden_;
  QTableWidget* table_;
  std::vector<std::string> ids_;
  std::string result_;
  std::uint64_t sequence_ = 0;
};

}  // namespace sbr::app
