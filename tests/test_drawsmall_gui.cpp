// docs/lanes/drawsmall.md on the screen.
// - A2-2: the 空気の流れ arrows on the drawing preview are dragged with the mouse (kept with the project, Ctrl+Z).
// - A6-2: File > 図面のペン（断熱ライン） sets the 断熱ライン's colour and width (one undo step), drawn so on the preview.
#include <QtTest/QtTest>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QImage>
#include <QLabel>
#include <QPainter>
#include <QLineEdit>
#include <QPushButton>
#include <QStandardPaths>
#include <nlohmann/json.hpp>
#include "DrawingExport.h"
#include "MainWindow.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/DrawingStyle.h"
#include "sbr/doc/Schedules.h"
using namespace sbr;
using json = nlohmann::json;

namespace {
// The two rooms (居間, a 居室, and 洗面) of an 8000 x 6000 storey, the supply vent, the undercut and the exhaust fan;
// the outer walls insulated.
void makeHouse(doc::Modeler& m) {
  QVERIFY(m.setLevels({{"", "1FL", 0}, {"", "2FL", 3000}}));
  api::CommandApi api{m};
  const auto ok = [&api](const std::string& command, const json& args) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    if (!r.value("ok", false)) qWarning("%s", r.dump().c_str());
    return r.value("result", json());
  };
  const json walls = ok("create_wall", {{"points", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}, {0, 0}}}, {"thickness", 200}, {"height", 3000}})["ids"];
  ok("create_wall", {{"points", {{4000, 0}, {4000, 6000}}}, {"thickness", 100}, {"height", 3000}});
  const std::string living = ok("create_room", {{"at", {2000, 3000}}, {"name", "居間"}})["id"];
  ok("create_room", {{"at", {6000, 3000}}, {"name", "洗面"}});
  ok("set_room_daylight", {{"id", living}, {"kind", "dwelling"}});
  ok("place_device", {{"kind", "supply_vent"}, {"position", {200, 3000, 2100}}, {"airflow", {1, 0}}});
  ok("place_device", {{"kind", "exhaust_fan"}, {"position", {7800, 3000, 2100}}, {"airflow", {1, 0}}});
  ok("place_device", {{"kind", "undercut"}, {"position", {4000, 3000, 300}}, {"airflow", {1, 0}}});
  ok("set_insulation", {{"ids", walls}, {"material", "グラスウール 16K"}, {"thickness_mm", 100}, {"conductivity", 0.038},
                        {"placement", "fill"}, {"source", "架空のカタログ"}});
}
}  // namespace

class DrawSmallGui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void airflowArrowDraggedOnPreview() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    makeHouse(m);
    app::DrawingDialog dialog(m.document(), &w);
    dialog.setLabelMover([&](const std::string& key, std::optional<std::pair<double, double>> offset) {
      return m.setLabelPlacement(key, offset);
    });
    dialog.resize(1100, 720);
    dialog.show();
    QVERIFY(QTest::qWaitForWindowExposed(&dialog));
    dialog.refreshNow();
    QVERIFY2(dialog.sheet().has_value(), qPrintable(dialog.lastError()));
    std::string key;
    gp_Vec2d beforeOffset;
    int arrows = 0;
    for (const draw::Item& i : dialog.sheet()->items)
      if (i.labelKey.find("|airflow|") != std::string::npos) {
        ++arrows;
        if (key.empty() && i.labelKey.find("居間") != std::string::npos) {
          key = i.labelKey;
          beforeOffset = gp_Vec2d(i.labelAnchor, i.points.front());
        }
      }
    QCOMPARE(arrows, 2);  // 居間 and 洗面
    QVERIFY(!key.empty());
    // The preview says the arrows can be moved.
    auto* notes = dialog.findChild<QLabel*>(QStringLiteral("drawingNotes"));
    if (notes) QVERIFY2(notes->text().contains(QStringLiteral("空気の流れの矢印")), qPrintable(notes->text()));
    auto* preview = dialog.findChild<QLabel*>(QStringLiteral("drawingPreview"));
    QVERIFY(preview);
    // SBR_AIRFLOW_PNG: where to save the sheet's picture (to look at the arrows).
    if (const QByteArray where = qgetenv("SBR_AIRFLOW_PNG"); !where.isEmpty()) {
      QImage image(2400, 1697, QImage::Format_RGB32);
      image.fill(Qt::white);
      QPainter painter(&image);
      app::renderSheet(painter, *dialog.sheet(), QRectF(0, 0, image.width(), image.height()));
      painter.end();
      QVERIFY(image.save(QString::fromLocal8Bit(where)));
    }
    const auto at = dialog.labelOnPreview(key);
    QVERIFY(at.has_value());
    const QPoint from = at->toPoint(), to = from + QPoint(0, -30);  // up on the screen
    QTest::mousePress(preview, Qt::LeftButton, {}, from);
    QTest::mouseMove(preview, from + QPoint(0, -15));
    QTest::mouseMove(preview, to);
    QTest::mouseRelease(preview, Qt::LeftButton, {}, to);
    QVERIFY(doc::labelPlacementsOf(m.document()).count(key));
    gp_Vec2d afterOffset;
    for (const draw::Item& i : dialog.sheet()->items)
      if (i.labelKey == key) afterOffset = gp_Vec2d(i.labelAnchor, i.points.front());
    QVERIFY2(afterOffset.Y() > beforeOffset.Y() + 1, qPrintable(QStringLiteral("%1 -> %2").arg(beforeOffset.Y()).arg(afterOffset.Y())));
    QVERIFY(std::abs(afterOffset.X() - beforeOffset.X()) < 0.5 * dialog.sheet()->scale);
    QVERIFY(m.undo());
    QVERIFY(doc::labelPlacementsOf(m.document()).empty());
  }

  void insulationLinePenFromTheFileMenu() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    makeHouse(m);
    auto* action = w.findChild<QAction*>(QStringLiteral("drawingPenAction"));
    QVERIFY(action);
    const auto steps = m.history().undoCount();
    bool seen = false;
    QTimer poll;
    poll.setInterval(20);
    connect(&poll, &QTimer::timeout, &w, [&seen, &poll] {
      auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
      if (!dialog || dialog->objectName() != QStringLiteral("drawingPenDialog")) return;
      poll.stop();
      auto* color = dialog->findChild<QLineEdit*>(QStringLiteral("drawingPenColor"));
      auto* width = dialog->findChild<QDoubleSpinBox*>(QStringLiteral("drawingPenWidth"));
      auto* buttons = dialog->findChild<QDialogButtonBox*>();
      if (!color || !width || !buttons) {
        dialog->reject();
        return;
      }
      seen = color->text() == QStringLiteral("#0000FF") && std::abs(width->value() - 1.0) < 1e-9;
      color->setText(QStringLiteral("#12"));  // not a colour: OK cannot be pressed
      seen = seen && !buttons->button(QDialogButtonBox::Ok)->isEnabled();
      color->setText(QStringLiteral("#E60012"));
      width->setValue(0.7);
      seen = seen && buttons->button(QDialogButtonBox::Ok)->isEnabled();
      buttons->button(QDialogButtonBox::Ok)->click();
    });
    poll.start();
    action->trigger();
    QVERIFY(seen);
    QCOMPARE(m.history().undoCount(), steps + 1);
    QCOMPARE(doc::insulationLinePen(m.document()).rgb, 0xE60012);
    QCOMPARE(doc::insulationLinePen(m.document()).width, 0.7);
    // The insulation plan on the screen's preview: the line in that pen.
    draw::ViewSpec spec = draw::planView(1100.0);
    spec.depth = 1500.0;
    spec.insulation = true;
    spec.fill = false;
    const auto view = draw::makeView(m.document(), spec);
    QVERIFY(view.ok());
    draw::SheetSpec sheetSpec;
    sheetSpec.scale = 50;
    const auto sheet = draw::layoutSheet(*view, sheetSpec);
    QVERIFY(sheet.ok());
    QImage image(1600, 1131, QImage::Format_RGB32);
    image.fill(Qt::white);
    {
      QPainter painter(&image);
      app::renderSheet(painter, *sheet, QRectF(0, 0, image.width(), image.height()));
    }
    int red = 0;
    for (int y = 0; y < image.height(); y += 2)
      for (int x = 0; x < image.width(); x += 2) {
        const QColor c = image.pixelColor(x, y);
        red += c.red() > 200 && c.green() < 60 && c.blue() < 60;
      }
    QVERIFY2(red > 200, qPrintable(QString::number(red)));
    const QByteArray where = qgetenv("SBR_INSULATION_LINE_PNG");
    if (!where.isEmpty()) QVERIFY(image.save(QString::fromLocal8Bit(where)));
    // SBR_INSULATION_SECTION_PNG: a section through the house with a gable roof insulated too (to look at the line).
    if (const QByteArray where = qgetenv("SBR_INSULATION_SECTION_PNG"); !where.isEmpty()) {
      api::CommandApi api{m};
      const json roof = json::parse(api.execute(json{{"command", "create_roof"},
                                                     {"args", {{"outline", {{-500, -500}, {8500, -500}, {8500, 6500}, {-500, 6500}}},
                                                               {"kind", "gable"}, {"height", 3000}}}}.dump()));
      const std::string id = roof["result"]["id"];
      api.execute(json{{"command", "set_insulation"},
                       {"args", {{"ids", {id}}, {"material", "フェノールフォーム"}, {"thickness_mm", 60}, {"placement", "outside"},
                                 {"source", "架空のカタログ"}}}}.dump());
      draw::ViewSpec cut = draw::sectionView(gp_Pnt(2000, 3000, 0), gp_Dir(1, 0, 0));
      cut.insulation = true;
      cut.fill = false;
      const auto sectionView = draw::makeView(m.document(), cut);
      QVERIFY(sectionView.ok());
      const auto laid = draw::layoutSheet(*sectionView, sheetSpec);
      QVERIFY(laid.ok());
      QImage picture(1600, 1131, QImage::Format_RGB32);
      picture.fill(Qt::white);
      QPainter painter(&picture);
      app::renderSheet(painter, *laid, QRectF(0, 0, picture.width(), picture.height()));
      painter.end();
      QVERIFY(picture.save(QString::fromLocal8Bit(where)));
    }
    while (m.history().undoCount() > steps) QVERIFY(m.undo());
    QCOMPARE(doc::insulationLinePen(m.document()).rgb, doc::kInsulationLineRgb);
  }
};

QTEST_MAIN(DrawSmallGui)
#include "test_drawsmall_gui.moc"
