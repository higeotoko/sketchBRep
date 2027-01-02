// Lane speed517: a GUI test that looks once at the window a command opens (QTimer::singleShot before the command). On a slow
// machine the small 「計算しています」 window (a QProgressDialog: WorkedAhead, ProgressDialog, DrawingSetWait) may be up
// first: it is not the window, and looked at only then the window that follows would stay open for ever. Looked at again
// until the wait is over; with no wait the same as QTimer::singleShot.
// (A test of the wait itself looks for the QProgressDialog with a timer of its own.)
#pragma once

#include <QApplication>
#include <QProgressDialog>
#include <QTimer>

namespace sbr::test {

// No test asks a person whether the map round the site may be fetched (MainWindow::mayFetchMap), nor fetches it.
inline const bool kNoMapAsked = [] {
  if (!qEnvironmentVariableIsSet("SBR_TILES_ONLINE") && !qEnvironmentVariableIsSet("SBR_TILES_OFFLINE")) qputenv("SBR_TILES_OFFLINE", "1");
  return true;
}();

template <class Look>
void whenWindow(int ms, const QObject* context, Look look) {
  QTimer::singleShot(ms, context, [context, look] {
    if (qobject_cast<QProgressDialog*>(QApplication::activeModalWidget())) whenWindow(20, context, look);
    else look();
  });
}
template <class Look>
void whenWindow(int ms, Look look) {
  whenWindow(ms, qApp, look);
}

}  // namespace sbr::test
