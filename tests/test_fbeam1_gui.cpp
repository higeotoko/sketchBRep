// Lane fbeam1 (docs/lanes/structurecalc.md): ツール › 基礎 › 基礎梁と底盤の曲げ・せん断: what is written shows in the tables below at once, a value
// without its source is named and kept out, OK is one undo step, the dialog opens again with it, and a field emptied is taken away.
#include <QtTest/QtTest>
#include <QAction>
#include <QApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QStandardPaths>
#include <QTabWidget>
#include <QTableWidget>
#include <functional>
#include <nlohmann/json.hpp>
#include "MainWindow.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/FoundationBeam.h"
#include "sbr/doc/Modeler.h"
using namespace sbr;
using json = nlohmann::json;

namespace {
void whenDialog(std::function<void(QDialog*)> step) {
  auto* timer = new QTimer;
  QObject::connect(timer, &QTimer::timeout, [timer, step] {
    auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
    if (!dialog || dialog->objectName() != QStringLiteral("foundationBeamDialog")) return;
    timer->stop();
    timer->deleteLater();
    step(dialog);
  });
  timer->start(50);
}
}  // namespace

class Fbeam1Gui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void whatIsWrittenShowsInTheTablesAndIsKeptInOneStep() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    api::CommandApi api{m};
    const auto ok = [&api](const std::string& command, const json& args) {
      const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
      if (!r.value("ok", false)) qWarning("%s", r.dump().substr(0, 1500).c_str());
      return r.value("result", json());
    };
    // One storey of 6 x 4 bays with a sill across: two 区画, a 人通口 between them.
    const json inputs = {{"x_bays", 6}, {"y_bays", 4}, {"storeys", 1}, {"interior_sills", json::array({{{"from", {3, 0}}, {"to", {3, 4}}}})}};
    const json frame = ok("generate_frame", {{"inputs", inputs}, {"preview", false}, {"expected_revision", m.history().revision()}});
    const json rebar = {{"top", {{"bar", "D13"}, {"count", 1}}}, {"bottom", {{"bar", "D13"}, {"count", 1}}}, {"vertical", {{"bar", "D10"}, {"pitch", 200}, {"hook", true}}},
                        {"slab", {{"bar", "D13"}, {"pitch", 200}}}, {"grade", "SD295A"}, {"concrete_fc", 21}, {"cover_stem", 40}, {"cover_base", 60}};
    ok("generate_foundation", {{"inputs", {{"frame", frame.at("frame")}, {"type", "mat"}, {"rebar", rebar}}}, {"preview", false}, {"expected_revision", m.history().revision()}});
    const json floor = {{"id", "1"}, {"name", "1階"}, {"area_m2", 20}, {"weight_kn", 60}, {"wind_x_m2", 10}, {"wind_y_m2", 10}, {"walls_complete", true}, {"plan", {{"x", {0, 5460}}, {"y", {0, 3640}}}}};
    const json wall = {{"id", "A"}, {"floor", "1"}, {"direction", "X"}, {"spec", "plywood_n50_150"}, {"start", {910, 0}}, {"end", {1820, 0}}, {"height_mm", 2800}, {"verified", true}};
    QVERIFY(m.setWallCalculation(json{{"height_m", 6}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50}, {"input_basis", "GUI テストの仮の入力"}, {"floors", {floor}}, {"walls", {wall}}}.dump()));

    auto* action = w.findChild<QAction*>(QStringLiteral("foundationBeamAction"));
    QVERIFY(action);
    const auto steps = m.history().undoCount();
    const auto line = [](QDialog* d, const char* name) { return d->findChild<QLineEdit*>(QString::fromLatin1(name)); };
    const auto table = [](QDialog* d, const char* name) { return d->findChild<QTableWidget*>(QString::fromLatin1(name)); };
    const auto state = [table](QDialog* d, const QString& part, const QString& item) {
      auto* t = table(d, "foundationBeamResults");
      for (int r = 0; t && r < t->rowCount(); ++r)
        if (t->item(r, 0)->text() == part && t->item(r, 1)->text().startsWith(item)) return t->item(r, 2)->text() + QStringLiteral("|") + t->item(r, 3)->text();
      return QString();
    };
    const QString source = QStringLiteral("GUI テストの仮の資料"), beamPart = QStringLiteral("基礎梁"), slabPart = QStringLiteral("底盤");
    QString first, noSource, noShort, shortHint, shortNoSource, beam, thicker, slab, words, passage;
    bool stayed = false, lines = false;
    int beams = 0, wallRows = 0;
    whenDialog([&](QDialog* d) {
      first = state(d, beamPart, QStringLiteral("1"));
      line(d, "fb_pressure")->setText(QStringLiteral("8"));
      auto* message = d->findChild<QLabel*>(QStringLiteral("foundationBeamMessage"));
      d->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok)->click();
      stayed = d->isVisible();
      noSource = message->text();
      line(d, "fb_pressure_source")->setText(source);
      QTest::qWait(400);
      // Lane structaudit2: the short term's pressure, which the chapter before has not here.
      noShort = state(d, beamPart, QStringLiteral("1"));
      shortHint = line(d, "fb_short_pressure")->placeholderText();
      line(d, "fb_short_pressure")->setText(QStringLiteral("10"));
      QTest::qWait(400);
      shortNoSource = message->text();
      line(d, "fb_short_pressure_source")->setText(source);
      QTest::qWait(400);
      beam = state(d, beamPart, QStringLiteral("1"));
      slab = state(d, slabPart, QStringLiteral("1"));
      passage = state(d, QStringLiteral("人通口"), QString());
      auto* rows = table(d, "foundationBeamBeams");
      beams = rows->rowCount();
      rows->item(0, 3)->setText(QStringLiteral("3-D16"));
      rows->item(0, 5)->setText(QStringLiteral("D10@150 フック"));
      rows->item(0, 9)->setText(source);
      wallRows = table(d, "foundationBeamWalls")->rowCount();
      QTest::qWait(400);
      thicker = state(d, beamPart, QStringLiteral("1"));
      words = message->text();
      auto* detail = table(d, "foundationBeamSteps");
      for (int r = 0; r < detail->rowCount(); ++r) lines = lines || detail->item(r, 6)->text().contains(QStringLiteral("LM1"));
      if (const QByteArray shots = qgetenv("SBR_SHOT_DIR"); !shots.isEmpty()) {
        auto* tabs = d->findChild<QTabWidget*>(QStringLiteral("foundationBeamTabs"));
        auto* output = d->findChild<QTabWidget*>(QStringLiteral("foundationBeamOutput"));
        for (int i = 0; i < tabs->count(); ++i) {
          tabs->setCurrentIndex(i);
          output->setCurrentIndex(i % output->count());
          QTest::qWait(50);
          d->grab().save(QString::fromLocal8Bit(shots) + QStringLiteral("/fbeam1_%1.png").arg(i));
        }
      }
      d->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok)->click();
    });
    action->trigger();
    QVERIFY2(first.startsWith(QStringLiteral("未評価")) && first.contains(QStringLiteral("接地圧")), qPrintable(first));
    QVERIFY(stayed);
    QVERIFY2(noSource.contains(QStringLiteral("出典")), qPrintable(noSource));
    QVERIFY2(noShort.startsWith(QStringLiteral("未評価")) && noShort.contains(QStringLiteral("短期の端の接地圧")), qPrintable(noShort));
    QVERIFY2(shortHint.contains(QStringLiteral("接地圧の章の値がある時はそれを使う")), qPrintable(shortHint));
    QVERIFY2(shortNoSource.contains(QStringLiteral("出典")), qPrintable(shortNoSource));
    QVERIFY2(beam.startsWith(QStringLiteral("参考値内")) && beam.contains(QStringLiteral("1-D13")) && beam.contains(QStringLiteral("短期 せん断")), qPrintable(beam));
    QVERIFY2(slab.contains(QStringLiteral("Lx 2.73")), qPrintable(slab));
    QVERIFY2(passage.contains(QStringLiteral("残る断面")), qPrintable(passage));
    QCOMPARE(beams, 7);
    QCOMPARE(wallRows, 1);
    QVERIFY2(thicker.contains(QStringLiteral("3-D16")) && thicker.contains(QStringLiteral("D10@150")), qPrintable(thicker));
    QVERIFY(lines);
    QVERIFY2(words.isEmpty(), qPrintable(words));
    QCOMPARE(m.history().undoCount(), steps + 1);
    const json kept = json::parse(doc::foundationBeamInputs(m.document()));
    QCOMPARE(kept.at("pressure").at("all").at("kn_m2").get<double>(), 8.0);
    QCOMPARE(kept.at("short_pressure").at("kn_m2").get<double>(), 10.0);
    QCOMPARE(QString::fromStdString(kept.at("short_pressure").at("source").get<std::string>()), source);
    QCOMPARE(kept.at("beams").size(), std::size_t(1));
    QCOMPARE(kept.at("beams").begin()->at("top").at("count").get<int>(), 3);

    // Opened again it shows what is kept; what is not a number is named; a row emptied is taken away.
    QString again, shortAgain, bars, notNumber;
    whenDialog([&](QDialog* d) {
      again = line(d, "fb_pressure")->text();
      shortAgain = line(d, "fb_short_pressure")->text() + QStringLiteral("|") + line(d, "fb_short_pressure_source")->text();
      line(d, "fb_short_pressure")->clear();  // emptied: taken away
      line(d, "fb_short_pressure_source")->clear();
      auto* rows = table(d, "foundationBeamBeams");
      bars = rows->item(0, 3)->text() + QStringLiteral("|") + rows->item(0, 5)->text();
      line(d, "fb_pressure")->setText(QStringLiteral("八"));
      QTest::qWait(400);
      notNumber = d->findChild<QLabel*>(QStringLiteral("foundationBeamMessage"))->text();
      line(d, "fb_pressure")->setText(QStringLiteral("9"));
      for (int c = 1; c < rows->columnCount(); ++c) rows->item(0, c)->setText(QString());
      d->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok)->click();
    });
    action->trigger();
    QCOMPARE(again, QStringLiteral("8"));
    QCOMPARE(shortAgain, QStringLiteral("10|") + source);
    QCOMPARE(bars, QStringLiteral("3-D16|D10@150 フック"));
    QVERIFY2(notNumber.contains(QStringLiteral("数で入れます")), qPrintable(notNumber));
    const json less = json::parse(doc::foundationBeamInputs(m.document()));
    QVERIFY(!less.contains("beams"));
    QVERIFY(!less.contains("short_pressure"));
    QCOMPARE(less.at("pressure").at("all").at("kn_m2").get<double>(), 9.0);
    QCOMPARE(m.history().undoCount(), steps + 2);
    // OK without a change is no step.
    whenDialog([&](QDialog* d) { d->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok)->click(); });
    action->trigger();
    QCOMPARE(m.history().undoCount(), steps + 2);
    QVERIFY(m.undo());
    QVERIFY(m.undo());
    QCOMPARE(QString::fromStdString(doc::foundationBeamInputs(m.document())), QStringLiteral("{}"));
  }
};

QTEST_MAIN(Fbeam1Gui)
#include "test_fbeam1_gui.moc"
