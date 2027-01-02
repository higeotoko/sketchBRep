#pragma once
#include <QPointer>
#include <string>

#include "PanelDock.h"
#include "sbr/doc/Overlays.h"

class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QTableWidget;
class QVBoxLayout;
namespace sbr::app {
class CheckTable;
class MainWindow;
class Viewport;
// Lane visual1 (docs/lanes/visual1.md, docs/406 その 20): 表示 › 重ねて見せる. The colours of doc::overlayOf laid over
// the model (3D and the plan view alike): the kind chosen, the bound of 「少ない」, the legend, the thresholds in words
// and 「余裕の目安（基準を満たすという判定ではない）」. A row clicked lights its objects; double-click selects them and brings them
// into view. Nothing here edits the model: a model change clears the colours until 更新.
class OverlayPanel : public PanelDock {
  Q_OBJECT
 public:
  explicit OverlayPanel(MainWindow* window);
  ~OverlayPanel() override;
  void refresh();    // the colours of the kind chosen: kept while the model is unchanged, else worked out
  void recompute();  // worked out from the model whatever (モデルから更新, another kind)
  void invalidate();
  void setKind(const std::string& kind);  // walls / columns / permit (as overlayKinds)
  const doc::Overlay& overlay() const { return overlay_; }

 private:
  void regrade();  // new bounds: the grades follow, nothing worked out again
  void populate();
  void draw();
  void light(int row);
  void clearDrawing();
  MainWindow* window_;
  QPointer<Viewport> viewport_;  // the viewport can go first when the window closes
  QComboBox* kind_;
  QDoubleSpinBox* lowFrom_;
  QDoubleSpinBox* nearMm_;  // height / fire: how near counts as 「近い」
  QLabel* guide_;
  QLabel* thresholds_;
  QVBoxLayout* legend_;
  QLabel* notes_;
  QLabel* status_;
  CheckTable* table_;
  doc::Overlay overlay_;
  long long sequence_ = -1;
};
}  // namespace sbr::app
