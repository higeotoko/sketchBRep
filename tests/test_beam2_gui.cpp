// Lane beam2 (docs/lanes/structurecalc.md): 申請 › 柱と梁の検定, the beams' two pages: the inputs typed there give the table its ratios, come
// back as they were typed, and are one undo step.
#include <QtTest/QtTest>
#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QDialog>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QStandardPaths>
#include <QTabWidget>
#include <QTableWidget>
#include <cmath>
#include <functional>
#include <gp.hxx>
#include <gp_Dir.hxx>
#include <gp_Pnt.hxx>
#include <nlohmann/json.hpp>
#include "MainWindow.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/BeamDetailCheck.h"
#include "sbr/doc/Modeler.h"
using namespace sbr;
using json = nlohmann::json;

class Beam2Gui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }
  void theWindowTakesTheCutsAndTheJointsAndShowsTheRatios() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    const auto member = [&](const char* role, gp_Pnt a, gp_Pnt b, double depth) {
      doc::Modeler::MemberSpec s;
      s.start = a, s.end = b, s.section.width = 120, s.section.depth = depth, s.role = role, s.materialClass = "timber";
      if (std::abs(a.Z() - b.Z()) < 1e-6) s.up = gp::DZ(), s.anchor.up = 1;
      return static_cast<bool>(m.createMember(s));
    };
    QVERIFY(m.setLevels({{"", "GL", 0}, {"", "1FL", 540}, {"", "2FL", 3000}}));
    for (double x : {0.0, 4000.0})
      for (double y : {0.0, 4000.0}) QVERIFY(member("column", {x, y, 540}, {x, y, 2700}, 120));
    for (double y : {0.0, 4000.0}) QVERIFY(member("rim_beam", {0, y, 3000}, {4000, y, 3000}, 390));
    for (double x : {0.0, 2000.0, 4000.0}) QVERIFY(member("floor_beam", {x, 60, 3000}, {x, 3940, 3000}, 240));
    api::CommandApi api(m);
    for (const auto& [command, args] : std::vector<std::pair<std::string, json>>{
             {"set_beam_timber", {{"roles", {{"default", {{"row", "ungraded/sugi"}, {"e", 7000}, {"e_source", "試験の例"}}}}}}},
             {"set_member_check", {{"snow", {{"region", "general"}, {"depth_cm", 30}, {"source", "細則の例"}}}}}}) {
      const auto r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
      QVERIFY2(r.value("ok", false), r.dump().c_str());
    }
    const auto input = [&] { return json::parse(doc::beamDetailChecks(m.document())).at("input"); };
    const json before = input();
    bool done = false;
    auto* timer = new QTimer(&w);
    connect(timer, &QTimer::timeout, this, [&] {
      auto* d = qobject_cast<QDialog*>(QApplication::activeModalWidget());
      if (!d || d->objectName() != QLatin1String("memberCheckDialog")) return;
      timer->stop();
      const auto close = qScopeGuard([d] { d->reject(); });
      const auto table = [&](const char* name) { return d->findChild<QTableWidget*>(QLatin1String(name)); };
      const auto field = [&](const char* name) { return d->findChild<QLineEdit*>(QStringLiteral("beamDetail_") + QLatin1String(name)); };
      const auto press = [&](const char* name) { d->findChild<QPushButton*>(QLatin1String(name))->click(); };
      const auto choose = [&](QTableWidget* t, int r, int c, const char* key) {
        auto* box = qobject_cast<QComboBox*>(t->cellWidget(r, c));
        QVERIFY(box->findData(QString::fromLatin1(key)) >= 0);
        box->setCurrentIndex(box->findData(QString::fromLatin1(key)));
      };
      auto* tabs = d->findChild<QTabWidget*>(QStringLiteral("memberCheckTabs"));
      auto *beams = table("beamDetailTable"), *jointsTable = table("beamJointTable"), *limits = table("beamLimitTable"), *places = table("beamPlaceTable");
      auto* message = d->findChild<QLabel*>(QStringLiteral("memberCheckMessage"));
      QCOMPARE(tabs->count(), 6);  // two of them lane windbeam1's
      const auto column = [&](const QString& name) {
        for (int c = 0; c < beams->columnCount(); ++c)
          if (beams->horizontalHeaderItem(c)->text() == name) return c;
        return -1;
      };
      const int left = column(QStringLiteral("断面係数の残り")), result = column(QStringLiteral("結果"));
      const auto rowOf = [&](const QString& cell) {  // the girder with the beam butting into its side
        for (int r = 0; r < beams->rowCount(); ++r)
          if (beams->item(r, left)->text() == cell) return r;
        return -1;
      };
      QCOMPARE(beams->rowCount(), 5);
      const int girder = rowOf(QStringLiteral("未入力"));
      QVERIFY(girder >= 0);
      QCOMPARE(beams->item(girder, result)->text(), QStringLiteral("未評価"));
      // base505: the published shares by one press, changed nothing until they are applied; then all is worked out but the bolts
      press("beamDetailPublished");
      QCOMPARE(field("beam_side_loss")->text(), QStringLiteral("0.1"));
      QCOMPARE(jointsTable->rowCount(), 2);  // 120 x 390 and 120 x 240
      QCOMPARE(input(), before);
      field("beam_side_loss")->setText(QStringLiteral("0.15"));
      press("beamDetailPublished");  // what is there stays
      QCOMPARE(field("beam_side_loss")->text(), QStringLiteral("0.15"));
      QCOMPARE(jointsTable->rowCount(), 2);
      for (const char* name : {"beam_side_loss", "beam_side_area_loss", "beam_side_source", "post_top_loss", "post_top_area_loss", "post_top_source", "sag_other", "sag_shallow", "sag_deep", "sag_depth_mm", "sag_source"}) field(name)->clear();
      jointsTable->setRowCount(0);
      // a word where a number goes is refused, nothing is changed
      field("beam_side_across_mm")->setText(QStringLiteral("にじゅう"));
      press("beamDetailApply");
      QVERIFY2(message->text().contains(QStringLiteral("数で入れます")), qPrintable(message->text()));
      QCOMPARE(input(), before);
      field("beam_side_across_mm")->setText(QStringLiteral("２４"));  // full-width digits are taken
      field("beam_side_down_mm")->setText(QStringLiteral("180"));
      field("bolt_diameter_mm")->setText(QStringLiteral("0"));  // lane windbeam1: none, said so
      int r = 0;
      for (const char* kind : {"beam", "through_column", "corner"}) {
        press("beamJointAdd");
        choose(jointsTable, r, 0, kind);
        jointsTable->item(r, 4)->setText(QStringLiteral("100"));
        jointsTable->item(r, 5)->setText(QStringLiteral("200"));
        jointsTable->item(r, 7)->setText(QStringLiteral("仮の寸法"));
        ++r;
      }
      press("beamLimitAdd");
      limits->item(0, 2)->setText(QStringLiteral("400"));
      press("beamDetailApply");
      QVERIFY2(message->text().contains(QStringLiteral("出典")), qPrintable(message->text()));  // the limit's source
      QCOMPARE(input(), before);
      field("limit_source")->setText(QStringLiteral("仮の限度"));
      press("beamDetailApply");
      QVERIFY2(message->text().contains(QStringLiteral("検定し直しました")), qPrintable(message->text()));
      // 24 x 180 off a 120 x 390
      const auto net = doc::netSection(120, 390, {{0, 24, 0, 180}});
      const int cut = rowOf(QString::number(net.modulus / (120.0 * 390 * 390 / 6), 'f', 2));
      QVERIFY(cut >= 0);
      QVERIFY2(beams->item(cut, result)->text() != QStringLiteral("未評価"), qPrintable(beams->item(cut, beams->columnCount() - 1)->text()));
      beams->setCurrentCell(cut, 0);
      const QString words = d->findChild<QPlainTextEdit*>(QStringLiteral("beamDetailDetail"))->toPlainText();
      for (const char* word : {"欠き取り", "仕口が受ける力", "たわみ"}) QVERIFY2(words.contains(QString::fromUtf8(word)), qPrintable(words));
      QCOMPARE(jointsTable->rowCount(), 3);  // read back
      QCOMPARE(limits->rowCount(), 1);
      // an unchanged second press keeps what is there
      const json typed = input();
      press("beamDetailApply");
      QCOMPARE(input(), typed);
      // a place of its own, then taken away again
      beams->setCurrentCell(rowOf(QString::number(net.modulus / (120.0 * 390 * 390 / 6), 'f', 2)), 0);
      press("beamPlaceAdd");
      QCOMPARE(places->rowCount(), 1);
      choose(places, 0, 1, "loss");
      places->item(0, 2)->setText(QStringLiteral("2000"));
      places->item(0, 4)->setText(QStringLiteral("0.25"));
      places->item(0, 6)->setText(QStringLiteral("仮の割合"));
      press("beamDetailApply");
      QVERIFY2(message->text().contains(QStringLiteral("検定し直しました")), qPrintable(message->text()));
      QVERIFY(rowOf(QStringLiteral("0.75")) >= 0);
      if (const QByteArray shot = qgetenv("SBR_BEAM2_SHOT"); !shot.isEmpty()) {
        beams->setCurrentCell(rowOf(QStringLiteral("0.75")), 0);
        for (int i : {4, 5}) {
          tabs->setCurrentIndex(i);
          QApplication::processEvents();
          d->grab().save(QString::fromLocal8Bit(shot) + QString::number(i) + QStringLiteral(".png"));
        }
      }
      done = true;
    });
    timer->start(50);
    auto* action = w.findChild<QAction*>(QStringLiteral("memberCheckAction"));
    QVERIFY(action);
    action->trigger();
    QVERIFY(done);
    m.undo();  // the place
    QVERIFY(!input().contains("places") || input().at("places").empty());
    m.undo();  // the unchanged press may or may not be a step; the cuts and the joints are one
    if (input() != before) m.undo();
    QCOMPARE(input(), before);
  }
};

QTEST_MAIN(Beam2Gui)
#include "test_beam2_gui.moc"
