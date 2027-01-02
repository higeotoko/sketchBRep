// Lane worksafe1 (docs/lanes/worksafe1.md) on the screen: an AI opening another file over changes not saved, the work it took
// the place of, a save elsewhere, a file of a newer version, and a name typed without .sbr.
#include <QtTest/QtTest>
#include <QAbstractButton>
#include <QAction>
#include <QMessageBox>
#include <QTemporaryDir>
#include <QTimer>

#include <nlohmann/json.hpp>

#include "AiBridge.h"
#include "MainWindow.h"
#include "sbr/doc/NativeFormat.h"

using namespace sbr;
using app::MainWindow;
using nlohmann::json;

namespace {
QByteArray bytesOf(const QString& path) {
  QFile f(path);
  return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}
void slab(MainWindow& w) {
  geom::SketchPlane plane = geom::SketchPlane::ground();
  static int count = 0;
  plane.origin = gp_Pnt(1000.0 * ++count, 0, 0);
  QVERIFY(w.modeler().createRectangle(plane, 500, 400, "Slab").ok());
}
std::size_t count(MainWindow& w) { return w.modeler().document().objects().size(); }
json ask(MainWindow& w, const char* command, const json& args) {
  return json::parse(w.aiBridge()->execute(json{{"command", command}, {"args", args}}.dump()));
}
// Presses `button` in the box of that name; any other window is closed. `during`: what is done while it is up.
// Ctrl+S.
bool saves(MainWindow& w) {
  for (QAction* action : w.findChildren<QAction*>())
    if (action->shortcut() == QKeySequence(QKeySequence::Save)) action->trigger();
  return !w.isWindowModified();
}
void answer(const char* name, const QString& button, int& asked, std::function<void()> during = {}) {
  QTimer::singleShot(200, qApp, [=, &asked] {
    auto* box = qobject_cast<QMessageBox*>(QApplication::activeModalWidget());
    if (!box || box->objectName() != QLatin1String(name)) {
      if (auto* other = QApplication::activeModalWidget()) other->close();
      return;
    }
    ++asked;
    if (during) during();
    for (QAbstractButton* b : box->buttons())
      if (b->text() == button) return b->click();
    box->close();
  });
}
}  // namespace

class WorkSafe1Gui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() {
    QStandardPaths::setTestModeEnabled(true);
    QVERIFY(recovery_.isValid() && work_.isValid());
    qputenv("SBR_RECOVERY_DIR", recovery_.path().toUtf8());
    qunsetenv("SBR_UNATTENDED");
  }
  void cleanupTestCase() { qunsetenv("SBR_RECOVERY_DIR"); }
  void cleanup() {
    for (const auto& r : MainWindow::findRecoverable()) MainWindow::discardRecovery(r);
  }

  void anAiOpeningAnotherFileAsksThePerson() {
    const QString other = made(QStringLiteral("other.sbr"), 3), mine = made(QStringLiteral("mine.sbr"), 1);
    MainWindow w;
    w.aiBridge()->setDebugMode(true);
    QVERIFY(w.openFile(mine));
    // Nothing that is not in a file: no question.
    QVERIFY(ask(w, "open", {{"path", mine.toStdString()}})["ok"].get<bool>());
    slab(w);
    int asked = 0;
    // No: whatever the request says. While it is up, the AI cannot press it nor change the model.
    answer("aiReplaceBox", QStringLiteral("開かない"), asked, [&] {
      QVERIFY(!ask(w, "ui_click", {{"widget", "#1"}})["ok"].get<bool>());
      QVERIFY(!ask(w, "create_box", {{"origin", {0, 0, 0}}, {"width", 1}, {"depth", 1}, {"height", 1}})["ok"].get<bool>());
    });
    QVERIFY(!ask(w, "open", {{"path", other.toStdString()}, {"discard", true}})["ok"].get<bool>());
    QCOMPARE(asked, 1);
    QCOMPARE(count(w), std::size_t(2));
    QVERIFY(w.isWindowModified());
    QVERIFY(MainWindow::replacedWorks().empty());
    // Nobody there.
    w.setAskSeconds(1);
    const json none = ask(w, "new_document", {{"discard", true}});
    QVERIFY(!none["ok"].get<bool>());
    QVERIFY(QString::fromStdString(none["error"].get<std::string>()).contains(QStringLiteral("返事がありません")));
    QCOMPARE(count(w), std::size_t(2));
    w.setAskSeconds(60);
    // Saved first.
    answer("aiReplaceBox", QStringLiteral("保存して開く"), asked);
    QVERIFY(ask(w, "open", {{"path", other.toStdString()}})["ok"].get<bool>());
    QCOMPARE(asked, 2);
    QCOMPARE(count(w), std::size_t(3));
    QVERIFY(w.windowTitle().contains(QStringLiteral("other.sbr")));
    MainWindow again;
    QVERIFY(again.openFile(mine));
    QCOMPARE(count(again), std::size_t(2));
  }

  void theWorkReplacedCanBeTakenBack() {
    const QString other = made(QStringLiteral("other2.sbr"), 3), mine = made(QStringLiteral("mine2.sbr"), 1);
    const QByteArray before = bytesOf(mine);
    MainWindow w;
    w.aiBridge()->setDebugMode(true);
    QVERIFY(w.openFile(mine));
    slab(w);
    QVERIFY(w.autosaveNow());
    int asked = 0;
    answer("aiReplaceBox", QStringLiteral("保存しないで開く"), asked);
    const json batch = ask(w, "batch", {{"atomic", false}, {"commands", {json{{"command", "open"}, {"args", {{"path", other.toStdString()}}}}}}});
    QVERIFY(batch["result"]["results"][0]["ok"].get<bool>());
    QCOMPARE(asked, 1);
    QCOMPARE(count(w), std::size_t(3));
    QVERIFY(w.windowTitle().contains(QStringLiteral("other2.sbr")));
    QVERIFY(!w.isWindowModified());
    QCOMPARE(bytesOf(mine), before);
    w.autosaveNow();  // what took it away before
    QCOMPARE(MainWindow::replacedWorks().size(), std::size_t(1));
    auto* back = w.findChild<QAction*>(QStringLiteral("returnToReplacedAction"));
    QVERIFY(back && back->isEnabled());
    back->trigger();
    QCOMPARE(count(w), std::size_t(2));
    QVERIFY(w.windowTitle().contains(QStringLiteral("mine2.sbr")));
    QVERIFY(w.isWindowModified());
    QVERIFY(MainWindow::replacedWorks().empty());
    QVERIFY(saves(w));
    QVERIFY(bytesOf(mine) != before);
    // A file that cannot be opened: asked, refused, and nothing kept of a work that is still here.
    slab(w);
    const QString broken = work_.filePath(QStringLiteral("broken.sbr"));
    QFile f(broken);
    QVERIFY(f.open(QIODevice::WriteOnly) && f.write("{") == 1);
    f.close();
    answer("aiReplaceBox", QStringLiteral("保存しないで開く"), asked);
    QVERIFY(!ask(w, "open", {{"path", broken.toStdString()}})["ok"].get<bool>());
    QCOMPARE(count(w), std::size_t(3));
    QVERIFY(MainWindow::replacedWorks().empty());
  }

  void unattendedTheRequestDecides() {
    const QString other = made(QStringLiteral("other3.sbr"), 3);
    MainWindow w;
    w.aiBridge()->setDebugMode(true);
    slab(w);
    qputenv("SBR_UNATTENDED", "1");
    QVERIFY(!ask(w, "open", {{"path", other.toStdString()}})["ok"].get<bool>());
    QVERIFY(ask(w, "open", {{"path", other.toStdString()}, {"discard", true}})["ok"].get<bool>());
    qunsetenv("SBR_UNATTENDED");
    QCOMPARE(count(w), std::size_t(3));
    QCOMPARE(MainWindow::replacedWorks().size(), std::size_t(1));
  }

  void anAiSavingElsewhereLeavesTheFileNotSaved() {
    const QString mine = made(QStringLiteral("mine4.sbr"), 1), other = work_.filePath(QStringLiteral("elsewhere.sbr"));
    MainWindow w;
    w.aiBridge()->setDebugMode(true);
    QVERIFY(w.openFile(mine));
    slab(w);
    QVERIFY(ask(w, "save", {{"path", other.toStdString()}})["ok"].get<bool>());
    QVERIFY(w.isWindowModified());
    QVERIFY(w.windowTitle().contains(QStringLiteral("mine4.sbr")));
    QVERIFY(ask(w, "save", {{"path", mine.toStdString()}})["ok"].get<bool>());
    QVERIFY(!w.isWindowModified());
    // A new model saved by the AI: the window's file from then on.
    MainWindow fresh;
    fresh.aiBridge()->setDebugMode(true);
    slab(fresh);
    QVERIFY(ask(fresh, "save", {{"path", work_.filePath(QStringLiteral("first.sbr")).toStdString()}})["ok"].get<bool>());
    QVERIFY(!fresh.isWindowModified());
    QVERIFY(fresh.windowTitle().contains(QStringLiteral("first.sbr")));
  }

  void aNameTypedWithoutTheExtensionIsAskedAbout() {
    const QString there = made(QStringLiteral("typed.sbr"), 1);
    const QByteArray before = bytesOf(there);
    MainWindow w;
    slab(w);
    int asked = 0;
    answer("replaceFileBox", QStringLiteral("いいえ(&N)"), asked);
    QVERIFY(!w.saveAsTo(there.chopped(4)));
    QCOMPARE(asked, 1);
    QCOMPARE(bytesOf(there), before);
    QVERIFY(w.saveAsTo(there.chopped(9) + QStringLiteral("free")));
    QVERIFY(QFileInfo::exists(there.chopped(9) + QStringLiteral("free.sbr")));
  }

  void aNewerVersionsFileIsAskedAboutBeforeItIsSavedOver() {
    const QString path = made(QStringLiteral("newer.sbr"), 1);
    json file = json::parse(bytesOf(path).toStdString());
    file["app"] = {{"version", "9.9.9"}, {"contents", doc::kNativeFormatContents + 1}};
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly) && f.write(QByteArray::fromStdString(file.dump())) > 0);
    f.close();
    const QByteArray before = bytesOf(path);
    MainWindow w;
    QTimer::singleShot(200, qApp, [] {  // the warnings of the opening
      if (auto* box = QApplication::activeModalWidget()) box->close();
    });
    QVERIFY(w.openFile(path));
    slab(w);
    int asked = 0;
    answer("newerFileBox", QStringLiteral("やめる"), asked);
    QVERIFY(!saves(w));
    QCOMPARE(asked, 1);
    QCOMPARE(bytesOf(path), before);
    answer("newerFileBox", QStringLiteral("上書きする"), asked);
    QVERIFY(saves(w));
    QCOMPARE(asked, 2);
    QCOMPARE(bytesOf(path + QStringLiteral(".bak1")), before);
  }

 private:
  QString made(const QString& name, int slabs) {
    const QString path = work_.filePath(name);
    MainWindow w;
    for (int i = 0; i < slabs; ++i) slab(w);
    if (!w.saveFile(path)) return {};
    return path;
  }
  QTemporaryDir recovery_, work_;
};

QTEST_MAIN(WorkSafe1Gui)
#include "test_worksafe1_gui.moc"
