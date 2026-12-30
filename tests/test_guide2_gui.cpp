// docs/lanes/guide2.md: what someone who follows the guide for the first time runs into.
#include <QtTest/QtTest>
#include <QApplication>
#include <QDir>
#include <QMenu>
#include <QPushButton>
#include <QRegularExpression>
#include <QSettings>
#include <QStandardPaths>
#include <QTextBlock>
#include <QTextBrowser>
#include <QToolButton>
#include <nlohmann/json.hpp>
#include "HelpWindow.h"
#include "MainWindow.h"
#include "PanelDock.h"
#include "RightColumn.h"
#include "Viewport.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
using namespace sbr;
using app::MainWindow;

namespace {
app::PanelDock* dock(MainWindow& w, const char* name) { return w.findChild<app::PanelDock*>(QString::fromLatin1(name)); }
bool shown(MainWindow& w) {
  w.resize(1280, 760);
  w.show();
  return QTest::qWaitForWindowExposed(&w);
}
}  // namespace

class Guide2Gui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() {
    QStandardPaths::setTestModeEnabled(true);
    QCoreApplication::setOrganizationName(QStringLiteral("SketchBRepGuide2Tests"));
  }
  void init() { QSettings().remove(QStringLiteral("rightColumn")); }

  // Every link of the help's own pages goes to a topic, and to a heading that is there.
  void everyLinkOfTheHelpArrives() {
    app::HelpWindow help;
    help.show();
    QVERIFY(QTest::qWaitForWindowExposed(&help));
    QCOMPARE(help.currentTopic(), QStringLiteral("start"));
    auto* text = help.findChild<QTextBrowser*>(QStringLiteral("helpText"));
    QVERIFY(text);
    const QDir pages(QStringLiteral(":/help"));
    static const QRegularExpression link(QStringLiteral("\\(<(help:[^>]+)>\\)"));
    int links = 0;
    for (const QString& name : pages.entryList({QStringLiteral("*.md")})) {
      QFile page(pages.filePath(name));
      QVERIFY(page.open(QIODevice::ReadOnly));
      const QString all = QString::fromUtf8(page.readAll());
      for (auto it = link.globalMatch(all); it.hasNext(); ++links) {
        const QString to = it.next().captured(1);
        QVERIFY2(help.followLink(QUrl(to)), qPrintable(name + QStringLiteral(": ") + to));
      }
    }
    QVERIFY2(links >= 40, qPrintable(QString::number(links)));
    // As Qt hands it over from the page: pressed, the link shows the heading, near the top.
    QVERIFY(help.showTopic(QStringLiteral("index")));
    emit text->anchorClicked(QUrl(QStringLiteral("help:drawings#仕上材の一覧")));
    QCOMPARE(help.currentTopic(), QStringLiteral("drawings"));
    QVERIFY(text->textCursor().block().text().startsWith(QStringLiteral("仕上材の一覧")));
    emit text->anchorClicked(QUrl(QStringLiteral("help:drawings#字の位置を手で直す")));  // not so near the end that it can not go up
    QTest::qWait(50);
    QVERIFY2(text->cursorRect().top() >= 0 && text->cursorRect().top() < 40, qPrintable(QString::number(text->cursorRect().top())));
    QVERIFY(!help.followLink(QUrl(QStringLiteral("help:nowhere"))));
    QVERIFY(!help.followLink(QUrl(QStringLiteral("help:drawings#no such heading"))));
  }

  // The new things are found from the index, and by two words.
  void theIndexNamesTheNewThings() {
    app::HelpWindow help;
    QVERIFY(help.showTopic(QStringLiteral("index")));
    const QString index = help.findChild<QTextBrowser*>(QStringLiteral("helpText"))->toPlainText();
    for (const char* word : {"表の行から物へ飛ぶ", "着工前に確かめる事", "配管とスリーブ", "立面の付き物", "仕上材の一覧", "建具の枠まわり", "できない事"})
      QVERIFY2(index.contains(QString::fromUtf8(word)), word);
    help.search(QStringLiteral("スリーブ　人通口"));  // the full-width space
    QVERIFY(help.visibleTopicCount() >= 1 && help.visibleTopicCount() < help.topicIds().size());
    help.search(QStringLiteral("スリーブ zzzz"));
    QCOMPARE(help.visibleTopicCount(), 0);
    // A link leaves the search behind: what it goes to may not hold the word.
    QVERIFY(help.followLink(QUrl(QStringLiteral("help:limits"))));
    QCOMPARE(help.visibleTopicCount(), static_cast<int>(help.topicIds().size()));
  }

  // A check opened from the attributes gives them their place back; opened from the stages, the stages.
  void aClosedCheckGivesItsPlaceBack() {
    MainWindow w;
    QVERIFY(shown(w));
    w.showPermitWorkflow();
    QTest::qWait(120);
    auto* overlay = w.findChild<QAction*>(QStringLiteral("overlayAction"));
    auto *attributes = dock(w, "propertiesDock"), *stages = dock(w, "permitWorkflowDock");
    QVERIFY(overlay && attributes && stages);
    for (app::PanelDock* before : {attributes, stages}) {
      before->raise();
      QTRY_VERIFY(before->inFront());
      overlay->trigger();
      auto* check = dock(w, "overlayPanel");
      QVERIFY(check);
      QTRY_VERIFY(check->inFront());
      check->close();
      QTRY_VERIFY2(before->inFront(), qPrintable(before->objectName()));
      QTest::qWait(150);  // and it stays so
      QVERIFY2(before->inFront(), qPrintable(before->objectName()));
    }
    // Closed while something else is in front, it takes nothing away.
    attributes->raise();
    overlay->trigger();
    auto* check = dock(w, "overlayPanel");
    QTRY_VERIFY(check->inFront());
    stages->raise();
    QTRY_VERIFY(stages->inFront());
    check->close();
    QTest::qWait(150);
    QVERIFY(stages->inFront());
  }

  // 「平面で描く」: the storeys first; a frame's own heights in a submenu.
  void aFramesHeightsAreApartFromTheStoreys() {
    MainWindow w;
    QVERIFY(shown(w));
    QVERIFY(w.openFile(QStringLiteral(SBR_SOURCE_DIR "/examples/example_h.sbr")));
    auto* level = w.findChild<QToolButton*>(QStringLiteral("architecturePlanLevel"));
    QVERIFY(level && level->menu());
    for (int round = 0; round < 2; ++round) {  // opened again: not twice
      QVERIFY(QMetaObject::invokeMethod(level->menu(), "aboutToShow"));
      const auto heights = level->menu()->findChildren<QMenu*>(QStringLiteral("architectureFrameLevels"));
      QCOMPARE(heights.size(), 1);
      QVERIFY(heights.first()->actions().size() >= 3);
      for (const QAction* a : level->menu()->actions()) QVERIFY2(!a->text().contains(QStringLiteral("土台天端（")), qPrintable(a->text()));
      int storeys = 0;
      for (const QAction* a : level->menu()->actions()) storeys += a->objectName().startsWith(QStringLiteral("architectureLevel_"));
      QVERIFY(storeys >= 2);
      for (const auto& l : w.modeler().levels()) QVERIFY2(level->menu()->findChild<QAction*>(QStringLiteral("architectureLevel_") + QString::fromStdString(l.id)), l.name.c_str());
    }
  }
};

QTEST_MAIN(Guide2Gui)
#include "test_guide2_gui.moc"
