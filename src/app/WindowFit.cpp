#include "WindowFit.h"

#include <algorithm>

#include <QApplication>
#include <QDialog>
#include <QDockWidget>
#include <QEvent>
#include <QGuiApplication>
#include <QMainWindow>
#include <QPointer>
#include <QScreen>
#include <QScrollArea>
#include <QTimer>

namespace sbr::app {

void fitWindowToScreen(QWidget* window) {
  if (!window || window->isMaximized() || window->isFullScreen()) return;
  QScreen* screen = window->screen() ? window->screen() : QGuiApplication::primaryScreen();
  if (!screen) return;
  const QRect area = screen->availableGeometry();
  // The frame (title bar and borders) is outside geometry(): kept inside the work area too.
  const QRect frame = window->frameGeometry(), inner = window->geometry();
  const int extraW = std::max(0, frame.width() - inner.width()), extraH = std::max(0, frame.height() - inner.height());
  const int w = std::min(inner.width(), area.width() - extraW), h = std::min(inner.height(), area.height() - extraH);
  if (w != inner.width() || h != inner.height()) window->resize(w, h);
  QRect now = window->frameGeometry();
  QPoint at = now.topLeft();
  if (now.right() > area.right()) at.setX(area.right() - now.width() + 1);
  if (now.bottom() > area.bottom()) at.setY(area.bottom() - now.height() + 1);
  at.setX(std::max(at.x(), area.left()));
  at.setY(std::max(at.y(), area.top()));
  if (at != now.topLeft()) window->move(at);
}

namespace {
class DialogFitter : public QObject {
 public:
  using QObject::QObject;

 protected:
  bool eventFilter(QObject* watched, QEvent* event) override {
    if (event->type() == QEvent::Show)
      if (auto* dialog = qobject_cast<QDialog*>(watched); dialog && dialog->isWindow())
        QTimer::singleShot(0, dialog, [dialog] { fitWindowToScreen(dialog); });  // once its size and frame are given
    return QObject::eventFilter(watched, event);
  }
};
}  // namespace

void keepDialogsOnScreen() {
  if (!qApp || qApp->findChild<QObject*>(QStringLiteral("dialogFitter"), Qt::FindDirectChildrenOnly)) return;
  auto* fitter = new DialogFitter(qApp);
  fitter->setObjectName(QStringLiteral("dialogFitter"));
  qApp->installEventFilter(fitter);
}

void placeReviewDock(QMainWindow* window, QDockWidget* dock, QDockWidget* properties, int width) {
  if (!window || !dock) return;
  // The content scrolls: its minimum height no longer pushes the window down.
  if (QWidget* content = dock->widget(); content && !qobject_cast<QScrollArea*>(content)) {
    auto* scroll = new QScrollArea;
    scroll->setObjectName(dock->objectName() + QStringLiteral("Scroll"));
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidget(content);
    dock->setWidget(scroll);
  }
  // Another review panel open on the right: a tab beside it. Else a column of its own, beside the properties.
  QDockWidget* beside = nullptr;
  for (QDockWidget* other : window->findChildren<QDockWidget*>())
    if (other != dock && other != properties && other->isVisible() && !other->isFloating() &&
        window->dockWidgetArea(other) == Qt::RightDockWidgetArea && other->property("sbrReviewDock").toBool())
      beside = other;
  if (properties && !dock->property("sbrReviewDock").toBool())
    // Lane uifix3: closed with ✕, its column went to the properties beside it and the 3D stayed as narrow (the right side keeps
    // its width). The properties keep the width they had, so the 3D gets it back.
    QObject::connect(dock, &QDockWidget::visibilityChanged, properties, [window, dock, properties](bool visible) {
      if (visible || !dock->isHidden() || !properties || !properties->isVisible() || dock->isFloating() || properties->isFloating()) return;
      for (QDockWidget* other : window->findChildren<QDockWidget*>())
        if (other != dock && other->property("sbrReviewDock").toBool() && !other->isHidden() && !other->isFloating()) return;
      const int width = properties->width();
      QTimer::singleShot(0, properties, [window, properties, width] {
        if (properties->isVisible() && !properties->isFloating()) window->resizeDocks({properties}, {width}, Qt::Horizontal);
      });
    });
  dock->setProperty("sbrReviewDock", true);
  // Lane uxreview1 (A-1): added across (Qt::Horizontal) for its own column. splitDockWidget(properties, dock) put both inside
  // the properties' tab group (属性｜タグ｜マテリアル), as a tab with no tab to press: neither could be seen or brought back.
  if (window->dockWidgetArea(dock) == Qt::NoDockWidgetArea) window->addDockWidget(Qt::RightDockWidgetArea, dock, Qt::Horizontal);
  if (beside) window->tabifyDockWidget(beside, dock);
  dock->show();
  dock->raise();
  fitWindowToScreen(window);
  if (beside || dock->isFloating()) return;
  // Both columns are given a width (one alone let the empty properties take the panel's), a third of the window at most for
  // the panel, so that a small window keeps a place to draw. Once laid out: at start-up the columns do not exist yet.
  const auto share = [window = QPointer<QMainWindow>(window), dock = QPointer<QDockWidget>(dock),
                      properties = QPointer<QDockWidget>(properties), width] {
    if (!window || !dock || dock->isFloating()) return;
    QList<QDockWidget*> docks{dock};
    QList<int> widths{std::min(width, std::max(440, window->width() / 3))};
    if (properties && !properties->isFloating() && window->dockWidgetArea(properties) == window->dockWidgetArea(dock)) {
      docks.prepend(properties);
      widths.prepend(320);
    }
    window->resizeDocks(docks, widths, Qt::Horizontal);
  };
  share();
  QTimer::singleShot(0, window, share);
}

}  // namespace sbr::app
