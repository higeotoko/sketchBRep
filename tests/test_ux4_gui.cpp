// docs/lanes/ux4.md (C9-1, docs/406 §7): the feel of the plan work.
//   段1 the status bar's coloured chips read in the light and the dark theme (they had a light background with the
//       theme's text colour: white on yellow in the dark theme).
// Pictures for the owner: set SBR_UX4_CAPTURE to a folder and the tests save what they looked at there.
#include <QtTest/QtTest>
#include <QApplication>
#include <QDir>
#include <QHash>
#include <QImage>
#include <QLabel>
#include <QPalette>
#include <QStandardPaths>
#include <QStatusBar>
#include <QStyleFactory>
#include <nlohmann/json.hpp>
#include "MainWindow.h"
#include "StatusBarStyle.h"
#include "sbr/api/CommandApi.h"
using namespace sbr;
using json = nlohmann::json;

namespace {
json run(api::CommandApi& api, const std::string& command, const json& args) {
  const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  if (!r.value("ok", false)) qWarning("%s", r.dump().c_str());
  return r.value("result", json());
}

QPalette darkPalette() {
  QPalette p;
  const QColor window(0x20, 0x20, 0x20), base(0x2b, 0x2b, 0x2b), text(0xff, 0xff, 0xff);
  for (const auto group : {QPalette::Active, QPalette::Inactive, QPalette::Disabled}) {
    p.setColor(group, QPalette::Window, window);
    p.setColor(group, QPalette::Base, base);
    p.setColor(group, QPalette::Button, window);
    p.setColor(group, QPalette::WindowText, text);
    p.setColor(group, QPalette::Text, text);
    p.setColor(group, QPalette::ButtonText, text);
  }
  return p;
}

// The chip as drawn: its background (the most common colour) and the colour farthest from it (the text).
double renderedContrast(QWidget* w, const QString& capture) {
  const QImage image = w->grab().toImage().convertToFormat(QImage::Format_RGB32);
  if (!capture.isEmpty()) image.save(capture);
  QHash<QRgb, int> counts;
  for (int y = 0; y < image.height(); ++y)
    for (int x = 0; x < image.width(); ++x) ++counts[image.pixel(x, y)];
  QRgb background = 0;
  int most = -1;
  for (auto it = counts.cbegin(); it != counts.cend(); ++it)
    if (it.value() > most) most = it.value(), background = it.key();
  double best = 1.0;
  for (auto it = counts.cbegin(); it != counts.cend(); ++it)
    best = std::max(best, app::contrastRatio(QColor(background), QColor(it.key())));
  return best;
}

QString captureDir() { return qEnvironmentVariable("SBR_UX4_CAPTURE"); }
QString capturePath(const QString& name) {
  const QString dir = captureDir();
  if (dir.isEmpty()) return {};
  QDir().mkpath(dir);
  return QDir(dir).filePath(name);
}
}  // namespace

class Ux4Gui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  // Every chip's own pair of colours reads (WCAG AA, 4.5:1).
  void chipColoursContrast() {
    for (const auto chip : {app::StatusChip::GroupEdit, app::StatusChip::ComponentEdit, app::StatusChip::Ai,
                            app::StatusChip::Constraint}) {
      const auto c = app::statusChipColors(chip);
      QVERIFY2(app::contrastRatio(c.background, c.text) >= 4.5, qPrintable(c.background.name() + " / " + c.text.name()));
      QVERIFY(app::statusChipStyle(chip).contains(QStringLiteral("color: ") + c.text.name()));
    }
  }

  // The chips as drawn in the window, light theme and dark theme (white text in the palette).
  void statusChipsReadInBothThemes_data() {
    QTest::addColumn<bool>("dark");
    QTest::newRow("light") << false;
    QTest::newRow("dark") << true;
  }
  void statusChipsReadInBothThemes() {
    QFETCH(bool, dark);
    const QPalette before = QApplication::palette();
    if (dark) QApplication::setPalette(darkPalette());
    {
      app::MainWindow w;
      w.resize(1400, 800);
      w.show();
      QVERIFY(QTest::qWaitForWindowExposed(&w));
      api::CommandApi api{w.modeler()};
      const json box = run(api, "create_box", {{"origin", {0, 0, 0}}, {"width", 1000}, {"depth", 1000}, {"height", 1000}});
      QVERIFY(box.contains("id"));
      const json group = run(api, "group", {{"ids", {box["id"]}}, {"name", "箱"}});
      QVERIFY(group.contains("id"));
      w.enterGroup(group["id"].get<std::string>());
      QApplication::processEvents();
      const QString theme = dark ? QStringLiteral("dark") : QStringLiteral("light");
      auto* context = w.findChild<QLabel*>(QStringLiteral("contextLabel"));
      QVERIFY(context && context->isVisible());
      QVERIFY(context->text().contains(QStringLiteral("グループ編集中")));
      const double groupContrast = renderedContrast(context, capturePath(theme + "_group_chip.png"));
      QVERIFY2(groupContrast >= 4.5, qPrintable(QString::number(groupContrast)));
      // The AI chip and the constraint chip, shown with a text for the look.
      for (const auto& [name, text] : {std::pair{QStringLiteral("aiLabel"), QStringLiteral("AI 連携 ON")},
                                       std::pair{QStringLiteral("constraintLabel"), QStringLiteral("方向ロック: 赤（X）")}}) {
        auto* label = w.findChild<QLabel*>(name);
        QVERIFY(label);
        label->setText(text);
        label->show();
        QApplication::processEvents();
        const double contrast = renderedContrast(label, capturePath(theme + "_" + name + ".png"));
        QVERIFY2(contrast >= 4.5, qPrintable(name + ": " + QString::number(contrast)));
      }
      if (!captureDir().isEmpty()) w.statusBar()->grab().save(capturePath(theme + "_statusbar.png"));
    }
    QApplication::setPalette(before);
  }
};

QTEST_MAIN(Ux4Gui)
#include "test_ux4_gui.moc"
