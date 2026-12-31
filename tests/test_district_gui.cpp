// Lane district: stage 1's 地区計画の区域 row says to check it and its button opens 地区計画・建築協定 at the area; the
// person answers there (区域内, the source, a value) and 「適用」 keeps it in one undo step, the rows following; the
// menu opens the same window.
#include <QtTest/QtTest>
#include <algorithm>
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
#include "GuiWindow.h"
#include "DrawingExport.h"
#include "MainWindow.h"
#include "PermitForms.h"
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
    sbr::test::whenWindow(150, [&] {
      auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
      if (!dialog) return;
      auto* status = dialog->findChild<QComboBox*>(QStringLiteral("districtStatus"));
      auto* title = dialog->findChild<QLineEdit*>(QStringLiteral("districtSourceTitle"));
      auto* name = dialog->findChild<QLineEdit*>(QStringLiteral("districtName"));
      auto* siteMode = dialog->findChild<QComboBox*>(QStringLiteral("districtSiteMode"));
      auto* siteM2 = dialog->findChild<QDoubleSpinBox*>(QStringLiteral("districtSiteM2"));
      auto* apply = dialog->findChild<QPushButton*>(QStringLiteral("districtApply"));
      if (!status || !title || !name || !siteMode || !siteM2 || !apply) return dialog->reject();
      focused = QTest::qWaitFor([&] { return status->hasFocus(); }, 5000);  // waited for, not timed (guisplit1)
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
    sbr::test::whenWindow(150, [&] {
      auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
      if (!dialog) return;
      titleText = dialog->windowTitle();
      dialog->reject();
    });
    w.findChild<QAction*>(QStringLiteral("districtPlanAction"))->trigger();
    QCOMPARE(titleText, QStringLiteral("地区計画・建築協定"));
  }
  // Lane district2 (docs/406 その 14 の 3、直感操作が第一): from where the site plan is looked at (配置図をプレビュー / 図面を書き
  // 出す), 「地区計画・建築協定...」 opens the screen; what is answered there shows on the sheet at once (the wall position's
  // line and words). And the 建築協定等手続状況届出書's second face gets the two rows.
  void theDrawingDialogOpensItAndTheSheetFollows() {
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
    const std::string site = ok("create_polygon", {{"points", {{-1860, -2500, 0}, {9140, -2500, 0}, {9140, 12350, 0}, {-1860, 12350, 0}}}})["id"];
    ok("set_site_boundary", {{"outline", site}, {"source", "架空の測量図"}});
    ok("set_site_road", {{"start", {9140, 12350, 0}}, {"end", {-1860, 12350, 0}}, {"width_m", 4.0}, {"kind", "法42条2項道路"}, {"source", "架空"}});
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 600}}}}});
    ok("create_wall", {{"points", {{0, 0}, {0, 7280}, {7280, 7280}, {7280, 0}, {0, 0}}}, {"type", "exterior_siding"}, {"height", 2700}, {"base", 600}});
    app::DrawingDialog dialog(m.document(), &w, true);  // as 配置図をプレビュー opens it
    w.connectDrawingSettings(dialog);
    dialog.show();
    QVERIFY(QTest::qWaitForWindowExposed(&dialog));
    auto* button = dialog.findChild<QPushButton*>(QStringLiteral("drawingDistrictPlanButton"));
    QVERIFY(button);
    dialog.refreshNow();
    const auto has = [&](const char* part) {
      const auto& sheet = dialog.sheet();
      return sheet && std::any_of(sheet->items.begin(), sheet->items.end(), [&](const draw::Item& i) {
               return i.kind == draw::Item::Kind::Text && i.text.find(part) != std::string::npos;
             });
    };
    QVERIFY(!has("壁面の位置の限度の線"));
    bool opened = false, cityLaw = false;
    sbr::test::whenWindow(150, [&] {
      auto* d = qobject_cast<QDialog*>(QApplication::activeModalWidget());
      if (!d || d->objectName() != QStringLiteral("districtPlanDialog")) return;
      opened = true;
      auto* status = d->findChild<QComboBox*>(QStringLiteral("districtStatus"));
      auto* title = d->findChild<QLineEdit*>(QStringLiteral("districtSourceTitle"));
      auto* name = d->findChild<QLineEdit*>(QStringLiteral("districtName"));
      auto* wallMode = d->findChild<QComboBox*>(QStringLiteral("districtWallMode"));
      auto* road = d->findChild<QDoubleSpinBox*>(QStringLiteral("districtWallRoad"));
      auto* neighbor = d->findChild<QDoubleSpinBox*>(QStringLiteral("districtWallNeighbor"));
      auto* notification = d->findChild<QComboBox*>(QStringLiteral("districtNotification"));
      auto* aStatus = d->findChild<QComboBox*>(QStringLiteral("agreementStatus"));
      auto* aSource = d->findChild<QLineEdit*>(QStringLiteral("agreementSource"));
      auto* apply = d->findChild<QPushButton*>(QStringLiteral("districtApply"));
      if (!status || !title || !name || !wallMode || !road || !neighbor || !notification || !aStatus || !aSource || !apply) return d->reject();
      // docs/lanes/lawaudit2.md: 「法」 alone is 建築基準法; the notice is by 都市計画法 第58条の2.
      const auto labels = d->findChildren<QLabel*>();
      cityLaw = std::any_of(labels.begin(), labels.end(), [](const QLabel* l) { return l->text() == QStringLiteral("行為の届出（都市計画法58条の2）"); });
      status->setCurrentIndex(status->findData(QStringLiteral("inside")));
      name->setText(QStringLiteral("栄長尾台地区地区計画"));
      title->setText(QStringLiteral("テストのために借りた値（実在の区域ではない）"));
      wallMode->setCurrentIndex(wallMode->findData(QStringLiteral("set")));
      road->setValue(1.0);
      neighbor->setValue(0.6);
      notification->setCurrentIndex(notification->findData(QStringLiteral("planned")));
      aStatus->setCurrentIndex(aStatus->findData(QStringLiteral("outside")));
      aSource->setText(QStringLiteral("テスト"));
      apply->click();
      d->reject();
    });
    const auto steps = m.history().undoCount();
    button->click();
    QVERIFY(opened);
    QVERIFY(cityLaw);
    QCOMPARE(m.history().undoCount(), steps + 1);
    dialog.refreshNow();
    QVERIFY(has("長い破線（地区計画）：壁面の位置の限度の線"));  // seen on this sheet at once
    dialog.close();
    // 建築協定等手続状況届出書 第二面: 協定 不要, 地区計画 届出予定と地区名.
    QStringList unfilled;
    const QByteArray docx = app::buildAgreementForm(m.document(), &unfilled);
    QVERIFY(!docx.isEmpty());
    // the package is stored (not deflated): the document's words can be found in it
    const QString text = QString::fromUtf8(docx);
    QVERIFY2(text.contains(QStringLiteral("☑不要")), "agreement not required");
    QVERIFY2(text.contains(QStringLiteral("☑　　年　月 届出予定")), "planned");
    QVERIFY2(text.contains(QStringLiteral("[地区名：　栄長尾台地区地区計画")), "district name");
    QVERIFY(!text.contains(QStringLiteral("@@SBR_")));
  }
};
QTEST_MAIN(DistrictGui)
#include "test_district_gui.moc"
