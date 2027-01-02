// Lane floor1: see FloorDiaphragmDialog.h.
#include "FloorDiaphragmDialog.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QScrollArea>
#include <QTabWidget>
#include <QTableWidget>
#include <QTextBrowser>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>
#include <functional>

#include "MainWindow.h"
#include "NumberFields.h"
#include "TableColumns.h"
#include "sbr/doc/FloorDiaphragm.h"
#include "sbr/doc/StructuralChain.h"
#include "sbr/doc/Modeler.h"

namespace sbr::app {
using json = nlohmann::json;
namespace {
QString q(const std::string& s) { return QString::fromStdString(s); }
QString words(const json& o, const char* key) { return o.is_object() && o.contains(key) && o.at(key).is_string() ? q(o.at(key).get<std::string>()) : QString(); }
QString figure(const json& o, const char* key, int digits) {
  if (!o.is_object() || !o.contains(key) || !o.at(key).is_number()) return QStringLiteral("―");
  const double v = o.at(key).get<double>();
  return QString::number(std::abs(v) < 0.5 * std::pow(10.0, -digits) ? 0.0 : v, 'f', digits);  // not 「-0.00」
}
QString plain(const json& o, const char* key) {
  return o.is_object() && o.contains(key) && o.at(key).is_number() ? QString::number(o.at(key).get<double>(), 'g', 12) : QString();
}
QString statusWords(const json& o) {
  const std::string s = o.is_object() ? o.value("status", std::string()) : std::string();
  return s == "within" ? QObject::tr("以内（参考）") : s == "over" ? QObject::tr("超える") : QObject::tr("未評価");
}
QTableWidgetItem* cell(const QString& text, bool right = false, bool editable = false) {
  auto* item = new QTableWidgetItem(text);
  item->setToolTip(text);
  if (right) item->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
  if (!editable) item->setFlags(item->flags() & ~Qt::ItemIsEditable);
  return item;
}
void addRow(QTableWidget* t, const QStringList& texts, const std::string& status) {
  const int row = t->rowCount();
  t->insertRow(row);
  for (int c = 0; c < texts.size(); ++c) {
    auto* item = cell(texts[c]);
    if (status == "over") item->setForeground(QColor(0xb0, 0x20, 0x20));
    t->setItem(row, c, item);
  }
}
QString textAt(const QTableWidget* t, int row, int column) { return t->item(row, column) ? t->item(row, column)->text().trimmed() : QString(); }
struct Unreadable {
  QString message;
};
double numberFrom(const QString& text, const QString& what) {
  const auto v = numberFromText(text);
  if (!v) throw Unreadable{QObject::tr("%1「%2」は数で入れます").arg(what, text)};
  return *v;
}
}  // namespace

// ---- the diagram ----
DiaphragmDiagram::DiaphragmDiagram(QWidget* parent) : QWidget(parent) { setMinimumHeight(260); }

void DiaphragmDiagram::show(const json& direction, const QString& loadCase) {
  direction_ = direction;
  case_ = loadCase.toStdString();
  drawn_ = direction_.is_object() && direction_.contains("bays") && !direction_.at("bays").empty() &&
           std::all_of(direction_.at("bays").begin(), direction_.at("bays").end(), [&](const json& b) { return b.at("cases").at(case_).is_object(); });
  update();
}

void DiaphragmDiagram::paintEvent(QPaintEvent*) {
  QPainter p(this);
  p.setRenderHint(QPainter::Antialiasing);
  p.fillRect(rect(), Qt::white);
  const QColor ink(0x33, 0x33, 0x33), fill(0x9c, 0xc4, 0xe4), limit(0xb0, 0x20, 0x20), grid(0xd0, 0xd0, 0xd0);
  p.setPen(ink);
  if (!drawn_) {
    p.drawText(rect(), Qt::AlignCenter | Qt::TextWordWrap, tr("耐力壁線の負担せん断力がそろうと、ここにせん断力の図（Q 図）と曲げの図（M 図）が出ます"));
    return;
  }
  const json& bays = direction_.at("bays");
  const double from = bays.front().at("from_mm"), to = bays.back().at("to_mm");
  const int text = fontMetrics().height();
  const double left = 70, right = width() - 24.0, top = 6.0 + text;
  const double qHeight = (height() - top - 3.0 * text - 12) * 0.62, mHeight = (height() - top - 3.0 * text - 12) * 0.38;
  const double q0 = top + qHeight / 2, m0 = top + qHeight + text + 6 + mHeight / 2;
  const auto X = [&](double mm) { return left + (mm - from) / std::max(1.0, to - from) * (right - left); };
  double most = 1e-6, bend = 1e-6;
  for (const auto& b : bays) {
    const json& c = b.at("cases").at(case_);
    most = std::max({most, std::abs(c.at("q0_kn").get<double>()), std::abs(c.at("q1_kn").get<double>())});
    bend = std::max({bend, std::abs(c.at("m0_knm").get<double>()), std::abs(c.at("m1_knm").get<double>())});
  }
  // Qa far over Q is drawn at the edge (told by its number), so the shear can still be read.
  double scale = most;
  for (const auto& b : bays)
    if (b.at("qa_kn").is_number()) scale = std::max(scale, std::min(b.at("qa_kn").get<double>(), most * 2.2));
  const auto Q = [&](double kn) { return q0 - std::clamp(kn / scale, -1.0, 1.0) * qHeight / 2; };
  const auto M = [&](double knm) { return m0 + knm / bend * mHeight / 2 * 0.9; };  // on the side it stretches, as M is drawn
  for (const auto& b : bays) {
    const json& c = b.at("cases").at(case_);
    const double x0 = X(b.at("from_mm")), x1 = X(b.at("to_mm"));
    p.setPen(QPen(grid, 1));
    for (double x : {x0, x1}) p.drawLine(QPointF(x, top), QPointF(x, m0 + mHeight / 2));
    const double a = c.at("q0_kn"), z = c.at("q1_kn");
    p.setPen(QPen(ink, 1.2));
    p.setBrush(fill);
    p.drawPolygon(QPolygonF({{x0, q0}, {x0, Q(a)}, {x1, Q(z)}, {x1, q0}}));
    // M: a parabola through its two ends with the slope Q.
    QPolygonF curve{{x0, m0}};
    const double d = b.at("width_m"), ma = c.at("m0_knm"), mz = c.at("m1_knm");
    const double tilt = d > 0 ? (mz - ma) / d - (a + z) / 2 : 0;
    for (int k = 0; k <= 12; ++k) {
      const double x = d * k / 12;
      curve << QPointF(x0 + (x1 - x0) * k / 12, M(ma + (a + tilt) * x + (z - a) / std::max(1e-9, d) * x * x / 2));
    }
    curve << QPointF(x1, m0);
    p.setBrush(QColor(0xdc, 0xe8, 0xd0));
    p.drawPolygon(curve);
    p.setPen(QPen(limit, 1.4, Qt::DashLine));
    if (b.at("qa_kn").is_number()) {
      const double qa = b.at("qa_kn");
      p.drawLine(QPointF(x0, Q(qa)), QPointF(x1, Q(qa)));
      p.drawLine(QPointF(x0, Q(-qa)), QPointF(x1, Q(-qa)));
      const QString label = tr("Qa %1").arg(qa, 0, 'f', 1);
      if (fontMetrics().horizontalAdvance(label) < x1 - x0 - 4) p.drawText(QRectF(x0, top - text, x1 - x0, text), Qt::AlignCenter, label);
    }
    p.setPen(ink);
    const auto value = [&](double x, double v, bool atLeft) {
      const QString s = QString::number(v, 'f', 1);
      const double w = fontMetrics().horizontalAdvance(s) + 4;
      if (w * 2 > x1 - x0) return;  // no room: the numbers are in the table
      p.drawText(QRectF(atLeft ? x + 2 : x - w - 2, v >= 0 ? q0 + 1 : q0 - text - 1, w, text), Qt::AlignCenter, s);
    };
    value(x0, a, true);
    value(x1, z, false);
  }
  p.setPen(QPen(ink, 1.6));
  p.drawLine(QPointF(left, q0), QPointF(right, q0));
  p.drawLine(QPointF(left, m0), QPointF(right, m0));
  p.setPen(ink);
  p.drawText(QRectF(2, q0 - text, left - 6, 2 * text), Qt::AlignCenter, tr("Q kN"));
  p.drawText(QRectF(2, m0 - text, left - 6, 2 * text), Qt::AlignCenter, tr("M\n最大 %1").arg(bend, 0, 'f', 1));
  double free = -1e9;
  for (const auto& l : direction_.at("lines")) {
    const QString name = words(l, "name");
    const double w = fontMetrics().horizontalAdvance(name) + 6, x = X(l.at("at_mm"));
    if (x - w / 2 < free) continue;
    p.drawText(QRectF(x - w / 2, height() - 1.4 * text, w, 1.3 * text), Qt::AlignCenter, name);
    free = x + w / 2;
  }
}

// ---- the window ----
FloorDiaphragmDialog::FloorDiaphragmDialog(MainWindow* window) : QDialog(window), window_(window) {
  setObjectName(QStringLiteral("floorDiaphragmDialog"));
  setWindowTitle(tr("水平構面（床・屋根）の検定（参考値）"));
  resize(1160, 780);
  auto* layout = new QVBoxLayout(this);
  auto* notice = new QLabel(tr("床と屋根を、耐力壁の線で支えた 1 本の梁と見て、地震と風で床に流れるせん断力と、外周の桁・胴差の継手を引っ張る力を出します。参考値で、構造計算書ではありません。\n"
                               "入っていない値がある所は「未評価」にして、足りない物を下に名指しします。"), this);
  notice->setWordWrap(true);
  layout->addWidget(notice);
  tabs_ = new QTabWidget(this);
  tabs_->setObjectName(QStringLiteral("floorTabs"));
  layout->addWidget(tabs_, 1);
  const auto table = [](const char* name, const QStringList& headers, QWidget* parent) {
    auto* t = new QTableWidget(0, static_cast<int>(headers.size()), parent);
    t->setObjectName(QString::fromLatin1(name));
    t->setHorizontalHeaderLabels(headers);
    t->verticalHeader()->hide();
    t->setSelectionBehavior(QAbstractItemView::SelectRows);
    return t;
  };

  auto* page = new QWidget(this);
  auto* box = new QVBoxLayout(page);
  box->addWidget(new QLabel(tr("床・屋根の仕様（くぎの間隔はモデルでは分からないので、選びます）"), page));
  surfaces_ = table("floorSurfaces", {tr("部位"), tr("モデルから"), tr("仕様（告示の床倍率の表）"), tr("値で入れる kN/m"), tr("値の出典")}, page);
  box->addWidget(surfaces_, 3);
  auto* linesNote = new QLabel(tr("耐力壁線ごとの負担せん断力 kN（剛性と偏心で分けた値。＋−の向きで変わる時は大きい方）。空欄なら鉛直構面の章の値を使い、入れた値があればそちらを使います"), page);
  linesNote->setWordWrap(true);
  box->addWidget(linesNote);
  lines_ = table("floorLines", {tr("階"), tr("力の方向"), tr("通り"), tr("地震時 kN（人の入力）"), tr("暴風時 kN（人の入力）"), tr("入力の出典"), tr("使っている値（地震時 ／ 暴風時）")}, page);
  box->addWidget(lines_, 5);
  box->addWidget(new QLabel(tr("横架材の接合部（まとめて。1 か所ずつの値は AI の set_floor_diaphragm で入れられます）"), page));
  joints_ = table("floorJoints", {tr("接合部"), tr("表の仕様（接合部倍率）"), tr("短期許容引張耐力 Ta kN"), tr("Ta の出典")}, page);
  joints_->setFixedHeight(104);  // its two rows, whole
  box->addWidget(joints_);
  auto* form = new QFormLayout;
  const auto pair = [&](QLineEdit*& value, QLineEdit*& source, const char* name, const QString& hint) {
    auto* row = new QHBoxLayout;
    value = new QLineEdit(page);
    value->setObjectName(QString::fromLatin1(name));
    value->setMaximumWidth(100);
    source = new QLineEdit(page);
    source->setObjectName(QString::fromLatin1(name) + QStringLiteral("Source"));
    source->setPlaceholderText(hint);
    row->addWidget(value);
    row->addWidget(source, 1);
    return row;
  };
  form->addRow(tr("接合部倍率 1 あたりの kN"), pair(unit_, unitSource_, "floorJointUnit", tr("出典（告示の表には倍率だけで、kN が無い。表の仕様を選んだ時に要る）")));
  plate_ = new QComboBox(page);
  plate_->setObjectName(QStringLiteral("floorBracePlate"));
  plate_->addItem(tr("未入力"), QString());
  plate_->addItem(tr("柱と横架材の両方に留める（横架材の端の検討は不要）"), QStringLiteral("both"));
  plate_->addItem(tr("柱だけに留める（横架材の端が引っ張られる）"), QStringLiteral("post_only"));
  form->addRow(tr("筋かい上端の金物"), plate_);
  auto* frictionRow = pair(friction_, frictionSource_, "floorFriction", tr("出典（空ける：低減なし＝大きい側）"));
  reverse_ = new QComboBox(page);
  reverse_->setObjectName(QStringLiteral("floorReverseShear"));
  reverse_->addItem(tr("上向きの力に耐える接合：確かめていない"), false);
  reverse_->addItem(tr("上向きの力に耐える接合：確かめた"), true);
  frictionRow->addWidget(reverse_);
  form->addRow(tr("筋かいが押す所の摩擦係数 μ"), frictionRow);
  box->addLayout(form);
  tabs_->addTab(page, tr("仕様と力の入力"));

  auto* shear = new QWidget(this);
  auto* shearBox = new QVBoxLayout(shear);
  bays_ = table("floorBays", {tr("構面"), tr("力の方向"), tr("区間"), tr("結果"), tr("幅 m"), tr("全体の奥行 m"), tr("床・屋根の奥行 m"), tr("許容 Qa kN"), tr("地震時 Q（両端）kN"), tr("地震時 Q/Qa"),
                              tr("暴風時 Q（両端）kN"), tr("暴風時 Q/Qa"), tr("Qa の式")}, shear);
  shearBox->addWidget(bays_, 3);
  which_ = new QComboBox(shear);
  which_->setObjectName(QStringLiteral("floorWhich"));
  shearBox->addWidget(which_);
  diagram_ = new DiaphragmDiagram(shear);
  diagram_->setObjectName(QStringLiteral("floorDiagram"));
  shearBox->addWidget(diagram_, 3);
  tabs_->addTab(shear, tr("床・屋根のせん断"));
  connect(which_, &QComboBox::currentIndexChanged, this, [this] { showDiagram(); });

  pulls_ = table("floorPulls", {tr("階の上"), tr("力の方向"), tr("場所"), tr("接合部"), tr("部材"), tr("引張力 T kN"), tr("許容 Ta kN"), tr("比"), tr("結果"), tr("T の式"), tr("Ta の出どころ")}, this);
  tabs_->addTab(pulls_, tr("横架材の接合部の引張り"));
  working_ = new QTextBrowser(this);
  working_->setObjectName(QStringLiteral("floorWorking"));
  tabs_->addTab(working_, tr("計算の過程と根拠"));

  status_ = new QLabel;
  status_->setObjectName(QStringLiteral("floorStatus"));
  status_->setWordWrap(true);
  status_->setTextInteractionFlags(Qt::TextSelectableByMouse);
  status_->setAlignment(Qt::AlignTop | Qt::AlignLeft);
  auto* scroll = new QScrollArea(this);
  scroll->setWidget(status_);
  scroll->setWidgetResizable(true);
  scroll->setFixedHeight(110);
  layout->addWidget(scroll);
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close, this);
  buttons->button(QDialogButtonBox::Close)->setText(tr("閉じる"));
  auto* apply = buttons->addButton(tr("入れた値で計算"), QDialogButtonBox::ActionRole);
  apply->setObjectName(QStringLiteral("floorApply"));
  layout->addWidget(buttons);
  connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
  connect(apply, &QPushButton::clicked, this, [this] { applyInputs(); });
  reload();
}

void FloorDiaphragmDialog::showDiagram() {
  const QStringList at = which_->currentData().toStringList();
  if (at.size() != 3) return diagram_->show(json(), QStringLiteral("k"));
  diagram_->show(report_.at("storeys").at(at[0].toUInt()).at("directions").at(at[1].toUInt()), at[2]);
}

void FloorDiaphragmDialog::reload() {
  report_ = json::parse(doc::chainAnswer(window_->modeler().document(), "diaphragm"));
  const json& r = report_;
  const json in = r.at("inputs");
  const json givenJoints = in.value("joints", json::object());
  for (QTableWidget* t : {surfaces_, lines_, joints_, bays_, pulls_}) t->setRowCount(0);
  const auto choices = [&](QTableWidget* t, int row, int column, const json& rows, const std::function<bool(const json&)>& take, const std::string& now) {
    auto* c = new QComboBox;
    c->addItem(tr("未入力"), QString());
    for (const json& x : rows)
      if (take(x)) {
        const QString factor = x.contains("low_slope") && x.at("low_slope").is_number() ? figure(x, "low_slope", 1) + QStringLiteral("（30度以下）・") + figure(x, "multiplier", 1)
                                                                                          : figure(x, "multiplier", 2);
        c->addItem(QStringLiteral("%1　%2 倍").arg(words(x, "name"), factor), words(x, "id"));
      }
    c->setCurrentIndex(std::max(0, c->findData(q(now))));
    t->setCellWidget(row, column, c);
  };
  QString working;
  const QString selected = which_->currentText();
  which_->blockSignals(true);
  which_->clear();
  const json& storeys = r.at("storeys");
  for (std::size_t k = storeys.size(); k-- > 0;) {
    const json& s = storeys.at(k);
    for (const json& f : s.at("surfaces")) {
      const int row = surfaces_->rowCount();
      surfaces_->insertRow(row);
      auto* name = cell(words(f, "label"));
      name->setData(Qt::UserRole, words(f, "key"));
      surfaces_->setItem(row, 0, name);
      surfaces_->setItem(row, 1, cell(words(f, "make") + QStringLiteral("、") + figure(f, "area_m2", 1) + QStringLiteral(" ㎡")));
      choices(surfaces_, row, 2, r.at("rows"), [&](const json& x) { return x.at("group") == f.at("kind"); }, f.value("row", std::string()));
      const bool own = f.at("row") == "" && f.at("dq_kn_m").is_number();
      surfaces_->setItem(row, 3, cell(own ? plain(f, "dq_kn_m") : QString(), true, true));
      surfaces_->setItem(row, 4, cell(own ? words(f, "source") : QString(), false, true));
    }
    working += QStringLiteral("【") + words(s, "plane") + QStringLiteral("】\n");
    for (const json& f : s.at("surfaces")) working += QStringLiteral("　") + words(f, "label") + QStringLiteral("：") + words(f, "text") + QStringLiteral("\n");
    for (const json& g : s.at("brace_regions"))
      working += tr("　火打構面 %1 ㎡、%2 本、1 本あたり %3 ㎡、横架材のせい %4 mm：存在床倍率 %5%6\n")
                     .arg(figure(g, "area_m2", 2)).arg(g.value("count", 0)).arg(figure(g, "per_brace_m2", 2), figure(g, "beam_depth_mm", 0), figure(g, "multiplier", 2),
                                                                                words(g, "why").isEmpty() ? QString() : QStringLiteral("（") + words(g, "why") + QStringLiteral("）"));
    for (std::size_t di = 0; di < s.at("directions").size(); ++di) {
      const json& dir = s.at("directions").at(di);
      for (const std::string key : {"k", "w"}) {
        const QString word = key == "k" ? tr("地震時") : tr("暴風時");
        which_->addItem(tr("%1、%2方向、%3").arg(words(s, "plane"), words(dir, "direction"), word), QStringList{QString::number(k), QString::number(di), q(key)});
        const json sum = dir.value("sum_" + key, json());
        if (sum.is_object())
          working += tr("　%1方向 %2：床に加わる荷重 ΣP下 − ΣP上 = %3 kN、ねじりの曲げ %4 kN·m\n").arg(words(dir, "direction"), word, figure(sum, "load_kn", 2), figure(sum, "torsion_knm", 2));
      }
      for (const json& b : dir.at("bays")) {
        const json &kc = b.at("cases").at("k"), &wc = b.at("cases").at("w");
        const auto ends = [&](const json& c, const char* a, const char* z, int digits) { return c.is_object() ? figure(c, a, digits) + QStringLiteral(" ／ ") + figure(c, z, digits) : QStringLiteral("―"); };
        addRow(bays_, {words(s, "plane"), words(dir, "direction"), words(b, "name"), statusWords(b), figure(b, "width_m", 3), figure(b, "overall_m", 3), figure(b, "depth_m", 3), figure(b, "qa_kn", 2),
                       ends(kc, "q0_kn", "q1_kn", 2), ends(kc, "ratio0", "ratio1", 2), ends(wc, "q0_kn", "q1_kn", 2), ends(wc, "ratio0", "ratio1", 2), words(b, "text")},
               b.value("status", std::string()));
        working += QStringLiteral("　　") + words(b, "name") + QStringLiteral("：") + words(b, "text") + QStringLiteral("\n");
        for (const auto& [c, word] : {std::pair{&kc, tr("地震時")}, std::pair{&wc, tr("暴風時")}})
          if (c->is_object())
            working += tr("　　　%1：Q = %2 → %3 kN（区間の荷重 %4 kN）、M = %5 → %6 kN·m（ねじりを直す前 %7 → %8）\n")
                           .arg(word, figure(*c, "q0_kn", 2), figure(*c, "q1_kn", 2), figure(*c, "load_kn", 2), figure(*c, "m0_knm", 2), figure(*c, "m1_knm", 2), figure(*c, "raw_m0_knm", 2), figure(*c, "raw_m1_knm", 2));
      }
    }
  }
  // The wall lines of each storey, once each: those that hold the plane over it.
  for (std::size_t k = storeys.size(); k-- > 0;)
    for (const json& dir : storeys.at(k).at("directions"))
      for (const json& l : dir.at("lines")) {
        if (!l.at("lower").is_object()) continue;
        const int row = lines_->rowCount();
        lines_->insertRow(row);
        lines_->setItem(row, 0, cell(words(storeys.at(k), "name")));
        lines_->setItem(row, 1, cell(words(dir, "direction")));
        auto* name = cell(words(l, "name"));
        name->setData(Qt::UserRole, l.at("at_mm").get<double>());
        lines_->setItem(row, 2, name);
        // Only the person's own in the cells to write in: a value of the chapter before, kept with its source, would look like theirs.
        const json& used = l.at("lower");
        const json& own = used.at("given");
        lines_->setItem(row, 3, cell(plain(own, "k_kn"), true, true));
        lines_->setItem(row, 4, cell(plain(own, "w_kn"), true, true));
        lines_->setItem(row, 5, cell(words(own, "source"), false, true));
        lines_->setItem(row, 6, cell(figure(used, "k_kn", 2) + QStringLiteral(" ／ ") + figure(used, "w_kn", 2) +
                                     (words(used, "source").isEmpty() ? QString() : QStringLiteral("　") + words(used, "source"))));
      }
  for (const auto& [key, name] : {std::pair<const char*, QString>{"splice", tr("継手（桁・胴差の途中）")}, {"end", tr("仕口（端）")}}) {
    const json c = givenJoints.value(key, json::object());
    const int row = joints_->rowCount();
    joints_->insertRow(row);
    auto* item = cell(name);
    item->setData(Qt::UserRole, QString::fromLatin1(key));
    joints_->setItem(row, 0, item);
    choices(joints_, row, 1, r.at("joint_rows"), [](const json&) { return true; }, c.value("row", std::string()));
    joints_->setItem(row, 2, cell(plain(c, "ta_kn"), true, true));
    joints_->setItem(row, 3, cell(c.contains("ta_kn") ? words(c, "source") : QString(), false, true));
  }
  const json unit = in.value("joint_unit_kn", json::object()), friction = in.value("friction", json::object());
  unit_->setText(plain(unit, "value"));
  unitSource_->setText(words(unit, "source"));
  friction_->setText(plain(friction, "value"));
  frictionSource_->setText(words(friction, "source"));
  reverse_->setCurrentIndex(friction.value("reverse_shear", false) ? 1 : 0);
  plate_->setCurrentIndex(std::max(0, plate_->findData(words(in, "brace_plate"))));
  for (const char* list : {"joints", "brace_tops"})
    for (const json& j : r.at(list))
      addRow(pulls_, {words(j, "storey"), words(j, "direction"), words(j, "place"), j.contains("what") ? words(j, "what") : tr("筋かい上端の横架材"), words(j, "beam_word"), figure(j, "t_kn", 2),
                      figure(j, "ta_kn", 2), figure(j, "ratio", 2), statusWords(j), words(j, "text"), words(j, "ta_text")},
             j.value("status", std::string()));
  for (QTableWidget* t : {surfaces_, lines_, joints_, bays_, pulls_}) fitColumnsToContents(t);
  which_->setCurrentIndex(std::max(0, which_->findText(selected)));
  which_->blockSignals(false);
  showDiagram();

  working += QStringLiteral("\n");
  for (const char* key : {"reading", "not_included", "basis", "notice"}) working += words(r, key) + QStringLiteral("\n");
  working_->setPlainText(working);
  QStringList told;
  const json& counts = r.at("counts");
  const auto line = [&](const char* key, const QString& name) {
    const json& c = counts.at(key);
    return tr("%1：以内 %2・超える %3・未評価 %4").arg(name).arg(c.value("within", 0)).arg(c.value("over", 0)).arg(c.value("not_evaluated", 0));
  };
  told << line("bays", tr("床・屋根の区間")) + QStringLiteral("　") + line("joints", tr("継手・仕口")) + QStringLiteral("　") + line("brace_tops", tr("筋かい上端")) + tr("（参考値）");
  if (!r.at("missing").empty()) told << tr("足りない物：");
  for (const json& m : r.at("missing")) told << QStringLiteral("・") + q(m.get<std::string>());
  for (const json& m : r.at("notes")) told << tr("確かめる事：") + q(m.get<std::string>());
  status_->setText(told.join(QStringLiteral("\n")));
}

json FloorDiaphragmDialog::changes() const {
  json c = json::object();
  const auto source = [&](const QTableWidget* t, int row, int column) { return textAt(t, row, column).toStdString(); };
  json surfaces = json::object(), lines = json::array(), joints = json::object();
  for (int r = 0; r < surfaces_->rowCount(); ++r) {
    const std::string key = surfaces_->item(r, 0)->data(Qt::UserRole).toString().toStdString();
    const QString value = textAt(surfaces_, r, 3), row = qobject_cast<QComboBox*>(surfaces_->cellWidget(r, 2))->currentData().toString();
    if (!value.isEmpty() && !row.isEmpty()) throw Unreadable{tr("「%1」は、表の仕様か値のどちらか一方にします").arg(textAt(surfaces_, r, 0))};
    if (value.isEmpty() && !textAt(surfaces_, r, 4).isEmpty()) throw Unreadable{tr("「%1」に出典だけが入っています。値も入れます").arg(textAt(surfaces_, r, 0))};
    surfaces[key] = nullptr;
    if (!row.isEmpty()) surfaces[key] = {{"row", row.toStdString()}};
    if (!value.isEmpty()) surfaces[key] = {{"kn_m", numberFrom(value, textAt(surfaces_, r, 0))}, {"source", source(surfaces_, r, 4)}};
  }
  // Only what was changed on the window: a line's force another calculation gave stays that calculation's.
  for (int r = 0; r < lines_->rowCount(); ++r) {
    const double at = lines_->item(r, 2)->data(Qt::UserRole).toDouble();
    const std::string storey = source(lines_, r, 0), direction = source(lines_, r, 1);
    json before;
    for (const json& s : report_.at("storeys"))
      for (const json& dir : s.at("directions"))
        if (s.at("name") == storey && dir.at("direction") == direction)
          for (const json& l : dir.at("lines"))
            if (l.at("lower").is_object() && std::abs(l.at("at_mm").get<double>() - at) < 0.5) before = l.at("lower").at("given");
    if (textAt(lines_, r, 3) == plain(before, "k_kn") && textAt(lines_, r, 4) == plain(before, "w_kn") && textAt(lines_, r, 5) == words(before, "source")) continue;
    // The entry kept before may be by the grid's name: taken away under its own words.
    for (const json& l : report_.at("inputs").value("lines", json::array()))
      if (l.at("storey") == storey && l.at("direction") == direction && l.contains("line") && l.at("line") == source(lines_, r, 2))
        lines.push_back({{"storey", storey}, {"direction", direction}, {"line", l.at("line")}, {"remove", true}});
    json l = {{"storey", storey}, {"direction", direction}, {"at_mm", at}};
    const QString what = tr("%1 %2方向 %3").arg(textAt(lines_, r, 0), textAt(lines_, r, 1), textAt(lines_, r, 2));
    if (!textAt(lines_, r, 3).isEmpty()) l["k_kn"] = numberFrom(textAt(lines_, r, 3), what);
    if (!textAt(lines_, r, 4).isEmpty()) l["w_kn"] = numberFrom(textAt(lines_, r, 4), what);
    if (l.size() == 3) l["remove"] = true;
    else l["source"] = source(lines_, r, 5);
    lines.push_back(l);
  }
  const json kept = report_.at("inputs").value("joints", json::object());
  for (int r = 0; r < joints_->rowCount(); ++r) {
    const std::string key = joints_->item(r, 0)->data(Qt::UserRole).toString().toStdString();
    const QString value = textAt(joints_, r, 2), row = qobject_cast<QComboBox*>(joints_->cellWidget(r, 1))->currentData().toString();
    if (!value.isEmpty() && !row.isEmpty()) throw Unreadable{tr("「%1」は、表の仕様か Ta のどちらか一方にします").arg(textAt(joints_, r, 0))};
    joints[key] = nullptr;
    json j = json::object();
    if (!row.isEmpty()) j = {{"row", row.toStdString()}};
    if (!value.isEmpty()) j = {{"ta_kn", numberFrom(value, textAt(joints_, r, 0))}, {"source", source(joints_, r, 3)}};
    if (j.empty()) continue;
    // The shear given by the AI stays with the joint.
    const json old = kept.value(key, json::object());
    for (const char* k : {"qa_kn", "q_kn", "n"})
      if (old.contains(k)) j[k] = old.at(k);
    if (old.contains("qa_kn") && !j.contains("source") && old.contains("source")) j["source"] = old.at("source");
    joints[key] = j;
  }
  c["surfaces"] = surfaces;
  if (!lines.empty()) c["lines"] = lines;
  c["joints"] = joints;
  const auto one = [&](QLineEdit* value, QLineEdit* from, const QString& what) -> json {
    if (value->text().trimmed().isEmpty()) {
      if (!from->text().trimmed().isEmpty()) throw Unreadable{tr("「%1」に出典だけが入っています。値も入れます").arg(what)};
      return nullptr;
    }
    return {{"value", numberFrom(value->text().trimmed(), what)}, {"source", from->text().trimmed().toStdString()}};
  };
  c["joint_unit_kn"] = one(unit_, unitSource_, tr("接合部倍率 1 あたりの kN"));
  c["friction"] = one(friction_, frictionSource_, tr("摩擦係数"));
  if (c["friction"].is_object() && reverse_->currentData().toBool()) c["friction"]["reverse_shear"] = true;
  const QString plate = plate_->currentData().toString();
  c["brace_plate"] = plate.isEmpty() ? json(nullptr) : json(plate.toStdString());
  return c;
}

bool FloorDiaphragmDialog::applyInputs() {
  const auto refuse = [&](const QString& why) {
    status_->setText(tr("入れた値を受け取れません：%1").arg(why));
    return false;
  };
  try {
    if (const auto done = doc::setFloorDiaphragm(window_->modeler(), changes().dump()); !done) return refuse(q(done.message()));
  } catch (const Unreadable& u) {
    return refuse(u.message);
  }
  reload();
  return true;
}

}  // namespace sbr::app
