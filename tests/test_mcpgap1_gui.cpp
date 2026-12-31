// Lane mcpgap1 (docs/lanes/mcpgap1.md): the 表示 menu by set_display, every drawing tool by ui_tool, and the refusals that
// name what there is.
#include <QtTest/QtTest>
#include <QAction>
#include <QApplication>
#include <QSettings>
#include <QStandardPaths>
#include <nlohmann/json.hpp>
#include <string>

#include "AiBridge.h"
#include "MainWindow.h"
#include "OverlayPanel.h"
#include "Viewport.h"
#include "sbr/doc/Modeler.h"
using namespace sbr;
using app::MainWindow;
using json = nlohmann::json;

namespace {
json call(MainWindow& w, const std::string& command, const json& args = json::object()) {
  return json::parse(w.aiBridge()->execute(json{{"command", command}, {"args", args}}.dump()));
}
json good(MainWindow& w, const std::string& command, const json& args = json::object()) {
  const json r = call(w, command, args);
  if (!r.value("ok", false)) qWarning("%s: %s", command.c_str(), r.dump().substr(0, 800).c_str());
  return r.value("result", json::object());
}
bool refusedWith(MainWindow& w, const std::string& command, const json& args, const char* words) {
  const json r = call(w, command, args);
  const bool so = !r.value("ok", true) && r.value("error", std::string()).find(words) != std::string::npos;
  if (!so) qWarning("%s: %s", command.c_str(), r.dump().substr(0, 800).c_str());
  return so;
}
void house(MainWindow& w) {
  good(w, "set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 500}}, {{"name", "2FL"}, {"elevation", 3400}}}}});
  good(w, "create_wall", {{"points", {{0, 0}, {5460, 0}}}, {"base", 500}, {"height", 2800}, {"type", "exterior_siding"}});
}
}  // namespace

class GuiMcpGap1 : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() {
    QStandardPaths::setTestModeEnabled(true);
    QCoreApplication::setOrganizationName(QStringLiteral("SketchBRepTest"));
    QCoreApplication::setApplicationName(QStringLiteral("mcpgap1"));
    QSettings().clear();
  }

  void setDisplayWorksTheViewMenusSwitches() {
    MainWindow w;
    w.show();
    house(w);
    const auto steps = w.modeler().history().undoCount();
    const json before = good(w, "set_display");
    const std::pair<const char*, const char*> switches[] = {{"xray", "xrayAction"}, {"shaded", "shadedAction"},
                                                            {"wall_colors", "wallColorsAction"}, {"all_plan_labels", "allPlanLabelsAction"}};
    for (const auto& [key, action] : switches) {
      const bool was = before[key].get<bool>();
      QCOMPARE(good(w, "set_display", {{key, !was}})[key].get<bool>(), !was);
      QCOMPARE(w.findChild<QAction*>(QString::fromLatin1(action))->isChecked(), !was);
      good(w, "set_display", {{key, was}});
    }
    QCOMPARE(good(w, "set_display"), before);
    QCOMPARE(good(w, "set_display", {{"hide_storeys_below", false}})["hide_storeys_below"].get<bool>(), false);
    good(w, "set_display", {{"hide_storeys_below", true}});
    // Refused: what was given beside it did not go in.
    QVERIFY(refusedWith(w, "set_display", {{"xray", !before["xray"].get<bool>()}, {"storey", "3FL"}}, "2FL"));
    QCOMPARE(good(w, "set_display"), before);
    QCOMPARE(w.modeler().history().undoCount(), steps);
    w.modeler().history().markClean();
  }

  void oneStoreyIsShownAndAllOfThemAgain() {
    MainWindow w;
    w.show();
    house(w);
    QCOMPARE(QString::fromStdString(good(w, "set_display", {{"storey", "1FL"}})["storey"].get<std::string>()), QStringLiteral("1FL"));
    QVERIFY(w.viewport().shownStorey().has_value());
    QCOMPARE(w.viewport().shownStorey()->floor, 500.0);
    QCOMPARE(*w.viewport().shownStorey()->ceiling, 3400.0);
    QVERIFY(good(w, "set_display", {{"storey", nullptr}})["storey"].is_null());
    QVERIFY(!w.viewport().shownStorey().has_value());
    w.modeler().history().markClean();
  }

  void theOverlayIsPutOnTheScreenAndTakenOff() {
    MainWindow w;
    w.show();
    house(w);
    QVERIFY(refusedWith(w, "set_display", {{"overlay", "colour"}}, "walls"));
    QCOMPARE(QString::fromStdString(good(w, "set_display", {{"overlay", "permit"}})["overlay"].dump()), QStringLiteral("\"permit\""));
    auto* panel = w.findChild<app::OverlayPanel*>(QStringLiteral("overlayPanel"));
    QVERIFY(panel && panel->isVisible());
    QVERIFY(good(w, "set_display", {{"overlay", nullptr}})["overlay"].is_null());
    QVERIFY(!panel->isVisible());
    w.modeler().history().markClean();
  }

  void everyDrawingToolIsChosenByUiTool() {
    MainWindow w;
    w.show();
    w.aiBridge()->setDebugMode(true);
    const json r = call(w, "ui_tool", {{"tool", "?"}});
    const std::string all = r.value("error", std::string());
    for (const char* name : {"curve", "revolve", "follow_me", "sweep2", "edge_surface", "patch", "fillet", "chamfer", "shell",
                             "protractor", "rotated_rectangle", "work_axis", "exterior", "device", "light", "pipe_run"}) {
      QVERIFY2(all.find(name) != std::string::npos, name);
      QCOMPARE(QString::fromStdString(good(w, "ui_tool", {{"tool", name}})["tool"].get<std::string>()), QString::fromLatin1(name));
    }
    good(w, "ui_tool", {{"tool", "select"}});
  }

  void aRefusalNamesWhatThereIs() {
    MainWindow w;
    w.show();
    QVERIFY(refusedWith(w, "go_to_scene", {{"name", "外観"}}, "シーンがまだありません"));
    good(w, "go_to_scene", {{"save", true}, {"name", "南から"}});
    QVERIFY(refusedWith(w, "go_to_scene", {{"name", "外観"}}, "南から"));
    QVERIFY(refusedWith(w, "change_scene", {{"name", "外観"}, {"new_name", "x"}}, "南から"));
    QVERIFY(refusedWith(w, "export_permit_form", {{"form", "application"}, {"path", "a.docx"}}, "絶対パス"));
    house(w);
    QVERIFY(refusedWith(w, "render_drawing_set", {{"sheet", "無い図"}}, "平面図"));
    w.modeler().history().markClean();
  }
};

QTEST_MAIN(GuiMcpGap1)
#include "test_mcpgap1_gui.moc"
