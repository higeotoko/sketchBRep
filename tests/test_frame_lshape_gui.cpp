// Lane lshape (C2-5, docs/lanes/lshape.md): the timber frame dialog makes an L-shaped first floor (1階の平面: L 字, the
// corner left out and how many bays), the same input first_floor the AI gives generate_frame; reopened, it shows the
// L stored; set back to 長方形, the frame is the rectangle again.
#include <QtTest/QtTest>
#include <QAction>
#include <QComboBox>
#include <QDialog>
#include <QMessageBox>
#include <QPushButton>
#include <QSpinBox>
#include <QStandardPaths>
#include <functional>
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

class FrameLShapeGui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }
  void dialogMakesAnLAndBack() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    QString boxes;
    failOnMessageBoxes(&boxes);
    const auto made = m.generateFrame(R"({"inputs":{"x_bays":8,"y_bays":6,"storeys":1}})");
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
    QVERIFY(has("column/8/6/1"));
    auto* action = w.findChild<QAction*>(QStringLiteral("timberFrameAction"));
    QVERIFY(action);

    // 1. 長方形 at first; choose L 字 with the right-top corner (X末尾・Y末尾) left out, 4 x 3 bays.
    w.setSelection({frame});
    bool seen = false;
    whenDialog(QStringLiteral("timberFrameDialog"), [&](QDialog* dialog) {
      auto* shape = dialog->findChild<QComboBox*>(QStringLiteral("timberPlanShape"));
      auto* corner = dialog->findChild<QComboBox*>(QStringLiteral("timberNotchCorner"));
      auto* nx = dialog->findChild<QSpinBox*>(QStringLiteral("timberNotchX"));
      auto* ny = dialog->findChild<QSpinBox*>(QStringLiteral("timberNotchY"));
      auto* preview = dialog->findChild<QPushButton*>(QStringLiteral("timberPreview"));
      if (!shape || !corner || !nx || !ny || !preview) {
        dialog->reject();
        return;
      }
      seen = shape->currentData().toString() == QStringLiteral("rect") && !corner->isEnabled();
      shape->setCurrentIndex(shape->findData(QStringLiteral("l")));
      seen = seen && corner->isEnabled();
      corner->setCurrentIndex(corner->findData(QStringLiteral("x1y1")));
      nx->setValue(4);
      ny->setValue(3);
      preview->click();
    });
    action->trigger();
    QVERIFY2(seen, qPrintable(boxes));
    QVERIFY2(w.hasPendingProposal(), qPrintable(w.lastError() + boxes));
    w.applyProposal();
    QVERIFY2(!w.hasPendingProposal(), qPrintable(w.lastError()));
    QCOMPARE(inputs().at("first_floor"), json::parse(R"({"outline":[[0,0],[8,0],[8,3],[4,3],[4,6],[0,6]]})"));
    QVERIFY(!has("column/8/6/1"));
    QVERIFY(has("column/4/3/1"));
    QVERIFY(has("roof/main/eaves/4,3-8,3"));

    // 2. Reopened, it shows the L; back to 長方形, the rectangle again.
    w.setSelection({frame});
    seen = false;
    whenDialog(QStringLiteral("timberFrameDialog"), [&](QDialog* dialog) {
      auto* shape = dialog->findChild<QComboBox*>(QStringLiteral("timberPlanShape"));
      auto* corner = dialog->findChild<QComboBox*>(QStringLiteral("timberNotchCorner"));
      auto* nx = dialog->findChild<QSpinBox*>(QStringLiteral("timberNotchX"));
      auto* ny = dialog->findChild<QSpinBox*>(QStringLiteral("timberNotchY"));
      auto* preview = dialog->findChild<QPushButton*>(QStringLiteral("timberPreview"));
      seen = shape->currentData().toString() == QStringLiteral("l") &&
             corner->currentData().toString() == QStringLiteral("x1y1") && nx->value() == 4 && ny->value() == 3;
      shape->setCurrentIndex(shape->findData(QStringLiteral("rect")));
      preview->click();
    });
    action->trigger();
    QVERIFY2(seen, qPrintable(boxes));
    QVERIFY2(w.hasPendingProposal(), qPrintable(w.lastError() + boxes));
    w.applyProposal();
    QVERIFY(!inputs().contains("first_floor"));
    QVERIFY(has("column/8/6/1"));
    QVERIFY2(boxes.isEmpty(), qPrintable(boxes));
    w.close();
  }
};

QTEST_MAIN(FrameLShapeGui)
#include "test_frame_lshape_gui.moc"
