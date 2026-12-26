// Lane intersect (G-C, docs/lanes/intersect.md), on the screen: 面の交差 (選んだ物どうし / モデル全体と) and 柔らかく with
// its one angle box, in the Edit menu and the right-click menu; one undo step each; the reason when a wall is left.
#include <QtTest/QtTest>
#include <QAction>
#include <QMenu>
#include <QMenuBar>
#include <QSpinBox>
#include <QStandardPaths>

#include <TopExp.hxx>
#include <TopTools_IndexedMapOfShape.hxx>

#include "MainWindow.h"
#include "Viewport.h"
#include "sbr/doc/Modeler.h"

using namespace sbr;
using namespace sbr::app;

namespace {

struct Scene {
  MainWindow window;
  bool setUp() {
    window.resize(1280, 860);
    window.show();
    return QTest::qWaitForWindowExposed(&window);
  }
  doc::Modeler& m() { return window.modeler(); }
  doc::ObjectId box(double x, double y, double z, double size) {
    auto id = m().createRectangle(geom::SketchPlane::ground(), size, size);
    if (!id || !m().extrude(*id, size) || !m().move({*id}, gp_Vec(x, y, z))) return {};
    return *id;
  }
  int faces(const doc::ObjectId& id) {
    TopTools_IndexedMapOfShape map;
    TopExp::MapShapes(m().document().worldShape(id), TopAbs_FACE, map);
    return map.Extent();
  }
  // The right-click menu over an empty corner of the view (the selection stays).
  QMenu* contextMenu() { return window.buildContextMenu(QPoint(3, 3)); }
};

QAction* findAction(QObject* root, const char* name) { return root->findChild<QAction*>(QString::fromLatin1(name)); }

}  // namespace

class IntersectGui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  // The Edit menu holds 面の交差 (two ways), 柔らかく, its angle box and 柔らかくを戻す.
  void editMenuHasTheActions() {
    Scene s;
    QVERIFY(s.setUp());
    QMenu* edit = nullptr;
    for (QAction* a : s.window.menuBar()->actions())
      if (a->text().startsWith(QStringLiteral("編集"))) edit = a->menu();
    QVERIFY(edit);
    QVERIFY(edit->findChild<QMenu*>(QStringLiteral("intersectMenu")));
    QVERIFY(findAction(edit, "intersectSelectionAction"));
    QVERIFY(findAction(edit, "intersectModelAction"));
    QVERIFY(findAction(edit, "softenAction"));
    QVERIFY(findAction(edit, "unsoftenAction"));
    QSpinBox* angle = edit->findChild<QSpinBox*>(QStringLiteral("softenAngleSpin"));
    QVERIFY(angle);
    QCOMPARE(angle->value(), 20);
    QCOMPARE(angle->maximum(), 180);
  }

  // Two boxes chosen, right click: 面の交差 > 選んだ物どうし divides both (one undo step takes it back).
  void contextMenuIntersectsTheSelection() {
    Scene s;
    QVERIFY(s.setUp());
    const doc::ObjectId a = s.box(0, 0, 0, 1000), b = s.box(500, 500, 500, 1000);
    QVERIFY(!a.empty() && !b.empty());
    s.window.setSelection({a, b});
    QMenu* menu = s.contextMenu();
    QAction* each = findAction(menu, "intersectSelectionAction");
    QVERIFY(each);
    each->trigger();
    QCOMPARE(s.faces(a), 9);
    QCOMPARE(s.faces(b), 9);
    QVERIFY2(s.window.statusText().contains(QStringLiteral("面を分けました")), qPrintable(s.window.statusText()));
    menu->deleteLater();
    QVERIFY(s.m().history().undo());
    QCOMPARE(s.faces(a), 6);
    QCOMPARE(s.faces(b), 6);
  }

  // A wall and a box, モデル全体と: the box is divided, the status bar says why the wall is not.
  void wallIsLeftWithTheReason() {
    Scene s;
    QVERIFY(s.setUp());
    auto walls = s.m().createWalls({gp_Pnt(0, 0, 0), gp_Pnt(4000, 0, 0)}, 120, 2400);
    QVERIFY(walls);
    const doc::ObjectId a = s.box(1000, -500, 1000, 1000);
    s.window.setSelection({walls->front(), a});
    QMenu* menu = s.contextMenu();
    QAction* model = findAction(menu, "intersectModelAction");
    QVERIFY(model);
    model->trigger();
    QVERIFY(s.faces(a) > 6);
    QVERIFY2(s.window.statusText().contains(QStringLiteral("分けていません")), qPrintable(s.window.statusText()));
    menu->deleteLater();
  }

  // 柔らかく with the angle box: 20 degrees softens a 24-sided prism's sides; 10 none; 柔らかくを戻す shows them.
  void softenWithTheAngleBox() {
    Scene s;
    QVERIFY(s.setUp());
    auto prism = s.m().createRegularPolygon(geom::SketchPlane::ground(), 1000, 24);
    QVERIFY(prism);
    QVERIFY(s.m().extrude(*prism, 2000));
    s.window.setSelection({*prism});
    QMenu* menu = s.contextMenu();
    QSpinBox* angle = menu->findChild<QSpinBox*>(QStringLiteral("softenAngleSpin"));
    QAction* soften = findAction(menu, "softenAction");
    QVERIFY(angle && soften);
    angle->setValue(10);
    QVERIFY(soften->text().contains(QStringLiteral("10°")));
    soften->trigger();
    QVERIFY(doc::softEdgeIndices(*s.m().document().find(*prism)).empty());
    const QByteArray shots = qgetenv("SBR_INTERSECT_SHOTS");  // pictures for the record when asked
    s.window.viewport().fitAll();
    s.window.viewport().syncNow();
    if (!shots.isEmpty()) s.window.viewport().dumpImage(QString::fromLocal8Bit(shots) + QStringLiteral("/soften_before.png"));
    angle->setValue(20);
    soften->trigger();
    QCOMPARE(doc::softEdgeIndices(*s.m().document().find(*prism)).size(), std::size_t(24));
    QVERIFY2(s.window.statusText().contains(QStringLiteral("24 本")), qPrintable(s.window.statusText()));
    // Shown (smooth): the view draws it without trouble.
    s.window.viewport().syncNow();
    QVERIFY(s.window.viewport().dumpImage(shots.isEmpty() ? QDir::temp().filePath(QStringLiteral("sbr_soften.png"))
                                                          : QString::fromLocal8Bit(shots) + QStringLiteral("/soften_after.png")));
    menu->deleteLater();
    QMenu* again = s.contextMenu();  // the angle stays as set
    QCOMPARE(again->findChild<QSpinBox*>(QStringLiteral("softenAngleSpin"))->value(), 20);
    findAction(again, "unsoftenAction")->trigger();
    QVERIFY(doc::softEdgeIndices(*s.m().document().find(*prism)).empty());
    again->deleteLater();
  }
};

QTEST_MAIN(IntersectGui)
#include "test_intersect_gui.moc"
