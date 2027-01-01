// Lane blankwalk5 (docs/lanes/blankwalk5.md): the second walk by the screen alone: what is wanted when, what a row is cleared by,
// the places of a window lit in the view. Every figure of the houses is made up for the test.
#include <QtTest/QtTest>
#include <QComboBox>
#include <QDialog>
#include <QCoreApplication>
#include <QLocalSocket>
#include <QPointer>
#include <QSpinBox>
#include <QAbstractButton>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QTabWidget>
#include <QTableWidget>
#include <QTemporaryDir>
#include <QTextBrowser>
#include <QTimer>
#include <QToolButton>
#include <QTreeWidget>
#include <functional>
#include <nlohmann/json.hpp>
#include "AiBridge.h"
#include "MainWindow.h"
#include "Messages.h"
#include "NumberFields.h"
#include "PanelDock.h"
#include "Tools.h"
#include "Viewport.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/NativeFormat.h"
#include "sbr/doc/Schedules.h"
using namespace sbr;
using json = nlohmann::json;
using Id = app::MainWindow::ToolId;

namespace {
constexpr double M = 910;
json run(app::MainWindow& w, const std::string& command, json args = json::object()) {
  const json r = json::parse(w.aiBridge()->execute(json{{"command", command}, {"args", args}}.dump()));
  if (!r.value("ok", false)) qWarning("%s: %s", command.c_str(), r.dump().substr(0, 600).c_str());
  return r.value("result", json::object());
}
void shown(app::MainWindow& w) {
  w.resize(1600, 950);
  w.show();
  QVERIFY(QTest::qWaitForWindowExposed(&w));
}
void levels(app::MainWindow& w) {
  run(w, "set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 550}}, {{"name", "2FL"}, {"elevation", 3450}}}}});
}
void outerWalls(app::MainWindow& w, double base) {
  run(w, "create_wall", {{"points", {{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}, {0, 0}}}, {"type", "exterior_siding"}, {"height", 2900}, {"base", base}});
}
void clicks(app::MainWindow& w, const json& points) {
  w.viewport().syncNow();
  run(w, "ui_view_click", {{"points", points}});
  QTest::qWait(static_cast<int>(200 + 150 * points.size()));
}
std::vector<const doc::Object*> ofKind(app::MainWindow& w, const std::string& kind) {
  std::vector<const doc::Object*> out;
  for (const doc::Object& o : w.modeler().document().objects())
    if (const auto it = o.attributes.find("kind"); it != o.attributes.end() && it->second == kind) out.push_back(&o);
  return out;
}
bool row(app::MainWindow& w, int stage, const QString& title) {
  w.showPermitWorkflow();
  auto* phases = w.findChild<QListWidget*>(QStringLiteral("permitWorkflowPhases"));
  if (phases->currentRow() == stage - 1) phases->setCurrentRow(stage == 1 ? 1 : 0);
  phases->setCurrentRow(stage - 1);
  auto* checks = w.findChild<QTreeWidget*>(QStringLiteral("permitWorkflowChecks"));
  // Read on the side where it takes more than 2 s (a machine with other work): waited for.
  for (int i = 0; i < 300 && !(checks->topLevelItemCount() > 0 && checks->isEnabled()); ++i) QTest::qWait(100);
  for (int i = 0; i < checks->topLevelItemCount(); ++i)
    if (checks->topLevelItem(i)->text(0).startsWith(title)) {
      checks->setCurrentItem(checks->topLevelItem(i));
      return true;
    }
  return false;
}
QPushButton* go(app::MainWindow& w) { return w.findChild<QPushButton*>(QStringLiteral("permitWorkflowEdit")); }

QAction* action(app::MainWindow& w, const char* name) { return w.findChild<QAction*>(QLatin1String(name)); }
}  // namespace

class BlankWalk5Gui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() {
    QStandardPaths::setTestModeEnabled(true);
    qputenv("SBR_AI_BRIDGE_NAME", QByteArray("sbr-blankwalk5-test-") + QByteArray::number(QCoreApplication::applicationPid()));
  }

  // The 計画概要 by when it is wanted, each tab with what is left in it; the other 用途地域's fields only for a site in two.
  void theOutlineByWhenItIsWanted() {
    app::MainWindow w;
    shown(w);
    levels(w);
    int left = -1, after = -1;
    bool hidden = false, seen = false;
    QTimer::singleShot(500, &w, [&] {
      auto* d = qobject_cast<QDialog*>(QApplication::activeModalWidget());
      if (!d) return;
      auto* tabs = d->findChild<QTabWidget*>();
      const auto number = [&] { return QRegularExpression(QStringLiteral("残り (\\d+)")).match(tabs->tabText(0)).captured(1).toInt(); };
      left = number();
      auto* address = d->findChild<QLineEdit*>(QStringLiteral("projectOutline_address"));
      auto* other = d->findChild<QWidget*>(QStringLiteral("projectOutline_zone2_coverage"));
      auto* straddle = d->findChild<QComboBox*>(QStringLiteral("projectOutline_zone_straddle"));
      if (address && other && straddle) {
        address->setText(QStringLiteral("架空県架空市"));
        after = number();
        hidden = !other->isVisibleTo(tabs->widget(0));
        straddle->setCurrentIndex(straddle->findData(QStringLiteral("two")));
        seen = other->isVisibleTo(tabs->widget(0));
      }
      d->reject();
    });
    action(w, "projectOutlineAction")->trigger();
    QVERIFY2(left >= 8, qPrintable(QString::number(left)));
    QCOMPARE(after, left - 1);
    QVERIFY(hidden);
    QVERIFY(seen);
  }

  // Where the house stands on the site, told and typed from the site's edges.
  void theGridOnTheSite() {
    app::MainWindow w;
    shown(w);
    run(w, "set_site_boundary", {{"points", {{-1000, -2000}, {11000, -2000}, {11000, 9000}, {-1000, 9000}}}, {"source", "架空"}});
    QString x, words, out;
    QTimer::singleShot(500, &w, [&] {
      auto* d = qobject_cast<QDialog*>(QApplication::activeModalWidget());
      if (!d) return;
      d->findChild<QLineEdit*>(QStringLiteral("gridSpacingX"))->setText(QStringLiteral("910*10"));
      d->findChild<QLineEdit*>(QStringLiteral("gridSpacingY"))->setText(QStringLiteral("910*8"));
      auto* left = d->findChild<QLineEdit*>(QStringLiteral("gridFromSiteLeft"));
      if (left) {
        left->setFocus();
        QTest::keyClicks(left, QStringLiteral("1500"));
        x = d->findChild<QLineEdit*>(QStringLiteral("gridOriginX"))->text();
        words = d->findChild<QLabel*>(QStringLiteral("gridOnSite"))->text();
        QTest::keyClicks(left, QStringLiteral("0"));
        out = d->findChild<QLabel*>(QStringLiteral("gridOnSite"))->text();
      }
      d->reject();
    });
    action(w, "createGridAction")->trigger();
    QCOMPARE(x, QStringLiteral("500"));
    QVERIFY2(words.contains(QStringLiteral("左 1500・右 1400・下 2000・上 1720")), qPrintable(words));
    QVERIFY(!words.contains(QStringLiteral("はみ出し")));
    QVERIFY(out.contains(QStringLiteral("はみ出し")));
  }

  // The lean-to by its picture; the gap beside a long wall closed by the panel's button; the ventilation given by the fittings.
  void theRoofByItsPictureAndItsGap() {
    app::MainWindow w;
    shown(w);
    levels(w);
    w.activateTool(Id::Roof);
    auto* shed = w.findChild<QAbstractButton*>(QStringLiteral("architectureRoofKind_shed"));
    QVERIFY(shed);
    QVERIFY(!shed->icon().isNull());
    shed->click();
    QVERIFY2(w.statusText().contains(QStringLiteral("片流れ")), qPrintable(w.statusText()));
    w.activateTool(Id::Select);
    run(w, "create_wall", {{"points", {{0, 0}, {0, 6000}}}, {"type", "exterior_siding"}, {"height", 2900}, {"base", 550}});
    run(w, "create_roof", {{"outline", {{0, 3000}, {4000, 3000}, {4000, 6000}, {0, 6000}}}, {"kind", "shed"}, {"height", 3450}, {"pitch", 2.5}, {"fall", {0, 1}}});
    QVERIFY(row(w, 6, QStringLiteral("壁と屋根のすき間")));
    QCOMPARE(go(w)->text(), QStringLiteral("壁を屋根まで伸ばす"));
    const auto steps = w.modeler().history().undoCount();
    go(w)->click();
    QTRY_COMPARE(w.modeler().history().undoCount(), steps + 1);
    QVERIFY(!row(w, 6, QStringLiteral("壁と屋根のすき間")));
    const auto wall = ofKind(w, "wall").front()->id;
    run(w, "place_openings", {{"host", wall}, {"at", {0, 1500, 2000}}, {"width", 1600}, {"height", 1200}, {"sill", 900}, {"fitting", {{"type", "sliding_double"}}}});
    QCOMPARE(doc::ventilationAreasToGive(w.modeler().document()).size(), std::size_t(1));
  }

  // A room of 1F leaves no mark among those of 2F.
  void theRoomsOfTheStoreyBelow() {
    app::MainWindow w;
    shown(w);
    levels(w);
    for (const double z : {550.0, 3450.0}) {
      run(w, "create_wall", {{"points", {{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}, {0, 0}}}, {"type", "exterior_siding"}, {"height", 2800}, {"base", z}});
      run(w, "create_room", {{"at", {2000, 2000}}, {"base", z}, {"name", z < 1000 ? "居間" : "寝室"}});
    }
    QCOMPARE(w.modeler().rooms().size(), std::size_t(2));
    doc::ObjectId low, high;
    for (const auto& r : w.modeler().rooms()) (r.name == "居間" ? low : high) = r.id;
    run(w, "ui_plan", {{"level", "2FL"}});
    w.viewport().syncNow();
    QVERIFY(!w.viewport().isDisplayed(low));
    QVERIFY(w.viewport().isDisplayed(high));
    run(w, "ui_plan", {{"level", "1FL"}});
    w.viewport().syncNow();
    QVERIFY(w.viewport().isDisplayed(low));
  }

  // The inputs of the structure: what is not yet given is marked on its tab; the heights of the slants by one press.
  void theInputsSayWhatIsLeft() {
    app::MainWindow w;
    shown(w);
    levels(w);
    run(w, "set_site_boundary", {{"points", {{0, 0}, {12000, 0}, {12000, 14000}, {0, 14000}}}, {"source", "架空"}});
    run(w, "set_site_road", {{"start", {0, 0, 0}}, {"end", {12000, 0, 0}}, {"kind", "法42条1項1号道路"}, {"width_m", 4}, {"frontage_m", 12}, {"source", "架空"}});
    run(w, "set_site_north", {{"angle", 0}, {"source", "架空"}});
    run(w, "set_site_height_conditions", {{"zone", "residential_1"}, {"district", "none"}, {"source", "架空"}});
    run(w, "set_project_outline", {{"items", {{"designated_coverage", "60"}, {"designated_far", "200"}}}});
    outerWalls(w, 550);
    QStringList tabs;
    QTimer::singleShot(500, &w, [&] {
      if (auto* d = qobject_cast<QDialog*>(QApplication::activeModalWidget())) {
        if (auto* t = d->findChild<QTabWidget*>())
          for (int i = 0; i < t->count(); ++i) tabs << t->tabText(i);
        d->reject();
      }
    });
    action(w, "structureInputsAction")->trigger();
    QVERIFY2(tabs.size() == 11 && tabs[2].contains(QStringLiteral("まだ")), qPrintable(tabs.join(QLatin1Char('|'))));
  }

  // Lane codereview21: a tab is 「済」 only when every part of the model it is about has its material: one of them given is not all.
  void aTabIsNotDoneWithOnePartOfMany() {
    app::MainWindow w;
    shown(w);
    QVERIFY(w.modeler().generateFrame(R"({"inputs":{"x_bays":6,"y_bays":4,"storeys":2,"braces":[]}})"));
    std::string beam;
    const json timber = run(w, "beam_timber");
    for (const auto& r : timber.at("roles"))
      if (r.at("in_model").get<bool>() && r.at("role") != "default" && beam.empty()) beam = r.at("role");
    QVERIFY(!beam.empty());
    const auto tab = [&](const QString& name) {
      QString found;
      QTimer::singleShot(500, &w, [&] {
        if (auto* d = qobject_cast<QDialog*>(QApplication::activeModalWidget())) {
          if (auto* t = d->findChild<QTabWidget*>(QStringLiteral("structureInputsTabs")))
            for (int i = 0; i < t->count(); ++i)
              if (t->tabText(i).startsWith(name)) found = t->tabText(i);
          d->reject();
        }
      });
      action(w, "structureInputsAction")->trigger();
      return found;
    };
    run(w, "set_beam_timber", {{"roles", {{beam, {{"row", "machine/beimatsu/E110"}}}}}});
    QVERIFY(w.modeler().setStructuralMaterials({{"column", "すぎ（架空）", "", "架空"}}));
    QVERIFY2(tab(QStringLiteral("梁の材")).contains(QStringLiteral("まだ")), qPrintable(tab(QStringLiteral("梁の材"))));
    QVERIFY2(tab(QStringLiteral("使用構造材料")).contains(QStringLiteral("まだ")), qPrintable(tab(QStringLiteral("使用構造材料"))));
    run(w, "set_beam_timber", {{"roles", {{"default", {{"row", "machine/beimatsu/E110"}}}}}});
    QVERIFY(w.modeler().setStructuralMaterials({{"default", "すぎ（架空）", "", "架空"}}));
    QVERIFY2(tab(QStringLiteral("梁の材")).contains(QStringLiteral("済")), qPrintable(tab(QStringLiteral("梁の材"))));
    QVERIFY2(tab(QStringLiteral("使用構造材料")).contains(QStringLiteral("済")), qPrintable(tab(QStringLiteral("使用構造材料"))));
  }

  // Lane codereview21: a floor the shape has over the outside air, 「外気に接するか」 not chosen: the table says 要確認, so the window may
  // not say that the lower value is enough.
  void aFloorOverTheOutsideAirIsNotEnoughAtTheLowerValue() {
    app::MainWindow w;
    shown(w);
    levels(w);
    outerWalls(w, 3450);  // over a storey of half its width: the rest of its floor is over the outside air
    run(w, "create_wall", {{"points", {{0, 0}, {3 * M, 0}, {3 * M, 4 * M}, {0, 4 * M}, {0, 0}}}, {"type", "exterior_siding"}, {"height", 2900}, {"base", 550}});
    run(w, "create_room", {{"at", {1.5 * M, 2 * M}}, {"name", "居間"}, {"base", 550}});
    run(w, "set_site_boundary", {{"points", {{-3000, -3000}, {12000, -3000}, {12000, 9000}, {-3000, 9000}}}, {"source", "架空"}});
    run(w, "set_energy_route", {{"route", "spec"}, {"region", 6}, {"source", "架空の案内"}});
    run(w, "create_room", {{"at", {3 * M, 2 * M}}, {"name", "子供室"}, {"base", 3450}});
    const std::string floor = run(w, "create_slab", {{"outline", {{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}}}, {"top", 3450}, {"thickness", 200}}).at("id");
    run(w, "set_insulation", {{"ids", {floor}}, {"material", "架空の断熱材"}, {"thickness_mm", 65}, {"conductivity", 0.028}, {"placement", "fill"}, {"source", "架空"}});
    w.setSelection({floor});
    QString open, other, air;
    QTimer::singleShot(500, &w, [&] {
      auto* d = w.findChild<QDialog*>(QStringLiteral("insulationDialog"));
      if (!d) return;
      auto* words = d->findChild<QLabel*>(QStringLiteral("insulationNeeded"));
      auto* exposure = d->findChild<QComboBox*>(QStringLiteral("insulationExposure"));
      if (words && exposure) {
        open = words->text();
        exposure->setCurrentIndex(exposure->findData(QStringLiteral("other")));
        other = words->text();
        exposure->setCurrentIndex(exposure->findData(QStringLiteral("outside_air")));
        air = words->text();
      }
      d->reject();
    });
    w.showInsulationDialog();
    QVERIFY2(other.contains(QStringLiteral("足ります")), qPrintable(other));
    QVERIFY2(air.contains(QStringLiteral("足りません")), qPrintable(air));
    QVERIFY2(!open.contains(QStringLiteral("足ります")) && open.contains(QStringLiteral("3.3")), qPrintable(open));
  }

  // 「次の未入力へ」 of the 外皮の入力表 counts every row with a name in its column 「未入力」 (an insulation, an η), not the directions alone.
  void theEnvelopeCountsEveryRowThatLacks() {
    app::MainWindow w;
    shown(w);
    levels(w);
    outerWalls(w, 550);
    int lacking = 0;
    const json inputs = run(w, "envelope_inputs");
    for (const auto& p : inputs.at("parts")) lacking += p.contains("missing") && !p.at("missing").empty();
    QVERIFY(lacking > 0);
    QString said;
    QTimer timer;
    connect(&timer, &QTimer::timeout, &w, [&] {
      auto* d = qobject_cast<QDialog*>(QApplication::activeModalWidget());
      auto* next = d ? d->findChild<QPushButton*>(QStringLiteral("envelopeNextOpen")) : nullptr;
      if (!next) return;
      timer.stop();
      said = next->text();
      d->reject();
    });
    timer.start(50);
    action(w, "schedulesAction")->trigger();
    QVERIFY2(said.contains(QStringLiteral("残り %1 行").arg(lacking)), qPrintable(said));
  }

  // The places of 「耐力壁を入れる」 in the plan: a press on one chooses and ticks its row, the next one clears it.
  void aPressOnABayChoosesItsRow() {
    app::MainWindow w;
    shown(w);
    auto& m = w.modeler();
    QVERIFY(m.generateFrame(R"({"inputs":{"x_bays":6,"y_bays":4,"storeys":2,"braces":[]}})"));
    double fl1 = 0, fl2 = 0;
    std::string first;
    for (const auto& l : m.document().settings().levels) {
      if (QString::fromStdString(l.name).endsWith(QStringLiteral("1FL"))) fl1 = l.elevation, first = l.name;
      if (QString::fromStdString(l.name).endsWith(QStringLiteral("2FL"))) fl2 = l.elevation;
    }
    run(w, "create_wall", {{"points", {{0, 0}, {0, 4 * M}, {6 * M, 4 * M}, {6 * M, 0}, {0, 0}}}, {"type", "exterior_siding"}, {"height", fl2 - fl1}, {"base", fl1}});
    const json floor = {{"id", "1"}, {"area_m2", 19.87}, {"weight_kn", 40}, {"wind_x_m2", 12}, {"wind_y_m2", 12}, {"walls_complete", true}, {"plan", {{"x", {0, 6 * M}}, {"y", {0, 4 * M}}}}};
    json floor2 = floor;
    floor2["id"] = "2";
    run(w, "set_wall_calculation", {{"inputs", {{"height_m", 6.5}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50}, {"input_basis", "GUI テストの仮想入力"}, {"floors", {floor, floor2}}, {"walls", json::array()}}}});
    run(w, "ui_plan", {{"level", first}});
    w.viewport().fitAll();
    w.viewport().syncNow();
    QTest::qWait(300);
    int ticked = -1, row = -1, cleared = -1, places = 0;
    QStringList words;  // lane base522: what the colours of the marks mean, in the view's corner
    QTemporaryDir folder;
    bool open = false, stuck = false;
    QString asked;
    QTimer poll;
    connect(&poll, &QTimer::timeout, &w, [&] {
      if (auto* box = qobject_cast<QDialog*>(QApplication::activeModalWidget())) {
        asked += box->windowTitle() + (qobject_cast<QMessageBox*>(box) ? qobject_cast<QMessageBox*>(box)->text() : QString());
        return box->reject();
      }
      auto* d = w.findChild<QDialog*>(QStringLiteral("bearingWallDialog"));
      open = open || (d && d->isVisible() && !d->isModal());  // (lane codereview21: once seen; a look after it has closed said no)
      if (!d || places > 0) return;
      auto* list = d->findChild<QListWidget*>();
      places = list->count();
      for (const auto& [word, color] : w.viewport().markLegend()) words << QString::fromStdString(word);
      const auto count = [&] {
        int n = 0;
        for (int i = 0; i < list->count(); ++i) n += (list->item(i)->flags() & Qt::ItemIsUserCheckable) && list->item(i)->checkState() == Qt::Checked;
        return n;
      };
      const int before = count();
      const QPoint at = w.viewport().toWidget(gp_Pnt(1.5 * M, 0, fl1));
      QTest::mouseClick(&w.viewport(), Qt::LeftButton, {}, at);
      row = list->currentRow();
      ticked = count() - before;
      QTest::mouseClick(&w.viewport(), Qt::LeftButton, {}, at);
      cleared = count() - before;
      // Lane base522: another file opened beside it, read in the worker and shown in slices: the window goes with its model.
      const std::string file = (folder.path() + QStringLiteral("/other.sbr")).toStdString();
      if (!doc::saveDocument(m.document(), file, 0).ok() || !w.openFile(QString::fromStdString(file), true)) return d->reject();
      QPointer<QDialog> window(d);
      QTimer::singleShot(5000, &w, [window, &stuck] {
        if (window && window->isVisible()) stuck = true, window->reject();
      });
    });
    poll.start(700);
    action(w, "bearingWallAction")->trigger();
    poll.stop();
    QVERIFY2(places > 0, qPrintable(asked + w.statusText()));
    QVERIFY(open);
    QVERIFY(row >= 0);
    QCOMPARE(std::abs(ticked), 1);
    QCOMPARE(cleared, 0);
    QCOMPARE(words.size(), 3);
    for (int i = 0; i < 3; ++i) QVERIFY2(words[i].startsWith(QStringList{QStringLiteral("青："), QStringLiteral("緑："), QStringLiteral("橙：")}[i]), qPrintable(words[i]));
    QVERIFY(!stuck);
    QVERIFY(w.viewport().markLegend().empty());  // gone with the window
    QCOMPARE(w.viewport().markCount("bearing_places"), std::size_t(0));
  }

  // Lane codereview21: the same with nothing changed since the first file was opened: both are at change 0, and the window stayed over
  // another house with the places of the one before.
  void theBaysGoWithTheirFile() {
    app::MainWindow w;
    shown(w);
    auto& m = w.modeler();
    QVERIFY(m.generateFrame(R"({"inputs":{"x_bays":6,"y_bays":4,"storeys":2,"braces":[]}})"));
    double fl1 = 0, fl2 = 0;
    std::string first;
    for (const auto& l : m.document().settings().levels) {
      if (QString::fromStdString(l.name).endsWith(QStringLiteral("1FL"))) fl1 = l.elevation, first = l.name;
      if (QString::fromStdString(l.name).endsWith(QStringLiteral("2FL"))) fl2 = l.elevation;
    }
    run(w, "create_wall", {{"points", {{0, 0}, {0, 4 * M}, {6 * M, 4 * M}, {6 * M, 0}, {0, 0}}}, {"type", "exterior_siding"}, {"height", fl2 - fl1}, {"base", fl1}});
    json floor = {{"id", "1"}, {"area_m2", 19.87}, {"weight_kn", 40}, {"wind_x_m2", 12}, {"wind_y_m2", 12}, {"walls_complete", true}, {"plan", {{"x", {0, 6 * M}}, {"y", {0, 4 * M}}}}};
    json floor2 = floor;
    floor2["id"] = "2";
    run(w, "set_wall_calculation", {{"inputs", {{"height_m", 6.5}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50}, {"input_basis", "GUI テストの仮想入力"}, {"floors", {floor, floor2}}, {"walls", json::array()}}}});
    QTemporaryDir folder;
    const QString one = folder.filePath(QStringLiteral("one.sbr")), other = folder.filePath(QStringLiteral("other.sbr"));
    QVERIFY(doc::saveDocument(m.document(), one.toStdString(), 0).ok());
    QVERIFY(m.undo());  // (another house)
    QVERIFY(doc::saveDocument(m.document(), other.toStdString(), 0).ok());
    QVERIFY(w.openFile(one));
    QCOMPARE(m.history().revision(), 0LL);
    bool opened = false, stuck = false;
    QTimer poll;
    connect(&poll, &QTimer::timeout, &w, [&] {
      if (auto* box = qobject_cast<QDialog*>(QApplication::activeModalWidget())) return box->reject();
      auto* d = w.findChild<QDialog*>(QStringLiteral("bearingWallDialog"));
      if (!d || opened) return;
      opened = true;
      QPointer<QDialog> window(d);
      QTimer::singleShot(3000, &w, [window, &stuck] {
        if (window && window->isVisible()) stuck = true, window->reject();
      });
      if (!w.openFile(other)) d->reject();
    });
    poll.start(700);
    action(w, "bearingWallAction")->trigger();
    poll.stop();
    QVERIFY(opened);
    QVERIFY(!stuck);
  }
};

QTEST_MAIN(BlankWalk5Gui)
#include "test_blankwalk5_gui.moc"
