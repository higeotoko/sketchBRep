// docs/lanes/kanto2.md: in 相模原市 stage 1 asks which former town the site is in (V0 and 垂直積雪量 differ), in words with
// each part's values; its button opens 敷地の条例の条件 at 「市の中の区域」, and the choice is kept at once (the row follows).
// In 千葉市 (one value) the row and the window's part are not shown.
#include <QtTest/QtTest>
#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QDialog>
#include <QDockWidget>
#include <QGroupBox>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QStandardPaths>
#include <QTreeWidget>
#include <nlohmann/json.hpp>
#include "MainWindow.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/RegionOrdinances.h"
using namespace sbr;
using json = nlohmann::json;
class Kanto2Gui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }
  void thePartOfTheCityIsAskedAndChosen() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    api::CommandApi api{m};
    const auto ok = [&api](const std::string& command, const json& args) {
      const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
      if (!r.value("ok", false)) qWarning("%s", r.dump().c_str());
      return r.value("result", json());
    };
    const std::string site = ok("create_polygon", {{"points", {{0, 0, 0}, {20000, 0, 0}, {20000, 30000, 0}, {0, 30000, 0}}}})["id"];
    ok("set_site_boundary", {{"outline", site}, {"source", "架空の測量図"}});
    QVERIFY(m.setProjectOutline({{"address", "相模原市緑区架空1-2-3"}}));

    w.findChild<QAction*>(QStringLiteral("permitWorkflowAction"))->trigger();
    auto* dock = w.findChild<QDockWidget*>(QStringLiteral("permitWorkflowDock"));
    QVERIFY(dock);
    auto* phases = dock->findChild<QListWidget*>(QStringLiteral("permitWorkflowPhases"));
    auto* checks = dock->findChild<QTreeWidget*>(QStringLiteral("permitWorkflowChecks"));
    auto* edit = dock->findChild<QPushButton*>(QStringLiteral("permitWorkflowEdit"));
    QVERIFY(phases && checks && edit);
    phases->setCurrentRow(0);
    const auto rowOf = [&](const QString& name) -> QTreeWidgetItem* {
      for (int i = 0; i < checks->topLevelItemCount(); ++i)
        if (checks->topLevelItem(i)->text(0) == name) return checks->topLevelItem(i);
      return nullptr;
    };
    const QString item = QString::fromUtf8(doc::kSubAreaItem);
    auto* part = rowOf(item);
    QVERIFY(part);
    QCOMPARE(part->text(1), QStringLiteral("未入力"));
    checks->setCurrentItem(part);
    QCOMPARE(edit->text(), QStringLiteral("敷地の条件を入れる"));
    QString shown;
    for (auto* label : dock->findChildren<QLabel*>()) shown += label->text() + QStringLiteral("\n");
    QVERIFY2(shown.contains(QStringLiteral("旧津久井町・相模湖町・藤野町の区域：基準風速 V0 32 m/s・垂直積雪量 40 cm")), qPrintable(shown));

    // The button: the window at 「市の中の区域」 (focused), three parts; choosing one keeps it at once.
    bool focused = false;
    int choices = 0;
    QString result;
    QTimer::singleShot(150, [&] {
      auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
      if (!dialog) return;
      auto* box = dialog->findChild<QComboBox*>(QStringLiteral("siteOrdinanceArea"));
      if (!box) return dialog->reject();
      // The window manager makes the window active a little later: wait for it (150 ms alone was a race).
      focused = QTest::qWaitFor([box] { return box->hasFocus(); }, 3000);
      choices = box->count();
      box->setCurrentIndex(box->findData(QStringLiteral("tsukui_sagamiko_fujino")));
      QApplication::processEvents();
      if (auto* label = dialog->findChild<QLabel*>(QStringLiteral("siteOrdinanceAreaResult"))) result = label->text();
      dialog->reject();
    });
    edit->click();
    QVERIFY(focused);
    QCOMPARE(choices, 4);  // 未入力 and the three parts
    QVERIFY2(result.contains(QStringLiteral("入力済み")), qPrintable(result));
    QCOMPARE(QString::fromStdString(doc::siteOrdinanceInputs(m.document()).area), QStringLiteral("tsukui_sagamiko_fujino"));
    QTRY_COMPARE(rowOf(item)->text(1), QStringLiteral("入力済み"));

    // 千葉市: one V0 for the whole city: no row, and the window hides the part.
    QVERIFY(m.setProjectOutline({{"address", "千葉市中央区架空1-2-3"}}));
    phases->setCurrentRow(1);
    phases->setCurrentRow(0);
    QTRY_VERIFY(!rowOf(item));
    bool hidden = false;
    QTimer::singleShot(150, [&] {
      auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
      if (!dialog) return;
      if (auto* group = dialog->findChild<QGroupBox*>(QStringLiteral("siteOrdinanceAreaGroup"))) hidden = !group->isVisible();
      dialog->reject();
    });
    w.findChild<QAction*>(QStringLiteral("siteOrdinanceAction"))->trigger();
    QVERIFY(hidden);
  }
};
QTEST_MAIN(Kanto2Gui)
#include "test_kanto2_gui.moc"
