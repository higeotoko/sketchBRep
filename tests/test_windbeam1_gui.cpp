// Lane windbeam1 (docs/lanes/structurecalc.md): 申請 › 柱と梁の検定, the page of the 耐風梁・外周の柱・梁の軸力 and its inputs; the fields added to
// the beams' own page (根太・垂木・渡りあご・bolts, 並列材).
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
#include "sbr/doc/Modeler.h"
#include "sbr/doc/StructuralChain.h"
using namespace sbr;
using json = nlohmann::json;

class WindBeam1Gui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }
  void thePageShowsTheBeamsAndTakesWhatIsMissing() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    const auto member = [&](const char* role, gp_Pnt a, gp_Pnt b, double width, double depth) {
      doc::Modeler::MemberSpec s;
      s.start = a, s.end = b, s.section.width = width, s.section.depth = depth, s.role = role, s.materialClass = "timber";
      if (std::abs(a.Z() - b.Z()) < 1e-6) s.up = gp::DZ(), s.anchor.up = 1;
      return static_cast<bool>(m.createMember(s));
    };
    // 3640 x 3640, the floor up to x 1820: a 吹抜け beside the east beam
    QVERIFY(m.setLevels({{"", "1FL", 600}, {"", "2FL", 3324}}));
    for (double y : {0.0, 3640.0}) QVERIFY(member("rim_beam", {0, y, 3300}, {3640, y, 3300}, 120, 240));
    for (double x : {0.0, 1820.0, 3640.0}) QVERIFY(member(x == 1820 ? "floor_beam" : "rim_beam", {x, 60, 3300}, {x, 3580, 3300}, 120, 240));
    for (double x : {0.0, 1820.0, 3640.0})
      for (double y : {0.0, 1820.0, 3640.0})
        if (x != 1820 || y != 1820) QVERIFY(member("column", {x, y, 540}, {x, y, 3060}, 105, 105));
    QVERIFY(member("floor_sheathing", {0, 1820, 3324}, {1820, 1820, 3324}, 3640, 24));
    api::CommandApi api(m);
    const auto ok = [&](const std::string& command, const json& args) {
      const auto r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
      if (!r.value("ok", false)) qWarning("%s", r.dump().substr(0, 600).c_str());
      return r.value("ok", false) ? r.value("result", json::object()) : json();
    };
    const std::string source = "試験の例";
    for (const double base : {600.0, 3324.0})
      QVERIFY(!ok("create_wall", {{"points", json::array({{0, 0}, {3640, 0}, {3640, 3640}, {0, 3640}, {0, 0}})}, {"type", "exterior_lath_mortar"}, {"height", 2000}, {"base", base}}).is_null());
    ok("set_load_inputs", {{"parts", {{"ceiling", {{"row", "ceiling_board"}}}, {"floor_upper", {{"row", "floor_tatami"}}}, {"wall_in:exterior_lath_mortar", {{"n_m2", 100}, {"source", source}}}}}});
    const json site = ok("create_polygon", {{"points", {{-3000, -3000, 0}, {12000, -3000, 0}, {12000, 10000, 0}, {-3000, 10000, 0}}}});
    ok("set_site_boundary", {{"outline", site.at("id")}, {"source", source}});
    ok("set_project_outline", {{"items", {{"address", "横浜市青葉区架空町8番1"}}}});
    ok("set_beam_timber", {{"roles", {{"default", {{"row", "ungraded/sugi"}, {"e", 7000}, {"e_source", source}}}}}});
    ok("set_member_check", {{"snow", {{"region", "general"}, {"depth_cm", 30}, {"source", source}}}});
    ok("set_eave_check", {{"wind", {{"roughness", "III"}, {"source", source}, {"height_m", 6}, {"eave_height_m", 5}}}});
    const auto input = [&] { return json::parse(doc::chainAnswer(m.document(), "wind_beams")).at("input"); };
    const auto details = [&] { return json::parse(doc::chainAnswer(m.document(), "beam_details")).at("input"); };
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
        QVERIFY(box && box->findData(QString::fromLatin1(key)) >= 0);
        box->setCurrentIndex(box->findData(QString::fromLatin1(key)));
      };
      auto* message = d->findChild<QLabel*>(QStringLiteral("memberCheckMessage"));
      auto *rows = table("windBeamTable"), *inputs = table("windBeamInputTable");
      QVERIFY(rows && inputs);
      const auto rowOf = [&](const QString& what, const QString& place) {
        for (int r = 0; r < rows->rowCount(); ++r)
          if (rows->item(r, 0)->text() == what && rows->item(r, 3)->text().startsWith(place)) return r;
        return -1;
      };
      const int beam = rowOf(QStringLiteral("耐風梁"), QStringLiteral("X 3640"));
      QVERIFY(beam >= 0);
      QCOMPARE(rows->item(beam, 5)->text(), QStringLiteral("未評価"));
      QVERIFY2(rows->item(beam, 8)->text().contains(QStringLiteral("横のたわみの限度")), qPrintable(rows->item(beam, 8)->text()));
      rows->setCurrentCell(beam, 0);
      const QString words = d->findChild<QPlainTextEdit*>(QStringLiteral("windBeamDetail"))->toPlainText();
      for (const char* word : {"横の支えの間", "鉛直＋面外の風", "せん断", "出典"}) QVERIFY2(words.contains(QString::fromUtf8(word)), qPrintable(words));
      // the limit: refused without its source, taken with it
      press("windBeamAdd");
      choose(inputs, 0, 0, "sag/beam");
      inputs->item(0, 2)->setText(QStringLiteral("１２０"));
      press("windBeamApply");
      QVERIFY2(message->text().contains(QStringLiteral("出典")), qPrintable(message->text()));
      QCOMPARE(input(), before);
      inputs->item(0, 3)->setText(QStringLiteral("仮の限度"));
      press("windBeamApply");
      QVERIFY2(message->text().contains(QStringLiteral("検定し直しました")), qPrintable(message->text()));
      QCOMPARE(input().at("sag").at("beam").at("value").get<double>(), 120.0);
      QCOMPARE(inputs->rowCount(), 1);
      const json typed = input();
      press("windBeamApply");  // an unchanged second press keeps it
      QCOMPARE(input(), typed);
      const int after = rowOf(QStringLiteral("耐風梁"), QStringLiteral("X 3640"));
      const QString lacks = rows->item(after, 8)->text();
      QVERIFY2(!lacks.contains(QStringLiteral("横のたわみの限度")), qPrintable(lacks));
      QVERIFY2(lacks.contains(QStringLiteral("水平構面")), qPrintable(lacks));  // this house has no wall calculation: still open, and says why
      QCOMPARE(rows->item(after, 5)->text(), QStringLiteral("未評価"));
      // the beams' own page: a cut under the joists, the bolts, 並列材
      field("joist_down_mm")->setText(QStringLiteral("30"));
      field("bolt_diameter_mm")->setText(QStringLiteral("0"));
      auto* beams = table("beamDetailTable");
      beams->setCurrentCell(0, 0);
      press("beamParallelAdd");
      auto* parallel = table("beamParallelTable");
      QCOMPARE(parallel->rowCount(), 1);
      choose(parallel, 0, 1, "panel");
      press("beamDetailApply");
      QVERIFY2(message->text().contains(QStringLiteral("根拠")), qPrintable(message->text()));
      parallel->item(0, 2)->setText(QStringLiteral("仮の根拠"));
      press("beamDetailApply");
      QVERIFY2(message->text().contains(QStringLiteral("検定し直しました")), qPrintable(message->text()));
      QCOMPARE(details().at("notches").at("joist").at("down_mm").get<double>(), 30.0);
      QCOMPARE(details().at("notches").at("bolt").at("diameter_mm").get<double>(), 0.0);
      QCOMPARE(details().at("parallel").size(), std::size_t(1));
      const json kept = details();
      press("beamDetailApply");
      QCOMPARE(details(), kept);
      if (const QByteArray shot = qgetenv("SBR_WINDBEAM1_SHOT"); !shot.isEmpty()) {
        auto* tabs = d->findChild<QTabWidget*>(QStringLiteral("memberCheckTabs"));
        rows->setCurrentCell(after, 0);
        for (int i = 2; i < tabs->count(); ++i) {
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
    while (!details().empty()) QVERIFY(m.undo());
    if (input() != before) QVERIFY(m.undo());
    if (input() != before) QVERIFY(m.undo());  // the unchanged press may or may not be a step
    QCOMPARE(input(), before);
  }
};

QTEST_MAIN(WindBeam1Gui)
#include "test_windbeam1_gui.moc"
