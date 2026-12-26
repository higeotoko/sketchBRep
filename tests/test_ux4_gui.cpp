// docs/lanes/ux4.md (C9-1, docs/406 §7): the feel of the plan work.
//   段1 the status bar's coloured chips read in the light and the dark theme (they had a light background with the
//       theme's text colour: white on yellow in the dark theme).
//   段2 the plan's grid: the view bar's grid button (plan only) and the 表示 menu set 910 / 455 / any pitch (one undo
//       step, kept with the project); free points in the plan snap to its nodes; the AI changes the same setting.
//   段3 grid lines (通り芯) hidden under walls and posts: drawn over them in the plan, and snapped to there.
//   段4 the work axis: set by two clicks (origin, then a typed angle or a point) from the menu; red / green, the grid
//       and the rectangle follow it; the drawings and true north do not turn.
// Pictures for the owner: set SBR_UX4_CAPTURE to a folder and the tests save what they looked at there.
#include <QtTest/QtTest>
#include <QAction>
#include <QApplication>
#include <QMenu>
#include <QToolButton>
#include <QDir>
#include <QHash>
#include <QImage>
#include <QLabel>
#include <QLineEdit>
#include <QPalette>
#include <QStandardPaths>
#include <QStatusBar>
#include <QStyleHints>
#include <QStyleFactory>
#include <nlohmann/json.hpp>
#include "MainWindow.h"
#include "StatusBarStyle.h"
#include "Viewport.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/WorkGrid.h"
#include "sbr/doc/NativeFormat.h"
#include "sbr/doc/Recipe.h"
using namespace sbr;
using json = nlohmann::json;

namespace {
json run(api::CommandApi& api, const std::string& command, const json& args) {
  const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  if (!r.value("ok", false)) qWarning("%s", r.dump().c_str());
  return r.value("result", json());
}

// The two themes, set explicitly (the machine's own theme may be either).
QPalette themePalette(bool dark) {
  QPalette p;
  const QColor window = dark ? QColor(0x20, 0x20, 0x20) : QColor(0xf3, 0xf3, 0xf3);
  const QColor base = dark ? QColor(0x2b, 0x2b, 0x2b) : QColor(0xff, 0xff, 0xff);
  const QColor text = dark ? QColor(0xff, 0xff, 0xff) : QColor(0x00, 0x00, 0x00);
  for (const auto group : {QPalette::Active, QPalette::Inactive, QPalette::Disabled}) {
    p.setColor(group, QPalette::Window, window);
    p.setColor(group, QPalette::Base, base);
    p.setColor(group, QPalette::Button, window);
    p.setColor(group, QPalette::WindowText, text);
    p.setColor(group, QPalette::Text, text);
    p.setColor(group, QPalette::ButtonText, text);
  }
  return p;
}

// The chip as drawn: its background (the most common colour) and the colour farthest from it (the text).
double renderedContrast(QWidget* w, const QString& capture) {
  const QImage image = w->grab().toImage().convertToFormat(QImage::Format_RGB32);
  if (!capture.isEmpty()) image.save(capture);
  QHash<QRgb, int> counts;
  for (int y = 0; y < image.height(); ++y)
    for (int x = 0; x < image.width(); ++x) ++counts[image.pixel(x, y)];
  QRgb background = 0;
  int most = -1;
  for (auto it = counts.cbegin(); it != counts.cend(); ++it)
    if (it.value() > most) most = it.value(), background = it.key();
  double best = 1.0;
  for (auto it = counts.cbegin(); it != counts.cend(); ++it)
    best = std::max(best, app::contrastRatio(QColor(background), QColor(it.key())));
  return best;
}

void send(QWidget* w, QEvent::Type type, const QPoint& pos, Qt::MouseButton button, Qt::MouseButtons buttons) {
  QMouseEvent event(type, QPointF(pos), QPointF(w->mapToGlobal(pos)), button, buttons, Qt::NoModifier);
  QApplication::sendEvent(w, &event);
}
void click(QWidget* w, const QPoint& pos) {
  send(w, QEvent::MouseMove, pos, Qt::NoButton, Qt::NoButton);
  send(w, QEvent::MouseButtonPress, pos, Qt::LeftButton, Qt::LeftButton);
  send(w, QEvent::MouseButtonRelease, pos, Qt::LeftButton, Qt::NoButton);
  QTest::qWait(20);
}

QString captureDir() { return qEnvironmentVariable("SBR_UX4_CAPTURE"); }
QString capturePath(const QString& name) {
  const QString dir = captureDir();
  if (dir.isEmpty()) return {};
  QDir().mkpath(dir);
  return QDir(dir).filePath(name);
}
}  // namespace

class Ux4Gui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  // Every chip's own pair of colours reads (WCAG AA, 4.5:1).
  void chipColoursContrast() {
    for (const auto chip : {app::StatusChip::GroupEdit, app::StatusChip::ComponentEdit, app::StatusChip::Ai,
                            app::StatusChip::Constraint}) {
      const auto c = app::statusChipColors(chip);
      QVERIFY2(app::contrastRatio(c.background, c.text) >= 4.5, qPrintable(c.background.name() + " / " + c.text.name()));
      QVERIFY(app::statusChipStyle(chip).contains(QStringLiteral("color: ") + c.text.name()));
    }
  }

  // The chips as drawn in the window, light theme (black text) and dark theme (white text in the palette).
  void statusChipsReadInBothThemes_data() {
    QTest::addColumn<bool>("dark");
    QTest::newRow("light") << false;
    QTest::newRow("dark") << true;
  }
  void statusChipsReadInBothThemes() {
    QFETCH(bool, dark);
    // The theme as the person would switch it (Qt 6.8+: the style follows, as with Windows' own setting); where the
    // platform does not follow (Linux CI), the palette of that theme.
    const QPalette before = QApplication::palette();
    bool switched = false;
#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
    QGuiApplication::styleHints()->setColorScheme(dark ? Qt::ColorScheme::Dark : Qt::ColorScheme::Light);
    QApplication::processEvents();
    switched = QGuiApplication::styleHints()->colorScheme() == (dark ? Qt::ColorScheme::Dark : Qt::ColorScheme::Light) &&
               (QApplication::palette().color(QPalette::WindowText).lightness() > 128) == dark;
#endif
    if (!switched) QApplication::setPalette(themePalette(dark));
    {
      app::MainWindow w;
      w.resize(1400, 800);
      w.show();
      QVERIFY(QTest::qWaitForWindowExposed(&w));
      api::CommandApi api{w.modeler()};
      const json box = run(api, "create_box", {{"origin", {0, 0, 0}}, {"width", 1000}, {"depth", 1000}, {"height", 1000}});
      QVERIFY(box.contains("id"));
      const json group = run(api, "group", {{"ids", {box["id"]}}, {"name", "箱"}});
      QVERIFY(group.contains("id"));
      w.enterGroup(group["id"].get<std::string>());
      QApplication::processEvents();
      const QString theme = dark ? QStringLiteral("dark") : QStringLiteral("light");
      auto* context = w.findChild<QLabel*>(QStringLiteral("contextLabel"));
      QVERIFY(context && context->isVisible());
      QVERIFY(context->text().contains(QStringLiteral("グループ編集中")));
      const double groupContrast = renderedContrast(context, capturePath(theme + "_group_chip.png"));
      QVERIFY2(groupContrast >= 4.5, qPrintable(QString::number(groupContrast)));
      // The AI chip and the constraint chip, shown with a text for the look.
      for (const auto& [name, text] : {std::pair{QStringLiteral("aiLabel"), QStringLiteral("AI 連携 ON")},
                                       std::pair{QStringLiteral("constraintLabel"), QStringLiteral("方向ロック: 赤（X）")}}) {
        auto* label = w.findChild<QLabel*>(name);
        QVERIFY(label);
        label->setText(text);
        label->show();
        QApplication::processEvents();
        const double contrast = renderedContrast(label, capturePath(theme + "_" + name + ".png"));
        QVERIFY2(contrast >= 4.5, qPrintable(name + ": " + QString::number(contrast)));
      }
      if (!captureDir().isEmpty()) w.statusBar()->grab().save(capturePath(theme + "_statusbar.png"));
    }
#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
    QGuiApplication::styleHints()->setColorScheme(Qt::ColorScheme::Unknown);  // back to the platform's
#endif
    QApplication::setPalette(before);
  }

  // 段2: the plan's grid from the view bar's button, its snap, undo, and the AI's command on the same setting.
  void planGridFromTheButton() {
    app::MainWindow w;
    w.resize(1400, 900);
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    api::CommandApi api{m};
    // A house-sized wall so the plan has something in it (and the grid's extent follows the model).
    run(api, "create_wall", {{"points", {{0, 0}, {7280, 0}, {7280, 5460}, {0, 5460}, {0, 0}}}, {"thickness", 120}, {"height", 2700}});
    app::Viewport& vp = w.viewport();
    auto* button = w.findChild<QToolButton*>(QStringLiteral("workGridButton"));
    QVERIFY(button);
    QVERIFY(!button->isVisible());  // 3D: the grid is the plan's
    vp.lockView(app::Viewport::StandardView::Top);
    QApplication::processEvents();
    QVERIFY(button->isVisible());
    QCOMPARE(button->text(), QStringLiteral("グリッド 切 ▾"));
    QCOMPARE(vp.workGridLineCount(), 0);
    // The menu as it opens: 455 chosen.
    QMenu* menu = button->menu();
    QVERIFY(menu);
    QMetaObject::invokeMethod(menu, "aboutToShow");
    auto* pitch455 = menu->findChild<QAction*>(QStringLiteral("workGridPitch_455"));
    QVERIFY(pitch455);
    const auto steps = m.history().revision();
    pitch455->trigger();
    QCOMPARE(m.history().revision(), steps + 1);  // one undo step
    doc::WorkGrid g = doc::workGridOf(m.document());
    QVERIFY(g.snap);
    QCOMPARE(g.pitch, 455.0);
    QCOMPARE(button->text(), QStringLiteral("グリッド 455 ▾"));
    vp.syncNow();
    QVERIFY(vp.workGridLineCount() > 20);
    // A free point in the plan goes to the nearest node of 455.
    const auto s = vp.project(gp_Pnt(3000, 2900, 0));
    const QPoint at(static_cast<int>(std::lround(s.x)), static_cast<int>(std::lround(s.y)));
    const snap::SnapResult r = vp.snap(at, std::nullopt, std::nullopt, std::nullopt);
    QCOMPARE(r.kind, snap::SnapKind::GridPoint);
    QVERIFY2(std::abs(r.point.X() - 3185.0) < 1e-6 && std::abs(r.point.Y() - 2730.0) < 1e-6,
             qPrintable(QStringLiteral("%1, %2").arg(r.point.X()).arg(r.point.Y())));
    if (!captureDir().isEmpty()) vp.dumpImage(capturePath(QStringLiteral("plan_grid_455.png")));
    // The 表示 menu offers the same items.
    auto* viewMenu = w.findChild<QMenu*>(QStringLiteral("workGridViewMenu"));
    QVERIFY(viewMenu);
    QMetaObject::invokeMethod(viewMenu, "aboutToShow");
    auto* snapAction = viewMenu->findChild<QAction*>(QStringLiteral("workGridSnap"));
    QVERIFY(snapAction && snapAction->isChecked());
    QVERIFY(viewMenu->findChild<QAction*>(QStringLiteral("workGridPitchTyped")));
    // The AI's command, any pitch: the button follows.
    const json report = run(api, "set_work_grid", {{"pitch", 600}});
    QCOMPARE(report.value("pitch", 0.0), 600.0);
    QCOMPARE(button->text(), QStringLiteral("グリッド 600 ▾"));
    // Undone twice: no grid again, nothing drawn.
    QVERIFY(m.undo());
    QVERIFY(m.undo());
    QVERIFY(!doc::workGridOf(m.document()).snap);
    vp.syncNow();
    QCOMPARE(vp.workGridLineCount(), 0);
    QCOMPARE(button->text(), QStringLiteral("グリッド 切 ▾"));
    QVERIFY(vp.snap(at, std::nullopt, std::nullopt, std::nullopt).kind != snap::SnapKind::GridPoint);
  }

  // 段3: grid lines under walls are drawn over them in the plan and snapped to there.
  void gridLinesUnderWalls() {
    app::MainWindow w;
    w.resize(1400, 900);
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    api::CommandApi api{m};
    run(api, "create_grid", {{"x_spacings", {7280}}, {"y_spacings", {5460}}});
    // Walls centred on the grid lines, and a post on a crossing.
    run(api, "create_wall", {{"points", {{0, 0}, {7280, 0}, {7280, 5460}, {0, 5460}, {0, 0}}}, {"thickness", 150}, {"height", 2700}});
    app::Viewport& vp = w.viewport();
    vp.syncNow();
    QCOMPARE(vp.hiddenGridLineCount(), 0);  // 3D: as before
    const std::string saved = doc::serializeDocument(m.document());
    vp.lockView(app::Viewport::StandardView::Top);
    vp.fitAll();
    vp.syncNow();
    QApplication::processEvents();
    QCOMPARE(vp.hiddenGridLineCount(), 4);  // X1, X2, Y1, Y2 over the walls
    QVERIFY(doc::serializeDocument(m.document()) == saved);  // display only: the document (and its edges) as it was
    // The middle of the wall on X1: the grid line under it, not the wall's top face or its edges beside it.
    const QPoint at = vp.toWidget(gp_Pnt(0, 2000, 2700));
    const snap::SnapResult r = vp.snap(at, std::nullopt, std::nullopt, std::nullopt);
    QVERIFY2(r.kind == snap::SnapKind::OnEdge && std::abs(r.point.X()) < 1.0,
             qPrintable(QStringLiteral("%1 at %2, %3").arg(QLatin1String(snap::toString(r.kind))).arg(r.point.X()).arg(r.point.Y())));
    // Where X1 crosses Y2 under the walls' corner.
    const snap::SnapResult corner = vp.snap(vp.toWidget(gp_Pnt(3, 5457, 2700)), std::nullopt, std::nullopt, std::nullopt);
    QVERIFY2(corner.point.Distance(gp_Pnt(0, 5460, corner.point.Z())) < 1.0,
             qPrintable(QStringLiteral("%1 at %2, %3").arg(QLatin1String(snap::toString(corner.kind))).arg(corner.point.X()).arg(corner.point.Y())));
    if (!captureDir().isEmpty()) vp.dumpImage(capturePath(QStringLiteral("plan_grid_lines_over_walls.png")));
    // Back in 3D: nothing drawn over.
    vp.unlockView();
    vp.syncNow();
    QCOMPARE(vp.hiddenGridLineCount(), 0);
  }

  // 段4: the work axis by two clicks from the menu (origin, then a typed angle); the rectangle and red follow it.
  void workAxisFromTheMenu() {
    app::MainWindow w;
    w.resize(1400, 900);
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    api::CommandApi api{m};
    run(api, "set_work_grid", {{"snap", true}, {"pitch", 910}});
    // A thin slab under the ground, for the view to fit to.
    run(api, "create_box", {{"origin", {-1000, -1000, -30}}, {"width", 7000}, {"depth", 6000}, {"height", 10}});
    const std::size_t objects = m.document().objects().size();
    app::Viewport& vp = w.viewport();
    vp.lockView(app::Viewport::StandardView::Top);
    vp.fitAll();
    QApplication::processEvents();
    auto* viewMenu = w.findChild<QMenu*>(QStringLiteral("workGridViewMenu"));
    QVERIFY(viewMenu);
    QMetaObject::invokeMethod(viewMenu, "aboutToShow");
    auto* byPoints = viewMenu->findChild<QAction*>(QStringLiteral("workAxisByPoints"));
    QVERIFY(byPoints);
    QVERIFY(!viewMenu->findChild<QAction*>(QStringLiteral("workAxisReset"))->isEnabled());
    byPoints->trigger();
    // The origin on a grid node, then 30 degrees typed.
    click(&vp, vp.toWidget(gp_Pnt(1820, 910, 0)));
    w.measurementBox()->setText(QStringLiteral("30"));
    QTest::keyClick(w.measurementBox(), Qt::Key_Return);
    doc::WorkGrid g = doc::workGridOf(m.document());
    QCOMPARE(g.axisAngle, 30.0);
    QVERIFY2(std::abs(g.originX - 1820) < 1e-6 && std::abs(g.originY - 910) < 1e-6,
             qPrintable(QStringLiteral("%1, %2").arg(g.originX).arg(g.originY)));
    QCOMPARE(m.document().objects().size(), objects);  // nothing in the model turned or was made
    auto* button = w.findChild<QToolButton*>(QStringLiteral("workGridButton"));
    QCOMPARE(button->text(), QStringLiteral("グリッド 910・軸 30° ▾"));
    vp.syncNow();
    // A rectangle drawn now runs along the work axis.
    w.activateTool(app::MainWindow::ToolId::Rectangle);
    const gp_Ax3 f = doc::workAxisFrame(g);
    const auto at = [&](double u, double v) {
      return vp.toWidget(f.Location().Translated(gp_Vec(f.XDirection()) * u + gp_Vec(f.YDirection()) * v));
    };
    click(&vp, at(0, 0));
    click(&vp, at(2730, 1820));
    const doc::Object* rect = nullptr;
    for (const doc::Object& o : m.document().objects())
      if (std::holds_alternative<doc::RectangleProfile>(o.recipe.base)) rect = &o;
    QVERIFY(rect);
    const auto& profile = std::get<doc::RectangleProfile>(rect->recipe.base);
    QVERIFY2(profile.plane.xDir.IsParallel(f.XDirection(), 1e-9),
             qPrintable(QStringLiteral("%1, %2").arg(profile.plane.xDir.X()).arg(profile.plane.xDir.Y())));
    QCOMPARE(std::abs(profile.width), 2730.0);   // grid nodes of the turned grid
    QCOMPARE(std::abs(profile.height), 1820.0);
    if (!captureDir().isEmpty()) vp.dumpImage(capturePath(QStringLiteral("plan_work_axis_30.png")));
    // Back to the model's axes from the menu.
    QMetaObject::invokeMethod(viewMenu, "aboutToShow");
    auto* reset = viewMenu->findChild<QAction*>(QStringLiteral("workAxisReset"));
    QVERIFY(reset && reset->isEnabled());
    reset->trigger();
    QVERIFY(!doc::workGridOf(m.document()).rotated());
    QCOMPARE(button->text(), QStringLiteral("グリッド 910 ▾"));
  }
};

QTEST_MAIN(Ux4Gui)
#include "test_ux4_gui.moc"
