// docs/407: ui_list on a window whose label or text holds a long Japanese text (the 柱頭柱脚金物 tab
// of the 表 window) failed: the text was cut at 2000 / 4000 bytes, in the middle of a UTF-8
// character, and the answer could not be made into JSON.
#include <QtTest/QtTest>
#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QLabel>
#include <QSpinBox>
#include <QTextEdit>
#include <QVBoxLayout>
#include <QWidget>

#include <nlohmann/json.hpp>

#include "UiDriver.h"

using namespace sbr;

class UiDriverGui : public QObject {
  Q_OBJECT
 private slots:
  void longJapaneseTextsAreCutBetweenCharacters() {
    QWidget window;
    auto* layout = new QVBoxLayout(&window);
    // 3 bytes a character: 2000 bytes falls inside the 667th character.
    const QString longText = QString::fromUtf8("表の道（告示1460号）").repeated(200);
    auto* label = new QLabel(longText);
    label->setObjectName(QStringLiteral("longLabel"));
    layout->addWidget(label);
    auto* edit = new QTextEdit;
    edit->setObjectName(QStringLiteral("longEdit"));
    edit->setPlainText(longText.repeated(3));
    layout->addWidget(edit);
    // A character outside the BMP (a surrogate pair) right at the cut.
    auto* pair = new QLabel(QString(1999, QChar(u'あ')) + QString::fromUtf8("𠮷") + QStringLiteral("x"));
    pair->setObjectName(QStringLiteral("pairLabel"));
    layout->addWidget(pair);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));

    const auto listed = app::ui::list(&window, "", false, 300);
    std::string dumped;
    try {
      dumped = listed.dump();  // threw "incomplete UTF-8 string" before
    } catch (const std::exception& e) {
      QFAIL(e.what());
    }
    QVERIFY(!dumped.empty());
    for (const auto& w : listed.at("widgets")) {
      const auto ref = w.value("ref", std::string());
      const auto text = QString::fromStdString(w.value("text", std::string()));
      if (ref == "longLabel") {
        QCOMPARE(text.size(), 2000);
        QVERIFY(longText.startsWith(text));
      }
      if (ref == "longEdit") QCOMPARE(text.size(), 4000);
      if (ref == "pairLabel") {
        QCOMPARE(text.size(), 1999);  // the pair does not fit in 2000 and is left out whole
        QVERIFY(!text.back().isHighSurrogate());
      }
    }
  }

  // docs/407: ui_set on the properties panel's fuel / heat (a cooking appliance) changed the fields
  // but not the model: the panel writes on activated / editingFinished / clicked, the signals of a
  // person's choice, and ui_set did not send them.
  void settingAFieldSendsWhatAPersonsChoiceSends() {
    QWidget window;
    auto* layout = new QVBoxLayout(&window);
    auto* combo = new QComboBox;
    combo->addItems({QStringLiteral("未入力"), QStringLiteral("都市ガス")});
    auto* spin = new QDoubleSpinBox;
    auto* intSpin = new QSpinBox;
    auto* check = new QCheckBox(QStringLiteral("密閉式"));
    for (QWidget* w : std::initializer_list<QWidget*>{combo, spin, intSpin, check}) layout->addWidget(w);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    int activated = -1, finished = 0, intFinished = 0, clicked = 0;
    connect(combo, qOverload<int>(&QComboBox::activated), this, [&](int i) { activated = i; });
    connect(spin, &QDoubleSpinBox::editingFinished, this, [&] { ++finished; });
    connect(intSpin, &QSpinBox::editingFinished, this, [&] { ++intFinished; });
    connect(check, &QCheckBox::clicked, this, [&] { ++clicked; });

    app::ui::set(combo, "都市ガス", -1, -1);
    QCOMPARE(activated, 1);
    app::ui::set(spin, 10.78, -1, -1);
    QCOMPARE(spin->value(), 10.78);
    QCOMPARE(finished, 1);
    app::ui::set(intSpin, 3, -1, -1);
    QCOMPARE(intFinished, 1);
    app::ui::set(check, true, -1, -1);
    QVERIFY(check->isChecked());
    QCOMPARE(clicked, 1);
    app::ui::set(check, true, -1, -1);  // already so: no second press
    QCOMPARE(clicked, 1);
  }

  // A choice that rebuilds the panel (the box is deleted by its own change) must not crash.
  void aBoxDeletedByItsOwnChangeIsNotTold() {
    QWidget window;
    auto* layout = new QVBoxLayout(&window);
    auto* combo = new QComboBox;
    combo->addItems({QStringLiteral("a"), QStringLiteral("b")});
    layout->addWidget(combo);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    connect(combo, qOverload<int>(&QComboBox::currentIndexChanged), combo, [combo] { delete combo; });
    app::ui::set(combo, "b", -1, -1);
    QVERIFY(window.findChildren<QComboBox*>().isEmpty());
  }
};

QTEST_MAIN(UiDriverGui)
#include "test_ui_driver_gui.moc"
