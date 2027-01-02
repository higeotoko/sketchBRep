// Lane uxreview2 (docs/lanes/uxreview2.md): the windows of the structure, the site and the roof added in one day, seen by
// a designer who opens them for the first time.
#include <QtTest/QtTest>
#include <QAction>
#include <QApplication>
#include <QDialog>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDir>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QProgressDialog>
#include <QPushButton>
#include <QRegularExpression>
#include <QTableWidget>
#include <QStandardPaths>
#include <QStatusBar>
#include <QTabWidget>
#include <QTimer>
#include <functional>
#include <nlohmann/json.hpp>
#include "InputLinks.h"
#include "MainWindow.h"
#include "WindowFit.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
using namespace sbr;
using app::MainWindow;
using json = nlohmann::json;

namespace {
// Opens a window by its action and works on it; the window is closed after.
bool inWindow(MainWindow& window, const char* action, const std::function<void(QDialog*)>& work) {
  bool opened = false;
  auto* act = window.findChild<QAction*>(QString::fromLatin1(action));
  if (!act) return false;
  QTimer timer;
  QObject::connect(&timer, &QTimer::timeout, &window, [&] {
    auto* d = qobject_cast<QDialog*>(QApplication::activeModalWidget());
    if (!d || qobject_cast<QProgressDialog*>(d)) return;  // lane guispeed1: the wait before the window is not the window
    timer.stop();
    opened = true;
    work(d);
    if (d->isVisible()) d->reject();
  });
  timer.start(100);
  act->trigger();
  return opened;
}
// Does `work` in the window that opens over `over` next, and closes it.
void inNext(QDialog* over, const std::function<void(QDialog*)>& work) {
  auto* timer = new QTimer(over);
  QObject::connect(timer, &QTimer::timeout, over, [=] {
    auto* d = qobject_cast<QDialog*>(QApplication::activeModalWidget());
    if (!d || d == over) return;
    timer->stop();
    work(d);
    if (d->isVisible()) d->reject();
  });
  timer->start(50);
}
QString s8(const char* text) { return QString::fromUtf8(text); }
const char* const kWindows[] = {"seismicLoadAction", "windLoadAction", "memberCheckAction", "groundStressAction", "exteriorWorksAction", "roofPartsAction",
                                "specInputsAction", "siteRoadAction", "siteZoneAction", "siteDrainageAction", "siteOrdinanceAction", "siteFenceAction",
                                "structureInputsAction"};
}  // namespace

class GuiUxReview2 : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void missingWordsHaveAPlace() {
    const auto first = [](const char* words) {
      const auto places = app::inputPlacesOf(QString::fromUtf8(words));
      return places.empty() ? QString() : places.front().target;
    };
    QCOMPARE(first("垂直積雪量が未入力です（令第86条第3項）"), s8("field:memberSnowDepth"));
    QCOMPARE(first("地震地域係数 Z：市区町村が分かりません（地名地番を入れます）"), s8("outline:address"));
    QCOMPARE(first("地盤の値がありません"), s8("structure:2"));
    QCOMPARE(first("地盤の種類が未入力です"), s8("field:gs_ground_table_row"));  // lane codereview2 (tested by codereview3)
    QCOMPARE(first("液状化のおそれが未入力です"), s8("field:gs_ground_liquefaction"));
    QCOMPARE(first("形を直します"), QString());
    QCOMPARE(app::wordsForPerson(s8("粗度区分が未入力です（AI は set_wind_load）")), s8("粗度区分が未入力です"));
    QVERIFY(app::missingAsLinks({}, {s8("<b>")}).contains(s8("&lt;b&gt;")));
  }

  // Each window has its place under 申請 or ツール, and the four calculations are side by side.
  void placesInTheMenus() {
    MainWindow window;
    const auto* site = window.findChild<QMenu*>(s8("siteMenu"));
    const auto* timber = window.findChild<QMenu*>(s8("timberToolsMenu"));
    QVERIFY(site && timber);
    for (const char* name : {"exteriorWorksAction", "roofPartsAction", "siteDrainageAction", "sitePassageAction"})  // (the last: lane codereview2)
      QVERIFY2(site->actions().contains(window.findChild<QAction*>(QString::fromLatin1(name))), name);
    std::vector<qsizetype> at;
    for (const char* name : {"seismicLoadAction", "windLoadAction", "memberCheckAction", "groundStressAction"})
      at.push_back(timber->actions().indexOf(window.findChild<QAction*>(QString::fromLatin1(name))));
    QVERIFY(at[0] >= 0);
    for (std::size_t i = 1; i < at.size(); ++i) QCOMPARE(at[i], at[0] + static_cast<qsizetype>(i));
    const auto in = [&](const char* menu, const char* name) {
      return window.findChild<QMenu*>(QString::fromLatin1(menu))->actions().contains(window.findChild<QAction*>(QString::fromLatin1(name)));
    };
    QVERIFY(in("permitMenu", "memberCheckAction"));
    QVERIFY(in("foundationToolsMenu", "groundStressAction"));
  }

  // No window needs more than a 1280 x 720 screen, and none talks to an AI.
  void windowsFitAndSpeakToAPerson() {
    MainWindow window;
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    QVERIFY(window.openFile(QStringLiteral(SBR_EXAMPLE_E)));
    static const QRegularExpression code(s8("AI (は|では)|set_[a-z]+|[a-z]+_[a-z]+_[a-z]+"));
    QStringList large, words;
    for (const char* action : kWindows) {
      window.setSelection({});
      const bool opened = inWindow(window, action, [&](QDialog* d) {
        QTest::qWait(80);
        const QSize least = d->minimumSizeHint();
        if (least.width() > 1280 || least.height() > 690 || !d->screen()->availableGeometry().contains(d->frameGeometry()))
          large << s8("%1 %2x%3").arg(s8(action)).arg(least.width()).arg(least.height());
        for (const QLabel* l : d->findChildren<QLabel*>()) {
          QString text = l->text();
          text.remove(QRegularExpression(s8("<[^>]*>")));
          if (code.match(text).hasMatch()) words << s8(action) + s8(": ") + text;
        }
      });
      QVERIFY2(opened, action);
    }
    QVERIFY2(large.isEmpty(), qPrintable(large.join(s8(" / "))));
    QVERIFY2(words.isEmpty(), qPrintable(words.join(s8("\n"))));
  }

  // The missing input's words: a press goes to the field.
  void seismicMissingToItsField() {
    MainWindow window;
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    QVERIFY(window.openFile(QStringLiteral(SBR_EXAMPLE_E)));
    const auto before = window.modeler().document().sequence();
    QVERIFY(inWindow(window, "seismicLoadAction", [&](QDialog* d) {
      auto* status = d->findChild<QLabel*>(s8("seismicStatus"));
      QVERIFY(status);
      QVERIFY2(status->text().contains(s8("href=\"field:seismicHeavySnow\"")), qPrintable(status->text()));
      emit status->linkActivated(s8("field:seismicHeavySnow"));
      auto* soil = d->findChild<QComboBox*>(s8("seismicSoil"));
      auto* snow = d->findChild<QComboBox*>(s8("seismicHeavySnow"));
      QVERIFY(soil && snow && snow->isVisible());
      QTRY_VERIFY(snow->hasFocus());
      // Typed and not applied: closing asks, and 入力に戻る keeps the window and the value.
      soil->setCurrentIndex(soil->count() - 1);
      bool asked = false;
      inNext(d, [&](QDialog* box) {
        asked = box->objectName() == s8("inputsNotApplied");
        box->reject();
      });
      d->reject();
      QVERIFY(asked);
      QVERIFY(d->isVisible());
      QCOMPARE(soil->currentIndex(), soil->count() - 1);
      inNext(d, [&](QDialog* box) { box->findChild<QPushButton*>(s8("inputsNotAppliedDrop"))->click(); });
      d->reject();
      QVERIFY(!d->isVisible());
    }));
    QCOMPARE(window.modeler().document().sequence(), before);
  }

  // 入れて閉じる: one step, still there when opened again, and taken back.
  void seismicKeptOnClose() {
    MainWindow window;
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    QVERIFY(window.openFile(QStringLiteral(SBR_EXAMPLE_E)));
    QString given;
    QVERIFY(inWindow(window, "seismicLoadAction", [&](QDialog* d) {
      auto* soil = d->findChild<QComboBox*>(s8("seismicSoil"));
      soil->setCurrentIndex(soil->count() - 1);
      given = soil->currentText();
      d->findChild<QLineEdit*>(s8("seismicSoilSource"))->setText(s8("地盤調査報告書"));
      inNext(d, [&](QDialog* box) { box->findChild<QPushButton*>(s8("inputsNotAppliedKeep"))->click(); });
      d->reject();
      QVERIFY(!d->isVisible());
    }));
    QVERIFY(inWindow(window, "seismicLoadAction", [&](QDialog* d) { QCOMPARE(d->findChild<QComboBox*>(s8("seismicSoil"))->currentText(), given); }));
    QVERIFY(window.modeler().undo());
    QVERIFY(inWindow(window, "seismicLoadAction", [&](QDialog* d) { QVERIFY(d->findChild<QComboBox*>(s8("seismicSoil"))->currentText() != given); }));
  }

  void windMissingToItsField() {
    MainWindow window;
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    QVERIFY(window.openFile(QStringLiteral(SBR_EXAMPLE_E)));
    QVERIFY(inWindow(window, "windLoadAction", [&](QDialog* d) {
      auto* summary = d->findChild<QLabel*>(s8("windSummary"));
      QVERIFY2(summary->text().contains(s8("href=")), qPrintable(summary->text()));
      emit summary->linkActivated(s8("field:windRoughness"));
      QTRY_VERIFY(d->findChild<QWidget*>(s8("windRoughness"))->hasFocus());
    }));
  }

  // The rows over their value alone, and what is missing said once with a place.
  void memberCheckRowsAndMissing() {
    MainWindow window;
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    QVERIFY(window.openFile(QStringLiteral(SBR_EXAMPLE_E)));
    // base490: no beam of the example is over its value any more: its 床梁 made thin here, so that some are.
    sbr::api::CommandApi api(window.modeler());
    std::vector<std::string> beams;
    const auto checked = nlohmann::json::parse(api.execute(R"({"command": "check_beams", "args": {}})"));
    QVERIFY2(checked.value("ok", false), checked.dump().substr(0, 400).c_str());
    for (const auto& row : checked.at("result").at("beams"))
      if (row.at("name") == "床梁") beams.push_back(row.at("id").get<std::string>());
    QVERIFY(!beams.empty());
    for (const auto& id : beams) {
      const std::string answer = api.execute(nlohmann::json{{"command", "change_member"}, {"args", {{"id", id}, {"width", 45}}}}.dump());
      QVERIFY2(nlohmann::json::parse(answer).value("ok", false), answer.substr(0, 400).c_str());
    }
    QVERIFY(inWindow(window, "memberCheckAction", [&](QDialog* d) {
      auto* table = d->findChild<QTableWidget*>(s8("memberCheckTable"));
      auto* show = d->findChild<QComboBox*>(s8("memberCheckShow"));
      auto* missing = d->findChild<QLabel*>(s8("memberCheckMissing"));
      const auto shown = [&] {
        int n = 0;
        for (int r = 0; r < table->rowCount(); ++r) n += !table->isRowHidden(r);
        return n;
      };
      const int all = table->rowCount(), state = table->columnCount() - 2;
      QVERIFY(all > 0);
      QCOMPARE(shown(), all);
      int over = 0;
      for (int r = 0; r < all; ++r) over += table->item(r, state)->text() == s8("外れる");
      QVERIFY(over > 0 && over < all);
      show->setCurrentIndex(1);
      QCOMPARE(shown(), over);
      QVERIFY(!table->isRowHidden(table->currentRow()));
      QVERIFY(show->currentText().contains(QString::number(over)));
      QVERIFY2(missing->isVisible() && missing->text().contains(s8("href=\"field:memberSnow")), qPrintable(missing->text()));
      emit missing->linkActivated(s8("field:memberSnowDepth"));
      QTRY_VERIFY(d->findChild<QLineEdit*>(s8("memberSnowDepth"))->hasFocus());
      // looking at other rows is no input: closed without a question (inWindow closes it)
    }));
    MainWindow empty;
    empty.show();
    QVERIFY(QTest::qWaitForWindowExposed(&empty));
    QVERIFY(inWindow(empty, "memberCheckAction", [&](QDialog* d) { QVERIFY(d->findChild<QLabel*>(s8("memberCheckSummary"))->text().contains(s8("モデルにありません"))); }));
  }

  void groundRowToItsField() {
    MainWindow window;
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    QVERIFY(window.openFile(QStringLiteral(SBR_EXAMPLE_E)));
    QVERIFY(inWindow(window, "groundStressAction", [&](QDialog* d) {
      auto* results = d->findChild<QTableWidget*>(s8("groundStressResults"));
      int at = -1;
      for (int r = 0; r < results->rowCount(); ++r)
        if (results->item(r, 1)->text().contains(s8("液状化")) || results->item(r, 3)->text().contains(s8("液状化のおそれ"))) at = r;
      QVERIFY(at >= 0);
      results->setCurrentCell(at, 0);
      d->findChild<QPushButton*>(s8("groundStressGo"))->click();
      QTRY_VERIFY2(d->findChild<QWidget*>(s8("gs_ground_liquefaction"))->hasFocus(), qPrintable(d->findChild<QLabel*>(s8("groundStressMessage"))->text()));
    }));
  }

  // A row that is 未入力 opens its window at the item.
  void specRowToItsItem() {
    MainWindow window;
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    QVERIFY(window.openFile(QStringLiteral(SBR_EXAMPLE_E)));
    QVERIFY(bool(window.modeler().setProjectOutline({{"ext_fascia", ""}})));  // the example has it filled in (examplefix4)
    QVERIFY(inWindow(window, "specInputsAction", [&](QDialog* d) {
      auto* open = d->findChild<QTableWidget*>(s8("specInputsOpen"));
      auto* go = d->findChild<QPushButton*>(s8("specInputsGo"));
      const auto rowOf = [&](const char* item) {
        for (int r = 0; r < open->rowCount(); ++r)
          if (open->item(r, 1)->text() == s8(item)) return r;
        return -1;
      };
      d->findChild<QTabWidget*>(s8("specInputsTabs"))->setCurrentIndex(2);
      int own = -1, outline = rowOf("破風・鼻隠し");  // lane drawpolish3: 軒天 is told by the 軒裏's fire construction
      for (int r = 0; r < open->rowCount(); ++r)
        if (open->item(r, 0)->data(Qt::UserRole).toString() == s8("spec_inputs")) own = r;
      QVERIFY(own >= 0);
      QVERIFY(outline >= 0);
      bool there = false;
      open->setCurrentCell(outline, 0);
      inNext(d, [&](QDialog* o) {
        auto* field = o->findChild<QLineEdit*>(s8("projectOutline_ext_fascia"));
        there = field && QTest::qWaitFor([&] { return field->hasFocus(); });  // a slow machine takes more than a moment
      });
      go->click();
      QVERIFY(there);
      open->setCurrentCell(own, 0);
      go->click();
      auto* focus = d->focusWidget();
      // Its line, or (lane finishspec1) the sentences to choose of one of the usual items.
      QVERIFY(focus && (focus->objectName().startsWith(s8("specInput_")) || focus->objectName().startsWith(s8("specSentence_"))));
    }));
  }

  void roadSaysWhyOkIsGrey() {
    MainWindow window;
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    QVERIFY(window.openFile(QStringLiteral(SBR_EXAMPLE_E)));
    window.setSelection({});
    QVERIFY(inWindow(window, "siteRoadAction", [&](QDialog* d) {
      auto* source = d->findChild<QLineEdit*>(s8("siteRoadSource"));
      auto* reason = d->findChild<QLabel*>(s8("siteRoadReason"));
      auto* ok = d->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok);
      source->clear();
      QVERIFY(!ok->isEnabled() && reason->text().contains(s8("資料")));
      source->setText(s8("道路台帳"));
      QVERIFY(ok->isEnabled() && reason->text().isEmpty());
    }));
  }

  // OK registers nothing nobody has chosen.
  void zoneStartsWithNothingChosen() {
    MainWindow window;
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    QVERIFY(window.openFile(QStringLiteral(SBR_EXAMPLE_E)));
    QVERIFY(window.modeler().setSiteZone("", ""));
    QVERIFY(inWindow(window, "siteZoneAction", [&](QDialog* d) { QCOMPARE(d->findChild<QComboBox*>(s8("sourcedValueChoice"))->currentText(), s8("未入力にする")); }));
  }

  void exteriorWithNothingSelected() {
    MainWindow window;
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    QVERIFY(inWindow(window, "exteriorWorksAction", [&](QDialog* d) {
      QVERIFY(!d->findChild<QLabel*>(s8("exteriorMessage"))->text().isEmpty());
      auto* draw = d->findChild<QPushButton*>(s8("exteriorDraw"));
      QVERIFY(draw);
      draw->click();
      QVERIFY(!d->isVisible());
    }));
    bool said = false;
    for (const QLabel* l : window.statusBar()->findChildren<QLabel*>()) said = said || (l->text() + l->toolTip()).contains(s8("外構を入れる"));
    QVERIFY(said);
  }

  // Pictures of every window for a person to look at: SBR_UXREVIEW2_SHOTS=folder [SBR_UXREVIEW2_FILE=model.sbr].
  void pictures() {
    const QString folder = qEnvironmentVariable("SBR_UXREVIEW2_SHOTS");
    if (folder.isEmpty()) QSKIP("SBR_UXREVIEW2_SHOTS is not set");
    QDir().mkpath(folder);
    MainWindow window;
    window.resize(1280, 720);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    if (const QString file = qEnvironmentVariable("SBR_UXREVIEW2_FILE"); !file.isEmpty()) QVERIFY(window.openFile(file));
    for (const char* action : {"seismicLoadAction", "windLoadAction", "memberCheckAction", "groundStressAction", "exteriorWorksAction", "roofPartsAction",
                               "specInputsAction", "siteRoadAction", "siteZoneAction", "siteDrainageAction", "siteOrdinanceAction", "siteGroundAction",
                               "siteFenceAction", "structureInputsAction"}) {
      if (QByteArray(action) == "siteRoadAction") window.setSelection({});
      const bool opened = inWindow(window, action, [&](QDialog* d) {
        QTest::qWait(150);
        const QRect screen = d->screen()->availableGeometry();
        if (!screen.contains(d->frameGeometry())) qWarning("%s: %dx%d past the screen %dx%d", action, d->width(), d->height(), screen.width(), screen.height());
        auto* tabs = d->findChild<QTabWidget*>();
        const int pages = tabs ? tabs->count() : 1;
        for (int t = 0; t < pages; ++t) {
          if (tabs) tabs->setCurrentIndex(t);
          QTest::qWait(60);
          d->grab().save(folder + QStringLiteral("/") + QLatin1String(action) + QStringLiteral("_%1.png").arg(t));
        }
        if (auto* show = d->findChild<QComboBox*>(QStringLiteral("memberCheckShow"))) {
          tabs->setCurrentIndex(0);
          show->setCurrentIndex(1);
          QTest::qWait(60);
          d->grab().save(folder + QStringLiteral("/memberCheckAction_over.png"));
        }
      });
      if (!opened) qWarning("%s: no window; the bar says: %s", action, qPrintable(window.statusBar()->currentMessage()));
    }
    for (const char* name : {"timberToolsMenu", "foundationToolsMenu"})
      if (auto* menu = window.findChild<QMenu*>(QString::fromLatin1(name))) menu->grab().save(folder + QStringLiteral("/") + QLatin1String(name) + QStringLiteral(".png"));
    if (auto* act = window.findChild<QAction*>(QStringLiteral("siteRoadAction")))
      for (QMenu* menu : window.findChildren<QMenu*>())
        if (menu->actions().contains(act)) menu->grab().save(folder + QStringLiteral("/siteMenu.png"));
  }
};

QTEST_MAIN(GuiUxReview2)
#include "test_uxreview2_gui.moc"
