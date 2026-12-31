// docs/lanes/sash.md: an opening's 「サッシ...」 button opens サッシを選ぶ at the size nearest the opening; choosing 防火戸FG-H
// 単体引違い窓, the 網入り certificate and a glass shows what will go in with its sources, a glass the certificate does not
// list is greyed out, and 「開口に入れる」 puts size, 品番, U and η, ventilation and the 防火設備 in as one undo step (the
// button then reads 「サッシ ✓」).
#include <QtTest/QtTest>
#include <QApplication>
#include <QComboBox>
#include <QDialog>
#include <QCheckBox>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMouseEvent>
#include <QPushButton>
#include <QSettings>
#include <QToolButton>
#include <QStandardItemModel>
#include <QStandardPaths>
#include <nlohmann/json.hpp>
#include "GuiWindow.h"
#include "MainWindow.h"
#include "Tools.h"
#include "Viewport.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/SashCatalog.h"
#include "sbr/doc/Schedules.h"
using namespace sbr;
using json = nlohmann::json;
namespace {
void clickAt(QWidget* w, const QPoint& pos) {
  for (auto [type, button, buttons] : {std::tuple{QEvent::MouseMove, Qt::NoButton, Qt::MouseButtons(Qt::NoButton)},
                                       std::tuple{QEvent::MouseButtonPress, Qt::LeftButton, Qt::MouseButtons(Qt::LeftButton)},
                                       std::tuple{QEvent::MouseButtonRelease, Qt::LeftButton, Qt::MouseButtons(Qt::NoButton)}}) {
    QMouseEvent event(type, QPointF(pos), QPointF(w->mapToGlobal(pos)), button, buttons, Qt::NoModifier);
    QApplication::sendEvent(w, &event);
  }
  QTest::qWait(20);
}
}  // namespace
class SashGui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() {
    QStandardPaths::setTestModeEnabled(true);
    // On Windows, settings without an organisation name are neither read nor written (the app sets it in main): the
    // usual products (sash/favourites) are kept under the tests' own name.
    QCoreApplication::setOrganizationName(QStringLiteral("SketchBRepTests"));
  }
  void chooseAProductForAnOpening() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    api::CommandApi api{m};
    const auto ok = [&api](const std::string& command, const json& args) {
      const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
      if (!r.value("ok", false)) qWarning("%s", r.dump().c_str());
      return r.value("result", json());
    };
    const std::string wall = ok("create_wall", {{"points", {{0, 0}, {4000, 0}}}, {"thickness", 120}, {"height", 2700}})["ids"][0];
    ok("place_openings", {{"host", wall}, {"face_normal", {0, -1, 0}}, {"count", 1}, {"width", 760}, {"height", 720}, {"sill", 900}});
    w.setSelection({wall});
    QApplication::processEvents();
    auto* button = w.findChild<QPushButton*>(QStringLiteral("openingSash1"));
    QVERIFY(button);
    QCOMPARE(button->text(), QStringLiteral("サッシ..."));

    QString source, size, result, greyedTip;
    bool greyed = false;
    const int steps = m.history().undoCount();
    button->click();  // the dialog opens on the next turn of the event loop: answered after it
    sbr::test::whenWindow(0, &w, [&] {
      auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
      if (!dialog) return;
      auto* series = dialog->findChild<QComboBox*>(QStringLiteral("sashSeries"));
      auto* kind = dialog->findChild<QComboBox*>(QStringLiteral("sashKind"));
      auto* sizes = dialog->findChild<QComboBox*>(QStringLiteral("sashSize"));
      auto* grade = dialog->findChild<QComboBox*>(QStringLiteral("sashGrade"));
      auto* frame = dialog->findChild<QComboBox*>(QStringLiteral("sashFrame"));
      auto* glass = dialog->findChild<QComboBox*>(QStringLiteral("sashGlass"));
      auto* apply = dialog->findChild<QPushButton*>(QStringLiteral("sashApply"));
      if (!series || !kind || !sizes || !grade || !frame || !glass || !apply) return dialog->reject();
      source = dialog->findChild<QLabel*>(QStringLiteral("sashSource"))->text();
      series->setCurrentIndex(series->findData(QStringLiteral("防火戸FG-H")));
      kind->setCurrentIndex(kind->findData(QStringLiteral("fgh-sliding-zairai")));
      size = sizes->currentData().toString();  // the size nearest 760×720
      grade->setCurrentIndex(grade->findData(QStringLiteral("網入り")));
      frame->setCurrentIndex(frame->findData(QStringLiteral("ブリッジ枠")));
      // A 耐熱 glass row is greyed out under 網入り, the reason on it.
      auto* model = qobject_cast<QStandardItemModel*>(glass->model());
      for (int i = 0; model && i < glass->count(); ++i)
        if (!(model->item(i)->flags() & Qt::ItemIsEnabled)) {
          greyed = true;
          greyedTip = model->item(i)->toolTip();
          break;
        }
      glass->setCurrentIndex(glass->findData(0));
      result = dialog->findChild<QLabel*>(QStringLiteral("sashResult"))->text();
      if (const QString png = qEnvironmentVariable("SBR_SASH_PNG"); !png.isEmpty()) dialog->grab().save(png);  // to look at
      apply->click();
    });
    QTest::qWait(50);
    QTRY_VERIFY(!QApplication::activeModalWidget());
    QVERIFY2(source.contains(QStringLiteral("wood-sash-library")), qPrintable(source));
    QCOMPARE(size, QStringLiteral("lixil-fgh-sliding-zairai-mado-07407"));  // 内法 740×700 nearest 760×720
    QVERIFY(greyed);
    QVERIFY2(greyedTip.contains(QStringLiteral("認定（EB-2718-1）に無いガラス")), qPrintable(greyedTip));
    QVERIFY2(result.contains(QStringLiteral("幅 740 × 高さ 700")) && result.contains(QStringLiteral("U 2.18")) &&
                 result.contains(QStringLiteral("RWG158")) && result.contains(QStringLiteral("EB-2718-1")) &&
                 result.contains(QStringLiteral("0.248")),
             qPrintable(result));
    QCOMPARE(m.history().undoCount(), steps + 1);
    const doc::OpeningSchedule schedule = doc::openingSchedule(m.document());
    const doc::OpeningRow* row = nullptr;
    for (const auto& r : schedule.rows)
      if (r.host == wall && r.index == 1) row = &r;
    QVERIFY(row);
    QCOMPARE(row->width, 740.0);
    QCOMPARE(row->uValue, 2.18);
    QCOMPARE(QString::fromStdString(row->fireCertification), QStringLiteral("EB-2718-1"));
    QTRY_COMPARE(w.findChild<QPushButton*>(QStringLiteral("openingSash1"))->text(), QStringLiteral("サッシ ✓"));
  }
  // docs/lanes/sash.md (3): an interior door (ラシッサ) from 「サッシ...」: no frame, glass or U to choose, the result says it
  // has no U, η or 防火設備, the hand row offers the maker's 左吊元（L）／右吊元（R）, and L goes on as the hinge on the left
  // (said in the status when it changes the opening's way).
  void interiorDoorWithItsHand() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    api::CommandApi api{m};
    const auto ok = [&api](const std::string& command, const json& args) {
      const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
      if (!r.value("ok", false)) qWarning("%s", r.dump().c_str());
      return r.value("result", json());
    };
    const std::string wall = ok("create_wall", {{"points", {{0, 0}, {4000, 0}}}, {"thickness", 120}, {"height", 2700}})["ids"][0];
    ok("place_openings", {{"host", wall}, {"face_normal", {0, -1, 0}}, {"count", 1}, {"width", 780}, {"height", 2000}, {"sill", 0},
                          {"fitting", {{"type", "swing_single"}, {"hinge", "right"}, {"swing", "in"}}}});
    w.setSelection({wall});
    QApplication::processEvents();
    auto* button = w.findChild<QPushButton*>(QStringLiteral("openingSash1"));
    QVERIFY(button);
    QString result, hands;
    bool glassEmpty = false;
    button->click();
    sbr::test::whenWindow(0, &w, [&] {
      auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
      if (!dialog) return;
      auto* series = dialog->findChild<QComboBox*>(QStringLiteral("sashSeries"));
      auto* kind = dialog->findChild<QComboBox*>(QStringLiteral("sashKind"));
      auto* sizes = dialog->findChild<QComboBox*>(QStringLiteral("sashSize"));
      auto* glass = dialog->findChild<QComboBox*>(QStringLiteral("sashGlass"));
      auto* hand = dialog->findChild<QComboBox*>(QStringLiteral("sashHand"));
      auto* apply = dialog->findChild<QPushButton*>(QStringLiteral("sashApply"));
      if (!series || !kind || !sizes || !glass || !hand || !apply) return dialog->reject();
      series->setCurrentIndex(series->findData(QStringLiteral("ラシッサ")));
      kind->setCurrentIndex(kind->findData(QStringLiteral("interior-rashissa-door-standard-hata")));
      sizes->setCurrentIndex(sizes->findData(QStringLiteral("lixil-interior-rashissa-door-standard-hata-07720")));
      glassEmpty = glass->count() == 0;
      for (int i = 0; i < hand->count(); ++i) hands += hand->itemText(i) + QStringLiteral("/");
      hand->setCurrentIndex(hand->findData(QStringLiteral("L")));
      result = dialog->findChild<QLabel*>(QStringLiteral("sashResult"))->text();
      if (!apply->isEnabled()) return dialog->reject();  // refused: the result says why
      apply->click();
    });
    QTest::qWait(50);
    QTRY_VERIFY(!QApplication::activeModalWidget());
    QVERIFY(glassEmpty);
    QVERIFY2(hands.contains(QStringLiteral("左吊元（L）")) && hands.contains(QStringLiteral("右吊元（R）")), qPrintable(hands));
    QVERIFY2(result.contains(QStringLiteral("U・η・防火設備は無い")) && result.contains(QStringLiteral("651.5")), qPrintable(result));
    const json fittings = json::parse(m.document().find(wall)->attributes.at("opening_fittings"));
    QCOMPARE(QString::fromStdString(fittings.begin().value().value("hinge", std::string())), QStringLiteral("left"));
    QVERIFY2(w.statusText().contains(QStringLiteral("変えました")), qPrintable(w.statusText()));
    QCOMPARE(m.openings(wall)->front().width, 778.0);
  }

  // docs/lanes/sash.md (owner 2026-12-04): 開口を置く時に製品を選ぶ、よく使う物から. The toolbar's 「サッシ製品」 lists the
  // usual products (the fire ones apart); choosing one takes the opening tool at the product's size and sill, and a click
  // on a wall in plan puts the opening with the product on it, as one undo step. カタログから選ぶ... chooses any product
  // for placing, with its sill, and its tick adds it to the usual ones.
  void placeAProductFromTheToolbar() {
    QSettings().remove(QStringLiteral("sash/favourites"));
    app::MainWindow w;
    w.resize(1280, 860);
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    const auto wall = m.createWalls({{0, 0, 0}, {6000, 0, 0}}, 120, 2700);
    QVERIFY(wall);
    auto* vp = &w.viewport();
    doc::CameraState cam;  // as the GUI tests' fixture: the wall in the middle of the view
    cam.eye = {3000 - 6000, 0 - 8000, 9000};
    cam.target = {3000, 0, 0};
    cam.up = {0, 0, 1};
    cam.perspective = false;
    cam.scale = 16000;
    vp->restoreCamera(cam);
    QTest::qWait(50);
    vp->lockView(app::Viewport::StandardView::Top);
    vp->setWorkOffset(0);
    auto* button = w.findChild<QToolButton*>(QStringLiteral("architectureSash"));
    QVERIFY(button && button->menu());
    QMenu* menu = button->menu();
    emit menu->aboutToShow();
    QAction* usual = nullptr;
    QStringList texts;
    bool fireSection = false;
    for (QAction* a : menu->actions()) {
      texts << a->text();
      if (a->text().startsWith(QStringLiteral("防火 腰窓 引違い 16511"))) fireSection = true;
      if (a->text().startsWith(QStringLiteral("腰窓 引違い 16511"))) usual = a;
    }
    QVERIFY2(usual && fireSection, qPrintable(texts.join(QStringLiteral(" / "))));
    QVERIFY2(texts.contains(QStringLiteral("カタログから選ぶ...")), qPrintable(texts.join(QStringLiteral(" / "))));
    usual->trigger();
    QCOMPARE(w.openingTool().settings().width, 1650.0);  // 内法基準寸法 1650×1100
    QCOMPARE(w.openingTool().settings().height, 1100.0);
    QCOMPARE(w.openingTool().settings().sill, 900.0);
    QVERIFY2(w.statusText().contains(QStringLiteral("腰窓 引違い 16511")), qPrintable(w.statusText()));
    vp->syncNow();
    QTest::qWait(50);
    const int steps = m.history().undoCount();
    clickAt(vp, vp->toWidget(gp_Pnt(2000, 0, 0)));
    QVERIFY2(w.lastError().isEmpty(), qPrintable(w.lastError()));
    // A sliding window has no way to choose; if one is asked, Esc keeps it as it is.
    if (w.openingTool().choosingWay()) QTest::keyClick(vp, Qt::Key_Escape);
    QCOMPARE(m.history().undoCount(), steps + 1);
    auto sashes = doc::openingSashes(m.document(), wall->front());
    QCOMPARE(sashes.size(), std::size_t(1));
    QCOMPARE(QString::fromStdString(sashes.front().choice.product), QStringLiteral("lixil-thermos2h-sliding-zairai-mado-16511"));
    QCOMPARE(m.openings(wall->front())->front().width, 1650.0);
    QCOMPARE(m.openings(wall->front())->front().sill, 900.0);

    // カタログから選ぶ...: any product for placing, its sill typed, the tick makes it a usual one.
    emit menu->aboutToShow();
    QAction* catalog = menu->findChild<QAction*>(QStringLiteral("sashMenuCatalog"));
    QVERIFY(catalog);
    QString title;
    bool ticked = false;
    sbr::test::whenWindow(0, &w, [&] {
      auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
      if (!dialog) return;
      title = dialog->windowTitle();
      auto* series = dialog->findChild<QComboBox*>(QStringLiteral("sashSeries"));
      auto* kind = dialog->findChild<QComboBox*>(QStringLiteral("sashKind"));
      auto* sizes = dialog->findChild<QComboBox*>(QStringLiteral("sashSize"));
      auto* sill = dialog->findChild<QLineEdit*>(QStringLiteral("sashSill"));
      auto* favourite = dialog->findChild<QCheckBox*>(QStringLiteral("sashFavourite"));
      auto* apply = dialog->findChild<QPushButton*>(QStringLiteral("sashApply"));
      if (!series || !kind || !sizes || !sill || !favourite || !apply) return dialog->reject();
      series->setCurrentIndex(series->findData(QStringLiteral("サーモスⅡ-H")));
      kind->setCurrentIndex(kind->findData(QStringLiteral("thermos2h-vertical-casement-zairai")));
      sizes->setCurrentIndex(sizes->findData(QStringLiteral("lixil-thermos2h-vertical-casement-zairai-cam_latch-03613")));
      sill->setText(QStringLiteral("700"));
      favourite->setChecked(true);
      ticked = favourite->isChecked();
      apply->click();
    });
    catalog->trigger();
    QTRY_VERIFY(!QApplication::activeModalWidget());
    QCOMPARE(title, QStringLiteral("置くサッシを選ぶ"));
    QVERIFY(ticked);
    QVERIFY(QSettings().contains(QStringLiteral("sash/favourites")));
    QCOMPARE(w.openingTool().settings().width, 365.0);
    QCOMPARE(w.openingTool().settings().sill, 700.0);
    emit menu->aboutToShow();
    bool added = false;
    QStringList now;
    for (QAction* a : menu->actions()) {
      now << a->text() + (a->isChecked() ? QStringLiteral("✓") : QString());
      if (a->text().contains(QStringLiteral("縦すべり出し窓 カムラッチ 03613")) && a->isChecked()) added = true;
    }
    QVERIFY2(added, qPrintable(now.join(QStringLiteral(" / ")) + QStringLiteral(" | ") +
                               QString::fromStdString(w.openingTool().settings().sash)));
    // A size typed by the person lets the product go.
    w.openingTool().applyMeasurement(QStringLiteral("900,900"));
    QVERIFY(w.openingTool().settings().sash.empty());
    QSettings().remove(QStringLiteral("sash/favourites"));
  }
};
QTEST_MAIN(SashGui)
#include "test_sash_gui.moc"
