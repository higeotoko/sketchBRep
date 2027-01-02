// Lane memgrow1 (docs/lanes/memgrow1.md): the same thing done again and again leaves nothing behind.
// What is asked is the heap in use (not the process's private memory: the graphics driver's buffers come and go by ±100 MB),
// with Qt's own pictures put away (QPixmapCache keeps up to 10 MB of them, then the oldest go). No time is measured.
#include <QtTest/QtTest>
#include <QApplication>
#include <QDesktopServices>
#include <QDialog>
#include <QMenu>
#include <QMenuBar>
#include <QPixmapCache>
#include <QStandardPaths>
#include <QTimer>
#include <algorithm>
#include <functional>
#include <vector>
#ifdef _WIN32
#include <windows.h>
#elif defined(__GLIBC__)
#include <malloc.h>
#endif
#include "LeftJobs.h"
#include "MainWindow.h"
#include "SheetLayoutDialog.h"
#include "Tools.h"
#include "Viewport.h"
#include "sbr/Counted.h"
#include "sbr/KeptThread.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/NativeFormat.h"
#include "sbr/doc/Schedules.h"
using namespace sbr;

namespace {
// Bytes in use in all the heaps of this process; 0 where it cannot be asked.
double heapKb() {
#ifdef _WIN32
  std::vector<HANDLE> heaps(256);
  const DWORD n = GetProcessHeaps(static_cast<DWORD>(heaps.size()), heaps.data());
  double bytes = 0;
  for (DWORD i = 0; i < n && i < heaps.size(); ++i) {
    HEAP_SUMMARY s{};
    s.cb = sizeof s;
    if (HeapSummary(heaps[i], 0, &s)) bytes += static_cast<double>(s.cbAllocated);
  }
  return bytes / 1024;
#elif defined(__GLIBC__) && (__GLIBC__ > 2 || __GLIBC_MINOR__ >= 33)
  const auto m = mallinfo2();
  return static_cast<double>(m.uordblks + m.hblkhd) / 1024;
#else
  return 0;
#endif
}

struct Item {
  QString path;
  QAction* action = nullptr;
};
void collect(const QMenu* menu, const QString& path, std::vector<Item>& out) {
  for (QAction* a : menu->actions()) {
    if (a->isSeparator()) continue;
    const QString here = path + QLatin1Char('/') + a->text();
    if (a->menu()) collect(a->menu(), here, out);
    else out.push_back({here, a});
  }
}
}  // namespace

class MemGrow1Gui : public QObject {
  Q_OBJECT
  QTimer closing_;
  int closed_ = 0;

  // Everything that was opened is closed, what was put off is done, and what the other threads were at is over.
  void settle(app::MainWindow& w) {
    for (int i = 0; i < 2; ++i) {
      for (QWidget* top : QApplication::topLevelWidgets())
        if (top != &w && top->isWindow() && top->isVisible()) top->close(), ++closed_;
      QCoreApplication::processEvents();
      QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    }
    while (app::jobsLeft() > 0) QTest::qWait(5);
    QPixmapCache::clear();
  }

  // The heap left by each time `run` is done, in KB: of several lots of a few times each the lot that left least. What is kept once,
  // or up to a limit, comes in some of them; what is left behind each time comes in them all.
  double left(app::MainWindow& w, const std::function<void()>& run) {
    constexpr int kTimes = 5, kLots = 8;
    double least = 1e300;
    for (int lot = -1; lot < kLots && least > kMost; ++lot) {
      const double before = heapKb();
      for (int i = 0; i < kTimes; ++i) {
        run();
        settle(w);
      }
      if (lot >= 0) least = std::min(least, (heapKb() - before) / kTimes);  // (the first lot: what is made once)
    }
    return least;
  }
  static constexpr double kMost = 2.0;  // KB each time: 束石 left 3.4, a window left behind 100 and more; 図面一式 up to 1.1 while its caches fill

 private slots:
  void initTestCase() {
    QStandardPaths::setTestModeEnabled(true);
    QCoreApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
    for (const char* scheme : {"file", "http", "https"}) QDesktopServices::setUrlHandler(QLatin1String(scheme), this, "opened");
    closing_.setInterval(5);
    connect(&closing_, &QTimer::timeout, this, [this] {  // a window that waits for an answer: given up
      if (QWidget* popup = QApplication::activePopupWidget()) popup->close(), ++closed_;
      if (auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget())) dialog->reject(), ++closed_;
    });
    closing_.start();
  }

  // Every window of the menus, opened and closed again and again. (束石・独立基礎計画 left 3.4 KB each time: layouts in no form.)
  // SBR_MEMGROW_FILE (a copy of a model), SBR_MEMGROW_KIND (what is chosen in it), SBR_MEMGROW_ONLY: for looking by hand.
  void aWindowOpenedAgainLeavesNothing() {
    if (heapKb() <= 0) QSKIP("the heap cannot be asked here");
    app::MainWindow w;
    w.resize(1400, 900);
    w.show();
    QVERIFY(w.modeler().createWalls({{0, 0, 0}, {5460, 0, 0}, {5460, 5460, 0}, {0, 5460, 0}, {0, 0, 0}}, 120, 2700));
    if (const QString file = qEnvironmentVariable("SBR_MEMGROW_FILE"); !file.isEmpty()) QVERIFY(w.modeler().load(file.toStdString()));
    std::vector<doc::ObjectId> chosen;
    const std::string kind = qEnvironmentVariable("SBR_MEMGROW_KIND").toStdString();
    for (const auto& o : w.modeler().document().objects())
      if (const auto it = o.attributes.find("kind"); chosen.empty() && it != o.attributes.end() && it->second == kind) chosen = {o.id};
    w.setSelection(chosen);
    QCoreApplication::processEvents();
    std::vector<Item> items;
    for (QAction* top : w.menuBar()->actions())
      if (top->menu()) collect(top->menu(), top->text(), items);
    const QString only = qEnvironmentVariable("SBR_MEMGROW_ONLY");
    QStringList grew;
    int windows = 0;
    for (const Item& item : items) {
      const auto has = [&](const char16_t* words) { return item.path.contains(QStringView(words)); };
      if (has(u"ヘルプ") || has(u"終了") || (!only.isEmpty() && !item.path.contains(only))) continue;
      const auto run = [&] {
        w.setSelection(chosen);
        item.action->trigger();
        w.activateTool(app::MainWindow::ToolId::Select);
      };
      w.setSelection(chosen);
      if (!item.action->isEnabled()) continue;
      const int before = closed_;
      run();
      settle(w);
      if (closed_ == before && only.isEmpty()) continue;  // no window: a tool, or a choice (kept in the history up to its limit)
      ++windows;
      if (const double kb = left(w, run); kb > kMost) grew << QStringLiteral("%1: %2 KB").arg(item.path).arg(kb, 0, 'f', 1);
    }
    QVERIFY2(grew.isEmpty(), qPrintable(grew.join(QLatin1Char('\n'))));
    QVERIFY(!only.isEmpty() || windows > 40);
  }

  // 図面一式 closed at once, again and again: what its thread was at ends before it has anything drawn. (Each went on to its first
  // sheet: on 例題E 60 of them were at work side by side after 60 times, 1.2 GB and more a minute later.)
  void aDrawingSetLeftAtOnceIsNotGoneOnWith() {
    doc::Modeler m;
    QVERIFY(m.generateFrame(R"({"inputs":{"x_bays":3,"y_bays":3,"storeys":2,"stock_length":3000}})"));
    const auto planned = [] { return Counted::times("drawing set planned"); };
    const auto before = planned();
    for (int i = 0; i < 5; ++i) app::SheetLayoutDialog{m, doc::DrawingSetSpec{}};
    while (app::jobsLeft() > 0) QTest::qWait(5);
    QCOMPARE(planned(), before);
    app::SheetLayoutDialog whole(m, doc::DrawingSetSpec{});
    whole.refreshNow();
    QVERIFY(whole.sheet() && planned() == before + 1);
  }

  // A save and a drawing set use the threads there are (made anew each time, NVIDIA's OpenGL kept about 70 KB for each of them).
  void theThreadsAreUsedAgain() {
    doc::Modeler m;
    for (int i = 0; i < 6; ++i) QVERIFY(m.createWalls({{0, 1000.0 * i, 0}, {3000.0 + 100 * i, 1000.0 * i, 0}}, 120, 2700));
    const auto save = [&] { QVERIFY(!doc::serializeDocument(m.document()).empty()); };
    save();
    const auto before = KeptThread::begun();
    for (int i = 0; i < 30; ++i) save();
    QCOMPARE(KeptThread::begun(), before);
    std::vector<int> made(200);  // each has a thread of its own at once, and may wait for another
    std::vector<KeptThread> outer;
    for (int i = 0; i < 20; ++i)
      outer.emplace_back([&made, i] {
        std::vector<KeptThread> inner;
        for (int j = 0; j < 10; ++j) inner.emplace_back([&made, i, j] { made[static_cast<std::size_t>(i * 10 + j)] = 1; });
        for (auto& t : inner) t.join();
      });
    for (auto& t : outer) t.join();
    QCOMPARE(std::count(made.begin(), made.end(), 1), 200);
  }

 public slots:
  void opened(const QUrl&) {}
};

QTEST_MAIN(MemGrow1Gui)
#include "test_memgrow1_gui.moc"
