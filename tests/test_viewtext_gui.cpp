// Lane base522: no letter of the 3D view or a plan comes out blank: every letter the program's own texts are written with, whatever
// label they get into, is in the view's font or is written with others; and every label is made in the one place that sees to it.
#include <QtTest/QtTest>
#include <QDirIterator>
#include <QFile>
#include <map>
#include "ViewText.h"

using namespace sbr;

class ViewText : public QObject {
  Q_OBJECT
 private slots:
  void everyLetterOfTheProgramIsDrawn() {
    if (app::viewFont().empty()) QSKIP("no Japanese font on this computer");
    std::map<char32_t, QString> letters;  // and a file it is in
    QString made;                         // labels made beside ViewText.cpp
    for (const char* folder : {"/src", "/tests/data"}) {
      QDirIterator files(QStringLiteral(SBR_SOURCE_DIR) + QLatin1String(folder), {QStringLiteral("*.cpp"), QStringLiteral("*.h"), QStringLiteral("*.inc"), QStringLiteral("screen_commands.tsv")}, QDir::Files,
                         QDirIterator::Subdirectories);
      while (files.hasNext()) {
        QFile file(files.next());
        QVERIFY(file.open(QIODevice::ReadOnly));
        const QString name = file.fileName();
        const bool code = !name.endsWith(QStringLiteral(".tsv"));
        for (QString line : QString::fromUtf8(file.readAll()).split(QLatin1Char('\n'))) {
          if (code && line.trimmed().startsWith(QStringLiteral("//"))) continue;  // (what is beside the code goes too: some letters more)
          if (code && !name.endsWith(QStringLiteral("ViewText.cpp")) && (line.contains(QStringLiteral("new AIS_TextLabel")) || line.contains(QStringLiteral("SetText(TCollection"))))
            made += name + QLatin1Char('\n');
          for (const char32_t c : line.toStdU32String())
            if (c >= 0x80) letters.emplace(c, name);
        }
      }
    }
    QVERIFY(letters.size() > 1000);
    QVERIFY2(made.isEmpty(), qPrintable(made));
    for (const char* must : {"：", "（", "）", "・", "「", "㎡", "×", "→"}) QVERIFY(letters.count(QString::fromUtf8(must).toStdU32String().front()));
    QString blank;
    int others = 0;
    for (const auto& [c, where] : letters) {
      const QString as = QString::fromStdString(app::viewWords(QString::fromUcs4(&c, 1).toStdString()));
      bool drawn = as != QStringLiteral("?");
      for (const char32_t part : as.toStdU32String()) drawn = drawn && (part < 0x80 || app::viewFontHas(part));
      if (!drawn) blank += QStringLiteral("U+%1 %2 (%3)\n").arg(static_cast<uint>(c), 4, 16, QLatin1Char('0')).arg(QString::fromUcs4(&c, 1), where);
      others += as != QString::fromUcs4(&c, 1);
    }
    qInfo("%s: %d letters, %d written with others", app::viewFont().c_str(), static_cast<int>(letters.size()), others);
    QVERIFY2(blank.isEmpty(), qPrintable(blank));
  }
  void aLabelsWordsStay() {
    const std::string words = "居間\n13.25㎡（8.0 帖）：2FL・吹抜け";
    if (!app::viewFont().empty()) QCOMPARE(QString::fromStdString(app::viewWords(words)), QString::fromStdString(words));
  }
};

QTEST_MAIN(ViewText)
#include "test_viewtext_gui.moc"
