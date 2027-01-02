// Lane region2, 2 本目 (docs/lanes/region2.md): 敷地の条例の条件 › 地域の値の候補, which no one had opened since lane region1 made
// it: the municipality found, each value with its source, the area picked in its box, the button that confirms, one Ctrl+Z.
#include <QtTest/QtTest>
#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QDialog>
#include <QGroupBox>
#include <QLabel>
#include <QPushButton>
#include <QScrollArea>
#include <QStandardPaths>
#include <nlohmann/json.hpp>
#include "GuiWindow.h"
#include "MainWindow.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/RegionOrdinances.h"
using namespace sbr;
using json = nlohmann::json;
class Region2bGui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }
  void theCandidatesAreShownPickedAndConfirmed() {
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
    QVERIFY(m.setProjectOutline({{"address", "佐賀県唐津市架空町1番"}}));

    QString head, zText, snowBefore, snowPicked, snowDone, snowSeen;
    bool shown = false, inView = false, comboSeen = false, acceptOn = false, acceptOff = false, fits = false;
    sbr::test::whenWindow(400, [&] {
      auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
      if (!dialog) return;
      auto* group = dialog->findChild<QGroupBox*>(QStringLiteral("siteRegionValuesGroup"));
      auto* z = dialog->findChild<QLabel*>(QStringLiteral("siteRegionValue_seismic_z"));
      auto* snow = dialog->findChild<QLabel*>(QStringLiteral("siteRegionValue_snow"));
      auto* area = dialog->findChild<QComboBox*>(QStringLiteral("siteRegionValueFormer_snow"));
      auto* accept = dialog->findChild<QPushButton*>(QStringLiteral("siteRegionValuesAccept"));
      auto* where = dialog->findChild<QLabel*>(QStringLiteral("siteRegionValuesMunicipality"));
      if (group && z && snow && area && accept && where) {
        shown = group->isVisible();
        inView = !accept->visibleRegion().isEmpty();  // opened at the part asked for
        head = where->text();
        zText = z->text();
        snowBefore = snow->text();
        comboSeen = area->isVisible() && area->count() == 4;  // 選ぶ + the three areas
        acceptOn = accept->isEnabled();
        QTest::qWait(50);
        dialog->grab().save(QStringLiteral("region2b_before.png"));
        area->setCurrentIndex(area->findData(QStringLiteral("旧七山村")));
        QTest::qWait(100);
        snowPicked = snow->text();
        QTest::mouseClick(accept, Qt::LeftButton);
        QTest::qWait(100);
        snowDone = snow->text();
        acceptOff = !accept->isEnabled();
        // every label has the room its words need (nothing cut off)
        fits = true;
        for (auto* l : group->findChildren<QLabel*>())
          if (l->isVisible() && l->wordWrap() && l->height() + 1 < l->heightForWidth(l->width())) fits = false;
        dialog->grab().save(QStringLiteral("region2b_after.png"));
      }
      dialog->reject();
    });
    w.showSiteOrdinanceDialog(QStringLiteral("values"));
    QVERIFY(shown);
    QVERIFY(inView);
    QVERIFY2(head.contains(QStringLiteral("佐賀県唐津市")) && head.contains(QStringLiteral("41202")), qPrintable(head));
    QVERIFY2(zText.contains(QStringLiteral("【候補】")) && zText.contains(QStringLiteral("0.8")) && zText.contains(QStringLiteral("出典：")), qPrintable(zText));
    QVERIFY2(snowBefore.contains(QStringLiteral("【区域が要る】")), qPrintable(snowBefore));
    QVERIFY(comboSeen);
    QVERIFY(acceptOn);
    QVERIFY2(snowPicked.contains(QStringLiteral("【候補】")) && snowPicked.contains(QStringLiteral("30 cm")), qPrintable(snowPicked));
    QVERIFY2(snowDone.contains(QStringLiteral("【確定】")), qPrintable(snowDone));
    QVERIFY(acceptOff);
    QVERIFY(fits);
    QCOMPARE(doc::siteSnow(m.document()).depthM, 0.30);
    ok("undo", json::object());
    QCOMPARE(doc::siteSnow(m.document()).depthM, 0.0);
  }
};
QTEST_MAIN(Region2bGui)
#include "test_region2b_gui.moc"
