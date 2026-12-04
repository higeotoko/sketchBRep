// docs/lanes/sash.md: サッシを選ぶ — a product from the sash catalog for one opening, chosen top-down (シリーズ → 開き方 →
// 寸法 → 防火設備の種類 → 枠 → ガラス → 付属部材), every step narrowing the next. Below, in words, what will go into the
// opening and where each value comes from (the maker's sheet, the certificate list, the ventilation rule); a glass the
// certificate does not list cannot be chosen (greyed, the reason on it). Putting it in is one undo step.
#include <algorithm>
#include <cmath>
#include <functional>
#include <optional>

#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QPushButton>
#include <QStandardItemModel>
#include <QVBoxLayout>

#include "MainWindow.h"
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
}  // namespace

void MainWindow::showSashDialog(const doc::ObjectId& host, int index) {
  if (index < 1) return;
  const auto list = modeler_.openings(host);
  if (!list) {
    reportError(q(list.error()));
    return;
  }
  const auto opening = std::find_if(list->begin(), list->end(), [&](const auto& o) { return static_cast<int>(o.index) == index; });
  if (opening == list->end()) return;
  const auto& catalog = doc::sashCatalog();
  if (catalog.empty()) {
    reportError(tr("サッシのカタログが組み込まれていません"));
    return;
  }
  std::optional<doc::SashChoice> current;
  for (const auto& s : doc::openingSashes(modeler_.document(), host))
    if (static_cast<int>(s.index) == index && !s.stale) current = s.choice;

  QDialog dialog(this);
  dialog.setObjectName(QStringLiteral("sashDialog"));
  dialog.setWindowTitle(tr("サッシを選ぶ（開口 %1）").arg(index));
  dialog.resize(820, 660);
  auto* layout = new QVBoxLayout(&dialog);
  auto* head = new QLabel(tr("カタログ：%1 の木造用サッシ（%2 %3）。値はメーカーのカタログ・性能の資料（RWG）・防火設備の大臣認定の一覧から。"
                             "上から順に選ぶと、下の欄の物が開口にまとめて入ります（Ctrl+Z 1 回で戻せます）。")
                              .arg(q(catalog.front().maker), q(catalog.front().library), q(catalog.front().libraryCommit)));
  head->setObjectName(QStringLiteral("sashSource"));
  head->setWordWrap(true);
  layout->addWidget(head);
  auto* now = new QLabel(tr("今の開口：幅 %1 × 高さ %2 mm").arg(mm(opening->width), mm(opening->height)));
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
  auto* basis = combo("sashSizeBasis");
  basis->addItem(tr("内法基準寸法 w×h（軸組の開口。ふつうはこれ）"), QStringLiteral("inner"));
  basis->addItem(tr("枠外形 W×H"), QStringLiteral("outer"));
  form->addRow(tr("1 シリーズ"), series);
  form->addRow(tr("2 開き方"), kind);
  form->addRow(tr("3 寸法"), size);
  auto* gradeLabel = new QLabel(tr("4 防火設備の種類"), &dialog);
  form->addRow(gradeLabel, grade);
  form->addRow(tr("5 枠（性能の区分）"), frame);
  form->addRow(tr("6 ガラス"), glass);
  form->addRow(tr("7 付属部材（U の列）"), accessory);
  form->addRow(QString(), lattice);
  form->addRow(tr("開口の大きさ"), basis);

  auto* result = new QLabel(&dialog);
  result->setObjectName(QStringLiteral("sashResult"));
  result->setWordWrap(true);
  result->setTextInteractionFlags(Qt::TextSelectableByMouse);
  result->setStyleSheet(QStringLiteral("QLabel { background: palette(alternate-base); padding: 6px; }"));
  result->setAlignment(Qt::AlignTop | Qt::AlignLeft);
  layout->addWidget(result, 1);
  auto* buttons = new QDialogButtonBox(&dialog);
  auto* apply = buttons->addButton(tr("開口に入れる"), QDialogButtonBox::AcceptRole);
  apply->setObjectName(QStringLiteral("sashApply"));
  auto* clear = buttons->addButton(tr("製品の記録を外す"), QDialogButtonBox::ResetRole);
  clear->setObjectName(QStringLiteral("sashClear"));
  clear->setEnabled(current.has_value());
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
    return c;
  };

  // What will go in, in words, with where each value comes from.
  const auto showResult = [&] {
    const doc::SashResolved r = doc::resolveSash(choice());
    if (!r.refused.empty() || !r.glass) {
      result->setText(tr("<b style='color:#b00'>入れられません：</b>%1").arg(q(r.refused).toHtmlEscaped()));
      apply->setEnabled(false);
      return;
    }
    const auto* p = r.product;
    QStringList lines;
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
    if (r.fire)
      lines << tr("防火設備：%1・認定 %2").arg(q(r.fire->spec).toHtmlEscaped(), q(r.fire->certification))
            << tr("　出典：%1").arg(q(r.fire->source).toHtmlEscaped());
    else
      lines << tr("防火設備：この製品は防火設備ではありません（開口に防火設備の記録があれば外します）");
    // The library's notes written for people (not its questions on how SketchBRep takes the data, nor the ones that name
    // its own fields, e.g. fire_equipment): the AI reads them all (sash_catalog's notes).
    for (const auto& n : r.family->notes)
      if (n.find("SketchBRep") == std::string::npos && n.find('_') == std::string::npos)
        lines << tr("<span style='color:#666'>メーカー資料の注意：%1</span>").arg(q(n).toHtmlEscaped());
    result->setText(lines.join(QStringLiteral("<br>")));
    apply->setEnabled(true);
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
  const auto fillGrades = [&] {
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
        const double d = std::hypot(p.w - opening->width, p.h - opening->height);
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
    series->addItem(fire ? tr("%1（防火設備）").arg(q(f.series)) : q(f.series), q(f.series));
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
  filling = true;
  fillKinds();
  filling = false;
  showResult();

  connect(apply, &QPushButton::clicked, &dialog, [&] {
    if (report(doc::applySash(modeler_, host, static_cast<std::size_t>(index), choice()))) {
      setStatus(tr("開口 %1 に %2 を入れました（Ctrl+Z で戻せます）").arg(index).arg(size->currentText().left(size->currentText().indexOf(QStringLiteral("　")))));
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
