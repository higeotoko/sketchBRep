#pragma once

#include <QDockWidget>
#include <QPointer>

class QMainWindow;

namespace sbr::app {

// Logical pixels: deliberate edge docking, with a little hysteresis so a
// hand tremor does not flash the preview on and off.
Qt::DockWidgetArea panelDockTarget(const QRect& bounds, const QPoint& position,
                                  Qt::DockWidgetAreas allowed, Qt::DockWidgetArea previous = Qt::NoDockWidgetArea);

class PanelTitleBar;
class DockPreview;

// Standard Qt docking/resizing, with a themed title bar and a lightweight
// edge preview. Dragging never rearranges the model view until release.
class PanelDock : public QDockWidget {
  Q_OBJECT
 public:
  explicit PanelDock(const QString& title, QWidget* parent);
  ~PanelDock() override;
  // Lane uilayout1: the word on its tab while docked (「属性」); its title bar and its own window keep the whole title.
  void setTabTitle(const QString& tab);
  const QString& fullTitle() const { return fullTitle_; }
  // In sight: a window of its own, or the tab in front (Qt keeps a panel behind another "visible", off the window).
  bool inFront() const;
  // The size of its own window when it is first floated (in the column it is narrower); the one given by hand after.
  void setFloatSize(const QSize& size) { floatSize_ = size; }
  QSize floatSize() const { return floatSize_; }
 signals:
  void placed(Qt::DockWidgetArea area);     // put there by hand (dragged, or back from floating)
  void floatChosen(bool floating);          // by its button or a double click on its title
 protected:
  bool eventFilter(QObject* watched, QEvent* event) override;
  void hideEvent(QHideEvent* event) override;
  void paintEvent(QPaintEvent* event) override;
 private:
  friend class PanelTitleBar;
  void startDrag(const QPoint& global, const QPoint& offset);
  void moveDrag(const QPoint& global, Qt::KeyboardModifiers modifiers);
  void endDrag(bool cancel);
  void toggleFloating();
  void dockAt(Qt::DockWidgetArea area, bool restoreTabs = false);
  QRect dockBounds() const;
  void clearPreview(bool animated = false);
  void showTitle();
  QMainWindow* host_;
  QString fullTitle_, tabTitle_;
  QPointer<DockPreview> preview_;
  QPointer<DockPreview> outgoingPreview_;
  QPointer<QDockWidget> tabPeer_;
  Qt::DockWidgetArea lastArea_ = Qt::RightDockWidgetArea;
  Qt::DockWidgetArea target_ = Qt::NoDockWidgetArea;
  QPoint press_, offset_;
  QRect before_;
  QSize floatSize_;
  bool pressed_ = false;
  bool dragging_ = false;
  bool wasFloating_ = false;
  bool committingDock_ = false;
};

}  // namespace sbr::app
