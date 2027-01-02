// docs/lanes/uiwin5.md: every window of the menus looked at as a designer who opens it for the first time: what a machine can
// see of it (one button Enter presses, no words cut off, all of it on the screen), and the ways from a list to the thing.
//   SBR_UIWIN5_SHOTS=folder  also keeps a picture of each window (and each tab), and what was found, in the folder.
//   SBR_UIWIN5_MODEL=file    the model they are opened on (default: example H)   SBR_UIWIN5_ONLY=regex  the windows
#include <QtTest/QtTest>
#include <QAction>
#include <QAbstractButton>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDir>
#include <QFile>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFormLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QProgressDialog>
#include <QPushButton>
#include <QRegularExpression>
#include <QScreen>
#include <QScrollArea>
#include <QStandardPaths>
#include <QStyle>
#include <QTabWidget>
#include <QTableWidget>
#include <QTextDocument>
#include <QTemporaryDir>
#include <QTimer>
#include <QVBoxLayout>
#include <Bnd_Box.hxx>
#include <functional>
#include "InputLinks.h"
#include "MainWindow.h"
#include "OpeningGrips.h"
#include "RowPlaces.h"
#include "StatusGuide.h"
#include "Viewport.h"
#include "WindowFit.h"
#include "sbr/doc/EnvelopeInputs.h"
#include "sbr/doc/EnvelopePerformance.h"
#include "sbr/doc/FireSpread.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
using namespace sbr;
using app::MainWindow;

namespace {
QString plain(const QString& words) {
  if (!Qt::mightBeRichText(words)) return words;
  QTextDocument d;
  d.setHtml(words);
  return d.toPlainText();
}
QString start(const QString& words) { return plain(words).simplified().left(40); }

// What a machine can see of a window: each line 「kind: where: words」.
QStringList faultsOf(const QDialog* d) {
  QStringList out;
  int defaults = 0;
  QStringList named;
  for (const auto* b : d->findChildren<QPushButton*>())
    if (b->isVisible() && b->isDefault()) ++defaults, named << b->text();
  if (defaults > 1) out << QStringLiteral("defaults: %1").arg(named.join(QStringLiteral(" / ")));
  for (const auto* l : d->findChildren<QLabel*>()) {
    if (!l->isVisible() || l->text().isEmpty() || !l->pixmap(Qt::ReturnByValue).isNull()) continue;
    const QSize has = l->contentsRect().size();
    if (l->wordWrap() ? l->heightForWidth(l->width()) > l->height() + 2 : l->sizeHint().width() > l->width() + 2 || l->sizeHint().height() > l->height() + 2)
      out << QStringLiteral("cut label: %1: %2 (%3x%4)").arg(l->objectName(), start(l->text())).arg(has.width()).arg(has.height());
  }
  for (const auto* b : d->findChildren<QAbstractButton*>())
    if (b->isVisible() && !b->text().isEmpty() && b->width() + 2 < b->minimumSizeHint().width())
      out << QStringLiteral("cut button: %1: %2").arg(b->objectName(), b->text());
  for (const auto* c : d->findChildren<QComboBox*>())
    if (c->isVisible() && !c->isEditable()) {
      QStyleOptionComboBox o;
      o.initFrom(c);
      const int room = c->style()->subControlRect(QStyle::CC_ComboBox, &o, QStyle::SC_ComboBoxEditField, c).width();
      if (c->fontMetrics().horizontalAdvance(c->currentText()) > room) out << QStringLiteral("cut choice: %1: %2").arg(c->objectName(), start(c->currentText()));
    }
  for (const auto* t : d->findChildren<QTableWidget*>()) {
    if (!t->isVisible()) continue;
    int cut = 0;
    QString first;
    for (int r = 0; r < t->rowCount(); ++r)
      for (int c = 0; c < t->columnCount(); ++c)
        if (const auto* i = t->item(r, c); i && !t->isRowHidden(r) && !t->isColumnHidden(c)) {
          const QRect box = QFontMetrics(t->font()).boundingRect(QRect(0, 0, t->wordWrap() ? t->columnWidth(c) - 8 : 100000, 100000), t->wordWrap() ? Qt::TextWordWrap : 0, i->text());
          if (box.width() + 6 > t->columnWidth(c) || box.height() > t->rowHeight(r) + 1) {
            if (cut++ == 0) first = start(i->text());
          }
        }
    if (cut) out << QStringLiteral("cut cells: %1: %2 of %3x%4, first %5").arg(t->objectName()).arg(cut).arg(t->rowCount()).arg(t->columnCount()).arg(first);
    for (int c = 0; c < t->columnCount(); ++c)
      if (const auto* h = t->horizontalHeaderItem(c); h && !t->isColumnHidden(c) && !t->horizontalHeader()->isHidden()) {
        int wide = 0;
        for (const QString& line : h->text().split(QLatin1Char('\n'))) wide = std::max(wide, t->horizontalHeader()->fontMetrics().horizontalAdvance(line));
        if (wide + 4 > t->columnWidth(c)) out << QStringLiteral("cut head: %1: %2").arg(t->objectName(), start(h->text()));
      }
  }
  const QRect screen = d->screen()->availableGeometry();
  if (d->width() > screen.width() || d->height() > screen.height())
    out << QStringLiteral("off the screen: %1x%2 on %3x%4").arg(d->width()).arg(d->height()).arg(screen.width()).arg(screen.height());
  return out;
}

// Opens a window by its action and works on it; what opens over it is closed.
bool inWindow(QAction* act, MainWindow& window, const std::function<void(QDialog*)>& work) {
  bool opened = false;
  QTimer timer;
  QObject::connect(&timer, &QTimer::timeout, &window, [&] {
    auto* d = qobject_cast<QDialog*>(QApplication::activeModalWidget());
    if (!d || qobject_cast<QProgressDialog*>(d)) return;  // lane guispeed1: the wait before the window is not the window
    if (opened) {
      d->reject();
      return;
    }
    opened = true;
    QTest::qWait(150);
    if (QPointer<QDialog> kept = d; kept && kept->isVisible()) {
      work(d);
      if (kept && kept->isVisible()) kept->reject();
    }
  });
  timer.start(60);
  act->trigger();
  QTest::qWait(50);
  return opened;
}
void eachMenuAction(QMenu* menu, const QString& path, const std::function<void(QAction*, const QString&)>& work) {
  for (QAction* a : menu->actions()) {
    if (a->isSeparator()) continue;
    const QString name = path + QStringLiteral(" › ") + a->text().remove(QRegularExpression(QStringLiteral("\\(&.\\)")));
    if (a->menu()) eachMenuAction(a->menu(), name, work);
    else work(a, name);
  }
}
void openH(MainWindow& w) {
  w.resize(1200, 760);
  w.show();
  QTest::qWait(100);
  QVERIFY(w.openFile(QStringLiteral(SBR_SOURCE_DIR "/examples/example_h.sbr")));
  w.startNewProject();
  QTest::qWait(100);
}
QAction* actionNamed(MainWindow& w, const QString& start) {
  QAction* found = nullptr;
  for (QAction* top : w.menuBar()->actions())
    if (top->menu())
      eachMenuAction(top->menu(), QString(), [&](QAction* a, const QString&) {
        if (!found && a->text().contains(start)) found = a;
      });
  for (QAction* a : w.findChildren<QAction*>())  // a button's own menu (建築 › …)
    if (!found && a->text().contains(start)) found = a;
  if (!found) qFatal("no action %s", qPrintable(start));
  return found;
}
// With SBR_UIWIN5_SHOTS: the screen as it is (for docs/lanes/uiwin5.md).
void keepPicture(MainWindow& w, const QString& name) {
  const QString folder = qEnvironmentVariable("SBR_UIWIN5_SHOTS");
  if (folder.isEmpty()) return;
  QTest::qWait(300);
  w.screen()->grabWindow(0, 0, 0, w.width(), w.height()).save(folder + QLatin1Char('/') + name + QStringLiteral(".png"));
}
// The middle of the thing is on the screen.
void seen(MainWindow& w, const std::string& id) {
  const doc::Object* o = w.modeler().document().find(id);
  QVERIFY(o);
  const Bnd_Box box = w.modeler().document().worldBounds(*o);
  if (box.IsVoid()) return;
  const gp_Pnt a = box.CornerMin(), b = box.CornerMax();
  QTRY_VERIFY(w.viewport().rect().contains(w.viewport().toWidget(gp_Pnt((a.X() + b.X()) / 2, (a.Y() + b.Y()) / 2, (a.Z() + b.Z()) / 2))));
}
}  // namespace

class UiWin5Gui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  // 木造の壁量: the heads of its tabs take a line; the verdicts are in sight with the inputs.
  void wallQuantityVerdictsInSight() {
    MainWindow w;
    openH(w);
    QVERIFY(inWindow(actionNamed(w, QStringLiteral("木造の壁量")), w, [&](QDialog* d) {
      auto* tabs = d->findChild<QTabWidget*>();
      QVERIFY(tabs);
      for (int i = 0; i < tabs->count(); ++i) {
        tabs->setCurrentIndex(i);
        QTest::qWait(60);
        for (const auto* note : tabs->widget(i)->findChildren<app::DetailNote*>())
          if (note->isVisible())
            QVERIFY2(note->height() <= note->fontMetrics().lineSpacing() * 3,
                     qPrintable(QStringLiteral("tab %1: %2 px, line %3 min %4 hint %5, own min %6 hint %7 max %8").arg(i).arg(note->height()).arg(note->line()->height()).arg(note->line()->minimumHeight())
                                    .arg(note->line()->sizeHint().height()).arg(note->minimumSizeHint().height()).arg(note->sizeHint().height()).arg(note->rest()->minimumHeight())));
      }
      auto* verdict = d->findChild<QLabel*>(QStringLiteral("wallQuantityVerdict"));
      QVERIFY(verdict && verdict->isVisible());
      QVERIFY2(verdict->text().contains(QStringLiteral("1階")) && verdict->text().contains(QStringLiteral("✓")), qPrintable(verdict->text()));
      auto* results = d->findChild<QTableWidget*>(QStringLiteral("wallQuantityResults"));
      emit verdict->linkActivated(QStringLiteral("results"));
      QTest::qWait(50);
      QVERIFY(!results->visibleRegion().isEmpty());
    }));
  }

  // The 「表」 window: every table by name in a list; the table keeps its rows beside long notes; states marked.
  void scheduleListAndRoom() {
    MainWindow w;
    openH(w);
    QVERIFY(inWindow(actionNamed(w, QStringLiteral("表（建具表")), w, [&](QDialog* d) {
      auto* tabs = d->findChild<QTabWidget*>(QStringLiteral("schedulesTabs"));
      auto* list = d->findChild<QListWidget*>(QStringLiteral("schedulesList"));
      QVERIFY(tabs && list);
      QSet<int> named;
      for (int i = 0; i < list->count(); ++i) named << list->item(i)->data(Qt::UserRole).toInt();
      named.remove(-1);
      QCOMPARE(static_cast<int>(named.size()), tabs->count());
      auto* show = d->findChild<QPushButton*>(QStringLiteral("rowShowPlace"));
      for (int i = 0; i < list->count(); ++i) {
        const int tab = list->item(i)->data(Qt::UserRole).toInt();
        if (tab < 0) continue;
        list->setCurrentRow(i);
        QCOMPARE(tabs->currentIndex(), tab);
        QTest::qWait(20);
        QVERIFY(!show->isEnabled());  // no row picked yet
        int room = 0;
        for (const auto* t : tabs->currentWidget()->findChildren<QTableWidget*>()) room = std::max(room, t->viewport()->height() / t->verticalHeader()->defaultSectionSize());
        QVERIFY2(room >= 5, qPrintable(QStringLiteral("%1: %2 rows").arg(tabs->tabText(tab)).arg(room)));
      }
      tabs->setCurrentIndex(3);  // from the outside too (envelope: 「熱の逃げの大きい順を見る」)
      QCOMPARE(list->currentItem()->data(Qt::UserRole).toInt(), 3);
    }));
  }

  // Every row of the tables about things leads to its thing; only the totals do not.
  void everyRowHasItsPlace() {
    doc::Modeler m;
    QVERIFY(m.load(SBR_SOURCE_DIR "/examples/example_h.sbr").ok());
    const doc::Document& d = m.document();
    const auto check = [&](const char* table, int rows, int none) {
      int without = 0;
      for (int r = 0; r < rows; ++r) {
        const app::RowPlace p = app::placeOfRow(d, QLatin1String(table), r);
        if (p.empty()) ++without;
        for (const auto& id : p.things) QVERIFY2(d.find(id), table);
        for (const auto& [host, opening] : p.openings) QVERIFY2(d.find(host) && m.openingIndices(host, {opening}), table);
      }
      qInfo("%s: %d rows, %d without a place", table, rows, without);
      QVERIFY2(rows > 0, table);
      QVERIFY2(without == none, table);
      QVERIFY(app::placeOfRow(d, QLatin1String(table), rows + 50).empty());
    };
    const auto rowsOf = [&](int which) { return static_cast<int>(doc::scheduleTable(d, which).rows.size()); };
    const std::vector<std::vector<std::string>> light = doc::scheduleTable(d, 6).rows;
    check("openingTypesTable", static_cast<int>(doc::openingSchedule(d).types.size()), 0);
    check("roomScheduleTable", static_cast<int>(doc::roomSchedule(d).rows.size()), 0);
    check("finishTable", rowsOf(3), 0);
    check("daylightTable", rowsOf(6), 0);
    check("bracingWallTable", rowsOf(8), 0);
    check("airPathTable", rowsOf(14), 0);
    check("envelopeInputTable", static_cast<int>(doc::envelopeInputs(d).parts.size()), 0);
    check("floorAreaClassTable", static_cast<int>(doc::envelopeTableTargets(d, 18).size()), 0);
    check("envelopePerformanceTable", static_cast<int>(doc::envelopePerformance(d).rows.size()) + 3, 3);
    // the first of a room's rows of the 採光 table is the opening the row names
    const auto marks = doc::openingSchedule(d).rows;
    for (int r = 0; r < static_cast<int>(light.size()); ++r) {
      const app::RowPlace p = app::placeOfRow(d, QStringLiteral("daylightTable"), r);
      if (p.openings.empty()) continue;
      const auto it = std::find_if(marks.begin(), marks.end(), [&](const doc::OpeningRow& o) { return o.openingId == p.openings[0].second && o.host == p.openings[0].first; });
      QVERIFY(it != marks.end());
      QCOMPARE(QString::fromStdString(it->mark), QString::fromStdString(light[static_cast<std::size_t>(r)][4]));
    }
    // the N値 table: the column stands where the row says
    const auto joints = doc::scheduleTable(d, 15).rows;
    check("columnJointTable", static_cast<int>(joints.size()), 0);
    for (int r = 0; r < static_cast<int>(joints.size()); r += 7) {
      const app::RowPlace p = app::placeOfRow(d, QStringLiteral("columnJointTable"), r);
      const Bnd_Box box = d.worldBounds(*d.find(p.things.at(0)));
      const QStringList at = QString::fromStdString(joints[static_cast<std::size_t>(r)][2]).split(QStringLiteral(", "));
      QVERIFY(std::abs((box.CornerMin().X() + box.CornerMax().X()) / 2 - at[0].toDouble()) < 60);
      QVERIFY(std::abs((box.CornerMin().Y() + box.CornerMax().Y()) / 2 - at[1].toDouble()) < 60);
    }
  }

  // 「この場所を見る」: the window goes, the thing is selected, lit and on the screen; the window opens again on the row.
  void fromTheRowToThePlaceAndBack() {
    MainWindow w;
    openH(w);
    QAction* tables = actionNamed(w, QStringLiteral("表（建具表"));
    std::string room;
    int row = -1;
    const auto revision = w.modeler().history().revision();
    QVERIFY(inWindow(tables, w, [&](QDialog* d) {
      auto* tabs = d->findChild<QTabWidget*>(QStringLiteral("schedulesTabs"));
      tabs->setCurrentIndex(1);
      auto* t = d->findChild<QTableWidget*>(QStringLiteral("roomScheduleTable"));
      row = t->rowCount() - 1;
      room = doc::roomSchedule(w.modeler().document()).rows.back().id;
      t->selectRow(row);
      auto* show = d->findChild<QPushButton*>(QStringLiteral("rowShowPlace"));
      QVERIFY(show->isEnabled());
      show->click();
      QVERIFY(!d->isVisible());
    }));
    QTRY_VERIFY(w.viewport().checkHighlightCount() > 0 || w.selection() == std::vector<doc::ObjectId>{room});
    QCOMPARE(w.selection(), std::vector<doc::ObjectId>{room});
    seen(w, room);
    keepPicture(w, QStringLiteral("place_room"));
    QVERIFY(inWindow(tables, w, [&](QDialog* d) {
      QCOMPARE(d->findChild<QTabWidget*>(QStringLiteral("schedulesTabs"))->currentIndex(), 1);
      QCOMPARE(d->findChild<QTableWidget*>(QStringLiteral("roomScheduleTable"))->currentRow(), row);
      // and an opening: itself, not its wall
      d->findChild<QTabWidget*>(QStringLiteral("schedulesTabs"))->setCurrentIndex(0);
      auto* types = d->findChild<QTableWidget*>(QStringLiteral("openingTypesTable"));
      auto* each = d->findChild<QTableWidget*>(QStringLiteral("openingRowsTable"));
      types->selectRow(0);
      each->setFocus();
      each->selectRow(2);
      QCOMPARE(types->currentRow(), -1);  // one row at a time
      d->findChild<QPushButton*>(QStringLiteral("rowShowPlace"))->click();
    }));
    QTRY_VERIFY(w.viewport().checkHighlightCount() > 0);
    const auto openings = doc::openingSchedule(w.modeler().document()).rows;
    const auto got = app::selectedOpeningOf(w);
    QVERIFY(got);
    keepPicture(w, QStringLiteral("place_opening"));
    const app::RowPlace want = app::placeOfRow(w.modeler().document(), QStringLiteral("openingRowsTable"), 2);
    QCOMPARE(got->first, want.openings.at(0).first);
    QCOMPARE(got->second, w.modeler().openingIndices(want.openings[0].first, {want.openings[0].second})->front());
    QCOMPARE(w.modeler().history().revision(), revision);  // looking changes nothing
  }

  void roomsListLeadsToTheRoom() {
    MainWindow w;
    openH(w);
    std::string room;
    QVERIFY(inWindow(actionNamed(w, QStringLiteral("室の一覧")), w, [&](QDialog* d) {
      auto* t = d->findChild<QTableWidget*>(QStringLiteral("roomsTable"));
      room = w.modeler().rooms().at(3).id;
      t->selectRow(3);
      emit t->cellDoubleClicked(3, 0);
      QVERIFY(!d->isVisible());
    }));
    QTRY_COMPARE(w.selection(), std::vector<doc::ObjectId>{room});
    seen(w, room);
    // Its floor is lit, not only the small cross that marks it: all of it on the screen, and blue away from the cross.
    const doc::RoomInfo info = w.modeler().rooms().at(3);
    QVERIFY(info.inner.size() >= 3);
    double x = 0, y = 0;
    for (const gp_Pnt& p : info.inner) {
      QVERIFY(w.viewport().rect().contains(w.viewport().toWidget(p)));
      x += p.X() / double(info.inner.size());
      y += p.Y() / double(info.inner.size());
    }
    QTest::qWait(200);
    const gp_Pnt corner = info.inner.front();
    const QPoint at = w.viewport().toWidget(gp_Pnt(x + (corner.X() - x) * 0.6, y + (corner.Y() - y) * 0.6, corner.Z()));
    // From the view's own picture: on the screen another window may stand before it, or the screen be off.
    QTemporaryDir folder;
    const QString shot = folder.filePath(QStringLiteral("view.png"));
    QVERIFY(w.viewport().dumpImage(shot));
    const QImage view(shot);
    QVERIFY(!view.isNull());
    const QColor c = view.pixelColor(at.x() * view.width() / w.viewport().width(), at.y() * view.height() / w.viewport().height());
    keepPicture(w, QStringLiteral("place_room_list"));
    QVERIFY2(c.blue() > c.red() + 40, qPrintable(c.name()));
  }

  void memberCheckLeadsToTheMember() {
    MainWindow w;
    openH(w);
    std::string id;
    QVERIFY(inWindow(actionNamed(w, QStringLiteral("柱と梁の検定")), w, [&](QDialog* d) {
      auto* place = d->findChild<QPushButton*>(QStringLiteral("memberCheckPlace"));
      auto* apply = d->findChild<QPushButton*>(QStringLiteral("memberCheckApply"));
      auto* tabs = d->findChild<QTabWidget*>(QStringLiteral("memberCheckTabs"));
      QVERIFY(place && place->isDefault());
      tabs->setCurrentIndex(1);
      QVERIFY(apply->isDefault() && !place->isVisible());
      // Enter in a field puts the inputs in; it added a row to the forces.
      auto* forces = d->findChild<QTableWidget*>(QStringLiteral("memberForceTable"));
      const int rows = forces->rowCount();
      auto* depth = d->findChild<QLineEdit*>(QStringLiteral("memberSnowDepth"));
      depth->setFocus();
      QTest::keyClick(depth, Qt::Key_Return);
      QCOMPARE(forces->rowCount(), rows);
      tabs->setCurrentIndex(0);
      auto* t = d->findChild<QTableWidget*>(QStringLiteral("memberCheckTable"));
      t->selectRow(5);
      place->click();
      QVERIFY(!d->isVisible());
    }));
    QTRY_VERIFY(w.viewport().checkHighlightCount() > 0);
    QVERIFY(!w.selection().empty());
    seen(w, w.selection().front());
  }

  // Enter in a field of these windows did another thing than the window's own.
  void enterDoesTheWindowsOwnThing() {
    MainWindow w;
    openH(w);
    for (const auto& [name, never] : {std::pair{"確認済の図書", "凍結する"}, std::pair{"地階の判定", "主要用途"}, std::pair{"一次エネの設備と計算", "XML"},
                                      std::pair{"配筋・人通口", "人通口を足す"}}) {
      QVERIFY2(inWindow(actionNamed(w, QString::fromUtf8(name)), w, [&, never = never](QDialog* d) {
        for (const auto* b : d->findChildren<QPushButton*>())
          if (b->isVisible() && b->isDefault()) QVERIFY2(!b->text().contains(QString::fromUtf8(never)), qPrintable(b->text()));
        QVERIFY2(faultsOf(d).filter(QStringLiteral("defaults")).isEmpty(), qPrintable(faultsOf(d).join(QLatin1Char('\n'))));
      }), name);
    }
  }

  // The review panel's row: the view goes to it when it is not seen.
  void fireRowIsBroughtIntoView() {
    MainWindow w;
    openH(w);
    actionNamed(w, QStringLiteral("延焼ライン・防火設備の確認"))->trigger();
    auto* t = w.findChild<QTableWidget*>(QStringLiteral("fireSpreadOpenings"));
    QVERIFY(t);
    QTRY_VERIFY(t->rowCount() > 1);
    t->setCurrentCell(-1, -1);
    Bnd_Box away;
    away.Add(gp_Pnt(200000, 200000, 0));
    away.Add(gp_Pnt(201000, 201000, 1000));
    w.viewport().fitBox(away);
    t->setCurrentCell(1, 0);
    const auto study = doc::fireSpreadStudy(w.modeler().document(), true);
    const gp_Pnt c = study.openings.at(1).row.center;
    QTRY_VERIFY(w.viewport().rect().contains(w.viewport().toWidget(c)));
  }

  // A window taller than the screen: its fields scroll, its buttons stay on the screen, Tab goes as before.
  void tallWindowKeepsItsButtons() {
    app::keepDialogsOnScreen();
    QDialog d;
    auto* all = new QVBoxLayout(&d);
    auto* form = new QFormLayout;
    all->addLayout(form);
    std::vector<QLineEdit*> fields;
    for (int i = 0; i < 80; ++i) form->addRow(QString::number(i), fields.emplace_back(new QLineEdit));
    auto* hidden = new QLabel(QStringLiteral("hidden"));
    hidden->hide();
    all->addWidget(hidden);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    all->addWidget(buttons);
    d.show();
    QVERIFY(QTest::qWaitForWindowExposed(&d));
    const QRect screen = d.screen()->availableGeometry();
    QTRY_VERIFY(d.height() <= screen.height());
    auto* ok = buttons->button(QDialogButtonBox::Ok);
    QTRY_VERIFY(screen.contains(QRect(ok->mapToGlobal(QPoint(0, 0)), ok->size())));
    QVERIFY(d.findChild<QScrollArea*>(QStringLiteral("dialogScroll")));
    QVERIFY(hidden->isHidden());
    d.activateWindow();
    fields[0]->setFocus();
    if (!QTest::qWaitForWindowActive(&d, 1000)) QApplication::setActiveWindow(&d);  // no window manager
    QTest::keyClick(fields[0], Qt::Key_Tab);
    QCOMPARE(QApplication::focusWidget(), fields[1]);
    fields[79]->setFocus();
    QTest::keyClick(fields[79], Qt::Key_Tab);
    QVERIFY(buttons->isAncestorOf(QApplication::focusWidget()));
    fields[79]->setObjectName(QStringLiteral("last"));
    QVERIFY(app::goToField(&d, QStringLiteral("last")));
    QVERIFY(!fields[79]->visibleRegion().isEmpty());
  }

  void picturesOfEveryWindow() {
    const QString folder = qEnvironmentVariable("SBR_UIWIN5_SHOTS");
    if (folder.isEmpty()) QSKIP("SBR_UIWIN5_SHOTS is not set");
    QDir().mkpath(folder);
    QFile found(folder + QStringLiteral("/found.txt"));
    QVERIFY(found.open(QIODevice::WriteOnly | QIODevice::Text));
    MainWindow w;
    w.resize(w.screen()->availableSize());
    w.show();
    QTest::qWait(300);
    const QString model = qEnvironmentVariable("SBR_UIWIN5_MODEL", QStringLiteral(SBR_SOURCE_DIR "/examples/example_h.sbr"));
    if (model != QStringLiteral("none")) QVERIFY(w.openFile(model));
    w.startNewProject();
    QTest::qWait(300);
    w.screen()->grabWindow(0).save(folder + QStringLiteral("/000_main.png"));
    const QRegularExpression only(qEnvironmentVariable("SBR_UIWIN5_ONLY", QStringLiteral(".")));
    static const QRegularExpression files(QStringLiteral("開く|名前を付けて|インポート|エクスポート|戻す|保存|終了|Web プログラムで計算|リモートMCP|不具合"));
    std::vector<std::pair<QPointer<QAction>, QString>> all;
    QSet<QAction*> seen;
    for (QAction* top : w.menuBar()->actions())
      if (top->menu())
        eachMenuAction(top->menu(), top->text().remove(QRegularExpression(QStringLiteral("\\(&.\\)"))), [&](QAction* a, const QString& name) {
          if (a->text().endsWith(QStringLiteral("...")) && !files.match(a->text()).hasMatch() && !seen.contains(a) && only.match(name).hasMatch())
            seen.insert(a), all.emplace_back(a, name);
        });
    int n = 0;
    for (const auto& [action, name] : all) {
      ++n;
      if (!action) continue;
      const QString key = QStringLiteral("%1_%2").arg(n, 3, 10, QLatin1Char('0')).arg(name.section(QStringLiteral(" › "), -1).left(18).replace(QRegularExpression(QStringLiteral("[/ .（(].*")), QString()));
      if (!action->isEnabled()) {
        found.write((key + QStringLiteral(" | disabled | ") + name + QLatin1Char('\n')).toUtf8());
        continue;
      }
      QElapsedTimer clock;
      clock.start();
      const bool opened = inWindow(action, w, [&](QDialog* d) {
        const auto look = [&](const QString& more) {
          QTest::qWait(60);
          const QString file = key + more + QStringLiteral(".png");
          d->raise();
          QTest::qWait(30);
          // What is on the screen: grab() lays the hidden tabs out first, and made an empty band that nobody sees.
          const QPoint at = d->mapToGlobal(QPoint(0, 0)) - d->screen()->geometry().topLeft();
          d->screen()->grabWindow(0, at.x(), at.y(), d->width(), d->height()).save(folder + QLatin1Char('/') + file);
          found.write((file + QStringLiteral(" | %1 | %2 | %3x%4\n").arg(d->objectName(), d->windowTitle()).arg(d->width()).arg(d->height())).toUtf8());
          QStringList buttons;
          for (const auto* b : d->findChildren<QPushButton*>())
            if (b->isVisible()) buttons << b->text() + (b->isDefault() ? QStringLiteral("*") : QString()) + (b->isEnabled() ? QString() : QStringLiteral("(off)"));
          found.write((QStringLiteral("    buttons: ") + buttons.join(QStringLiteral(" / ")) + QLatin1Char('\n')).toUtf8());
          for (const QString& f : faultsOf(d)) found.write((QStringLiteral("    ") + f + QLatin1Char('\n')).toUtf8());
        };
        look({});
        for (auto* tabs : d->findChildren<QTabWidget*>())
          for (int i = 1; tabs->isVisible() && i < tabs->count(); ++i) {
            tabs->setCurrentIndex(i);
            look(QStringLiteral("_t%1").arg(i));
          }
      });
      if (!opened) {
        QTest::qWait(400);
        w.screen()->grabWindow(0).save(folder + QLatin1Char('/') + key + QStringLiteral("_panel.png"));  // the 3D view is drawn by OCCT: not in grab()
        found.write((key + QStringLiteral(" | no dialog | ") + name + QLatin1Char('\n')).toUtf8());
      }
      found.write(QStringLiteral("    ms: %1\n").arg(clock.elapsed()).toUtf8());
      found.flush();
    }
  }
};

QTEST_MAIN(UiWin5Gui)
#include "test_uiwin5_gui.moc"
