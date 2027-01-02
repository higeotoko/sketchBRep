// Lane sameid1 (docs/lanes/sameid1.md): sills more than the foundation made from picked ones has: told on the screen, added from there.
#include <QtTest/QtTest>
#include <QPushButton>
#include <QStandardPaths>
#include <nlohmann/json.hpp>
#include "AiBridge.h"
#include "MainWindow.h"
#include "sbr/ConstructionFoundation.h"
#include "sbr/doc/Modeler.h"
using namespace sbr;
using json = nlohmann::json;

namespace {
json run(app::MainWindow& w, const std::string& command, json args = json::object()) {
  const json r = json::parse(w.aiBridge()->execute(json{{"command", command}, {"args", args}}.dump()));
  if (!r.value("ok", false)) qWarning("%s: %s", command.c_str(), r.dump().substr(0, 600).c_str());
  return r.value("result", json::object());
}
json apply(app::MainWindow& w, const std::string& command, json args) {
  args["preview"] = false;
  args["expected_revision"] = w.modeler().history().revision();
  return run(w, command, args);
}
}  // namespace

class SameId1Gui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void aSillMoreThanTheFoundation() {
    app::MainWindow w;
    w.resize(1600, 950);
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto* chip = w.findChild<QPushButton*>(QStringLiteral("foundationSillsChip"));
    QVERIFY(chip && chip->isHidden());
    const std::string frame = apply(w, "generate_frame", {{"inputs", {{"x_bays", 6}, {"y_bays", 4}, {"storeys", 1}}}}).at("frame");
    json sills = json::array();
    for (const auto& id : w.modeler().document().subtree(frame)) {
      const auto* o = w.modeler().document().find(id);
      if (const auto k = o->attributes.find("kind"); k != o->attributes.end() && k->second == "sill") sills.push_back(id);
    }
    apply(w, "generate_foundation", {{"inputs", {{"sources", sills}}}});
    QTest::qWait(1500);
    QVERIFY(chip->isHidden());
    apply(w, "generate_frame", {{"replace", frame}, {"inputs", {{"interior_sills", {{{"from", {3, 0}}, {"to", {3, 4}}}}}}}});
    QTRY_VERIFY_WITH_TIMEOUT(!chip->isHidden(), 5000);
    QVERIFY(chip->toolTip().contains(QStringLiteral("本増えました")));
    // Pressed: a preview with them added; kept as one step.
    const auto steps = w.modeler().history().undoCount();
    chip->click();
    QTRY_VERIFY_WITH_TIMEOUT(w.hasPendingProposal(), 20000);
    w.applyProposal();
    QCOMPARE(w.modeler().history().undoCount(), steps + 1);
    QVERIFY(construction::foundationSillsAdded(w.modeler().document()).empty());
    QTRY_VERIFY_WITH_TIMEOUT(chip->isHidden(), 5000);
  }
};

QTEST_MAIN(SameId1Gui)
#include "test_sameid1_gui.moc"
