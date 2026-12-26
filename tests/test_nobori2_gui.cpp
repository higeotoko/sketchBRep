// Lane nobori2 (docs/lanes/nobori2.md): the 登り梁's checks on screen. The timber frame dialog's 小屋組の形 has the
// level frame (火打ち / 屋根面), the 振れ止め (転び止め) and the marks' letters (符号の頭文字, nobori1 の聞く事 5); the
// letters go into the project's overrides in the same proposal as the frame (one undo). The 架構チェック panel lists
// the NOB rows; clicking one lights its members (and the places it names) in 3D.
#include <QtTest/QtTest>
#include <QAbstractButton>
#include <QAction>
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QStandardPaths>
#include <QTableWidget>
#include <QToolButton>
#include <functional>
#include <nlohmann/json.hpp>
#include "AiBridge.h"
#include "FrameCheckPanel.h"
#include "MainWindow.h"
#include "Viewport.h"
#include "sbr/api/CommandApi.h"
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
void answerBoxes(QString* said) {
  auto* timer = new QTimer;
  QObject::connect(timer, &QTimer::timeout, [said] {
    if (auto* box = qobject_cast<QMessageBox*>(QApplication::activeModalWidget())) {
      if (box->windowTitle() == QStringLiteral("登り梁を桁に載せる")) {
        box->button(QMessageBox::Yes)->click();
        return;
      }
      *said += box->windowTitle() + QStringLiteral(": ") + box->text() + QStringLiteral("\n");
      box->reject();
    }
  });
  timer->start(100);
}
}  // namespace

class Nobori2Gui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }
  void checksOnScreen() {
    try {
      run();
    } catch (const std::exception& e) {
      QFAIL(e.what());
    }
  }

 private:
  void run() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    api::CommandApi api{m};
    const auto call = [&](const std::string& command, const json& args) {
      return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    };
    json r = call("generate_frame", {{"inputs", {{"x_bays", 6}, {"y_bays", 4}, {"storeys", 1}}}, {"preview", false},
                                     {"expected_revision", m.history().revision()}});
    QVERIFY2(r.value("ok", false), r.dump().c_str());
    const std::string frame = r.at("result").at("frame");
    double eave = 0;
    for (const auto& l : m.levels())
      if (l.id == r.at("result").at("levels").at("eave_top").get<std::string>()) eave = l.elevation;
    r = call("create_roof", {{"outline", json::array({{0, 0}, {6 * 910, 0}, {6 * 910, 4 * 910}, {0, 4 * 910}})}, {"kind", "gable"},
                             {"height", eave}, {"pitch", 4}, {"eave", 600}});
    QVERIFY2(r.value("ok", false), r.dump().c_str());
    QString boxes;
    answerBoxes(&boxes);
    bool seen = false;
    whenDialog(QStringLiteral("timberFrameDialog"), [&](QDialog* dialog) {
      auto* nobori = dialog->findChild<QToolButton*>(QStringLiteral("timberFraming_main_noboribari"));
      auto* diaphragm = dialog->findChild<QComboBox*>(QStringLiteral("timberNoboriDiaphragm"));
      auto* blocking = dialog->findChild<QCheckBox*>(QStringLiteral("timberNoboriBlocking"));
      auto* prefix = dialog->findChild<QLineEdit*>(QStringLiteral("timberNoboriMarkPrefix"));
      auto* preview = dialog->findChild<QPushButton*>(QStringLiteral("timberPreview"));
      if (!nobori || !diaphragm || !blocking || !prefix || !preview) return dialog->reject();
      nobori->click();
      // the defaults: 火打ち at the 桁's corners, 転び止め, the letters G
      seen = diaphragm->isVisibleTo(dialog) && diaphragm->currentData().toString() == QStringLiteral("hiuchi") &&
             blocking->isChecked() && prefix->text() == QStringLiteral("G");
      prefix->clear();
      QTest::keyClicks(prefix, QStringLiteral("t"));  // typed small, kept capital
      seen = seen && prefix->text() == QStringLiteral("T");
      // lane nobori7: the 棟持ち柱's section (管柱と同じ, then the columns' sections)
      auto* ridgePost = dialog->findChild<QComboBox*>(QStringLiteral("timberNoboriRidgePost"));
      seen = seen && ridgePost && ridgePost->count() >= 3 && ridgePost->currentData().toString().isEmpty() &&
             ridgePost->findData(QStringLiteral("TIMBER-120x120")) > 0;
      if (const QByteArray shots = qgetenv("SBR_NOBORI_SHOTS"); !shots.isEmpty()) {
        QApplication::processEvents();
        if (auto* box = dialog->findChild<QWidget*>(QStringLiteral("timberRoofFraming")))
          box->grab().save(QString::fromLocal8Bit(shots) + QStringLiteral("/nobori2_dialog.png"));
      }
      preview->click();
    });
    w.setSelection({frame});
    w.findChild<QAction*>(QStringLiteral("timberFrameAction"))->trigger();
    QVERIFY2(seen, qPrintable(boxes));
    QVERIFY2(w.hasPendingProposal(), qPrintable(w.lastError() + boxes));
    w.applyProposal();
    // the letters in the project's overrides, the 火打ち and 転び止め made
    const auto letters = [&] {
      const auto it = m.document().settings().constructionOverrides.find("timber");
      if (it == m.document().settings().constructionOverrides.end()) return std::string();
      return json::parse(it->second).value("roles", json::object()).value("entries", json::object()).value("sloped_beam", json::object()).value("mark_prefix", std::string());
    };
    QCOMPARE(letters(), std::string("T"));
    int braces = 0, blocks = 0;
    for (const auto& o : m.document().objects()) {
      if (!o.attributes.count("frame_key") || !o.attributes.count("kind")) continue;
      braces += o.attributes.at("kind") == "horizontal_brace" && o.attributes.at("frame_key").find("/nobori/") != std::string::npos;
      blocks += o.attributes.at("kind") == "blocking";
    }
    QCOMPARE(braces, 4);
    QVERIFY(blocks > 0);
    // The panel: the NOB rows; a row clicked lights its members in 3D (the 棟木 and its 束, and the crossings without a
    // post as balls).
    w.findChild<QAction*>(QStringLiteral("frameCheckAction"))->trigger();
    auto* panel = w.findChild<app::FrameCheckPanel*>();
    QVERIFY(panel);
    QTRY_VERIFY_WITH_TIMEOUT(!panel->computing() && !panel->resultJson().empty(), 60000);
    auto* table = panel->findChild<QTableWidget*>(QStringLiteral("frameCheckResults"));
    QVERIFY(table);
    int ridgeRow = -1;
    QStringList rules;
    for (int row = 0; row < table->rowCount(); ++row) {
      rules << table->item(row, 1)->text();
      if (table->item(row, 1)->text() == QStringLiteral("NOB-02")) ridgeRow = row;
    }
    QVERIFY2(ridgeRow >= 0, qPrintable(rules.join(QStringLiteral(","))));
    QVERIFY2(rules.contains(QStringLiteral("NOB-05")), qPrintable(rules.join(QStringLiteral(","))));  // no product: 未評価
    table->setCurrentCell(ridgeRow, 0);
    QApplication::processEvents();
    QVERIFY2(panel->highlighted() >= 3, qPrintable(QString::number(panel->highlighted())));  // the 棟木, its 束, the balls
    QVERIFY(w.viewport().checkHighlightCount() > 0);
    if (const QByteArray shots = qgetenv("SBR_NOBORI_SHOTS"); !shots.isEmpty()) {
      w.aiBridge()->execute(json{{"command", "set_view"}, {"args", {{"view", "iso"}}}}.dump());
      QTest::qWait(500);
      const json shot = json::parse(w.aiBridge()->execute(json{{"command", "capture_view"}, {"args", json::object()}}.dump()));
      if (shot.value("ok", false))
        QFile::copy(QString::fromStdString(shot.at("result").at("image_path").get<std::string>()),
                    QString::fromLocal8Bit(shots) + QStringLiteral("/nobori2_lit.png"));
      panel->grab().save(QString::fromLocal8Bit(shots) + QStringLiteral("/nobori2_panel.png"));
    }
    // hidden: nothing stays lit
    panel->hide();
    QApplication::processEvents();
    QCOMPARE(w.viewport().checkHighlightCount(), std::size_t(0));
    // One undo takes back the frame and the letters together.
    QVERIFY(call("undo", json::object()).value("ok", false));
    QCOMPARE(letters(), std::string());
    QVERIFY2(boxes.isEmpty(), qPrintable(boxes));
  }
};
QTEST_MAIN(Nobori2Gui)
#include "test_nobori2_gui.moc"
