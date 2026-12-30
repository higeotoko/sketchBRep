#include "WindowFit.h"

#include <algorithm>

#include <QApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QEvent>
#include <QFileDialog>
#include <QGuiApplication>
#include <QMessageBox>
#include <QPointer>
#include <QScreen>
#include <QScrollArea>
#include <QScrollBar>
#include <QTimer>
#include <QVBoxLayout>
#include <vector>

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
// Lane uiwin5: a window whose fields need more height than the screen has cannot be made smaller: its buttons were under the edge
// (布基礎計画 746 px, 配筋 758 px on a 1280 x 720 screen). All but the row of buttons at its foot goes into a scroll area.
void scrollWhenTooTall(QDialog* dialog) {
  auto* all = qobject_cast<QVBoxLayout*>(dialog->layout());
  if (!all || all->count() < 2 || !dialog->screen() || qobject_cast<QMessageBox*>(dialog) || qobject_cast<QFileDialog*>(dialog)) return;
  const int frame = std::max(0, dialog->frameGeometry().height() - dialog->geometry().height());
  const int most = dialog->screen()->availableGeometry().height() - frame;
  if (dialog->minimumSizeHint().height() <= most && dialog->minimumHeight() <= most) return;
  // The foot: from the last item back to the one with the box of buttons.
  int foot = -1;
  const auto hasButtons = [](QLayoutItem* item) {
    if (qobject_cast<QDialogButtonBox*>(item->widget())) return true;
    if (auto* row = item->layout())
      for (int k = 0; k < row->count(); ++k)
        if (qobject_cast<QDialogButtonBox*>(row->itemAt(k)->widget())) return true;
    return false;
  };
  for (int i = all->count() - 1; i > 0 && foot < 0; --i)
    if (hasButtons(all->itemAt(i))) foot = i;
  if (foot < 1) return;
  std::vector<QPointer<QWidget>> order;  // Tab goes as before
  for (QWidget* w = dialog->nextInFocusChain(); w && w != dialog; w = w->nextInFocusChain()) order.emplace_back(w);
  const QPointer<QWidget> focus = dialog->focusWidget();
  auto* content = new QWidget;
  auto* inner = new QVBoxLayout(content);
  inner->setContentsMargins(0, 0, 0, 0);
  inner->setSpacing(all->spacing());
  for (int i = 0; i < foot; ++i) {
    const int stretch = all->stretch(0);
    QLayoutItem* item = all->takeAt(0);
    const Qt::Alignment alignment = item->alignment();
    if (QWidget* w = item->widget()) {
      const bool hidden = w->isHidden();
      inner->addWidget(w, stretch, alignment);
      w->setVisible(!hidden);
      delete item;
    } else if (QLayout* line = item->layout()) {
      inner->addLayout(line, stretch);
    } else {
      inner->addItem(item);
    }
  }
  auto* scroll = new QScrollArea(dialog);
  scroll->setObjectName(QStringLiteral("dialogScroll"));
  scroll->setFrameShape(QFrame::NoFrame);
  scroll->setWidgetResizable(true);
  scroll->setWidget(content);
  scroll->setMinimumWidth(std::min(content->minimumSizeHint().width() + scroll->verticalScrollBar()->sizeHint().width(), dialog->screen()->availableGeometry().width() - 40));
  all->insertWidget(0, scroll, 1);
  scroll->show();
  dialog->setMinimumHeight(0);
  all->activate();
  for (std::size_t i = 1; i < order.size(); ++i)
    if (order[i - 1] && order[i]) QWidget::setTabOrder(order[i - 1], order[i]);
  if (focus) focus->setFocus(Qt::OtherFocusReason);
}

class DialogFitter : public QObject {
 public:
  using QObject::QObject;

 protected:
  bool eventFilter(QObject* watched, QEvent* event) override {
    if (event->type() == QEvent::Show)
      if (auto* dialog = qobject_cast<QDialog*>(watched); dialog && dialog->isWindow())
        QTimer::singleShot(0, dialog, [dialog] {
          scrollWhenTooTall(dialog);
          fitWindowToScreen(dialog);
        });  // once its size and frame are given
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
