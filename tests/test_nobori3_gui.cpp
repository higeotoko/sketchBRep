// Lane nobori3 (docs/406 その 22, docs/lanes/nobori3.md) on the screen: the 小屋伏図 of a frame with 登り梁 as one sheet or
// split into the 桁の高さ's and the 登り梁's, chosen in the drawing dialog's row 図面の描き方 (one undo step), as the AI's
// set_drawing_choices roof_framing_sheets does.
#include <QtTest/QtTest>
#include <QComboBox>
#include <QStandardPaths>
#include <nlohmann/json.hpp>
#include "DrawingExport.h"
#include "MainWindow.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/DrawingStyle.h"
using namespace sbr;
using json = nlohmann::json;
class Nobori3Gui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }
  void roofFramingSheetsFromTheDrawingDialog() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    app::DrawingDialog dialog(m.document(), &w, false);
    w.connectDrawingSettings(dialog);
    dialog.show();
    QVERIFY(QTest::qWaitForWindowExposed(&dialog));
    auto* sheets = dialog.findChild<QComboBox*>(QStringLiteral("drawingChoice_roof_framing_sheets"));
    QVERIFY(sheets);
    QVERIFY(sheets->isVisible());
    QCOMPARE(sheets->currentData().toString(), QStringLiteral("one"));
    QCOMPARE(sheets->count(), 2);
    const auto steps = m.history().undoCount();
    sheets->setCurrentIndex(sheets->findData(QStringLiteral("split")));
    QCOMPARE(m.history().undoCount(), steps + 1);
    QCOMPARE(doc::drawingChoices(m.document()).roofFramingSheets, std::string("split"));
    m.undo();
    QCOMPARE(doc::drawingChoices(m.document()).roofFramingSheets, std::string("one"));
    dialog.close();
  }
};
QTEST_MAIN(Nobori3Gui)
#include "test_nobori3_gui.moc"
