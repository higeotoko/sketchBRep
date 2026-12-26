// Lane permitspeed (docs/lanes/permitspeed.md): the permit workflow's screen answers a click without working the
// stages out again while the model is the same.
//  - Measurement (SBR_PERMITSPEED_FILES="a.sbr;b.sbr"): opens each copy, and times the stage switches, the rows picked,
//    the rows' buttons that select (光らせる) and the stage's mark given and taken away. Prints the ms per action.
//  - Always: the rows (item, state, details, button) a stage shows are the same as worked out afresh, before and after a
//    change of the model, and a mark follows the model (確認済み → 要再確認).
#include <QtTest/QtTest>
#include <QDockWidget>
#include <QElapsedTimer>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QStandardPaths>
#include <QTreeWidget>
#include <algorithm>
#include <map>
#include <nlohmann/json.hpp>
#include <set>
#include "MainWindow.h"
#include "PermitWorkflowPanel.h"
#include "sbr/OpeningSymbols.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Schedules.h"
using namespace sbr;
using json = nlohmann::json;

namespace {
void settle() {
  for (int i = 0; i < 3; ++i) QCoreApplication::processEvents();
}

struct Panel {
  QListWidget* phases = nullptr;
  QTreeWidget* checks = nullptr;
  QLabel* details = nullptr;
  QPushButton* edit = nullptr;
  QPushButton* confirm = nullptr;
  QLabel* confirmation = nullptr;
};

Panel openPanel(app::MainWindow& w) {
  w.findChild<QAction*>(QStringLiteral("permitWorkflowAction"))->trigger();
  auto* dock = w.findChild<QDockWidget*>(QStringLiteral("permitWorkflowDock"));
  Panel p;
  if (!dock) return p;
  p.phases = dock->findChild<QListWidget*>(QStringLiteral("permitWorkflowPhases"));
  p.checks = dock->findChild<QTreeWidget*>(QStringLiteral("permitWorkflowChecks"));
  p.details = dock->findChild<QLabel*>(QStringLiteral("permitWorkflowDetails"));
  p.edit = dock->findChild<QPushButton*>(QStringLiteral("permitWorkflowEdit"));
  p.confirm = dock->findChild<QPushButton*>(QStringLiteral("permitWorkflowConfirm"));
  p.confirmation = dock->findChild<QLabel*>(QStringLiteral("permitWorkflowConfirmation"));
  return p;
}

// Everything a stage shows: its rows (item, state, details, button), the list's marks and the mark's words.
QStringList shown(const Panel& p) {
  QStringList out;
  for (int i = 0; i < p.phases->count(); ++i) out << p.phases->item(i)->text();
  out << p.confirmation->text() << p.confirm->text();
  for (int i = 0; i < p.checks->topLevelItemCount(); ++i) {
    p.checks->setCurrentItem(p.checks->topLevelItem(i));
    out << p.checks->topLevelItem(i)->text(0) + QStringLiteral(" | ") + p.checks->topLevelItem(i)->text(1) +
               QStringLiteral(" | ") + p.details->text() + QStringLiteral(" | ") +
               (p.edit->isVisible() ? p.edit->text() : QString());
  }
  return out;
}
}  // namespace

class PermitSpeedGui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void measure() {
    const QString files = qEnvironmentVariable("SBR_PERMITSPEED_FILES");
    if (files.isEmpty()) QSKIP("SBR_PERMITSPEED_FILES not given (measurement only)");
    for (const QString& path : files.split(QLatin1Char(';'), Qt::SkipEmptyParts)) {
      app::MainWindow w;
      w.resize(1600, 1000);
      w.show();
      QVERIFY(QTest::qWaitForWindowExposed(&w));
      QVERIFY2(w.openFile(path), qPrintable(path));
      settle();
      const auto& document = w.modeler().document();
      qInfo().noquote() << "== " << QFileInfo(path).fileName();
      // SBR_PERMITSPEED_MARKS="1,2,3": those stages marked 確認済み first (as the owner's file has them; on the copy only).
      for (const QString& n : qEnvironmentVariable("SBR_PERMITSPEED_MARKS").split(QLatin1Char(','), Qt::SkipEmptyParts))
        QVERIFY(w.modeler().setPermitConfirmation(n.toInt(), true));
      settle();
      // The core's rows per stage, alone.
      for (int s = 1; s <= 12 && qEnvironmentVariable("SBR_PERMITSPEED_CORE") != QStringLiteral("0"); ++s) {
        QElapsedTimer t;
        t.start();
        const auto rows = doc::permitChecks(document, s);
        const auto checks = t.elapsed();
        t.restart();
        const auto mark = doc::permitConfirmation(document, s);
        qInfo().noquote() << QStringLiteral("core stage %1: permitChecks %2 ms (%3 rows), permitConfirmation %4 ms (%5)")
                                 .arg(s).arg(checks).arg(rows.size()).arg(t.elapsed()).arg(QString::fromStdString(mark.state));
      }
      QElapsedTimer t;
      // As before the lane: a copy of the document keeps nothing (KeptResults), so a panel on it works every stage out
      // as the panel did; a press made the 3D view's fittings again (draw::fittingSolids of the openings shown).
      if (qEnvironmentVariable("SBR_PERMITSPEED_UNCACHED") != QStringLiteral("0")) {
        std::set<std::string> shown;
        for (const doc::Object& o : document.objects())
          if (o.attributes.count("opening_fittings") && document.isVisible(o.id)) shown.insert(o.id);
        t.start();
        const auto solids = draw::fittingSolids(document, &shown);
        qInfo().noquote() << QStringLiteral("uncached press (fittings of %1 openings, %2 solids): %3 ms")
                                 .arg(shown.size()).arg(solids.size()).arg(t.elapsed());
        for (int s = 0; s < 12; ++s) {
          doc::Document copy = document;
          // The constructor reads stage 1 and the marks' stages (their ✓ / 要再確認), as every refresh did before.
          t.restart();
          app::PermitWorkflowPanel panel(copy, [](app::PermitWorkflowPanel::Action, const QString&) {});
          const auto marks = t.elapsed();
          auto* phases = panel.findChild<QListWidget*>(QStringLiteral("permitWorkflowPhases"));
          t.restart();
          if (s == 0) phases->setCurrentRow(1);  // stage 1 was read by the constructor: read it again
          phases->setCurrentRow(s);
          const auto ms = t.elapsed();
          qInfo().noquote() << QStringLiteral("uncached stage %1: %2 ms; with stage 1 and the marked stages as a refresh did: %3 ms")
                                   .arg(s + 1).arg(ms).arg(ms + marks);
        }
      }
      t.start();
      Panel p = openPanel(w);
      QVERIFY(p.phases && p.checks && p.edit && p.confirm);
      settle();
      qInfo().noquote() << QStringLiteral("open panel: %1 ms").arg(t.elapsed());
      std::map<QString, std::vector<qint64>> times;
      const QString only = qEnvironmentVariable("SBR_PERMITSPEED_STAGES");  // "4,6": those stages only
      for (int s = 0; s < 12; ++s) {
        if (!only.isEmpty() && !only.split(QLatin1Char(',')).contains(QString::number(s + 1))) continue;
        t.restart();
        p.phases->setCurrentRow(s);
        settle();
        const auto stage = t.elapsed();
        times["stage"].push_back(stage);
        qint64 rowMax = 0, rowSum = 0, pressMax = 0, pressSum = 0;
        int rows = 0, presses = 0;
        const int count = std::min(p.checks->topLevelItemCount(), 12);
        for (int i = 0; i < count; ++i) {
          t.restart();
          p.checks->setCurrentItem(p.checks->topLevelItem(i));
          settle();
          const auto row = t.elapsed();
          rowMax = std::max(rowMax, row);
          rowSum += row;
          ++rows;
          times["row"].push_back(row);
          // The buttons that select (光らせる) only: the others open dialogs.
          const QString button = p.edit->text();
          const bool selects = button.contains(QStringLiteral("選択")) || button == QStringLiteral("こんろ・フードを選ぶ") ||
                               button == QStringLiteral("地階の居室を選ぶ") || button.startsWith(QStringLiteral("位置を見る感知器を選ぶ"));
          if (p.edit->isVisible() && selects) {
            t.restart();
            QTest::mouseClick(p.edit, Qt::LeftButton);
            settle();
            const auto press = t.elapsed();
            pressMax = std::max(pressMax, press);
            pressSum += press;
            ++presses;
            times["press"].push_back(press);
            p.phases->setFocus();
          }
        }
        qInfo().noquote() << QStringLiteral("stage %1: switch %2 ms, %3 rows avg %4 max %5 ms, %6 select presses avg %7 max %8 ms")
                                 .arg(s + 1).arg(stage).arg(rows).arg(rows ? rowSum / rows : 0).arg(rowMax)
                                 .arg(presses).arg(presses ? pressSum / presses : 0).arg(pressMax);
      }
      // Each stage again, the model as it was.
      for (int s = 0; s < 12; ++s) {
        if (!only.isEmpty() && !only.split(QLatin1Char(',')).contains(QString::number(s + 1))) continue;
        t.restart();
        p.phases->setCurrentRow(s);
        settle();
        times["stage again"].push_back(t.elapsed());
        qInfo().noquote() << QStringLiteral("stage %1 again: %2 ms").arg(s + 1).arg(times["stage again"].back());
      }
      // The mark given (この工程を確認した) at stage SBR_PERMITSPEED_MARK_STAGE (3), the next stage opened, back, and the mark
      // taken away: each mark one undo step and a refresh.
      const int markStage = std::clamp(qEnvironmentVariableIntValue("SBR_PERMITSPEED_MARK_STAGE") > 0
                                           ? qEnvironmentVariableIntValue("SBR_PERMITSPEED_MARK_STAGE") : 3, 1, 11);
      p.phases->setCurrentRow(markStage - 1);
      settle();
      for (int k = 0; k < 2; ++k) {
        t.restart();
        QTest::mouseClick(p.confirm, Qt::LeftButton);
        settle();
        const auto mark = t.elapsed();
        times["mark"].push_back(mark);
        qInfo().noquote() << QStringLiteral("mark %1 at stage %2: %3 ms").arg(k == 0 ? "given" : "taken").arg(markStage).arg(mark);
        if (k == 0) {
          t.restart();
          p.phases->setCurrentRow(markStage);
          settle();
          qInfo().noquote() << QStringLiteral("then stage %1: %2 ms").arg(markStage + 1).arg(t.elapsed());
          p.phases->setCurrentRow(markStage - 1);
          settle();
        }
      }
      for (const auto& [what, list] : times) {
        qint64 sum = 0, top = 0;
        for (auto v : list) sum += v, top = std::max(top, v);
        qInfo().noquote() << QStringLiteral("summary %1: n %2 avg %3 max %4 ms").arg(what).arg(list.size())
                                 .arg(list.empty() ? 0 : sum / static_cast<qint64>(list.size())).arg(top);
      }
    }
  }

  // The rows a stage shows are the same as worked out afresh (a second panel made after the change), before and after
  // the model changes; a stage's mark follows the model.
  void rowsSameAsAfresh() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    QVERIFY(m.setLevels({{"", "GL", 0}, {"", "1FL", 500}, {"", "2FL", 3300}}));
    api::CommandApi api{m};
    const auto ok = [&api](const std::string& command, const json& args) {
      const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
      if (!r.value("ok", false)) qWarning("%s", r.dump().c_str());
      return r.value("result", json());
    };
    ok("create_wall", {{"points", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}, {0, 0}}}, {"thickness", 150}, {"height", 2800}, {"base", 500}});
    ok("create_room", {{"at", {4000, 3000}}, {"base", 500}, {"name", "居間"}});
    Panel p = openPanel(w);
    QVERIFY(p.phases && p.checks && p.edit && p.confirm && p.confirmation);
    settle();
    // Each stage, twice (the second time from what was kept), and the same as the core's rows.
    std::vector<QStringList> first;
    for (int s = 0; s < 12; ++s) {
      p.phases->setCurrentRow(s);
      settle();
      first.push_back(shown(p));
    }
    for (int s = 0; s < 12; ++s) {
      p.phases->setCurrentRow(s);
      settle();
      QCOMPARE(shown(p), first[static_cast<std::size_t>(s)]);
    }
    // The mark at stage 3: 確認済み, then the model changes (a room added) → 要再確認, rows the same as afresh.
    p.phases->setCurrentRow(2);
    settle();
    QTest::mouseClick(p.confirm, Qt::LeftButton);
    settle();
    QVERIFY2(p.confirmation->text().contains(QStringLiteral("確認済み")), qPrintable(p.confirmation->text()));
    QVERIFY(p.phases->item(2)->text().contains(QStringLiteral("✓")));
    const QStringList marked = shown(p);
    ok("create_wall", {{"points", {{0, 0}, {4000, 0}, {4000, 3000}, {0, 3000}, {0, 0}}}, {"thickness", 120}, {"height", 2700}, {"base", 3300}});
    ok("create_room", {{"at", {2000, 1500}}, {"base", 3300}, {"name", "寝室"}});
    settle();
    QVERIFY2(p.confirmation->text().contains(QStringLiteral("要再確認")), qPrintable(p.confirmation->text()));
    std::vector<QStringList> after;
    for (int s = 0; s < 12; ++s) {
      p.phases->setCurrentRow(s);
      settle();
      after.push_back(shown(p));
    }
    QVERIFY(after[2] != first[2]);
    // A second window's panel on the same model, made afresh, shows the same.
    w.findChild<QDockWidget*>(QStringLiteral("permitWorkflowDock"))->close();
    delete w.findChild<QDockWidget*>(QStringLiteral("permitWorkflowDock"));
    Panel fresh = openPanel(w);
    QVERIFY(fresh.phases);
    settle();
    for (int s = 0; s < 12; ++s) {
      fresh.phases->setCurrentRow(s);
      settle();
      QCOMPARE(shown(fresh), after[static_cast<std::size_t>(s)]);
    }
    // Undo takes the change back: the mark is 確認済み again.
    fresh.phases->setCurrentRow(2);
    settle();
    while (w.modeler().history().canUndo() &&
           !fresh.confirmation->text().contains(QStringLiteral("確認済み"))) {
      w.modeler().undo();
      settle();
    }
    QVERIFY2(fresh.confirmation->text().contains(QStringLiteral("確認済み")), qPrintable(fresh.confirmation->text()));
    QCOMPARE(shown(fresh), marked);
  }
};

QTEST_MAIN(PermitSpeedGui)
#include "test_permitspeed_gui.moc"
