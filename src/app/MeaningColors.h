#pragma once
// Lane uifix3 (docs/lanes/uifix3.md): what a colour means, the same on every window (the colours themselves: sbr/doc/MeaningRgb.h).
// Never the colour alone: a mark (✕ ! ? ✓ –) or the word goes with it.
#include <optional>

#include <QColor>
#include <QIcon>
#include <QString>

#include <Quantity_Color.hxx>

class QLabel;
class QTableWidgetItem;
class QTreeWidgetItem;
class QListWidgetItem;

namespace sbr::app {

enum class Meaning {
  Bad,        // ✕ 足りない・当たる・受け取れない
  Attention,  // ! 未入力・要確認：人の手が要る
  Unrated,    // ? 未評価：まだ計算できない（合格ではない）
  Good,       // ✓ 足りている・入っている
  Guide,      // 選んでいる物・案内
  Aside,      // – 対象外・参考・補足
};

// Words in the meaning's colour, for the theme the application has now (light or dark).
QColor meaningText(Meaning meaning);
QColor meaningText(Meaning meaning, bool darkTheme);
bool darkTheme();
// A painted patch (a legend, a cell, 3D). inkOn: the black or white that reads on it.
QColor meaningFill(Meaning meaning);
QColor inkOn(const QColor& ground);
Quantity_Color meaningShape(Meaning meaning);
// A ground under white words (a refusal's bar, a pressed button), the same in both themes.
QColor meaningSolid(Meaning meaning);
// A row's pale ground, the theme's own words stay readable on it.
QColor meaningGround(Meaning meaning);

QString meaningMark(Meaning meaning);  // 「✕」 …; empty for Guide
QString marked(Meaning meaning, const QString& words);  // 「✕ 足りない」
// Rich text: `words` are escaped.
QString meaningSpan(Meaning meaning, const QString& words, bool bold = false);
QIcon meaningIcon(Meaning meaning);  // the mark, in its colour

// The meaning of a state's word as the checks write it (要確認・未入力・参考値内 …); none for a word that is not a judgement.
std::optional<Meaning> meaningOfState(const QString& state);

// A label in the meaning's colour, again when the theme changes; `extra`: more style (「font-weight: bold;」). The mark is the words'.
void showMeaning(QLabel* label, Meaning meaning, const QString& extra = {});
void showNoMeaning(QLabel* label);
// A row's cell: the words in the colour with the mark before them (an icon: the cell's text stays as it was).
void showMeaning(QTableWidgetItem* item, Meaning meaning);
void showMeaning(QListWidgetItem* item, Meaning meaning);
void showMeaning(QTreeWidgetItem* item, int column, Meaning meaning);

}  // namespace sbr::app
