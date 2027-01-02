// Lane smallfix10 (docs/lanes/smallfix10.md): in the timber frame dialog, made again with another 基礎パッキン, the
// 土台天端 and the levels above it move with it (「レベルも同じだけ動かす」), undone in one step.
#include <QtTest/QtTest>
#include <QAction>
#include <QCheckBox>
#include <QDialog>
#include <QDoubleSpinBox>
#include <QMessageBox>
#include <QPushButton>
#include <QStandardPaths>
#include <functional>
#include <nlohmann/json.hpp>
#include "MainWindow.h"
#include "sbr/api/CommandApi.h"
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
void closeBoxes(QString* said) {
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

class Smallfix10Gui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }
  void packingMovesTheLevels() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    api::CommandApi api{m};
    const json r = json::parse(api.execute(json{{"command", "generate_frame"},
                                                {"args", {{"inputs", {{"x_bays", 4}, {"y_bays", 3}, {"storeys", 1}}},
                                                          {"preview", false}, {"expected_revision", m.history().revision()}}}}
                                               .dump()));
    QVERIFY2(r.value("ok", false), r.dump().c_str());
    const std::string frame = r.at("result").at("frame");
    const std::string sill = r.at("result").at("levels").at("sill_top"), gl = r.at("result").at("levels").at("gl");
    const auto level = [&](const std::string& id) {
      for (const auto& l : m.levels())
        if (l.id == id) return l.elevation;
      return -1e9;
    };
    const double sillBefore = level(sill), glBefore = level(gl);
    QString boxes;
    closeBoxes(&boxes);
    bool seen = false;
    whenDialog(QStringLiteral("timberFrameDialog"), [&](QDialog* dialog) {
      auto* packing = dialog->findChild<QDoubleSpinBox*>(QStringLiteral("timberSillPacking"));
      auto* move = dialog->findChild<QCheckBox*>(QStringLiteral("timberMoveLevels"));
      auto* preview = dialog->findChild<QPushButton*>(QStringLiteral("timberPreview"));
      if (!packing || !move || !preview) return dialog->reject();
      seen = std::abs(packing->value() - 20) < 1e-6 && move->isEnabled() && move->isChecked();
      packing->setValue(35);
      preview->click();
    });
    w.setSelection({frame});
    w.findChild<QAction*>(QStringLiteral("timberFrameAction"))->trigger();
    QVERIFY2(seen, qPrintable(boxes));
    QVERIFY2(w.hasPendingProposal(), qPrintable(w.lastError() + boxes));
    w.applyProposal();
    QCOMPARE(level(sill), sillBefore + 15);
    QCOMPARE(level(gl), glBefore);
    QVERIFY(json::parse(api.execute(R"({"command":"undo","args":{}})")).value("ok", false));
    QCOMPARE(level(sill), sillBefore);
    QVERIFY2(boxes.isEmpty(), qPrintable(boxes));
  }
};
QTEST_MAIN(Smallfix10Gui)
#include "test_smallfix10_gui.moc"
