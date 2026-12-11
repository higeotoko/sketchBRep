// Lane snaps (docs/lanes/snaps.md, owner 2026-12-11): the status bar's スナップ button (all on / off), its ▾ checklist
// (全部入れる / 全部外す and each kind), kept as an app setting, the same switches for the AI (snap_settings /
// set_snap_settings and the ui_* commands), and the view snapping only to the kinds left on.
#include <QtTest/QtTest>
#include <QAction>
#include <QApplication>
#include <QMenu>
#include <QSettings>
#include <QStandardPaths>
#include <QStatusBar>
#include <QToolButton>
#include <BRepAdaptor_Curve.hxx>
#include <BRep_Tool.hxx>
#include <TopExp.hxx>
#include <TopExp_Explorer.hxx>
#include <TopoDS.hxx>
#include <TopTools_IndexedMapOfShape.hxx>
#include <optional>
#include <set>
#include <nlohmann/json.hpp>

#include "AiBridge.h"
#include "MainWindow.h"
#include "SnapUi.h"
#include "Viewport.h"
#include "sbr/snap/Inference.h"
#include "sbr/doc/Modeler.h"

using namespace sbr;
using json = nlohmann::json;
using snap::SnapToggle;

class SnapsGui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() {
    QStandardPaths::setTestModeEnabled(true);
    QCoreApplication::setOrganizationName(QStringLiteral("SketchBRepSnapsTests"));
    QCoreApplication::setApplicationName(QStringLiteral("SketchBRepSnapsTests"));
  }
  void init() { QSettings().clear(); }
  void cleanupTestCase() { QSettings().clear(); }

  // One small button in the status bar; its ▾ lists 全部入れる / 全部外す and every kind (no row of buttons).
  void buttonAndChecklist() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto* button = w.statusBar()->findChild<QToolButton*>(QStringLiteral("snapButton"));
    QVERIFY(button);
    QVERIFY(button->isVisible());
    QVERIFY(button->isChecked());
    QCOMPARE(button->popupMode(), QToolButton::MenuButtonPopup);
    QVERIFY2(button->sizeHint().width() < 140, "a small button");
    QMenu* menu = button->menu();
    QVERIFY(menu);
    QVERIFY(menu->findChild<QAction*>(QStringLiteral("snapAllOn")));
    QVERIFY(menu->findChild<QAction*>(QStringLiteral("snapAllOff")));
    int kinds = 0;
    for (QAction* a : menu->actions())
      if (a->objectName().startsWith(QStringLiteral("snapToggle_"))) {
        ++kinds;
        QVERIFY(a->isCheckable());
        QVERIFY(a->isChecked());
      }
    QCOMPARE(kinds, snap::kSnapToggleCount);
    // no other snap buttons in the status bar
    int buttons = 0;
    for (QToolButton* b : w.statusBar()->findChildren<QToolButton*>())
      if (b->objectName().startsWith(QStringLiteral("snap"))) ++buttons;
    QCOMPARE(buttons, 1);

    // a kind off: the view no longer offers it, and it is saved
    auto* center = menu->findChild<QAction*>(QStringLiteral("snapToggle_center"));
    center->trigger();
    QVERIFY(!center->isChecked());
    QVERIFY(!w.viewport().snapFilter().on(SnapToggle::Center));
    QVERIFY(w.viewport().snapFilter().on(SnapToggle::Endpoint));
    QVERIFY(QSettings().value("snap/off").toStringList().contains(QStringLiteral("center")));
    QVERIFY(button->toolTip().contains(app::snapToggleLabel(SnapToggle::Center)));
    // the button: all of it off and on again
    button->click();
    QVERIFY(!button->isChecked());
    QVERIFY(!w.viewport().snapFilter().enabled);
    QCOMPARE(QSettings().value("snap/enabled").toBool(), false);
    button->click();
    QVERIFY(w.viewport().snapFilter().enabled);
    // 全部外す / 全部入れる
    menu->findChild<QAction*>(QStringLiteral("snapAllOff"))->trigger();
    for (int i = 0; i < snap::kSnapToggleCount; ++i) QVERIFY(!w.viewport().snapFilter().on(static_cast<SnapToggle>(i)));
    QVERIFY(!center->isChecked());
    menu->findChild<QAction*>(QStringLiteral("snapAllOn"))->trigger();
    for (int i = 0; i < snap::kSnapToggleCount; ++i) QVERIFY(w.viewport().snapFilter().on(static_cast<SnapToggle>(i)));
    QVERIFY(center->isChecked());
  }

  // The checks stay for the next start.
  void keptForTheNextStart() {
    {
      app::MainWindow w;
      auto* button = w.statusBar()->findChild<QToolButton*>(QStringLiteral("snapButton"));
      button->menu()->findChild<QAction*>(QStringLiteral("snapToggle_on_face"))->trigger();
      button->menu()->findChild<QAction*>(QStringLiteral("snapToggle_grid"))->trigger();
    }
    app::MainWindow again;
    QVERIFY(!again.viewport().snapFilter().on(SnapToggle::OnFace));
    QVERIFY(!again.viewport().snapFilter().on(SnapToggle::Grid));
    QVERIFY(again.viewport().snapFilter().on(SnapToggle::Endpoint));
    auto* button = again.statusBar()->findChild<QToolButton*>(QStringLiteral("snapButton"));
    QVERIFY(!button->menu()->findChild<QAction*>(QStringLiteral("snapToggle_on_face"))->isChecked());
    QVERIFY(button->menu()->findChild<QAction*>(QStringLiteral("snapToggle_endpoint"))->isChecked());
  }

  // The AI reads and changes the same switches; ui_click / ui_trigger work the button and the checklist.
  void theAiUsesTheSameSwitches() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    app::AiBridge* bridge = w.aiBridge();
    bridge->setDebugMode(true);
    const auto run = [&](const std::string& command, const json& args) {
      return json::parse(bridge->execute(json{{"command", command}, {"args", args}}.dump()));
    };
    json r = run("snap_settings", json::object());
    QVERIFY2(r["ok"].get<bool>(), r.dump().c_str());
    QCOMPARE(r["result"]["kinds"].size(), static_cast<std::size_t>(snap::kSnapToggleCount));
    QVERIFY(r["result"]["enabled"].get<bool>());
    QCOMPARE(r["result"]["labels"]["endpoint"].get<std::string>(), std::string("端点"));
    r = run("set_snap_settings", {{"kinds", {{"tangent", false}, {"extension", false}}}});
    QVERIFY2(r["ok"].get<bool>(), r.dump().c_str());
    QCOMPARE(r["result"]["kinds"]["tangent"].get<bool>(), false);
    QVERIFY(!w.viewport().snapFilter().on(SnapToggle::Tangent));
    QVERIFY(!w.viewport().snapFilter().on(SnapToggle::Extension));
    auto* button = w.statusBar()->findChild<QToolButton*>(QStringLiteral("snapButton"));
    QVERIFY(!button->menu()->findChild<QAction*>(QStringLiteral("snapToggle_tangent"))->isChecked());
    // an unknown kind: refused, nothing changes
    r = run("set_snap_settings", {{"kinds", {{"endpoint", false}, {"nonsense", false}}}});
    QVERIFY(!r["ok"].get<bool>());
    QVERIFY(r["error"].get<std::string>().find("no snap kind 'nonsense'") != std::string::npos);
    QVERIFY(w.viewport().snapFilter().on(SnapToggle::Endpoint));
    // all off, then only the endpoints; 'enabled'
    r = run("set_snap_settings", {{"all", false}, {"kinds", {{"endpoint", true}}}});
    QVERIFY(w.viewport().snapFilter().on(SnapToggle::Endpoint));
    QVERIFY(!w.viewport().snapFilter().on(SnapToggle::Midpoint));
    run("set_snap_settings", {{"enabled", false}});
    QVERIFY(!button->isChecked());
    run("set_snap_settings", {{"all", true}, {"enabled", true}});
    QVERIFY(button->isChecked());
    // ui_* as a person: the button, and an item of its list
    r = run("ui_list", {{"window", "main"}});
    QVERIFY2(r.dump().find("snapButton") != std::string::npos, "ui_list shows the button");
    r = run("ui_click", {{"widget", "snapButton"}});
    QVERIFY2(r["ok"].get<bool>(), r.dump().c_str());
    QTRY_VERIFY(!w.viewport().snapFilter().enabled);
    r = run("ui_trigger", {{"action", "snapToggle_midpoint"}});
    QVERIFY2(r["ok"].get<bool>(), r.dump().c_str());
    QTRY_VERIFY(!w.viewport().snapFilter().on(SnapToggle::Midpoint) && w.viewport().snapFilter().enabled == false);
    r = run("ui_trigger", {{"action", "snapAllOn"}});
    QTRY_VERIFY(w.viewport().snapFilter().on(SnapToggle::Midpoint));
  }

  // An example model (a copy; never saved): SBR_SNAPS_MODEL=<path of a copy of 例題H .sbr>. In the plan seen from
  // above, two lines drawn with the line tool by the AI's mouse (ui_view_hover / ui_view_click), each ending where only
  // a new inference puts it exactly: (1) beyond the end of a wall's longest top edge, on its line (延長); (2) from a
  // free point to the foot of the perpendicular on that edge (垂線の足). Skipped without the variable (CI).
  void exampleModelDrawsWithNewSnaps() {
    const QByteArray path = qgetenv("SBR_SNAPS_MODEL");
    if (path.isEmpty()) QSKIP("SBR_SNAPS_MODEL not set");
    app::MainWindow w;
    w.resize(1600, 1000);
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    QVERIFY(w.modeler().load(path.toStdString()));
    app::AiBridge* bridge = w.aiBridge();
    bridge->setDebugMode(true);
    const auto run = [&](const std::string& command, const json& args) {
      const json r = json::parse(bridge->execute(json{{"command", command}, {"args", args}}.dump()));
      if (!r.value("ok", false)) qWarning("%s", r.dump().c_str());
      return r;
    };
    // the longest straight, level top edge of a wall
    const doc::Document& d = w.modeler().document();
    gp_Pnt e0, e1;
    double best = 0;
    std::string wall;
    for (const doc::Object& o : d.objects()) {
      const auto kind = o.attributes.find("kind");
      if (kind == o.attributes.end() || kind->second != "wall") continue;
      const TopoDS_Shape s = d.worldShape(o);
      double top = -1e300;
      for (TopExp_Explorer v(s, TopAbs_VERTEX); v.More(); v.Next()) top = std::max(top, BRep_Tool::Pnt(TopoDS::Vertex(v.Current())).Z());
      TopTools_IndexedMapOfShape edges;
      TopExp::MapShapes(s, TopAbs_EDGE, edges);
      for (int i = 1; i <= edges.Extent(); ++i) {
        BRepAdaptor_Curve c(TopoDS::Edge(edges(i)));
        if (c.GetType() != GeomAbs_Line) continue;
        const gp_Pnt a = c.Value(c.FirstParameter()), b = c.Value(c.LastParameter());
        if (std::abs(a.Z() - top) > 1e-6 || std::abs(b.Z() - top) > 1e-6 || a.Distance(b) <= best) continue;
        best = a.Distance(b);
        e0 = a;
        e1 = b;
        wall = o.id;
      }
    }
    QVERIFY2(best > 1000, "a wall's top edge");
    const gp_Vec dir = gp_Vec(e0, e1).Normalized();
    const gp_Vec across(-dir.Y(), dir.X(), 0);
    const auto pt = [](const gp_Pnt& p) { return json::array({p.X(), p.Y(), p.Z()}); };
    const auto lineOff = [&](const gp_Pnt& p) { return gp_Vec(e0, p).Crossed(dir).Magnitude(); };
    const auto newLines = [&](const std::set<std::string>& before) {
      std::vector<std::pair<gp_Pnt, gp_Pnt>> out;
      for (const doc::Object& o : d.objects()) {
        if (before.count(o.id) || o.kind() != doc::ObjectKind::Curve) continue;
        TopTools_IndexedMapOfShape edges;
        TopExp::MapShapes(d.worldShape(o), TopAbs_EDGE, edges);
        for (int i = 1; i <= edges.Extent(); ++i) {
          BRepAdaptor_Curve c(TopoDS::Edge(edges(i)));
          out.emplace_back(c.Value(c.FirstParameter()), c.Value(c.LastParameter()));
        }
      }
      return out;
    };
    const auto ids = [&] {
      std::set<std::string> s;
      for (const doc::Object& o : d.objects()) s.insert(o.id);
      return s;
    };
    // Seen from above the roofs and what stands on the walls cover their tops (hidden points are not snapped to):
    // everything but that wall is hidden here (the copy is never saved), and the view is brought to it.
    std::vector<std::string> others;
    for (const doc::Object& o : d.objects())
      if (o.visible && o.id != wall && !d.isAncestor(o.id, wall) && !d.isAncestor(wall, o.id)) others.push_back(o.id);
    QVERIFY(run("hide", {{"ids", others}})["ok"].get<bool>());
    QVERIFY(run("set_view", {{"view", "top"}})["ok"].get<bool>());
    QVERIFY(run("set_view", {{"view", "fit"}, {"ids", {wall}}})["ok"].get<bool>());
    QTest::qWait(1500);  // the camera's move settles
    QVERIFY(run("ui_tool", {{"tool", "line"}})["ok"].get<bool>());

    // What the view offers at a model point (shown as the person would see it).
    const auto offered = [&](const gp_Pnt& p) {
      return w.viewport().snap(w.viewport().toWidget(p), std::nullopt, std::nullopt, std::nullopt, {}, {}, std::nullopt);
    };

    // 1. 延長: pause on the edge's end, then click on its line a little beyond it (the line's first point), and on.
    std::set<std::string> before = ids();
    const gp_Pnt beyond = e1.Translated(dir * std::min(best * 0.1, 500.0));
    QVERIFY(run("ui_view_hover", {{"at", pt(e1)}})["ok"].get<bool>());
    QCOMPARE(w.viewport().shownSnap().kind, snap::SnapKind::Endpoint);
    QVERIFY(run("ui_view_hover", {{"at", pt(beyond)}})["ok"].get<bool>());
    qInfo("beyond the end the view shows: %s", snap::toString(w.viewport().shownSnap().kind));
    QVERIFY(run("ui_view_click", {{"at", pt(beyond)}})["ok"].get<bool>());
    QVERIFY(run("ui_view_click", {{"at", pt(beyond.Translated(across * 400))}})["ok"].get<bool>());
    run("ui_key", {{"key", "Escape"}});  // the line is made when it is finished
    QTRY_VERIFY(!newLines(before).empty());
    const auto first = newLines(before).front();
    const gp_Pnt start = first.first.Distance(beyond) < first.second.Distance(beyond) ? first.first : first.second;
    qInfo("extension: the line starts %.3f mm off the edge's line, %.1f mm beyond its end", lineOff(start), gp_Vec(e1, start).Dot(dir));
    QVERIFY2(lineOff(start) < 1e-3, "the line starts on the wall edge's line (延長)");
    QVERIFY(gp_Vec(e1, start).Dot(dir) > 1.0);

    // 2. 垂線の足: from a free point on the ground to the foot of the perpendicular on the edge, at a part of the edge
    //    the view shows (a part may lie under another layer of the wall).
    std::optional<gp_Pnt> seen;
    for (const double t : {0.5, 0.7, 0.85, 0.333, 0.25}) {
      const gp_Pnt q = e0.Translated(dir * (best * t));
      const snap::SnapResult r = offered(q);
      if (r.kind == snap::SnapKind::OnEdge && lineOff(r.point) < 1e-3) {
        seen = q;
        break;
      }
    }
    QVERIFY2(seen, "a part of the edge the view shows");
    const gp_Pnt along = *seen;
    before = ids();
    gp_Pnt free = along.Translated(across * 600);
    free.SetZ(0.0);  // where a click on nothing lands
    QVERIFY(run("ui_view_click", {{"at", pt(free)}})["ok"].get<bool>());
    QVERIFY(run("ui_view_hover", {{"at", pt(along)}})["ok"].get<bool>());
    qInfo("at the foot the view shows: %s", snap::toString(w.viewport().shownSnap().kind));
    QCOMPARE(w.viewport().shownSnap().kind, snap::SnapKind::PerpendicularFoot);
    QVERIFY(run("ui_view_click", {{"at", pt(along)}})["ok"].get<bool>());
    run("ui_key", {{"key", "Escape"}});
    QTRY_VERIFY(!newLines(before).empty());
    const auto second = newLines(before).front();
    const bool firstIsFoot = second.first.Distance(along) < second.second.Distance(along);
    const gp_Pnt foot = firstIsFoot ? second.first : second.second, from = firstIsFoot ? second.second : second.first;
    const double square = gp_Vec(from, foot).Normalized().Dot(dir);
    qInfo("perpendicular foot: the line ends %.3f mm off the edge's line, cos to the edge %.6f", lineOff(foot), square);
    QVERIFY2(lineOff(foot) < 1e-3, "the line ends on the wall edge's line (垂線の足)");
    QVERIFY2(std::abs(square) < 1e-6, "and meets it square");
  }
};

QTEST_MAIN(SnapsGui)
#include "test_snaps_gui.moc"
