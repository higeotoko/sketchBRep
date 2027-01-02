// Lane mcpaudit1 (docs/lanes/mcpaudit1.md): the commands only the running app has: a scene changed as by its tab's menu, the
// Word forms written, and the window after an empty model is started by the AI.
#include <QtTest/QtTest>
#include <QFile>
#include <QStandardPaths>
#include <QTabBar>
#include <QTemporaryDir>
#include <nlohmann/json.hpp>
#include <string>

#include "AiBridge.h"
#include "MainWindow.h"
#include "sbr/doc/Modeler.h"
using namespace sbr;
using app::MainWindow;
using json = nlohmann::json;

namespace {
json call(MainWindow& w, const std::string& command, const json& args = json::object()) {
  return json::parse(w.aiBridge()->execute(json{{"command", command}, {"args", args}}.dump()));
}
bool good(const json& r) {
  if (!r.value("ok", false)) qWarning("%s", r.dump().substr(0, 600).c_str());
  return r.value("ok", false);
}
}  // namespace

class GuiMcpAudit1 : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void aSceneIsRenamedAndDeleted() {
    MainWindow w;
    w.show();
    QVERIFY(good(call(w, "go_to_scene", {{"save", true}, {"name", "a"}})));
    QVERIFY(good(call(w, "go_to_scene", {{"save", true}, {"name", "b"}})));
    QVERIFY(good(call(w, "change_scene", {{"name", "a"}, {"new_name", "外観"}, {"update", true}})));
    const json renamed = call(w, "list_scenes");
    QCOMPARE(renamed["result"]["scenes"][0].get<std::string>(), std::string("外観"));
    QVERIFY(good(call(w, "change_scene", {{"index", 1}, {"delete", true}})));
    const json left = call(w, "list_scenes");
    QCOMPARE(static_cast<int>(left["result"]["scenes"].size()), 1);
    QVERIFY(!call(w, "change_scene", {{"index", 0}}).value("ok", true));
    QVERIFY(!call(w, "change_scene", {{"index", 5}, {"delete", true}}).value("ok", true));
    QVERIFY(!call(w, "change_scene", {{"index", 0}, {"new_name", " "}}).value("ok", true));
    w.modeler().history().markClean();
  }

  void theWordFormsAreWritten() {
    QTemporaryDir dir;
    MainWindow w;
    w.show();
    const std::string path = dir.filePath(QStringLiteral("申請書.docx")).toStdString();
    const json args = {{"path", path}, {"form", "application"}};
    w.aiBridge()->setDebugMode(false);  // on unless the person turned it off
    QVERIFY(!call(w, "export_permit_form", args).value("ok", true));  // the person does not allow files
    w.aiBridge()->setDebugMode(true);
    QVERIFY(good(call(w, "export_permit_form", args)));
    QFile file(QString::fromStdString(path));
    QVERIFY(file.open(QIODevice::ReadOnly));
    QCOMPARE(file.read(2), QByteArray("PK"));
    file.close();
    QVERIFY(!call(w, "export_permit_form", args).value("ok", true));  // never over a file unasked
    json again = args;
    again["overwrite"] = true;
    QVERIFY(good(call(w, "export_permit_form", again)));
    json other = args;
    other["path"] = dir.filePath(QStringLiteral("届出書.docx")).toStdString();
    other["form"] = "agreement";
    const json agreement = call(w, "export_permit_form", other);
    QVERIFY(good(agreement));
    QVERIFY(agreement["result"]["unfilled"].is_array());
    w.aiBridge()->setDebugMode(false);
  }

  void anEmptyModelByTheAiClearsTheSceneTabs() {
    MainWindow w;
    w.show();
    w.aiBridge()->setDebugMode(true);
    QVERIFY(good(call(w, "go_to_scene", {{"save", true}, {"name", "scene-of-before"}})));
    w.setAskSeconds(1);
    qputenv("SBR_UNATTENDED", "1");  // nobody here to answer the question (docs/lanes/worksafe1.md)
    const bool refused = !call(w, "new_document").value("ok", true);
    const bool made = good(call(w, "new_document", {{"discard", true}}));
    qunsetenv("SBR_UNATTENDED");
    QVERIFY(refused && made);
    for (const QTabBar* bar : w.findChildren<QTabBar*>())
      for (int i = 0; i < bar->count(); ++i) QVERIFY(bar->tabText(i) != QStringLiteral("scene-of-before"));
    w.aiBridge()->setDebugMode(false);
  }
};

QTEST_MAIN(GuiMcpAudit1)
#include "test_mcpaudit1_gui.moc"
