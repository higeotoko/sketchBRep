#include "WindowFit.h"

#include <algorithm>

#include <QApplication>
#include <QDialog>
#include <QEvent>
#include <QGuiApplication>
#include <QScreen>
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

}  // namespace sbr::app
