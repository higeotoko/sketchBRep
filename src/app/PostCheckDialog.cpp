// Lane post2 (docs/lanes/structurecalc.md): ツール › 木造 › 柱の軸力・座屈・めり込み…: every column's axial force with what hands it over,
// the check in 令第82条's combinations and with the wind on its face, the めりこみ under its foot, and the inputs with their
// sources. The same values as the AI's column_post_checks. 「入力を反映」 is one undo step. An empty cell is 未入力, never 0.
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScreen>
#include <QScrollArea>
#include <QTabWidget>
#include <QTableWidget>
#include <QVBoxLayout>
#include <algorithm>
#include <nlohmann/json.hpp>
#include <set>

#include "MainWindow.h"
#include "Messages.h"
#include "NumberFields.h"
#include "TableColumns.h"
#include "sbr/doc/BeamCheck.h"
#include "sbr/doc/StructuralChain.h"
#include "sbr/doc/PostCheck.h"

namespace sbr::app {
namespace {
using nlohmann::json;
QString q(const std::string& s) { return QString::fromStdString(s); }
std::string s(const QString& t) { return t.trimmed().toStdString(); }
QString num(const json& j, const char* key, int digits = 2) {
  return j.is_object() && j.contains(key) && j.at(key).is_number() ? QString::number(j.at(key).get<double>() + 0.0, 'f', digits) : QStringLiteral("—");
}
QString given(const json& j, const char* key) {
  return j.contains(key) && j.at(key).is_number() ? QString::number(j.at(key).get<double>(), 'g', 10) : QString();
}
QString word(const json& j, const char* key) { return j.is_object() && j.contains(key) && j.at(key).is_string() ? q(j.at(key).get<std::string>()) : QString(); }
QString statusWord(const QString& status) {
  if (status == QLatin1String("not_needed")) return QStringLiteral("引抜きの検定で見ます");  // lane structfig1: pulled there
  return status == QLatin1String("within") ? QStringLiteral("参考値内") : status == QLatin1String("over") ? QStringLiteral("外れる") : QStringLiteral("未評価");
}
QString joined(const json& list) {
  QStringList out;
  for (const auto& t : list) out << q(t.get<std::string>());
  return out.join(QStringLiteral("／"));
}
QTableWidget* makeTable(const char* name, const QStringList& headers, bool edit) {
  auto* t = new QTableWidget(0, static_cast<int>(headers.size()));
  t->setObjectName(QLatin1String(name));
  t->setHorizontalHeaderLabels(headers);
  t->setWordWrap(false);
  if (!edit) {
    t->setEditTriggers(QAbstractItemView::NoEditTriggers);
    t->setSelectionBehavior(QAbstractItemView::SelectRows);
    t->setSelectionMode(QAbstractItemView::SingleSelection);
  }
  return t;
}
void addRow(QTableWidget* t, const QStringList& cells) {
  const int r = t->rowCount();
  t->insertRow(r);
  for (int c = 0; c < cells.size(); ++c) {
    auto* item = new QTableWidgetItem(cells[c]);
    if (cells[c].size() > 24) item->setToolTip(cells[c]);
    t->setItem(r, c, item);
  }
}
QString textAt(const QTableWidget* t, int r, int c) { return t->item(r, c) ? t->item(r, c)->text() : QString(); }
void fit(QTableWidget* t) {  // the last column holds sentences: not made as wide as them
  t->resizeColumnsToContents();
  if (const int last = t->columnCount() - 1; last >= 0) t->setColumnWidth(last, std::min(t->columnWidth(last), 460));
}
// The columns of the 「柱ごとの値」 table after 「どの柱」: PostCheck's keys.
struct Value {
  const char *key, *label;
};
constexpr Value kValues[] = {{"gp_kn", "G＋P kN"}, {"s_kn", "積雪 S kN"}, {"k_kn", "地震の圧縮 kN"}, {"w_kn", "暴風の圧縮 kN"}, {"k_foot_kn", "同 柱脚・地震 kN"}, {"w_foot_kn", "同 柱脚・暴風 kN"}, {"roof_press_kn", "屋根を押す風 kN"},
                             {"length_x_mm", "座屈長さ X mm"}, {"length_y_mm", "座屈長さ Y mm"}, {"wind_width_mm", "風の幅 mm"}, {"section_factor", "断面の残り"}, {"foot_area_mm2", "柱脚の面積 mm²"}};
constexpr int kValueCount = static_cast<int>(std::size(kValues));
}  // namespace

void MainWindow::showPostCheckDialog() {
  QDialog dialog(this);
  dialog.setObjectName(QStringLiteral("postCheckDialog"));
  dialog.setWindowTitle(tr("柱の軸力・座屈・めり込み（参考）"));
  auto* layout = new QVBoxLayout(&dialog);
  auto* summary = new QLabel;
  summary->setObjectName(QStringLiteral("postCheckSummary"));
  summary->setWordWrap(true);
  layout->addWidget(summary);
  auto* tabs = new QTabWidget;
  tabs->setObjectName(QStringLiteral("postCheckTabs"));
  layout->addWidget(tabs, 1);
  const auto withDetail = [&](QTableWidget* table, const char* name, const QString& title) {
    auto* page = new QWidget;
    auto* in = new QVBoxLayout(page);
    in->addWidget(table, 3);
    auto* detail = new QPlainTextEdit;
    detail->setObjectName(QLatin1String(name));
    detail->setReadOnly(true);
    in->addWidget(detail, 2);
    tabs->addTab(page, title);
    return detail;
  };
  auto* checks = makeTable("postCheckTable", {tr("階"), tr("柱"), tr("断面"), tr("座屈長さ X"), tr("座屈長さ Y"), QStringLiteral("λ"), tr("G＋P kN"), tr("常時の比"), tr("積雪（長期）"), tr("積雪（短期）"), tr("暴風"),
                                             tr("地震"), tr("面外の風 X"), tr("面外の風 Y"), tr("いちばん大きい比"), tr("結果"), tr("足りない物")}, false);
  auto* checkDetail = withDetail(checks, "postCheckDetail", tr("座屈と面外の風"));
  auto* axial = makeTable("postAxialTable", {tr("階"), tr("柱"), tr("固定 G kN"), tr("積載 P kN"), tr("屋根の雪を受ける面積 ㎡"), tr("積雪 S kN"), tr("渡してくる物の数"), tr("内訳")}, false);
  auto* axialDetail = withDetail(axial, "postAxialDetail", tr("軸力の集計"));
  auto* bearing = makeTable("postBearingTable", {tr("階"), tr("柱"), tr("下の材"), tr("面積 Ae mm²"), tr("常時の比"), tr("積雪（長期）"), tr("積雪（短期）"), tr("暴風"), tr("地震"), tr("結果"), tr("足りない物")}, false);
  auto* bearingDetail = withDetail(bearing, "postBearingDetail", tr("柱脚のめり込み"));

  // ---- the inputs
  auto* inputs = new QWidget;
  auto* in = new QVBoxLayout(inputs);
  const auto words = [&](const QString& t) {
    auto* l = new QLabel(t);
    l->setWordWrap(true);
    in->addWidget(l);
  };
  words(tr("空欄は未入力です（0 とは見ません）。数には出典が要ります。"));
  auto* form = new QFormLayout;
  const auto field = [&](const char* name, const QString& empty) {
    auto* e = new QLineEdit;
    e->setObjectName(QLatin1String(name));
    e->setPlaceholderText(empty);
    return e;
  };
  const auto line = [&](const QString& label, std::initializer_list<QWidget*> widgets) {
    auto* row = new QHBoxLayout;
    for (auto* w : widgets) row->addWidget(w, 1);
    form->addRow(label, row);
  };
  auto* timber = new QComboBox;
  timber->setObjectName(QStringLiteral("postTimberRow"));
  timber->addItem(tr("柱の小径・構造材料の入力の材"), QString());
  timber->addItem(tr("自分の値（右に Fc・Fb・Ft と出典）"), QStringLiteral("own"));
  for (const auto& r : doc::timberStrengthRows())
    if (r.fc > 0) timber->addItem(q(r.kind + " " + r.species + (r.grade.empty() ? "" : " " + r.grade)), q(r.id));
  auto *fc = field("postFc", tr("Fc N/mm²")), *fb = field("postFb", tr("Fb N/mm²")), *ft = field("postFt", tr("Ft N/mm²（引張り）")), *timberSource = field("postTimberSource", tr("出典"));
  line(tr("柱の材"), {timber, fc, fb, ft, timberSource});
  auto* region = new QComboBox;
  region->setObjectName(QStringLiteral("postSnowRegion"));
  region->addItem(tr("敷地の地域のデータを使う"), QString());
  region->addItem(tr("多雪区域でない"), QStringLiteral("general"));
  region->addItem(tr("多雪区域"), QStringLiteral("heavy"));
  auto *depth = field("postSnowDepth", tr("垂直積雪量 cm")), *unit = field("postSnowUnit", tr("単位荷重 N/㎡/cm")), *snowSource = field("postSnowSource", tr("出典"));
  line(tr("積雪"), {region, depth, unit, snowSource});
  auto *speed = field("postWindQ", tr("速度圧 q N/㎡")), *cf = field("postWindCf", tr("風力係数 Cf（空欄：1.0）")), *increase = field("postWindIncrease", tr("割増し（空欄：なし）")), *windSource = field("postWindSource", tr("出典"));
  line(tr("面外の風"), {speed, cf, increase, windSource});
  auto *live = field("postLive", tr("N/㎡（空欄：1,300）")), *liveSource = field("postLiveSource", tr("出典"));
  line(tr("2 階より上の床の積載"), {live, liveSource});
  auto *tenon = field("postTenon", tr("mm²（無い時は 0）")), *tenonSource = field("postTenonSource", tr("出典"));
  line(tr("柱脚のほぞ穴の面積"), {tenon, tenonSource});
  auto *sill = field("postFcvSill", tr("Fcv N/mm²（空欄：土台の検定の材）")), *sillSource = field("postFcvSillSource", tr("出典"));
  line(tr("土台のめり込みの基準強度"), {sill, sillSource});
  auto *beam = field("postFcvBeam", tr("Fcv N/mm²（空欄：梁の材）")), *beamSource = field("postFcvBeamSource", tr("出典"));
  line(tr("梁のめり込みの基準強度"), {beam, beamSource});
  in->addLayout(form);
  words(tr("柱ごとの値（1 本の行が、全部の行より先に使われます）。「地震の圧縮」「暴風の圧縮」は、壁が柱へ入れる力です（接合部・鉛直構面の計算から）。空欄の軸力はモデルの集計を使います。"));
  QStringList headers{tr("どの柱")};
  for (const auto& v : kValues) headers << QString::fromUtf8(v.label);
  headers << tr("常時湿潤") << tr("出典");
  auto* each = makeTable("postColumnTable", headers, true);
  each->setMinimumHeight(180);
  in->addWidget(each, 1);
  auto* buttonsRow = new QHBoxLayout;
  auto *add = new QPushButton(tr("柱の行を足す")), *remove = new QPushButton(tr("選んだ行を消す"));
  add->setObjectName(QStringLiteral("postColumnAdd"));
  remove->setObjectName(QStringLiteral("postColumnRemove"));
  buttonsRow->addWidget(add);
  buttonsRow->addWidget(remove);
  buttonsRow->addStretch(1);
  in->addLayout(buttonsRow);
  auto* apply = new QPushButton(tr("入力を反映"));
  apply->setObjectName(QStringLiteral("postCheckApply"));
  auto* scroll = new QScrollArea;
  scroll->setWidgetResizable(true);
  scroll->setWidget(inputs);
  auto* inputPage = new QWidget;
  auto* inputLayout = new QVBoxLayout(inputPage);
  inputLayout->addWidget(scroll, 1);
  inputLayout->addWidget(apply, 0, Qt::AlignRight);
  tabs->addTab(inputPage, tr("入力"));
  auto* basis = new QPlainTextEdit;
  basis->setObjectName(QStringLiteral("postCheckBasis"));
  basis->setReadOnly(true);
  tabs->addTab(basis, tr("式と根拠"));

  auto* message = new QLabel;
  message->setObjectName(QStringLiteral("postCheckMessage"));
  message->setWordWrap(true);
  layout->addWidget(message);
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close);
  layout->addWidget(buttons);
  QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);

  json result;
  std::vector<QString> checkTexts, axialTexts, bearingTexts;
  const auto columnName = [](const json& c) {
    const auto& at = c.at("at");
    return (c.value("kind", std::string()) == "through_column" ? QStringLiteral("通し柱 ") : QString()) +
           QStringLiteral("X %1・Y %2").arg(at[0].get<double>() + 0.0, 0, 'f', 0).arg(at[1].get<double>() + 0.0, 0, 'f', 0);
  };
  const auto fill = [&] {
    result = json::parse(doc::chainAnswer(modeler_.document(), "posts"));
    const auto told = [&](const char* group) {
      const auto& c = result.at("counts").at(group);
      return tr("参考値内 %1・外れる %2・未評価 %3").arg(c.at("within").get<int>()).arg(c.at("over").get<int>()).arg(c.at("not_evaluated").get<int>());
    };
    summary->setText(tr("柱：%1　柱脚のめり込み：%2\n%3\n%4%5")
                         .arg(told("columns"), told("bearings"), word(result, "notice"), word(result.at("balance"), "text"),
                              result.at("missing").empty() ? QString() : tr("\n足りない物：") + joined(result.at("missing"))));
    for (auto* t : {checks, axial, bearing}) t->setRowCount(0);
    checkTexts.clear(), axialTexts.clear(), bearingTexts.clear();
    const auto ratio = [&](const json& c, const char* id) {
      for (const auto& k : c.at("cases"))
        if (k.at("case") == id) return k.contains("kind") && !k.at("ratio").is_number() ? tr("引張り") : num(k, "ratio") + (k.at("status") == "not_evaluated" && k.at("ratio").is_number() ? tr("＋（不足あり）") : QString());
      return QStringLiteral("—");
    };
    const auto cases = [&](const json& c) {
      QString out;
      for (const auto& k : c.at("cases")) out += QStringLiteral("\n") + word(k, "label") + QStringLiteral("（") + word(k, "formula") + QStringLiteral("）　") + statusWord(word(k, "status")) + QStringLiteral("\n　") + word(k, "text");
      return out;
    };
    for (const auto& c : result.at("columns")) {
      const QString storey = QString::number(c.at("storey").get<int>()), name = columnName(c);
      const json& a = c.at("axial");
      addRow(checks, {storey, name, word(c, "section"), num(c, "free_x_mm", 0), num(c, "free_y_mm", 0), num(c, "slenderness", 1), num(a, "gp_kn"), ratio(c, "long_always"), ratio(c, "long_snow"), ratio(c, "short_snow"),
                      ratio(c, "short_wind"), ratio(c, "short_quake"), ratio(c, "face_wind_x"), ratio(c, "face_wind_y"),
                      c.at("worst").is_object() ? num(c.at("worst"), "ratio") + QStringLiteral("（") + word(c.at("worst"), "label") + QStringLiteral("）") : QStringLiteral("—"), statusWord(word(c, "status")), joined(c.at("missing"))});
      checkTexts.push_back(word(c, "place") + QStringLiteral("\n") + word(c, "slenderness_text") + cases(c));
      addRow(axial, {storey, name, num(a, "g_kn"), num(a, "p_kn"), num(a, "snow_m2"), num(a, "s_kn"), QString::number(a.at("parts").size()), word(a, "text")});
      QString more = word(c, "place");
      for (const auto& p : a.at("parts")) more += tr("\n・%1：G %2 kN、P %3 kN、雪 %4 ㎡").arg(word(p, "from"), num(p, "g_kn"), num(p, "p_kn"), num(p, "snow_m2"));
      more += QStringLiteral("\n") + word(a, "text");
      if (!a.at("missing").empty()) more += tr("\n重さの分からない物：") + joined(a.at("missing"));
      axialTexts.push_back(more);
    }
    for (const auto& b : result.at("bearings")) {
      const QString place = word(b, "place");
      addRow(bearing, {QString::number(b.at("storey").get<int>()), place.section(QStringLiteral("階 "), 1), word(b, "on_name"), num(b.at("area"), "ae_mm2", 0), ratio(b, "long_always"), ratio(b, "long_snow"),
                       ratio(b, "short_snow"), ratio(b, "short_wind"), ratio(b, "short_quake"), statusWord(word(b, "status")), joined(b.at("missing"))});
      bearingTexts.push_back(place + QStringLiteral("\n") + word(b.at("area"), "text") + cases(b));
    }
    for (auto* t : {checks, axial, bearing}) {
      fit(t);
      if (t->rowCount() > 0) t->setCurrentCell(0, 0);
    }
    QStringList lines;
    const auto& on = result.at("conditions");
    lines << tr("柱の材：") + word(on, "timber") << tr("積雪：") + word(on, "snow") << tr("面外の風：") + word(on, "wind") << tr("壁からの圧縮：") + word(on, "lateral");
    for (const auto& [part, title] : {std::pair<const char*, QString>{"notes", tr("このモデルの読み方")}, {"assumptions", tr("いつもの決め事")}, {"basis", tr("根拠")}}) {
      if (result.at(part).empty()) continue;
      lines << QString() << title;
      for (const auto& t : result.at(part)) lines << QStringLiteral("・") + q(t.get<std::string>());
    }
    basis->setPlainText(lines.join(QLatin1Char('\n')));
  };
  const auto addColumnRow = [&](const std::string& key, const json& row) {
    const int r = each->rowCount();
    each->insertRow(r);
    auto* who = new QComboBox;
    who->addItem(tr("柱（全部）"), QStringLiteral("role:column"));
    who->addItem(tr("通し柱（全部）"), QStringLiteral("role:through_column"));
    std::set<int> storeys;
    for (const auto& c : result.at("columns")) storeys.insert(c.at("storey").get<int>());
    for (const int f : storeys) {
      who->addItem(tr("%1 階の柱（全部）").arg(f), QStringLiteral("role:column@%1").arg(f));
      who->addItem(tr("%1 階の通し柱（全部）").arg(f), QStringLiteral("role:through_column@%1").arg(f));
    }
    for (const auto& c : result.at("columns")) who->addItem(word(c, "place"), word(c, "key"));
    if (who->findData(q(key)) < 0) who->addItem(q(key), q(key));
    who->setCurrentIndex(who->findData(q(key)));
    each->setCellWidget(r, 0, who);
    for (int i = 0; i < kValueCount; ++i) each->setItem(r, 1 + i, new QTableWidgetItem(given(row, kValues[i].key)));
    auto* wet = new QTableWidgetItem;
    wet->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsUserCheckable);
    wet->setCheckState(row.value("wet", false) ? Qt::Checked : Qt::Unchecked);
    each->setItem(r, 1 + kValueCount, wet);
    each->setItem(r, 2 + kValueCount, new QTableWidgetItem(word(row, "source")));
  };
  const auto part = [&](const char* key) { return result.at("input").value(key, json::object()); };
  const auto fillInputs = [&] {
    const json t = part("column_timber"), n = part("snow"), w = part("wind"), l = part("live"), h = part("tenon"), b = part("bearing");
    timber->setCurrentIndex(std::max(0, timber->findData(t.contains("fc") ? QStringLiteral("own") : word(t, "row"))));
    fc->setText(given(t, "fc")), fb->setText(given(t, "fb")), ft->setText(given(t, "ft")), timberSource->setText(word(t, "source"));
    region->setCurrentIndex(std::max(0, region->findData(word(n, "region"))));
    depth->setText(given(n, "depth_cm")), unit->setText(given(n, "unit_n_m2_cm")), snowSource->setText(word(n, "source"));
    speed->setText(given(w, "q_n_m2")), cf->setText(given(w, "cf")), increase->setText(given(w, "increase")), windSource->setText(word(w, "source"));
    live->setText(given(l, "n_m2")), liveSource->setText(word(l, "source"));
    tenon->setText(given(h, "area_mm2")), tenonSource->setText(word(h, "source"));
    const json bs = b.value("sill", json::object()), bb = b.value("beam", json::object());
    sill->setText(given(bs, "fcv")), sillSource->setText(word(bs, "source"));
    beam->setText(given(bb, "fcv")), beamSource->setText(word(bb, "source"));
    each->setRowCount(0);
    const json rows = part("columns");  // kept while it is gone through
    for (const auto& [key, row] : rows.items()) addColumnRow(key, row);
    fitColumnsToContents(each);
  };
  fill();
  fillInputs();
  const auto follow = [&](QTableWidget* table, QPlainTextEdit* detail, std::vector<QString>& texts) {
    const auto show = [table, detail, &texts] {
      const int r = table->currentRow();
      detail->setPlainText(r >= 0 && r < static_cast<int>(texts.size()) ? texts[static_cast<std::size_t>(r)] : QString());
    };
    show();
    QObject::connect(table, &QTableWidget::itemSelectionChanged, &dialog, show);
  };
  follow(checks, checkDetail, checkTexts);
  follow(axial, axialDetail, axialTexts);
  follow(bearing, bearingDetail, bearingTexts);
  QObject::connect(add, &QPushButton::clicked, &dialog, [&] {
    addColumnRow("role:column", json::object());
    fitColumnsToContents(each);
  });
  QObject::connect(remove, &QPushButton::clicked, &dialog, [&] {
    if (each->currentRow() >= 0) each->removeRow(each->currentRow());
  });
  QObject::connect(apply, &QPushButton::clicked, &dialog, [&] {
    QString wrong;
    const auto put = [&](json& row, const char* key, const QString& text, const QString& what) {
      if (text.trimmed().isEmpty()) return;
      const auto v = numberFromText(text);
      if (v) row[key] = *v;
      else if (wrong.isEmpty()) wrong = tr("%1「%2」は数で入れます").arg(what, text);
    };
    const auto sourced = [&](json row, const QLineEdit* source) {
      if (!s(source->text()).empty()) row["source"] = s(source->text());
      return row.empty() ? json(nullptr) : row;
    };
    json change = json::object(), row = json::object();
    const QString chosen = timber->currentData().toString();
    if (chosen == QLatin1String("own")) {
      put(row, "fc", fc->text(), QStringLiteral("Fc"));
      put(row, "fb", fb->text(), QStringLiteral("Fb"));
      put(row, "ft", ft->text(), QStringLiteral("Ft"));
      change["column_timber"] = sourced(row, timberSource);
    } else change["column_timber"] = chosen.isEmpty() ? json(nullptr) : json{{"row", s(chosen)}};
    row = json::object();
    if (!region->currentData().toString().isEmpty()) row["region"] = s(region->currentData().toString());
    put(row, "depth_cm", depth->text(), tr("垂直積雪量"));
    put(row, "unit_n_m2_cm", unit->text(), tr("積雪の単位荷重"));
    change["snow"] = sourced(row, snowSource);
    row = json::object();
    put(row, "q_n_m2", speed->text(), tr("速度圧"));
    put(row, "cf", cf->text(), tr("風力係数"));
    put(row, "increase", increase->text(), tr("割増し"));
    change["wind"] = sourced(row, windSource);
    row = json::object();
    put(row, "n_m2", live->text(), tr("床の積載"));
    change["live"] = sourced(row, liveSource);
    row = json::object();
    put(row, "area_mm2", tenon->text(), tr("ほぞ穴の面積"));
    change["tenon"] = sourced(row, tenonSource);
    row = json::object();
    put(row, "fcv", sill->text(), tr("土台の Fcv"));
    change["bearing"]["sill"] = sourced(row, sillSource);
    row = json::object();
    put(row, "fcv", beam->text(), tr("梁の Fcv"));
    change["bearing"]["beam"] = sourced(row, beamSource);
    // as it is in the table: what is no longer there is taken away
    json columns = json::object();
    const json before = part("columns");
    for (const auto& one : before.items()) columns[one.key()] = nullptr;
    for (int r = 0; r < each->rowCount(); ++r) {
      const auto* who = qobject_cast<QComboBox*>(each->cellWidget(r, 0));
      const std::string key = s(who->currentData().toString());
      if (columns.contains(key) && columns.at(key).is_object() && wrong.isEmpty()) wrong = tr("「%1」の行が 2 つあります").arg(who->currentText());
      row = json::object();
      for (int i = 0; i < kValueCount; ++i) put(row, kValues[i].key, textAt(each, r, 1 + i), QString::fromUtf8(kValues[i].label));
      if (each->item(r, 1 + kValueCount)->checkState() == Qt::Checked) row["wet"] = true;
      if (const std::string from = s(textAt(each, r, 2 + kValueCount)); !from.empty()) row["source"] = from;
      if (!row.empty()) columns[key] = row;
    }
    change["columns"] = columns;
    if (!wrong.isEmpty()) {
      message->setText(wrong);
      return;
    }
    const auto text = doc::postCheckText(modeler_.document(), change.dump());
    const Status status = text ? doc::setPostCheck(modeler_, *text) : Status::failure(text.error());
    if (!status) {
      message->setText(userMessage(q(status.message())));
      return;
    }
    fill();
    fillInputs();
    message->setText(tr("入力を反映して、計算し直しました（Ctrl+Z で戻せます）"));
    tabs->setCurrentIndex(0);
  });
  const QRect area = screen() ? screen()->availableGeometry() : QRect(0, 0, 1200, 800);
  dialog.resize(std::min(1280, area.width() * 9 / 10), std::min(800, area.height() * 9 / 10));
  dialog.exec();
}

}  // namespace sbr::app
