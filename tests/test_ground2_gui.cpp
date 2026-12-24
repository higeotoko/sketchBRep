// Lane ground2 (docs/lanes/ground2.md): ツール › 基礎 › 地盤・鉄筋・コンクリートの許容応力度と接地圧: what is written shows in the table below at
// once, a value without its source is named and kept out, OK is one undo step and the dialog opens again with it.
#include <QtTest/QtTest>
#include <QAction>
#include <QApplication>
#include <QComboBox>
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
#include "sbr/doc/Modeler.h"
using namespace sbr;
using json = nlohmann::json;

namespace {
void whenDialog(std::function<void(QDialog*)> step) {
  auto* timer = new QTimer;
  QObject::connect(timer, &QTimer::timeout, [timer, step] {
    auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
    if (!dialog || dialog->objectName() != QStringLiteral("groundStressDialog")) return;
    timer->stop();
    timer->deleteLater();
    step(dialog);
  });
  timer->start(50);
}
}  // namespace

class Ground2Gui : public QObject {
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
      if (!r.value("ok", false)) qWarning("%s", r.dump().c_str());
      return r.value("result", json());
    };
    json ids = json::array();
    const gp_Pnt p[] = {{0, 0, 540}, {3000, 0, 540}, {3000, 2000, 540}, {0, 2000, 540}};
    for (int i = 0; i < 4; ++i) {
      doc::Modeler::MemberSpec s;
      s.start = p[i], s.end = p[(i + 1) % 4], s.section.width = s.section.depth = 120, s.up = gp::DZ(), s.anchor.up = 1, s.role = "sill", s.materialClass = "timber";
      ids.push_back(*m.createMember(s));
    }
    QVERIFY(m.generateFoundation(json{{"inputs", {{"type", "mat"}, {"sources", ids}}}}.dump()));
    ok("set_foundation_ground", {{"allowable_kn_m2", 30}, {"source", "GUI テストの仮の資料"}});

    auto* action = w.findChild<QAction*>(QStringLiteral("groundStressAction"));
    QVERIFY(action);
    const auto steps = m.history().undoCount();
    const auto line = [](QDialog* d, const char* name) { return d->findChild<QLineEdit*>(QString::fromLatin1(name)); };
    const auto state = [](QDialog* d, const QString& item) {
      auto* t = d->findChild<QTableWidget*>(QStringLiteral("groundStressResults"));
      for (int r = 0; t && r < t->rowCount(); ++r)
        if (t->item(r, 1)->text() == item) return t->item(r, 2)->text() + QStringLiteral("|") + t->item(r, 3)->text();
      return QString();
    };
    const QString longRow = QStringLiteral("全体の平均（長期）");
    QString first, noSource, within, words;
    bool stayed = false;
    whenDialog([&](QDialog* d) {
      first = state(d, longRow);
      line(d, "gs_loads_building_long_kn")->setText(QStringLiteral("60"));
      line(d, "gs_loads_foundation_kn")->setText(QStringLiteral("40"));
      auto* message = d->findChild<QLabel*>(QStringLiteral("groundStressMessage"));
      d->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok)->click();
      stayed = d->isVisible();
      noSource = message->text();
      line(d, "gs_loads_source")->setText(QStringLiteral("GUI テストの仮の資料"));
      auto* grade = d->findChild<QComboBox*>(QStringLiteral("gs_rebar_grade"));
      grade->setCurrentIndex(grade->findData(QStringLiteral("SD345")));
      line(d, "gs_rebar_source")->setText(QStringLiteral("GUI テストの仮の資料"));
      line(d, "gs_concrete_fc_n_mm2")->setText(QStringLiteral("21"));
      line(d, "gs_concrete_source")->setText(QStringLiteral("GUI テストの仮の資料"));
      QTest::qWait(300);
      within = state(d, longRow);
      words = message->text();
      if (const QByteArray shots = qgetenv("SBR_SHOT_DIR"); !shots.isEmpty()) {
        auto* tabs = d->findChild<QTabWidget*>(QStringLiteral("groundStressTabs"));
        for (int i = 0; i < tabs->count(); ++i) {
          tabs->setCurrentIndex(i);
          QTest::qWait(50);
          d->grab().save(QString::fromLocal8Bit(shots) + QStringLiteral("/ground2_%1.png").arg(i));
        }
      }
      d->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok)->click();
    });
    action->trigger();
    QVERIFY2(first.startsWith(QStringLiteral("未入力")), qPrintable(first));
    QVERIFY(stayed);
    QVERIFY2(noSource.contains(QStringLiteral("出典")), qPrintable(noSource));
    QVERIFY2(within.startsWith(QStringLiteral("参考値内")) && within.contains(QStringLiteral("13.18")), qPrintable(within));
    QVERIFY2(words.isEmpty(), qPrintable(words));
    QCOMPARE(m.history().undoCount(), steps + 1);
    const json kept = json::parse(m.document().settings().groundStress);
    QCOMPARE(kept.at("loads").at("building_long_kn").get<double>(), 60.0);
    QCOMPARE(QString::fromStdString(kept.at("rebar").at("grade").get<std::string>()), QStringLiteral("SD345"));

    // Opened again it shows what is kept; OK without a change is no step; what is not a number is named.
    QString again, notNumber;
    whenDialog([&](QDialog* d) {
      again = line(d, "gs_loads_building_long_kn")->text();
      line(d, "gs_loads_building_long_kn")->setText(QStringLiteral("六十"));
      QTest::qWait(300);
      notNumber = d->findChild<QLabel*>(QStringLiteral("groundStressMessage"))->text();
      line(d, "gs_loads_building_long_kn")->setText(again);
      d->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok)->click();
    });
    action->trigger();
    QCOMPARE(again, QStringLiteral("60"));
    QVERIFY2(notNumber.contains(QStringLiteral("数で入れます")), qPrintable(notNumber));
    QCOMPARE(m.history().undoCount(), steps + 1);
    QVERIFY(m.undo());
    QCOMPARE(QString::fromStdString(m.document().settings().groundStress), QStringLiteral("{}"));
  }
};

QTEST_MAIN(Ground2Gui)
#include "test_ground2_gui.moc"
