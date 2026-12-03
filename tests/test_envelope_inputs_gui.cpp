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
#include "sbr/api/CommandApi.h"
#include "sbr/doc/EnvelopeInputs.h"
#include "sbr/doc/EnvelopePerformance.h"
#include <QLabel>
#include "sbr/doc/Modeler.h"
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
};

QTEST_MAIN(EnvelopeInputsGui)
#include "test_envelope_inputs_gui.moc"
