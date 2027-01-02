// Lane structview2 (docs/lanes/structurecalc.md) on the screen: 見る物: 梁 / 柱 / 壁 / 基礎 in the page of the beams: each in its colours and its marks,
// a member pressed in 3D tells its line, a row pressed selects it there, one Ctrl+Z after a proposal. SBR_STRUCTVIEW2_SHOTS: a folder for the pictures.
#include <QtTest/QtTest>
#include <QAction>
#include <QApplication>
#include <QDir>
#include <QDockWidget>
#include <QFile>
#include <QFont>
#include <QFontMetricsF>
#include <QImage>
#include <QLabel>
#include <QListWidget>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QStandardPaths>
#include <QTableWidget>
#include <algorithm>
#include <nlohmann/json.hpp>

#include "DrawingExport.h"
#include "HelpWindow.h"
#include "LinkHouse.h"
#include "MainWindow.h"
#include "MemberResultsView.h"
#include "Viewport.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/ReportLayout.h"
#include "sbr/doc/Modeler.h"
using namespace sbr;
using json = nlohmann::json;

class StructView2Gui : public QObject {
  Q_OBJECT
  static void shot(app::MainWindow& w, const char* name) {
    const QByteArray to = qgetenv("SBR_STRUCTVIEW2_SHOTS");
    if (to.isEmpty()) return;
    QTest::qWait(600);
    const QString part = QDir(QString::fromLocal8Bit(to)).filePath(QStringLiteral("view.png"));
    QVERIFY(w.viewport().dumpImage(part));
    const QImage view(part);
    QFile::remove(part);
    auto* panel = w.findChild<QDockWidget*>(QStringLiteral("structureDiagnosticsPanel"));
    QVERIFY(panel);
    panel->resize(620, 820);
    QTest::qWait(100);
    const QImage side = panel->grab().toImage().scaledToHeight(view.height(), Qt::SmoothTransformation);
    QImage all(view.width() + side.width(), view.height(), QImage::Format_RGB32);
    all.fill(Qt::white);
    QPainter paint(&all);
    paint.drawImage(QRect(0, 0, view.width(), view.height()), view);
    paint.drawImage(QRect(view.width(), 0, side.width(), side.height()), side);
    paint.end();
    all.save(QDir(QString::fromLocal8Bit(to)).filePath(QString::fromLatin1(name)));
  }
  static app::MemberResultsView* open(app::MainWindow& w) {
    if (auto* door = w.findChild<QAction*>(QStringLiteral("memberResultsAction"))) door->trigger();
    return w.findChild<app::MemberResultsView*>(QStringLiteral("memberResultsView"));
  }
  static void press(app::MemberResultsView* view, const char* group) {
    auto* b = view->findChild<QPushButton*>(QStringLiteral("memberResultsGroup_") + QString::fromLatin1(group));
    QVERIFY(b);
    QTest::mouseClick(b, Qt::LeftButton);
    QVERIFY(b->isChecked());
    QCOMPARE(QString::fromStdString(view->group()), QString::fromLatin1(group));
    QTRY_VERIFY_WITH_TIMEOUT(!view->results().members.empty() && view->results().group == group, 60000);
  }
  // A row of a span: that span alone is told and the view goes there; the span pressed in 3D: its row.
  static void spansAreTold(app::MainWindow& w, QTableWidget* table, QLabel* card, const doc::MemberResults& all) {
    // The counts said large are the table's own (a span not evaluated is not hidden by another that is over).
    int marks[3] = {0, 0, 0};
    for (int r = 0; r < table->rowCount(); ++r) ++marks[table->item(r, 0)->text().startsWith(QStringLiteral("×")) ? 0 : table->item(r, 0)->text().startsWith(QStringLiteral("？")) ? 1 : 2];
    const QString counts = w.findChild<QLabel*>(QStringLiteral("memberResultsState"))->text();
    for (const auto& [words, n] : {std::pair{"× 超える %1<", marks[0]}, std::pair{"？ 未評価 %1<", marks[1]}, std::pair{"○ 以内 %1<", marks[2]}}) QVERIFY2(counts.contains(QString::fromUtf8(words).arg(n)), qPrintable(counts));
    const auto owner = std::find_if(all.members.begin(), all.members.end(), [](const auto& m) { return std::count_if(m.parts.begin(), m.parts.end(), [](const auto& p) { return !p.wide && !p.prisms.empty(); }) > 1; });
    QVERIFY(owner != all.members.end());
    std::vector<const doc::MemberPart*> parts;
    for (const auto& p : owner->parts)
      if (!p.wide && !p.prisms.empty()) parts.push_back(&p);
    const auto rowOf = [&](const doc::MemberPart& p) {
      for (int r = 0; r < table->rowCount(); ++r)
        if (table->item(r, 2)->text().contains(QString::fromStdString(p.name)) && table->item(r, 2)->text().contains(QString::fromStdString(owner->name))) return r;
      return -1;
    };
    const int first = rowOf(*parts.front()), last = rowOf(*parts.back());
    QVERIFY(first >= 0 && last > first);  // the worst comes first
    for (const auto* p : {parts.back(), parts.front()}) {
      const int r = rowOf(*p);
      table->scrollToItem(table->item(r, 0));
      QTest::mouseClick(table->viewport(), Qt::LeftButton, {}, table->visualItemRect(table->item(r, 0)).center());
      QCOMPARE(w.selection(), owner->ids);
      QCOMPARE(table->currentRow(), r);
      QVERIFY(card->text().contains(QString::fromStdString(p->name)));
      const auto labels = w.viewport().diagnosticLabelTexts();
      QVERIFY(labels.back().startsWith(QString::fromStdString(doc::memberStatusMark(p->status))));  // the chosen one is over the others
    }
    // In 3D: a place on the span, seen from above.
    w.viewport().setStandardView(app::Viewport::StandardView::Top);
    w.viewport().fitObjects(owner->ids);
    const auto& loop = parts.back()->prisms.front().loops.front();
    const gp_Pnt at((loop[0][0] + loop[2][0]) / 2, (loop[0][1] + loop[2][1]) / 2, parts.back()->prisms.front().high);
    w.setSelection({owner->ids.front()});
    const QPoint press = w.viewport().toWidget(at);
    QVERIFY(w.viewport().rect().contains(press));
    QMouseEvent let(QEvent::MouseButtonRelease, QPointF(press), QPointF(w.viewport().mapToGlobal(press)), Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
    QCoreApplication::sendEvent(&w.viewport(), &let);  // (what is selected there is the tool's own; here only which span of it)
    QTRY_COMPARE(table->currentRow(), last);
    QVERIFY(card->text().contains(QString::fromStdString(parts.back()->name)));
  }
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void columnsWallsAndFoundationsAreSeenAsTheBeamsAre() {
    app::MainWindow w;
    w.resize(1500, 950);
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    api::CommandApi api(w.modeler());
    std::string failed;
    const test::LinkCall call = [&](const std::string& c, json a) {
      const json r = json::parse(api.execute(json{{"command", c}, {"args", a}}.dump()));
      if (!r.value("ok", false)) failed += c + ": " + r.dump().substr(0, 400) + "\n";
      return r.value("result", json::object());
    };
    test::linkHouse(w.modeler(), call, true);
    test::linkLoads(call);
    test::linkEverything(call);
    // a notch in one column, a small 金物 at the foot of another (the wall it ends is over with it), soft ground
    call("set_column_post_check", {{"columns", {{"member:column/4/0/1", {{"section_factor", 0.4}, {"source", test::kLinkSource}}}}}});
    call("set_column_joints", {{"items", json::array({{{"key", "column/2/0/foot"}, {"mark", "(ろ)"}}})}});
    call("set_foundation_ground", {{"allowable_kn_m2", 10}, {"source", test::kLinkSource}});
    QVERIFY2(failed.empty(), failed.c_str());

    auto* view = open(w);
    QVERIFY(view);
    QVERIFY(!QApplication::activeModalWidget());
    QCOMPARE(QString::fromStdString(view->group()), QStringLiteral("beam"));  // as it was: the beams first
    QTRY_VERIFY_WITH_TIMEOUT(!view->results().members.empty(), 60000);
    auto* table = view->findChild<QTableWidget*>(QStringLiteral("memberResultsTable"));
    auto* card = view->findChild<QLabel*>(QStringLiteral("memberResultsCardText"));
    auto* mend = view->findChild<QPushButton*>(QStringLiteral("memberResultsMend"));
    QVERIFY(table && card && mend);
    QCOMPARE(table->horizontalHeaderItem(2)->text(), QStringLiteral("梁"));

    const auto fixes = [&](const char* begins) {
      QList<QPushButton*> out;
      for (auto* b : view->findChildren<QPushButton*>())
        if (b->objectName().startsWith(QLatin1String(begins))) out << b;
      return out;
    };
    for (const auto& [group, head] : {std::pair<const char*, const char*>{"wall", "壁"}, {"foundation", "基礎"}, {"column", "柱"}}) {
      press(view, group);
      const auto all = view->results();
      QVERIFY2(all.over > 0, group);
      // Lane structfig1: a 基礎's spans and 区画 are rows and shapes of their own
      const bool parted = std::string(group) == "foundation";
      std::size_t rows = 0, places = 0;
      for (const auto& m : all.members) {
        rows += std::max<std::size_t>(1, m.parts.size());
        places += m.parts.empty() ? 1 : 0;
        for (const auto& p : m.parts) places += p.wide ? p.status == "over" : !p.prisms.empty();
      }
      QCOMPARE(rows > all.members.size(), parted);
      QCOMPARE(table->rowCount(), static_cast<int>(rows));
      QCOMPARE(table->horizontalHeaderItem(2)->text(), QString::fromUtf8(head));
      QVERIFY(table->item(0, 0)->text().contains(QStringLiteral("超える")));
      // every member has its shape and its words in 3D: the colour is never alone
      QCOMPARE(w.viewport().diagnosticShapeCount(), places);
      if (!parted) QCOMPARE(w.viewport().diagnosticLabelTexts().size(), all.members.size());
      else QVERIFY(!w.viewport().diagnosticLabelTexts().empty());  // (as many as there is room for)
      QVERIFY(w.viewport().diagnosticLabelTexts().back().startsWith(QStringLiteral("×")));  // drawn last: over the others
      QVERIFY(!mend->isVisible());
      std::vector<doc::ObjectId> every;
      for (const auto& m : all.members) every.insert(every.end(), m.ids.begin(), m.ids.end());
      w.viewport().fitObjects(every);
      shot(w, (std::string("all_") + group + ".png").c_str());
      // selected in 3D -> its line here
      const auto green = std::find_if(all.members.begin(), all.members.end(), [](const auto& m) { return m.status == "within"; });
      QVERIFY(green != all.members.end());
      w.setSelection({green->ids.back()});
      const std::string& says = green->parts.empty() ? green->says : green->parts.front().says;  // (of spans: the greatest one's)
      QVERIFY2(card->text().contains(QString::fromStdString(says).toHtmlEscaped()), qPrintable(card->text()));
      if (!parted) QCOMPARE(table->currentRow(), static_cast<int>(green - all.members.begin()));
      QVERIFY(!mend->isVisible());
      // a row pressed -> its member there
      QTest::mouseClick(table->viewport(), Qt::LeftButton, {}, table->visualItemRect((table->scrollToTop(), table->item(0, 0))).center());
      if (!parted) {
        QCOMPARE(w.selection(), all.members.front().ids);
        QVERIFY(card->text().contains(QString::fromStdString(all.members.front().says).toHtmlEscaped()));
      } else {
        spansAreTold(w, table, card, all);
        QTest::mouseClick(table->viewport(), Qt::LeftButton, {}, table->visualItemRect((table->scrollToTop(), table->item(0, 0))).center());
      }
      QVERIFY(mend->isVisible());
      if (std::string(group) == "wall") {  // the drawn wall itself pressed: the worst of those in it
        w.setSelection({green->ids.back()});
        const auto& d = w.modeler().document();
        const auto drawn = std::find_if(d.objects().begin(), d.objects().end(), [&](const auto& o) { return doc::memberOf(d, all, o.id) == &all.members.front() && !all.find(o.id); });
        QVERIFY(drawn != d.objects().end());
        w.setSelection({drawn->id});
        QCOMPARE(table->currentRow(), 0);
        QVERIFY(mend->isVisible());
      }
      if (std::string(group) == "foundation") {  // no proposal: why, and the door
        mend->click();
        QTRY_VERIFY_WITH_TIMEOUT(!fixes("memberResultsFixDoor_").isEmpty(), 60000);
        QVERIFY(fixes("memberResultsFix_").isEmpty());
        shot(w, "door_foundation.png");
      }
    }

    // the last: a column; its proposal put in, one Ctrl+Z
    const int over = view->results().over;
    const auto steps = w.modeler().history().undoCount();
    mend->click();
    QCOMPARE(w.modeler().history().undoCount(), steps);
    QTRY_VERIFY_WITH_TIMEOUT(!fixes("memberResultsFix_").isEmpty(), 180000);
    shot(w, "fixes_column.png");
    fixes("memberResultsFix_").first()->click();
    QTRY_COMPARE_WITH_TIMEOUT(w.modeler().history().undoCount(), steps + 1, 60000);
    QTRY_VERIFY_WITH_TIMEOUT(!view->results().members.empty() && view->results().over == over - 1, 60000);
    QCOMPARE(QString::fromStdString(view->results().group), QStringLiteral("column"));
    w.findChild<QAction*>(QStringLiteral("undoAction"))->trigger();
    QVERIFY(card->text().contains(QStringLiteral("計算し直しています")));  // never an old answer over a changed model
    QTRY_VERIFY_WITH_TIMEOUT(!view->results().members.empty() && view->results().over == over, 60000);
    QCOMPARE(w.modeler().history().undoCount(), steps);

    // back to the beams while something is being worked out, and at once to another: the last one pressed is what is shown
    view->findChild<QPushButton*>(QStringLiteral("memberResultsGroup_foundation"))->click();
    view->findChild<QPushButton*>(QStringLiteral("memberResultsGroup_beam"))->click();
    QTRY_VERIFY_WITH_TIMEOUT(!view->results().members.empty() && view->results().group == "beam" && !view->computing(), 60000);
    QCOMPARE(w.viewport().diagnosticShapeCount(), view->results().members.size());
    // known already: at once
    view->findChild<QPushButton*>(QStringLiteral("memberResultsGroup_column"))->click();
    QCOMPARE(QString::fromStdString(view->results().group), QStringLiteral("column"));

    w.findChild<QDockWidget*>(QStringLiteral("structureDiagnosticsPanel"))->hide();
    QCOMPARE(w.viewport().diagnosticShapeCount(), std::size_t(0));
    QVERIFY(w.viewport().diagnosticLabelTexts().empty());
  }

  void whatIsMissingIsCounted() {
    app::MainWindow w;
    w.resize(1500, 950);
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    api::CommandApi api(w.modeler());
    const test::LinkCall call = [&](const std::string& c, json a) { return json::parse(api.execute(json{{"command", c}, {"args", a}}.dump())).value("result", json::object()); };
    test::linkHouse(w.modeler(), call);
    auto* view = open(w);
    QVERIFY(view);
    for (const char* group : {"column", "wall", "foundation"}) {
      press(view, group);
      const auto r = view->results();
      QCOMPARE(r.within, 0);
      QVERIFY(!r.needs.empty());
      QVERIFY(view->findChild<QLabel*>(QStringLiteral("memberResultsNeedTitle"))->text().contains(tr("%1 行").arg(r.needs.size())));
      QCOMPARE(view->findChild<QListWidget*>(QStringLiteral("memberResultsNeeds"))->count(), static_cast<int>(r.needs.size()));
      QVERIFY(view->findChild<QPushButton*>(QStringLiteral("memberResultsNeedDoor"))->isEnabled());
      for (const auto& t : w.viewport().diagnosticLabelTexts()) {
        QVERIFY(!t.startsWith(QStringLiteral("○")));
        QVERIFY(!t.startsWith(QStringLiteral("？ ")));  // the ratio known so far is not put on it
      }
      if (std::string(group) == "wall") shot(w, "needs_wall.png");
    }
  }

  // The name it had still finds it.
  void theOldNameIsFound() {
    app::MainWindow w;
    QVERIFY(w.findChild<QAction*>(QStringLiteral("memberResultsAction"))->statusTip().contains(QStringLiteral("梁の検定を 3D で見る")));
    app::HelpWindow help(&w);
    help.search(QStringLiteral("梁の検定を 3D で見る"));
    QCOMPARE(help.currentTopic(), QStringLiteral("architecture"));
  }
  // Lane structfig1: words in a small picture of a sheet are as wide as on the paper (a font's whole pixels made them wider: notes ran over the margin).
  void wordsKeepTheirWidthInASmallPicture() {
    const QString text = QString(60, QChar(0x56fd));
    // The letters' own width, not one letter a height: the CI machine has no Japanese font and shows a narrower box for each.
    QFont font(QStringLiteral("MS Gothic"));
    font.setStyleHint(QFont::SansSerif);
    font.setPixelSize(200);
    const double wide = QFontMetricsF(font).horizontalAdvance(text) / 200 * 2.5;
    for (const double k : {0.6, 1.1, 2.6, 3.82, 5.7}) {  // pixels a mm: a thumbnail … the preview
      draw::Sheet sheet;
      sheet.scale = 1, sheet.paperWidth = 210, sheet.paperHeight = 297;
      draw::Item i;
      i.kind = draw::Item::Kind::Text, i.pen = draw::Pen::Visible;
      i.text = text.toStdString(), i.height = 2.5, i.points = {gp_Pnt2d(25, 150)};
      sheet.items = {i};
      QImage image(static_cast<int>(210 * k), static_cast<int>(297 * k), QImage::Format_RGB32);
      image.fill(Qt::white);
      {
        QPainter p(&image);
        app::renderSheet(p, sheet, QRectF(0, 0, 210 * k, 297 * k));
      }
      int left = image.width(), right = -1;
      for (int y = 0; y < image.height(); ++y)
        for (int x = 0; x < image.width(); ++x)
          if (qGray(image.pixel(x, y)) < 245) left = std::min(left, x), right = std::max(right, x);
      const double end = 25 + wide;
      QVERIFY2(right > 0 && right + 1 <= end * k + 1.5 && right >= (end - 2.5) * k - 1.5, qPrintable(QStringLiteral("%1 px/mm: %2 mm of %3").arg(k).arg(right / k).arg(end)));
      QVERIFY(left >= 25 * k - 1.5);
    }
  }
};
QTEST_MAIN(StructView2Gui)
#include "test_structview2_gui.moc"
