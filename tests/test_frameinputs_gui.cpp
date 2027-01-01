// Lane frameinputs (docs/lanes/frameinputs.md, 例題I 抜-1・2): the timber frame dialog's 基礎パッキンの厚さ, the
// foundation dialog starting from the frame's packing, and the frame pieces' own section kept as the frame's input
// (right click › 架構の部材の断面（作り直しても残す）...).
#include <QtTest/QtTest>
#include <QAction>
#include <QComboBox>
#include <QDialog>
#include <QDoubleSpinBox>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QStandardPaths>
#include <functional>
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

class FrameInputsGui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }
  // Lane outerdefault1: the outline's timbers at the columns' faces for a new frame; one made before without a value shows the lines.
  void outlinesTimbersStartAtTheFaces() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    QString boxes, shown;
    failOnMessageBoxes(&boxes);
    auto* action = w.findChild<QAction*>(QStringLiteral("timberFrameAction"));
    QVERIFY(action);
    const auto open = [&](bool make) {
      shown.clear();
      whenDialog(QStringLiteral("timberFrameDialog"), [&, make](QDialog* dialog) {
        if (auto* box = dialog->findChild<QComboBox*>(QStringLiteral("timberOuterBeams"))) shown = box->currentData().toString();
        auto* preview = dialog->findChild<QPushButton*>(QStringLiteral("timberPreview"));
        if (make && preview) preview->click();
        else dialog->reject();
      });
      w.setSelection({});
      action->trigger();
    };
    open(true);
    QCOMPARE(shown, QStringLiteral("column_face"));
    QVERIFY2(w.hasPendingProposal(), qPrintable(w.lastError() + boxes));
    w.applyProposal();
    bool found = false;
    for (const auto& o : m.document().objects()) {
      const auto* g = std::get_if<doc::GroupNode>(&o.recipe.base);
      if (!g || g->constructionFrame.empty()) continue;
      json manifest = json::parse(g->constructionFrame);
      QCOMPARE(manifest.at("inputs").value("outer_beams", std::string()), std::string("column_face"));
      manifest.at("inputs").erase("outer_beams");
      auto old = o;
      std::get<doc::GroupNode>(old.recipe.base).constructionFrame = manifest.dump();
      m.document().replace(old);
      found = true;
      break;
    }
    QVERIFY(found);
    open(false);
    QCOMPARE(shown, QStringLiteral("centre"));
  }
  void packingAndOwnSections() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    QString boxes;
    failOnMessageBoxes(&boxes);
    auto* action = w.findChild<QAction*>(QStringLiteral("timberFrameAction"));
    QVERIFY(action);

    // 1. A new frame with the packing 25: the 土台天端 is 25 above the planning 20's.
    bool seen = false;
    whenDialog(QStringLiteral("timberFrameDialog"), [&](QDialog* dialog) {
      auto* packing = dialog->findChild<QDoubleSpinBox*>(QStringLiteral("timberSillPacking"));
      auto* preview = dialog->findChild<QPushButton*>(QStringLiteral("timberPreview"));
      if (!packing || !preview) return dialog->reject();
      seen = std::abs(packing->value() - 20) < 1e-9;
      packing->setValue(25);
      preview->click();
    });
    w.setSelection({});
    action->trigger();
    QVERIFY2(seen, qPrintable(boxes));
    QVERIFY2(w.hasPendingProposal(), qPrintable(w.lastError() + boxes));
    w.applyProposal();
    std::string frame;
    for (const auto& o : m.document().objects())
      if (const auto* g = std::get_if<doc::GroupNode>(&o.recipe.base); g && !g->constructionFrame.empty()) frame = o.id;
    QVERIFY(!frame.empty());
    const auto manifest = [&] {
      return json::parse(std::get<doc::GroupNode>(m.document().find(frame)->recipe.base).constructionFrame);
    };
    QCOMPARE(manifest().at("inputs").at("sill_packing").get<double>(), 25.0);

    // 2. The foundation dialog (a new plan from this frame) starts from the frame's 25.
    seen = false;
    whenDialog(QStringLiteral("foundationDialog"), [&](QDialog* dialog) {
      auto* packing = dialog->findChild<QDoubleSpinBox*>(QStringLiteral("foundationPacking"));
      seen = packing && std::abs(packing->value() - 25) < 1e-6;
      dialog->reject();
    });
    w.setSelection({frame});
    auto* foundation = w.findChild<QAction*>(QStringLiteral("foundationAction"));
    QVERIFY(foundation);
    foundation->trigger();
    QVERIFY2(seen, qPrintable(boxes));

    // 3. One 桁 of its own section from the right-click dialog: kept as the frame's input.
    std::string beam, key;
    for (const auto& o : m.document().objects())
      if (o.attributes.count("frame_key") && o.attributes.count("kind") && o.attributes.at("kind") == "eave_beam" &&
          !o.attributes.count("display_only")) {
        beam = o.id;
        key = o.attributes.at("frame_key");
        break;
      }
    QVERIFY(!beam.empty());
    seen = false;
    whenDialog(QStringLiteral("frameMemberSectionDialog"), [&](QDialog* dialog) {
      auto* section = dialog->findChild<QComboBox*>(QStringLiteral("frameMemberSection"));
      auto* preview = dialog->findChild<QPushButton*>(QStringLiteral("frameMemberSectionPreview"));
      if (!section || !preview) return dialog->reject();
      const int index = section->findData(QStringLiteral("TIMBER-105x180"));
      seen = index > 0 && section->itemData(0).toString().isEmpty();
      section->setCurrentIndex(index);
      preview->click();
    });
    w.setSelection({beam});
    w.changeFrameMemberSections({beam});
    QVERIFY2(seen, qPrintable(boxes));
    QVERIFY2(w.hasPendingProposal(), qPrintable(w.lastError() + boxes));
    w.applyProposal();
    QCOMPARE(manifest().at("inputs").at("member_sections").at(key).get<std::string>(), std::string("TIMBER-105x180"));
    bool kept = false;
    for (const auto& o : m.document().objects())
      if (o.attributes.count("frame_key") && o.attributes.at("frame_key") == key)
        kept = o.attributes.count("section_override") && o.attributes.at("section_override") == "TIMBER-105x180";
    QVERIFY(kept);
    QVERIFY2(boxes.isEmpty(), qPrintable(boxes));
  }
};
QTEST_MAIN(FrameInputsGui)
#include "test_frameinputs_gui.moc"
