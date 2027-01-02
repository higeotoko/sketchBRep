// docs/lanes/rooflayers.md (A8-6・A3-4): the roof's 屋根の構成 is chosen in its properties, and a ceiling's insulation
// position (天井断熱 / 桁上断熱) in the insulation dialog: the same Modeler calls as the AI's set_roof_type / set_insulation.
#include <QtTest/QtTest>
#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QDateTime>
#include <QDialog>
#include <QDoubleSpinBox>
#include <QLabel>
#include <QLineEdit>
#include <QStandardPaths>
#include <QTimer>
#include <nlohmann/json.hpp>
#include <QImage>
#include <QPainter>
#include <algorithm>
#include "GuiWindow.h"
#include "DrawingExport.h"
#include "MainWindow.h"
#include "sbr/doc/Schedules.h"
#include "sbr/RoofTypes.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/RoofLayers.h"
using namespace sbr;
using json = nlohmann::json;
class RoofLayersGui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }
  void roofBuildUpAndBeamTopInsulation() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    QVERIFY(m.setLevels({{"", "1FL", 0}}));
    api::CommandApi api{m};
    const auto ok = [&api](const std::string& command, const json& args) {
      const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
      if (!r.value("ok", false)) qWarning("%s", r.dump().c_str());
      return r.value("result", json());
    };
    ok("create_wall", {{"points", {{0, -3000}, {6000, -3000}, {6000, 1000}, {0, 1000}, {0, -3000}}}, {"type", "exterior_siding"},
                       {"height", 2700}});
    const std::string roof = ok("create_roof", {{"outline", {{-450, -3450}, {6450, -3450}, {6450, 1450}, {-450, 1450}}},
                                                {"kind", "gable"}, {"height", 2700}})["id"];
    const std::string room = ok("create_room", {{"at", {3000, -1000}}, {"name", "居間"}})["id"];
    ok("set_room_finish", {{"id", room}, {"ceiling_height", 2400}});
    const json made = ok("make_ceilings", json::object());
    QVERIFY(!made["ids"].empty());
    const std::string ceiling = made["ids"][0];

    // The roof's properties: 屋根の構成 -> 粘土瓦; the layers listed; one undo step.
    w.setSelection({roof});
    QApplication::processEvents();
    auto* buildUp = w.findChild<QComboBox*>(QStringLiteral("roofBuildUp"));
    QVERIFY(buildUp);
    QCOMPARE(buildUp->currentIndex(), 0);
    const auto steps = m.history().undoCount();
    buildUp->setCurrentIndex(buildUp->findData(QStringLiteral("clay_tile")));
    emit buildUp->activated(buildUp->currentIndex());
    QTRY_VERIFY(doc::roofTypeOf(*m.document().find(roof)) == construction::roofType("clay_tile"));
    QCOMPARE(m.history().undoCount(), steps + 1);
    w.setSelection({roof});
    QApplication::processEvents();
    auto* layers = w.findChild<QLabel*>(QStringLiteral("roofLayers"));
    QVERIFY(layers);
    QVERIFY2(layers->text().contains(QStringLiteral("瓦桟木")), qPrintable(layers->text()));

    // The ceiling's insulation dialog: 桁の上（桁上断熱） makes the placement 外張り.
    w.setSelection({ceiling});
    QApplication::processEvents();
    bool seen = false;
    sbr::test::whenWindow(0, &w, [&seen] {
      auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
      if (!dialog) return;
      auto* material = dialog->findChild<QLineEdit*>(QStringLiteral("insulationMaterial"));
      auto* thickness = dialog->findChild<QDoubleSpinBox*>(QStringLiteral("insulationThickness"));
      auto* conductivity = dialog->findChild<QDoubleSpinBox*>(QStringLiteral("insulationConductivity"));
      auto* placement = dialog->findChild<QComboBox*>(QStringLiteral("insulationPlacement"));
      auto* position = dialog->findChild<QComboBox*>(QStringLiteral("insulationPosition"));
      auto* source = dialog->findChild<QLineEdit*>(QStringLiteral("insulationSource"));
      if (!material || !thickness || !conductivity || !placement || !position || !source) return dialog->reject();
      seen = true;
      material->setText(QStringLiteral("押出法ポリスチレンフォーム 3種"));
      thickness->setValue(100);
      conductivity->setValue(0.022);
      position->setCurrentIndex(position->findData(QStringLiteral("beam_top")));
      emit position->activated(position->currentIndex());
      source->setText(QStringLiteral("架空のカタログ"));
      if (placement->currentData().toString() != QStringLiteral("outside")) return dialog->reject();
      dialog->accept();
    });
    w.showInsulationDialog();
    QVERIFY(seen);
    QCOMPARE(QString::fromStdString(doc::ceilingInsulationPosition(*m.document().find(ceiling))), QStringLiteral("beam_top"));
    const json given = json::parse(m.document().find(ceiling)->attributes.at("insulation"));
    QCOMPARE(QString::fromStdString(given.value("placement", std::string())), QStringLiteral("outside"));
    // A roof selected: no position to choose (it is for ceilings). The answer is queued after the selection has
    // settled, so it runs inside the dialog's own loop.
    bool position = true;
    w.setSelection({roof});
    QApplication::processEvents();
    sbr::test::whenWindow(0, &w, [&position] {
      if (auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget())) {
        position = dialog->findChild<QComboBox*>(QStringLiteral("insulationPosition")) != nullptr;
        dialog->reject();
      }
    });
    w.showInsulationDialog();
    QVERIFY(!position);

    // The eave detail (1:20, A3) as the drawing set lays it out: the roof's layers, the 桁上 band and the table.
    // SBR_ROOFLAYERS_PNG: where to save its picture (to look at; the test only checks it was drawn).
    const auto set = doc::drawingSet(m.document(), {});
    QVERIFY(set.ok());
    const auto at = std::find(set->names.begin(), set->names.end(), std::string("構造詳細図（外壁・軒先の断面）"));
    QVERIFY(at != set->names.end());
    QImage image(4960, 3508, QImage::Format_RGB32);  // A3 at 300 dpi
    image.fill(Qt::white);
    {
      QPainter painter(&image);
      painter.setRenderHint(QPainter::Antialiasing);
      app::renderSheet(painter, set->sheets[static_cast<std::size_t>(at - set->names.begin())], QRectF(0, 0, image.width(), image.height()));
    }
    const QByteArray where = qgetenv("SBR_ROOFLAYERS_PNG");
    if (!where.isEmpty()) QVERIFY(image.save(QString::fromLocal8Bit(where)));
    // The table of the build-ups, wherever the set put it (beside the drawing or on a sheet of its own): _table.png.
    if (!where.isEmpty())
      for (std::size_t i = 0; i < set->names.size(); ++i) {
        if (set->names[i].find("外壁・屋根の構成") == std::string::npos) continue;
        QImage table(4960, 3508, QImage::Format_RGB32);
        table.fill(Qt::white);
        QPainter painter(&table);
        app::renderSheet(painter, set->sheets[i], QRectF(0, 0, table.width(), table.height()));
        painter.end();
        QVERIFY(table.save(QString::fromLocal8Bit(where).replace(QStringLiteral(".png"), QStringLiteral("_table%1.png").arg(i))));
      }
  }
};
// docs/204: the window's AI bridge gets a name of its own, so the person's open app never gets this test's traffic.
namespace {
const bool kOwnBridgeName = [] {
  qputenv("SBR_AI_BRIDGE_NAME", QByteArray("sketchbrep-ai-test-rooflayers-") +
                                    QByteArray::number(static_cast<qint64>(QDateTime::currentMSecsSinceEpoch())));
  return true;
}();
}  // namespace

QTEST_MAIN(RoofLayersGui)
#include "test_roof_layers_gui.moc"
