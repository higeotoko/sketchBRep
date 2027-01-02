// Lane eave1 (docs/lanes/structurecalc.md): ツール › 木造 › 軒先・けらば・屋根ふき材の風: the tables, and the inputs typed with their source.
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
#include <nlohmann/json.hpp>

#include "MainWindow.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/EaveCheck.h"
#include "sbr/doc/Modeler.h"
using namespace sbr;
using json = nlohmann::json;

class Eave1Gui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }
  void theWindowShowsTheRowsAndTakesTheInputs() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    api::CommandApi api(m);
    const auto run = [&](const char* command, const json& args) { return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump())); };
    const auto member = [&](const char* role, gp_Pnt a, gp_Pnt b, double width, double depth) {
      doc::Modeler::MemberSpec s;
      s.start = a, s.end = b, s.section.width = width, s.section.depth = depth, s.role = role, s.materialClass = "timber";
      if (std::abs(a.Z() - b.Z()) < 1e-6) s.up = gp::DZ(), s.anchor.up = 1;
      return static_cast<bool>(m.createMember(s));
    };
    // a 片流れ over 3640 x 1820, falling towards +Y
    QVERIFY(member("eave_beam", {-450, 1820, 3000}, {4090, 1820, 3000}, 120, 180));
    QVERIFY(member("eave_beam", {-450, 0, 3546}, {4090, 0, 3546}, 120, 180));
    for (const double x : {0.0, 1820.0, 3640.0}) QVERIFY(member("column", {x, 1820, 540}, {x, 1820, 2820}, 105, 105) && member("column", {x, 0, 540}, {x, 0, 3366}, 105, 105));
    for (int k = -1; k < 9; ++k) QVERIFY(member("rafter"  /* out to the けらば too: lane structaudit2 */, {105 + 455.0 * k, -300, 3676}, {105 + 455.0 * k, 2420, 2860}, 45, 90));
    QVERIFY(run("create_roof", {{"outline", json::array({{0, 0}, {3640, 0}, {3640, 1820}, {0, 1820}})}, {"kind", "shed"}, {"height", 3000}, {"pitch", 3}, {"eave", 600}, {"gable_eave", 450}, {"fall", {0, 1}}}).value("ok", false));
    const json site = run("create_polygon", {{"points", {{-3000, -3000, 0}, {9000, -3000, 0}, {9000, 9000, 0}, {-3000, 9000, 0}}}});
    QVERIFY(run("set_site_boundary", {{"outline", site.at("result").at("id")}, {"source", "確認用"}}).value("ok", false));
    QVERIFY(run("set_project_outline", {{"items", {{"address", "横浜市青葉区架空町8番1"}}}}).value("ok", false));
    QVERIFY(run("set_beam_timber", {{"roles", {{"default", {{"row", "ungraded/sugi"}}}}}}).value("ok", false));
    const json before = json::parse(doc::eaveChecks(m.document()));
    QVERIFY(before.at("members").size() > 1);
    auto* action = w.findChild<QAction*>(QStringLiteral("eaveCheckAction"));
    QVERIFY(action);
    bool done = false;
    auto* timer = new QTimer(&w);
    connect(timer, &QTimer::timeout, this, [&] {
      auto* d = qobject_cast<QDialog*>(QApplication::activeModalWidget());
      if (!d || d->objectName() != QLatin1String("eaveCheckDialog")) return;
      timer->stop();
      const auto close = qScopeGuard([d] { d->reject(); });
      const auto table = [&](const char* name) { return d->findChild<QTableWidget*>(QLatin1String(name)); };
      const auto type = [&](const char* name, const QString& text) { d->findChild<QLineEdit*>(QLatin1String(name))->setText(text); };
      const auto pick = [&](const char* name, const char* data) {
        auto* c = d->findChild<QComboBox*>(QLatin1String(name));
        c->setCurrentIndex(c->findData(QLatin1String(data)));
      };
      auto *members = table("eaveTable_members"), *joints = table("eaveTable_joints"), *roofing = table("eaveTable_roofing"), *cover = table("eaveRoofingInput");
      auto* message = d->findChild<QLabel*>(QStringLiteral("eaveCheckMessage"));
      auto* apply = d->findChild<QPushButton*>(QStringLiteral("eaveCheckApply"));
      QCOMPARE(members->rowCount(), static_cast<int>(before.at("members").size()));
      QCOMPARE(joints->rowCount(), static_cast<int>(before.at("joints").size()));
      QCOMPARE(roofing->rowCount(), 3);  // a 片流れ has no 棟の端
      for (int r = 0; r < members->rowCount(); ++r) QCOMPARE(members->item(r, 11)->text(), QStringLiteral("未評価"));
      pick("eaveRoughness", "III");
      type("eaveHeight", QStringLiteral("６")), type("eaveEaveHeight", QStringLiteral("5"));  // full-width digits are taken
      pick("eaveTimberRow", "ungraded/sugi");
      type("eaveJoint_all", QStringLiteral("2000"));  // no source: refused
      apply->click();
      QVERIFY2(message->text().contains(QStringLiteral("出典")), qPrintable(message->text()));
      const QString from = QStringLiteral("計算テスト");
      type("eaveJoint_all_source", from);
      type("eaveDead", QStringLiteral("200")), type("eaveDeadSource", from);
      type("eaveSection_rafter", QStringLiteral("0.8")), type("eaveSection_rafter_source", from);
      type("eaveSection_eave_beam", QStringLiteral("1")), type("eaveSection_eave_beam_source", from);  // lane struct1: 1 is said, not taken for granted
      QCOMPARE(cover->rowCount(), 2);
      cover->item(0, 1)->setText(QStringLiteral("5000")), cover->item(0, 6)->setText(from);
      apply->click();
      QVERIFY2(message->text().contains(QStringLiteral("計算し直しました")), qPrintable(message->text()));
      for (int r = 0; r < members->rowCount(); ++r) QVERIFY2(members->item(r, 11)->text() == QStringLiteral("参考値内"), qPrintable(members->item(r, 12)->text()));
      for (int r = 0; r < joints->rowCount(); ++r) QCOMPARE(joints->item(r, 11)->text(), QStringLiteral("参考値内"));
      for (int r = 0; r < roofing->rowCount(); ++r) QCOMPARE(roofing->item(r, 7)->text(), QStringLiteral("参考値内"));
      QVERIFY(d->findChild<QPlainTextEdit*>(QStringLiteral("eaveDetail_members"))->toPlainText().contains(QStringLiteral("w·p·a²/2")));
      QCOMPARE(d->findChild<QLineEdit*>(QStringLiteral("eaveHeight"))->text(), QStringLiteral("6"));  // read back
      if (const QByteArray shot = qgetenv("SBR_EAVE1_SHOT"); !shot.isEmpty()) {
        auto* tabs = d->findChild<QTabWidget*>(QStringLiteral("eaveCheckTabs"));
        for (int t = 0; t < tabs->count(); ++t) {
          tabs->setCurrentIndex(t);
          QCoreApplication::processEvents();
          d->grab().save(QString::fromLocal8Bit(shot) + QString::number(t) + QStringLiteral(".png"));
        }
      }
      done = true;
    });
    timer->start(50);
    action->trigger();
    QVERIFY(done);
    m.undo();
    const QString kept = QString::fromStdString(m.document().settings().projectOutline);
    QVERIFY(!kept.contains(QStringLiteral("eave_check")) && !kept.contains(QStringLiteral("wind_load")));
  }
};

QTEST_MAIN(Eave1Gui)
#include "test_eave1_gui.moc"
