// docs/lanes/sash.md: an opening's 「サッシ...」 button opens サッシを選ぶ at the size nearest the opening; choosing 防火戸FG-H
// 単体引違い窓, the 網入り certificate and a glass shows what will go in with its sources, a glass the certificate does not
// list is greyed out, and 「開口に入れる」 puts size, 品番, U and η, ventilation and the 防火設備 in as one undo step (the
// button then reads 「サッシ ✓」).
#include <QtTest/QtTest>
#include <QApplication>
#include <QComboBox>
#include <QDialog>
#include <QLabel>
#include <QPushButton>
#include <QStandardItemModel>
#include <QStandardPaths>
#include <nlohmann/json.hpp>
#include "MainWindow.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/SashCatalog.h"
#include "sbr/doc/Schedules.h"
using namespace sbr;
using json = nlohmann::json;
class SashGui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }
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
    QTimer::singleShot(0, &w, [&] {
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
};
QTEST_MAIN(SashGui)
#include "test_sash_gui.moc"
