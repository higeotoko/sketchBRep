// Lane uxreview2: see InputLinks.h.
#include "InputLinks.h"

#include <QAbstractButton>
#include <QAbstractSpinBox>
#include <QComboBox>
#include <QCoreApplication>
#include <QDialog>
#include <QLineEdit>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <QScrollArea>
#include <QTabWidget>
#include <QTableWidget>

namespace sbr::app {
namespace {
QString words(const char* text) { return QCoreApplication::translate("InputLinks", text); }
}  // namespace

std::vector<InputPlace> inputPlacesOf(const QString& missing) {
  const auto has = [&](const char* text) { return missing.contains(QString::fromUtf8(text)); };
  const auto field = [](const char* name, const char* label) { return std::vector<InputPlace>{{QStringLiteral("field:") + QLatin1String(name), words(label)}}; };
  const auto place = [](const char* target, const char* label) { return std::vector<InputPlace>{{QLatin1String(target), words(label)}}; };

  // --- the region's values: the address first when the municipality is not known
  if (has("地震地域係数 Z") || has("基準風速 V0")) {
    std::vector<InputPlace> out;
    if (has("地名地番") || has("市区町村が分か")) out.push_back({QStringLiteral("outline:address"), words("地名地番を入れる")});
    out.push_back({QStringLiteral("site_values"), words("地域の値を確定する")});
    return out;
  }
  // --- 建物の重さと地震力
  if (has("建築物の高さ h")) return field("seismicHeight", "高さを入れる");
  if (has("地盤の種別（")) return field("seismicSoil", "地盤の種別を選ぶ");
  if (has("令第88条第2項の区域")) return field("seismicSoftGround", "区域かどうかを選ぶ");
  if (has("多雪区域なので") || has("その他の荷重が 2 つ") || has("積雪荷重が 2 つ")) return field("seismicStoreys", "階ごとの荷重を入れる");
  if (has("多雪区域（令第86条第2項ただし書）かどうか")) return field("seismicHeavySnow", "多雪区域かどうかを選ぶ");
  if (has("令第84条の表に行が無く")) return field("seismicOthers", "値と出典を入れる");
  if (has("小屋組の横架材") && has("その他の荷重"))  // lane codereview3
    return {{QStringLiteral("frame"), words("架構を作る")}, {QStringLiteral("field:seismicStoreys"), words("その他の荷重を入れる")}};
  if (has("小屋組の横架材") || has("架構の床梁が無く")) return place("frame", "架構を作る");
  // --- 風圧力
  if (has("地表面粗度区分")) return field("windRoughness", "区分を選ぶ");
  if (has("建築物の高さ・軒の高さ") || has("建築物の高さ ")) return field("windHeight", "高さを入れる");
  if (has("階の床の高さ")) return place("levels", "レベルを決める");
  // --- 柱と梁の検定
  if (has("多雪区域かどうかが未入力") || has("多雪区域かどうかが決まりません")) return field("memberSnowRegion", "多雪区域かどうかを選ぶ");
  if (has("垂直積雪量が未入力")) return field("memberSnowDepth", "垂直積雪量を入れる");
  if (has("積雪の単位荷重が未入力")) return field("memberSnowUnit", "単位荷重を入れる");
  if (has("柱の材")) return field("memberColumnTimber", "柱の材を選ぶ");
  if (has("梁の材") || has("ヤング係数")) return place("structure:8", "梁の材を入れる");
  if (has("柱の力が未入力") || has("梁の力が未入力") || has("が未入力です（無い時は 0")) return field("memberForceTable", "部材の力を入れる");
  // --- 地盤と接地圧
  {
    std::vector<InputPlace> out;
    const auto also = [&](const char* target, const char* label) { out.push_back({QLatin1String(target), words(label)}); };
    if (has("基礎より上の建物の重さ")) {
      if (has("（短期）")) also("field:gs_loads_building_short_kn", "建物の重さ（短期）を入れる");
      else also("field:gs_loads_building_long_kn", "建物の重さを入れる");
    }
    if (has("基礎の重さ（kN")) also("field:gs_loads_foundation_kn", "基礎の重さを入れる");
    if (has("土の重さ（無ければ")) also("field:gs_loads_soil_kn", "土の重さを入れる");
    if (!out.empty()) return out;
    if (missing.startsWith(QStringLiteral("鉄筋・種類"))) return field("gs_rebar_grade", "鉄筋の種類を選ぶ");
    if (missing.startsWith(QStringLiteral("コンクリート・設計基準強度"))) return field("gs_concrete_fc_n_mm2", "強度を入れる");
    if (has("地震時の液状化のおそれ") || has("液状化のおそれが未入力")) return field("gs_ground_liquefaction", "液状化のおそれを選ぶ");
    if (has("地盤の種類が未入力")) return field("gs_ground_table_row", "地盤の種類を選ぶ");  // lane codereview2
    // lane codereview3
    if (has("未入力：底の面積") || has("力（長期か短期）")) return field("groundStressParts", "部分の面積と力を入れる");
    if (has("どれで比べるかを選") || (has("選んだ「") && has("出せません"))) return field("gs_ground_use", "比べる値を選ぶ");
    if (has("地盤の値がありません") || has("計算できる値がありません") || has("比べる地盤の許容応力度")) {
      also("structure:2", "地盤の調査の値を入れる");
      also("field:gs_ground_table_row", "地盤の種類から選ぶ");
      return out;
    }
    if (has("長期許容応力度") || has("SWS の表が未入力") || has("沈下の検討の記録") || has("基礎の底の深さが未入力")) return place("structure:2", "地盤の調査の値を入れる");
  }
  // --- 荷重 (令第84条)
  if (has("令第84条") || has("荷重の「") || has("積載荷重") || has("固定荷重")) return place("structure:7", "荷重を入れる");
  return {};
}

QString withoutAiWords(const QString& text) {
  QString out = text;
  static const QRegularExpression bracket(QStringLiteral("（AI(?: (?:は|では|なら) |：)[^（）]*）"));
  static const QRegularExpression sentence(QStringLiteral("[。、]?AI (?:は|では|なら) [A-Za-z_][^。）]*"));
  static const QRegularExpression code(QStringLiteral("（(?:[a-z]+_[a-z_0-9]+|source)(?: の [a-z_ ・]+)?(?:。([^）]*))?）"));
  // Lane uxwalk1: 「（AI の envelope_inputs）」「、AI の set_envelope_inputs で変えます」「。AI の a・b・c）」 too.
  static const QRegularExpression ofBracket(QStringLiteral("（AI の [A-Za-z_・ {},]+(?:で[^（）]*|と同じ[^（）]*)?）"));
  static const QRegularExpression ofWords(QStringLiteral("[。、]AI の [A-Za-z_・{},]+(?: と同じ)?"));
  out.remove(ofBracket);
  out.remove(ofWords);
  out.remove(bracket);
  out.remove(sentence);
  static const QRegularExpression keysAtEnd(QStringLiteral("。[a-z]+_[a-z_]+(?: [a-z0-9_]+)*）"));  // lane uxwalk1: keys at the end
  static const QRegularExpression colon(QStringLiteral("：[a-z]+_[a-z_]+(?=）)"));  // lane uifuzz1: 「…照合します：set_column_joints）」
  out.remove(colon);
  out.replace(keysAtEnd, QStringLiteral("）"));                                                    // of their brackets
  // Lane structux1: a key before the words of its bracket, 「（tenon。無い時は 0）」「（braces の brace_45x90。…」, and one in a sentence.
  static const QRegularExpression keyFirst(QStringLiteral("（[a-z][a-z_0-9.]{2,}(?: の [a-z_0-9.]+)?[：。](?=[^）])"));
  static const QRegularExpression keyInside(QStringLiteral("(?<=[^A-Za-z_]) [a-z]+(?:_[a-z0-9]+)+ (?=を)"));
  out.replace(keyFirst, QStringLiteral("（"));
  out.remove(keyInside);
  int at = 0;
  for (auto m = code.match(out, at); m.hasMatch(); m = code.match(out, at)) {  // 「（source。報告書など）」: 「（報告書など）」
    const QString kept = m.captured(1).isEmpty() ? QString() : QStringLiteral("（") + m.captured(1) + QStringLiteral("）");
    out.replace(m.capturedStart(), m.capturedLength(), kept);
    at = static_cast<int>(m.capturedStart() + kept.size());
  }
  return out;
}

QString wordsForPerson(const QString& text) {
  QString out = withoutAiWords(text);
  // The path to the window the words are in: nothing to follow there.
  static const QRegularExpression typed(QStringLiteral("ツール › 木造 › 風圧力（令87条）\\.\\.\\.で(入れます|直します)"));
  static const QRegularExpression here(QStringLiteral("ツール › 木造 › (?:風圧力（令87条）\\.\\.\\.|建物の重さと地震力)"));
  out.replace(typed, words("この画面で") + QStringLiteral("\\1"));
  out.remove(here);
  return out;
}

QString missingAsLinks(const QString& head, const QStringList& missing, const QStringList& after) {
  QString out = head.isEmpty() ? QString() : QStringLiteral("<div>") + head.toHtmlEscaped() + QStringLiteral("</div>");
  for (const QString& m : missing) {
    out += QStringLiteral("<div>・") + wordsForPerson(m).toHtmlEscaped();
    for (const InputPlace& p : inputPlacesOf(m))
      out += QStringLiteral("　<a href=\"%1\">%2</a>").arg(p.target.toHtmlEscaped(), p.label.toHtmlEscaped());
    out += QStringLiteral("</div>");
  }
  for (const QString& a : after) out += QStringLiteral("<div>") + wordsForPerson(a).toHtmlEscaped() + QStringLiteral("</div>");
  return out;
}

QString InputDialog::now() const {
  if (state) return state();
  QStringList out;
  const auto inputs = findChildren<QWidget*>();
  for (const QWidget* w : inputs) {
    if (const auto* line = qobject_cast<const QLineEdit*>(w)) out << line->text();
    else if (const auto* box = qobject_cast<const QComboBox*>(w)) out << box->currentText();
    else if (const auto* text = qobject_cast<const QPlainTextEdit*>(w); text && !text->isReadOnly()) out << text->toPlainText();
    else if (const auto* button = qobject_cast<const QAbstractButton*>(w); button && button->isCheckable()) out << QString::number(button->isChecked());
    else if (const auto* table = qobject_cast<const QTableWidget*>(w); table && table->editTriggers() != QAbstractItemView::NoEditTriggers)
      for (int r = 0; r < table->rowCount(); ++r)
        for (int c = 0; c < table->columnCount(); ++c)
          if (const auto* item = table->item(r, c); item && (item->flags() & Qt::ItemIsEditable)) out << item->text();
  }
  return out.join(QChar(0x1f));
}

void InputDialog::keepAsSaved() { saved_ = now(); }
bool InputDialog::changed() const { return now() != saved_; }

void InputDialog::reject() {
  if (!isVisible() || !apply || !changed()) return QDialog::reject();
  QMessageBox box(QMessageBox::Question, windowTitle(), words("入れた値が、まだモデルに入っていません。"), QMessageBox::NoButton, this);
  box.setObjectName(QStringLiteral("inputsNotApplied"));
  auto* keep = box.addButton(words("入れて閉じる"), QMessageBox::AcceptRole);
  keep->setObjectName(QStringLiteral("inputsNotAppliedKeep"));
  auto* drop = box.addButton(words("捨てて閉じる"), QMessageBox::DestructiveRole);
  drop->setObjectName(QStringLiteral("inputsNotAppliedDrop"));
  auto* back = box.addButton(words("入力に戻る"), QMessageBox::RejectRole);
  box.setDefaultButton(keep);
  box.setEscapeButton(back);
  box.exec();
  if (box.clickedButton() == drop) return QDialog::reject();
  if (box.clickedButton() == keep && apply() && isVisible()) QDialog::reject();
}

bool goToField(QDialog* dialog, const QString& objectName) {
  auto* field = dialog->findChild<QWidget*>(objectName);
  if (!field) return false;
  for (QWidget* w = field; w && w != dialog; w = w->parentWidget())
    for (QWidget* up = w->parentWidget(); up && up != dialog; up = up->parentWidget())
      if (auto* tabs = qobject_cast<QTabWidget*>(up); tabs && tabs->indexOf(w) >= 0) tabs->setCurrentWidget(w);
  for (QWidget* up = field->parentWidget(); up && up != dialog; up = up->parentWidget())
    if (auto* scroll = qobject_cast<QScrollArea*>(up)) scroll->ensureWidgetVisible(field);
  field->setFocus(Qt::OtherFocusReason);
  if (auto* table = qobject_cast<QTableWidget*>(field))  // its first cell one can type in and that is still empty
    for (int r = 0; r < table->rowCount(); ++r)
      for (int c = 0; c < table->columnCount(); ++c)
        if (const auto* item = table->item(r, c); item && (item->flags() & Qt::ItemIsEditable) && item->text().trimmed().isEmpty()) {
          table->setCurrentCell(r, c);
          return true;
        }
  return true;
}

}  // namespace sbr::app
