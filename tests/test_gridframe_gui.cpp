// Lane gridframe (docs/lanes/gridframe.md): the timber frame dialog takes the braces (as grid runs), the floor board of
// the joistless floors and the grid lines that carry no column of their own - the same inputs the AI gives. A brace
// over two bays leaves the column between its ends out; the settings are stored with the frame and shown again.
#include <QtTest/QtTest>
#include <QAction>
#include <QComboBox>
#include <QDialog>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QSpinBox>
#include <QStandardPaths>
#include <QTableWidget>
#include <functional>
#include <gp.hxx>
#include <nlohmann/json.hpp>
#include "MainWindow.h"
using namespace sbr;
using json = nlohmann::json;

namespace {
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

class GridFrameGui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }
  void dialogTakesBracesTheFloorBoardAndSecondaryLines() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    QString boxes;
    failOnMessageBoxes(&boxes);
    // X1 X2 X3 X4(半間) X5 X6, Y1..Y4.
    const auto grid = m.createGridLines(gp_Pnt(0, 0, 0), {910, 910, 455, 455, 910}, {910, 910, 910});
    QVERIFY2(grid, grid.error().c_str());
    const auto made = m.generateFrame(json{{"inputs", {{"grid", grid->grid}, {"first_floor_system", "joistless"}, {"second_floor_system", "joistless"}}}}.dump());
    QVERIFY2(made, made.error().c_str());
    const std::string frame = json::parse(*made).at("frame");
    const auto inputs = [&] {
      return json::parse(std::get<doc::GroupNode>(m.document().find(frame)->recipe.base).constructionFrame).at("inputs");
    };
    const auto has = [&](const std::string& key) {
      for (const auto& o : m.document().objects())
        if (o.attributes.count("frame_key") && o.attributes.at("frame_key") == key) return true;
      return false;
    };
    QVERIFY(has("column/1/0/1"));
    QVERIFY(has("column/3/0/1"));
    auto* action = w.findChild<QAction*>(QStringLiteral("timberFrameAction"));
    QVERIFY(action);

    // 1. A brace X1 - X3 on Y1 (1,820), the 24 mm board, X4 a line with no column of its own.
    w.setSelection({frame});
    bool seen = false;
    whenDialog(QStringLiteral("timberFrameDialog"), [&](QDialog* dialog) {
      auto* braces = dialog->findChild<QTableWidget*>(QStringLiteral("timberBraces"));
      auto* add = dialog->findChild<QPushButton*>(QStringLiteral("timberAddBrace"));
      auto* board = dialog->findChild<QComboBox*>(QStringLiteral("timberFloorSheathing"));
      auto* secondary = dialog->findChild<QLineEdit*>(QStringLiteral("timberSecondaryAxes"));
      auto* preview = dialog->findChild<QPushButton*>(QStringLiteral("timberPreview"));
      if (!braces || !add || !board || !secondary || !preview) {
        dialog->reject();
        return;
      }
      seen = braces->rowCount() == 0 && board->currentData().toString() == QStringLiteral("PLYWOOD-28") && secondary->text().isEmpty();
      add->click();
      const int values[] = {1, 0, 0, 2, 0};
      for (int c = 0; c < 5; ++c) qobject_cast<QSpinBox*>(braces->cellWidget(0, c))->setValue(values[c]);
      board->setCurrentIndex(board->findData(QStringLiteral("PLYWOOD-24")));
      secondary->setText(QStringLiteral("X4"));
      preview->click();
    });
    action->trigger();
    QVERIFY2(seen, qPrintable(boxes));
    QVERIFY2(w.hasPendingProposal(), qPrintable(w.lastError() + boxes));
    w.applyProposal();
    QVERIFY2(!w.hasPendingProposal(), qPrintable(w.lastError()));
    QCOMPARE(inputs().at("braces").size(), std::size_t(1));
    QCOMPARE(inputs().at("sections").at("floor_sheathing").get<std::string>(), std::string("PLYWOOD-24"));
    QCOMPARE(inputs().at("secondary_axes").at("x"), json::array({"X4"}));
    QVERIFY(!has("column/1/0/1"));      // between the brace's ends
    QVERIFY(has("stud/1/p/1/0/0"));
    QVERIFY(has("column/1/0/2"));       // its second-storey part stays
    QVERIFY(!has("column/3/0/1"));      // X4: no column of its own
    QVERIFY(has("column/2/0/1"));

    // 2. Reopened, it shows what is stored; the brace taken away and the line emptied, the columns come back.
    w.setSelection({frame});
    seen = false;
    whenDialog(QStringLiteral("timberFrameDialog"), [&](QDialog* dialog) {
      auto* braces = dialog->findChild<QTableWidget*>(QStringLiteral("timberBraces"));
      auto* board = dialog->findChild<QComboBox*>(QStringLiteral("timberFloorSheathing"));
      auto* secondary = dialog->findChild<QLineEdit*>(QStringLiteral("timberSecondaryAxes"));
      seen = braces->rowCount() == 1 && qobject_cast<QSpinBox*>(braces->cellWidget(0, 3))->value() == 2 &&
             board->currentData().toString() == QStringLiteral("PLYWOOD-24") && secondary->text() == QStringLiteral("X4");
      braces->setCurrentCell(0, 0);
      dialog->findChild<QPushButton*>(QStringLiteral("timberRemoveBrace"))->click();
      secondary->clear();
      dialog->findChild<QPushButton*>(QStringLiteral("timberPreview"))->click();
    });
    action->trigger();
    QVERIFY2(seen, qPrintable(boxes));
    QVERIFY2(w.hasPendingProposal(), qPrintable(w.lastError() + boxes));
    w.applyProposal();
    QVERIFY(inputs().at("braces").empty());
    QVERIFY(!inputs().contains("secondary_axes"));
    QVERIFY(has("column/1/0/1"));
    QVERIFY(has("column/3/0/1"));
    QVERIFY2(boxes.isEmpty(), qPrintable(boxes));
    w.close();
  }
};

QTEST_MAIN(GridFrameGui)
#include "test_gridframe_gui.moc"
