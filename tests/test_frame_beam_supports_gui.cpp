// Lane struct3 (A1-15, docs/lanes/struct3.md): the timber frame dialog shows and changes where the beams are joined
// (梁の継手（支えの芯から）, beam_joint_offset_mm), whether a long floor / roof beam with nowhere to be joined gets a
// column or a 受け梁 (beam_supports), and the columns the designer adds (columns). The preview says how many supports
// were added; the joint marks move on regeneration.
#include <QtTest/QtTest>
#include <QAction>
#include <QCheckBox>
#include <QDialog>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QSpinBox>
#include <QStandardPaths>
#include <QTableWidget>
#include <cmath>
#include <functional>
#include <nlohmann/json.hpp>
#include "MainWindow.h"
#include "sbr/api/CommandApi.h"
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
void failOnMessageBoxes(QString* said, QObject* until) {
  auto* timer = new QTimer(until);
  QObject::connect(timer, &QTimer::timeout, [said] {
    if (auto* box = qobject_cast<QMessageBox*>(QApplication::activeModalWidget())) {
      *said += box->windowTitle() + QStringLiteral(": ") + box->text() + QStringLiteral("\n");
      box->reject();
    }
  });
  timer->start(200);
}
}  // namespace

class FrameBeamSupportsGui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }
  void dialogSetsTheBeamJointsAndSupports() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    QString boxes;
    failOnMessageBoxes(&boxes, &w);
    // lane floorfound (D-17): the old layout of the second floor's beams (a beam on every line), whose supports this is about
    const auto made = m.generateFrame(
        R"({"inputs":{"x_bays":8,"y_bays":8,"roof":"gable","ridge_axis":"x","floor_beams":"grid","interior_sills":[{"from":[0,4],"to":[8,4]}]}})");
    QVERIFY2(made, made.error().c_str());
    const std::string frame = json::parse(*made).at("frame");
    const auto inputs = [&] {
      return json::parse(std::get<doc::GroupNode>(m.document().find(frame)->recipe.base).constructionFrame).at("inputs");
    };
    const auto jointY = [&](const std::string& member) {
      std::vector<double> out;
      for (const auto& o : m.document().objects())
        if (o.attributes.count("frame_key") && o.attributes.at("frame_key").rfind(member + "/joint/", 0) == 0) {
          const auto b = m.document().worldBounds(o);
          out.push_back(std::round((b.CornerMin().Y() + b.CornerMax().Y()) / 2));
        }
      return out;
    };
    const auto supports = [&] {
      int n = 0;
      for (const auto& o : m.document().objects()) n += o.attributes.count("beam_support");
      return n;
    };
    QCOMPARE(jointY("floor/2/beam/5"), std::vector<double>{3790});
    QCOMPARE(supports(), 14);
    auto* action = w.findChild<QAction*>(QStringLiteral("timberFrameAction"));
    QVERIFY(action);

    // 1. The dialog shows the defaults; the joints go 300 past their supports, and a column is added at X3Y3.
    w.setSelection({frame});
    bool seen = false;
    whenDialog(QStringLiteral("timberFrameDialog"), [&](QDialog* dialog) {
      auto* offset = dialog->findChild<QSpinBox*>(QStringLiteral("timberBeamJointOffset"));
      auto* auto_ = dialog->findChild<QCheckBox*>(QStringLiteral("timberBeamSupports"));
      auto* columns = dialog->findChild<QTableWidget*>(QStringLiteral("timberColumns"));
      auto* add = dialog->findChild<QPushButton*>(QStringLiteral("timberAddColumn"));
      auto* preview = dialog->findChild<QPushButton*>(QStringLiteral("timberPreview"));
      if (!offset || !auto_ || !columns || !add || !preview) {
        dialog->reject();
        return;
      }
      seen = offset->value() == 150 && auto_->isChecked() && columns->rowCount() == 0;
      offset->setValue(300);
      add->click();
      seen = seen && columns->rowCount() == 1;
      qobject_cast<QSpinBox*>(columns->cellWidget(0, 0))->setValue(2);
      qobject_cast<QSpinBox*>(columns->cellWidget(0, 1))->setValue(2);
      preview->click();
    });
    action->trigger();
    QVERIFY2(seen, qPrintable(boxes));
    QVERIFY2(w.hasPendingProposal(), qPrintable(w.lastError() + boxes));
    auto* summary = w.findChild<QLabel*>(QStringLiteral("proposalSummary"));
    QVERIFY(summary);
    QVERIFY2(summary->text().contains(QStringLiteral("梁を継ぐための柱・受け梁を 14 本足しました")), qPrintable(summary->text()));
    w.applyProposal();
    QVERIFY2(!w.hasPendingProposal(), qPrintable(w.lastError()));
    QCOMPARE(inputs().at("beam_joint_offset_mm").get<int>(), 300);
    QCOMPARE(inputs().at("beam_supports").get<std::string>(), std::string("auto"));
    QCOMPARE(inputs().at("columns"), json::parse("[[2,2]]"));
    QCOMPARE(jointY("floor/2/beam/5"), std::vector<double>{3940});

    // 2. Reopened, it shows what is stored; unticked, the supports go and the beams are joined at the stock length.
    w.setSelection({frame});
    seen = false;
    whenDialog(QStringLiteral("timberFrameDialog"), [&](QDialog* dialog) {
      auto* offset = dialog->findChild<QSpinBox*>(QStringLiteral("timberBeamJointOffset"));
      auto* auto_ = dialog->findChild<QCheckBox*>(QStringLiteral("timberBeamSupports"));
      auto* columns = dialog->findChild<QTableWidget*>(QStringLiteral("timberColumns"));
      auto* preview = dialog->findChild<QPushButton*>(QStringLiteral("timberPreview"));
      seen = offset->value() == 300 && auto_->isChecked() && columns->rowCount() == 1 &&
             qobject_cast<QSpinBox*>(columns->cellWidget(0, 0))->value() == 2;
      auto_->setChecked(false);
      preview->click();
    });
    action->trigger();
    QVERIFY2(seen, qPrintable(boxes));
    QVERIFY2(w.hasPendingProposal(), qPrintable(w.lastError() + boxes));
    w.applyProposal();
    QCOMPARE(inputs().at("beam_supports").get<std::string>(), std::string("none"));
    QCOMPARE(supports(), 0);
    QCOMPARE(jointY("floor/2/beam/5"), std::vector<double>{4000});
    QVERIFY2(boxes.isEmpty(), qPrintable(boxes));
    w.close();
  }
  // Lane framefix1: the hole over a stair ends at the stair; unticked, it goes to the grid lines.
  void dialogChoosesWhereTheHoleOverAStairEnds() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    QString boxes;
    failOnMessageBoxes(&boxes, &w);
    json first = json::parse(R"({"inputs":{"x_bays":8,"y_bays":8,"roof":"gable","ridge_axis":"x"}})");
    auto made = m.generateFrame(first.dump());
    QVERIFY2(made, made.error().c_str());
    double fl1 = 0, fl2 = 0;
    for (const auto& l : m.document().settings().levels) {
      if (l.name.find("1FL") != std::string::npos) fl1 = l.elevation;
      if (l.name.find("2FL") != std::string::npos) fl2 = l.elevation;
    }
    QVERIFY(fl2 > fl1 + 2000);
    api::CommandApi api(m);
    const json stair = json::parse(api.execute(json{{"command", "create_stair"},
                                                    {"args", {{"path", {{250, 1365}, {2980, 1365}}}, {"base", fl1}, {"rise", fl2 - fl1}, {"width", 780}}}}.dump()));
    QVERIFY2(stair.value("ok", false), stair.dump().c_str());
    first["replace"] = json::parse(*made).at("frame");
    made = m.generateFrame(first.dump());
    QVERIFY2(made, made.error().c_str());
    const std::string frame = json::parse(*made).at("frame");
    const auto edges = [&] {
      int n = 0;
      for (const auto& o : m.document().objects())
        if (const auto k = o.attributes.find("frame_key"); k != o.attributes.end() && k->second.find("/stair_edge/") != std::string::npos && k->second.find("/fitting") == std::string::npos) ++n;
      return n;
    };
    QCOMPARE(edges(), 1);
    auto* action = w.findChild<QAction*>(QStringLiteral("timberFrameAction"));
    QVERIFY(action);
    for (const bool ticked : {true, false}) {
      w.setSelection({frame});
      bool seen = false;
      whenDialog(QStringLiteral("timberFrameDialog"), [&](QDialog* dialog) {
        auto* edge = dialog->findChild<QCheckBox*>(QStringLiteral("timberStairEdge"));
        auto* preview = dialog->findChild<QPushButton*>(QStringLiteral("timberPreview"));
        if (!edge || !preview) {
          dialog->reject();
          return;
        }
        seen = edge->isChecked() == ticked;
        edge->setChecked(!ticked);
        preview->click();
      });
      action->trigger();
      QVERIFY2(seen, qPrintable(boxes));
      QVERIFY2(w.hasPendingProposal(), qPrintable(w.lastError() + boxes));
      w.applyProposal();
      QVERIFY2(!w.hasPendingProposal(), qPrintable(w.lastError()));
      QCOMPARE(edges(), ticked ? 0 : 1);
    }
    QVERIFY2(boxes.isEmpty(), qPrintable(boxes));
    w.close();
  }
};

QTEST_MAIN(FrameBeamSupportsGui)
#include "test_frame_beam_supports_gui.moc"
