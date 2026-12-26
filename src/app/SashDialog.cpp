// docs/lanes/sash.md: サッシを選ぶ — a product from the sash catalog for one opening, chosen top-down (シリーズ → 開き方 →
// 寸法 → 防火設備の種類 → 枠 → ガラス → 付属部材), every step narrowing the next. Below, in words, what will go into the
// opening and where each value comes from (the maker's sheet, the certificate list, the ventilation rule); a glass the
// certificate does not list cannot be chosen (greyed, the reason on it). Putting it in is one undo step.
//
// With no opening (the toolbar's 「サッシ製品」 → カタログから選ぶ...), the same steps choose the product the opening tool
// places, with its sill. The person's usual products (よく使う製品) are kept for them (QSettings sash/favourites), first
// the built-in usual ones (doc::sashCommonChoices); a tick in the dialog adds or takes one away.
#include <algorithm>
#include <cmath>
#include <functional>
#include <optional>

#include <QRegularExpression>
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QPushButton>
#include <QSettings>
#include <QStandardItemModel>
#include <QVBoxLayout>

#include <nlohmann/json.hpp>

#include "MainWindow.h"
#include "MeaningColors.h"
#include "Tools.h"
#include "sbr/Units.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/SashCatalog.h"

namespace sbr::app {
namespace {
QString q(const std::string& s) { return QString::fromStdString(s); }
QString mm(double v) { return QString::number(std::llround(v)); }
QString num(double v, int digits = 2) { return QString::number(v, 'f', digits); }
// Greys a combo's item out (a choice that is not allowed, its reason in the tooltip).
void disableItem(QComboBox* box, int i, const QString& why) {
  if (auto* model = qobject_cast<QStandardItemModel*>(box->model()))
    if (auto* item = model->item(i)) {
      item->setFlags(item->flags() & ~Qt::ItemIsEnabled);
      item->setToolTip(why);
    }
}
bool enabled(QComboBox* box, int i) {
  if (auto* model = qobject_cast<QStandardItemModel*>(box->model()))
    if (auto* item = model->item(i)) return item->flags() & Qt::ItemIsEnabled;
  return true;
}
// The first enabled item, or the one with `data` when it is enabled.
void pick(QComboBox* box, const QVariant& data) {
  int at = data.isValid() ? box->findData(data) : -1;
  if (at < 0 || !enabled(box, at))
    for (int i = 0; i < box->count(); ++i)
      if (enabled(box, i)) {
        at = i;
        break;
      }
  box->setCurrentIndex(at);
}

// The person's usual products: label, choice (doc::sashChoiceJson) and sill. Not written yet: the built-in ones.
struct Favourite {
  QString label;
  std::string choice;
  double sill = 0;
};
const char* kFavourites = "sash/favourites";
std::vector<Favourite> favourites() {
  std::vector<Favourite> out;
  QSettings settings;
  if (!settings.contains(QString::fromLatin1(kFavourites))) {
    for (const auto& c : doc::sashCommonChoices()) out.push_back({q(c.label), doc::sashChoiceJson(c.choice), c.sill});
    return out;
  }
  const auto list = nlohmann::json::parse(settings.value(QString::fromLatin1(kFavourites)).toString().toStdString(), nullptr, false);
  if (list.is_array())
    for (const auto& f : list)
      if (f.is_object() && f.contains("sash") && f.at("sash").is_object())
        if (const auto c = doc::sashChoiceFromJson(f.at("sash").dump()))
          out.push_back({q(f.value("label", std::string())), doc::sashChoiceJson(*c), f.value("sill", 0.0)});
  return out;
}
void saveFavourites(const std::vector<Favourite>& list) {
  nlohmann::json out = nlohmann::json::array();
  for (const auto& f : list)
    out.push_back({{"label", f.label.toStdString()}, {"sash", nlohmann::json::parse(f.choice)}, {"sill", f.sill}});
  QSettings().setValue(QString::fromLatin1(kFavourites), QString::fromStdString(out.dump()));
}
}  // namespace

void MainWindow::useSashForOpenings(const std::string& choice, const QString& label, double sill) {
  const auto c = doc::sashChoiceFromJson(choice);
  const doc::SashResolved r = c ? doc::resolveSash(*c) : doc::SashResolved{};
  if (!c || !r.refused.empty() || !r.product) {
    reportError(tr("この製品は置けません：%1").arg(q(r.refused)));
    return;
  }
  OpeningTool::Settings s = openingTool_->settings();
  s.width = r.width;
  s.height = r.height;
  s.sill = sill;
  s.fitting = r.product->fitting;
  s.sash = doc::sashChoiceJson(*c);
  s.sashLabel = (label.isEmpty() ? q(r.product->label) : label).toStdString();
  openingTool_->setSettings(s);
  activateTool(ToolId::Opening);
  setStatus(tr("%1：壁をクリックすると、この製品で開口をあけます").arg(openingTool_->settingsText()));
}

void MainWindow::fillSashMenu(QMenu* menu) {
  menu->clear();
  const std::string now = openingTool_->settings().sash;
  const auto list = favourites();
  const auto add = [&](bool fire) {
    for (const auto& f : list) {
      const auto c = doc::sashChoiceFromJson(f.choice);
      if (!c) continue;
      const doc::SashResolved r = doc::resolveSash(*c);
      if (!r.refused.empty() || (r.fire != nullptr) != fire) continue;
      QAction* a = menu->addAction(tr("%1　幅 %2 × 高さ %3・腰 %4・%5")
                                       .arg(f.label, mm(r.width), mm(r.height), mm(f.sill),
                                            r.glass ? tr("U %1").arg(num(r.u)) : tr("室内建具")));
      a->setCheckable(true);
      a->setChecked(f.choice == now);
      a->setToolTip(q(r.product->label));
      a->setData(f.label);
      connect(a, &QAction::triggered, this, [this, f] { useSashForOpenings(f.choice, f.label, f.sill); });
    }
  };
  menu->setToolTipsVisible(true);
  if (doc::sashCatalog().empty()) {  // docs/lanes/sash.md: the catalog is a data folder, which may be left out
    menu->addAction(tr("（サッシのカタログがありません：SketchBRep.exe と同じフォルダの sash フォルダに置きます）"))->setEnabled(false);
    return;
  }
  menu->addSection(tr("よく使う製品"));
  add(false);
  menu->addSection(tr("防火設備（防火・準防火地域で延焼のおそれのある部分）"));
  add(true);
  menu->addSeparator();
  QAction* pickOne = menu->addAction(tr("カタログから選ぶ..."), this, [this] { showSashDialog({}, 0); });
  pickOne->setObjectName(QStringLiteral("sashMenuCatalog"));
  if (!now.empty()) {
    menu->addAction(tr("製品をやめる（大きさだけの開口に）"), this, [this] {
      OpeningTool::Settings s = openingTool_->settings();
      s.sash.clear();
      s.sashLabel.clear();
      openingTool_->setSettings(s);
      setStatus(tr("製品をやめました：%1").arg(openingTool_->settingsText()));
    });
  }
  if (QSettings().contains(QString::fromLatin1(kFavourites)))
    menu->addAction(tr("よく使う製品を初めの形に戻す"), this, [] { QSettings().remove(QString::fromLatin1(kFavourites)); });
  if (list.empty()) {
    auto* none = new QAction(tr("（よく使う製品はありません：カタログから選んで「よく使う製品に入れる」）"), menu);
    none->setEnabled(false);
    menu->insertAction(pickOne, none);
  }
}

void MainWindow::showSashDialog(const doc::ObjectId& host, int index) {
  const bool placing = host.empty();  // the product the opening tool places
  const OpeningTool::Settings tool = openingTool_->settings();
  double openingWidth = tool.width, openingHeight = tool.height, openingSill = tool.sill;
  std::optional<doc::SashChoice> current;
  if (placing) {
    if (!tool.sash.empty()) current = doc::sashChoiceFromJson(tool.sash);
  } else {
    if (index < 1) return;
    const auto list = modeler_.openings(host);
    if (!list) {
      reportError(q(list.error()));
      return;
    }
    const auto opening = std::find_if(list->begin(), list->end(), [&](const auto& o) { return static_cast<int>(o.index) == index; });
    if (opening == list->end()) return;
    openingWidth = opening->width;
    openingHeight = opening->height;
    openingSill = opening->sill;
    for (const auto& s : doc::openingSashes(modeler_.document(), host))
      if (static_cast<int>(s.index) == index && !s.stale) current = s.choice;
  }
  const auto& catalog = doc::sashCatalog();
  if (catalog.empty()) {
    reportError(tr("サッシのカタログが見つかりません（SketchBRep.exe と同じフォルダの sash フォルダに置きます。配布の ZIP には入っています）"));
    return;
  }

  QDialog dialog(this);
  dialog.setObjectName(QStringLiteral("sashDialog"));
  dialog.setWindowTitle(placing ? tr("置くサッシを選ぶ") : tr("サッシを選ぶ（開口 %1）").arg(index));
  dialog.resize(820, 660);
  auto* layout = new QVBoxLayout(&dialog);
  auto* head = new QLabel(tr("カタログ：%1 の木造用サッシ（%2 %3）。値はメーカーのカタログ・性能の資料（RWG）・防火設備の大臣認定の一覧から。"
                             "上から順に選ぶと、下の欄の物が開口にまとめて入ります（Ctrl+Z 1 回で戻せます）。%4")
                              .arg(q(catalog.front().maker), q(catalog.front().library), q(catalog.front().libraryCommit),
                                   placing ? tr("選んだ後、壁をクリックすると製品の大きさで開口をあけます。") : QString()));
  head->setObjectName(QStringLiteral("sashSource"));
  head->setWordWrap(true);
  layout->addWidget(head);
  auto* now = new QLabel(placing ? tr("今の開口ツール：幅 %1 × 高さ %2 mm（これに近い寸法から）").arg(mm(openingWidth), mm(openingHeight))
                                 : tr("今の開口：幅 %1 × 高さ %2 mm").arg(mm(openingWidth), mm(openingHeight)));
  layout->addWidget(now);

  auto* form = new QFormLayout;
  layout->addLayout(form);
  const auto combo = [&](const char* name) {
    auto* box = new QComboBox(&dialog);
    box->setObjectName(QString::fromLatin1(name));
    box->setModel(new QStandardItemModel(box));
    return box;
  };
  auto* series = combo("sashSeries");
  auto* kind = combo("sashKind");
  auto* size = combo("sashSize");
  auto* grade = combo("sashGrade");
  auto* frame = combo("sashFrame");
  auto* glass = combo("sashGlass");
  auto* accessory = combo("sashAccessory");
  auto* lattice = new QCheckBox(tr("格子入り（η を格子入りの値に）"), &dialog);
  lattice->setObjectName(QStringLiteral("sashLattice"));
  auto* hand = combo("sashHand");  // docs/lanes/sash.md (3)
  auto* basis = combo("sashSizeBasis");
  basis->addItem(tr("内法基準寸法 w×h（軸組の開口。ふつうはこれ）"), QStringLiteral("inner"));
  basis->addItem(tr("枠外形 W×H"), QStringLiteral("outer"));
  // Lane handfix: no numbers (the fire row is hidden for most products, which left a gap at 4; 勝手 had none).
  form->addRow(tr("シリーズ"), series);
  form->addRow(tr("開き方"), kind);
  form->addRow(tr("寸法"), size);
  auto* gradeLabel = new QLabel(tr("防火設備の種類"), &dialog);
  form->addRow(gradeLabel, grade);
  form->addRow(tr("枠（性能の区分）"), frame);
  form->addRow(tr("ガラス"), glass);
  form->addRow(tr("付属部材（U の列）"), accessory);
  form->addRow(QString(), lattice);
  form->addRow(tr("勝手"), hand);
  form->addRow(tr("開口の大きさ"), basis);
  QLineEdit* sill = nullptr;
  if (placing) {
    sill = new QLineEdit(QString::fromStdString(units::formatLength(tool.sill, 0)), &dialog);
    sill->setObjectName(QStringLiteral("sashSill"));
    sill->setToolTip(tr("壁の下端から開口の下端まで（腰窓はふつう 900、掃き出しは 0）"));
    form->addRow(tr("腰高"), sill);
  }
  auto* favourite = new QCheckBox(tr("よく使う製品に入れる（ツールバーの「サッシ製品」に出ます）"), &dialog);
  favourite->setObjectName(QStringLiteral("sashFavourite"));
  form->addRow(QString(), favourite);

  auto* result = new QLabel(&dialog);
  result->setObjectName(QStringLiteral("sashResult"));
  result->setWordWrap(true);
  result->setTextInteractionFlags(Qt::TextSelectableByMouse);
  result->setStyleSheet(QStringLiteral("QLabel { background: palette(alternate-base); padding: 6px; }"));
  result->setAlignment(Qt::AlignTop | Qt::AlignLeft);
  layout->addWidget(result, 1);
  auto* buttons = new QDialogButtonBox(&dialog);
  auto* apply = buttons->addButton(placing ? tr("この製品で置く") : tr("開口に入れる"), QDialogButtonBox::AcceptRole);
  apply->setObjectName(QStringLiteral("sashApply"));
  auto* clear = buttons->addButton(tr("製品の記録を外す"), QDialogButtonBox::ResetRole);
  clear->setObjectName(QStringLiteral("sashClear"));
  clear->setEnabled(current.has_value());
  clear->setVisible(!placing);
  clear->setToolTip(tr("カタログの製品の記録だけを外します（入った値はそのまま、手で入れた値として残ります）"));
  buttons->addButton(QDialogButtonBox::Close);
  layout->addWidget(buttons);

  bool filling = false;
  const auto familyOf = [&]() -> const doc::SashFamily* {
    const std::string id = kind->currentData().toString().toStdString();
    for (const auto& f : catalog)
      if (f.id == id) return &f;
    return nullptr;
  };
  const auto productOf = [&]() -> const doc::SashProduct* {
    return doc::sashProduct(size->currentData().toString().toStdString());
  };
  const auto choice = [&] {
    doc::SashChoice c;
    c.product = size->currentData().toString().toStdString();
    c.grade = grade->isEnabled() ? grade->currentData().toString().toStdString() : std::string();
    c.frame = frame->currentData().toString().toStdString();
    c.glass = glass->currentIndex() >= 0 ? glass->currentData().toInt() : -1;
    c.accessory = accessory->currentData().toString().toStdString();
    c.lattice = lattice->isEnabled() && lattice->isChecked();
    c.size = basis->currentData().toString().toStdString();
    c.hand = hand->currentData().toString().toStdString();
    return c;
  };

  const auto c_hand = [&] { return hand->currentData().toString(); };
  // What will go in, in words, with where each value comes from.
  const auto showResult = [&] {
    const doc::SashResolved r = doc::resolveSash(choice());
    if (!r.refused.empty() || (!r.glass && !(r.product && r.product->interior()))) {
      result->setText(meaningSpan(Meaning::Bad, marked(Meaning::Bad, tr("入れられません：")), true) + tr("%1").arg(q(r.refused).toHtmlEscaped()));
      apply->setEnabled(false);
      return;
    }
    const auto* p = r.product;
    QStringList lines;
    const auto handLines = [&] {
      if (!c_hand().isEmpty())
        lines << tr("勝手：%1（メーカーの %2 を、開く側から見た左右として開口に入れます）")
                     .arg(hand->currentText(), c_hand() == QStringLiteral("L") ? tr("左") : tr("右"));
      else if (!p->hands.empty() && !doc::sashHandConfirmed(*r.family, *p))
        lines << tr("勝手：開口のまま（この製品の勝手の左右がどちらから見た左右か資料で確かめていないので、注文の時に確かめる）");
    };
    if (!r.glass) {  // 室内建具
      lines << tr("<b>%1</b>（%2・%3）").arg(q(p->label).toHtmlEscaped(), q(r.family->series), q(p->category));
      lines << tr("開口の大きさ：幅 %1 × 高さ %2 mm（枠外寸法、床から）").arg(mm(r.width), mm(r.height));
      lines << tr("建具：型「%1」・品番 %2").arg(q(p->label).toHtmlEscaped(), q(p->productNo).toHtmlEscaped());
      if (p->effectiveWidth >= 0) lines << tr("有効開口（幅）：%1 mm").arg(QString::number(p->effectiveWidth));
      lines << tr("<b>室内建具：U・η・防火設備は無い</b>（外皮の入力表・延焼の照合には入りません。開口に防火設備の記録があれば外します）");
      handLines();
      result->setText(lines.join(QStringLiteral("<br>")));
      apply->setEnabled(true);
      const std::string chosen = doc::sashChoiceJson(choice());
      const auto list = favourites();
      const QSignalBlocker block(favourite);
      favourite->setChecked(std::any_of(list.begin(), list.end(), [&](const auto& f) { return f.choice == chosen; }));
      return;
    }
    lines << tr("<b>%1</b>（%2 %3・%4）").arg(q(p->label).toHtmlEscaped(), q(r.family->series), q(r.family->construction),
                                             q(r.family->mounting).toHtmlEscaped());
    lines << tr("開口の大きさ：幅 %1 × 高さ %2 mm（%3。枠外形 %4×%5、内法基準寸法 %6×%7）")
                 .arg(mm(r.width), mm(r.height), basis->currentText().left(basis->currentText().indexOf(QStringLiteral("（"))), mm(p->W), mm(p->H),
                      mm(p->w), mm(p->h));
    lines << tr("建具：型「%1」・品番 %2").arg(q(p->label).toHtmlEscaped(), q(p->productNo).toHtmlEscaped());
    lines << tr("性能：U %1 W/(m²·K)（%2）・η %3%4").arg(num(r.u), q(r.accessory), r.eta >= 0 ? num(r.eta) : tr("未記載"),
                                                    r.glass->etaGlass >= 0 ? tr("・ガラスの η %1").arg(num(r.glass->etaGlass)) : QString());
    lines << tr("　出典：%1・%2").arg(q(r.glass->document).toHtmlEscaped(), q(r.glass->frame));
    if (p->ventilationM2 >= 0)
      lines << tr("換気に有効な面積：%1 ㎡（%2）").arg(num(p->ventilationM2, 3), q(p->ventilationBasis).toHtmlEscaped())
            << tr("　%1").arg(q(p->ventilationNote).toHtmlEscaped());
    else
      lines << tr("換気に有効な面積：出せない（%1）。今の値のままにします").arg(q(p->ventilationMissing).toHtmlEscaped());
    handLines();
    if (r.fire)
      lines << tr("防火設備：%1・認定 %2").arg(q(r.fire->spec).toHtmlEscaped(), q(r.fire->certification))
            << tr("　出典：%1").arg(q(r.fire->source).toHtmlEscaped());
    else
      lines << tr("防火設備：この製品は防火設備ではありません（開口に防火設備の記録があれば外します）");
    // The library's notes written for people (not its questions on how SketchBRep takes the data, nor the ones that name
    // its own fields, e.g. fire_equipment): the AI reads them all (sash_catalog's notes).
    for (const auto& n : r.family->notes)
      if (n.find("SketchBRep") == std::string::npos && n.find('_') == std::string::npos)
        // Lane handfix: the library's pointers to SketchBRep's own records (（docs/14）) are not for the person.
        lines << meaningSpan(Meaning::Aside, tr("メーカー資料の注意：%1").arg(q(n).remove(QRegularExpression(QStringLiteral("（docs/[^）]*）")))));
    result->setText(lines.join(QStringLiteral("<br>")));
    apply->setEnabled(true);
    const std::string chosen = doc::sashChoiceJson(choice());
    const auto list = favourites();
    const QSignalBlocker block(favourite);
    favourite->setChecked(std::any_of(list.begin(), list.end(), [&](const auto& f) { return f.choice == chosen; }));
  };

  const auto fillAccessory = [&] {
    accessory->clear();
    lattice->setEnabled(false);
    const auto* f = familyOf();
    const auto* p = productOf();
    const std::string fr = frame->currentData().toString().toStdString();
    const int row = glass->currentData().toInt();
    if (f && p && f->frames.count(fr) && row >= 0 && row < static_cast<int>(f->frames.at(fr).size())) {
      const auto& g = f->frames.at(fr)[static_cast<std::size_t>(row)];
      for (const auto& [col, u] : g.uByAccessory) accessory->addItem(tr("%1（U %2）").arg(q(col), num(u)), q(col));
      lattice->setEnabled(g.etaLattice >= 0);
    }
    pick(accessory, current ? QVariant(q(current->accessory)) : QVariant());
    lattice->setChecked(current && current->lattice && lattice->isEnabled());
  };
  const auto fillGlass = [&] {
    glass->clear();
    const auto* f = familyOf();
    const auto* p = productOf();
    const std::string fr = frame->currentData().toString().toStdString();
    if (f && p && f->frames.count(fr)) {
      const doc::SashFireSpec* fire = nullptr;
      for (const auto& s : p->fire)
        if (grade->isEnabled() && s.grade == grade->currentData().toString().toStdString()) fire = &s;
      for (const auto& g : f->frames.at(fr)) {
        glass->addItem(tr("%1　U %2・η %3").arg(q(g.text()), num(g.u), g.eta >= 0 ? num(g.eta) : tr("―")), g.row);
        if (fire)
          if (const std::string why = doc::sashGlassRefusal(*p, *fire, g); !why.empty())
            disableItem(glass, glass->count() - 1, tr("認定（%1）に無いガラス：%2").arg(q(fire->certification), q(why)));
      }
    }
    pick(glass, current && current->frame == fr ? QVariant(current->glass) : QVariant());
    fillAccessory();
  };
  const auto fillFrames = [&] {
    frame->clear();
    if (const auto* p = productOf())
      for (const auto& fr : p->frames) frame->addItem(q(fr), q(fr));
    pick(frame, current ? QVariant(q(current->frame)) : QVariant());
    fillGlass();
  };
  const auto fillHands = [&] {
    hand->clear();
    hand->addItem(tr("開口のまま"), QString());
    const auto* p = productOf();
    const doc::SashFamily* f = familyOf();
    const bool confirmed = p && f && doc::sashHandConfirmed(*f, *p);
    if (confirmed)
      for (const auto& h : p->hands) {
        // 室内建具 list 「左吊元（L）」…; an outside door lists bare L / R (seen from outside = the side it opens to)
        const QString label = q(h);
        const bool left = label == QStringLiteral("L") || label.contains(QStringLiteral("（L）"));
        hand->addItem(label == QStringLiteral("L")   ? tr("左吊元（L）")
                      : label == QStringLiteral("R") ? tr("右吊元（R）")
                                                     : label,
                      left ? QStringLiteral("L") : QStringLiteral("R"));
      }
    hand->setEnabled(hand->count() > 1);
    if (confirmed && !p->handSource.empty())
      hand->setToolTip(q(p->handSource));
    else
      hand->setToolTip(p && f && !confirmed && !p->hands.empty()
                           ? tr("この製品の勝手の左右がどちらから見た左右か資料で確かめていないので、開口のままにします")
                           : tr("メーカーの左右（吊元・勝手）。開く側から見た左右として開口に入れます"));
    pick(hand, current ? QVariant(q(current->hand)) : QVariant(QString()));
  };
  const auto fillGrades = [&] {
    fillHands();
    grade->clear();
    const auto* p = productOf();
    const bool fire = p && p->fireRated();
    grade->setEnabled(fire);
    grade->setVisible(fire);
    gradeLabel->setVisible(fire);
    if (fire) {
      for (const auto& s : p->fire) {
        grade->addItem(s.certification.empty() ? tr("%1（このサイズは大臣認定なし）").arg(q(s.grade))
                                               : tr("%1（認定 %2）").arg(q(s.grade), q(s.certification)),
                       q(s.grade));
        if (s.certification.empty()) disableItem(grade, grade->count() - 1, tr("このサイズには、この種類の大臣認定がありません"));
      }
      // A manual shutter before the electric ones, else the first.
      const int manual = grade->findData(QStringLiteral("シャッター"));
      pick(grade, current && !current->grade.empty() ? QVariant(q(current->grade))
                  : manual >= 0                      ? QVariant(QStringLiteral("シャッター"))
                                                     : QVariant());
    }
    fillFrames();
  };
  const auto fillSizes = [&] {
    size->clear();
    const auto* f = familyOf();
    int nearest = -1;
    double best = 1e300;
    if (f)
      for (const auto& p : f->products) {
        if (!p.shown) continue;
        size->addItem(tr("%1 %2　枠 %3×%4・内法 %5×%6%7")
                          .arg(q(p.use), q(p.nominal), mm(p.W), mm(p.H), mm(p.w), mm(p.h),
                               p.panels > 0 ? tr("・%1枚").arg(p.panels) : QString()),
                      q(p.id));
        const double d = std::hypot(p.w - openingWidth, p.h - openingHeight);
        if (d < best) best = d, nearest = size->count() - 1;
      }
    if (current && size->findData(q(current->product)) >= 0) size->setCurrentIndex(size->findData(q(current->product)));
    else if (nearest >= 0) size->setCurrentIndex(nearest);  // the size nearest the opening as it is
    fillGrades();
  };
  const auto fillKinds = [&] {
    kind->clear();
    const QString s = series->currentData().toString();
    for (const auto& f : catalog) {
      if (q(f.series) != s) continue;
      int shown = 0;
      for (const auto& p : f.products) shown += p.shown ? 1 : 0;
      if (shown == 0) continue;
      kind->addItem(tr("%1（%2・%3）").arg(q(f.kind), q(f.construction), q(f.mounting)), q(f.id));
    }
    const doc::SashFamily* cf = nullptr;
    if (current && doc::sashProduct(current->product, &cf) && kind->findData(q(cf->id)) >= 0)
      kind->setCurrentIndex(kind->findData(q(cf->id)));
    fillSizes();
  };
  for (const auto& f : catalog) {
    int shown = 0;
    bool fire = false;
    for (const auto& p : f.products) {
      shown += p.shown ? 1 : 0;
      fire = fire || p.fireRated();
    }
    if (shown == 0 || series->findData(q(f.series)) >= 0) continue;
    const bool interiorSeries = !f.products.empty() && f.products.front().interior();
    series->addItem(fire ? tr("%1（防火設備）").arg(q(f.series)) : interiorSeries ? tr("%1（室内建具）").arg(q(f.series)) : q(f.series),
                    q(f.series));
  }
  const doc::SashFamily* currentFamily = nullptr;
  if (current && doc::sashProduct(current->product, &currentFamily)) pick(series, q(currentFamily->series));
  if (current) basis->setCurrentIndex(std::max(0, basis->findData(q(current->size))));

  const auto refill = [&](const std::function<void()>& fill) {
    return [&, fill] {
      if (filling) return;
      filling = true;
      current.reset();  // a change by the person: the stored choice no longer leads
      fill();
      filling = false;
      showResult();
    };
  };
  connect(series, &QComboBox::currentIndexChanged, &dialog, refill(fillKinds));
  connect(kind, &QComboBox::currentIndexChanged, &dialog, refill(fillSizes));
  connect(size, &QComboBox::currentIndexChanged, &dialog, refill(fillGrades));
  connect(grade, &QComboBox::currentIndexChanged, &dialog, refill(fillGlass));
  connect(frame, &QComboBox::currentIndexChanged, &dialog, refill(fillGlass));
  connect(glass, &QComboBox::currentIndexChanged, &dialog, refill(fillAccessory));
  connect(accessory, &QComboBox::currentIndexChanged, &dialog, [&] { if (!filling) showResult(); });
  connect(lattice, &QCheckBox::toggled, &dialog, [&] { if (!filling) showResult(); });
  connect(basis, &QComboBox::currentIndexChanged, &dialog, [&] { if (!filling) showResult(); });
  connect(hand, &QComboBox::currentIndexChanged, &dialog, [&] { if (!filling) showResult(); });
  filling = true;
  fillKinds();
  filling = false;
  showResult();

  // The tick adds the choice to the person's usual products or takes it away (kept when the dialog closes with it).
  const auto keepFavourite = [&](double sillValue) -> QString {
    const std::string chosen = doc::sashChoiceJson(choice());
    auto list = favourites();
    const auto at = std::find_if(list.begin(), list.end(), [&](const auto& f) { return f.choice == chosen; });
    const auto* p = productOf();
    if (favourite->isChecked() && at == list.end() && p) {
      list.push_back({q(p->label), chosen, sillValue});
      saveFavourites(list);
      return q(p->label);
    }
    if (!favourite->isChecked() && at != list.end()) {
      list.erase(at);
      saveFavourites(list);
      return {};
    }
    return at != list.end() ? at->label : QString();
  };
  connect(apply, &QPushButton::clicked, &dialog, [&] {
    if (placing) {
      const auto s = units::parseLength(sill->text().toStdString());
      if (!s || *s < 0) {
        reportError(tr("腰高は 0 以上の長さで入力します"));
        return;
      }
      const QString label = keepFavourite(*s);
      useSashForOpenings(doc::sashChoiceJson(choice()), label, *s);
      dialog.accept();
      return;
    }
    keepFavourite(openingSill);
    std::string said;
    if (report(doc::applySash(modeler_, host, static_cast<std::size_t>(index), choice(), &said))) {
      setStatus(tr("開口 %1 に %2 を入れました（Ctrl+Z で戻せます）").arg(index).arg(size->currentText().left(size->currentText().indexOf(QStringLiteral("　")))) +
                (said.empty() ? QString() : QStringLiteral("。") + q(said)));
      refreshPanels();
      dialog.accept();
    }
  });
  connect(clear, &QPushButton::clicked, &dialog, [&] {
    if (report(doc::clearSash(modeler_, host, static_cast<std::size_t>(index)))) {
      setStatus(tr("開口 %1 の製品の記録を外しました（値はそのまま）").arg(index));
      refreshPanels();
      dialog.accept();
    }
  });
  connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
  dialog.exec();
}

}  // namespace sbr::app
