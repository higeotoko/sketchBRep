#include "WorkAside.h"

#include <algorithm>

#include <QEventLoop>
#include <QObject>
#include <QProgressDialog>
#include <QPushButton>
#include <QTimer>

namespace sbr::app {

void waitAside(QWidget* parent, const QString& name, const QString& title, const QString& words, Aside& state, const std::function<bool()>& ended) {
  QProgressDialog wait(words, QString(), 0, state.all, parent);
  auto* button = new QPushButton(QObject::tr("中止"));
  wait.setCancelButton(button);
  wait.setObjectName(name);
  wait.setWindowTitle(title);
  wait.setWindowModality(Qt::ApplicationModal);
  wait.setMinimumDuration(0);
  wait.setAutoClose(false);
  wait.setAutoReset(false);
  // Pressed: the window stays until the work has really ended (it reads what is on the screen behind it).
  QObject::disconnect(&wait, &QProgressDialog::canceled, &wait, &QProgressDialog::cancel);
  QObject::connect(&wait, &QProgressDialog::canceled, &wait, [&] {
    state.stop = true;
    button->setEnabled(false);
  });
  QEventLoop loop;
  QTimer poll;
  poll.setInterval(15);
  QObject::connect(&poll, &QTimer::timeout, &loop, [&] {
    if (ended()) return loop.quit();
    if (!wait.isVisible()) wait.show();  // closed by its corner: the same as 中止
    if (const int all = state.all; all > 0) wait.setMaximum(all), wait.setValue(std::min<int>(state.done, all));
  });
  poll.start();
  wait.show();
  loop.exec();
}

}  // namespace sbr::app
