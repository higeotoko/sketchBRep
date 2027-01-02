#pragma once
#include <QPointer>
#include <string>
#include <vector>

#include "PanelDock.h"

class QCheckBox;
class QLabel;
class QTableWidget;
class QTabWidget;
namespace sbr::app {
class CheckTable;
class MainWindow;
class MemberResultsView;
class Viewport;
// Read-only structural overview: wall quantity bars per storey and direction,
// markers from the frame check and the support paths, the checks not computed yet,
// and the same items drawn over the model. Nothing here edits the model; any model
// change clears the drawing at once until the user updates it again.
class StructureDiagnosticsPanel : public PanelDock {
  Q_OBJECT
 public:
  explicit StructureDiagnosticsPanel(MainWindow* window);
  ~StructureDiagnosticsPanel() override;
  void refresh();
  void invalidate();
  const std::string& resultJson() const { return result_; }
  // Lane structview1 (docs/lanes/structurecalc.md): the page 「梁の検定」 (the 許容応力度計算's result of each beam) in front, or this panel's own.
  void showMembers(bool members);
  void selectionChanged(const std::vector<std::string>& ids);
  MemberResultsView& members() { return *members_; }

 private:
  void populate();
  void drawOverlay();
  MainWindow* window_;
  // The viewport can be destroyed before this panel when the window closes:
  // every drawing call goes through this guarded pointer.
  QPointer<Viewport> viewport_;
  void clearDrawing();
  void turned(bool shown);  // another page, shown or hidden: one page's colours at a time
  bool ownPage() const;
  QTabWidget* pages_ = nullptr;
  MemberResultsView* members_ = nullptr;
  QLabel* status_;
  QLabel* wallNotice_;
  QLabel* unassessed_;
  QCheckBox* overlay_;
  QCheckBox* frameMarks_;
  QCheckBox* supportMarks_;
  QCheckBox* quarterBands_;
  QTableWidget* quarter_;
  QTableWidget* walls_;
  CheckTable* markers_;
  std::string result_;
  long long sequence_ = -1;
};
}  // namespace sbr::app
