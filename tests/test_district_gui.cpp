// Lane district: stage 1's 地区計画の区域 row says to check it and its button opens 地区計画・建築協定 at the area; the
// person answers there (区域内, the source, a value) and 「適用」 keeps it in one undo step, the rows following; the
// menu opens the same window.
#include <QtTest/QtTest>
#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDockWidget>
#include <QDoubleSpinBox>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QStandardPaths>
#include <QTreeWidget>
#include <nlohmann/json.hpp>
#include "MainWindow.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/DistrictPlan.h"
using namespace sbr;
using json = nlohmann::json;
class DistrictGui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }
  void theAreaRowOpensTheScreenAndTheAnswerIsKept() {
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
    // 11.000 × 14.850 = 163.35 ㎡
    const std::string site = ok("create_polygon", {{"points", {{0, 0, 0}, {11000, 0, 0}, {11000, 14850, 0}, {0, 14850, 0}}}})["id"];
    ok("set_site_boundary", {{"outline", site}, {"source", "架空の測量図"}});

    w.findChild<QAction*>(QStringLiteral("permitWorkflowAction"))->trigger();
    auto* dock = w.findChild<QDockWidget*>(QStringLiteral("permitWorkflowDock"));
    QVERIFY(dock);
    auto* phases = dock->findChild<QListWidget*>(QStringLiteral("permitWorkflowPhases"));
    auto* checks = dock->findChild<QTreeWidget*>(QStringLiteral("permitWorkflowChecks"));
    auto* edit = dock->findChild<QPushButton*>(QStringLiteral("permitWorkflowEdit"));
    QVERIFY(phases && checks && edit);
    phases->setCurrentRow(0);
    const auto rowOf = [&](const char* name) -> QTreeWidgetItem* {
      for (int i = 0; i < checks->topLevelItemCount(); ++i)
        if (checks->topLevelItem(i)->text(0) == QString::fromUtf8(name)) return checks->topLevelItem(i);
      return nullptr;
    };
    auto* area = rowOf(doc::kDistrictAreaItem);
    QVERIFY(area);
    QCOMPARE(area->text(1), QStringLiteral("未入力"));
    checks->setCurrentItem(area);
    QCOMPARE(edit->text(), QStringLiteral("地区計画を入れる"));

    // The button opens the screen at the area: 区域内, the source, 敷地面積の最低限度 165 ㎡ → 規定外 below at once.
    bool focused = false;
    QString result;
    QTimer::singleShot(150, [&] {
      auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
      if (!dialog) return;
      auto* status = dialog->findChild<QComboBox*>(QStringLiteral("districtStatus"));
      auto* title = dialog->findChild<QLineEdit*>(QStringLiteral("districtSourceTitle"));
      auto* name = dialog->findChild<QLineEdit*>(QStringLiteral("districtName"));
      auto* siteMode = dialog->findChild<QComboBox*>(QStringLiteral("districtSiteMode"));
      auto* siteM2 = dialog->findChild<QDoubleSpinBox*>(QStringLiteral("districtSiteM2"));
      auto* apply = dialog->findChild<QPushButton*>(QStringLiteral("districtApply"));
      if (!status || !title || !name || !siteMode || !siteM2 || !apply) return dialog->reject();
      focused = status->hasFocus();
      status->setCurrentIndex(status->findData(QStringLiteral("inside")));
      name->setText(QStringLiteral("日向山地区地区計画"));
      title->setText(QStringLiteral("テストのために借りた値（実在の区域ではない）"));
      siteMode->setCurrentIndex(siteMode->findData(QStringLiteral("set")));
      siteM2->setValue(165);
      apply->click();
      QApplication::processEvents();
      if (auto* label = dialog->findChild<QLabel*>(QStringLiteral("districtResult"))) result = label->text();
      dialog->reject();
    });
    edit->click();
    QVERIFY(focused);
    QVERIFY2(result.contains(QStringLiteral("【規定外】地区計画：敷地面積の最低限度")), qPrintable(result));
    QCOMPARE(QString::fromStdString(doc::districtStatus(m.document())), QStringLiteral("inside"));
    QTRY_VERIFY(rowOf(doc::kDistrictSiteAreaItem) != nullptr);
    QCOMPARE(rowOf(doc::kDistrictSiteAreaItem)->text(1), QStringLiteral("規定外"));
    // One undo step back to 確かめていない.
    QVERIFY(m.undo());
    QCOMPARE(QString::fromStdString(doc::districtStatus(m.document())), QStringLiteral("unchecked"));

    // The menu opens the same window.
    QString titleText;
    QTimer::singleShot(150, [&] {
      auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
      if (!dialog) return;
      titleText = dialog->windowTitle();
      dialog->reject();
    });
    w.findChild<QAction*>(QStringLiteral("districtPlanAction"))->trigger();
    QCOMPARE(titleText, QStringLiteral("地区計画・建築協定"));
  }
};
QTEST_MAIN(DistrictGui)
#include "test_district_gui.moc"
