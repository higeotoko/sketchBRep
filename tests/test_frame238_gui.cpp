// Lane frame238 (B, docs/lanes/frame238.md): the joint's form and fastening is chosen where the person looks: a joint
// mark (継手候補) selected shows 「継手の形・緊結」 in the properties with the rows of the table (checks.json joint_specs)
// that its member's role may take; a row that needs nothing more is chosen at once, one that needs a product waits for
// the product and its source before 決める. Each is one undo step.
#include <QtTest/QtTest>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QStandardPaths>
#include <nlohmann/json.hpp>
#include "MainWindow.h"
#include "sbr/FrameJoints.h"
#include "sbr/doc/Modeler.h"
using namespace sbr;
using json = nlohmann::json;

class Frame238Gui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void aJointMarkTakesItsMembersJointInTheProperties() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    QVERIFY(m.generateFrame(R"({"inputs":{"x_bays":6,"y_bays":4,"storeys":2,"stock_length":3000}})"));
    // A joint mark on a floor beam (床梁).
    std::string mark, key;
    for (const auto& j : m.document().objects()) {
      if (!j.attributes.count("kind") || j.attributes.at("kind") != "joint") continue;
      const auto* member = construction::jointMember(m.document(), j);
      if (member && member->attributes.at("kind") == "floor_beam") {
        mark = j.id;
        key = construction::memberJointKey(*member);
        break;
      }
    }
    QVERIFY(!mark.empty());
    w.setSelection({mark});
    QApplication::processEvents();
    auto* combo = w.findChild<QComboBox*>(QStringLiteral("frameJointSpec"));
    auto* product = w.findChild<QLineEdit*>(QStringLiteral("frameJointProduct"));
    auto* source = w.findChild<QLineEdit*>(QStringLiteral("frameJointSource"));
    auto* apply = w.findChild<QPushButton*>(QStringLiteral("frameJointApply"));
    QVERIFY(combo && product && source && apply);
    QVERIFY(combo->findData(QStringLiteral("cross_brace_hardware")) < 0);  // a 筋かい's row is not offered
    QVERIFY(combo->findData(QStringLiteral("butt_nailed_on_support")) < 0);  // nor the 根太・垂木's

    // A row that needs nothing more: chosen at once, for the mark's member.
    const int bolt = combo->findData(QStringLiteral("koshikake_kama_bolt"));
    QVERIFY(bolt > 0);
    combo->setCurrentIndex(bolt);
    emit combo->activated(bolt);
    QTRY_VERIFY(construction::frameJointsInput(m.document()).at("members").contains(key));
    QCOMPARE(construction::frameJointsInput(m.document()).at("members").at(key).at("spec").get<std::string>(),
             std::string("koshikake_kama_bolt"));

    // A row that needs the product and its source: 決める waits for both.
    w.setSelection({mark});
    QApplication::processEvents();
    combo = w.findChild<QComboBox*>(QStringLiteral("frameJointSpec"));
    product = w.findChild<QLineEdit*>(QStringLiteral("frameJointProduct"));
    source = w.findChild<QLineEdit*>(QStringLiteral("frameJointSource"));
    apply = w.findChild<QPushButton*>(QStringLiteral("frameJointApply"));
    QVERIFY(combo && product && source && apply);
    QCOMPARE(combo->currentData().toString(), QStringLiteral("koshikake_kama_bolt"));  // what it takes now
    const int hardware = combo->findData(QStringLiteral("hardware_product"));
    QVERIFY(hardware > 0);
    combo->setCurrentIndex(hardware);
    emit combo->activated(hardware);
    QApplication::processEvents();
    QVERIFY(!apply->isEnabled());
    product->setText(QStringLiteral("架空の継手金物 J"));
    QVERIFY(!apply->isEnabled());
    source->setText(QStringLiteral("架空のカタログ p.9"));
    QVERIFY(apply->isEnabled());
    apply->click();
    QTRY_COMPARE(QString::fromStdString(
                     construction::frameJointsInput(m.document()).at("members").at(key).value("product", std::string())),
                 QStringLiteral("架空の継手金物 J"));
    QVERIFY(m.undo());
    QCOMPARE(construction::frameJointsInput(m.document()).at("members").at(key).at("spec").get<std::string>(),
             std::string("koshikake_kama_bolt"));
    QVERIFY(m.undo());
    QVERIFY(!construction::frameJointsInput(m.document()).at("members").contains(key));
  }

  // base500: a column whose head stops short of the beam over it takes a 受け金物: 決める waits for what it carries too. One that reaches: no rows.
  void aShortColumnTakesASeat() {
    app::MainWindow w;
    auto& m = w.modeler();
    const auto made = [&](const char* role, gp_Pnt a, gp_Pnt b, double depth) {
      doc::Modeler::MemberSpec s;
      s.start = a, s.end = b, s.section.width = 120, s.section.depth = depth, s.role = role, s.materialClass = "timber";
      if (std::abs(a.Z() - b.Z()) < 1) s.up = gp::DZ(), s.anchor.up = 1;
      const auto r = m.createMember(s);
      return r ? *r : doc::ObjectId();
    };
    made("floor_beam", {0, 0, 3000}, {3640, 0, 3000}, 240);
    const auto reaches = made("column", {0, 0, 0}, {0, 0, 2760}, 120), stops = made("column", {1820, 0, 0}, {1820, 0, 2660}, 120);
    QVERIFY(!reaches.empty() && !stops.empty());
    w.setSelection({reaches});
    QApplication::processEvents();
    QVERIFY(!w.findChild<QComboBox*>(QStringLiteral("frameJointSpec")));
    w.setSelection({stops});
    QApplication::processEvents();
    auto* combo = w.findChild<QComboBox*>(QStringLiteral("frameJointSpec"));
    auto* product = w.findChild<QLineEdit*>(QStringLiteral("frameJointProduct"));
    auto* source = w.findChild<QLineEdit*>(QStringLiteral("frameJointSource"));
    auto* capacity = w.findChild<QDoubleSpinBox*>(QStringLiteral("frameJointCapacity"));
    auto* apply = w.findChild<QPushButton*>(QStringLiteral("frameJointApply"));
    auto* gap = w.findChild<QLabel*>(QStringLiteral("beamSeatGap"));
    QVERIFY(combo && product && source && capacity && apply && gap);
    QVERIFY(gap->text().contains(QStringLiteral("100 mm")));
    const int row = combo->findData(QStringLiteral("beam_seat_hardware"));
    QVERIFY(row > 0);
    combo->setCurrentIndex(row);
    emit combo->activated(row);
    product->setText(QStringLiteral("架空の受け金物 U"));
    source->setText(QStringLiteral("架空のカタログ p.3"));
    QVERIFY(!apply->isEnabled());
    capacity->setValue(12.5);
    QVERIFY(apply->isEnabled());
    apply->click();
    const std::string key = construction::memberJointKey(*m.document().find(stops));
    QTRY_VERIFY(construction::frameJointsInput(m.document()).at("members").contains(key));
    QCOMPARE(construction::frameJointsInput(m.document()).at("members").at(key).at("capacity_kn").get<double>(), 12.5);
    QVERIFY(m.undo());
    QVERIFY(!construction::frameJointsInput(m.document()).at("members").contains(key));
  }
};

QTEST_MAIN(Frame238Gui)
#include "test_frame238_gui.moc"
