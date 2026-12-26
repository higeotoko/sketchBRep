// docs/lanes/roofparts1.md: 屋根の部品 on the screen: 軒樋・竪樋・雪止め・トップライト・換気棟 put on a roof, changed and taken
// away. Opened from the site menu (敷地・建物), from a roof's properties (「屋根の部品...」) and from a part's (「屋根の部品を
// 直す...」). Each button does its work at once (one undo step each, doc::Modeler::addRoofParts / changeRoofPart / remove);
// the window stays open. A part put down can be moved with the move tool too: it goes to its roof's nearest line.
#include "NumberFields.h"
#include "StatusGuide.h"  // lane uifix3: 「くわしく」
#include "MeaningColors.h"
#include "MainWindow.h"
#include "Messages.h"

#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>

#include <cmath>
#include <map>
#include <nlohmann/json.hpp>

#include "sbr/doc/Document.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/RoofParts.h"
#include "sbr/doc/RoofPartsJson.h"
#include "sbr/doc/SiteDrainage.h"

namespace sbr::app {
namespace {
using json = nlohmann::json;

struct Field {
  const char* key;
  QString label;
  QStringList kinds;  // the parts that have it
  double low, high;
  QString suffix;
  QString tip;
};
}  // namespace

void MainWindow::showRoofPartsDialog(const doc::ObjectId& id) {
  const auto kindOf = [](const doc::Object& o) {
    const auto k = o.attributes.find("kind");
    return k == o.attributes.end() ? std::string() : k->second;
  };
  doc::ObjectId firstRoof, firstPart;
  if (const doc::Object* o = modeler_.document().find(id)) {
    if (kindOf(*o) == "roof") firstRoof = id;
    else if (const auto part = doc::roofPartOf(modeler_.document(), *o)) firstRoof = part->roof, firstPart = id;
  }

  QDialog dialog(this);
  dialog.setObjectName(QStringLiteral("roofPartsDialog"));
  dialog.setWindowTitle(tr("屋根の部品"));
  auto* layout = new QVBoxLayout(&dialog);
  auto* head = new DetailNote(tr("屋根に部品を付けます。寸法の初めの値は描くための値で、法令や製品の値ではありません。"),
                             tr("軒樋・竪樋・雪止め・トップライト（天窓）・換気棟です。軒先や棟の線に沿って付き、屋根を直す・動かすと付いて来ます。\nボタン 1 回ごとに Ctrl+Z で戻せます。"), &dialog);
  layout->addWidget(head);
  auto* top = new QFormLayout;
  auto* roofBox = new QComboBox(&dialog);
  roofBox->setObjectName(QStringLiteral("roofPartsRoof"));
  for (const doc::Object& o : modeler_.document().objects())
    if (kindOf(o) == "roof") roofBox->addItem(QString::fromStdString(o.name), QString::fromStdString(o.id));
  if (roofBox->count() == 0) {
    reportError(tr("屋根がありません（建築の道具の「屋根」で屋根を作ってから、もう一度開きます）"));
    return;
  }
  roofBox->setCurrentIndex(std::max(0, roofBox->findData(QString::fromStdString(firstRoof))));
  top->addRow(tr("屋根"), roofBox);
  layout->addLayout(top);

  auto* list = new QTableWidget(0, 3, &dialog);
  list->setObjectName(QStringLiteral("roofPartsList"));
  list->setHorizontalHeaderLabels({tr("部品"), tr("内容"), tr("状態")});
  list->horizontalHeader()->setStretchLastSection(true);
  list->verticalHeader()->setVisible(false);
  list->setSelectionBehavior(QAbstractItemView::SelectRows);
  list->setSelectionMode(QAbstractItemView::SingleSelection);
  list->setEditTriggers(QAbstractItemView::NoEditTriggers);
  list->setMinimumHeight(140);
  layout->addWidget(list);
  auto* listButtons = new QHBoxLayout;
  auto* fresh = new QPushButton(tr("新しく置く"), &dialog);
  fresh->setObjectName(QStringLiteral("roofPartsNew"));
  fresh->setToolTip(tr("一覧の選択を外して、下の欄から新しい部品を置きます"));
  auto* removeButton = new QPushButton(tr("選んだ部品を消す"), &dialog);
  removeButton->setObjectName(QStringLiteral("roofPartsRemove"));
  auto* fromSite = new QPushButton(tr("配置図の竪樋から作る"), &dialog);
  fromSite->setObjectName(QStringLiteral("roofPartsFromDrainage"));
  fromSite->setToolTip(tr("「配置図の排水・擁壁」に入れてある竪樋を、近い軒先の竪樋としてモデルに置きます。置いた物は配置図の排水にもそのまま数えられます（二重には持ちません）"));
  listButtons->addWidget(fresh);
  listButtons->addWidget(removeButton);
  listButtons->addWidget(fromSite);
  listButtons->addStretch();
  layout->addLayout(listButtons);

  auto* form = new QFormLayout;
  const QString G = QStringLiteral("roof_gutter"), D = QStringLiteral("downspout"), S = QStringLiteral("snow_guard"), L = QStringLiteral("skylight"),
                V = QStringLiteral("ridge_vent");
  auto* kind = new QComboBox(&dialog);
  kind->setObjectName(QStringLiteral("roofPartKind"));
  for (const std::string& k : doc::roofPartKinds()) kind->addItem(QString::fromUtf8(doc::roofPartWord(k)), QString::fromStdString(k));
  form->addRow(tr("種類"), kind);
  auto* line = new QComboBox(&dialog);
  line->setObjectName(QStringLiteral("roofPartLine"));
  form->addRow(tr("付ける線"), line);
  auto* shape = new QComboBox(&dialog);
  shape->setObjectName(QStringLiteral("roofPartShape"));
  form->addRow(tr("形"), shape);
  std::map<QString, NumberSpinBox*> numbers;
  const std::vector<Field> fields = {
      {"along", tr("線の始めからの位置"), {D, V}, 0, 100000, tr(" mm"), tr("線の始めの端から、部品の中心までの長さ")},
      {"x", tr("中心の x"), {L}, -10000000, 10000000, tr(" mm"), tr("平面での位置。置いた後に「移動」の道具で動かしても直せます")},
      {"y", tr("中心の y"), {L}, -10000000, 10000000, tr(" mm"), tr("平面での位置。置いた後に「移動」の道具で動かしても直せます")},
      {"width", tr("幅（径）"), {G, D, S, L, V}, 0, 5000, tr(" mm"), tr("換気棟は棟の片側の幅、トップライトは軒と平行な向きの幅")},
      {"height", tr("高さ"), {G, S, L, V}, 0, 500, tr(" mm"), tr("トップライトは屋根の面からの立上り。半丸の軒樋には使いません")},
      {"length", tr("長さ"), {L, V}, 0, 100000, tr(" mm"), tr("トップライトは勾配に沿った長さ。換気棟は 0 で棟の全部")},
      {"up", tr("軒先からの距離"), {S}, 0, 20000, tr(" mm"), tr("屋根の面に沿って測ります")},
      {"rows", tr("段の数"), {S}, 1, 20, tr(" 段"), {}},
      {"row_pitch", tr("段の間隔"), {S}, 100, 10000, tr(" mm"), {}},
      {"spacing", tr("金具の間隔"), {S}, 60, 5000, tr(" mm"), tr("形が「金具」の時")},
      {"start", tr("始めの端から離す"), {G, S}, 0, 100000, tr(" mm"), {}},
      {"end", tr("終わりの端から離す"), {G, S}, 0, 100000, tr(" mm"), {}},
  };
  for (const Field& f : fields) {
    auto* box = new NumberSpinBox(NumberSpinBox::Kind::Plain, &dialog);
    box->setObjectName(QStringLiteral("roofPart_") + QLatin1String(f.key));
    box->setDecimals(0);
    box->setRange(f.low, f.high);
    box->setSingleStep(10);
    box->setSuffix(f.suffix);
    box->setToolTip(f.tip);
    form->addRow(f.label, box);
    numbers[QLatin1String(f.key)] = box;
  }
  const auto textField = [&](const char* key, const QString& label, const QString& hint) {
    auto* edit = new QLineEdit(&dialog);
    edit->setObjectName(QStringLiteral("roofPart_") + QLatin1String(key));
    edit->setPlaceholderText(hint);
    form->addRow(label, edit);
    return edit;
  };
  auto* offset = textField("offset", tr("軒先から入る長さ"), tr("空欄：外壁に合わせる（mm）"));
  auto* room = new QComboBox(&dialog);
  room->setObjectName(QStringLiteral("roofPart_room"));
  room->addItem(tr("未入力"), QString());
  for (const auto& r : doc::Modeler::roomsIn(modeler_.document()))
    room->addItem(QString::fromStdString(r.name), QString::fromStdString(r.id));
  form->addRow(tr("照らす室"), room);
  auto* factor = textField("daylight_factor", tr("採光補正係数"), tr("空欄：採光に数えない（0〜3.0）"));
  factor->setToolTip(tr("天窓は、施行令第20条第2項で算定した数値に 3.0 を乗じ、3.0 が限度です。算定（天窓の直上の建物の部分との関係）は人がして、値を入れます。"
                        "照らす室と係数の両方がある時だけ、室の採光に数えます"));
  auto* ventArea = textField("vent_area_cm2", tr("有効開口面積"), tr("空欄：未入力（cm²、製品の資料の値）"));
  auto* mark = textField("mark", tr("符号"), tr("No.1 など（無くてよい）"));
  auto* product = textField("product", tr("製品"), tr("メーカー・品番（無くてよい）"));
  auto* note = textField("note", tr("注記"), {});
  layout->addLayout(form);
  auto* message = new QLabel(&dialog);
  message->setObjectName(QStringLiteral("roofPartsMessage"));
  message->setWordWrap(true);
  layout->addWidget(message);
  auto* buttons = new QDialogButtonBox(&dialog);
  auto* apply = buttons->addButton(tr("置く"), QDialogButtonBox::ActionRole);
  apply->setObjectName(QStringLiteral("roofPartApply"));
  apply->setDefault(true);
  buttons->addButton(tr("閉じる"), QDialogButtonBox::RejectRole)->setObjectName(QStringLiteral("roofPartsClose"));
  layout->addWidget(buttons);
  connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);

  std::vector<doc::RoofPartLine> lines;
  std::vector<doc::PlacedRoofPart> parts;
  bool filling = false;
  const auto roofId = [&] { return roofBox->currentData().toString().toStdString(); };
  const auto picked = [&]() -> const doc::PlacedRoofPart* {
    const int row = list->currentRow();
    return row >= 0 && row < static_cast<int>(parts.size()) && !list->selectedItems().isEmpty() ? &parts[static_cast<std::size_t>(row)] : nullptr;
  };
  // The side of the building a line is on, as its way out says.
  const auto side = [&](const doc::RoofPartLine& l) {
    if (l.line == "ridge") return tr("棟");
    const double x = l.way[0], y = l.way[1];
    const QString name = std::abs(x) > std::abs(y) ? (x > 0 ? tr("図の右") : tr("図の左")) : (y > 0 ? tr("図の上") : tr("図の下"));
    return (l.line == "high" ? tr("水上の端・") : tr("軒先・")) + name;
  };
  // The form for the kind chosen, filled from `spec`.
  const auto fill = [&](const doc::RoofPartSpec& spec, bool isNew) {
    filling = true;
    const QString k = QString::fromStdString(spec.kind);
    kind->setCurrentIndex(kind->findData(k));
    kind->setEnabled(isNew);
    lines = doc::roofPartLines(modeler_.document(), roofId(), spec.kind);
    line->clear();
    for (std::size_t i = 0; i < lines.size(); ++i)
      line->addItem(tr("%1（%2 m）").arg(side(lines[i])).arg(lines[i].a.Distance(lines[i].b) / 1000.0, 0, 'f', 2), static_cast<int>(i));
    if (isNew && (k == G || k == S) && lines.size() > 1) line->insertItem(0, tr("すべての軒先（まだ無い所）"), -1), line->setCurrentIndex(0);
    double along = 0;
    if (!isNew) {
      double nearest = 1e300;
      for (std::size_t i = 0; i < lines.size(); ++i) {
        const auto& l = lines[i];
        const double ux = l.b.X() - l.a.X(), uy = l.b.Y() - l.a.Y(), n = std::hypot(ux, uy);
        const double dx = spec.at[0] - l.a.X(), dy = spec.at[1] - l.a.Y();
        const double t = (dx * ux + dy * uy) / n, off = std::abs(dx * uy - dy * ux) / n + std::max({0.0, -t, t - n});
        if (off < nearest) nearest = off, along = t, line->setCurrentIndex(line->findData(static_cast<int>(i)));
      }
    } else if (!lines.empty()) {
      const double n = lines.front().a.Distance(lines.front().b);
      along = k == D ? std::min(300.0, n / 2) : n / 2;
    }
    shape->clear();
    if (k == G) shape->addItem(tr("半丸"), QStringLiteral("half")), shape->addItem(tr("角"), QStringLiteral("box"));
    if (k == D) shape->addItem(tr("丸"), QStringLiteral("round")), shape->addItem(tr("角"), QStringLiteral("square"));
    if (k == S) shape->addItem(tr("アングル"), QStringLiteral("angle")), shape->addItem(tr("金具"), QStringLiteral("clip"));
    shape->setCurrentIndex(std::max(0, shape->findData(QString::fromStdString(spec.shape))));
    const auto show = [&](QWidget* w, bool on) {
      w->setVisible(on);
      if (auto* label = form->labelForField(w)) label->setVisible(on);
    };
    for (const Field& f : fields) show(numbers[QLatin1String(f.key)], f.kinds.contains(k));
    show(line, k != L);
    show(shape, shape->count() > 0);
    show(offset, k == D);
    show(room, k == L);
    show(factor, k == L);
    show(ventArea, k == V);
    double x = spec.at[0], y = spec.at[1];
    if (isNew && k == L) {
      // To begin with: up from the middle of the first eave.
      const auto eaves = doc::roofPartLines(modeler_.document(), roofId(), "roof_gutter");
      if (!eaves.empty()) {
        const auto& e = eaves.front();
        x = (e.a.X() + e.b.X()) / 2 - e.way[0] * 1800.0;
        y = (e.a.Y() + e.b.Y()) / 2 - e.way[1] * 1800.0;
      }
    }
    const std::map<QString, double> values = {
        {QStringLiteral("along"), along}, {QStringLiteral("x"), x}, {QStringLiteral("y"), y}, {QStringLiteral("width"), spec.width},
        {QStringLiteral("height"), spec.height}, {QStringLiteral("length"), spec.length}, {QStringLiteral("up"), spec.up},
        {QStringLiteral("rows"), spec.rows}, {QStringLiteral("row_pitch"), spec.rowPitch}, {QStringLiteral("spacing"), spec.spacing},
        {QStringLiteral("start"), spec.start}, {QStringLiteral("end"), spec.end}};
    for (const auto& [key, value] : values) numbers[key]->setValue(value);
    const auto optional = [](const std::optional<double>& v) { return v ? QString::number(*v, 'g', 8) : QString(); };
    offset->setText(optional(spec.offset));
    factor->setText(optional(spec.daylightFactor));
    ventArea->setText(optional(spec.ventArea));
    int at = room->findData(QString::fromStdString(spec.room));
    if (at < 0) at = room->findText(QString::fromStdString(spec.room));
    room->setCurrentIndex(std::max(0, at));
    mark->setText(QString::fromStdString(spec.mark));
    product->setText(QString::fromStdString(spec.product));
    note->setText(QString::fromStdString(spec.note));
    apply->setText(isNew ? tr("置く") : tr("直す"));
    removeButton->setEnabled(!isNew);
    filling = false;
  };
  const auto fillNew = [&] { fill(doc::roofPartDefaults(kind->currentData().toString().toStdString()), true); };
  // The list of the roof's parts; `select`: the one to be on.
  const auto refresh = [&](const doc::ObjectId& select) {
    filling = true;
    parts.clear();
    for (auto& p : doc::roofParts(modeler_.document(), true))
      if (p.roof == roofId()) parts.push_back(std::move(p));
    list->setRowCount(static_cast<int>(parts.size()));
    int row = -1;
    for (std::size_t i = 0; i < parts.size(); ++i) {
      const auto& p = parts[i];
      const int r = static_cast<int>(i);
      list->setItem(r, 0, new QTableWidgetItem(QString::fromStdString(p.name)));
      list->setItem(r, 1, new QTableWidgetItem(QString::fromStdString(p.words())));
      list->setItem(r, 2, new QTableWidgetItem(p.lost.empty() ? tr("付いている") : tr("付いていない：%1").arg(QString::fromStdString(p.lost))));
      if (p.id == select) row = r;
    }
    list->resizeColumnsToContents();
    list->clearSelection();
    list->setCurrentCell(-1, -1);
    int spouts = 0;
    for (const auto& p : doc::siteDrainageOf(modeler_.document()).points) spouts += p.kind == "downspout" && p.part.empty();
    fromSite->setEnabled(spouts > 0);
    filling = false;
    if (row >= 0) {
      filling = true;
      list->selectRow(row);
      filling = false;
      fill(parts[static_cast<std::size_t>(row)].spec, false);
    } else {
      fillNew();
    }
  };
  const auto say = [&](const QString& text, bool bad) {
    message->setText(bad ? marked(Meaning::Bad, text) : text);
    if (bad) showMeaning(message, Meaning::Bad);
    else showNoMeaning(message);
    if (!bad) setStatus(text);
  };
  connect(roofBox, &QComboBox::currentIndexChanged, &dialog, [&] { refresh({}); });
  connect(kind, &QComboBox::currentIndexChanged, &dialog, [&] {
    if (!filling && !picked()) fillNew();
  });
  connect(list, &QTableWidget::itemSelectionChanged, &dialog, [&] {
    if (filling) return;
    if (const auto* p = picked()) fill(p->spec, false);
    else fillNew();
  });
  connect(fresh, &QPushButton::clicked, &dialog, [&] { refresh({}); });
  connect(removeButton, &QPushButton::clicked, &dialog, [&] {
    const auto* p = picked();
    if (!p) return;
    const QString name = QString::fromStdString(p->name);
    if (const auto done = modeler_.remove({p->id}); !done) return say(userMessage(QString::fromStdString(done.message())), true);
    refresh({});
    say(tr("%1 を消しました").arg(name), false);
  });
  connect(fromSite, &QPushButton::clicked, &dialog, [&] {
    const auto made = modeler_.roofDownspoutsFromDrainage(doc::roofPartDefaults("downspout"));
    if (!made) return say(userMessage(QString::fromStdString(made.error())), true);
    refresh({});
    say(tr("配置図の竪樋 %1 か所を、モデルの竪樋にしました").arg(made->size()), false);
  });
  connect(apply, &QPushButton::clicked, &dialog, [&] {
    const QString k = kind->currentData().toString();
    const auto* now = picked();
    json given = json::object();
    for (const Field& f : fields) {
      const QString key = QLatin1String(f.key);
      if (!f.kinds.contains(k) || key == QStringLiteral("along") || key == QStringLiteral("x") || key == QStringLiteral("y")) continue;
      given[f.key] = numbers[key]->value();
    }
    if (shape->count() > 0) given["shape"] = shape->currentData().toString().toStdString();
    QString bad;
    const auto number = [&](const char* key, QLineEdit* edit, const QString& name) {
      const QString text = edit->text().trimmed();
      if (text.isEmpty()) {
        given[key] = nullptr;
        return;
      }
      bool ok = false;
      const double v = text.toDouble(&ok);
      if (ok) given[key] = v;
      else bad = tr("%1 は数で入れます（分からない時は空欄）").arg(name);
    };
    if (k == D) number("offset", offset, tr("軒先から入る長さ"));
    if (k == V) number("vent_area_cm2", ventArea, tr("有効開口面積"));
    if (k == L) {
      number("daylight_factor", factor, tr("採光補正係数"));
      given["room"] = room->currentData().toString().toStdString();
    }
    if (!bad.isEmpty()) return say(bad, true);
    given["mark"] = mark->text().trimmed().toStdString();
    given["product"] = product->text().trimmed().toStdString();
    given["note"] = note->text().trimmed().toStdString();
    doc::RoofPartSpec base = now ? now->spec : doc::roofPartDefaults(k.toStdString());
    const int chosen = line->currentData().toInt();
    const bool all = k != L && line->count() > 0 && chosen < 0;
    if (k == L) {
      base.at = {numbers[QStringLiteral("x")]->value(), numbers[QStringLiteral("y")]->value()};
    } else if (!all) {
      if (chosen >= static_cast<int>(lines.size()) || line->count() == 0)
        return say(k == V ? tr("この屋根に、換気棟が付く棟がありません") : tr("この屋根に、付ける軒先がありません"), true);
      const auto& l = lines[static_cast<std::size_t>(chosen)];
      const double n = l.a.Distance(l.b), t = (k == D || k == V ? numbers[QStringLiteral("along")]->value() : n / 2) / n;
      base.at = {l.a.X() + (l.b.X() - l.a.X()) * t, l.a.Y() + (l.b.Y() - l.a.Y()) * t};
      base.line = l.line;
      base.way = l.way;
    }
    const auto spec = doc::roofPartFrom(given, base);
    if (!spec) return say(QString::fromStdString(spec.error()), true);
    if (now) {
      const doc::ObjectId id = now->id;
      if (const auto done = modeler_.changeRoofPart(id, *spec); !done) return say(userMessage(QString::fromStdString(done.message())), true);
      refresh(id);
      return say(tr("%1 を直しました").arg(QString::fromStdString(modeler_.document().find(id)->name)), false);
    }
    const auto specs = all ? modeler_.roofPartsAlongAll(roofId(), *spec) : std::vector<doc::RoofPartSpec>{*spec};
    if (specs.empty()) return say(tr("%1 の無い軒先はありません").arg(kind->currentText()), true);
    const auto made = modeler_.addRoofParts(roofId(), specs);
    if (!made) return say(userMessage(QString::fromStdString(made.error())), true);
    const QString what = kind->currentText();
    refresh({});
    say(tr("%1 を %2 か所に置きました").arg(what).arg(made->size()), false);
  });
  refresh(firstPart);
  dialog.resize(560, 720);
  dialog.exec();
}
}  // namespace sbr::app
