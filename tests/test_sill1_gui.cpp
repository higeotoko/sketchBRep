// Lane sill1 (docs/lanes/structurecalc.md): 申請 › 土台とアンカーボルトの検定: the inputs typed in the window give the tables their ratios; a missing source is said.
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
#include "sbr/doc/Modeler.h"
using namespace sbr;
using json = nlohmann::json;

class Sill1Gui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }
  void theWindowTakesTheInputsAndShowsTheRatios() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    api::CommandApi api(m);
    const auto member = [&](const char* role, gp_Pnt a, gp_Pnt b, double width) {
      doc::Modeler::MemberSpec s;
      s.start = a, s.end = b;
      s.section.width = s.section.depth = width;
      s.role = role;
      s.materialClass = "timber";
      if (std::abs(a.Z() - b.Z()) < 1e-6) s.up = gp::DZ(), s.anchor.up = 1;
      const auto r = m.createMember(s);
      return r ? *r : std::string();
    };
    const auto sill = member("sill", {0, 0, 540}, {3000, 0, 540}, 120);
    QVERIFY(m.generateFoundation(json{{"inputs", {{"sources", {sill}}, {"stem_width", 150}}}}.dump()));
    member("column", {1000, 0, 540}, {1000, 0, 2880}, 105);
    for (double x : {600.0, 2000.0}) {
      const json r = json::parse(api.execute(json{{"command", "create_box"}, {"args", {{"origin", {x - 6, -6, 200}}, {"width", 12}, {"depth", 12}, {"height", 380}}}}.dump()));
      QVERIFY(r.value("ok", false));
      QVERIFY(m.setAttribute({r.at("result").at("id").get<std::string>()}, "kind", "anchor_bolt"));
    }
    auto* action = w.findChild<QAction*>(QStringLiteral("sillCheckAction"));
    QVERIFY(action);
    bool done = false;
    auto* timer = new QTimer(&w);
    connect(timer, &QTimer::timeout, this, [&] {
      auto* d = qobject_cast<QDialog*>(QApplication::activeModalWidget());
      if (!d || d->objectName() != QLatin1String("sillCheckDialog")) return;
      timer->stop();
      const auto close = qScopeGuard([d] { d->reject(); });
      const auto table = [&](const char* name) { return d->findChild<QTableWidget*>(QLatin1String(name)); };
      const auto shown = [&](const char* name, const QString& column) {
        auto* t = table(name);
        for (int c = 0; c < t->columnCount(); ++c)
          if (t->horizontalHeaderItem(c)->text() == column) return t->item(0, c)->text();
        return QStringLiteral("no column");
      };
      const auto type = [&](const char* name, const char* text) {
        auto* e = d->findChild<QLineEdit*>(QStringLiteral("sill_") + QString::fromUtf8(name));
        QVERIFY2(e, name);
        e->setText(QString::fromUtf8(text));
      };
      const auto choose = [&](const char* name, const char* id) {
        auto* c = d->findChild<QComboBox*>(QString::fromUtf8(name));
        QVERIFY2(c && c->findData(QString::fromUtf8(id)) >= 0, name);
        c->setCurrentIndex(c->findData(QString::fromUtf8(id)));
      };
      auto* message = d->findChild<QLabel*>(QStringLiteral("sillCheckMessage"));
      auto* apply = d->findChild<QPushButton*>(QStringLiteral("sillCheckApply"));
      const QString result = QStringLiteral("結果");
      for (const char* t : {"sillCheck_columns", "sillCheck_anchors", "sillCheck_lines"}) {
        QCOMPARE(table(t)->rowCount(), 1);
        QCOMPARE(shown(t, result), QStringLiteral("未評価"));
      }
      choose("sillTimber", "ungraded/sugi");
      type("counterbore", "１");  // full-width digits are taken
      type("hole_M12", "15");
      type("fc", "21");
      type("fc_source", "手計算の例");
      type("cone", "0.1");
      choose("sillSteel_M12", "ss400");
      choose("sillHook_M12", "hook");
      choose("sillWasher_M12", "square");
      type("M12_embed_mm", "250");
      type("M12_washer", "60");
      type("M12_shear_kn", "8");
      type("M12_shear_source", "手計算の例");
      auto* columns = table("sillColumnInputs");
      columns->item(0, 1)->setText(QStringLiteral("10"));
      columns->item(0, 2)->setText(QStringLiteral("12"));
      columns->item(0, 4)->setText(QStringLiteral("手計算の例"));
      auto* lines = table("sillLineInputs");
      lines->item(0, 1)->setText(QStringLiteral("12"));
      lines->item(0, 3)->setText(QStringLiteral("手計算の例"));
      const auto steps = m.history().undoCount();
      apply->click();
      QVERIFY2(message->text().contains(QStringLiteral("コーン")) && message->text().contains(QStringLiteral("出典")), qPrintable(message->text()));
      QCOMPARE(QString::fromStdString(m.document().settings().sillCheck), QStringLiteral("{}"));
      type("cone_source", "手計算の例");
      columns->item(0, 1)->setText(QStringLiteral("十"));
      apply->click();
      QVERIFY2(message->text().contains(QStringLiteral("数で")), qPrintable(message->text()));
      columns->item(0, 1)->setText(QStringLiteral("10"));
      apply->click();
      QVERIFY2(message->text().contains(QStringLiteral("検定し直しました")), qPrintable(message->text()));
      QCOMPARE(m.history().undoCount(), steps + 1);
      // the same hand calculation as test_sill1.cpp
      QCOMPARE(shown("sillCheck_columns", QStringLiteral("M kN·m")), QStringLiteral("2.857"));
      QCOMPARE(shown("sillCheck_columns", QStringLiteral("曲げの検定比")), QStringLiteral("0.77"));
      QCOMPARE(shown("sillCheck_columns", QStringLiteral("せん断の検定比")), QStringLiteral("0.62"));
      QCOMPARE(shown("sillCheck_anchors", QStringLiteral("鋼材 kN")), QStringLiteral("19.80"));
      QCOMPARE(shown("sillCheck_anchors", QStringLiteral("引張りの検定比")), QStringLiteral("0.61"));
      QCOMPARE(shown("sillCheck_anchors", QStringLiteral("座金の検定比")), QStringLiteral("0.88"));
      QCOMPARE(shown("sillCheck_lines", QStringLiteral("検定比")), QStringLiteral("0.75"));
      for (const char* t : {"sillCheck_columns", "sillCheck_anchors", "sillCheck_lines"}) QCOMPARE(shown(t, result), QStringLiteral("参考値内"));
      QVERIFY(d->findChild<QPlainTextEdit*>(QStringLiteral("sillCheckDetail"))->toPlainText().contains(QStringLiteral("M＝T")));
      // read back, and applied again it is the same
      QCOMPARE(columns->item(0, 1)->text(), QStringLiteral("10"));
      const std::string kept = m.document().settings().sillCheck;
      apply->click();
      QCOMPARE(QString::fromStdString(m.document().settings().sillCheck), QString::fromStdString(kept));
      if (const QString shot = qEnvironmentVariable("SBR_SILL1_SHOT"); !shot.isEmpty()) {
        auto* tabs = d->findChild<QTabWidget*>(QStringLiteral("sillCheckTabs"));
        for (int i = 0; i < tabs->count(); ++i) {
          tabs->setCurrentIndex(i);
          QCoreApplication::processEvents();
          d->grab().save(shot + QString::number(i) + QStringLiteral(".png"));
        }
      }
      done = true;
    });
    timer->start(50);
    action->trigger();
    QVERIFY(done);
    m.undo();
  }
};

QTEST_MAIN(Sill1Gui)
#include "test_sill1_gui.moc"
