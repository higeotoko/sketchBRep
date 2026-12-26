// Lane fittings1 (docs/lanes/fittings1.md): the new kinds chosen on the screen, and a 雨戸・窓シャッター on a window: one undo step each.
#include <QtTest/QtTest>
#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QLabel>
#include <QStandardPaths>
#include <nlohmann/json.hpp>
#include "MainWindow.h"
#include "Tools.h"
using namespace sbr;
using json = nlohmann::json;
class Fittings1Gui : public QObject {
  Q_OBJECT
  static json fitting(doc::Modeler& m, const std::string& host) {
    const auto& at = m.document().find(host)->attributes;
    return at.count("opening_fittings") ? json::parse(at.at("opening_fittings")).begin().value() : json::object();
  }
  static void choose(QComboBox* box, const QString& text) {
    QVERIFY(box);
    const int at = box->findText(text);
    QVERIFY2(at >= 0, qPrintable(text));
    box->setCurrentIndex(at);
    emit box->activated(at);
  }
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }
  // The list beside the opening button: the size stays what it was, the kind is the one chosen.
  void chosenForTheNextOpening() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto* list = w.findChild<QComboBox*>(QStringLiteral("architectureOpeningFitting"));
    choose(list, QStringLiteral("引違い窓 1690×1170・腰 900"));
    choose(list, QStringLiteral("シャッター 巻き上げ（車庫など）"));
    const auto& s = w.openingTool().settings();
    QCOMPARE(s.width, 1690.0);
    QCOMPARE(s.height, 1170.0);
    QCOMPARE(s.sill, 0.0);
    QCOMPARE(json::parse(s.fitting).value("type", std::string()), std::string("shutter"));
    QVERIFY2(w.statusText().contains(QStringLiteral("シャッター")), qPrintable(w.statusText()));
  }
  void chosenInTheProperties() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    const auto walls = m.createWalls({gp_Pnt(0, 100, 0), gp_Pnt(6000, 100, 0)}, 200, 3000);
    QVERIFY(walls && walls->size() == 1);
    const auto host = m.placeOpenings(walls->front(), gp_Dir(0, -1, 0), 1, 1600, 1100, 900, std::nullopt);
    QVERIFY(host);
    QVERIFY(m.setOpeningFittings(*host, {1}, R"({"type":"sliding_double"})"));
    w.setSelection({*host});
    QApplication::processEvents();
    auto steps = m.history().undoCount();
    choose(w.findChild<QComboBox*>(QStringLiteral("openingCover1")), QStringLiteral("雨戸・戸袋 左"));
    QTRY_COMPARE(fitting(m, *host).value("cover_side", std::string()), std::string("left"));
    QCOMPARE(m.history().undoCount(), steps + 1);
    QApplication::processEvents();
    auto* wide = w.findChild<QDoubleSpinBox*>(QStringLiteral("opening_case_width_1"));
    QVERIFY(wide);
    QCOMPARE(wide->value(), 0.0);  // 未入力: no size of ours
    wide->setValue(900);
    emit wide->editingFinished();
    QTRY_COMPARE(fitting(m, *host).value("case_width", 0.0), 900.0);
    QApplication::processEvents();
    // Another sash from the list: the 雨戸 stays.
    choose(w.findChild<QComboBox*>(QStringLiteral("openingFitting1")), QStringLiteral("窓"));
    QTRY_COMPARE(fitting(m, *host).value("type", std::string()), std::string("window"));
    QCOMPARE(fitting(m, *host).value("cover", std::string()), std::string("amado"));
    QVERIFY(m.undo() && m.undo() && m.undo());
    QCOMPARE(m.history().undoCount(), steps);
    QCOMPARE(fitting(m, *host), (json{{"type", "sliding_double"}}));
    QApplication::processEvents();
    // 引込み戸 and its 上吊り; its pocket past the wall's end is said here.
    QVERIFY(m.moveOpening(*host, 1, gp_Vec(-1900, 0, 0)));
    QVERIFY(m.setOpeningMarks(*host, {1}, std::nullopt, "仮-123"));  // lane detailfix1: the window's product goes with the window, said on the screen
    choose(w.findChild<QComboBox*>(QStringLiteral("openingFitting1")), QStringLiteral("引込み戸"));
    QTRY_COMPARE(fitting(m, *host).value("type", std::string()), std::string("sliding_pocket"));
    QTRY_VERIFY2(w.statusText().contains(QStringLiteral("前の建具の値（品番）を外しました")), qPrintable(w.statusText()));
    QApplication::processEvents();
    auto* hung = w.findChild<QCheckBox*>(QStringLiteral("openingHung1"));
    QVERIFY(hung);
    hung->click();
    QTRY_COMPARE(fitting(m, *host).value("hung", std::string()), std::string("top"));
    QApplication::processEvents();
    choose(w.findChild<QComboBox*>(QStringLiteral("openingWay1")), QStringLiteral("左へ引く"));
    QTRY_COMPARE(fitting(m, *host).value("slide", std::string()), std::string("left"));
    QTRY_VERIFY(w.findChild<QLabel*>(QStringLiteral("openingExtrasNote1")));
    QVERIFY(w.findChild<QLabel*>(QStringLiteral("openingExtrasNote1"))->text().contains(QStringLiteral("壁の端")));
  }
};
QTEST_MAIN(Fittings1Gui)
#include "test_fittings1_gui.moc"
