// docs/lanes/energy1.md (lane energy1): A3-2 段1 on screen: the envelope's input table opened from the 敷地 menu (on its
// tab), a row taken in right there (この行を入れる…), and the inputs in a part's properties.
#include <QtTest/QtTest>
#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QDialog>
#include <QHeaderView>
#include <QPushButton>
#include <QStandardPaths>
#include <QTabWidget>
#include <QTableWidget>
#include <QTimer>
#include <functional>
#include <nlohmann/json.hpp>
#include "MainWindow.h"
#include "EnergyWebClient.h"  // docs/lanes/energy4.md
#include "sbr/doc/EnergyWeb.h"
#include "sbr/doc/Schedules.h"
#include <QMessageBox>
#include <QListWidget>
#include "sbr/doc/EnergyHouse.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/EnvelopeInputs.h"
#include "sbr/doc/EnvelopePerformance.h"
#include <QLabel>
#include "sbr/doc/Modeler.h"
#include <algorithm>
using namespace sbr;
using json = nlohmann::json;

namespace {
// Runs `fn` on the modal dialog named `name` once it is up (polling, as the dialogs are opened with exec()).
void onModal(const QString& name, std::function<void(QDialog*)> fn, int tries = 200, QDialog* not_ = nullptr) {
  QTimer::singleShot(25, [name, fn, tries, not_] {
    auto* d = qobject_cast<QDialog*>(QApplication::activeModalWidget());
    if (d && d != not_ && d->isVisible() && d->objectName() == name) fn(d);
    else if (tries > 0) onModal(name, fn, tries - 1, not_);
  });
}
// The button with this text, found first and pressed once: a press can close the window or fill it again, so the list
// of its buttons is not read after it.
void press(QDialog* d, const QString& text) {
  for (auto* b : d->findChildren<QPushButton*>())
    if (b->text() == text) return b->click();
}
std::string methodOf(const doc::Document& d, const std::string& id) {
  const auto* o = d.find(id);
  if (!o || !o->attributes.count("envelope")) return {};
  return json::parse(o->attributes.at("envelope")).value("method", std::string());
}
}  // namespace

class EnvelopeInputsGui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void methodChosenInTheProperties() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    QVERIFY(m.setLevels({{"", "1FL", 0}, {"", "2FL", 3000}}));
    api::CommandApi api{m};
    const auto ok = [&api](const std::string& command, const json& args) {
      const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
      if (!r.value("ok", false)) qWarning("%s", r.dump().c_str());
      return r.value("result", json());
    };
    ok("create_wall", {{"points", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}, {0, 0}}}, {"thickness", 200}, {"height", 3000}});
    const std::string slab = ok("create_slab", {{"outline", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}}}, {"top", 0}, {"thickness", 200}})["id"];
    w.setSelection({slab});
    QApplication::processEvents();
    auto* adjacent = w.findChild<QComboBox*>(QStringLiteral("envelopeAdjacent"));
    auto* method = w.findChild<QComboBox*>(QStringLiteral("envelopeMethod"));
    QVERIFY(adjacent);
    QVERIFY(method);
    QVERIFY2(adjacent->currentText().contains(QStringLiteral("形から")), qPrintable(adjacent->currentText()));
    QCOMPARE(method->currentText(), QStringLiteral("未入力"));
    const auto steps = m.history().undoCount();
    method->setCurrentIndex(method->findData(QStringLiteral("rigid")));
    emit method->activated(method->currentIndex());
    QTRY_COMPARE(methodOf(m.document(), slab), std::string("rigid"));
    QCOMPARE(m.history().undoCount(), steps + 1);
    auto* again = w.findChild<QComboBox*>(QStringLiteral("envelopeMethod"));
    QTRY_VERIFY(again && again->currentData().toString() == QStringLiteral("rigid"));
  }

  void tableOpenedFromTheMenuAndARowTakenIn() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    QVERIFY(m.setLevels({{"", "1FL", 0}, {"", "2FL", 3000}}));
    api::CommandApi api{m};
    const auto ok = [&api](const std::string& command, const json& args) {
      const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
      if (!r.value("ok", false)) qWarning("%s", r.dump().c_str());
      return r.value("result", json());
    };
    ok("create_wall", {{"points", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}, {0, 0}}}, {"thickness", 200}, {"height", 3000}});
    const std::string slab = ok("create_slab", {{"outline", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}}}, {"top", 0}, {"thickness", 200}})["id"];
    const auto targets = doc::envelopeTableTargets(m.document(), 17);
    const int floorRow = static_cast<int>(std::find(targets.begin(), targets.end(), slab) - targets.begin());
    QVERIFY(floorRow < static_cast<int>(targets.size()));
    auto* action = w.findChild<QAction*>(QStringLiteral("envelopeTableAction"));
    QVERIFY(action);
    bool opened = false, edited = false, reopened = false;
    QString tip;
    onModal(QStringLiteral("schedulesDialog"), [&](QDialog* d) {
      auto* tabs = d->findChild<QTabWidget*>(QStringLiteral("schedulesTabs"));
      opened = tabs && tabs->currentIndex() == 17 && tabs->tabText(17) == QStringLiteral("外皮の入力");
      auto* table = d->findChild<QTableWidget*>(QStringLiteral("envelopeInputTable"));
      if (!table) return d->reject();
      for (int c = 0; c < table->columnCount(); ++c)
        if (table->horizontalHeaderItem(c)->text() == QStringLiteral("隣接空間")) tip = table->horizontalHeaderItem(c)->toolTip();
      table->setCurrentCell(floorRow, 0);
      onModal(QStringLiteral("envelopeRowDialog"), [&](QDialog* row) {
        auto* method = row->findChild<QComboBox*>(QStringLiteral("envelopeRowMethod"));
        if (method) {
          method->setCurrentIndex(method->findData(QStringLiteral("rigid")));
          edited = true;
        }
        row->accept();
        // The table is read again, on the same tab.
        onModal(QStringLiteral("schedulesDialog"), [&](QDialog* d2) {
          auto* tabs2 = d2->findChild<QTabWidget*>(QStringLiteral("schedulesTabs"));
          reopened = tabs2 && tabs2->currentIndex() == 17;
          d2->reject();
        }, 200, d);
      });
      auto* button = d->findChild<QPushButton*>(QStringLiteral("envelopeRowEdit"));
      if (button) button->click();
      else d->reject();
    });
    action->trigger();
    QTRY_VERIFY(reopened);
    QVERIFY(opened);
    QVERIFY(edited);
    QVERIFY2(!tip.isEmpty(), "the 隣接空間 column has a short meaning");
    QCOMPARE(methodOf(m.document(), slab), std::string("rigid"));
  }

  // docs/lanes/energy2b.md (A3-2 段2): the input table shows UA (参考値) on top and leads to the reference calculation's
  // tab, whose rows are the parts by heat loss; a part not evaluated (the floor without its 工法) is taken in from there
  // and the tables window comes back on the same tab, with UA now worked out.
  void performanceTabByHeatLossAndARowTakenIn() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    QVERIFY(m.setLevels({{"", "GL", -500}, {"", "1FL", 0}, {"", "2FL", 3000}}));
    api::CommandApi api{m};
    const auto ok = [&api](const std::string& command, const json& args) {
      const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
      if (!r.value("ok", false)) qWarning("%s", r.dump().c_str());
      return r.value("result", json());
    };
    const json walls = ok("create_wall", {{"points", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}, {0, 0}}}, {"thickness", 200}, {"height", 3000}})["ids"];
    const std::string slab = ok("create_slab", {{"outline", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}}}, {"top", 0}, {"thickness", 200}})["id"];
    ok("set_insulation", {{"ids", walls}, {"material", "高性能グラスウール 16K"}, {"thickness_mm", 105}, {"conductivity", 0.038},
                          {"placement", "fill"}, {"source", "架空のカタログ"}});
    ok("set_insulation", {{"ids", {slab}}, {"material", "押出法ポリスチレンフォーム 3種"}, {"thickness_mm", 65}, {"conductivity", 0.028},
                          {"placement", "fill"}, {"source", "架空のカタログ"}});
    const std::string outline = ok("create_polygon", {{"points", {{-2000, -2000, 0}, {14000, -2000, 0}, {14000, 10000, 0}, {-2000, 10000, 0}}}})["id"];
    ok("set_site_boundary", {{"outline", outline}, {"source", "架空の測量図"}});
    ok("set_energy_route", {{"route", "performance"}, {"region", 6}, {"source", "架空の案内"}});
    ok("set_site_north", {{"angle", 0}, {"source", "架空の測量図"}});
    // lane lawsafe1 E4: UA of a house with no roof is not evaluated
    const std::string roof = ok("create_roof", {{"outline", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}}}, {"kind", "gable"}, {"height", 3000}, {"pitch", 4}, {"eave", 600}})["id"];
    ok("set_insulation", {{"ids", {roof}}, {"material", "フェノールフォーム"}, {"thickness_mm", 90}, {"conductivity", 0.020},
                       {"placement", "fill"}, {"source", "架空のカタログ"}});
    QVERIFY(!doc::envelopePerformance(m.document()).ua.value);  // the floor's 工法 is missing
    const auto targets = doc::envelopePerformanceTargets(m.document());
    const int floorRow = static_cast<int>(std::find(targets.begin(), targets.end(), slab) - targets.begin());
    QVERIFY(floorRow < static_cast<int>(targets.size()));
    auto* action = w.findChild<QAction*>(QStringLiteral("envelopeTableAction"));
    QVERIFY(action);
    bool summaryShown = false, onNineteen = false, firstRanked = false, edited = false, reopened = false;
    onModal(QStringLiteral("schedulesDialog"), [&](QDialog* d) {
      auto* tabs = d->findChild<QTabWidget*>(QStringLiteral("schedulesTabs"));
      auto* summary = d->findChild<QLabel*>(QStringLiteral("envelopeInputSummary"));
      summaryShown = summary && summary->text().contains(QStringLiteral("UA")) && summary->text().contains(QStringLiteral("参考値"));
      auto* go = d->findChild<QPushButton*>(QStringLiteral("envelopePerformanceOpen"));
      if (!tabs || !go) return d->reject();
      go->click();
      onNineteen = tabs->currentIndex() == 19 && tabs->tabText(19) == QStringLiteral("外皮の参考計算");
      auto* table = d->findChild<QTableWidget*>(QStringLiteral("envelopePerformanceTable"));
      if (!table) return d->reject();
      firstRanked = table->rowCount() > 4 && table->item(0, 1)->text() == QStringLiteral("UA") && table->item(3, 0)->text() == QStringLiteral("1") &&
                    table->item(floorRow, 0)->text() == QStringLiteral("―");
      table->setCurrentCell(floorRow, 0);
      onModal(QStringLiteral("envelopeRowDialog"), [&](QDialog* row) {
        auto* method = row->findChild<QComboBox*>(QStringLiteral("envelopeRowMethod"));
        if (method) {
          method->setCurrentIndex(method->findData(QStringLiteral("rigid")));
          edited = true;
        }
        row->accept();
        onModal(QStringLiteral("schedulesDialog"), [&](QDialog* d2) {
          auto* tabs2 = d2->findChild<QTabWidget*>(QStringLiteral("schedulesTabs"));
          auto* summary2 = d2->findChild<QLabel*>(QStringLiteral("envelopePerformanceSummary"));
          reopened = tabs2 && tabs2->currentIndex() == 19 && summary2 && summary2->text().contains(QStringLiteral("熱の逃げの大きい部位"));
          d2->reject();
        }, 200, d);
      });
      auto* button = d->findChild<QPushButton*>(QStringLiteral("envelopePerformanceRowEdit"));
      if (button) button->click();
      else d->reject();
    });
    action->trigger();
    QTRY_VERIFY(reopened);
    QVERIFY(summaryShown);
    QVERIFY(onNineteen);
    QVERIFY(firstRanked);
    QVERIFY(edited);
    QCOMPARE(methodOf(m.document(), slab), std::string("rigid"));
    QVERIFY(doc::envelopePerformance(m.document()).ua.value);  // worked out now
  }

  // docs/lanes/energy3.md: a 基礎壁 row of the input table (17) takes the 基礎断熱's scope in its row window; the 基礎断熱
  // guessed from the stems' insulation turns to 土間床等の所だけ, and the floor comes back into the table.
  void foundationWallRowTakesTheScope() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    QVERIFY(m.setLevels({{"", "GL", -500}, {"", "1FL", 0}, {"", "2FL", 3000}}));
    api::CommandApi api{m};
    const auto ok = [&api](const std::string& command, const json& args) {
      const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
      if (!r.value("ok", false)) qWarning("%s", r.dump().c_str());
      return r.value("result", json());
    };
    const json walls = ok("create_wall", {{"points", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}, {0, 0}}}, {"thickness", 200}, {"height", 3000}})["ids"];
    ok("create_room", {{"at", {4000, 3000}}, {"name", "LDK"}});
    const std::string root = ok("create_box", {{"origin", {20000, 20000, 0}}, {"width", 10}, {"depth", 10}, {"height", 10}})["id"];
    const std::string mat = ok("create_box", {{"origin", {0, 0, -450}}, {"width", 8000}, {"depth", 6000}, {"height", 150}})["id"];
    const std::string stem = ok("create_box", {{"origin", {-75, -75, -450}}, {"width", 150}, {"depth", 6150}, {"height", 350}})["id"];
    QVERIFY(m.setAttributeValues("kind", {{mat, "foundation_slab"}, {stem, "foundation_stem"}}));
    QVERIFY(m.setAttributeValues("foundation_owner", {{mat, root}, {stem, root}}));
    QVERIFY(m.setAttributeValues("foundation_plan", {{root, json{{"inputs", {{"stem_width", 150}}}}.dump()}}));
    ok("set_insulation", {{"ids", {stem}}, {"material", "押出法ポリスチレンフォーム 3種"}, {"thickness_mm", 50}, {"conductivity", 0.028},
                          {"placement", "inside"}, {"source", "架空のカタログ"}});
    const std::string outline = ok("create_polygon", {{"points", {{-2000, -2000, 0}, {14000, -2000, 0}, {14000, 10000, 0}, {-2000, 10000, 0}}}})["id"];
    ok("set_site_boundary", {{"outline", outline}, {"source", "架空の測量図"}});
    ok("set_energy_route", {{"route", "performance"}, {"region", 6}, {"source", "架空の案内"}});
    ok("set_site_north", {{"angle", 0}, {"source", "架空の測量図"}});
    QCOMPARE(doc::envelopeInputs(m.document()).foundation.scope, std::string("whole"));
    auto* action = w.findChild<QAction*>(QStringLiteral("envelopeTableAction"));
    QVERIFY(action);
    bool found = false, guessShown = false, reopened = false;
    onModal(QStringLiteral("schedulesDialog"), [&](QDialog* d) {
      auto* table = d->findChild<QTableWidget*>(QStringLiteral("envelopeInputTable"));
      auto* edit = d->findChild<QPushButton*>(QStringLiteral("envelopeRowEdit"));
      if (!table || !edit) return d->reject();
      int row = -1;
      for (int r = 0; r < table->rowCount(); ++r)
        if (table->item(r, 0) && table->item(r, 0)->text() == QStringLiteral("基礎壁")) row = r;
      if (row < 0) return d->reject();
      found = true;
      table->setCurrentCell(row, 0);
      onModal(QStringLiteral("envelopeRowDialog"), [&](QDialog* rowDialog) {
        auto* scope = rowDialog->findChild<QComboBox*>(QStringLiteral("envelopeRowFoundation"));
        if (!scope) return rowDialog->reject();
        guessShown = scope->itemText(0).contains(QStringLiteral("基礎断熱"));
        scope->setCurrentIndex(scope->findData(QStringLiteral("earth")));
        rowDialog->accept();
        onModal(QStringLiteral("schedulesDialog"), [&](QDialog* d2) {
          reopened = true;
          d2->reject();
        }, 200, d);
      });
      edit->click();
    });
    action->trigger();
    QTRY_VERIFY(reopened);
    QVERIFY(found);
    QVERIFY(guessShown);
    const doc::EnvelopeInputs in = doc::envelopeInputs(m.document());
    QCOMPARE(in.foundation.scope, std::string("earth"));
    QVERIFY(in.foundation.scopeGiven);
    QVERIFY(std::any_of(in.parts.begin(), in.parts.end(), [](const doc::EnvelopePart& p) { return p.part == "floor"; }));
  }

  // docs/lanes/energy3.md (段4): the 省エネ適判's documents from the 敷地 menu; a 抜け row of the 機器表 opens the equipment
  // window, where 位置・制御方法 go in; opened again, the row is 明示あり.
  void energyDocumentsFromTheMenuToTheEquipment() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    QVERIFY(m.setLevels({{"", "GL", -500}, {"", "1FL", 0}, {"", "2FL", 3000}}));
    api::CommandApi api{m};
    const auto ok = [&api](const std::string& command, const json& args) {
      const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
      if (!r.value("ok", false)) qWarning("%s", r.dump().c_str());
      return r.value("result", json());
    };
    ok("create_wall", {{"points", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}, {0, 0}}}, {"thickness", 200}, {"height", 3000}});
    ok("create_room", {{"at", {4000, 3000}}, {"name", "LDK"}});
    const std::string outline = ok("create_polygon", {{"points", {{-2000, -2000, 0}, {14000, -2000, 0}, {14000, 10000, 0}, {-2000, 10000, 0}}}})["id"];
    ok("set_site_boundary", {{"outline", outline}, {"source", "架空の測量図"}});
    ok("set_energy_route", {{"route", "performance"}, {"region", 6}, {"source", "架空の案内"}});
    ok("set_site_north", {{"angle", 0}, {"source", "架空の測量図"}});
    ok("set_equipment", {{"items", {{{"kind", "heating_cooling"}, {"name", "ルームエアコン"}, {"value", "区分（い）"}}}}});
    auto* action = w.findChild<QAction*>(QStringLiteral("energyDocumentsAction"));
    QVERIFY(action);
    QString state, summaryText;
    bool equipmentOpened = false;
    onModal(QStringLiteral("energyDocumentDialog"), [&](QDialog* d) {
      auto* summary = d->findChild<QLabel*>(QStringLiteral("energyDocumentSummary"));
      auto* table = d->findChild<QTableWidget*>(QStringLiteral("energyDocumentTable"));
      if (!summary || !table) return d->reject();
      summaryText = summary->text();
      int row = -1;
      for (int r = 0; r < table->rowCount(); ++r)
        if (table->item(r, 1)->text() == QStringLiteral("機器表") && table->item(r, 2)->text().startsWith(QStringLiteral("空気調和設備の")))
          row = r;
      if (row < 0) return d->reject();
      state = table->item(row, 3)->text();
      onModal(QStringLiteral("equipmentDialog"), [&](QDialog* e) {
        auto* t = e->findChild<QTableWidget*>(QStringLiteral("equipmentTable"));
        if (!t || t->columnCount() != 8) return e->reject();
        equipmentOpened = t->horizontalHeaderItem(6)->text() == QStringLiteral("位置");
        t->item(0, 6)->setText(QStringLiteral("LDK 壁付け"));
        t->item(0, 7)->setText(QStringLiteral("リモコン（温度・時間）"));
        e->accept();
      }, 200, d);
      table->setCurrentCell(row, 0);
      emit table->cellDoubleClicked(row, 0);
    });
    action->trigger();
    QTRY_VERIFY(equipmentOpened);
    QCOMPARE(state, QStringLiteral("抜け"));
    QVERIFY2(summaryText.contains(QStringLiteral("抜け")), qPrintable(summaryText));
    const auto items = doc::Modeler::equipmentOf(m.document());
    QCOMPARE(items.size(), std::size_t(1));
    QCOMPARE(QString::fromStdString(items[0].location), QStringLiteral("LDK 壁付け"));
    QCOMPARE(QString::fromStdString(items[0].control), QStringLiteral("リモコン（温度・時間）"));
    QString again;
    onModal(QStringLiteral("energyDocumentDialog"), [&](QDialog* d) {
      auto* table = d->findChild<QTableWidget*>(QStringLiteral("energyDocumentTable"));
      for (int r = 0; table && r < table->rowCount(); ++r)
        if (table->item(r, 1)->text() == QStringLiteral("機器表") && table->item(r, 2)->text().startsWith(QStringLiteral("空気調和設備の")))
          again = table->item(r, 3)->text();
      d->reject();
    });
    action->trigger();
    QTRY_COMPARE(again, QStringLiteral("明示あり"));
  }

  // docs/lanes/energy4.md (A3-2 段3): the national web program from the input table. The network is replaced by a
  // stand-in (nothing leaves the PC). Missing inputs: the send button is off. Then: the window shows what goes where and
  // the credit; 「やめる」 sends nothing; 「送る」 sends once, and the result sits beside the reference calculation and in the
  // project outline (one undo step).
  void webProgramFromTheTableAfterAYes() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    const std::string slab = energyHouse(m);
    int calls = 0;
    std::string sentTo, sentBody, firstName;
    app::setEnergyWebTransport([&](const std::string& url, const std::string& body) {
      ++calls;
      sentTo = url;
      sentBody = body;
      return app::EnergyWebReply{200,
                                 "<CalcResult Region=\"R6\" UA=\"0.52\" UAStandard=\"0.87\" EaterAC=\"0.4\" "
                                 "EaterACStandard=\"2.8\" EaterAH=\"0.6\" TotalArea=\"181.00\"><Components><ComponentResult Name=\"" +
                                     firstName + "\" U=\"0.4334797936\"/></Components></CalcResult>",
                                 ""};
    });
    // the floor's 工法 missing: the way to send is off, the window says why
    auto* webAction = w.findChild<QAction*>(QStringLiteral("energyWebAction"));
    QVERIFY(webAction);
    bool offWhileMissing = false;
    onModal(QStringLiteral("energyWebDialog"), [&](QDialog* d) {
      auto* send = d->findChild<QPushButton*>(QStringLiteral("energyWebSend"));
      auto* missing = d->findChild<QLabel*>(QStringLiteral("energyWebMissing"));
      offWhileMissing = send && !send->isEnabled() && missing && missing->text().contains(QStringLiteral("工法"));
      d->reject();
    });
    webAction->trigger();
    QTRY_VERIFY(offWhileMissing);
    ok(m, "set_envelope_inputs", {{"items", {{{"id", slab}, {"method", "rigid"}}}}});
    firstName = doc::envelopeXml(m.document()).rows.at(0).name;  // the program's answer names the parts as sent

    auto* tableAction = w.findChild<QAction*>(QStringLiteral("envelopeTableAction"));
    QVERIFY(tableAction);
    bool shown = false, stopped = false, resultShown = false, done = false;
    onModal(QStringLiteral("schedulesDialog"), [&](QDialog* tables) {
      auto* open = tables->findChild<QPushButton*>(QStringLiteral("envelopeWebOpen17"));
      if (!open || !tables->findChild<QPushButton*>(QStringLiteral("envelopeXmlExport17"))) return tables->reject();
      onModal(QStringLiteral("energyWebDialog"), [&](QDialog* d) {
        auto* summary = d->findChild<QLabel*>(QStringLiteral("energyWebSummary"));
        auto* where = d->findChild<QLabel*>(QStringLiteral("energyWebWhere"));
        auto* credit = d->findChild<QLabel*>(QStringLiteral("energyWebCredit"));
        auto* rows = d->findChild<QTableWidget*>(QStringLiteral("energyWebRows"));
        auto* send = d->findChild<QPushButton*>(QStringLiteral("energyWebSend"));
        shown = summary && summary->text().startsWith(QStringLiteral("送れます")) && where &&
                where->toolTip().contains(QStringLiteral("envelope/1/v3110/eval"))  /* lane wording2: on the tooltip */ && credit &&
                credit->text().contains(QStringLiteral("判定プログラムAPI機能を使用しています")) && rows && rows->rowCount() > 4 &&
                send && send->isEnabled();
        if (!send) return d->reject();
        // first 「やめる」: nothing goes out
        onModal(QStringLiteral("energyWebConfirm"), [&](QDialog* ask) {
          press(ask, QStringLiteral("やめる"));
          QTimer::singleShot(50, [&, d, send] {
            stopped = calls == 0;
            // then 「送る」
            onModal(QStringLiteral("energyWebConfirm"), [&](QDialog* ask2) {
              press(ask2, QStringLiteral("送る"));
              QTimer::singleShot(100, [&, d] {
                auto* result = d->findChild<QTableWidget*>(QStringLiteral("energyWebResult"));
                auto* note = d->findChild<QLabel*>(QStringLiteral("energyWebResultNote"));
                auto* rows2 = d->findChild<QTableWidget*>(QStringLiteral("energyWebRows"));
                // the program's U of the first part beside the reference calculation's
                const bool partShown = rows2 && rows2->item(0, 4) && rows2->item(0, 4)->text().startsWith(QStringLiteral("U 0.433（0."));
                resultShown = partShown && result && result->item(0, 0) && result->item(0, 0)->text() == QStringLiteral("0.52") &&
                              result->item(0, 2) && result->item(0, 2)->text() != QStringLiteral("未評価") && note &&
                              note->text().contains(QStringLiteral("今のモデルの値で送った結果"));
                d->reject();
                QTimer::singleShot(50, [&] {
                  if (auto* t = qobject_cast<QDialog*>(QApplication::activeModalWidget())) t->reject();
                  done = true;
                });
              });
            }, 200, ask);
            send->click();
          });
        });
        send->click();
      }, 200, tables);
      open->click();
    });
    const auto steps = m.history().undoCount();
    tableAction->trigger();
    QTRY_VERIFY(done);
    app::setEnergyWebTransport({});
    QVERIFY(shown);
    QVERIFY(stopped);
    QVERIFY(resultShown);
    QCOMPARE(calls, 1);
    QCOMPARE(sentTo, std::string("https://api.lowenergy.mlit.go.jp/envelope/1/v3110/eval"));
    QVERIFY(sentBody.rfind("<Envelope Version=\"3\" Region=\"6\">", 0) == 0);
    QCOMPARE(m.history().undoCount(), steps + 1);
    const auto record = doc::energyWebRecord(m.document());
    QVERIFY(record && record->ua && *record->ua == 0.52);
    QVERIFY(doc::projectOutline(m.document()).count("energy_web_result"));
  }

  // No network (the stand-in says so): the person is told in words and offered the XML file; nothing is kept.
  void noNetworkPointsToTheXmlFile() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    const std::string slab = energyHouse(m);
    ok(m, "set_envelope_inputs", {{"items", {{{"id", slab}, {"method", "rigid"}}}}});
    int calls = 0;
    app::setEnergyWebTransport([&](const std::string&, const std::string&) {
      ++calls;
      return app::EnergyWebReply{0, "", "Host api.lowenergy.mlit.go.jp not found"};
    });
    auto* webAction = w.findChild<QAction*>(QStringLiteral("energyWebAction"));
    QVERIFY(webAction);
    QString words;
    bool offered = false, done = false;
    onModal(QStringLiteral("energyWebDialog"), [&](QDialog* d) {
      auto* send = d->findChild<QPushButton*>(QStringLiteral("energyWebSend"));
      if (!send) return d->reject();
      onModal(QStringLiteral("energyWebConfirm"), [&](QDialog* ask) {
        onModal(QStringLiteral("energyWebError"), [&](QDialog* error) {
          if (auto* box = qobject_cast<QMessageBox*>(error)) words = box->text();
          for (auto* b : error->findChildren<QPushButton*>()) {
            if (b->text() == QStringLiteral("XML を書き出す…")) offered = true;
          }
          press(error, QStringLiteral("閉じる"));
          QTimer::singleShot(50, [&, d] {
            d->reject();
            done = true;
          });
        }, 200, ask);
        press(ask, QStringLiteral("送る"));
      });
      send->click();
    });
    webAction->trigger();
    QTRY_VERIFY(done);
    QCOMPARE(calls, 1);
    QVERIFY2(words.contains(QStringLiteral("届きませんでした")) && words.contains(QStringLiteral("XML を書き出す")), qPrintable(words));
    QVERIFY(offered);
    QVERIFY(!doc::energyWebRecord(m.document()));
    app::setEnergyWebTransport({});
  }

  // docs/lanes/energy5.md: the 一次エネ window from the equipment window's button. A missing row goes to its field (its
  // tab, focused); choices made there go in with 「入れる」 (one undo step); with the envelope's result kept, 「送る」 → 「送る」
  // sends once (the stand-in) and BEI sits in the result table.
  void energyHouseFromTheEquipmentWindow() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    const std::string slab = energyHouse(m);
    ok(m, "set_envelope_inputs", {{"items", {{{"id", slab}, {"method", "rigid"}}}}});
    const std::string ldk = ok(m, "create_room", {{"at", {4000, 3000}}, {"name", "LDK"}})["id"];
    ok(m, "set_room_finish", {{"id", ldk}, {"kind", "living"}});
    // the envelope program's answer kept, as after energy4's send
    doc::EnvelopeWebResult env;
    env.ok = true;
    env.ua = 0.52;
    env.uaStandard = 0.87;
    env.etaAC = 1.4;
    env.etaACStandard = 2.8;
    env.etaAH = 2.1;
    env.totalArea = 180.0;
    QVERIFY(doc::recordEnvelopeWebResult(m, doc::envelopeXml(m.document()), env, "2026-12-04T09:00:00", doc::kEnvelopeEvalUrl));
    // everything but the main rooms' lighting, which the window takes
    json items = {{"zone.ldk.wind", "0"}, {"zone.other.wind", "0"}, {"envelope.method", "Real"}, {"heating.ldk.kind", "room_ac"},
                  {"heating.ldk.compressor", "Single"}, {"heating.other.kind", "none"}, {"cooling.ldk.kind", "room_ac"},
                  {"cooling.ldk.compressor", "Single"}, {"cooling.other.kind", "none"}, {"vent.type", "WallMount2or3"},
                  {"vent.frequency", "HalfPerHour"}, {"vent.heat_exchanger", "None"}, {"hw.type", "none"},
                  {"light.other.kind", "none"}, {"light.non.kind", "none"}, {"pv.use", "no"}};
    ok(m, "set_energy_house", {{"items", items}});
    int calls = 0;
    std::string body;
    app::setEnergyWebTransport([&](const std::string& url, const std::string& sent) {
      ++calls;
      body = url + "\n" + sent;
      return app::EnergyWebReply{200,
                                 "<response><E_T_gn_du_GJ_WO>28.9</E_T_gn_du_GJ_WO><E_ST_gn_du_GJ_WO>34.4</E_ST_gn_du_GJ_WO>"
                                 "<STATUS_gn_p>達成</STATUS_gn_p><BEI_gn_du>0.85</BEI_gn_du><ProgramVersion>3.11.0</ProgramVersion></response>",
                                 ""};
    });
    auto* equipment = w.findChild<QAction*>(QStringLiteral("equipmentAction"));
    QVERIFY(equipment);
    bool jumped = false, applied = false, shown = false, done = false;
    onModal(QStringLiteral("equipmentDialog"), [&](QDialog* d) {
      auto* go = d->findChild<QPushButton*>(QStringLiteral("equipmentEnergyHouse"));
      if (!go) return d->reject();
      onModal(QStringLiteral("energyHouseDialog"), [&](QDialog* h) {
        auto* missing = h->findChild<QListWidget*>(QStringLiteral("energyHouseMissing"));
        auto* tabs = h->findChild<QTabWidget*>(QStringLiteral("energyHouseTabs"));
        auto* kind = h->findChild<QComboBox*>(QStringLiteral("energyHouse_light.main.kind"));
        if (!missing || !tabs || !kind || missing->count() == 0) return h->reject();
        // the first missing row is the main rooms' lighting: a double click goes to its tab and field
        emit missing->itemDoubleClicked(missing->item(0));
        QTimer::singleShot(50, [&, h, tabs, kind] {
          jumped = tabs->tabText(tabs->currentIndex()) == QStringLiteral("照明") && QTest::qWaitFor([&] { return kind->hasFocus(); }, 5000);
          kind->setCurrentIndex(kind->findData(QStringLiteral("LED")));
          emit kind->activated(kind->currentIndex());
          for (const char* key : {"energyHouse_light.main.multi", "energyHouse_light.main.dimming"}) {
            auto* box = h->findChild<QComboBox*>(QString::fromLatin1(key));
            box->setCurrentIndex(box->count() - 1);  // 採用しない
            emit box->activated(box->currentIndex());
          }
          h->findChild<QPushButton*>(QStringLiteral("energyHouseApply"))->click();
          applied = doc::energyHouseSpec(m.document()).count("light.main.kind") > 0;
          onModal(QStringLiteral("energyHouseConfirm"), [&](QDialog* ask) {
            press(ask, QStringLiteral("送る"));
            QTimer::singleShot(100, [&, h] {
              auto* result = h->findChild<QTableWidget*>(QStringLiteral("energyHouseResult"));
              shown = result && result->rowCount() > 0 && result->item(0, 1) && result->item(0, 1)->text() == QStringLiteral("0.85");
              h->reject();
              done = true;
            });
          }, 200, h);
          h->findChild<QPushButton*>(QStringLiteral("energyHouseSend"))->click();
        });
      }, 200, d);
      go->click();
    });
    equipment->trigger();
    QTRY_VERIFY(done);
    app::setEnergyWebTransport({});
    QVERIFY(jumped);
    QVERIFY(applied);
    QVERIFY(shown);
    QCOMPARE(calls, 1);
    QVERIFY2(QString::fromStdString(body).startsWith(QStringLiteral("https://api.lowenergy.mlit.go.jp/house/1/v3110/eval\n<request><model>")),
             body.c_str());
    QVERIFY(doc::houseWebRecord(m.document()).has_value());
    QVERIFY(doc::projectOutline(m.document()).count("energy_house_result"));
  }

  // docs/lanes/energy6.md §1: what the equipment list gives sits under its field with where it was read; one goes in with
  // its button, the rest of the empty ones with 「まとめて入れる」; nothing is in the model before 「設備をモデルに入れる」.
  void energyHouseTakesFromTheEquipmentList() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    energyHouse(m);
    const std::string ldk = ok(m, "create_room", {{"at", {4000, 3000}}, {"name", "LDK"}})["id"];
    ok(m, "set_room_finish", {{"id", ldk}, {"kind", "living"}});
    json items = json::array();
    items.push_back({{"kind", "heating_cooling"}, {"name", "ルームエアコン"}, {"value", "エネルギー消費効率の区分（い）"}, {"location", "LDK 壁付け"}});
    items.push_back({{"kind", "ventilation"}, {"name", "壁付け第3種換気"}, {"value", "比消費電力 0.3 W/(m3/h)"}, {"control", "24時間連続運転"}});
    items.push_back({{"kind", "hot_water"}, {"name", "ガス給湯器"}, {"value", "モード熱効率 83.7%"}});
    ok(m, "set_equipment", {{"items", items}});
    ok(m, "set_energy_house", {{"items", {{"vent.type", "WallMount1"}}}});
    const auto steps = m.history().undoCount();
    auto* equipment = w.findChild<QAction*>(QStringLiteral("equipmentAction"));
    QVERIFY(equipment);
    QString hint, open, differs, summary;
    bool untouched = false, one = false, kept = false, all = false, same = false, done = false;
    onModal(QStringLiteral("equipmentDialog"), [&](QDialog* d) {
      onModal(QStringLiteral("energyHouseDialog"), [&](QDialog* h) {
        const auto label = [&](const char* key) { return h->findChild<QLabel*>(QStringLiteral("energyHouseHint_") + QString::fromLatin1(key)); };
        const auto box = [&](const char* key) { return h->findChild<QComboBox*>(QStringLiteral("energyHouse_") + QString::fromLatin1(key)); };
        const auto take = [&](const char* key) { return h->findChild<QPushButton*>(QStringLiteral("energyHouseTake_") + QString::fromLatin1(key)); };
        hint = label("heating.ldk.kind")->text();
        open = label("hw.type")->text();
        differs = label("vent.type")->text();
        summary = h->findChild<QLabel*>(QStringLiteral("energyHouseCandidates"))->text();
        look(h, QStringLiteral("candidates"), 1);
        untouched = box("heating.ldk.kind")->currentData().toString().isEmpty();
        take("heating.ldk.kind")->click();
        one = box("heating.ldk.kind")->currentData().toString() == QStringLiteral("room_ac") && box("cooling.ldk.kind")->currentData().toString().isEmpty();
        h->findChild<QPushButton*>(QStringLiteral("energyHouseTakeAll"))->click();
        all = box("cooling.ldk.kind")->currentData().toString() == QStringLiteral("room_ac") &&
              box("vent.type")->currentData().toString() == QStringLiteral("WallMount1");  // a value there stays
        kept = m.history().undoCount() == steps;
        take("vent.type")->click();
        same = take("vent.type")->isHidden() || !label("vent.type")->isVisibleTo(h);
        h->findChild<QPushButton*>(QStringLiteral("energyHouseApply"))->click();
        h->reject();
        done = true;
      }, 200, d);
      d->findChild<QPushButton*>(QStringLiteral("equipmentEnergyHouse"))->click();
    });
    equipment->trigger();
    QTRY_VERIFY(done);
    QVERIFY2(hint.contains(QStringLiteral("機器表 1 行目「ルームエアコン」")), qPrintable(hint));
    QVERIFY2(open.contains(QStringLiteral("潜熱回収型")) && open.contains(QStringLiteral("決まりません")), qPrintable(open));
    QVERIFY2(differs.contains(QStringLiteral("違います")), qPrintable(differs));
    QVERIFY2(summary.contains(QStringLiteral("空いている欄")) && summary.contains(QStringLiteral("違う値が 1 件")), qPrintable(summary));
    QVERIFY(untouched && one && all && kept && same);
    QCOMPARE(m.history().undoCount(), steps + 1);
    const auto spec = doc::energyHouseSpec(m.document());
    QCOMPARE(spec.at("vent.type"), std::string("WallMount2or3"));
    QCOMPARE(spec.at("heating.ldk.rac_efficiency"), std::string("I"));
  }

  // docs/lanes/energy6.md §2: only the fields what is chosen asks for are in the window; choosing brings the others; a
  // missing one is reached by its row; the values go in at once.
  void energyHouseShowsOnlyWhatIsAsked() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    energyHouse(m);
    auto* equipment = w.findChild<QAction*>(QStringLiteral("equipmentAction"));
    QVERIFY(equipment);
    QStringList wrong;
    QString tabs;
    bool done = false;
    onModal(QStringLiteral("equipmentDialog"), [&](QDialog* d) {
      onModal(QStringLiteral("energyHouseDialog"), [&](QDialog* h) {
        const auto shown = [&](const char* key) {
          auto* e = h->findChild<QWidget*>(QStringLiteral("energyHouse_") + QString::fromLatin1(key));
          return e && !e->parentWidget()->isHidden();
        };
        const auto want = [&](const char* key, bool yes) {
          if (shown(key) != yes) wrong << QString::fromLatin1(key) + (yes ? QStringLiteral(" not shown") : QStringLiteral(" shown"));
        };
        const auto choose = [&](const char* key, const char* code) {
          auto* box = h->findChild<QComboBox*>(QStringLiteral("energyHouse_") + QString::fromLatin1(key));
          const int i = box ? box->findData(QString::fromLatin1(code)) : -1;
          if (i < 0) {
            wrong << QStringLiteral("no choice ") + QString::fromLatin1(key);
            return;
          }
          box->setCurrentIndex(i);
          emit box->activated(i);
        };
        auto* tab = h->findChild<QTabWidget*>(QStringLiteral("energyHouseTabs"));
        for (int i = 0; i < tab->count(); ++i) tabs += tab->tabText(i) + QLatin1Char(' ');
        want("heating.source.type", false), want("heating.central.vav", false), want("cg.unit", false), want("shw.type", false);
        choose("heating.ldk.kind", "hotwater_floor");
        want("heating.source.type", true), want("heating.ldk.upward_rate", true), want("heating.ldk.rac_efficiency", false);
        want("heating.source.pipe", false);
        choose("heating.source.type", "GasLatentHeatRecovery");
        want("heating.source.pipe", true), want("heating.source.exchanger", false);
        look(h, QStringLiteral("hotwater"), 1);
        choose("heating.method", "Central");
        want("heating.ldk.kind", false), want("heating.source.type", false), want("heating.central.vav", true), want("heating.central.rated_power", false);
        choose("heating.central.spec", "InputRatedOnly");
        want("heating.central.rated_power", true), want("heating.central.middle_power", false);
        choose("heating.method", "Individual");
        want("heating.ldk.kind", true), want("heating.central.vav", false);
        choose("cg.use", "yes"), choose("cg.unit", "GEC");
        want("cg.p.RatedPower", true), want("cg.unit_number", false);
        h->findChild<QPushButton*>(QStringLiteral("energyHouseApply"))->click();
        auto* missing = h->findChild<QListWidget*>(QStringLiteral("energyHouseMissing"));
        bool reached = false;
        for (int i = 0; i < missing->count(); ++i)
          if (missing->item(i)->text().contains(QStringLiteral("定格発電出力"))) {
            emit missing->itemDoubleClicked(missing->item(i));
            reached = tab->tabText(tab->currentIndex()) == QStringLiteral("コージェネ");
          }
        if (!reached) wrong << QStringLiteral("the missing row does not go to its tab");
        h->reject();
        done = true;
      }, 200, d);
      d->findChild<QPushButton*>(QStringLiteral("equipmentEnergyHouse"))->click();
    });
    equipment->trigger();
    QTRY_VERIFY(done);
    QVERIFY2(wrong.isEmpty(), qPrintable(wrong.join(QStringLiteral("; "))));
    QVERIFY2(tabs.contains(QStringLiteral("太陽熱給湯")) && tabs.contains(QStringLiteral("空気集熱")), qPrintable(tabs));
    QCOMPARE(doc::energyHouseSpec(m.document()).at("heating.ldk.kind"), std::string("hotwater_floor"));
  }

  // docs/lanes/energy6.md §3: the last result beside the one before (前回 → 今回, by use, what was changed); a change after it
  // makes it old in words; the earlier setting back is one undo step.
  void energyHouseBeforeAndNow() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    energyHouse(m);
    const auto send = [&](const char* bei, const char* water, const char* at) {
      const auto r = doc::parseHouseWebResult(200, std::string("<response><BEI_gn_du>") + bei + "</BEI_gn_du><STATUS_gn_p>達成</STATUS_gn_p><E_H>13383</E_H><E_W>" +
                                                       water + "</E_W><ProgramVersion>3.11.0</ProgramVersion></response>", "");
      return static_cast<bool>(doc::recordHouseWebResult(m, doc::energyHouseXml(m.document()), r, at, doc::kHouseEvalUrl));
    };
    ok(m, "set_energy_house", {{"items", {{"hw.type", "GasClassic"}, {"hw.install", "TapAndBath"}, {"hw.jis_efficiency", "80"}}}});
    QVERIFY(send("0.86", "20000", "2026-12-30T09:00:00"));
    ok(m, "set_energy_house", {{"items", {{"hw.type", "GasLatentHeatRecovery"}, {"hw.jis_efficiency", "92"}}}});
    QVERIFY(send("0.79", "17600", "2026-12-30T10:00:00"));
    const auto steps = m.history().undoCount();
    QString line, water, changes, before, after;
    bool applied = false, done = false;
    auto* equipment = w.findChild<QAction*>(QStringLiteral("equipmentAction"));
    onModal(QStringLiteral("equipmentDialog"), [&](QDialog* d) {
      onModal(QStringLiteral("energyHouseDialog"), [&](QDialog* h) {
        auto* stale = h->findChild<QLabel*>(QStringLiteral("energyHouseStale"));
        line = h->findChild<QLabel*>(QStringLiteral("energyHouseChange"))->text();
        auto* result = h->findChild<QTableWidget*>(QStringLiteral("energyHouseResult"));
        for (int r = 0; r < result->rowCount(); ++r)
          if (result->item(r, 0)->text() == QStringLiteral("給湯")) water = result->item(r, 2)->text() + QLatin1Char('|') + result->item(r, 1)->text() + QLatin1Char('|') + result->item(r, 3)->text();
        auto* list = h->findChild<QListWidget*>(QStringLiteral("energyHouseChanged"));
        for (int i = 0; i < list->count(); ++i) changes += list->item(i)->text() + QLatin1Char('\n');
        look(h, QStringLiteral("before_now"), 4);
        before = stale->isHidden() ? QString() : stale->text();
        h->findChild<QPushButton*>(QStringLiteral("energyHouseRestore"))->click();
        applied = h->findChild<QComboBox*>(QStringLiteral("energyHouse_hw.type"))->currentData().toString() == QStringLiteral("GasClassic");
        look(h, QStringLiteral("stale"), 4);
        after = stale->isHidden() ? QString() : stale->text();
        h->reject();
        done = true;
      }, 200, d);
      d->findChild<QPushButton*>(QStringLiteral("equipmentEnergyHouse"))->click();
    });
    equipment->trigger();
    QTRY_VERIFY(done);
    QVERIFY2(line.contains(QStringLiteral("前回 0.86 → 今回 0.79")), qPrintable(line));
    QCOMPARE(water, QStringLiteral("20000 MJ/年|17600 MJ/年|-2400"));
    QVERIFY2(changes.contains(QStringLiteral("給湯熱源機")) && changes.contains(QStringLiteral("→")), qPrintable(changes));
    QVERIFY2(before.isEmpty(), qPrintable(before));
    QVERIFY(applied);
    QVERIFY2(after.contains(QStringLiteral("この結果は古い")) && after.contains(QStringLiteral("BEI 0.86")), qPrintable(after));
    QCOMPARE(m.history().undoCount(), steps + 1);
    QVERIFY(m.undo());
    QCOMPARE(doc::energyHouseSpec(m.document()).at("hw.type"), std::string("GasLatentHeatRecovery"));
  }

 private:
  // to look at (docs/lanes/energy6.md): SBR_ENERGY6_SHOTS=<folder>
  static void look(QDialog* d, const QString& name, int tab) {
    const QString folder = qEnvironmentVariable("SBR_ENERGY6_SHOTS");
    if (folder.isEmpty()) return;
    d->findChild<QTabWidget*>(QStringLiteral("energyHouseTabs"))->setCurrentIndex(tab);
    QTest::qWait(200);
    d->grab().save(folder + QStringLiteral("/energy6_") + name + QStringLiteral(".png"));
  }
  static json ok(doc::Modeler& m, const std::string& command, const json& args) {
    api::CommandApi api{m};
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    if (!r.value("ok", false)) qWarning("%s", r.dump().c_str());
    return r.value("result", json());
  }
  // A box on the performance route (6 地域, north given): walls and a floor with insulation, the floor's 工法 not yet.
  static std::string energyHouse(doc::Modeler& m) {
    if (!m.setLevels({{"", "GL", -500}, {"", "1FL", 0}, {"", "2FL", 3000}})) return {};
    const json walls = ok(m, "create_wall", {{"points", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}, {0, 0}}}, {"thickness", 200}, {"height", 3000}})["ids"];
    const std::string slab = ok(m, "create_slab", {{"outline", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}}}, {"top", 0}, {"thickness", 200}})["id"];
    ok(m, "set_insulation", {{"ids", walls}, {"material", "高性能グラスウール 16K"}, {"thickness_mm", 105}, {"conductivity", 0.038},
                             {"placement", "fill"}, {"source", "架空のカタログ"}});
    ok(m, "set_insulation", {{"ids", {slab}}, {"material", "押出法ポリスチレンフォーム 3種"}, {"thickness_mm", 65}, {"conductivity", 0.028},
                             {"placement", "fill"}, {"source", "架空のカタログ"}});
    const std::string outline = ok(m, "create_polygon", {{"points", {{-2000, -2000, 0}, {14000, -2000, 0}, {14000, 10000, 0}, {-2000, 10000, 0}}}})["id"];
    ok(m, "set_site_boundary", {{"outline", outline}, {"source", "架空の測量図"}});
    ok(m, "set_energy_route", {{"route", "performance"}, {"region", 6}, {"source", "架空の案内"}});
    ok(m, "set_site_north", {{"angle", 0}, {"source", "架空の測量図"}});
    // lane lawsafe1 E4: UA of a house with no roof is not evaluated
    const std::string roof = ok(m, "create_roof", {{"outline", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}}}, {"kind", "gable"}, {"height", 3000}, {"pitch", 4}, {"eave", 600}})["id"];
    ok(m, "set_insulation", {{"ids", {roof}}, {"material", "フェノールフォーム"}, {"thickness_mm", 90}, {"conductivity", 0.020},
                          {"placement", "fill"}, {"source", "架空のカタログ"}});
    return slab;
  }
};

QTEST_MAIN(EnvelopeInputsGui)
#include "test_envelope_inputs_gui.moc"
