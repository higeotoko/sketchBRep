#include "DialogButtons.h"

#include <algorithm>
#include <vector>

#include <QAbstractButton>
#include <QApplication>
#include <QBoxLayout>
#include <QDialog>
#include <QDialogButtonBox>
#include <QEvent>
#include <QMessageBox>
#include <QPointer>
#include <QTimer>

namespace sbr::app {
namespace {
constexpr const char* kPlace = "sbrButtonPlace";

void arrange(QDialogButtonBox* box) {
  auto* line = qobject_cast<QHBoxLayout*>(box->layout());
  if (!line || box->orientation() != Qt::Horizontal || qobject_cast<QMessageBox*>(box->window())) return;
  std::vector<QAbstractButton*> left, main, apply, no, reject, actions;
  for (QAbstractButton* b : box->buttons()) {
    const QString place = b->property(kPlace).toString();
    const auto role = box->buttonRole(b);
    if (place == QStringLiteral("other")) left.push_back(b);
    else if (place == QStringLiteral("main")) main.push_back(b);
    else if (role == QDialogButtonBox::AcceptRole || role == QDialogButtonBox::YesRole) main.push_back(b);
    else if (role == QDialogButtonBox::ApplyRole) apply.push_back(b);
    else if (role == QDialogButtonBox::NoRole) no.push_back(b);
    else if (role == QDialogButtonBox::RejectRole) reject.push_back(b);
    else if (role == QDialogButtonBox::ActionRole) actions.push_back(b);
    else left.push_back(b);  // 既定に戻す, 消す, ヘルプ
  }
  // (buttons() gives them by role; the ones of a role in the order they were added)
  if (main.empty() && apply.empty() && !actions.empty()) {
    main.push_back(actions.front());
    actions.erase(actions.begin());
  }
  left.insert(left.end(), actions.begin(), actions.end());
  while (QLayoutItem* item = line->takeAt(0)) delete item;  // the items only: the buttons are the box's
  std::vector<QAbstractButton*> order;
  for (auto* b : left) line->addWidget(b), order.push_back(b);
  line->addStretch(1);
  for (const auto* group : {&main, &apply, &no, &reject})
    for (auto* b : *group) line->addWidget(b), order.push_back(b);
  // Tab goes as they are read, the window's own thing first.
  std::rotate(order.begin(), order.begin() + static_cast<std::ptrdiff_t>(left.size()), order.end());
  for (std::size_t i = 1; i < order.size(); ++i) QWidget::setTabOrder(order[i - 1], order[i]);
}

class Arranger : public QObject {
 public:
  using QObject::QObject;

 protected:
  bool eventFilter(QObject* watched, QEvent* event) override {
    if (event->type() == QEvent::Show || event->type() == QEvent::StyleChange || event->type() == QEvent::ChildAdded) {
      if (auto* box = qobject_cast<QDialogButtonBox*>(watched)) {
        if (event->type() == QEvent::Show) arrange(box);
        else if (box->isVisible())  // Qt lays it out anew itself: after it
          QTimer::singleShot(0, box, [box] { arrange(box); });
      }
    }
    return QObject::eventFilter(watched, event);
  }
};
}  // namespace

void installDialogButtons() {
  if (qApp && !qApp->findChild<QObject*>(QStringLiteral("dialogButtons"), Qt::FindDirectChildrenOnly)) {
    auto* arranger = new Arranger(qApp);
    arranger->setObjectName(QStringLiteral("dialogButtons"));
    qApp->installEventFilter(arranger);
  }
}

void markMain(QAbstractButton* button) { button->setProperty(kPlace, QStringLiteral("main")); }
void markOther(QAbstractButton* button) { button->setProperty(kPlace, QStringLiteral("other")); }

}  // namespace sbr::app
