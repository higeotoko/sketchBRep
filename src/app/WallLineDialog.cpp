// Lane wallasd1 (docs/lanes/structurecalc.md): see WallLineDialog.h.
#include "WallLineDialog.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QTabWidget>
#include <QTableWidget>
#include <QTextBrowser>
#include <QVBoxLayout>
#include <cmath>
#include <set>
#include <stdexcept>

#include "MainWindow.h"
#include "Messages.h"
#include "TableColumns.h"
#include "sbr/ConstructionWall.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/StructuralChain.h"
#include "sbr/doc/WallLineCheck.h"

namespace sbr::app {
namespace {
using json = nlohmann::json;
QString q(const std::string& s) { return QString::fromStdString(s); }
bool has(const json& j, const char* key) { return j.is_object() && j.contains(key) && !j.at(key).is_null(); }
QString plain(const json& j, const char* key) {  // a number as it was typed, a text as it is
  if (!has(j, key)) return {};
  const json& v = j.at(key);
  if (v.is_number()) return QString::number(v.get<double>(), 'g', 12);
  return v.is_string() ? q(v.get<std::string>()) : QString();
}
QString shown(const json& v, int decimals) {
  return v.is_number() ? QString::number(v.get<double>(), 'f', decimals) : QStringLiteral("—");
}
// The two pushes: one value when they are alike.
QString both(const json& v, int decimals) {
  if (!v.is_array()) return QStringLiteral("—");
  const QString a = shown(v[0], decimals), b = shown(v[1], decimals);
  return a == b ? a : QObject::tr("＋ %1／− %2").arg(a, b);
}
QTableWidget* table(const char* name, const QStringList& head, bool edit) {
  auto* t = new QTableWidget(0, static_cast<int>(head.size()));
  t->setObjectName(QLatin1String(name));
  t->setHorizontalHeaderLabels(head);
  if (!edit) t->setEditTriggers(QAbstractItemView::NoEditTriggers);
  t->setSelectionBehavior(QAbstractItemView::SelectRows);
  return t;
}
void put(QTableWidget* t, int row, int column, const QString& text, bool fixed = false) {
  auto* item = new QTableWidgetItem(text);
  if (fixed) item->setFlags(item->flags() & ~Qt::ItemIsEditable);
  t->setItem(row, column, item);
}
QString cell(const QTableWidget* t, int row, int column) { return t->item(row, column) ? t->item(row, column)->text().trimmed() : QString(); }
double number(const QString& text, const QString& what) {
  bool ok = false;
  const double v = text.toDouble(&ok);
  if (!ok || !std::isfinite(v)) throw std::runtime_error(QObject::tr("%1：数を入れます（「%2」は読めません）").arg(what, text).toStdString());
  return v;
}
QString judged(const std::string& status) {
  return status == "within" ? QObject::tr("内（参考）") : status == "over" ? QObject::tr("超える") : QObject::tr("未評価");
}
QString eccentricity(const std::string& status) {
  return status == "within" ? QObject::tr("0.15 以下")
         : status == "within_with_torsion" ? QObject::tr("0.15 超・0.3 以下（ねじれを見込む計算が要る）")
         : status == "over" ? QObject::tr("0.3 を超える") : QObject::tr("未評価");
}
}  // namespace

WallLineDialog::WallLineDialog(MainWindow* window) : QDialog(window), window_(window) {
  setObjectName(QStringLiteral("wallLineDialog"));
  setWindowTitle(tr("鉛直構面の検討（壁の通りごと・参考値）"));
  resize(1180, 720);
  auto* layout = new QVBoxLayout(this);
  auto* head = new QLabel(tr("壁量計算に入れた耐力壁・準耐力壁等を通りごとにまとめ、許容せん断耐力（もてる力）と剛性（硬さ）、重心と剛心のずれ（偏心率）、"
                             "地震力・風圧力に対する検定比（かかる力 ÷ もてる力。1 以下なら内）を出します。参考値で、法への適合の判定ではありません。"));
  head->setWordWrap(true);
  layout->addWidget(head);
  tabs_ = new QTabWidget;
  tabs_->setObjectName(QStringLiteral("wallLineTabs"));
  layout->addWidget(tabs_, 1);

  auto* results = new QWidget;
  auto* rl = new QVBoxLayout(results);
  lines_ = table("wallLineResults", {tr("階"), tr("壁の方向"), tr("通り"), tr("壁"), tr("許容せん断耐力 kN"), tr("剛性 kN/m"), tr("ねじれ補正 α"), tr("地震の負担 kN"),
                                     tr("風の負担 kN"), tr("検定比（地震）"), tr("検定比（風）"), tr("判定")}, false);
  rl->addWidget(lines_, 3);
  storeys_ = table("wallLineStoreys", {tr("階"), tr("壁の方向"), tr("重心 m"), tr("剛心 m"), tr("偏心率"), tr("偏心率の範囲"), tr("耐力の合計 kN"), tr("階の検定比（地震）"),
                                       tr("階の検定比（風）"), tr("判定")}, false);
  rl->addWidget(storeys_, 2);
  rl->addWidget(new QLabel(tr("足りない入力（入るまで未評価）")));
  missing_ = new QTextBrowser;
  missing_->setObjectName(QStringLiteral("wallLineMissing"));
  rl->addWidget(missing_, 2);
  tabs_->addTab(results, tr("通りの結果"));

  walls_ = table("wallLineWalls", {tr("壁"), tr("階"), tr("方向"), tr("線の位置 mm"), tr("範囲 mm"), tr("倍率"), tr("Pa kN"), tr("剛性 kN/m"), tr("梁の上の低減 Ck"),
                                   tr("低減後の耐力 kN"), tr("片掛けの筋かいが上がる向き"), tr("未評価の理由")}, false);
  tabs_->addTab(walls_, tr("壁ごと"));

  auto* form = new QWidget;
  auto* fl = new QVBoxLayout(form);
  const auto edit = [](const char* name) {
    auto* e = new QLineEdit;
    e->setObjectName(QLatin1String(name));
    return e;
  };
  auto* told = new QLabel(tr("法令に無い値は、アプリでは決めません。使う本や資料の値を、出典といっしょに入れてください。空けた所は未評価になります。"));
  told->setWordWrap(true);
  fl->addWidget(told);
  fl->addWidget(new QLabel(tr("階ごとの重心・力（地震力＝その階の地震層せん断力。風＝その方向の壁が受ける力）")));
  forces_ = table("wallLineForces", {tr("階"), tr("横架材の上端の間 mm"), tr("重心の取り方"), tr("重心 X mm"), tr("重心 Y mm"), tr("重心の出典"), tr("地震力 kN"), tr("地震力の出典"),
                                     tr("風 X 方向 kN"), tr("風 Y 方向 kN"), tr("風の出典")}, true);
  forces_->setMinimumHeight(130);
  fl->addWidget(forces_);
  auto* box = new QGroupBox(tr("壁の剛性・筋かい・梁の値（法令に無く、人が入れる値）"));
  auto* g = new QFormLayout(box);
  g->addRow(tr("剛性の変形角 1/n：筋かい・面材の n"), driftBoard_ = edit("wallLineDriftBoard"));
  g->addRow(tr("剛性の変形角 1/n：木ずり・土塗壁・板・格子の n"), driftLath_ = edit("wallLineDriftLath"));
  g->addRow(tr("変形角の出典"), driftSource_ = edit("wallLineDriftSource"));
  g->addRow(tr("筋かいの標準の長さ mm（これより長いと低減）"), lengthStandard_ = edit("wallLineLengthStandard"));
  g->addRow(tr("長い筋かいの低減の指数：圧縮"), lengthC_ = edit("wallLineLengthCompression"));
  g->addRow(tr("長い筋かいの低減の指数：引張"), lengthT_ = edit("wallLineLengthTension"));
  g->addRow(tr("長い筋かいの出典"), lengthSource_ = edit("wallLineLengthSource"));
  g->addRow(tr("梁の断面の残り（欠き込みの後の曲げの硬さの割合。欠けが無ければ 1）"), section_ = edit("wallLineSection"));
  g->addRow(tr("梁の断面の残りの出典"), sectionSource_ = edit("wallLineSectionSource"));
  posts_ = new QCheckBox(tr("上の階の壁の端の下に、全部柱があると確かめた（梁の上の低減をしない）"));
  posts_->setObjectName(QStringLiteral("wallLinePosts"));
  g->addRow(posts_);
  g->addRow(tr("確かめた根拠"), postsBasis_ = edit("wallLinePostsBasis"));
  windTorsion_ = new QCheckBox(tr("風の力にも、ねじれ補正 α を掛ける"));
  windTorsion_->setObjectName(QStringLiteral("wallLineWindTorsion"));
  g->addRow(windTorsion_);
  fl->addWidget(box);
  fl->addWidget(new QLabel(tr("筋かいの圧縮側・引張側の倍率（押す向きで強さが変わるため）")));
  braces_ = table("wallLineBraces", {tr("仕様"), tr("圧縮側の倍率"), tr("引張側の倍率"), tr("出典")}, true);
  braces_->setMinimumHeight(110);
  fl->addWidget(braces_);
  fl->addWidget(new QLabel(tr("上の階の壁を受ける梁（架構の梁を読めない時だけ。梁の両端の柱から柱までを 1 行に）")));
  beams_ = table("wallLineBeams", {tr("載る壁の階の記号"), tr("方向 X／Y"), tr("線の位置 mm"), tr("始端 mm"), tr("終端 mm"), tr("幅 mm"), tr("せい mm"), tr("ヤング係数 N/mm²"), tr("出典")}, true);
  beams_->setMinimumHeight(110);
  fl->addWidget(beams_);
  auto* beamButtons = new QHBoxLayout;
  auto* add = new QPushButton(tr("梁を足す"));
  add->setObjectName(QStringLiteral("wallLineAddBeam"));
  auto* remove = new QPushButton(tr("選んだ梁を消す"));
  beamButtons->addWidget(add);
  beamButtons->addWidget(remove);
  beamButtons->addStretch(1);
  fl->addLayout(beamButtons);
  connect(add, &QPushButton::clicked, this, [this] { addBeam(json::object()); });
  connect(remove, &QPushButton::clicked, this, [this] {
    if (beams_->currentRow() >= 0) beams_->removeRow(beams_->currentRow());
  });
  auto* scroll = new QScrollArea;
  scroll->setWidgetResizable(true);
  scroll->setWidget(form);
  tabs_->addTab(scroll, tr("入力"));

  notes_ = new QTextBrowser;
  notes_->setObjectName(QStringLiteral("wallLineNotes"));
  notes_->setOpenExternalLinks(true);
  tabs_->addTab(notes_, tr("計算の仕方・根拠"));

  status_ = new QLabel;
  status_->setObjectName(QStringLiteral("wallLineStatus"));
  status_->setWordWrap(true);
  layout->addWidget(status_);
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Apply | QDialogButtonBox::Close);
  buttons->button(QDialogButtonBox::Apply)->setText(tr("保存して計算"));
  buttons->button(QDialogButtonBox::Apply)->setObjectName(QStringLiteral("wallLineApply"));
  buttons->button(QDialogButtonBox::Apply)->setToolTip(tr("入力をモデルに保存し、計算し直します（編集 › 元に戻す で戻せます）"));
  buttons->button(QDialogButtonBox::Close)->setText(tr("閉じる"));
  buttons->button(QDialogButtonBox::Close)->setToolTip(tr("保存していない入力は消えます"));
  layout->addWidget(buttons);
  connect(buttons->button(QDialogButtonBox::Apply), &QPushButton::clicked, this, [this] {
    if (const auto done = applyInputs(); !done) status_->setText(userMessage(q(done.message())));
  });
  connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
  reload();
  for (auto* t : {lines_, storeys_, walls_, forces_, braces_, beams_}) fitColumnsToContents(t);
}

void WallLineDialog::addBeam(const json& beam) {
  const int row = beams_->rowCount();
  beams_->insertRow(row);
  int column = 0;
  for (const char* key : {"floor", "direction", "line_mm", "from_mm", "to_mm", "width_mm", "depth_mm", "e_n_mm2", "source"}) put(beams_, row, column++, plain(beam, key));
  beams_->item(row, 0)->setData(Qt::UserRole, q(beam.dump()));  // the beams that hold its ends (start / end) are kept
}

void WallLineDialog::reload() {
  showResults();
  const json in = json::parse(report_).at("inputs");
  const auto group = [&](const char* key) { return has(in, key) ? in.at(key) : json::object(); };
  const json drift = group("drift"), length = group("brace_length"), section = group("beam_section"), posts = group("upper_on_posts");
  driftBoard_->setText(plain(drift, "board_brace"));
  driftLath_->setText(plain(drift, "lath_mud"));
  driftSource_->setText(plain(drift, "source"));
  lengthStandard_->setText(plain(length, "standard_mm"));
  lengthC_->setText(plain(length, "compression_exponent"));
  lengthT_->setText(plain(length, "tension_exponent"));
  lengthSource_->setText(plain(length, "source"));
  section_->setText(plain(section, "factor"));
  sectionSource_->setText(plain(section, "source"));
  posts_->setChecked(posts.value("checked", false));
  postsBasis_->setText(plain(posts, "basis"));
  windTorsion_->setChecked(in.value("wind_torsion", false));

  const json calc = json::parse(construction::normalizeWallInputs(window_->modeler().document().settings().wallCalculation));
  const json storeys = group("storeys");
  forces_->setRowCount(0);
  for (const auto& f : calc.at("floors")) {
    const std::string id = f.at("id");
    const json s = storeys.contains(id) ? storeys.at(id) : json::object();
    const json c = has(s, "center") ? s.at("center") : json::object();
    const int row = forces_->rowCount();
    forces_->insertRow(row);
    put(forces_, row, 0, q(f.value("name", id)), true);
    forces_->item(row, 0)->setData(Qt::UserRole, q(id));
    put(forces_, row, 1, plain(s, "height_mm"));
    auto* way = new QComboBox;
    way->setObjectName(QStringLiteral("wallLineCenter_") + q(id));
    way->addItem(tr("未入力"), QString());
    way->addItem(tr("座標を入れる"), QStringLiteral("xy"));
    way->addItem(tr("平面の中心と見る（重さが均等の近似）"), QStringLiteral("plan"));
    if (has(c, "columns")) way->addItem(tr("柱の軸力から（%1 本。AI の命令で入れた物）").arg(c.at("columns").size()), q(c.dump()));
    way->setCurrentIndex(has(c, "columns") ? 3 : c.value("plan", false) ? 2 : has(c, "x_mm") ? 1 : 0);
    forces_->setCellWidget(row, 2, way);
    put(forces_, row, 3, plain(c, "x_mm"));
    put(forces_, row, 4, plain(c, "y_mm"));
    put(forces_, row, 5, plain(c, "source"));
    int column = 6;
    for (const char* key : {"qe_kn", "qe_source", "qwx_kn", "qwy_kn", "qw_source"}) put(forces_, row, column++, plain(s, key));
  }
  // the 筋かい the walls use, and those already given
  const json values = group("braces");
  const json snapshot = calc.value("table_snapshot", json());
  const json entries = snapshot.is_object() ? snapshot.value("entries", json::object()) : json::object();
  std::set<std::string> specs;
  for (const auto& [spec, v] : values.items()) {
    (void)v;
    specs.insert(spec);
  }
  for (const auto& w : calc.at("walls"))
    for (const char* key : {"spec", "spec2"})
      if (has(w, key) && entries.contains(w.at(key).get<std::string>()) && entries.at(w.at(key).get<std::string>()).value("brace", false)) specs.insert(w.at(key));
  braces_->setRowCount(0);
  for (const auto& spec : specs) {
    const int row = braces_->rowCount();
    braces_->insertRow(row);
    put(braces_, row, 0, q(entries.contains(spec) ? entries.at(spec).value("name", spec) : spec), true);
    braces_->item(row, 0)->setData(Qt::UserRole, q(spec));
    const json v = values.contains(spec) ? values.at(spec) : json::object();
    put(braces_, row, 1, plain(v, "compression"));
    put(braces_, row, 2, plain(v, "tension"));
    put(braces_, row, 3, plain(v, "source"));
  }
  beams_->setRowCount(0);
  if (has(in, "beams"))
    for (const auto& b : in.at("beams")) addBeam(b);
}

Status WallLineDialog::inputs(std::string& out) const {
  try {
    json in = json::parse(window_->modeler().document().settings().wallLineInputs);
    const auto num = [](json& to, const char* key, const QString& text, const QString& what) {
      if (!text.isEmpty()) to[key] = number(text, what);
    };
    const auto say = [](json& to, const char* key, const QString& text) {
      if (!text.isEmpty()) to[key] = text.toStdString();
    };
    const auto keep = [&](const char* key, const json& value) {
      if (value.empty()) in.erase(key);
      else in[key] = value;
    };
    json drift = json::object(), length = json::object(), section = json::object();
    num(drift, "board_brace", driftBoard_->text().trimmed(), tr("筋かい・面材の変形角"));
    num(drift, "lath_mud", driftLath_->text().trimmed(), tr("木ずり・土塗壁の変形角"));
    say(drift, "source", driftSource_->text().trimmed());
    keep("drift", drift);
    num(length, "standard_mm", lengthStandard_->text().trimmed(), tr("筋かいの標準の長さ"));
    num(length, "compression_exponent", lengthC_->text().trimmed(), tr("圧縮の指数"));
    num(length, "tension_exponent", lengthT_->text().trimmed(), tr("引張の指数"));
    say(length, "source", lengthSource_->text().trimmed());
    keep("brace_length", length);
    num(section, "factor", section_->text().trimmed(), tr("梁の断面の残り"));
    say(section, "source", sectionSource_->text().trimmed());
    keep("beam_section", section);
    json posts = json::object();
    if (posts_->isChecked()) posts["checked"] = true, say(posts, "basis", postsBasis_->text().trimmed());
    keep("upper_on_posts", posts);
    if (windTorsion_->isChecked()) in["wind_torsion"] = true;
    else in.erase("wind_torsion");

    json storeys = has(in, "storeys") ? in.at("storeys") : json::object();
    for (int row = 0; row < forces_->rowCount(); ++row) {
      const QString name = cell(forces_, row, 0);
      json s = json::object();
      num(s, "height_mm", cell(forces_, row, 1), name + tr(" の高さ"));
      const QString way = qobject_cast<QComboBox*>(forces_->cellWidget(row, 2))->currentData().toString();
      if (way == QStringLiteral("plan")) s["center"] = {{"plan", true}};
      else if (way == QStringLiteral("xy")) {
        json c = json::object();
        num(c, "x_mm", cell(forces_, row, 3), name + tr(" の重心 X"));
        num(c, "y_mm", cell(forces_, row, 4), name + tr(" の重心 Y"));
        say(c, "source", cell(forces_, row, 5));
        s["center"] = c;
      } else if (!way.isEmpty()) {
        s["center"] = json::parse(way.toStdString());
        say(s["center"], "source", cell(forces_, row, 5));
      }
      num(s, "qe_kn", cell(forces_, row, 6), name + tr(" の地震力"));
      say(s, "qe_source", cell(forces_, row, 7));
      num(s, "qwx_kn", cell(forces_, row, 8), name + tr(" の風 X"));
      num(s, "qwy_kn", cell(forces_, row, 9), name + tr(" の風 Y"));
      say(s, "qw_source", cell(forces_, row, 10));
      const std::string id = forces_->item(row, 0)->data(Qt::UserRole).toString().toStdString();
      if (s.empty()) storeys.erase(id);
      else storeys[id] = s;
    }
    keep("storeys", storeys);
    json braces = json::object();
    for (int row = 0; row < braces_->rowCount(); ++row) {
      json v = json::object();
      num(v, "compression", cell(braces_, row, 1), cell(braces_, row, 0));
      num(v, "tension", cell(braces_, row, 2), cell(braces_, row, 0));
      say(v, "source", cell(braces_, row, 3));
      if (!v.empty()) braces[braces_->item(row, 0)->data(Qt::UserRole).toString().toStdString()] = v;
    }
    keep("braces", braces);
    json own = has(in, "walls") ? in.at("walls") : json::object();
    for (int row = 0; row < walls_->rowCount(); ++row) {
      const auto* lean = qobject_cast<QComboBox*>(walls_->cellWidget(row, 10));
      if (!lean) continue;
      const std::string id = cell(walls_, row, 0).toStdString();
      json w = own.contains(id) ? own.at(id) : json::object();
      w.erase("lean");
      say(w, "lean", lean->currentData().toString());
      if (w.empty()) own.erase(id);
      else own[id] = w;
    }
    keep("walls", own);
    json beams = json::array();
    for (int row = 0; row < beams_->rowCount(); ++row) {
      json b = json::parse(beams_->item(row, 0)->data(Qt::UserRole).toString().toStdString());
      int column = 0;
      for (const char* key : {"floor", "direction"}) b.erase(key), say(b, key, cell(beams_, row, column++));
      for (const char* key : {"line_mm", "from_mm", "to_mm", "width_mm", "depth_mm", "e_n_mm2"})
        b.erase(key), num(b, key, cell(beams_, row, column++), tr("梁の %1 行目").arg(row + 1));
      b.erase("source"), say(b, "source", cell(beams_, row, column));
      if (!b.empty()) beams.push_back(b);
    }
    keep("beams", beams);
    const auto checked = doc::wallLineInputsText(in.dump());
    if (!checked) return Status::failure(checked.error());
    out = *checked;
    return Status::success();
  } catch (const std::exception& e) {
    return Status::failure(e.what());
  }
}

Status WallLineDialog::applyInputs() {
  std::string text;
  if (const auto read = inputs(text); !read) return read;
  if (json::parse(text) != json::parse(window_->modeler().document().settings().wallLineInputs))
    if (const auto done = window_->modeler().setWallLineInputs(text); !done) return done;
  reload();
  status_->setText(tr("入力をモデルに保存して計算しました（元に戻せます）。") + status_->text());
  return Status::success();
}

void WallLineDialog::showResults() {
  report_ = doc::chainAnswer(window_->modeler().document(), "wall_lines");
  const json r = json::parse(report_);
  lines_->setRowCount(0);
  storeys_->setRowCount(0);
  for (const auto& s : r.at("storeys")) {
    const QString name = q(s.at("name"));
    const auto point = [&](const char* key) { return s.at(key).is_object() ? QStringLiteral("(%1, %2)").arg(shown(s.at(key).at("x_m"), 2), shown(s.at(key).at("y_m"), 2)) : QStringLiteral("—"); };
    for (const auto& d : s.at("directions")) {
      for (const auto& l : d.at("lines")) {
        const int row = lines_->rowCount();
        lines_->insertRow(row);
        QStringList ids;
        for (const auto& id : l.at("walls")) ids << q(id);
        const QStringList texts = {name, q(d.at("direction")), q(l.at("name")), ids.join(QStringLiteral("、")), shown(l.at("qa_kn"), 2), shown(l.at("d_kn_m"), 0), shown(l.at("alpha"), 3),
                                   shown(l.at("qe_kn"), 2), shown(l.at("qw_kn"), 2), shown(l.at("earthquake_ratio"), 2), shown(l.at("wind_ratio"), 2), judged(l.at("status"))};
        for (int c = 0; c < texts.size(); ++c) put(lines_, row, c, texts[c]);
      }
      const int row = storeys_->rowCount();
      storeys_->insertRow(row);
      const json total = d.at("total").is_object() ? d.at("total") : json{{"earthquake_ratio", nullptr}, {"wind_ratio", nullptr}};
      const QStringList texts = {name, q(d.at("direction")), point("center"), point("rigid"), shown(d.at("eccentricity"), 3), eccentricity(d.at("eccentricity_status")),
                                 shown(d.value("sum_qa_kn", json()), 2), shown(total.at("earthquake_ratio"), 2), shown(total.at("wind_ratio"), 2), judged(d.at("status"))};
      for (int c = 0; c < texts.size(); ++c) put(storeys_, row, c, texts[c]);
      QStringList why;
      for (const auto& t : d.at("reasons")) why << q(t);
      storeys_->item(row, 9)->setToolTip(why.join(QLatin1Char('\n')));
    }
  }
  walls_->setRowCount(0);
  const json own = has(r.at("inputs"), "walls") ? r.at("inputs").at("walls") : json::object();
  for (const auto& w : r.at("walls")) {
    const int row = walls_->rowCount();
    walls_->insertRow(row);
    QStringList why;
    for (const auto& t : w.at("reasons")) why << q(t);
    const QStringList texts = {q(w.at("id")), q(w.at("floor")), q(w.at("direction")), shown(w.at("line_mm"), 0), tr("%1〜%2").arg(shown(w.at("from_mm"), 0), shown(w.at("to_mm"), 0)),
                               both(w.at("ratio"), 2), both(w.at("pa_kn"), 2), both(w.at("k_kn_m"), 0), shown(w.at("ck"), 3), both(w.at("qa_kn"), 2), QString(), why.join(QStringLiteral("、"))};
    for (int c = 0; c < texts.size(); ++c) put(walls_, row, c, texts[c]);
    if (!w.at("directional").get<bool>()) continue;
    auto* lean = new QComboBox;
    lean->setObjectName(QStringLiteral("wallLineLean_") + q(w.at("id")));
    lean->addItem(tr("架構の筋かいから読む"), QString());
    lean->addItem(tr("＋の向きへ上がる"), QStringLiteral("plus"));
    lean->addItem(tr("−の向きへ上がる"), QStringLiteral("minus"));
    const std::string id = w.at("id");
    lean->setCurrentIndex(std::max(0, lean->findData(own.contains(id) ? plain(own.at(id), "lean") : QString())));
    walls_->setCellWidget(row, 10, lean);
  }
  QStringList missing;
  for (const auto& t : r.at("missing")) missing << QStringLiteral("・") + q(t);
  missing_->setPlainText(missing.isEmpty() ? tr("ありません") : missing.join(QLatin1Char('\n')));
  QStringList notes;
  const auto list = [&](const QString& title, const json& items) {
    notes << title;
    for (const auto& t : items) notes << QStringLiteral("・") + q(t);
    notes << QString();
  };
  list(tr("計算の仕方"), r.at("assumptions"));
  list(tr("根拠"), r.at("basis"));
  notes << q(r.at("notice"));
  notes_->setPlainText(notes.join(QLatin1Char('\n')));
  const std::string status = r.at("status");
  status_->setText((status == "within" ? tr("全部の通りが検定比 1 以下・偏心率 0.3 以下です（参考値）。")
                    : status == "over" ? tr("検定比が 1 を超える通り、または偏心率が 0.3 を超える階があります（参考値）。")
                                       : tr("未評価です。足りない入力が %1 件あります。").arg(missing.size())) +
                   tr("柱頭・柱脚の接合、床・屋根の硬さ、基礎は見ていません。"));
}
}  // namespace sbr::app
