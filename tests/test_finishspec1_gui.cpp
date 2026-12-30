// docs/lanes/finishspec1.md on the screen: the 仕上材の一覧 typed as in a spreadsheet and pasted, one use parted; the 特記仕様書's sentences
// ticked; the rule for the beams' holes. Every product and figure is made up.
#include <QtTest/QtTest>
#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QDialog>
#include <QDialogButtonBox>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QPushButton>
#include <QStandardPaths>
#include <QTabWidget>
#include <QTableWidget>
#include <QTimer>
#include <functional>
#include <nlohmann/json.hpp>
#include "MainWindow.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/BeamHoles.h"
#include "sbr/doc/FinishMaterials.h"
#include "sbr/doc/SpecInputs.h"
using namespace sbr;
using json = nlohmann::json;

class FinishSpec1Gui : public QObject {
  Q_OBJECT
  static void house(app::MainWindow& w) {
    api::CommandApi api{w.modeler()};
    const auto ok = [&](const char* command, json args) {
      const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
      if (!r.value("ok", false)) qWarning("%s", r.dump().c_str());
      return r.value("result", json::object());
    };
    ok("create_wall", {{"points", {{0, 0}, {6000, 0}, {6000, 4000}, {0, 4000}, {0, 0}}}, {"type", "exterior_siding"}, {"height", 2700}, {"base", 0}});
    const std::string id = ok("create_room", {{"at", {3000, 2000}}, {"name", "居間"}}).value("id", std::string());
    ok("set_room_finish", {{"ids", {id}}, {"floor", "架空フローリング"}, {"wall", "架空クロス"}, {"ceiling", "架空クロス"}, {"skirting", "架空巾木"}});
  }
  // Opens the window by its action and does 'work' in it.
  static bool inWindow(app::MainWindow& w, const char* action, const char* name, const std::function<void(QDialog*)>& work) {
    bool seen = false;
    QTimer poll;
    poll.setInterval(20);
    connect(&poll, &QTimer::timeout, &w, [&] {
      auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
      if (!dialog || dialog->objectName() != QLatin1String(name)) return;
      poll.stop();
      seen = true;
      work(dialog);
      if (dialog->isVisible()) seen = false, dialog->reject();
    });
    poll.start();
    auto* a = w.findChild<QAction*>(QLatin1String(action));
    if (!a)  // one with no name: by its words
      for (QAction* other : w.findChildren<QAction*>())
        if (other->text().startsWith(QString::fromUtf8(action))) a = other;
    if (!a) return false;
    a->trigger();
    return seen;
  }
  static void shot(QWidget* of, const char* name) {
    if (const QString folder = qEnvironmentVariable("SBR_FINISHSPEC1_SHOTS"); !folder.isEmpty()) QApplication::processEvents(), of->grab().save(folder + QLatin1Char('/') + QLatin1String(name));
  }
  static int rowOf(const QTableWidget* t, const char* material) {
    for (int r = 0; r < t->rowCount(); ++r)
      if (t->item(r, 1)->text() == QString::fromUtf8(material)) return r;
    return -1;
  }
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void theMaterialsAreTypedAndPasted() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    house(w);
    auto& m = w.modeler();
    const auto steps = m.history().undoCount();
    QString first, second, pasted, moved, undone, others;
    int movedColumn = -1, rowsBefore = 0, rowsAfter = 0, atRow = -1;
    const bool seen = inWindow(w, "finishMaterialsAction", "finishMaterialsDialog", [&](QDialog* dialog) {
      auto* t = dialog->findChild<QTableWidget*>(QStringLiteral("finishMaterialsTable"));
      auto* split = dialog->findChild<QPushButton*>(QStringLiteral("finishMaterialsSplit"));
      if (!t || !split || t->rowCount() < 3) return;
      // Typed straight in: Enter goes down, Tab to the right.
      t->setFocus();
      t->setCurrentCell(0, 4);
      QTest::keyClicks(t, QStringLiteral("a"));
      auto* editor = t->viewport()->findChild<QLineEdit*>();
      if (!editor) return;
      QTest::keyClicks(editor, QStringLiteral("b"));
      QTest::keyClick(editor, Qt::Key_Return);
      QApplication::processEvents();
      first = t->item(0, 4)->text();
      atRow = t->currentRow();
      QTest::keyClicks(t, QStringLiteral("c"));
      editor = t->viewport()->findChild<QLineEdit*>();
      if (!editor) return;
      QTest::keyClick(editor, Qt::Key_Tab);
      QApplication::processEvents();
      second = t->item(1, 4)->text();
      movedColumn = t->currentColumn();
      if (auto* still = t->viewport()->findChild<QLineEdit*>()) QTest::keyClick(still, Qt::Key_Escape);
      // A spreadsheet's block with the material's column: the row whose name differs is left alone.
      const int cloth = rowOf(t, "架空クロス");
      if (cloth < 0) return;
      t->setCurrentCell(cloth, 1);
      QApplication::clipboard()->setText(QStringLiteral("架空クロス\t\t\t架空壁紙\tKA-1\t白\n別の材\t\t\tx\tx\tx\n"));
      QTest::keySequence(t, QKeySequence::Paste);
      pasted = t->item(cloth, 5)->text();
      others = dialog->findChild<QLabel*>(QStringLiteral("finishMaterialsTold"))->text();
      t->setCurrentCell(cloth, 6);
      QTest::keyClick(t, Qt::Key_Delete);
      QTest::keySequence(t, QKeySequence::Undo);
      undone = t->item(cloth, 6)->text();
      shot(dialog, "materials.png");
      // The ceiling's alone in another colour.
      t->setCurrentCell(cloth, 4);
      rowsBefore = t->rowCount();
      QMetaObject::invokeMethod(split->menu(), "aboutToShow");
      for (QAction* a : split->menu()->actions())
        if (a->text().contains(QStringLiteral("天井"))) {
          a->trigger();
          break;
        }
      rowsAfter = t->rowCount();
      moved = t->item(t->currentRow(), 5)->text();
      t->item(t->currentRow(), 6)->setText(QStringLiteral("灰"));
      shot(dialog, "materials_split.png");
      dialog->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok)->click();
    });
    QVERIFY(seen);
    QCOMPARE(first, QStringLiteral("ab"));
    QCOMPARE(atRow, 1);
    QCOMPARE(second, QStringLiteral("c"));
    QCOMPARE(movedColumn, 5);
    QCOMPARE(pasted, QStringLiteral("KA-1"));
    QVERIFY2(others.contains(QStringLiteral("1 行は、材の名前が違う")), qPrintable(others));
    QCOMPARE(undone, QStringLiteral("白"));
    QCOMPARE(rowsAfter, rowsBefore + 1);
    QCOMPARE(moved, QStringLiteral("KA-1"));  // it starts as the rest is
    QCOMPARE(m.history().undoCount(), steps + 1);
    int whites = 0, greys = 0;
    for (const auto& r : doc::finishList(m.document()).rows)
      if (r.material == "架空クロス") whites += r.product.color == "白", greys += r.product.color == "灰";
    QCOMPARE(whites, 1);
    QCOMPARE(greys, 1);
    QVERIFY(m.undo());
    QVERIFY(doc::finishEntriesOf(m.document()).empty());
  }

  // Lane workset3: what a wallpaper is not asked is shown as such (its coat), and can be typed all the same; its colour is asked.
  void whatAMaterialDoesNotHaveIsShown() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    house(w);
    int coat = -1, colour = -1;
    for (int k = 0; k < static_cast<int>(doc::finishFields().size()); ++k) {
      if (doc::finishFields()[k].of == &doc::FinishProduct::coat) coat = 4 + k;
      if (doc::finishFields()[k].of == &doc::FinishProduct::color) colour = 4 + k;
    }
    QVERIFY(coat > 0 && colour > 0);
    QString told, asked, floor;
    bool editable = false;
    QVERIFY(inWindow(w, "finishMaterialsAction", "finishMaterialsDialog", [&](QDialog* dialog) {
      auto* t = dialog->findChild<QTableWidget*>(QStringLiteral("finishMaterialsTable"));
      const int cloth = t ? rowOf(t, "架空クロス") : -1, boards = t ? rowOf(t, "架空フローリング") : -1;
      if (cloth < 0 || boards < 0) return;
      told = t->item(cloth, coat)->toolTip(), asked = t->item(cloth, colour)->toolTip(), floor = t->item(boards, coat)->toolTip();
      editable = t->item(cloth, coat)->flags() & Qt::ItemIsEditable;
      t->item(cloth, coat)->setText(QStringLiteral("織物調"));
      shot(dialog, "materials_asked.png");
      dialog->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok)->click();
    }));
    QVERIFY2(told.contains(QStringLiteral("選ばない欄")), qPrintable(told));
    QVERIFY(asked.isEmpty());
    QVERIFY(floor.isEmpty());
    QVERIFY(editable);
    bool kept = false;
    for (const auto& r : doc::finishList(w.modeler().document()).rows) kept = kept || (r.material == "架空クロス" && r.product.coat == "織物調");
    QVERIFY(kept);
  }

  // The sets of the files given, for a person to look at (SBR_FINISHSPEC1_FILES="a.sbr;b.sbr", the PDFs beside them).
  void theFilesSets() {
    const QString files = qEnvironmentVariable("SBR_FINISHSPEC1_FILES");
    if (files.isEmpty()) QSKIP("SBR_FINISHSPEC1_FILES not given (pictures only)");
    for (const QString& path : files.split(QLatin1Char(';'), Qt::SkipEmptyParts)) {
      app::MainWindow w;
      w.show();
      QVERIFY(QTest::qWaitForWindowExposed(&w));
      QVERIFY2(w.openFile(path), qPrintable(path));
      QVERIFY(w.saveDrawingSet(path + QStringLiteral(".pdf")) > 0);
      for (const auto& [action, name] : std::vector<std::pair<const char*, const char*>>{{"finishMaterialsAction", "finishMaterialsDialog"}, {"specInputsAction", "specInputsDialog"}})
        QVERIFY(inWindow(w, action, name, [&, title = name](QDialog* dialog) {
          if (auto* tabs = dialog->findChild<QTabWidget*>(QStringLiteral("specInputsTabs"))) tabs->setCurrentIndex(3);
          QApplication::processEvents();
          dialog->grab().save(path + QLatin1Char('.') + QLatin1String(title) + QStringLiteral(".png"));
          dialog->reject();
        }));
    }
  }

  void theSentencesAreTicked() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    house(w);
    int tab = -1;
    bool ticked = false;
    const bool seen = inWindow(w, "specInputsAction", "specInputsDialog", [&](QDialog* dialog) {
      auto* tabs = dialog->findChild<QTabWidget*>(QStringLiteral("specInputsTabs"));
      auto* open = dialog->findChild<QTableWidget*>(QStringLiteral("specInputsOpen"));
      auto* count = dialog->findChild<QLineEdit*>(QStringLiteral("specBlank_erection_plumb_count"));
      auto* box = dialog->findChild<QCheckBox*>(QStringLiteral("specSentence_erection_plumb"));
      auto* contract = dialog->findChild<QCheckBox*>(QStringLiteral("specSentence_warranty_contract"));
      if (!tabs || !open || !count || !box || !contract) return;
      tabs->setCurrentIndex(2);
      for (int i = 0; i < open->rowCount(); ++i)
        if (open->item(i, 1)->text() == QStringLiteral("建方の精度")) open->setCurrentCell(i, 0);
      dialog->findChild<QPushButton*>(QStringLiteral("specInputsGo"))->click();
      tab = tabs->currentIndex();
      QTest::keyClicks(count, QStringLiteral("4"));
      ticked = box->isChecked();
      contract->click();
      shot(dialog, "clauses.png");
      dialog->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok)->click();
    });
    QVERIFY(seen);
    QCOMPARE(tab, 3);
    QVERIFY(ticked);
    const auto now = doc::specInputsOf(w.modeler().document());
    QCOMPARE(now.clauses.size(), std::size_t(2));
    QCOMPARE(now.clauses.at("erection_plumb").at("count"), std::string("4"));
  }

  void theBeamsHolesAreGivenWithTheirSource() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    house(w);
    bool stayed = false;
    const auto steps = w.modeler().history().undoCount();
    const bool seen = inWindow(w, "構造・材料の入力", "structureInputsDialog", [&](QDialog* dialog) {
      auto* tabs = dialog->findChild<QTabWidget*>(QStringLiteral("structureInputsTabs"));
      auto* size = dialog->findChild<QLineEdit*>(QStringLiteral("beamHole_size"));
      auto* source = dialog->findChild<QLineEdit*>(QStringLiteral("beamHole_source"));
      if (!tabs || !size || !source) return;
      tabs->setCurrentIndex(tabs->count() - 1);
      size->setText(QStringLiteral("径 77 まで"));
      auto* yes = dialog->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok);
      yes->click();  // without its source it is not taken
      stayed = dialog->isVisible();
      source->setText(QStringLiteral("架空の指示書"));
      shot(dialog, "holes.png");
      yes->click();
    });
    QVERIFY(seen);
    QVERIFY(stayed);
    QCOMPARE(doc::beamHolesOf(w.modeler().document()).size, std::string("径 77 まで"));
    QCOMPARE(w.modeler().history().undoCount(), steps + 1);
  }
};

QTEST_MAIN(FinishSpec1Gui)
#include "test_finishspec1_gui.moc"
