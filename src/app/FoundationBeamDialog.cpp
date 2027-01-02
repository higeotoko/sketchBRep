// Lane fbeam1 (docs/lanes/structurecalc.md): 基礎梁と底盤の曲げ・せん断 (ツール › 基礎). What the person writes is above, the table of what comes out,
// with the steps' values, below, made again as they write; OK keeps it in one undo step. An empty field is 未入力, or the model's own
// value (shown in grey words): nothing is filled in for them.
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <QScreen>
#include <QScrollArea>
#include <QSplitter>
#include <QTabWidget>
#include <QTableWidget>
#include <QTimer>
#include <QVBoxLayout>
#include <algorithm>
#include <functional>
#include <set>
#include <vector>

#include <nlohmann/json.hpp>

#include "MainWindow.h"
#include "Messages.h"
#include "sbr/doc/FoundationBeam.h"

namespace sbr::app {
namespace {
using nlohmann::json;
QString q(const std::string& s) { return QString::fromStdString(s); }
json wordsOf(const QString& text) {
  const QString t = text.trimmed();
  return t.isEmpty() ? json() : json(t.toStdString());
}
// What cannot be read as a number stays as the words written: the check then names the field instead of dropping the value.
json numberOf(const QString& text) {
  bool ok = false;
  const double v = text.trimmed().toDouble(&ok);
  return ok ? json(v) : wordsOf(text);
}
QString shown(const json& in, const char* key) {
  if (!in.is_object() || !in.contains(key)) return {};
  const json& v = in.at(key);
  if (v.is_number()) return QString::number(v.get<double>(), 'g', 10);
  return v.is_string() ? q(v.get<std::string>()) : QString();
}
json group(const json& in, const std::string& key) { return in.is_object() && in.contains(key) && in.at(key).is_object() ? in.at(key) : json::object(); }
QString cell(const QTableWidget* t, int row, int column) { return t->item(row, column) ? t->item(row, column)->text() : QString(); }

enum class Kind { Number, Whole, Bars, Pitched, Bar };  // 12.5 | 2 | "2-D13" | "D10@200 フック" | "D13"
struct Field {
  const char* key;
  Kind kind;
};
json read(const QString& text, Kind kind) {
  const QString t = text.trimmed();
  if (t.isEmpty()) return {};
  if (kind == Kind::Number) return numberOf(t);
  if (kind == Kind::Bar) return wordsOf(t);
  if (kind == Kind::Whole) {
    bool ok = false;
    const int v = t.toInt(&ok);
    return ok ? json(v) : wordsOf(t);
  }
  if (kind == Kind::Bars) {
    static const QRegularExpression form(QStringLiteral("^(\\d+)\\s*[-－]\\s*(\\S+)$"));
    const auto m = form.match(t);
    return m.hasMatch() ? json{{"bar", m.captured(2).toStdString()}, {"count", m.captured(1).toInt()}} : json{{"bar", t.toStdString()}};
  }
  static const QRegularExpression form(QStringLiteral("^(\\S+?)\\s*[@＠]\\s*(\\d+(?:\\.\\d+)?)\\s*(フック)?$"));
  const auto m = form.match(t);
  return m.hasMatch() ? json{{"bar", m.captured(1).toStdString()}, {"pitch", m.captured(2).toDouble()}, {"hook", !m.captured(3).isEmpty()}} : json{{"bar", t.toStdString()}};
}
QString write(const json& entry, const Field& f) {
  if (f.kind == Kind::Number || f.kind == Kind::Whole || f.kind == Kind::Bar) return shown(entry, f.key);
  const json bar = group(entry, f.key);
  if (bar.empty()) return {};
  if (f.kind == Kind::Bars) return QString::number(bar.value("count", 1)) + QStringLiteral("-") + shown(bar, "bar");
  return shown(bar, "bar") + QStringLiteral("@") + shown(bar, "pitch") + (bar.value("hook", false) ? QStringLiteral(" フック") : QString());
}
}  // namespace

void MainWindow::showFoundationBeamDialog() {
  const doc::Document& document = modeler_.document();
  const doc::FoundationBeamAnswers answers = doc::foundationBeamAnswers(document);  // the other calculations: once, only the inputs change here
  const json in = json::parse(doc::foundationBeamInputs(document));
  const json first = json::parse(doc::foundationBeamReport(document, nullptr, &answers));

  QDialog dialog(this);
  dialog.setObjectName(QStringLiteral("foundationBeamDialog"));
  dialog.setWindowTitle(tr("基礎梁と底盤の曲げ・せん断（参考値）"));
  auto* layout = new QVBoxLayout(&dialog);
  auto* splitter = new QSplitter(Qt::Vertical, &dialog);
  splitter->setChildrenCollapsible(false);
  layout->addWidget(splitter, 1);
  auto* tabs = new QTabWidget;
  tabs->setObjectName(QStringLiteral("foundationBeamTabs"));
  splitter->addWidget(tabs);
  std::function<void()> changed = [] {};
  const auto note = [](const QString& text) {
    auto* label = new QLabel(text);
    label->setWordWrap(true);
    return label;
  };

  // 前提の値: a line each, one or more values with their source.
  struct Line {
    std::string group, entry;  // entry: "all" of pressure, else empty
    std::vector<std::pair<Field, QLineEdit*>> values;
    QLineEdit* source = nullptr;
  };
  std::vector<Line> lines;
  {
    auto* inner = new QWidget;
    auto* form = new QFormLayout(inner);
    form->addRow(note(tr("断面と配筋・かぶりは、基礎の入力（配筋）から読みます。ここでは、モデルに無い値だけを足します。")));
    struct Value {
      Field field;
      QString hint;
    };
    const auto line = [&](const QString& label, const char* name, const char* entry, const std::vector<Value>& values) {
      const json now = *entry ? group(group(in, name), entry) : group(in, name);
      auto* both = new QHBoxLayout;
      Line made{name, entry, {}, nullptr};
      for (const Value& v : values) {
        auto* edit = new QLineEdit(shown(now, v.field.key));
        edit->setObjectName(QStringLiteral("fb_") + QLatin1String(name) + (values.size() > 1 ? QStringLiteral("_") + QLatin1String(v.field.key) : QString()));
        edit->setPlaceholderText(v.hint);
        edit->setToolTip(v.hint);
        both->addWidget(edit, 1);
        made.values.push_back({v.field, edit});
      }
      made.source = new QLineEdit(shown(now, "source"));
      made.source->setObjectName(QStringLiteral("fb_") + QLatin1String(name) + QStringLiteral("_source"));
      made.source->setPlaceholderText(tr("出典（値を入れた時は必須）"));
      both->addWidget(made.source, values.size() > 1 ? 2 : 1);
      form->addRow(label, both);
      for (const auto& v : made.values) connect(v.second, &QLineEdit::textChanged, &dialog, [&changed] { changed(); });
      connect(made.source, &QLineEdit::textChanged, &dialog, [&changed] { changed(); });
      lines.push_back(std::move(made));
    };
    line(tr("鉄筋の種類"), "steel", "", {{{"grade", Kind::Bar}, tr("空なら基礎の配筋の値。告示の表の名前（SD295・SD345…）")}});
    line(tr("コンクリートの設計基準強度 F（N/mm²）"), "concrete", "", {{{"fc_n_mm2", Kind::Number}, tr("空なら基礎の配筋の値")}});
    line(tr("接地圧・全部の区画（kN/m²）"), "pressure", "all", {{{"kn_m2", Kind::Number}, tr("底盤の自重を除く長期の値。空なら接地圧の計算の値")}});
    line(tr("短期の端の接地圧（kN/m²）"), "short_pressure", "", {{{"kn_m2", Kind::Number}, tr("接地圧の章の値がある時はそれを使う。無い時に、転倒で増えた端の値（底盤の自重を除く）を入れる")}});
    line(tr("壁倍率 1 あたりの耐力（kN/m）"), "unit_shear", "", {{{"kn_m", Kind::Number}, tr("空なら 1.96")}});
    line(tr("壁の反曲点の高さの比 y"), "inflection", "", {{{"y", Kind::Number}, tr("空なら 0.5（壁の脚の力 N ＝ y×Qa÷L×H）")}});
    line(tr("コンクリートの短期せん断の比（長期に対して）"), "short_shear", "", {{{"ratio", Kind::Number}, tr("空なら 2（令第91条）。小さい比を使う基準書に合わせる時だけ")}});
    line(tr("短期のせん断力の割増し"), "shear_factor", "", {{{"value", Kind::Number}, tr("空なら 1（割増し無し）")}});
    line(tr("ヤング係数比 n"), "young", "", {{{"n", Kind::Number}, tr("入れるとコンクリートの圧縮側も計算")}});
    line(tr("筋の中心までの距離（mm）"), "faces", "",
         {{{"beam_top_mm", Kind::Number}, tr("梁の上端")}, {{"beam_bottom_mm", Kind::Number}, tr("梁の下端")}, {{"slab_top_mm", Kind::Number}, tr("底盤の上端")}, {{"slab_bottom_mm", Kind::Number}, tr("底盤の下端")}});
    auto* scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidget(inner);
    tabs->addTab(scroll, tr("前提の値"));
  }

  // The rows by name: each a place of the model, its cells the entry's fields, the last its source.
  struct Table {
    std::string group;
    std::vector<Field> fields;
    QTableWidget* view = nullptr;
  };
  std::vector<Table> tables;
  const auto page = [&](const QString& title, const QString& words, const char* objectName, const std::string& name, const QStringList& heads, const std::vector<Field>& fields,
                        const std::vector<std::pair<std::string, QString>>& places) {
    auto* inner = new QWidget;
    auto* box = new QVBoxLayout(inner);
    box->addWidget(note(words));
    auto* view = new QTableWidget(0, static_cast<int>(fields.size()) + 2);
    view->setObjectName(QLatin1String(objectName));
    view->setHorizontalHeaderLabels(QStringList{tr("場所")} + heads + QStringList{tr("出典")});
    view->verticalHeader()->hide();
    box->addWidget(view, 1);
    std::set<std::string> there;
    const json given = group(in, name);
    const auto add = [&](const std::string& key, const QString& label) {
      if (!there.insert(key).second) return;
      const json now = group(given, key);
      const int row = view->rowCount();
      view->insertRow(row);
      auto* head = new QTableWidgetItem(label);
      head->setData(Qt::UserRole, q(key));
      head->setFlags(head->flags() & ~Qt::ItemIsEditable);
      view->setItem(row, 0, head);
      int column = 1;
      for (const Field& f : fields) view->setItem(row, column++, new QTableWidgetItem(write(now, f)));
      view->setItem(row, column, new QTableWidgetItem(shown(now, "source")));
    };
    for (const auto& [key, label] : places) add(key, label);
    for (const auto& [key, v] : given.items())
      if (!(name == "pressure" && key == "all")) (void)v, add(key, tr("%1（今のモデルに無い）").arg(q(key)));
    view->resizeColumnsToContents();
    for (std::size_t c = 0; c < fields.size(); ++c)
      if (fields[c].kind == Kind::Bars || fields[c].kind == Kind::Pitched) view->setColumnWidth(static_cast<int>(c) + 1, fields[c].kind == Kind::Bars ? 90 : 130);
    view->horizontalHeader()->setStretchLastSection(true);
    if (view->rowCount() == 0) box->addWidget(note(tr("当たる所がモデルにありません。")));
    tabs->addTab(inner, title);
    connect(view, &QTableWidget::itemChanged, &dialog, [&changed] { changed(); });
    tables.push_back({name, fields, view});
  };
  using Places = std::vector<std::pair<std::string, QString>>;
  Places regions, beams, walls, storeys, openings;
  for (const auto& s : first.at("slabs")) regions.push_back({s.at("key").get<std::string>(), QString::number(s.at("number").get<int>()) + QStringLiteral("　") + shown(s, "name")});
  for (const auto& b : first.at("beams")) {
    beams.push_back({b.at("key").get<std::string>(), QString::number(b.at("number").get<int>()) + QStringLiteral("　") + shown(b, "name")});
    for (const auto& o : b.at("openings")) openings.push_back({o.at("key").get<std::string>(), tr("基礎梁 %1 の%2（%3）").arg(b.at("number").get<int>()).arg(shown(o, "name"), shown(o, "key"))});
  }
  for (const auto& w : first.at("walls")) walls.push_back({w.at("id").get<std::string>(), shown(w, "name")});
  for (const auto& s : first.at("storeys")) storeys.push_back({s.at("id").get<std::string>(), shown(s, "name")});
  const bool strip = !first.at("footings").empty();
  page(tr("接地圧"), strip ? tr("布基礎は、基礎梁ごとの接地圧（底盤の自重と上の土を除く）を入れられます。") : tr("区画ごとの長期の接地圧（底盤の自重を除く）。空なら、接地圧の計算の値か「全部の区画」の値を使います。"),
       "foundationBeamPressure", "pressure", {tr("接地圧（kN/m²）")}, {{"kn_m2", Kind::Number}}, strip ? beams : regions);
  page(tr("底盤の筋"), tr("区画ごとに筋を変える時だけ入れます。空なら、基礎の配筋の値です。"), "foundationBeamSlabs", "slabs", {tr("筋（D13）"), tr("間隔（mm）"), tr("段（1・2）")},
       {{"bar", Kind::Bar}, {"pitch", Kind::Number}, {"layers", Kind::Whole}}, regions);
  page(tr("基礎梁"), tr("断面と筋を変えて試す時、荷重を自分で決める時だけ入れます。空ならモデルの値です。主筋は「2-D13」、縦の筋は「D10@200 フック」（フックで主筋に留めた時だけ、せん断に効くと数える）と書きます。"),
       "foundationBeamBeams", "beams", {tr("幅（mm）"), tr("せい（mm）"), tr("上端主筋"), tr("下端主筋"), tr("縦の筋"), tr("荷重 w（kN/m）"), tr("中央の曲げ用"), tr("端の曲げ用")},
       {{"width_mm", Kind::Number}, {"depth_mm", Kind::Number}, {"top", Kind::Bars}, {"bottom", Kind::Bars}, {"vertical", Kind::Pitched}, {"w_kn_m", Kind::Number}, {"wa_kn_m", Kind::Number}, {"wb_kn_m", Kind::Number}}, beams);
  page(tr("開口の補強"), tr("人通口・玄関の所に残る断面を、補強した大きさと筋に替えて試せます。空なら、モデルの断面と、人通口の補強の入力です。"), "foundationBeamOpenings", "openings",
       {tr("幅（mm）"), tr("せい（mm）"), tr("上の筋"), tr("上端から中心（mm）"), tr("下の筋"), tr("下端から中心（mm）")},
       {{"width_mm", Kind::Number}, {"depth_mm", Kind::Number}, {"top", Kind::Bars}, {"top_face_mm", Kind::Number}, {"bottom", Kind::Bars}, {"bottom_face_mm", Kind::Number}}, openings);
  page(tr("壁の耐力"), tr("押す向きごとの許容耐力。＋は X なら右へ、Y なら上へ押す時です。空なら、鉛直構面の検討の答えか、倍率 × 長さの値です。"), "foundationBeamWalls", "walls", {tr("＋へ押す（kN）"), tr("−へ押す（kN）")},
       {{"plus_kn", Kind::Number}, {"minus_kn", Kind::Number}}, walls);
  page(tr("階の検定比"), tr("上の階の壁の力を、上の階÷1 階の比で減らす時に使います（1 まで）。空なら、鉛直構面の検討の答えを使い、無ければ減らしません。"), "foundationBeamStoreys", "storey_ratio", {tr("X"), tr("Y")},
       {{"X", Kind::Number}, {"Y", Kind::Number}}, storeys);

  // 底盤の係数: the four rows of a table, one source.
  static constexpr const char* kRows[] = {"fixed4", "pin1", "pin2", "pin4"};
  static constexpr const char* kColumns[] = {"x_end", "x_mid", "y_end", "y_mid"};
  auto* factors = new QTableWidget(4, 4);
  auto* factorsSource = new QLineEdit(shown(group(in, "slab_table"), "source"));
  {
    auto* inner = new QWidget;
    auto* box = new QVBoxLayout(inner);
    box->addWidget(note(tr("空なら、弾性の板として計算します。基準書の係数の表を使う時は、M ＝ σ×Lx²÷（数）の「数」を 16 個と出典を入れます（曲げの無い所は 0）。")));
    factors->setObjectName(QStringLiteral("foundationBeamFactors"));
    factors->setHorizontalHeaderLabels({tr("短辺方向の端"), tr("短辺方向の中央"), tr("長辺方向の端"), tr("長辺方向の中央")});
    factors->setVerticalHeaderLabels({tr("4 辺固定"), tr("1 辺ピン"), tr("隣り合う 2 辺ピン"), tr("4 辺ピン")});
    for (int r = 0; r < 4; ++r)
      for (int c = 0; c < 4; ++c) factors->setItem(r, c, new QTableWidgetItem(shown(group(group(in, "slab_table"), kRows[r]), kColumns[c])));
    factors->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    box->addWidget(factors, 1);
    factorsSource->setObjectName(QStringLiteral("foundationBeamFactorsSource"));
    factorsSource->setPlaceholderText(tr("出典（値を入れた時は必須）"));
    box->addWidget(factorsSource);
    tabs->addTab(inner, tr("底盤の係数"));
    connect(factors, &QTableWidget::itemChanged, &dialog, [&changed] { changed(); });
    connect(factorsSource, &QLineEdit::textChanged, &dialog, [&changed] { changed(); });
  }

  auto* lower = new QTabWidget;
  lower->setObjectName(QStringLiteral("foundationBeamOutput"));
  const auto output = [&](const QString& title, const char* objectName, const QStringList& heads, const std::vector<int>& widths) {
    auto* t = new QTableWidget(0, static_cast<int>(heads.size()));
    t->setObjectName(QLatin1String(objectName));
    t->setHorizontalHeaderLabels(heads);
    t->verticalHeader()->hide();
    t->setEditTriggers(QAbstractItemView::NoEditTriggers);
    t->setSelectionBehavior(QAbstractItemView::SelectRows);
    t->setWordWrap(true);
    for (std::size_t i = 0; i < widths.size(); ++i) t->setColumnWidth(static_cast<int>(i), widths[i]);
    t->horizontalHeader()->setStretchLastSection(true);
    lower->addTab(t, title);
    return t;
  };
  auto* results = output(tr("結果"), "foundationBeamResults", {tr("区分"), tr("項目"), tr("状態"), tr("内容"), tr("根拠")}, {110, 210, 110, 560});
  auto* steps = output(tr("途中の値と式"), "foundationBeamSteps", {tr("場所"), tr("項目"), tr("状態"), tr("力"), tr("耐力"), tr("比"), tr("計算")}, {210, 170, 100, 80, 80, 60});
  connect(lower, &QTabWidget::currentChanged, &dialog, [steps, results] {  // a table not shown yet has no widths to measure its rows by
    for (auto* t : {results, steps}) t->resizeRowsToContents();
  });
  splitter->addWidget(lower);
  splitter->setStretchFactor(0, 1);
  splitter->setStretchFactor(1, 2);
  auto* reading = note(first.contains("reading") ? q(first.at("reading").get<std::string>()) + QStringLiteral("。\n\n") + q(first.at("not_included").get<std::string>()) + QStringLiteral("。") : QString());
  {
    QString text = reading->text();
    for (const auto& b : first.at("basis")) text += QStringLiteral("\n・") + q(b.get<std::string>());
    reading->setText(text);
  }
  reading->setTextInteractionFlags(Qt::TextSelectableByMouse);
  lower->addTab(reading, tr("数え方・入れていない物・根拠"));
  reading->setAlignment(Qt::AlignTop);
  reading->setMargin(8);
  layout->addWidget(note(tr("どの値も参考値で、適合を確かめたものではありません。足りない値がある所は「未評価」です。")));
  auto* message = new QLabel;
  message->setObjectName(QStringLiteral("foundationBeamMessage"));
  message->setWordWrap(true);
  layout->addWidget(message);
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
  layout->addWidget(buttons);
  connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);

  // The whole input as the screen shows it, checked (made from nothing: a field emptied is taken away).
  const auto collect = [&] {
    json out = json::object();
    const auto put = [](json& to, const char* key, const json& v) {
      if (!v.is_null()) to[key] = v;
    };
    for (const Line& l : lines) {
      json one = json::object();
      for (const auto& [f, edit] : l.values) put(one, f.key, read(edit->text(), f.kind));
      put(one, "source", wordsOf(l.source->text()));
      if (one.empty()) continue;
      if (l.entry.empty()) out[l.group] = one;
      else out[l.group][l.entry] = one;
    }
    for (const Table& t : tables)
      for (int r = 0; r < t.view->rowCount(); ++r) {
        json one = json::object();
        int column = 1;
        for (const Field& f : t.fields) put(one, f.key, read(cell(t.view, r, column++), f.kind));
        put(one, "source", wordsOf(cell(t.view, r, column)));
        if (!one.empty()) out[t.group][t.view->item(r, 0)->data(Qt::UserRole).toString().toStdString()] = one;
      }
    json table = json::object();
    for (int r = 0; r < 4; ++r)
      for (int c = 0; c < 4; ++c)
        if (const json v = numberOf(cell(factors, r, c)); !v.is_null()) table[kRows[r]][kColumns[c]] = v;
    put(table, "source", wordsOf(factorsSource->text()));
    if (!table.empty()) out["slab_table"] = table;
    return doc::foundationBeamText("{}", out.dump());
  };
  const auto refresh = [&] {
    const auto text = collect();
    message->setText(text ? QString() : userMessage(q(text.error())));
    lower->setEnabled(static_cast<bool>(text));  // the last table that could be made stays, greyed, while a field cannot be read
    if (!text) return;
    const std::string inputs = *text;
    const json report = json::parse(doc::foundationBeamReport(document, &inputs, &answers));
    const auto show = [](QTableWidget* t, const std::vector<QStringList>& rows) {
      t->setRowCount(static_cast<int>(rows.size()));
      for (int r = 0; r < t->rowCount(); ++r)
        for (int c = 0; c < t->columnCount(); ++c) {
          auto* item = new QTableWidgetItem(rows[static_cast<std::size_t>(r)][c]);
          item->setToolTip(item->text());
          if (c == 2 && item->text() == tr("参考値を超える")) item->setForeground(Qt::red);
          t->setItem(r, c, item);
        }
      t->resizeRowsToContents();
    };
    std::vector<QStringList> rows, detail;
    for (const auto& r : report.at("rows")) rows.push_back({shown(r, "part"), shown(r, "item"), shown(r, "state"), shown(r, "value"), shown(r, "basis")});
    for (const auto& n : report.at("notes")) rows.push_back({tr("注意"), {}, {}, q(n.get<std::string>()), {}});
    const auto number = [](const json& v, int digits) { return v.is_number() ? QString::number(v.get<double>(), 'f', digits) : QString(); };
    const auto checks = [&](const QString& place, const json& list) {
      for (const auto& c : list) {
        const std::string s = c.at("status");
        detail.push_back({place, shown(c, "name") + QStringLiteral("（") + shown(c, "unit") + QStringLiteral("）"), s == "within" ? tr("参考値内") : s == "over" ? tr("参考値を超える") : tr("未評価"), number(c.at("value"), 2),
                          number(c.at("limit"), 2), number(c.at("ratio"), 2), shown(c, "text")});
      }
    };
    for (const auto& b : report.at("beams")) {
      const QString place = tr("基礎梁 ") + QString::number(b.at("number").get<int>()) + QStringLiteral("　") + shown(b, "name");
      for (const auto& l : b.at("lines")) detail.push_back({place, tr("荷重と力"), {}, {}, {}, {}, q(l.get<std::string>())});
      checks(place, b.at("checks"));
      for (const auto& o : b.at("openings")) checks(place + QStringLiteral("　") + shown(o, "name"), o.at("checks"));
    }
    for (const auto& s : report.at("slabs")) checks(tr("底盤 ") + QString::number(s.at("number").get<int>()) + QStringLiteral("　") + shown(s, "name"), s.at("checks"));
    for (const auto& s : report.at("footings")) checks(tr("布基礎の底盤 ") + QString::number(s.at("beam").get<int>()) + QStringLiteral("　") + shown(s, "name"), s.at("checks"));
    for (const auto& w : report.at("walls"))
      detail.push_back({shown(w, "name"), tr("壁の脚の力 N（kN）"), {}, w.at("n_plus_kn").is_number() ? number(w.at("n_plus_kn"), 2) + QStringLiteral(" / ") + number(w.at("n_minus_kn"), 2) : QString(), {}, {},
                        w.at("n_plus_kn").is_number() ? tr("Qa ＝ %1 ／ %2 kN（＋／−へ押す時。%3）、H ＝ %4 m").arg(number(w.at("qa_plus_kn"), 2), number(w.at("qa_minus_kn"), 2), shown(w, "text"), number(w.at("height_m"), 3)) : tr("足りない物があります")});
    show(results, rows);
    show(steps, detail);
  };
  QTimer later;  // one table for a run of keys
  later.setSingleShot(true);
  later.setInterval(150);
  connect(&later, &QTimer::timeout, &dialog, refresh);
  const QRect room = screen() ? screen()->availableGeometry() : QRect(0, 0, 1280, 800);
  dialog.resize(std::min(1280, room.width() * 9 / 10), std::min(880, room.height() * 9 / 10));
  refresh();
  changed = [&later] { later.start(); };

  connect(buttons, &QDialogButtonBox::accepted, &dialog, [&] {
    const auto text = collect();
    if (!text) {
      message->setText(userMessage(q(text.error())));
      return;
    }
    json change = json::parse(*text);  // what is no longer there is said as null: the input is changed by its parts
    const std::set<std::string> named{"pressure", "walls", "storey_ratio", "beams", "slabs", "openings"};
    for (const auto& [key, value] : in.items())
      if (!change.contains(key)) change[key] = nullptr;
      else if (named.count(key))
        for (const auto& [name, one] : value.items())
          if ((void)one, !change[key].contains(name)) change[key][name] = nullptr;
    if (const auto status = doc::setFoundationBeams(modeler_, change.dump()); !status) {
      message->setText(userMessage(q(status.message())));
      return;
    }
    dialog.accept();
  });
  if (dialog.exec() == QDialog::Accepted) setStatus(tr("基礎梁と底盤の入力を反映しました"));
}

}  // namespace sbr::app
