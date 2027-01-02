// Lane opening-columns (A1-11, docs/lanes/opening-columns.md): the timber frame dialog has the choice to add a column
// each side of a wide opening (opening_side_columns; unticked by default). The preview says how many were added, the
// status bar tells the proposal to align an opening with the grid (the opening is not moved), and the setting is
// stored with the frame and shown when the dialog is opened again.
#include <QtTest/QtTest>
#include <QAction>
#include <QCheckBox>
#include <QDialog>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QStandardPaths>
#include <functional>
#include <gp.hxx>
#include <nlohmann/json.hpp>
#include "MainWindow.h"
using namespace sbr;
using json = nlohmann::json;

namespace {
// Runs `step` on the modal dialog named `name` once it is up.
void whenDialog(const QString& name, std::function<void(QDialog*)> step) {
  auto* timer = new QTimer;
  QObject::connect(timer, &QTimer::timeout, [timer, name, step] {
    auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
    if (!dialog || dialog->objectName() != name) return;
    timer->stop();
    timer->deleteLater();
    step(dialog);
  });
  timer->start(50);
}
// Closes a message box that comes up unexpectedly (an error), saying what it said, so the test fails instead of
// waiting for a click.
void failOnMessageBoxes(QString* said) {
  auto* timer = new QTimer;
  QObject::connect(timer, &QTimer::timeout, [said] {
    if (auto* box = qobject_cast<QMessageBox*>(QApplication::activeModalWidget())) {
      *said += box->windowTitle() + QStringLiteral(": ") + box->text() + QStringLiteral("\n");
      box->reject();
    }
  });
  timer->start(200);
}
}  // namespace

class FrameOpeningSideColumnsGui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }
  void dialogChoosesTheSideColumns() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    QString boxes;
    failOnMessageBoxes(&boxes);
    // 8 x 4 bays; the south walls of both storeys with a 1,650 window at X 2,275 (1,450-3,100), made with the
    // openings (columns in them left out).
    const auto made = m.generateFrame(R"({"inputs":{"x_bays":8,"y_bays":4,"roof":"gable","ridge_axis":"x"}})");
    QVERIFY2(made, made.error().c_str());
    const std::string frame = json::parse(*made).at("frame");
    const auto elevation = [&](const char* key) {
      const std::string id = json::parse(*made).at("levels").at(key);
      for (const auto& l : m.document().settings().levels)
        if (l.id == id) return l.elevation;
      return 0.0;
    };
    json hosts = json::array();
    for (const double fl : {elevation("first_fl"), elevation("second_fl")}) {
      const auto walls = m.createWalls({{0, 0, fl}, {7280, 0, fl}}, 120, 2400);
      QVERIFY2(walls, walls.error().c_str());
      const auto o = m.placeOpeningAt(walls->front(), gp::DY().Reversed(), gp_Pnt(2275, 0, fl + 1450), 1650, 1100, 900);
      QVERIFY2(o, o.error().c_str());
      hosts.push_back(walls->front());
    }
    const auto again = m.generateFrame(
        json{{"replace", frame}, {"inputs", {{"opening_hosts", hosts}, {"omit_columns_in_openings", true}}}}.dump());
    QVERIFY2(again, again.error().c_str());
    const auto inputs = [&] {
      return json::parse(std::get<doc::GroupNode>(m.document().find(frame)->recipe.base).constructionFrame).at("inputs");
    };
    const auto sideColumns = [&] {
      int n = 0;
      for (const auto& o : m.document().objects()) n += o.attributes.count("opening_side");
      return n;
    };
    QCOMPARE(sideColumns(), 0);
    auto* action = w.findChild<QAction*>(QStringLiteral("timberFrameAction"));
    QVERIFY(action);

    // 1. Unticked by default; ticked, the preview says 4 columns were added, the status bar the proposal to align.
    w.setSelection({frame});
    bool seen = false;
    whenDialog(QStringLiteral("timberFrameDialog"), [&](QDialog* dialog) {
      auto* box = dialog->findChild<QCheckBox*>(QStringLiteral("timberOpeningSideColumns"));
      auto* preview = dialog->findChild<QPushButton*>(QStringLiteral("timberPreview"));
      if (!box || !preview) {
        dialog->reject();
        return;
      }
      seen = !box->isChecked();
      box->setChecked(true);
      preview->click();
    });
    action->trigger();
    QVERIFY2(seen, qPrintable(boxes));
    QVERIFY2(w.hasPendingProposal(), qPrintable(w.lastError() + boxes));
    auto* summary = w.findChild<QLabel*>(QStringLiteral("proposalSummary"));
    QVERIFY(summary);
    QVERIFY2(summary->text().contains(QStringLiteral("開口の脇に柱を 4 本足しました")), qPrintable(summary->text()));
    QVERIFY2(summary->toolTip().contains(QStringLiteral("開口の脇の柱: X2+455・Y1")), qPrintable(summary->toolTip()));
    QVERIFY2(w.statusText().contains(QStringLiteral("開口を通り芯に揃える案")), qPrintable(w.statusText()));
    QVERIFY2(w.statusText().contains(QStringLiteral("455 mm 動かすと")), qPrintable(w.statusText()));
    w.applyProposal();
    QVERIFY2(!w.hasPendingProposal(), qPrintable(w.lastError()));
    QCOMPARE(inputs().at("opening_side_columns").get<std::string>(), std::string("auto"));
    QCOMPARE(sideColumns(), 4);

    // 2. Reopened, it shows what is stored; unticked, the side columns go.
    w.setSelection({frame});
    seen = false;
    whenDialog(QStringLiteral("timberFrameDialog"), [&](QDialog* dialog) {
      auto* box = dialog->findChild<QCheckBox*>(QStringLiteral("timberOpeningSideColumns"));
      auto* preview = dialog->findChild<QPushButton*>(QStringLiteral("timberPreview"));
      seen = box->isChecked();
      box->setChecked(false);
      preview->click();
    });
    action->trigger();
    QVERIFY2(seen, qPrintable(boxes));
    QVERIFY2(w.hasPendingProposal(), qPrintable(w.lastError() + boxes));
    w.applyProposal();
    QCOMPARE(inputs().at("opening_side_columns").get<std::string>(), std::string("none"));
    QCOMPARE(sideColumns(), 0);
    QVERIFY2(boxes.isEmpty(), qPrintable(boxes));
    w.close();
  }
};

QTEST_MAIN(FrameOpeningSideColumnsGui)
#include "test_frame_opening_side_columns_gui.moc"
