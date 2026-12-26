// Lane owner-small (A1-16, docs/406 1A, docs/lanes/owner-small.md): the timber frame dialog shows how the through columns
// (通し柱) are chosen, right under 階数: 隅と要所 (key, the default since lane posts), 2階の外周の柱を全部 (perimeter), 2階の隅の 4 本だけ (corners) or
// 通り芯の点を指定 (a table of grid points), each with what it means as its tooltip. The input is through_columns, the
// same the AI gives generate_frame. Reopened, the dialog shows what is stored; back to the default, the input goes.
#include <QtTest/QtTest>
#include <QAction>
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QMessageBox>
#include <QPushButton>
#include <QSpinBox>
#include <QStandardPaths>
#include <QTableWidget>
#include <functional>
#include <set>
#include <nlohmann/json.hpp>
#include "MainWindow.h"
using namespace sbr;
using json = nlohmann::json;

namespace {
void whenDialog(const QString& name, std::function<void(QDialog*)> step) {
  auto* timer = new QTimer;
  QObject::connect(timer, &QTimer::timeout, [timer, name, step] {
    auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
    if (!dialog || dialog->objectName() != name) return;
    timer->stop();
    timer->deleteLater();
    step(dialog);
  });
  timer->start(50);
}
void failOnMessageBoxes(QString* said) {
  auto* timer = new QTimer;
  QObject::connect(timer, &QTimer::timeout, [said] {
    if (auto* box = qobject_cast<QMessageBox*>(QApplication::activeModalWidget())) {
      *said += box->windowTitle() + QStringLiteral(": ") + box->text() + QStringLiteral("\n");
      box->reject();
    }
  });
  timer->start(200);
}
std::set<std::pair<int, int>> rowsOf(QTableWidget* table) {
  std::set<std::pair<int, int>> out;
  for (int r = 0; r < table->rowCount(); ++r)
    out.insert({qobject_cast<QSpinBox*>(table->cellWidget(r, 0))->value(),
                qobject_cast<QSpinBox*>(table->cellWidget(r, 1))->value()});
  return out;
}
}  // namespace

class OwnerSmallGui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }
  void throughColumnsAreChosenInTheDialog() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    QString boxes;
    failOnMessageBoxes(&boxes);
    const auto made = m.generateFrame(R"({"inputs":{"x_bays":4,"y_bays":3,"storeys":2}})");
    QVERIFY2(made, made.error().c_str());
    const std::string frame = json::parse(*made).at("frame");
    const auto inputs = [&] {
      return json::parse(std::get<doc::GroupNode>(m.document().find(frame)->recipe.base).constructionFrame).at("inputs");
    };
    const auto kindOf = [&](const std::string& key) {
      for (const auto& o : m.document().objects())
        if (o.attributes.count("frame_key") && o.attributes.at("frame_key") == key && o.attributes.count("kind"))
          return o.attributes.at("kind");
      return std::string();
    };
    // lane posts (D-15): the default is key, the corners only on a rectangle; the middle of the south side is a 管柱 pair
    QCOMPARE(kindOf("column/2/0/1"), std::string("column"));
    QCOMPARE(kindOf("column/0/0/1"), std::string("through_column"));
    auto* action = w.findChild<QAction*>(QStringLiteral("timberFrameAction"));
    QVERIFY(action);
    const auto run = [&](std::function<bool(QDialog*)> step) {
      w.setSelection({frame});
      bool seen = false;
      whenDialog(QStringLiteral("timberFrameDialog"), [&](QDialog* dialog) {
        seen = step(dialog);
        if (!seen) {
          dialog->reject();
          return;
        }
        dialog->findChild<QPushButton*>(QStringLiteral("timberPreview"))->click();
      });
      action->trigger();
      if (!seen) return false;
      if (!w.hasPendingProposal()) return false;
      w.applyProposal();
      return !w.hasPendingProposal();
    };
    const auto widgets = [](QDialog* d) {
      return std::make_tuple(d->findChild<QComboBox*>(QStringLiteral("timberThroughColumns")),
                             d->findChild<QTableWidget*>(QStringLiteral("timberThroughPoints")),
                             d->findChild<QComboBox*>(QStringLiteral("timberStoreys")));
    };

    // 1. The default shown with its meaning; the points table off. 1 storey: the choice is off. Choose corners.
    QVERIFY2(run([&](QDialog* d) {
               auto [through, points, storeys] = widgets(d);
               if (!through || !points || !storeys) return false;
               bool good = through->currentData().toString() == QStringLiteral("key") && through->isEnabled() &&
                           !points->isEnabled() && through->count() == 4 && !through->toolTip().isEmpty();
               for (int i = 0; i < through->count(); ++i)
                 good = good && !through->itemData(i, Qt::ToolTipRole).toString().isEmpty();
               storeys->setCurrentIndex(storeys->findData(1));
               good = good && !through->isEnabled();
               storeys->setCurrentIndex(storeys->findData(2));
               through->setCurrentIndex(through->findData(QStringLiteral("corners")));
               return good && through->isEnabled() && !points->isEnabled();
             }),
             qPrintable(w.lastError() + boxes));
    QCOMPARE(inputs().at("through_columns"), json("corners"));
    QCOMPARE(kindOf("column/2/0/1"), std::string("column"));  // now a pair of 管柱
    QCOMPARE(kindOf("column/0/0/1"), std::string("through_column"));

    // 2. Reopened, corners shown; 点を指定 starts from the frame's four through columns; leave out the south-east one.
    QVERIFY2(run([&](QDialog* d) {
               auto [through, points, storeys] = widgets(d);
               if (through->currentData().toString() != QStringLiteral("corners")) return false;
               through->setCurrentIndex(through->findData(QStringLiteral("points")));
               const std::set<std::pair<int, int>> corners{{0, 0}, {4, 0}, {4, 3}, {0, 3}};
               if (!points->isEnabled() || rowsOf(points) != corners) return false;
               for (int r = 0; r < points->rowCount(); ++r)
                 if (qobject_cast<QSpinBox*>(points->cellWidget(r, 0))->value() == 4 &&
                     qobject_cast<QSpinBox*>(points->cellWidget(r, 1))->value() == 0) {
                   points->setCurrentCell(r, 0);
                   points->removeRow(r);
                   break;
                 }
               return points->rowCount() == 3;
             }),
             qPrintable(w.lastError() + boxes));
    const json given = inputs().at("through_columns");
    QVERIFY(given.is_array());
    QCOMPARE(given.size(), std::size_t(3));
    QCOMPARE(kindOf("column/4/0/1"), std::string("column"));

    // 3. Reopened, the points shown; perimeter (written: it is not the default now): the outline is through columns.
    QVERIFY2(run([&](QDialog* d) {
               auto [through, points, storeys] = widgets(d);
               const std::set<std::pair<int, int>> three{{0, 0}, {4, 3}, {0, 3}};
               if (through->currentData().toString() != QStringLiteral("points") || rowsOf(points) != three) return false;
               through->setCurrentIndex(through->findData(QStringLiteral("perimeter")));
               return !points->isEnabled();
             }),
             qPrintable(w.lastError() + boxes));
    QCOMPARE(inputs().at("through_columns"), json("perimeter"));
    QCOMPARE(kindOf("column/2/0/1"), std::string("through_column"));
    QCOMPARE(kindOf("column/4/0/1"), std::string("through_column"));

    // 4. Back to the default (key): the input goes, the corners only.
    QVERIFY2(run([&](QDialog* d) {
               auto [through, points, storeys] = widgets(d);
               if (through->currentData().toString() != QStringLiteral("perimeter")) return false;
               through->setCurrentIndex(through->findData(QStringLiteral("key")));
               return !points->isEnabled();
             }),
             qPrintable(w.lastError() + boxes));
    QVERIFY(!inputs().contains("through_columns"));
    QCOMPARE(kindOf("column/2/0/1"), std::string("column"));
    QCOMPARE(kindOf("column/4/0/1"), std::string("through_column"));

    // 5. Lane posts (D-16): the members under the balconies and bay windows, on by default; off is written, on again removes it.
    QVERIFY2(run([&](QDialog* d) {
               auto* box = d->findChild<QCheckBox*>(QStringLiteral("timberOverhangMembers"));
               if (!box || !box->isChecked() || box->toolTip().isEmpty()) return false;
               box->setChecked(false);
               return true;
             }),
             qPrintable(w.lastError() + boxes));
    QCOMPARE(inputs().at("overhang_members"), json("off"));
    QVERIFY2(run([&](QDialog* d) {
               auto* box = d->findChild<QCheckBox*>(QStringLiteral("timberOverhangMembers"));
               if (!box || box->isChecked()) return false;
               box->setChecked(true);
               return true;
             }),
             qPrintable(w.lastError() + boxes));
    QVERIFY(!inputs().contains("overhang_members"));
    QVERIFY2(boxes.isEmpty(), qPrintable(boxes));
    w.close();
  }
};

QTEST_MAIN(OwnerSmallGui)
#include "test_owner_small_gui.moc"
