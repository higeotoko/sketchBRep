// Lane ground3 (docs/lanes/structurecalc.md): ツール › 基礎 › べた基礎の接地圧と転倒: what is written shows in the table below at once, a value without its
// source is named and kept out, OK is one undo step, the dialog opens again with it, and a field emptied is taken away.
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
#include "sbr/doc/FoundationPressure.h"
#include "sbr/doc/Modeler.h"
using namespace sbr;
using json = nlohmann::json;

namespace {
constexpr double M = 910;
void whenDialog(std::function<void(QDialog*)> step) {
  auto* timer = new QTimer;
  QObject::connect(timer, &QTimer::timeout, [timer, step] {
    auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
    if (!dialog || dialog->objectName() != QStringLiteral("foundationPressureDialog")) return;
    timer->stop();
    timer->deleteLater();
    step(dialog);
  });
  timer->start(50);
}
}  // namespace

class Ground3Gui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void whatIsWrittenShowsInTheTableAndIsKeptInOneStep() {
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
    // A one-storey house of 6 x 4 bays with a sill across: two 区画.
    const json inputs = {{"x_bays", 6}, {"y_bays", 4}, {"storeys", 1}, {"interior_sills", json::array({{{"from", {3, 0}}, {"to", {3, 4}}}})}};
    const json frame = ok("generate_frame", {{"inputs", inputs}, {"preview", false}, {"expected_revision", m.history().revision()}});
    double fl1 = 0, eave = 0;
    for (const auto& l : m.levels()) {
      if (l.id == frame.at("levels").at("first_fl").get<std::string>()) fl1 = l.elevation;
      if (l.id == frame.at("levels").at("eave_top").get<std::string>()) eave = l.elevation;
    }
    const std::string roof = ok("create_roof", {{"outline", json::array({{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}})}, {"kind", "gable"}, {"height", eave},
                                               {"pitch", 4}, {"eave", 600}, {"gable_eave", 450}}).at("id");
    ok("set_roof_type", {{"ids", json::array({roof})}, {"type", "metal_standing_seam"}});
    ok("create_wall", {{"points", json::array({{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}, {0, 0}})}, {"type", "exterior_lath_mortar"}, {"height", eave - fl1}, {"base", fl1}});
    const json made = ok("generate_frame", {{"replace", frame.at("frame")}, {"preview", false}, {"expected_revision", m.history().revision()}});
    ok("generate_foundation", {{"inputs", {{"frame", made.at("frame")}, {"type", "mat"}}}, {"preview", false}, {"expected_revision", m.history().revision()}});
    ok("set_load_inputs", {{"parts", {{"ceiling", {{"row", "ceiling_board"}}}, {"floor", {{"row", "floor_board"}}},
                                      {"wall_in:exterior_lath_mortar", {{"n_m2", 100}, {"source", "GUI テストの仮の資料"}}}}}});
    ok("set_seismic_inputs", {{"heavy_snow", {{"is", false}, {"source", "GUI テストの仮の資料"}}},  // lane structaudit2: asked for too now
                                 {"others", {{"roof_frame", {{"value", 0}, {"source", "GUI テストの仮の資料"}}}}}});  // lane link1: asked for too now
    ok("set_foundation_ground", {{"allowable_kn_m2", 30}, {"source", "GUI テストの仮の資料"}});

    auto* action = w.findChild<QAction*>(QStringLiteral("foundationPressureAction"));
    QVERIFY(action);
    const auto steps = m.history().undoCount();
    const auto line = [](QDialog* d, const char* name) { return d->findChild<QLineEdit*>(QString::fromLatin1(name)); };
    const auto state = [](QDialog* d, const QString& item) {
      auto* t = d->findChild<QTableWidget*>(QStringLiteral("foundationPressureResults"));
      for (int r = 0; t && r < t->rowCount(); ++r)
        if (t->item(r, 1)->text().startsWith(item)) return t->item(r, 2)->text() + QStringLiteral("|") + t->item(r, 3)->text();
      return QString();
    };
    const QString region = QStringLiteral("区画 1"), quake = QStringLiteral("X 方向・地震"), wind = QStringLiteral("Y 方向・風");
    QString first, noSource, within, shortTerm, windToo, words;
    bool stayed = false;
    int storeyRows = 0, partRows = 0;
    const QString source = QStringLiteral("GUI テストの仮の資料");
    whenDialog([&](QDialog* d) {
      first = state(d, region);
      line(d, "fp_concrete_unit")->setText(QStringLiteral("23"));
      auto* message = d->findChild<QLabel*>(QStringLiteral("foundationPressureMessage"));
      d->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok)->click();
      stayed = d->isVisible();
      noSource = message->text();
      line(d, "fp_concrete_unit_source")->setText(source);
      line(d, "fp_qa_short")->setText(QStringLiteral("60"));
      line(d, "fp_qa_short_source")->setText(source);
      for (const char* name : {"fp_wind_lift", "fp_wind_low_x", "fp_wind_low_y"})  // docs/406 その 41: the wind's turning waits for them
        line(d, name)->setText(QStringLiteral("2")), line(d, (std::string(name) + "_source").c_str())->setText(source);
      auto* storeys = d->findChild<QTableWidget*>(QStringLiteral("foundationPressureStoreys"));
      storeyRows = storeys->rowCount();
      if (storeyRows == 1) {
        int column = 1;
        for (const char* v : {"20", "12", "18"}) storeys->item(0, column++)->setText(QString::fromLatin1(v));
        storeys->item(0, 5)->setText(source);
      }
      d->findChild<QPushButton*>(QStringLiteral("foundationPressureExtraAdd"))->click();
      auto* extras = d->findChild<QTableWidget*>(QStringLiteral("foundationPressureExtras"));
      extras->item(0, 0)->setText(QStringLiteral("浴槽と水"));
      extras->item(0, 1)->setText(QStringLiteral("5"));
      extras->item(0, 4)->setText(source);
      for (int i = 0; i < 100 && state(d, quake).startsWith(QStringLiteral("未評価")); ++i) QTest::qWait(50);
      within = state(d, region), shortTerm = state(d, quake), windToo = state(d, wind);
      words = message->text();
      partRows = d->findChild<QTableWidget*>(QStringLiteral("foundationPressureParts"))->rowCount();
      if (const QByteArray shots = qgetenv("SBR_SHOT_DIR"); !shots.isEmpty()) {
        auto* tabs = d->findChild<QTabWidget*>(QStringLiteral("foundationPressureTabs"));
        auto* output = d->findChild<QTabWidget*>(QStringLiteral("foundationPressureOutput"));
        for (int i = 0; i < tabs->count(); ++i) {
          tabs->setCurrentIndex(i);
          output->setCurrentIndex(i);
          QTest::qWait(50);
          d->grab().save(QString::fromLocal8Bit(shots) + QStringLiteral("/ground3_%1.png").arg(i));
        }
      }
      d->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok)->click();
    });
    action->trigger();
    QVERIFY2(first.startsWith(QStringLiteral("未評価")), qPrintable(first));
    QVERIFY(stayed);
    QVERIFY2(noSource.contains(QStringLiteral("出典")), qPrintable(noSource));
    QCOMPARE(storeyRows, 1);
    QVERIFY2(within.startsWith(QStringLiteral("参考値内")) && within.contains(QStringLiteral("検定比")), qPrintable(within));
    QVERIFY2(shortTerm.startsWith(QStringLiteral("参考値内")) && shortTerm.contains(QStringLiteral("ΣM")), qPrintable(shortTerm));
    QVERIFY2(windToo.startsWith(QStringLiteral("参考値内")), qPrintable(windToo));
    QVERIFY2(words.isEmpty(), qPrintable(words));
    QVERIFY(partRows > 10);
    QCOMPARE(m.history().undoCount(), steps + 1);
    const json kept = json::parse(doc::foundationPressureInputs(m.document()));
    QCOMPARE(kept.at("concrete_unit").at("kn_m3").get<double>(), 23.0);
    QCOMPARE(kept.at("extras").size(), std::size_t(1));

    // Opened again it shows what is kept; what is not a number is named; a field emptied and a storey's row emptied are taken away.
    QString again, notNumber;
    whenDialog([&](QDialog* d) {
      again = line(d, "fp_qa_short")->text();
      line(d, "fp_qa_short")->setText(QStringLiteral("六十"));
      QTest::qWait(400);
      notNumber = d->findChild<QLabel*>(QStringLiteral("foundationPressureMessage"))->text();
      line(d, "fp_qa_short")->clear();
      line(d, "fp_qa_short_source")->clear();
      auto* storeys = d->findChild<QTableWidget*>(QStringLiteral("foundationPressureStoreys"));
      for (int c = 1; c < 6; ++c) storeys->item(0, c)->setText(QString());
      d->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok)->click();
    });
    action->trigger();
    QCOMPARE(again, QStringLiteral("60"));
    QVERIFY2(notNumber.contains(QStringLiteral("数で入れます")), qPrintable(notNumber));
    const json less = json::parse(doc::foundationPressureInputs(m.document()));
    QVERIFY(!less.contains("qa_short") && !less.contains("storeys") && less.contains("extras"));
    QCOMPARE(m.history().undoCount(), steps + 2);
    // OK without a change is no step.
    whenDialog([&](QDialog* d) { d->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok)->click(); });
    action->trigger();
    QCOMPARE(m.history().undoCount(), steps + 2);
    QVERIFY(m.undo());
    QVERIFY(m.undo());
    QCOMPARE(QString::fromStdString(doc::foundationPressureInputs(m.document())), QStringLiteral("{}"));
  }
};

QTEST_MAIN(Ground3Gui)
#include "test_ground3_gui.moc"
