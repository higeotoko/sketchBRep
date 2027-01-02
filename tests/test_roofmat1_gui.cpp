// Lane roofmat1 (docs/lanes/roofmat1.md): a 鼻隠し picked in the 3D shows the fields of its 材料; one roof changed, all made alike; the window.
#include <QtTest/QtTest>
#include <QComboBox>
#include <QDialog>
#include <QGroupBox>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QStandardPaths>
#include <QTableWidget>
#include <QTimer>
#include <nlohmann/json.hpp>
#include <set>
#include "GuiWindow.h"
#include "AiBridge.h"
#include "MainWindow.h"
#include "Viewport.h"
#include "sbr/ConstructionRoofParts.h"
#include "sbr/doc/Modeler.h"
using namespace sbr;
using json = nlohmann::json;

namespace {
constexpr double M = 910;
using Set = std::set<std::string>;
json run(app::MainWindow& w, const std::string& command, json args = json::object()) {
  const json r = json::parse(w.aiBridge()->execute(json{{"command", command}, {"args", args}}.dump()));
  if (!r.value("ok", false)) qWarning("%s: %s", command.c_str(), r.dump().substr(0, 600).c_str());
  return r.value("result", json::object());
}
struct House {
  std::string upper, lower;
};
std::string roofOf(app::MainWindow& w, const json& args) {
  Set before;
  for (const auto& o : w.modeler().document().objects()) before.insert(o.id);
  run(w, "create_roof", args);
  for (const auto& o : w.modeler().document().objects())
    if (!before.count(o.id) && o.attributes.count("kind") && o.attributes.at("kind") == "roof") return o.id;
  return {};
}
House twoRoofs(app::MainWindow& w) {
  const auto frame = [&](json args) {
    args["preview"] = false;
    args["expected_revision"] = w.modeler().history().revision();
    return run(w, "generate_frame", args);
  };
  const json first = frame({{"inputs", {{"x_bays", 8}, {"y_bays", 8}, {"storeys", 2}, {"roof", "gable"}, {"ridge_axis", "x"}, {"eave_projection", 0},
                                        {"first_floor", {{"outline", json::array({{0, 0}, {8, 0}, {8, 4}, {6, 4}, {6, 8}, {2, 8}, {2, 4}, {0, 4}})}}},
                                        {"second_floor", {{"x", {0, 8}}, {"y", {0, 4}}}}}}});
  double second = 0, eave = 0;
  for (const auto& l : w.modeler().levels()) {
    if (l.id == first.at("levels").at("second_fl").get<std::string>()) second = l.elevation;
    if (l.id == first.at("levels").at("eave_top").get<std::string>()) eave = l.elevation;
  }
  House h;
  h.lower = roofOf(w, {{"outline", json::array({{2 * M, 4 * M}, {6 * M, 4 * M}, {6 * M, 8 * M}, {2 * M, 8 * M}})},
                       {"kind", "hip"}, {"wall_sides", {0}}, {"height", second}, {"pitch", 4}, {"eave", 750}});
  h.upper = roofOf(w, {{"outline", json::array({{0, 0}, {8 * M, 0}, {8 * M, 4 * M}, {0, 4 * M}})}, {"kind", "gable"}, {"height", eave}, {"pitch", 4},
                       {"eave", 600}, {"gable_eave", 455}});
  run(w, "rename", {{"id", h.lower}, {"name", "下屋"}});
  run(w, "rename", {{"id", h.upper}, {"name", "大屋根"}});
  frame({{"replace", first.at("frame")}, {"inputs", {{"roof_parts", {{"sheathing", {{"thickness", 12}}}, {"fascia", {{"thickness", 24}, {"depth", 180}}}}}}}});
  return h;
}
Set said(app::MainWindow& w, const std::string& roof, const std::string& role, const char* key) {
  Set out;
  for (const auto& o : w.modeler().document().objects())
    if (o.attributes.count("frame_key") && o.attributes.count("kind") && o.attributes.at("kind") == role && construction::roofOfFramePart(o.attributes.at("frame_key")) == roof)
      out.insert(o.attributes.count(key) ? o.attributes.at(key) : "");
  return out;
}
double thick(app::MainWindow& w, const std::string& roof) {
  const json at = construction::roofMembers(w.modeler().document(), roof);
  return at.at("roofs").at(0).at("fascia").at("thickness").get<double>();
}
std::string partOf(app::MainWindow& w, const std::string& roof, const std::string& role) {
  for (const auto& o : w.modeler().document().objects())
    if (o.attributes.count("frame_key") && o.attributes.count("kind") && o.attributes.at("kind") == role && construction::roofOfFramePart(o.attributes.at("frame_key")) == roof) return o.id;
  return {};
}
// A picture of what a person sees, kept where SBR_ROOFMAT1_SHOTS says (looked at by hand).
void shot(QWidget* w, const char* name) {
  if (const auto dir = qEnvironmentVariable("SBR_ROOFMAT1_SHOTS"); !dir.isEmpty()) w->grab().save(dir + QLatin1Char('/') + QLatin1String(name));
}
}  // namespace

class RoofMat1Gui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void thePickedBoardsMaterial() {
    app::MainWindow w;
    w.resize(1600, 950);
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    const House h = twoRoofs(w);
    QVERIFY(!h.lower.empty() && !h.upper.empty());
    const auto field = [&](const char* key) { return w.findChild<QComboBox*>(QStringLiteral("roofMember_") + QLatin1String(key)); };
    const auto type = [&](const char* key, const QString& text) {
      auto* box = field(key);
      QVERIFY(box);
      box->setFocus();
      box->lineEdit()->selectAll();
      QTest::keyClicks(box->lineEdit(), text);
      QTest::keyClick(box->lineEdit(), Qt::Key_Return);
    };
    w.setSelection({partOf(w, h.lower, "fascia")});
    QTRY_VERIFY(field("material"));
    // (laid out a moment later; looked for again each time: the panel is made anew)
    QTRY_VERIFY(field("material") && field("material")->isVisible() && !field("material")->visibleRegion().isEmpty());  // in sight without scrolling
    shot(&w, "panel.png");
    auto* material = field("material");
    QVERIFY(material->currentText().isEmpty());                              // nothing put in
    QCOMPARE(material->lineEdit()->placeholderText(), QStringLiteral("未入力"));
    QVERIFY(material->count() > 0);
    QCOMPARE(field("depth")->currentText(), QStringLiteral("180"));
    QVERIFY(w.findChild<QLabel*>(QStringLiteral("roofMemberTitle"))->text().contains(QStringLiteral("下屋")));

    const auto steps = w.modeler().history().undoCount();
    type("material", QStringLiteral("sugi"));
    QTRY_COMPARE(said(w, h.lower, "fascia", "part_material"), Set{"sugi"});
    QCOMPARE(said(w, h.upper, "fascia", "part_material"), Set{""});
    QCOMPARE(w.modeler().history().undoCount(), steps + 1);
    // A size: the frame made again, the 鼻隠し still the one selected.
    type("thickness", QStringLiteral("30"));
    QTRY_COMPARE_WITH_TIMEOUT(thick(w, h.lower), 30.0, 15000);
    QCOMPARE(thick(w, h.upper), 24.0);
    QCOMPARE(w.modeler().history().undoCount(), steps + 2);
    QTRY_VERIFY(field("thickness") && field("thickness")->currentText() == QStringLiteral("30"));
    // Not a number: told, the value stays.
    type("depth", QStringLiteral("abc"));
    QTRY_COMPARE(field("depth")->currentText(), QStringLiteral("180"));
    QCOMPARE(w.modeler().history().undoCount(), steps + 2);

    // Typed, and the button pressed at once: one step, every roof.
    auto* finish = field("finish");
    finish->setFocus();
    QTest::keyClicks(finish->lineEdit(), QStringLiteral("toso"));
    auto* all = w.findChild<QPushButton*>(QStringLiteral("roofMemberAll"));
    QVERIFY(all);
    QTest::mouseClick(all, Qt::LeftButton);
    QTRY_COMPARE_WITH_TIMEOUT(said(w, h.upper, "fascia", "part_finish"), Set{"toso"}, 15000);
    QCOMPARE(said(w, h.upper, "fascia", "part_material"), Set{"sugi"});
    QCOMPARE(thick(w, h.upper), 30.0);
    QCOMPARE(said(w, h.lower, "fascia", "part_finish"), Set{"toso"});
    QCOMPARE(w.modeler().history().undoCount(), steps + 3);
    w.modeler().history().undo();
    QCOMPARE(said(w, h.upper, "fascia", "part_material"), Set{""});
    QCOMPARE(said(w, h.lower, "fascia", "part_finish"), Set{""});
    QCOMPARE(said(w, h.lower, "fascia", "part_material"), Set{"sugi"});
  }

  // A click in the 3D itself, one: the 鼻隠し; the 野地板 with the roof over it hidden.
  void clickedInThe3D() {
    app::MainWindow w;
    w.resize(1600, 950);
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    const House h = twoRoofs(w);
    w.activateTool(app::MainWindow::ToolId::Select);
    const auto click = [&](const char* role, app::Viewport::StandardView view) {
      double x0, y0, z0, x1, y1, z1, best = -1e300;
      gp_Pnt at;
      std::string found;
      for (const auto& o : w.modeler().document().objects()) {  // the one farthest north that runs along it, in sight from there
        if (!o.attributes.count("frame_key") || !o.attributes.count("kind") || o.attributes.at("kind") != role) continue;
        w.modeler().document().worldBounds(o).Get(x0, y0, z0, x1, y1, z1);
        if (x1 - x0 > 1000 && y1 > best) best = y1, found = o.id, at = gp_Pnt((x0 + x1) / 2 + 100, view == app::Viewport::StandardView::Top ? (y0 + y1) / 2 : y1, (z0 + z1) / 2);
      }
      w.viewport().setStandardView(view);
      QTest::qWait(300);
      w.viewport().fitObjects({found});
      QTest::qWait(600);
      w.viewport().syncNow();
      run(w, "ui_view_click", {{"at", {at.X(), at.Y(), at.Z()}}});
      QTest::qWait(400);
      auto* title = w.findChild<QLabel*>(QStringLiteral("roofMemberTitle"));
      return title ? title->text() : w.statusText();
    };
    QString said = click("fascia", app::Viewport::StandardView::Back);
    QVERIFY2(said.contains(QStringLiteral("鼻隠し")), qPrintable(said));
    QCOMPARE(w.wholeSelection().size(), std::size_t(1));
    QVERIFY(w.modeler().document().find(w.wholeSelection().front())->attributes.count("frame_key"));
    click("fascia", app::Viewport::StandardView::Back);  // again: the frame
    QVERIFY(!w.findChild<QLabel*>(QStringLiteral("roofMemberTitle")));
    QVERIFY(w.modeler().document().find(w.wholeSelection().front())->parent.empty());
    run(w, "set_visible", {{"ids", json::array({h.lower, h.upper})}, {"visible", false}});
    said = click("roof_sheathing", app::Viewport::StandardView::Top);
    QVERIFY2(said.contains(QStringLiteral("野地板")), qPrintable(said));
  }

  void theWindow() {
    app::MainWindow w;
    w.resize(1600, 950);
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    const House h = twoRoofs(w);
    w.setSelection({h.lower});
    QTRY_VERIFY(w.findChild<QPushButton*>(QStringLiteral("roofMembersOpen")));  // from the roof's own properties
    QVERIFY(w.findChild<QLabel*>(QStringLiteral("roofMembersSaid"))->text().contains(QStringLiteral("未入力 6")));
    const auto steps = w.modeler().history().undoCount();
    bool ran = false;
    sbr::test::whenWindow(500, &w, [&] {
      auto* d = qobject_cast<QDialog*>(QApplication::activeModalWidget());
      if (!d) return;
      const auto close = qScopeGuard([d] { d->reject(); });
      QCOMPARE(d->objectName(), QStringLiteral("roofMembersDialog"));
      auto* roof = d->findChild<QComboBox*>(QStringLiteral("roofMembersRoof"));
      QCOMPARE(roof->currentText(), QStringLiteral("下屋"));
      QCOMPARE(d->findChild<QTableWidget*>(QStringLiteral("roofMembersList"))->rowCount(), 2);
      QVERIFY(!d->findChild<QGroupBox*>(QStringLiteral("roofMembers_verge_arms"))->isChecked());
      auto* material = d->findChild<QComboBox*>(QStringLiteral("roofMembers_sheathing_material"));
      QVERIFY(material->currentText().isEmpty());
      shot(d, "window.png");
      material->setEditText(QStringLiteral("合板（架空）"));
      d->findChild<QPushButton*>(QStringLiteral("roofMembersApplyOne"))->click();
      QCOMPARE(said(w, h.lower, "roof_sheathing", "part_material"), Set{"合板（架空）"});
      QCOMPARE(said(w, h.upper, "roof_sheathing", "part_material"), Set{""});
      QCOMPARE(w.modeler().history().undoCount(), steps + 1);
      d->findChild<QPushButton*>(QStringLiteral("roofMembersApplyAll"))->click();
      QCOMPARE(said(w, h.upper, "roof_sheathing", "part_material"), Set{"合板（架空）"});
      QCOMPARE(w.modeler().history().undoCount(), steps + 2);
      shot(d, "window2.png");
      ran = true;
    });
    w.showRoofMembersDialog(h.lower);
    QVERIFY(ran);
    // From the menu.
    QVERIFY(w.findChild<QAction*>(QStringLiteral("roofMembersAction")));
  }

  // No frame over a roof: said, no window.
  void withoutAFrame() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    run(w, "create_roof", {{"outline", {{0, 0}, {3640, 0}, {3640, 2730}, {0, 2730}}}, {"kind", "gable"}, {"height", 2700}, {"pitch", 4}, {"eave", 455}});
    w.showRoofMembersDialog();
    QVERIFY(!QApplication::activeModalWidget());
  }
};
QTEST_MAIN(RoofMat1Gui)
#include "test_roofmat1_gui.moc"
