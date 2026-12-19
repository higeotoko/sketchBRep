// Lane bugfix3 (docs/lanes/bugfix3.md): the code review's screen bugs 2, 21, 28.
//  2  the wall quantity window closed (Cancel, Esc, ×) with a cell it could not read (「2730a」): the program ended;
// 21  Enter in a field that shows its special text (「未入力」, 「自動」) was refused as 「…は数値として読めません」;
// 28  where the decimal point is 「,」 the field's own text 「1690,000 mm」 was read as 1,690,000.
#include <QtTest/QtTest>
#include <QApplication>
#include <QLineEdit>
#include <QLocale>
#include <QMessageBox>
#include <QPushButton>
#include <QTimer>
#include "MainWindow.h"
#include "NumberFields.h"
#include "WallQuantityDialog.h"
using namespace sbr;
using app::NumberSpinBox;

class BugFix3Gui : public QObject {
  Q_OBJECT
 private slots:
  void aTableThatCannotBeReadIsAChangedTableNotACrash() {
    app::MainWindow window;
    window.resize(1280, 860);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    app::WallQuantityDialog dialog(&window);
    dialog.show();
    QTest::qWait(30);
    auto* height = dialog.findChild<QLineEdit*>(QStringLiteral("wallHeight"));
    QVERIFY(height);
    height->setText(QStringLiteral("2730a"));
    // Closing asks whether to keep the changed table: answered 「保存しないで閉じる」 (the question is the proof the unreadable
    // table counted as changed; before, the exception left reject() and the program ended).
    bool asked = false;
    QTimer::singleShot(100, &dialog, [&] {
      if (auto* ask = dialog.findChild<QMessageBox*>(QStringLiteral("wallQuantityUnsaved"))) {
        asked = true;
        ask->button(QMessageBox::Discard)->click();
      } else {
        QTimer::singleShot(100, &dialog, [&] {
          if (auto* again = dialog.findChild<QMessageBox*>(QStringLiteral("wallQuantityUnsaved"))) {
            asked = true;
            again->button(QMessageBox::Discard)->click();
          }
        });
      }
    });
    dialog.reject();
    QVERIFY(asked);
    QVERIFY(!dialog.isVisible());
  }

  void escapeAndTheCloseButtonDoNotEndTheProgramEither() {
    app::MainWindow window;
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    app::WallQuantityDialog dialog(&window);
    dialog.show();
    QTest::qWait(30);
    dialog.findChild<QLineEdit*>(QStringLiteral("wallHeight"))->setText(QStringLiteral("2730a"));
    QTimer::singleShot(150, &dialog, [&] {
      if (auto* ask = dialog.findChild<QMessageBox*>(QStringLiteral("wallQuantityUnsaved"))) ask->button(QMessageBox::Cancel)->click();
    });
    QTest::keyClick(&dialog, Qt::Key_Escape);  // 「戻る」: the window stays, the text stays
    QVERIFY(dialog.isVisible());
    QCOMPARE(dialog.findChild<QLineEdit*>(QStringLiteral("wallHeight"))->text(), QStringLiteral("2730a"));
    QTimer::singleShot(150, &dialog, [&] {
      if (auto* ask = dialog.findChild<QMessageBox*>(QStringLiteral("wallQuantityUnsaved"))) ask->button(QMessageBox::Discard)->click();
    });
    dialog.close();  // the × button
    QVERIFY(!dialog.isVisible());
  }

  void aFieldShowingItsSpecialTextIsLeftAloneByEnter() {
    NumberSpinBox spin(NumberSpinBox::Kind::Plain);
    spin.setRange(0, 100);
    spin.setSpecialValueText(QStringLiteral("未入力"));
    spin.setValue(0);
    spin.show();
    QVERIFY(QTest::qWaitForWindowExposed(&spin));
    spin.setFocus();
    QCOMPARE(spin.findChild<QLineEdit*>()->text(), QStringLiteral("未入力"));
    QString text = spin.findChild<QLineEdit*>()->text();
    int pos = 0;
    QCOMPARE(static_cast<QAbstractSpinBox&>(spin).validate(text, pos), QValidator::Acceptable);
    QTest::keyClick(&spin, Qt::Key_Return);
    QTest::qWait(30);
    QVERIFY2(spin.refusal().isEmpty(), qPrintable(spin.refusal()));
    QCOMPARE(spin.value(), 0.0);
    // A real mistake is still refused.
    spin.findChild<QLineEdit*>()->setText(QStringLiteral("abc"));
    QTest::keyClick(&spin, Qt::Key_Return);
    QVERIFY(!spin.refusal().isEmpty());
  }

  void aCommaDecimalPointIsNotAThousandsComma() {
    const QLocale before = QLocale();
    QLocale::setDefault(QLocale(QLocale::German, QLocale::Germany));
    {
      NumberSpinBox* spin = app::makeLengthField(1690);
      spin->show();
      QVERIFY(QTest::qWaitForWindowExposed(spin));
      const QString shown = spin->findChild<QLineEdit*>()->text();
      QVERIFY2(shown.contains(QLatin1Char(',')), qPrintable(shown));  // 「1690,000 mm」: the field's own text
      spin->setValue(1000);
      spin->findChild<QLineEdit*>()->setText(shown);
      spin->interpretText();
      QCOMPARE(spin->value(), 1690.0);  // not 1690000
      QCOMPARE(app::numberFromText(QStringLiteral("1,5")).value_or(0), 1.5);
      delete spin;
    }
    QLocale::setDefault(before);
    // Where the point is the point (Japan, C), a comma is still the thousands comma.
    QLocale::setDefault(QLocale(QLocale::Japanese, QLocale::Japan));
    QCOMPARE(app::lengthFromText(QStringLiteral("1,690")).value_or(0), 1690.0);
    QLocale::setDefault(before);
  }
};

QTEST_MAIN(BugFix3Gui)
#include "test_bugfix3_gui.moc"
