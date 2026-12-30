// Lane exchange2, second round (docs/lanes/exchange2.md) on the screen: one file open in two windows, a recovered work beside a
// file changed meanwhile, a recovery that cannot be kept again, and the PDF of a set (whole or the one before; its paper).
#include <QtTest/QtTest>
#include <QMessageBox>
#include <QPushButton>
#include <QRegularExpression>
#include <QTemporaryDir>
#include <QTimer>

#include <filesystem>

#ifndef _WIN32
#include <csignal>
#include <sys/resource.h>
#endif

#include "DrawingExport.h"
#include "MainWindow.h"
#include "sbr/doc/NativeFormat.h"

using namespace sbr;
using app::MainWindow;

namespace {
QByteArray bytesOf(const QString& path) {
  QFile f(path);
  return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}
void slab(MainWindow& w, const char* name) {  // beside the ones before: laid over one another they would become one
  geom::SketchPlane plane = geom::SketchPlane::ground();
  static int count = 0;
  plane.origin = gp_Pnt(1000.0 * ++count, 0, 0);
  QVERIFY(w.modeler().createRectangle(plane, 500, 400, name).ok());
}
// Presses `button` in the question about a changed file; false in `asked` when it never came.
void answer(const QString& button, bool& asked) {
  QTimer::singleShot(300, qApp, [button, &asked] {
    auto* box = qobject_cast<QMessageBox*>(QApplication::activeModalWidget());
    if (!box || box->objectName() != QStringLiteral("changedOnDiskBox")) {
      if (auto* other = QApplication::activeModalWidget()) other->close();
      return;
    }
    asked = true;
    for (QAbstractButton* b : box->buttons())
      if (b->text() == button) return b->click();
    box->close();
  });
}
draw::Sheet sheet(double width, double height, const char* words) {
  draw::Sheet s;
  s.scale = 50;
  s.paper = "A3";
  s.paperWidth = width;
  s.paperHeight = height;
  draw::Item text;
  text.kind = draw::Item::Kind::Text;
  text.points = {gp_Pnt2d(1000, 1000)};
  text.height = 3;
  text.text = words;
  s.items.push_back(text);
  return s;
}
}  // namespace

class Exchange2Gui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() {
    QStandardPaths::setTestModeEnabled(true);
    QVERIFY(recovery_.isValid() && work_.isValid());
    qputenv("SBR_RECOVERY_DIR", recovery_.path().toUtf8());
  }
  void cleanupTestCase() { qunsetenv("SBR_RECOVERY_DIR"); }

  void aFileSavedByAnotherWindowIsAskedAbout() {
    const QString path = work_.filePath(QStringLiteral("家.sbr"));
    MainWindow first, second;
    slab(first, "First");
    QVERIFY(first.saveFile(path));
    QVERIFY(second.openFile(path));
    slab(second, "Second");
    QVERIFY(second.saveFile(path));
    const QByteArray theirs = bytesOf(path);
    slab(first, "Third");
    bool asked = false;
    answer(QStringLiteral("やめる"), asked);
    QVERIFY(!first.saveFile(path));
    QVERIFY(asked);
    QCOMPARE(bytesOf(path), theirs);
    QVERIFY(first.isWindowModified());
    first.setBackupGenerations(0);  // even then the other's version is kept
    asked = false;
    answer(QStringLiteral("上書きする"), asked);
    QVERIFY(first.saveFile(path));
    QVERIFY(asked);
    QCOMPARE(bytesOf(path + QStringLiteral(".bak1")), theirs);
    QVERIFY(first.saveFile(path));  // its own again: no question
  }

  void aRecoveredWorkDoesNotGoOverANewerFile() {
    const QString path = work_.filePath(QStringLiteral("recovered.sbr"));
    {
      MainWindow w;
      slab(w, "Saved");
      QVERIFY(w.saveFile(path));
      slab(w, "Unsaved");
      QVERIFY(w.autosaveNow());
      w.abandonSessionForTest();
    }
    MainWindow other;
    QVERIFY(other.openFile(path));
    slab(other, "Other");
    QVERIFY(other.saveFile(path));
    const auto found = MainWindow::findRecoverable();
    QCOMPARE(found.size(), std::size_t(1));
    MainWindow w;
    QVERIFY(w.recover(found.front()));
    QCOMPARE(w.modeler().document().objects().size(), std::size_t(2));
    const QByteArray theirs = bytesOf(path);
    bool asked = false;
    answer(QStringLiteral("やめる"), asked);
    QVERIFY(!w.saveFile(path));
    QVERIFY(asked);
    QCOMPARE(bytesOf(path), theirs);
  }

  // After a crash the file is double-clicked: its unsaved work is offered; another file's is not put in its place.
  void aFileOpenedAfterACrashOffersItsWork() {
    const QString path = work_.filePath(QStringLiteral("crashed.sbr")), other = work_.filePath(QStringLiteral("other.sbr"));
    {
      MainWindow w;
      slab(w, "Saved");
      QVERIFY(w.saveFile(other) && w.saveFile(path));
      slab(w, "Unsaved");
      QVERIFY(w.autosaveNow());
      w.abandonSessionForTest();
    }
    MainWindow w;
    QVERIFY(w.openFile(other));
    w.offerRecovery(other);
    QCOMPARE(w.modeler().document().objects().size(), std::size_t(1));
    QVERIFY(w.openFile(path));
    QTimer::singleShot(300, qApp, [] {
      auto* box = qobject_cast<QMessageBox*>(QApplication::activeModalWidget());
      QVERIFY(box);
      for (QAbstractButton* b : box->buttons())
        if (b->text() == QStringLiteral("復旧する")) b->click();
    });
    w.offerRecovery(path);
    QCOMPARE(w.modeler().document().objects().size(), std::size_t(2));
    QVERIFY(w.isWindowModified());
    QVERIFY(MainWindow::findRecoverable().empty());
  }

  // The disk full as the work is recovered: the recovery file was thrown away though no new one could be written.
  void aRecoveryFileStaysWhenItCannotBeWrittenAgain() {
#ifdef _WIN32  // (moc reads no _WIN32: the slot is there on every system)
    QSKIP("a limit on the size of a file is set with setrlimit");
#else
    {
      MainWindow w;
      slab(w, "Unsaved");
      QVERIFY(w.autosaveNow());
      w.abandonSessionForTest();
    }
    const auto found = MainWindow::findRecoverable();
    QCOMPARE(found.size(), std::size_t(1));
    MainWindow w;
    std::signal(SIGXFSZ, SIG_IGN);
    rlimit before{};
    getrlimit(RLIMIT_FSIZE, &before);
    const rlimit full{16, before.rlim_max};
    setrlimit(RLIMIT_FSIZE, &full);
    const bool recovered = w.recover(found.front());
    setrlimit(RLIMIT_FSIZE, &before);
    QVERIFY(recovered);
    QVERIFY(QFile::exists(found.front().file));
    QVERIFY(w.autosaveNow());
    MainWindow::discardRecovery(found.front());
#endif
  }

  void aPdfThatDoesNotFitOnTheDiskLeavesTheOneBefore() {
#ifdef _WIN32  // (moc reads no _WIN32: the slot is there on every system)
    QSKIP("a limit on the size of a file is set with setrlimit");
#else
    const QString path = work_.filePath(QStringLiteral("一式.pdf"));
    QVERIFY(app::writePdf(sheet(420, 297, "前の版"), path).ok());
    const QByteArray before = bytesOf(path);
    std::signal(SIGXFSZ, SIG_IGN);
    rlimit limit{};
    getrlimit(RLIMIT_FSIZE, &limit);
    const rlimit full{2000, limit.rlim_max};
    setrlimit(RLIMIT_FSIZE, &full);
    const Status s = app::writePdfPages(std::vector<draw::Sheet>(5, sheet(420, 297, "次の版")), path);
    setrlimit(RLIMIT_FSIZE, &limit);
    QVERIFY(!s.ok());
    QCOMPARE(bytesOf(path), before);
    QCOMPARE(QDir(work_.path()).entryList({QStringLiteral("*.tmp")}).size(), 0);
#endif
  }

  void aPdfHasEachSheetsOwnPaper() {
    const QString path = work_.filePath(QStringLiteral("papers.pdf"));
    QVERIFY(app::writePdfPages({sheet(420, 297, "A3"), sheet(297, 210, "A4"), sheet(594, 420, "A2")}, path).ok());
    const QString text = QString::fromLatin1(bytesOf(path));
    QList<QSizeF> papers;
    auto it = QRegularExpression(QStringLiteral("/MediaBox \\[0 0 ([0-9.]+) ([0-9.]+)\\]")).globalMatch(text);
    while (it.hasNext()) {
      const auto m = it.next();
      papers << QSizeF(m.captured(1).toDouble(), m.captured(2).toDouble()) * (25.4 / 72);
    }
    QCOMPARE(papers.size(), 3);
    const QList<QSizeF> want{{420, 297}, {297, 210}, {594, 420}};
    for (int i = 0; i < 3; ++i) {
      QVERIFY2(std::abs(papers[i].width() - want[i].width()) < 0.2, qPrintable(QString::number(papers[i].width())));
      QVERIFY2(std::abs(papers[i].height() - want[i].height()) < 0.2, qPrintable(QString::number(papers[i].height())));
    }
  }

 private:
  QTemporaryDir recovery_, work_;
};

QTEST_MAIN(Exchange2Gui)
#include "test_exchange2_gui.moc"
