// Lane partdetail2 (docs/lanes/partdetail2.md): the window of a detail's materials and thicknesses, from the panel: its fields, one
// undo step, a word where a number goes is told and the window stays.
#include <QtTest/QtTest>
#include <QApplication>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QStandardPaths>
#include <QTimer>
#include <QToolButton>
#include <functional>
#include <nlohmann/json.hpp>
#include "MainWindow.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/DetailInputs.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/StandardSpecs.h"
using namespace sbr;
using json = nlohmann::json;

class PartDetail2Gui : public QObject {
  Q_OBJECT
  static json ok(api::CommandApi& api, const std::string& command, const json& args) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    if (!r.value("ok", false)) qWarning("%s", r.dump().c_str());
    return r.value("result", json());
  }
  static void whenDialog(QObject* owner, std::function<void(QDialog*)> step) {
    auto* timer = new QTimer(owner);
    connect(timer, &QTimer::timeout, owner, [timer, step] {
      auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
      if (!dialog || dialog->objectName() != QStringLiteral("detailInputsDialog")) return;
      timer->stop();
      timer->deleteLater();
      step(dialog);
      if (dialog->isVisible()) dialog->reject();
    });
    timer->start(50);
  }

 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void theStairsPartsAreTypedInOneWindow() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    api::CommandApi api{m};
    const std::string id = ok(api, "create_stair", {{"path", json::array({{0, 0}, {3000, 0}})}, {"base", 0}, {"rise", 2800}, {"width", 800}, {"risers", 15}}).at("id");
    w.setSelection({id});
    QTest::qWait(300);
    auto* button = w.findChild<QPushButton*>(QStringLiteral("detailInputs"));
    QVERIFY(button);
    QVERIFY(button->text().contains(QStringLiteral("未入力")));
    const auto steps = m.history().undoCount();
    QString wrong;
    bool stayed = false;
    whenDialog(&w, [&](QDialog* d) {
      auto* thick = d->findChild<QLineEdit*>(QStringLiteral("detail_tread_thickness"));
      auto* okay = d->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok);
      QTest::keyClicks(thick, QStringLiteral("abc"));
      QTimer::singleShot(200, d, [&] {
        if (auto* box = qobject_cast<QMessageBox*>(QApplication::activeModalWidget())) wrong = box->text(), box->accept();
      });
      okay->click();
      stayed = d->isVisible();
      thick->setText(QStringLiteral("30"));
      auto* riser = d->findChild<QComboBox*>(QStringLiteral("detail_riser_board"));
      riser->setCurrentIndex(riser->findData(QStringLiteral("yes")));
      if (const QByteArray to = qgetenv("SBR_SHOT"); !to.isEmpty()) d->grab().save(QString::fromLocal8Bit(to));
      okay->click();
    });
    button->click();  // (its window opens from the event loop)
    QTRY_VERIFY(m.history().undoCount() > steps);
    QVERIFY2(wrong.contains(QStringLiteral("は数で入れます")), qPrintable(wrong));
    QVERIFY(stayed);
    QCOMPARE(m.history().undoCount(), steps + 1);
    const auto values = doc::detailValuesOf(*m.document().find(id));
    QCOMPARE(values.number("tread_thickness").value_or(0), 30.0);
    QCOMPARE(values.words("riser_board"), std::string("yes"));
    // Opened and closed with nothing changed: no step.
    QTest::qWait(300);
    button = w.findChild<QPushButton*>(QStringLiteral("detailInputs"));
    QVERIFY(button);
    QString kept;
    whenDialog(&w, [&](QDialog* d) {
      kept = d->findChild<QLineEdit*>(QStringLiteral("detail_tread_thickness"))->text();
      d->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok)->click();
    });
    button->click();
    QTRY_VERIFY(!kept.isEmpty());
    QCOMPARE(kept, QStringLiteral("30"));
    QCOMPARE(m.history().undoCount(), steps + 1);
  }

  // Lane stdspec2: a row of the standards fills its field, goes in with its source by the window's own button, and one typed over
  // is a person's.
  void aStandardIsChosenBesideItsField() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    api::CommandApi api{m};
    const std::string id = ok(api, "create_stair", {{"path", json::array({{0, 0}, {3000, 0}})}, {"base", 0}, {"rise", 2800}, {"width", 800}, {"risers", 15}}).at("id");
    w.setSelection({id});
    QTest::qWait(300);
    const auto steps = m.history().undoCount();
    QString atFirst = QStringLiteral("?"), filled, offered;
    bool none = false;
    const auto choose = [&](QDialog* d, const QString& typed) {
      auto* field = d->findChild<QLineEdit*>(QStringLiteral("detail_bracket_pitch"));
      auto* standard = d->findChild<QToolButton*>(QStringLiteral("detailStandard_bracket_pitch"));
      none = !d->findChild<QToolButton*>(QStringLiteral("detailStandard_tread_thickness"));  // no standard for it: no button
      if (!field || !standard || standard->menu()->actions().isEmpty()) return;
      atFirst = field->text();
      offered = standard->menu()->actions().first()->text();
      standard->menu()->actions().first()->trigger();
      filled = field->text();
      if (!typed.isEmpty()) field->setText(typed);
      d->findChild<QLineEdit*>(QStringLiteral("detail_tread_material"))->setText(QStringLiteral("試験の材"));
      d->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok)->click();
    };
    whenDialog(&w, [&](QDialog* d) { choose(d, QString()); });
    w.findChild<QPushButton*>(QStringLiteral("detailInputs"))->click();
    QTRY_VERIFY(m.history().undoCount() > steps);
    QCOMPARE(atFirst, QString());  // nothing by itself
    QCOMPARE(filled, QStringLiteral("900"));
    QVERIFY2(offered.contains(QStringLiteral("建築工事標準詳細図")) && offered.contains(QStringLiteral("公的な標準")), qPrintable(offered));
    QVERIFY(none);
    QCOMPARE(m.history().undoCount(), steps + 1);
    QCOMPARE(doc::detailValuesOf(*m.document().find(id)).number("bracket_pitch").value_or(0), 900.0);
    QCOMPARE(doc::detailValuesOf(*m.document().find(id)).words("tread_material"), std::string("試験の材"));
    QCOMPARE(doc::standardMarks(m.document()).size(), std::size_t(1));
    m.history().undo();
    QVERIFY(doc::standardMarks(m.document()).empty());
    w.setSelection({});
    w.setSelection({id});
    QTest::qWait(300);
    whenDialog(&w, [&](QDialog* d) { choose(d, QStringLiteral("455")); });
    w.findChild<QPushButton*>(QStringLiteral("detailInputs"))->click();
    QTRY_VERIFY(m.history().undoCount() > steps);
    QCOMPARE(doc::detailValuesOf(*m.document().find(id)).number("bracket_pitch").value_or(0), 455.0);
    QVERIFY(doc::standardMarks(m.document()).empty());
  }
};
QTEST_MAIN(PartDetail2Gui)
#include "test_partdetail2_gui.moc"
