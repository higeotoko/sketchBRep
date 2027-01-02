#include "sbr/InputGuard.h"  // lane importfuzz1
#include "NumberFields.h"  // lane persona1b (G-13)
#include "StatusGuide.h"  // lane uifix3: 「くわしく」
#include "WallQuantityDialog.h"
#include "WindowsAhead.h"  // lane guispeed1
#include "MeaningColors.h"

#include "InputLinks.h"
#include "sbr/doc/WallLineCheck.h"
#include "sbr/BearingWallLayout.h"
#include "sbr/doc/ShadowRegulation.h"
#include "MainWindow.h"
#include "sbr/ConstructionWall.h"
#include "sbr/LimitText.h"  // lane wallsafe1
#include "sbr/ConstructionAssist.h"  // lane gui3: the floors from the model
#include "sbr/doc/BeamCheck.h"    // lane colsize: 告示1452号 rows (Fc)
#include "sbr/doc/ColumnCheck.h"  // lane colsize: the 柱の小径

#include <map>
#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFormLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QScrollBar>
#include <QPushButton>
#include <QScrollArea>
#include <QRegularExpression>
#include <QSpinBox>
#include <QSaveFile>
#include <QTabWidget>
#include <QTableWidget>
#include <QTextBrowser>
#include <QTimer>
#include <QVBoxLayout>
#include <nlohmann/json.hpp>
#include <algorithm>
#include <cmath>
#include <optional>

namespace sbr::app {
namespace {
// Lane uifuzz1: why it is not worked out, the field by its name on the screen (「height_mは有限の正の値が必要です」).
QString refusal(const QString& why) {
  static const std::map<QString, QString> fields = {
      {QStringLiteral("height_m"), QObject::tr("階の高さ")}, {QStringLiteral("height_mm"), QObject::tr("高さ")},
      {QStringLiteral("base_ratio"), QObject::tr("基準倍率")}, {QStringLiteral("ratio"), QObject::tr("倍率")},
      {QStringLiteral("wind_coefficient_cm_m2"), QObject::tr("風係数 cm/m²")}, {QStringLiteral("weight_kn"), QObject::tr("重さ")}, {QStringLiteral("clear_height_mm"), QObject::tr("内法の高さ")}};
  static const QRegularExpression field(QStringLiteral("\\b([a-z]+(?:_[a-z0-9]+)*)は有限の(正|非負)の値が必要です"));
  QString out = withoutAiWords(why);
  if (const auto m = field.match(out); m.hasMatch()) {
    const auto name = fields.find(m.captured(1));
    out.replace(m.capturedStart(), m.capturedLength(),
                (name == fields.end() ? QObject::tr("数の欄") : name->second) +
                    (m.captured(2) == QStringLiteral("正") ? QObject::tr("には 0 より大きい数を入れます") : QObject::tr("には 0 以上の数を入れます")));
  }
  return out;
}

using json = nlohmann::json;
QString display(const json& v) {
  return v.is_null() ? QString() : QString::fromStdString(v.is_string() ? v.get<std::string>() : v.dump());
}
QTableWidgetItem* item(const json& v) { return new QTableWidgetItem(display(v)); }
QTableWidgetItem* checked(bool value) {
  auto* result = new QTableWidgetItem;
  result->setFlags(Qt::ItemIsEnabled | Qt::ItemIsUserCheckable | Qt::ItemIsSelectable);
  result->setCheckState(value ? Qt::Checked : Qt::Unchecked);
  return result;
}
QString cell(QTableWidget* t, int r, int c) {
  return t->item(r, c) ? t->item(r, c)->text().trimmed() : QString();
}
QString reasons(const json& values) {
  QStringList result;
  for (const auto& value : values) result << withoutAiWords(display(value));  // lane uxwalk1: 「（height_m。…）」
  return result.join(QStringLiteral("／"));
}
// Lane persona1b (G-13): which field it was, and the one rule of the number fields (NumberFields.h): full-width digits,
// and the field's unit written after the number (「7.32m」「41.41㎡」「1,820mm」). A field in m takes 「7320mm」 too.
json numeric(const QString& text, const QString& where = QString(), const char* unit = "") {
  const QString n = normalizedNumberText(text);
  if (n.isEmpty()) return nullptr;
  std::optional<double> v;
  const QString u = QString::fromLatin1(unit);
  if (u == QStringLiteral("mm")) {
    v = lengthFromText(n);
  } else if (u == QStringLiteral("m") && n.endsWith(QStringLiteral("mm"))) {
    if (const auto mm = lengthFromText(n)) v = *mm / 1000.0;
  } else {
    QString s = n;
    for (const QString& w : {QStringLiteral("cm/m2"), QStringLiteral("N/mm2"), QStringLiteral("kN"), QStringLiteral("kn"),
                             QStringLiteral("m2"), QStringLiteral("m")})
      if (s.endsWith(w)) {
        s.chop(w.size());
        break;
      }
    v = numberFromText(s);
  }
  if (!v || !std::isfinite(*v))
    throw std::runtime_error((where.isEmpty() ? QObject::tr("数値の欄に数値として読めない「%1」が入っています").arg(text.trimmed())
                                              : QObject::tr("「%1」に数値として読めない「%2」が入っています").arg(where, text.trimmed()))
                                 .toStdString());
  return *v;
}
// The place of a table's cell for the message: 「階の表 2 行目の 算定用床面積」.
QString place(const QTableWidget* t, int r, int c, const QString& table) {
  const auto* head = t->horizontalHeaderItem(c);
  return QObject::tr("%1 %2 行目の %3").arg(table).arg(r + 1).arg(head ? head->text() : QString::number(c + 1));
}
void setup(QTableWidget* t, const QStringList& labels) {
  t->setColumnCount(labels.size());
  t->setHorizontalHeaderLabels(labels);
  t->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
  t->setSelectionBehavior(QAbstractItemView::SelectRows);
}
// docs/393 (A1-8): a wall's 準耐力壁等 (告示1100号 別表第十) on the screen: whether it is one, the clear height between
// the horizontal members, whether a 腰壁・垂れ壁's end posts go on into 8/10 walls, and its boards / laths (別表第二 the
// item (四)(五)(十二) and its (は) value with the source, the faces, the heights). Returns the wall's "semi" (null: not one)
// or nothing when cancelled.
std::optional<json> editSemiWall(QWidget* parent, const json& current) {
  QDialog dialog(parent);
  dialog.setObjectName(QStringLiteral("semiWallDialog"));
  dialog.setWindowTitle(QObject::tr("準耐力壁等（告示1100号 別表第十）"));
  dialog.resize(820, 420);
  auto* layout = new QVBoxLayout(&dialog);
  auto* help = new DetailNote(QObject::tr("面材は別表第二の(四)・(五)・(十二)に限ります。幅 90cm 以上は国住指第147号の表の値（告示の本文には無い）。"),
                             QObject::tr("(四)構造用合板等・(五)パーティクルボード等・(十二)せっこうボード（12mm以上、0.9）です。\n倍率は 面材 0.6×(は)欄の数値×高さ／内法、木ずり 0.5×高さ／内法、両面は2倍、組み合わせは和。\n高さは打ち付けた高さ（腰壁と垂れ壁のように上下に離した時は「900, 400」）。\n高さが内法の8/10未満は腰壁・垂れ壁で、両端の柱の間 2m 以下と、両端の柱に同じ側・同じ材料の8/10以上の壁が続くことが要ります。"));
  layout->addWidget(help);
  auto* form = new QFormLayout;
  auto* enabled = new QCheckBox(QObject::tr("この壁を準耐力壁等として壁量に入れる"));
  enabled->setObjectName(QStringLiteral("semiEnabled"));
  enabled->setChecked(current.is_object());
  auto* clear = new QSpinBox;
  clear->setObjectName(QStringLiteral("semiClearHeight"));
  clear->setRange(0, 10000);
  clear->setSuffix(QObject::tr(" mm"));
  clear->setValue(current.is_object() ? static_cast<int>(std::lround(current.value("clear_height_mm", 0.0))) : 2600);
  auto* ends = new QCheckBox(QObject::tr("腰壁・垂れ壁の両端の柱に、同じ側・同じ材料で内法の8/10以上の壁が続くことを確かめた"));
  ends->setObjectName(QStringLiteral("semiEndsContinue"));
  ends->setChecked(current.is_object() && current.value("ends_continue", false));
  form->addRow(enabled);
  form->addRow(QObject::tr("横架材間内法寸法"), clear);
  form->addRow(ends);
  layout->addLayout(form);
  auto* layers = new QTableWidget;
  layers->setObjectName(QStringLiteral("semiLayers"));
  layers->setColumnCount(6);
  layers->setHorizontalHeaderLabels({QObject::tr("材料"), QObject::tr("別表第二の項"), QObject::tr("(は)欄の数値"),
                                     QObject::tr("数値の出どころ"), QObject::tr("面数"), QObject::tr("高さ mm")});
  layers->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
  layers->horizontalHeader()->setStretchLastSection(true);
  layout->addWidget(layers, 1);
  const auto addLayer = [layers](const json& l) {
    const int r = layers->rowCount();
    layers->insertRow(r);
    auto* material = new QComboBox;
    material->addItem(QObject::tr("面材"), QStringLiteral("board"));
    material->addItem(QObject::tr("木ずり等"), QStringLiteral("lath"));
    material->setCurrentIndex(l.value("material", std::string("board")) == "lath" ? 1 : 0);
    auto* itemBox = new QComboBox;
    itemBox->addItem(QObject::tr("（選ぶ）"), QString());
    itemBox->addItem(QObject::tr("(四) 構造用合板等"), QStringLiteral("4"));
    itemBox->addItem(QObject::tr("(五) パーティクルボード等"), QStringLiteral("5"));
    itemBox->addItem(QObject::tr("(十二) せっこうボード"), QStringLiteral("12"));
    itemBox->setCurrentIndex(std::max(0, itemBox->findData(QString::fromStdString(l.value("table2_item", std::string())))));
    layers->setCellWidget(r, 0, material);
    layers->setCellWidget(r, 1, itemBox);
    layers->setItem(r, 2, new QTableWidgetItem(l.contains("base_ratio") ? display(l.at("base_ratio")) : QString()));
    layers->setItem(r, 3, new QTableWidgetItem(display(l.value("base_source", json()))));
    auto* faces = new QSpinBox;
    faces->setRange(1, 2);
    faces->setValue(l.value("faces", 1));
    layers->setCellWidget(r, 4, faces);
    QStringList heights;
    for (const auto& h : l.value("heights_mm", json::array())) heights << display(h);
    layers->setItem(r, 5, new QTableWidgetItem(heights.join(QStringLiteral(", "))));
    // (十二) せっこうボード: its (は) value is 0.9 (別表第二, read on the notice's text).
    QObject::connect(itemBox, qOverload<int>(&QComboBox::currentIndexChanged), layers, [layers, itemBox] {
      for (int row = 0; row < layers->rowCount(); ++row)
        if (layers->cellWidget(row, 1) == itemBox && itemBox->currentData().toString() == QStringLiteral("12")) {
          layers->item(row, 2)->setText(QStringLiteral("0.9"));
          if (layers->item(row, 3)->text().isEmpty())
            layers->item(row, 3)->setText(QObject::tr("告示1100号 別表第二(十二)項（は）欄"));
        }
    });
    const auto boardOnly = [material, itemBox, layers, r] {
      const bool board = material->currentData().toString() == QStringLiteral("board");
      itemBox->setEnabled(board);
      for (int c : {2, 3})
        if (auto* cell = layers->item(r, c)) cell->setFlags(board ? (cell->flags() | Qt::ItemIsEditable) : (cell->flags() & ~Qt::ItemIsEditable));
    };
    QObject::connect(material, qOverload<int>(&QComboBox::currentIndexChanged), layers, boardOnly);
    boardOnly();
  };
  if (current.is_object())
    for (const auto& l : current.value("layers", json::array())) addLayer(l);
  if (layers->rowCount() == 0) addLayer(json{{"material", "board"}, {"heights_mm", json::array({2600})}});
  auto* rowButtons = new QHBoxLayout;
  auto* add = new QPushButton(QObject::tr("層を足す"));
  add->setObjectName(QStringLiteral("semiAddLayer"));
  auto* remove = new QPushButton(QObject::tr("選んだ層を外す"));
  rowButtons->addWidget(add);
  rowButtons->addWidget(remove);
  rowButtons->addStretch();
  layout->addLayout(rowButtons);
  QObject::connect(add, &QPushButton::clicked, &dialog, [&] {
    if (layers->rowCount() < 4) addLayer(json{{"material", "board"}, {"heights_mm", json::array({clear->value()})}});
  });
  QObject::connect(remove, &QPushButton::clicked, &dialog, [&] {
    if (layers->rowCount() > 1 && layers->currentRow() >= 0) layers->removeRow(layers->currentRow());
  });
  auto* error = new QLabel;
  error->setObjectName(QStringLiteral("semiError"));
  error->setWordWrap(true);
  layout->addWidget(error);
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
  buttons->button(QDialogButtonBox::Ok)->setText(QObject::tr("この壁にする"));
  layout->addWidget(buttons);
  std::optional<json> out;
  QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
  QObject::connect(buttons, &QDialogButtonBox::accepted, &dialog, [&] {
    if (!enabled->isChecked()) {
      out = json();
      dialog.accept();
      return;
    }
    try {
      json semi = {{"clear_height_mm", clear->value()}, {"ends_continue", ends->isChecked()}, {"layers", json::array()}};
      if (clear->value() <= 0) throw std::runtime_error(QObject::tr("横架材間内法寸法を入れます").toStdString());
      for (int r = 0; r < layers->rowCount(); ++r) {
        const auto* material = qobject_cast<QComboBox*>(layers->cellWidget(r, 0));
        const auto* itemBox = qobject_cast<QComboBox*>(layers->cellWidget(r, 1));
        const auto* faces = qobject_cast<QSpinBox*>(layers->cellWidget(r, 4));
        json l = {{"material", material->currentData().toString().toStdString()}, {"faces", faces->value()},
                  {"heights_mm", json::array()}};
        for (const QString& part : cell(layers, r, 5).split(QRegularExpression(QStringLiteral("[,、\\s]+")), Qt::SkipEmptyParts)) {
          const json h = numeric(part);
          if (h.is_null() || h.get<double>() <= 0) throw std::runtime_error(QObject::tr("高さは正の数値です").toStdString());
          l["heights_mm"].push_back(h);
        }
        if (l["heights_mm"].empty()) throw std::runtime_error(QObject::tr("層の高さを入れます").toStdString());
        if (l["material"] == "board") {
          const json ratio = numeric(cell(layers, r, 2));
          if (ratio.is_null()) throw std::runtime_error(QObject::tr("面材の(は)欄の数値を入れます").toStdString());
          l["base_ratio"] = ratio;
          l["base_source"] = cell(layers, r, 3).toStdString();
          if (!itemBox->currentData().toString().isEmpty()) l["table2_item"] = itemBox->currentData().toString().toStdString();
        }
        semi["layers"].push_back(l);
      }
      out = semi;
      dialog.accept();
    } catch (const std::exception& e) {
      error->setText(QString::fromUtf8(e.what()));
    }
  });
  if (dialog.exec() != QDialog::Accepted) return std::nullopt;
  return out;
}

// The summary shown in the walls' table for a wall's "semi".
QString semiSummary(const json& semi) {
  if (!semi.is_object()) return {};
  QStringList parts;
  for (const auto& l : semi.value("layers", json::array())) {
    QString text = l.value("material", std::string()) == "lath" ? QObject::tr("木ずり") : QObject::tr("面材");
    if (l.contains("table2_item")) text += QStringLiteral("(") + display(l.at("table2_item")) + QStringLiteral(")");
    if (l.contains("base_ratio")) text += QStringLiteral(" ") + display(l.at("base_ratio"));
    if (l.value("faces", 1) == 2) text += QObject::tr(" 両面");
    parts << text;
  }
  return QObject::tr("準耐力壁等：%1／内法 %2").arg(parts.join(QStringLiteral("・")), display(semi.value("clear_height_mm", json())));
}
}  // namespace
WallQuantityDialog::WallQuantityDialog(MainWindow* window) : QDialog(window), window_(window) {
  setObjectName(QStringLiteral("wallQuantityDialog"));
  setWindowTitle(tr("木造の壁量（入力と比較）"));
  resize(1160, 820);
  // Lane uxwalk1: with the storeys' rows and both results in, the window asked for more than 1,000 px: 「保存して閉じる」 lay
  // under the edge of the screen. The content scrolls; the message and the buttons stay in sight.
  auto* outer = new QVBoxLayout(this);
  auto* scroll = new QScrollArea(this);
  scroll->setObjectName(QStringLiteral("wallQuantityScroll"));
  scroll->setWidgetResizable(true);
  scroll->setFrameShape(QFrame::NoFrame);
  auto* content = new QWidget;
  auto* layout = new QVBoxLayout(content);
  layout->setContentsMargins(0, 0, 0, 0);
  scroll->setWidget(content);
  outer->addWidget(scroll, 1);
  auto* explanation = new DetailNote(tr("空の欄は、モデルから計算します（告示1100号 第三）。行の決まらない部位があると未評価です。"),
                             tr("累積荷重 kN（その階から上の Σwi）と算定用床面積が空欄なら、モデルの部位と 構造・材料の入力 › 荷重 の行からΣwi と床面積を出して Lw を計算します。入れた値があればそちらが先です。\n耐力壁の指定は形状を変更しません。\n床面積は小屋裏物置を除いた床面積（小屋裏面積はアプリが足す）、荷重はその階から上の累積 kN。階は下から上の順です。"), this);
  layout->addWidget(explanation);
  auto* form = new QFormLayout;
  height_ = new QLineEdit(this);
  height_->setObjectName(QStringLiteral("wallHeight"));
  co_ = new QComboBox(this);
  co_->setObjectName(QStringLiteral("wallCo"));
  co_->addItems({tr("未確認"), tr("C0 通常の区域（0.2）"), tr("C0 指定区域（0.3）")});
  wind_ = new QLineEdit(this);
  wind_->setObjectName(QStringLiteral("wallWindCoefficient"));
  wind_->setPlaceholderText(tr("通常区域50／強風の指定区域は指定された値（50超75以下）"));
  basis_ = new QLineEdit(this);
  basis_->setObjectName(QStringLiteral("wallInputBasis"));
  // Lane trialwalk1: left empty, every row stays 未評価, and nothing at the field said so.
  basis_->setPlaceholderText(tr("必ず書きます（例：設計図・求積図）。空だと判定が出ません"));
  form->addRow(tr("建物の高さ m"), height_);
  form->addRow(tr("区域の確認"), co_);
  form->addRow(tr("風係数 cm/m²"), wind_);
  form->addRow(tr("荷重・面積・区域の入力根拠"), basis_);
  // Lane sectab (例題H の 2 回目の比べ 申1): how the effective ratio is cut to the tables' two decimals before it is multiplied.
  ratioRounding_ = new QComboBox(this);
  ratioRounding_->setObjectName(QStringLiteral("wallRatioRounding"));
  ratioRounding_->addItem(tr("小数第2位未満を切り捨て（安全側・初めの値）"), QStringLiteral("floor"));
  ratioRounding_->addItem(tr("小数第2位未満を四捨五入"), QStringLiteral("round"));
  ratioRounding_->setToolTip(tr("耐力壁仕様一覧・存在壁量の算定に書く有効壁倍率の桁に丸めてから壁長に掛けます"
                                "（表の上で 壁長×倍率＝存在壁量）。法令に端数の決まりは無いので、確認検査機関に合わせて選びます。"));
  form->addRow(tr("有効壁倍率の端数"), ratioRounding_);
  // Lane lw1: where the law leaves a choice, its own reading is the default; these are other ways a person may tick.
  {
    auto* box = new QWidget(this);
    auto* row = new QHBoxLayout(box);
    row->setContentsMargins(0, 0, 0, 0);
    lwRoundUp_ = new QCheckBox(tr("Lw を 1 cm/m² 単位に切り上げ"), box);
    lwRoundUp_->setObjectName(QStringLiteral("wallLwRoundUp"));
    lwRoundUp_->setToolTip(tr("法ではない（安全側の選び方）。告示1100号 第三に Lw の丸めの決まりは無く、初めは丸めません。"));
    lwPerformanceArea_ = new QCheckBox(tr("掛ける面積を住宅性能表示の床面積に"), box);
    lwPerformanceArea_->setObjectName(QStringLiteral("wallLwPerformanceArea"));
    lwPerformanceArea_->setToolTip(tr("法ではない（安全側の選び方）。審査マニュアル 2025 p.86 の参考（法ではない）：1階にポーチ・オーバーハング"
                                      "（「性能表示の足す面積」列）・バルコニー×0.4、2階に吹抜けを足した面積に Lw を掛けます。法では建築基準法の床面積です。"));
    lwSnow_ = new QCheckBox(tr("積雪荷重も Σwi に足す"), box);
    lwSnow_->setObjectName(QStringLiteral("wallLwSnow"));
    lwSnow_->setToolTip(tr("法ではない（安全側の選び方）。告示1100号 第三（令和7年国交告第215号）は Σwi も Ai も積雪を含めません。"
                           "特定行政庁の条例・細則が求める時だけ、階ごとの「積雪荷重 kN」と出典を入れて足します。"));
    row->addWidget(lwRoundUp_);
    row->addWidget(lwPerformanceArea_);
    row->addWidget(lwSnow_);
    row->addStretch(1);
    form->addRow(tr("法ではない（安全側の選び方）"), box);
  }
  layout->addLayout(form);
  auto* tabs = new QTabWidget(this);
  auto* floorsPage = new QWidget(tabs);
  auto* fl = new QVBoxLayout(floorsPage);
  floors_ = new QTableWidget(this);
  floors_->setObjectName(QStringLiteral("wallFloors"));
  setup(floors_, {tr("階の記号"), tr("階名"), tr("算定用床面積 m²"), tr("累積荷重 kN"), tr("X風見付 m²"),
                  tr("Y風見付 m²"), tr("壁入力完了"), tr("平面 X最小 mm"), tr("X最大 mm"), tr("Y最小 mm"),
                  tr("Y最大 mm"), tr("下屋の必要壁量 cm/m²"), tr("下屋の重さ kN"), tr("下屋の床面積 m²"),
                  tr("床面積に乗ずる数値 cm/m²"), tr("乗ずる数値の出典"), tr("柱の小径の Wd N/m²"), tr("Wd の出典"),
                  tr("その他の荷重 kN"), tr("その他の荷重の出典"), tr("積雪荷重 kN"), tr("積雪荷重の出典"),
                  tr("性能表示の足す面積 m²"), tr("足す面積の出典"),
                  tr("下屋の必要壁量の出典")});  // docs/467 §5
  floors_->horizontalHeaderItem(24)->setToolTip(tr("「下屋の必要壁量 cm/m²」に入れた値の出どころ。四分割法の図と表にそのまま出ます。"));
  // Lane lw1: what the model's loads do not have, each with where it is from.
  floors_->horizontalHeaderItem(18)->setToolTip(
      tr("この階の重さ w に足す物（横架材・断熱材・太陽光パネルなど、令第84条の表に行の無い物）。空欄なら足しません"
         "（足していない物は結果の「Lw の出どころ」に書きます）。"));
  floors_->horizontalHeaderItem(20)->setToolTip(tr("「積雪荷重も Σwi に足す」を選んだ時だけ使います（法ではない（安全側の選び方））。"));
  floors_->horizontalHeaderItem(22)->setToolTip(tr("「掛ける面積を住宅性能表示の床面積に」を選んだ時だけ使います（オーバーハングなど、モデルから数えない分）。"));
  // Lane hfinish (docs/438): the 柱の小径's Wd given as it is, with where it is from (as Lw).
  floors_->horizontalHeaderItem(16)->setToolTip(
      tr("この階の柱の小径の Wd（N/m²：その階が負担する単位面積当たりの固定荷重と積載荷重の和、告示1349号 第一）を直に"
         "入れます。入れると、累積荷重 kN から出す代わりにこの値で必要な小径を出し、構造詳細図に「（入力）」と"
         "出典を書きます。右の「Wd の出典」も入れます。空欄なら、（累積荷重 kN ＋ 上の階の床の積載の差）÷ 算定用床面積 で出します"
         "（累積荷重は地震用で、床の積載は令第85条の表の（は）600 N/m²。柱用の（ろ）1,300 N/m² に直します。住宅の居室の値）。"));
  floors_->horizontalHeaderItem(17)->setToolTip(tr("左の Wd の出どころ（例：表計算ツールの出力、荷重の計算書）。図面にそのまま出ます。"));
  // Lane gridframe (例題H の抜け 6): Lw as read from the 表計算ツール / a 早見表, with where it is from.
  floors_->horizontalHeaderItem(14)->setToolTip(
      tr("この階の「階の床面積に乗ずる数値」Lw（cm/m²）を直に入れます（表計算ツールの出力・早見表の値など）。"
         "入れると、累積荷重 kN からの計算（Lw = Ai·Co·Σw/(0.0196·Af)）の代わりにこの値を使い、"
         "壁量計算表に「入力した人の値」と出典を書きます。右の「乗ずる数値の出典」も入れます。\n"
         "空欄なら、累積荷重 kN から計算します。"));
  floors_->horizontalHeaderItem(15)->setToolTip(
      tr("左の値の出どころ（例：日本住宅・木材技術センター 表計算ツール ver1.3 の出力、早見表）。図面にそのまま出ます。"));
  // docs/393 (A1-9): the single-storey value for this storey's side parts with no storey on them (下屋).
  floors_->horizontalHeaderItem(11)->setToolTip(
      tr("上の階が載らない側端部分（下屋）は、平屋としての床面積あたり必要壁量で四分割法を計算します"
         "（国交省 審査マニュアル 第3版 p.99 図3-18。一部でも上の階が載る側端はこの階の値）。"
         "空欄なら、右の「下屋の重さ」から計算します。どちらも空欄なら、モデルから積み上げた重さ（屋根・もや・天井・壁、"
         "構造・材料の入力 › 荷重）で計算し、積み上げられない時は未評価です。"));
  // docs/lanes/permit-gaps.md: or the lean-to's own load, the value then worked out like the storeys'.
  floors_->horizontalHeaderItem(12)->setToolTip(
      tr("下屋を平屋として見た時に負担する固定荷重と積載荷重の和（屋根・天井・壁の上半分など。累積荷重と同じ考え）。"
         "入れると Lw = Ai·Co·Σw/(0.0196·Af)（Ai = 1）で下屋の必要壁量を出します。根拠は上の「入力根拠」に書きます。\n"
         "空欄なら、モデルから積み上げます（令第84条の表の値 × 屋根面・天井・壁の面積。どの行を使うかは 構造・材料の入力 › 荷重）。"
         "入れた値がある時は入れた値を先に使い、積み上げの値は申請図の工程 7「下屋の重さ」に並べて出します。"));
  floors_->horizontalHeaderItem(13)->setToolTip(
      tr("下屋の床面積 Af。空欄なら、この階の床面積から上の階の床面積を引いた値を使います。"));
  fl->addWidget(new DetailNote(tr("入力した階の壁が揃ってから「壁入力完了」。"),
                             tr("風見付面積：当該階から上の投影面積から、床上1.35m以下を控除した値。\n平面の範囲（X・Y の最小と最大 mm）を入れると四分割法（側端部分の壁量充足率・壁率比）も計算します。"), this));
  fl->addWidget(floors_);
  auto* floorButtons = new QHBoxLayout;
  auto* addFloorButton = new QPushButton(tr("階を追加"), this);
  auto* removeFloorButton = new QPushButton(tr("選択階を削除"), this);
  floorButtons->addWidget(addFloorButton);
  floorButtons->addWidget(removeFloorButton);
  fl->addLayout(floorButtons);
  tabs->addTab(floorsPage, tr("階と荷重"));
  auto* wallPage = new QWidget(tabs);
  auto* wl = new QVBoxLayout(wallPage);
  auto* wallHelp =
      new DetailNote(tr("仕様の原典・施工・接合条件を確認してから「仕様確認」。"),
                             tr("区間は世界XY座標mm。X/Yは抵抗する水平力の方向。\n通り芯参照の区間は芯の編集に追従します。壁の高さは、下の土台・梁の上端から上の梁の上端まで（横架材の上端の間）。\n準耐力壁等（腰壁・垂れ壁を含む、告示1100号 別表第十）は、壁を選んで「準耐力壁等...」で材料と高さを入れます。"), this);
  wl->addWidget(wallHelp);
  walls_ = new QTableWidget(this);
  walls_->setObjectName(QStringLiteral("wallDesignations"));
  setup(walls_, {tr("壁の記号"), tr("階の記号"), tr("方向"), tr("始X"), tr("始Y"), tr("終X"), tr("終Y"),
                 tr("横架材の上端の間 mm"), tr("仕様"), tr("仕様確認"), tr("柱間隔 mm"), tr("準耐力壁等"), tr("併用の仕様（2つ目）")});
  // docs/lanes/smallfix3.md (docs/406 その 3 の 5): a wall of 筋かい and 面材等 together takes its second specification here.
  walls_->horizontalHeaderItem(12)->setToolTip(
      tr("筋かいと面材を併用する壁は、「仕様」に一方、ここにもう一方を選びます（筋かい 1 つと面材等 1 つ）。\n"
         "倍率は筋かいの分（高さの低減は筋かいだけ）＋面材等の分で、7 を超える時は 7（告示1100号 第二第十三号）。\n"
         "N値には 7 で切らない実態の値を使います（国住指第147号）。併用しない壁は「（なし）」のまま。"));
  walls_->horizontalHeaderItem(7)->setToolTip(
      tr("壁の高さ：壁の下の土台・梁の上端から、上の梁の上端まで。柱の長さや天井の高さではありません（引抜きの力が小さく出ます）。\n"
         "「モデルの高さを入れる」で、モデルから測った値が入ります。"));
  walls_->horizontalHeaderItem(10)->setToolTip(
      tr("筋かいを入れた柱と柱の間隔。高さが3200mmを超える筋かいで必要（壁倍率の低減に使う）。\n"
         "空欄のままだと、その壁は未評価になります。"));
  wl->addWidget(walls_);
  auto* wallButtons = new QHBoxLayout;
  auto* addWallButton = new QPushButton(tr("手動区間を追加"), this);
  addWallButton->setObjectName(QStringLiteral("wallAdd"));
  auto* gridButton = new QPushButton(tr("通り芯から区間を追加..."), this);
  auto* removeWallButton = new QPushButton(tr("選択壁を削除"), this);
  auto* semiButton = new QPushButton(tr("準耐力壁等..."), this);  // docs/393
  semiButton->setObjectName(QStringLiteral("wallSemi"));
  semiButton->setToolTip(tr("選んだ壁を準耐力壁等（腰壁・垂れ壁を含む）にする・直す・やめる"));
  wallButtons->addWidget(addWallButton);
  wallButtons->addWidget(gridButton);
  wallButtons->addWidget(removeWallButton);
  wallButtons->addWidget(semiButton);
  // Lane structfig1 (structverify2 1): the walls' heights from the model's 横架材, where the cell is empty or less.
  auto* heightsButton = new QPushButton(tr("モデルの高さを入れる"), this);
  heightsButton->setObjectName(QStringLiteral("wallHeightsOfModel"));
  heightsButton->setToolTip(tr("高さが空か、モデルより小さい壁に、モデルの横架材の上端の間の高さを入れます（「保存」で決まります）"));
  wallButtons->addWidget(heightsButton);
  auto* heightsSaid = new QLabel(this);
  heightsSaid->setObjectName(QStringLiteral("wallHeightsSaid"));
  heightsSaid->setWordWrap(true);
  heightsSaid->hide();
  connect(heightsButton, &QPushButton::clicked, this, [this, heightsSaid] {
    heightsSaid->show();
    std::vector<doc::WallHeight> heights;
    try {
      heights = doc::wallHeightsOf(window_->modeler().document(), inputs());
    } catch (const std::exception& e) {
      heightsSaid->setText(QString::fromUtf8(e.what()));
      return;
    }
    int put = 0, unread = walls_->rowCount();
    for (int r = 0; r < walls_->rowCount(); ++r)
      for (const doc::WallHeight& h : heights) {
        if (QString::fromStdString(h.id) != cell(walls_, r, 0)) continue;
        --unread;
        if (h.isShort()) walls_->item(r, 7)->setText(QString::number(h.model, 'f', 0)), ++put;
      }
    if (put) changed();
    heightsSaid->setText((put ? tr("%1 枚の壁に、モデルの横架材の上端の間の高さを入れました。「保存」で決まります。").arg(put) : tr("モデルより小さい高さの壁はありません。")) +
                     (unread > 0 ? tr("上下の横架材が読めない壁が %1 枚あります（その高さはそのままです）。").arg(unread) : QString()));
  });
  wl->addLayout(wallButtons);
  wl->addWidget(heightsSaid);
  // docs/393 (A1-8): 第三第一号: the 準耐力壁等 confirmed not to fail brittle (then the half rule does not apply and
  // they count in the side parts too), with the basis.
  auto* brittleRow = new QHBoxLayout;
  semiBrittle_ = new QCheckBox(tr("準耐力壁等に柱の折損などの脆性的な破壊が生じないことを確かめた"), this);
  semiBrittle_->setObjectName(QStringLiteral("wallSemiBrittle"));
  semiBrittleBasis_ = new QLineEdit(this);
  semiBrittleBasis_->setObjectName(QStringLiteral("wallSemiBrittleBasis"));
  semiBrittleBasis_->setPlaceholderText(tr("確かめた根拠（確かめた時は必須）"));
  brittleRow->addWidget(semiBrittle_);
  brittleRow->addWidget(semiBrittleBasis_, 1);
  wl->addLayout(brittleRow);
  connect(semiButton, &QPushButton::clicked, this, [this] {
    const int r = walls_->currentRow();
    if (r < 0) {
      status_->setText(tr("準耐力壁等にする壁を、表で選びます"));
      return;
    }
    const auto stored = walls_->item(r, 11)->data(Qt::UserRole).toString();
    const json current = stored.isEmpty() ? json() : json::parse(stored.toStdString());
    const auto edited = editSemiWall(this, current);
    if (!edited) return;
    walls_->item(r, 11)->setData(Qt::UserRole, edited->is_null() ? QString() : QString::fromStdString(edited->dump()));
    walls_->item(r, 11)->setText(semiSummary(*edited));
    changed();
  });
  tabs->addTab(wallPage, tr("耐力壁の指定"));
  // Lane colsize (docs/406 その 19): 柱の小径 (令第43条第1項): 告示1349号 第一第1項 (the default) or 第2項 (荷重の実況に応じた
  // 計算, 国住指第147号's buckling formula) with the column's load-bearing area Ae and Fc. The Wd of each storey is the
  // 「階と荷重」 tab's 「柱の小径の Wd」 (or the weight over the area).
  tabs_ = tabs;
  columnPage_ = new QWidget(tabs);
  {
    auto* cl = new QVBoxLayout(columnPage_);
    auto* help = new DetailNote(tr("柱の小径（令第43条第1項）の出し方を選びます。荷重の実況に当たるかの判断は、入力した人がします。"),
                             tr("・第1項（初めの値）：告示1349号 第一の式 de/l = 0.027 + 22.5·Wd/l²。\n・第2項：柱が負担する荷重の実況に応じた計算。国住指第147号の座屈の式に、荷重負担面積 Ae と圧縮基準強度 Fc を入れます。\nWd は「階と荷重」の「柱の小径の Wd」。無ければ、（累積荷重 ＋ 上の階の床の積載の差）÷ 算定用床面積。累積荷重は地震用（令第85条の表の（は）、住宅の居室 600 N/m²）なので、柱用の（ろ）（1,300 N/m²）に直します。事務室・店舗・車庫などの室は、その行の値です。表に読めない用途の室がある時は未評価です。"), columnPage_);
      cl->addWidget(help);
    auto* cf = new QFormLayout;
    columnRoute_ = new QComboBox(columnPage_);
    columnRoute_->setObjectName(QStringLiteral("columnSizeRoute"));
    columnRoute_->addItem(tr("第1項：告示1349号 第一の式（初めの値）"), QStringLiteral("notice"));
    columnRoute_->addItem(tr("第2項：荷重の実況に応じた計算（座屈の式、Ae・Fc を入れる）"), QStringLiteral("actual_load"));
    cf->addRow(tr("計算の道"), columnRoute_);
    columnAe_ = new QLineEdit(columnPage_);
    columnAe_->setObjectName(QStringLiteral("columnSizeAe"));
    columnAe_->setPlaceholderText(tr("m²（柱 1 本が負担する床の面積。例：5）"));
    cf->addRow(tr("荷重負担面積 Ae m²"), columnAe_);
    columnAeSource_ = new QLineEdit(columnPage_);
    columnAeSource_->setObjectName(QStringLiteral("columnSizeAeSource"));
    columnAeSource_->setPlaceholderText(tr("Ae の出どころ（伏図の負担範囲、表計算ツールの前提など）。図面にそのまま出ます"));
    cf->addRow(tr("Ae の出典"), columnAeSource_);
    columnFcRow_ = new QComboBox(columnPage_);
    columnFcRow_->setObjectName(QStringLiteral("columnSizeFcRow"));
    columnFcRow_->addItem(tr("構造材料の入力（柱・全般の樹種・等級）から"), QString());
    for (const auto& r : doc::timberStrengthRows())
      if (r.fc > 0 && r.source.empty()) columnFcRow_->addItem(  // lane wood2: 告示1452号's rows (集成材 has its own notice)
          QStringLiteral("%1 %2 %3（Fc %4）")
                                .arg(QString::fromStdString(r.kind), QString::fromStdString(r.species), QString::fromStdString(r.grade))
                                .arg(r.fc, 0, 'f', 1),
                            QString::fromStdString(r.id));
    columnFcRow_->addItem(tr("自分の値（下に Fc と出典）"), QStringLiteral("own"));
    cf->addRow(tr("圧縮基準強度 Fc（告示1452号）"), columnFcRow_);
    columnFcFromMaterials_ = new QLabel(columnPage_);
    columnFcFromMaterials_->setObjectName(QStringLiteral("columnSizeFcFromMaterials"));
    columnFcFromMaterials_->setWordWrap(true);
    cf->addRow(QString(), columnFcFromMaterials_);
    columnFc_ = new QLineEdit(columnPage_);
    columnFc_->setObjectName(QStringLiteral("columnSizeFc"));
    columnFc_->setPlaceholderText(tr("N/mm²（集成材など、告示1452号の表に無い材の時）"));
    cf->addRow(tr("自分の値 Fc N/mm²"), columnFc_);
    columnFcSource_ = new QLineEdit(columnPage_);
    columnFcSource_->setObjectName(QStringLiteral("columnSizeFcSource"));
    cf->addRow(tr("Fc の出典"), columnFcSource_);
    cl->addLayout(cf);
    columnResults_ = new QTableWidget(columnPage_);
    columnResults_->setObjectName(QStringLiteral("columnSizeResults"));
    setup(columnResults_, {tr("階"), tr("部位"), tr("断面 mm"), tr("横架材間 l mm"), tr("Wd N/m²"), tr("必要な小径 mm"), tr("令43条1項")});
    columnResults_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    cl->addWidget(columnResults_, 1);
    const auto update = [this] {
      const bool second = columnRoute_->currentData().toString() == QStringLiteral("actual_load");
      const bool own = columnFcRow_->currentData().toString() == QStringLiteral("own");
      for (QWidget* w : std::initializer_list<QWidget*>{columnAe_, columnAeSource_, columnFcRow_}) w->setEnabled(second);
      columnFc_->setEnabled(second && own);
      columnFcSource_->setEnabled(second && own);
      changed();
    };
    connect(columnRoute_, qOverload<int>(&QComboBox::currentIndexChanged), this, update);
    connect(columnFcRow_, qOverload<int>(&QComboBox::currentIndexChanged), this, update);
    for (QLineEdit* e : {columnAe_, columnAeSource_, columnFc_, columnFcSource_}) connect(e, &QLineEdit::textEdited, this, [this] { changed(); });
  }
  tabs->addTab(columnPage_, tr("柱の小径"));
  connect(tabs, &QTabWidget::currentChanged, this, [this] { showColumns(); });
  layout->addWidget(tabs, 1);
  auto* tableButtons = new QHBoxLayout;
  auto* builtinButton = new QPushButton(tr("係数表をアプリの今の版に替える"), this);
  auto* tableLoad = new QPushButton(tr("係数表をファイルから読む..."), this);
  auto* tableRemove = new QPushButton(tr("係数表を外す"), this);
  // Lane wording2 (U-05): the words of the developers in the tooltips only.
  builtinButton->setToolTip(tr("アプリに入っている係数表（出典と版の付いた物）に替えます"));
  tableLoad->setToolTip(tr("出典付きの係数表（JSON）を読みます"));
  tableButtons->addWidget(builtinButton);
  tableButtons->addWidget(tableLoad);
  tableButtons->addWidget(tableRemove);
  layout->addLayout(tableButtons);
  lwBasis_ = new QTextBrowser(this);
  lwBasis_->setObjectName(QStringLiteral("wallLwBasis"));
  lwBasis_->setMaximumHeight(150);
  layout->addWidget(new QLabel(tr("地震の係数 Lw の出どころ（階ごと：モデルの荷重／入れた Σwi／入れた Lw、Σwi の内訳・Ai・Lw）"), this));
  layout->addWidget(lwBasis_);
  loads_ = new QPushButton(tr("荷重を入れる..."), this);
  loads_->setObjectName(QStringLiteral("wallQuantityLoads"));
  loads_->setToolTip(tr("構造・材料の入力 › 荷重 を開きます。閉じると、ここへ戻って読み直します"));
  loads_->hide();
  connect(loads_, &QPushButton::clicked, this, [this] {
    bool changed = true;
    try {
      changed = inputs() != savedInputs_;
    } catch (const std::exception&) {
    }
    if (changed)
      if (const Status saved = applyInputs(); !saved) return;  // what is typed here is kept (one step), or said why not
    const long long before = window_->modeler().history().revision();
    if (const QString why = window_->openInputPlace(QStringLiteral("structure:7")); !why.isEmpty()) status_->setText(why);
    else if (changed || window_->modeler().history().revision() != before) reload();
  });
  notice_ = new QTextBrowser(this);
  notice_->setObjectName(QStringLiteral("wallNotice"));
  notice_->setMaximumHeight(110);
  layout->addWidget(notice_);
  results_ = new QTableWidget(this);
  results_->setObjectName(QStringLiteral("wallQuantityResults"));
  setup(results_, {tr("階"), tr("方向"), tr("存在 m"), tr("地震必要 m"), tr("風必要 m"), tr("必要 m"),
                   tr("評価・理由")});
  results_->setEditTriggers(QAbstractItemView::NoEditTriggers);
  results_->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);  // lane persona1b (U-03): as tall as its rows
  layout->addWidget(results_);
  quarter_ = new QTableWidget(this);
  quarter_->setObjectName(QStringLiteral("wallQuarterResults"));
  setup(quarter_, {tr("階"), tr("方向"), tr("側端（低い側）充足率"), tr("側端（高い側）充足率"), tr("壁率比"),
                   tr("四分割法の評価・理由")});
  quarter_->setEditTriggers(QAbstractItemView::NoEditTriggers);
  quarter_->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  layout->addWidget(quarter_);
  status_ = new QLabel(this);
  status_->setWordWrap(true);
  status_->setObjectName(QStringLiteral("wallQuantityStatus"));
  // Lane uiwin5: the verdicts in sight with the inputs (their tables are under the fold): each in its colour, a press goes to them.
  verdict_ = new QLabel(this);
  verdict_->setObjectName(QStringLiteral("wallQuantityVerdict"));
  verdict_->setWordWrap(true);
  verdict_->hide();
  connect(verdict_, &QLabel::linkActivated, this, [this, scroll](const QString& to) { scroll->ensureWidgetVisible(to == QStringLiteral("quarter") ? quarter_ : results_, 0, 40); });
  outer->addWidget(verdict_);
  outer->addWidget(status_);
  // Lane persona1b (U-03・U-14): as the other windows - the main ones at the right (保存して閉じる｜保存｜キャンセル),
  // reading again and the CSV apart at the left; no button of the window as the default (Enter in a field adds no storey); the box makes 保存して閉じる so, as the other windows' OK.
  auto* bottom = new QHBoxLayout;
  auto* reloadButton = new QPushButton(tr("モデルから読み直す"), this);
  reloadButton->setToolTip(tr("モデルに保存した入力を読み直します（ここで変えて保存していない入力は消えます）"));
  auto* exportButton = new QPushButton(tr("比較表CSV..."), this);
  bottom->addWidget(reloadButton);
  // Lane wallmove1: shown when a bearing wall has no wall drawn under it any more.
  fitWalls_ = new QPushButton(tr("耐力壁を今の壁に合わせる..."), this);
  fitWalls_->setObjectName(QStringLiteral("wallQuantityFit"));
  fitWalls_->setToolTip(tr("壁が動いた・消えた・開口が掛かった耐力壁を、今の壁へ移すか外します（筋かい・面材・柱も一緒に。Ctrl+Z で 1 回で戻せます）"));
  fitWalls_->hide();
  connect(fitWalls_, &QPushButton::clicked, this, [this] {
    bool changed = true;  // a cell that cannot be read: changed too
    try {
      changed = inputs() != savedInputs_;
    } catch (const std::exception&) {
    }
    if (changed) {
      status_->setText(tr("ここで変えた入力がまだ保存されていません。「保存」を押してから、耐力壁を今の壁に合わせます。"));
      return;
    }
    if (window_->fitBearingWalls()) reload();
  });
  bottom->addWidget(fitWalls_);
  bottom->addWidget(loads_);  // always in sight: what it is for is told further down
  bottom->addWidget(exportButton);
  bottom->addStretch(1);
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Apply | QDialogButtonBox::Cancel, this);
  buttons->setObjectName(QStringLiteral("wallQuantityButtons"));
  buttons->button(QDialogButtonBox::Ok)->setText(tr("保存して閉じる"));
  auto* apply = buttons->button(QDialogButtonBox::Apply);
  apply->setText(tr("保存"));
  apply->setToolTip(tr("入力をモデルに保存します（編集 › 元に戻す で戻せます）。窓は開いたまま"));
  buttons->button(QDialogButtonBox::Cancel)->setText(tr("キャンセル"));
  buttons->button(QDialogButtonBox::Cancel)->setToolTip(tr("保存しないで閉じます（変えた入力がある時は聞きます）"));
  bottom->addWidget(buttons);
  outer->addLayout(bottom);
  debounce_ = new QTimer(this);
  debounce_->setInterval(150);
  debounce_->setSingleShot(true);
  connect(debounce_, &QTimer::timeout, this, &WallQuantityDialog::refreshNow);
  poll_ = new QTimer(this);
  poll_->setInterval(150);
  connect(poll_, &QTimer::timeout, this, [this] {
    if (window_->modeler().history().revision() != revision_) {
      report_.clear();
      results_->setRowCount(0);
      if (quarter_) quarter_->setRowCount(0);
      status_->setText(tr(
          "モデルが変わりました。「モデルから読み直す」で今のモデルを読みます（ここで変えて保存していない入力は消えます）。"));
    }
  });
  poll_->start();
  for (auto* field : {height_, wind_, basis_, semiBrittleBasis_})
    connect(field, &QLineEdit::textChanged, this, [this] { changed(); });
  connect(semiBrittle_, &QCheckBox::toggled, this, [this] { changed(); });
  for (auto* box : {lwRoundUp_, lwPerformanceArea_, lwSnow_}) connect(box, &QCheckBox::toggled, this, [this] { changed(); });
  connect(ratioRounding_, qOverload<int>(&QComboBox::currentIndexChanged), this, [this] { changed(); });
  connect(co_, qOverload<int>(&QComboBox::currentIndexChanged), this, [this] { changed(); });
  for (auto* table : {floors_, walls_})
    connect(table, &QTableWidget::itemChanged, this, [this] { changed(); });
  connect(addFloorButton, &QPushButton::clicked, this, [this] {
    if (floors_->rowCount() < 2) {
      int id = 1;
      while (floors_->rowCount() && cell(floors_, 0, 0) == QString::number(id)) ++id;
      addFloor(json{{"id", std::to_string(id)}, {"name", std::to_string(id) + "階"}}.dump());
    }
    changed();
  });
  connect(removeFloorButton, &QPushButton::clicked, this, [this] {
    floors_->removeRow(floors_->currentRow());
    changed();
  });
  connect(addWallButton, &QPushButton::clicked, this, [this] {
    int next = 1;
    while (true) {
      bool found = false;
      for (int r = 0; r < walls_->rowCount(); ++r)
        if (cell(walls_, r, 0) == "W" + QString::number(next)) found = true;
      if (!found) break;
      ++next;
    }
    addWall(json{{"id", "W" + std::to_string(next)},
                 {"floor", cell(floors_, 0, 0).toStdString()},
                 {"direction", "X"},
                 {"spec", "brace_45x90"}}
                .dump());
    changed();
  });
  connect(removeWallButton, &QPushButton::clicked, this, [this] {
    walls_->removeRow(walls_->currentRow());
    changed();
  });
  connect(gridButton, &QPushButton::clicked, this, [this] {
    QDialog picker(this);
    picker.setWindowTitle(tr("通り芯の区間"));
    auto* f = new QFormLayout(&picker);
    auto* grid = new QComboBox(&picker);
    auto* floor = new QComboBox(&picker);
    auto* direction = new QComboBox(&picker);
    direction->addItems({"X", "Y"});
    for (int r = 0; r < floors_->rowCount(); ++r) floor->addItem(cell(floors_, r, 1), cell(floors_, r, 0));
    for (const auto& o : snapshot_->objects()) {
      const auto* g = std::get_if<doc::GroupNode>(&o.recipe.base);
      if (g && g->grid) grid->addItem(QString::fromStdString(o.name), QString::fromStdString(o.id));
    }
    QComboBox *sx = new QComboBox(&picker), *sy = new QComboBox(&picker), *ex = new QComboBox(&picker),
              *ey = new QComboBox(&picker);
    auto fill = [this, grid, sx, sy, ex, ey] {
      for (auto* combo : {sx, sy, ex, ey}) combo->clear();
      const auto* o = snapshot_->find(grid->currentData().toString().toStdString());
      const auto* g = o ? std::get_if<doc::GroupNode>(&o->recipe.base) : nullptr;
      if (!g || !g->grid) return;
      for (const auto& a : g->grid->x)
        for (auto* c : {sx, ex}) c->addItem(QString::fromStdString(a.name), QString::fromStdString(a.id));
      for (const auto& a : g->grid->y)
        for (auto* c : {sy, ey}) c->addItem(QString::fromStdString(a.name), QString::fromStdString(a.id));
      ex->setCurrentIndex(std::min(1, ex->count() - 1));
    };
    connect(grid, qOverload<int>(&QComboBox::currentIndexChanged), &picker, fill);
    fill();
    f->addRow(tr("階"), floor);
    f->addRow(tr("方向"), direction);
    f->addRow(tr("通り芯"), grid);
    f->addRow(tr("始点X通り"), sx);
    f->addRow(tr("始点Y通り"), sy);
    f->addRow(tr("終点X通り"), ex);
    f->addRow(tr("終点Y通り"), ey);
    auto* b = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &picker);
    b->button(QDialogButtonBox::Ok)->setText(tr("この区間にする"));
    f->addRow(b);
    connect(b, &QDialogButtonBox::accepted, &picker, &QDialog::accept);
    connect(b, &QDialogButtonBox::rejected, &picker, &QDialog::reject);
    if (picker.exec() == QDialog::Accepted && grid->count() && floor->count() && sx->count() && sy->count()) {
      addWall(json{{"id", doc::generateObjectId()},
                   {"floor", floor->currentData().toString().toStdString()},
                   {"direction", direction->currentText().toStdString()},
                   {"spec", "brace_45x90"},
                   {"grid", grid->currentData().toString().toStdString()},
                   {"start_axes",
                    {sx->currentData().toString().toStdString(), sy->currentData().toString().toStdString()}},
                   {"end_axes",
                    {ex->currentData().toString().toStdString(), ey->currentData().toString().toStdString()}}}
                  .dump());
      changed();
    }
  });
  connect(builtinButton, &QPushButton::clicked, this, [this] { useTable(construction::wallTables()); });
  connect(tableRemove, &QPushButton::clicked, this, [this] { useTable("null"); });
  connect(tableLoad, &QPushButton::clicked, this, [this] {
    const auto path = QFileDialog::getOpenFileName(this, tr("係数表"), {}, tr("JSON (*.json)"));
    if (path.isEmpty()) return;
    try {
      const auto read = wholeJson(path.toStdString());
      if (!read) throw std::runtime_error(read.error());
      const auto t = json::parse(*read);
      construction::normalizeWallInputs(json{{"table_snapshot", t}}.dump());
      useTable(t.dump());
    } catch (const std::exception& e) {
      status_->setText(refusal(QString::fromUtf8(e.what())));
    }
  });
  connect(apply, &QPushButton::clicked, this, [this] {
    const auto s = applyInputs();
    if (!s) status_->setText(refusal(QString::fromStdString(s.message())));
  });
  connect(reloadButton, &QPushButton::clicked, this, &WallQuantityDialog::reload);
  connect(exportButton, &QPushButton::clicked, this, [this] {
    const auto path = QFileDialog::getSaveFileName(this, tr("壁量比較表"), {}, tr("CSV (*.csv)"));
    if (!path.isEmpty()) {
      const auto s = exportCsv(path);
      if (!s) status_->setText(refusal(QString::fromStdString(s.message())));
    }
  });
  connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
  connect(buttons, &QDialogButtonBox::accepted, this, [this] {
    const auto s = applyInputs();
    if (!s) status_->setText(refusal(QString::fromStdString(s.message())));
    else QDialog::accept();
  });
  for (auto* b : findChildren<QPushButton*>()) {
    b->setAutoDefault(false);
    b->setDefault(false);
  }
  reload();
}
void WallQuantityDialog::addFloor(const std::string& value) {
  const auto f = json::parse(value);
  const int r = floors_->rowCount();
  floors_->insertRow(r);
  int c = 0;
  for (const auto* key : {"id", "name", "area_m2", "weight_kn", "wind_x_m2", "wind_y_m2"})
    floors_->setItem(r, c++, item(f.value(key, json())));
  floors_->setItem(r, 6, checked(f.value("walls_complete", false)));
  const json plan = f.value("plan", json());
  const json values[] = {plan.is_null() ? json() : plan.at("x")[0], plan.is_null() ? json() : plan.at("x")[1],
                         plan.is_null() ? json() : plan.at("y")[0], plan.is_null() ? json() : plan.at("y")[1]};
  for (int k = 0; k < 4; ++k) floors_->setItem(r, 7 + k, item(values[k]));
  floors_->setItem(r, 11, item(f.value("lean_to_cm_m2", json())));  // docs/393
  floors_->setItem(r, 12, item(f.value("lean_to_weight_kn", json())));  // docs/lanes/permit-gaps.md
  floors_->setItem(r, 13, item(f.value("lean_to_area_m2", json())));
  floors_->setItem(r, 14, item(f.value("lw_cm_m2", json())));  // lane gridframe
  floors_->setItem(r, 15, new QTableWidgetItem(QString::fromStdString(f.value("lw_source", std::string()))));
  floors_->setItem(r, 16, item(f.value("wd_n_m2", json())));  // lane hfinish
  floors_->setItem(r, 17, new QTableWidgetItem(QString::fromStdString(f.value("wd_source", std::string()))));
  int k = 18;  // lane lw1
  for (const auto& [value, source] : {std::pair<const char*, const char*>{"extra_kn", "extra_source"}, {"snow_kn", "snow_source"},
                                      {"performance_extra_m2", "performance_extra_source"}}) {
    floors_->setItem(r, k++, item(f.value(value, json())));
    floors_->setItem(r, k++, new QTableWidgetItem(QString::fromStdString(f.value(source, std::string()))));
  }
  floors_->setItem(r, 24, new QTableWidgetItem(QString::fromStdString(f.value("lean_to_source", std::string()))));
  // The floor as it was, so the keys this table does not show (side_areas_m2) stay when the screen saves again.
  floors_->item(r, 0)->setData(Qt::UserRole, QString::fromStdString(f.dump()));
}
void WallQuantityDialog::useTable(const std::string& table) {
  try {
    auto in = json::parse(inputs());
    in["table_snapshot"] = json::parse(table);
    construction::normalizeWallInputs(in.dump());
    filling_ = true;
    table_ = table;
    walls_->setRowCount(0);
    for (auto w : in.at("walls")) {
      w["verified"] = false;
      addWall(w.dump());
    }
    filling_ = false;
    changed();
    status_->setText(
        tr("係数表を切り替えました。各壁の施工・接合条件を確認し直します（入力は未保存）。"));
  } catch (const std::exception& e) {
    filling_ = false;
    status_->setText(refusal(QString::fromUtf8(e.what())));
  }
}
void WallQuantityDialog::addWall(const std::string& value) {
  const auto w = json::parse(value);
  // Lane guispeed2: the table read once for all the walls (it was read again for each), and what its lists show of it.
  if (!offeredFrom_ || *offeredFrom_ != table_) {
    offered_.clear();
    const auto table = json::parse(table_);
    if (!table.is_null())
      for (const auto& [id, s] : table.at("entries").items())
        offered_.push_back({display(s.at("name")), QString::fromStdString(id), display(s.at("conditions")), s.contains("combined")});
    offeredFrom_ = table_;
  }
  const int r = walls_->rowCount();
  walls_->insertRow(r);
  walls_->setItem(r, 0, item(w.at("id")));
  walls_->item(r, 0)->setData(Qt::UserRole + 1, QString::fromStdString(w.dump()));  // lane mcpaudit2: as it was read
  walls_->setItem(r, 1, item(w.at("floor")));
  walls_->setItem(r, 2, item(w.at("direction")));
  for (int c = 3; c <= 6; ++c) walls_->setItem(r, c, item(nullptr));
  if (w.contains("grid")) {
    walls_->item(r, 0)->setData(Qt::UserRole, QString::fromStdString(w.dump()));
    for (int c = 3; c <= 6; ++c) {
      walls_->item(r, c)->setText(display(w.at(c < 5 ? "start_axes" : "end_axes").at((c - 3) % 2)));
      walls_->item(r, c)->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
      walls_->item(r, c)->setToolTip(tr("通り芯を参照します。芯を直すと追従します。"));
    }
  } else
    for (int c = 3; c <= 6; ++c) {
      const auto v = w.value(c < 5 ? "start" : "end", json());
      walls_->item(r, c)->setText(v.is_null() ? QString() : display(v.at((c - 3) % 2)));
    }
  walls_->setItem(r, 7, item(w.value("height_mm", json())));
  auto* spec = new QComboBox(walls_);
  for (const Offered& s : offered_) {
    spec->addItem(s.name, s.id);
    spec->setItemData(spec->count() - 1, s.conditions, Qt::ToolTipRole);
  }
  const auto id = display(w.at("spec"));
  if (spec->findData(id) < 0) spec->addItem(id + tr("（表なし）"), id);
  spec->setCurrentIndex(spec->findData(id));
  walls_->setCellWidget(r, 8, spec);
  connect(spec, qOverload<int>(&QComboBox::currentIndexChanged), this, [this, spec] {
    for (int row = 0; row < walls_->rowCount(); ++row)
      if (walls_->cellWidget(row, 8) == spec) walls_->item(row, 9)->setCheckState(Qt::Unchecked);
    changed();
  });
  walls_->setItem(r, 9, checked(w.value("verified", false)));
  walls_->setItem(r, 10, item(w.value("bay_mm", json())));
  // docs/393: the wall's 準耐力壁等 kept with its row (edited with 準耐力壁等...).
  auto* semi = new QTableWidgetItem(semiSummary(w.value("semi", json())));
  semi->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
  if (w.contains("semi")) semi->setData(Qt::UserRole, QString::fromStdString(w.at("semi").dump()));
  walls_->setItem(r, 11, semi);
  // docs/lanes/smallfix3.md: the second specification of a wall of 筋かい and 面材等 together ("" = none). The table's
  // entries of the earlier form (combined) are not offered: they already hold both.
  auto* second = new QComboBox(walls_);
  second->setObjectName(QStringLiteral("wallSecondSpec"));
  second->addItem(tr("（なし）"), QString());
  for (const Offered& s : offered_) {
    if (s.combined) continue;
    second->addItem(s.name, s.id);
    second->setItemData(second->count() - 1, s.conditions, Qt::ToolTipRole);
  }
  const auto secondId = w.contains("spec2") ? display(w.at("spec2")) : QString();
  if (second->findData(secondId) < 0) second->addItem(secondId + tr("（表なし）"), secondId);
  second->setCurrentIndex(second->findData(secondId));
  walls_->setCellWidget(r, 12, second);
  connect(second, qOverload<int>(&QComboBox::currentIndexChanged), this, [this, second] {
    for (int row = 0; row < walls_->rowCount(); ++row)
      if (walls_->cellWidget(row, 12) == second) walls_->item(row, 9)->setCheckState(Qt::Unchecked);
    changed();
  });
}
void WallQuantityDialog::reload() {
  const doc::Document& live = window_->modeler().document();
  auto ahead = wallQuantityAhead(snapshot_ ? static_cast<QWidget*>(this) : window_, live);  // lane guispeed1: said and stoppable
  if (!ahead && snapshot_) return;  // stopped: as it was
  filling_ = true;
  revision_ = window_->modeler().history().revision();
  snapshot_ = ahead && ahead.get() != &live ? std::move(ahead) : std::make_shared<const doc::Document>(live);  // a copy in any case
  const auto in = json::parse(construction::normalizeWallInputs(snapshot_->settings().wallCalculation));
  table_ = in.at("table_snapshot").dump();
  frame_ = in.value("frame", std::string());
  {  // lane mcpaudit2: what this window does not show (eccentricity ...) and the 柱の小径's rest go on as they are
    static const char* shown[] = {"height_m", "wind_coefficient_cm_m2", "co_designated", "input_basis", "table_snapshot", "floors", "walls",
                                  "frame", "ratio_rounding", "lw_options", "column_size", "semi_brittle_checked", "semi_brittle_basis"};
    json rest = in, column = in.value("column_size", json::object());
    for (const char* key : shown) rest.erase(key);
    for (const char* key : {"route", "ae_m2", "ae_source", "fc_n_mm2", "fc_source", "fc_row"})
      if (column.is_object()) column.erase(key);
    others_ = json{{"rest", rest}, {"column_size", column.is_object() ? column : json::object()}}.dump();
  }
  height_->setText(display(in.value("height_m", json())));
  wind_->setText(display(in.value("wind_coefficient_cm_m2", json())));
  basis_->setText(display(in.value("input_basis", json())));
  co_->setCurrentIndex(!in.contains("co_designated") || in.at("co_designated").is_null() ? 0
                       : in.at("co_designated").get<bool>()                              ? 2
                                                                                         : 1);
  floors_->setRowCount(0);
  walls_->setRowCount(0);
  for (const auto& f : in.at("floors")) addFloor(f.dump());
  // Lane gui3 (hands-on report 2026-12-17): with no floors given yet, the rows start from what the model tells (the
  // floor areas, the plan's extent and the wind's 見付面積 as structure_assist's suggested_wall_floors reads them), not
  // empty: the person checks and overwrites them, and nothing is saved until 「入力をモデルに保存」.
  bool fromModel = false;
  QStringList read, missing;  // lane guidefix1 (不具合 6): what was filled and what stayed empty, each said
  if (in.at("floors").empty()) {
    try {
      const auto assist = construction::structureAssist(*snapshot_);
      const json suggested = assist ? json::parse(assist.value()).value("suggested_wall_floors", json::array()) : json::array();
      int n = 0;
      for (json f : suggested) {
        if (++n > 2) break;  // the wall calculation's two storeys
        f["id"] = std::to_string(n);
        if (!f.contains("name")) f["name"] = std::to_string(n) + "階";
        addFloor(f.dump());
        fromModel = true;
        for (const auto& [key, word] : {std::pair{"area_m2", tr("床面積")}, std::pair{"plan", tr("平面の範囲")},
                                        std::pair{"wind_x_m2", tr("見付面積")}})  // lane guidefix1 (不具合 6)
          (f.contains(key) ? read : missing) << (f.contains(key) ? word : tr("%1の%2").arg(QString::fromStdString(f.value("name", std::string())), word));
      }
    } catch (const std::exception&) {
    }
  }
  // Lane uxwalk1: the height too (T's h), which was asked for with no word of what the model has: its 最高の高さ.
  if (fromModel && height_->text().isEmpty())
    if (const doc::ShadowMeasure measured = doc::shadowMeasure(*snapshot_); measured.known && measured.heightMm && *measured.heightMm > 0) {
      height_->setText(QString::number(*measured.heightMm / 1000, 'f', 3));
      read << tr("建物の高さ（最高の高さ）");
    }
  for (const auto& w : in.at("walls")) addWall(w.dump());
  semiBrittle_->setChecked(in.value("semi_brittle_checked", false));  // docs/393
  ratioRounding_->setCurrentIndex(in.value("ratio_rounding", std::string("floor")) == "round" ? 1 : 0);  // lane sectab
  {  // lane lw1
    const json o = in.value("lw_options", json::object());
    lwRoundUp_->setChecked(o.value("round_up", false));
    lwPerformanceArea_->setChecked(o.value("performance_area", false));
    lwSnow_->setChecked(o.value("snow", false));
  }
  semiBrittleBasis_->setText(display(in.value("semi_brittle_basis", json())));
  {  // lane colsize: read back
    const json c = in.value("column_size", json::object());
    columnRoute_->setCurrentIndex(c.value("route", std::string("notice")) == "actual_load" ? 1 : 0);
    columnAe_->setText(display(c.value("ae_m2", json())));
    columnAeSource_->setText(display(c.value("ae_source", json())));
    const bool own = c.contains("fc_n_mm2") && c.at("fc_n_mm2").is_number();
    const int row = columnFcRow_->findData(own ? QStringLiteral("own") : QString::fromStdString(c.value("fc_row", std::string())));
    columnFcRow_->setCurrentIndex(row < 0 ? 0 : row);
    columnFc_->setText(display(c.value("fc_n_mm2", json())));
    columnFcSource_->setText(display(c.value("fc_source", json())));
    const bool second = columnRoute_->currentIndex() == 1;
    for (QWidget* w : std::initializer_list<QWidget*>{columnAe_, columnAeSource_, columnFcRow_}) w->setEnabled(second);
    columnFc_->setEnabled(second && own);
    columnFcSource_->setEnabled(second && own);
    // What the 構造材料 give (the first item of the Fc list).
    doc::Document bare = *snapshot_;
    json without = json::parse(bare.settings().wallCalculation, nullptr, false);
    if (!without.is_object()) without = json::object();
    without["column_size"] = {{"route", "actual_load"}};
    bare.settings().wallCalculation = without.dump();
    const auto fromMaterials = doc::columnSizeRouteOf(bare);
    columnFcFromMaterials_->setText(fromMaterials.fcFromMaterials
                                        ? tr("構造材料の入力から：%1").arg(QString::fromStdString(fromMaterials.fcSource))
                                        : tr("構造材料の入力（柱・全般の樹種・等級）からは告示1452号の行が決まりません。行を選ぶか、自分の値を入れます"
                                             "（申請 › 構造・材料の入力 › 構造材料 の樹種を「すぎ」、等級を「無等級」のように入れると決まります）。"));
  }
  // Lane blankwalk1 (S24): the 柱の小径's Wd from the weights the model has, where the person gave none (or an older one of these): it
  // was worked out by hand from the lines below (and lighter than the notice asks, with the live load of the earthquake's row).
  QStringList wdRead;
  filling_ = false;
  refreshNow();  // the storeys' weights, of what stands here (the first time nothing is saved yet)
  filling_ = true;
  if (!report_.empty()) {
    const std::string shown = inputs();
    const json now = json::parse(shown);
    const auto wd = construction::columnWdOfReport(*snapshot_, shown, report_);
    for (int r = 0; r < floors_->rowCount() && r < static_cast<int>(wd.size()); ++r) {
      const json& f = now.at("floors").at(static_cast<std::size_t>(r));
      const bool own = f.contains("wd_n_m2") && f.at("wd_n_m2").is_number() && !construction::columnWdIsFromModel(f.value("wd_source", std::string()));
      const bool byWeight = f.contains("weight_kn") && f.at("weight_kn").is_number() && f.contains("area_m2") && f.at("area_m2").is_number();
      if (!wd[static_cast<std::size_t>(r)] || own || byWeight) continue;
      const auto& [value, from] = *wd[static_cast<std::size_t>(r)];
      if (f.contains("wd_n_m2") && f.at("wd_n_m2").is_number() && std::abs(f.at("wd_n_m2").get<double>() - value) < 0.5) continue;
      floors_->item(r, 16)->setText(QString::number(value, 'f', 0));
      floors_->item(r, 17)->setText(QString::fromStdString(from));
      wdRead << QString::fromStdString(f.value("name", std::string())) + QStringLiteral(" ") + QString::number(value, 'f', 0);
    }
  }
  filling_ = false;
  refreshNow();
  savedInputs_ = inputs();
  if (!wdRead.isEmpty())
    status_->setText(tr("柱の小径の Wd（N/m²）を、モデルの重さから入れました：%1（まだ保存していません）。確かめて「保存」を押します。").arg(wdRead.join(QStringLiteral("、"))) +
                     QStringLiteral("\n") + status_->text());
  read.removeDuplicates();
  if (fromModel)
    status_->setText((read.isEmpty() ? tr("階の行を作りました（まだ保存していません）。")
                                     : tr("階の行は、モデルから読んだ%1で埋めました（まだ保存していません）。").arg(read.join(QStringLiteral("・")))) +
                     (missing.isEmpty() ? QString() : tr("モデルから読めず空のままの欄：%1。").arg(missing.join(QStringLiteral("、")))) +
                     tr("確かめて、荷重・下屋などを足し、「保存」を押します。") + QStringLiteral("\n") + status_->text());
}
std::string WallQuantityDialog::inputs() const {
  json in = {{"height_m", numeric(height_->text(), tr("建物の高さ m"), "m")},
             {"wind_coefficient_cm_m2", numeric(wind_->text(), tr("風係数 cm/m²"))},
             {"co_designated", co_->currentIndex() == 0 ? json() : json(co_->currentIndex() == 2)},
             {"input_basis", basis_->text().toStdString()},
             {"table_snapshot", json::parse(table_)},
             {"floors", json::array()},
             {"walls", json::array()}};
  const json others = others_.empty() ? json{{"rest", json::object()}, {"column_size", json::object()}} : json::parse(others_);
  in.update(others.at("rest"));
  if (!frame_.empty()) in["frame"] = frame_;
  if (ratioRounding_->currentIndex() == 1) in["ratio_rounding"] = "round";  // lane sectab (the default floor is not written)
  in.erase("lw_options");  // lane lw1: written only when one is ticked
  if (lwRoundUp_->isChecked() || lwPerformanceArea_->isChecked() || lwSnow_->isChecked())
    in["lw_options"] = {{"round_up", lwRoundUp_->isChecked()}, {"performance_area", lwPerformanceArea_->isChecked()}, {"snow", lwSnow_->isChecked()}};
  // Lane colsize: the 柱の小径's way (nothing written for 第1項 with nothing else given).
  if (columnRoute_ && (columnRoute_->currentIndex() == 1 || !columnAe_->text().trimmed().isEmpty() || !others.at("column_size").empty())) {
    json c = others.at("column_size");
    c["route"] = columnRoute_->currentData().toString().toStdString();
    if (const auto ae = numeric(columnAe_->text(), tr("荷重負担面積 Ae m²")); !ae.is_null()) {
      c["ae_m2"] = ae;
      c["ae_source"] = columnAeSource_->text().trimmed().toStdString();
    }
    const QString row = columnFcRow_->currentData().toString();
    if (row == QStringLiteral("own")) {
      if (const auto fc = numeric(columnFc_->text(), tr("自分の値 Fc N/mm²")); !fc.is_null()) {
        c["fc_n_mm2"] = fc;
        c["fc_source"] = columnFcSource_->text().trimmed().toStdString();
      }
    } else if (!row.isEmpty()) {
      c["fc_row"] = row.toStdString();
    }
    in["column_size"] = c;
  }
  // docs/393: kept (they were lost when the screen saved the inputs again).
  if (semiBrittle_->isChecked()) {
    in["semi_brittle_checked"] = true;
    in["semi_brittle_basis"] = semiBrittleBasis_->text().trimmed().toStdString();
  }
  for (int r = 0; r < floors_->rowCount(); ++r) {
    json f = json::object();
    // docs/lanes/permit-gaps.md: start from the floor as it was read (keys not in the table stay).
    if (const auto* first = floors_->item(r, 0); first && first->data(Qt::UserRole).isValid()) {
      const json before = json::parse(first->data(Qt::UserRole).toString().toStdString(), nullptr, false);
      if (before.is_object()) f = before;
    }
    for (const auto* shown : {"plan", "lean_to_cm_m2", "lean_to_source", "lean_to_weight_kn", "lean_to_area_m2", "lw_cm_m2", "lw_source", "wd_n_m2", "wd_source",
                              "extra_kn", "extra_source", "snow_kn", "snow_source", "performance_extra_m2", "performance_extra_source"})
      f.erase(shown);
    f.update(json{{"id", cell(floors_, r, 0).toStdString()},
                  {"name", cell(floors_, r, 1).toStdString()},
                  {"area_m2", numeric(cell(floors_, r, 2), place(floors_, r, 2, tr("階の表")))},
                  {"weight_kn", numeric(cell(floors_, r, 3), place(floors_, r, 3, tr("階の表")))},
                  {"wind_x_m2", numeric(cell(floors_, r, 4), place(floors_, r, 4, tr("階の表")))},
                  {"wind_y_m2", numeric(cell(floors_, r, 5), place(floors_, r, 5, tr("階の表")))},
                  {"walls_complete", floors_->item(r, 6)->checkState() == Qt::Checked}});
    // The plan (for 四分割法) only when all four edges are entered.
    json edges[4];
    int given = 0;
    for (int k = 0; k < 4; ++k) {
      edges[k] = numeric(floors_->item(r, 7 + k) ? floors_->item(r, 7 + k)->text() : QString(), place(floors_, r, 7 + k, tr("階の表")), "mm");
      given += !edges[k].is_null();
    }
    if (given == 4) f["plan"] = {{"x", {edges[0], edges[1]}}, {"y", {edges[2], edges[3]}}};
    else if (given) throw std::runtime_error("平面の範囲は4つとも入力します（四分割法）");
    if (const auto leanTo = numeric(cell(floors_, r, 11), place(floors_, r, 11, tr("階の表"))); !leanTo.is_null()) {  // docs/393
      f["lean_to_cm_m2"] = leanTo;
      if (const auto from = cell(floors_, r, 24).trimmed(); !from.isEmpty()) f["lean_to_source"] = from.toStdString();
    }
    if (const auto weight = numeric(cell(floors_, r, 12), place(floors_, r, 12, tr("階の表"))); !weight.is_null()) f["lean_to_weight_kn"] = weight;
    if (const auto area = numeric(cell(floors_, r, 13), place(floors_, r, 13, tr("階の表"))); !area.is_null()) f["lean_to_area_m2"] = area;
    if (const auto lw = numeric(cell(floors_, r, 14), place(floors_, r, 14, tr("階の表"))); !lw.is_null()) {  // lane gridframe
      f["lw_cm_m2"] = lw;
      f["lw_source"] = cell(floors_, r, 15).trimmed().toStdString();
    }
    if (const auto wd = numeric(cell(floors_, r, 16), place(floors_, r, 16, tr("階の表"))); !wd.is_null()) {  // lane hfinish
      f["wd_n_m2"] = wd;
      f["wd_source"] = cell(floors_, r, 17).trimmed().toStdString();
    }
    {  // lane lw1
      int k = 18;
      for (const auto& [value, source] : {std::pair<const char*, const char*>{"extra_kn", "extra_source"}, {"snow_kn", "snow_source"},
                                          {"performance_extra_m2", "performance_extra_source"}}) {
        const json v = numeric(cell(floors_, r, k), place(floors_, r, k, tr("階の表")));
        if (!v.is_null()) {
          f[value] = v;
          f[source] = cell(floors_, r, k + 1).trimmed().toStdString();
        }
        k += 2;
      }
    }
    // Lane lw1: area_m2 / weight_kn left empty: the model's (not written as null).
    for (const auto* key : {"area_m2", "weight_kn"})
      if (f.contains(key) && f.at(key).is_null()) f.erase(key);
    in["floors"].push_back(f);
  }
  for (int r = 0; r < walls_->rowCount(); ++r) {
    const auto* combo = qobject_cast<QComboBox*>(walls_->cellWidget(r, 8));
    json w = {{"id", cell(walls_, r, 0).toStdString()},
              {"floor", cell(walls_, r, 1).toStdString()},
              {"direction", cell(walls_, r, 2).toStdString()},
              {"height_mm", numeric(cell(walls_, r, 7), place(walls_, r, 7, tr("壁の表")), "mm")},
              {"spec", combo->currentData().toString().toStdString()},
              {"verified", walls_->item(r, 9)->checkState() == Qt::Checked}};
    // Lane mcpaudit2: the wall's record of the 耐力壁 it was put in as, and its 面材's spec (while the spec is the one it is for).
    if (const auto before = walls_->item(r, 0)->data(Qt::UserRole + 1).toString(); !before.isEmpty()) {
      const json was = json::parse(before.toStdString());
      const bool sameSpec = was.value("spec", std::string()) == w.at("spec");
      const auto* second = qobject_cast<QComboBox*>(walls_->cellWidget(r, 12));
      const bool sameSecond = second && was.value("spec2", std::string()) == second->currentData().toString().toStdString();
      if (was.contains("bearing_wall")) w["bearing_wall"] = was.at("bearing_wall");
      if (was.contains("panel") && sameSpec) w["panel"] = was.at("panel");
      if (was.contains("panel2") && sameSpec && sameSecond) w["panel2"] = was.at("panel2");
    }
    if (const auto bay = numeric(cell(walls_, r, 10), place(walls_, r, 10, tr("壁の表")), "mm"); !bay.is_null()) w["bay_mm"] = bay;
    if (const auto* second = qobject_cast<QComboBox*>(walls_->cellWidget(r, 12)); second && !second->currentData().toString().isEmpty())
      w["spec2"] = second->currentData().toString().toStdString();  // docs/lanes/smallfix3.md
    if (const auto semi = walls_->item(r, 11) ? walls_->item(r, 11)->data(Qt::UserRole).toString() : QString(); !semi.isEmpty())
      w["semi"] = json::parse(semi.toStdString());  // docs/393
    const auto reference = walls_->item(r, 0)->data(Qt::UserRole).toString();
    if (!reference.isEmpty()) {
      const auto ref = json::parse(reference.toStdString());
      for (const auto* key : {"grid", "start_axes", "end_axes"}) w[key] = ref.at(key);
    } else {
      for (int c : {3, 5}) {
        if (!cell(walls_, r, c).isEmpty() && !cell(walls_, r, c + 1).isEmpty())
          w[c == 3 ? "start" : "end"] = {numeric(cell(walls_, r, c), place(walls_, r, c, tr("壁の表")), "mm"), numeric(cell(walls_, r, c + 1), place(walls_, r, c + 1, tr("壁の表")), "mm")};
      }
    }
    in["walls"].push_back(w);
  }
  return in.dump();
}
void WallQuantityDialog::changed() {
  if (filling_) return;
  report_.clear();
  results_->setRowCount(0);
      if (quarter_) quarter_->setRowCount(0);
  status_->setText(tr("再計算中（入力は未保存）…"));
  debounce_->start();
}
namespace {
Meaning meaningOfRow(const json& row) {
  const auto& status = row.at("status");
  return status == "pass" ? Meaning::Good : status == "fail" ? Meaning::Bad : construction::wallRowToConfirm(row) ? Meaning::Attention : Meaning::Unrated;
}
}  // namespace
void WallQuantityDialog::refreshNow() {
  debounce_->stop();
  report_.clear();
  results_->setRowCount(0);
      if (quarter_) quarter_->setRowCount(0);
  verdict_->hide();
  if (window_->modeler().history().revision() != revision_) {
    status_->setText(tr("モデルが変わりました。「モデルから読み直す」を押します。"));
    return;
  }
  try {
    const auto result =
        construction::checkWallQuantity(*snapshot_, json{{"inputs", json::parse(inputs())}}.dump());
    if (!result) throw std::runtime_error(result.error());
    auto report = json::parse(*result);
    report["revision"] = revision_;
    report_ = report.dump();
    notice_->setPlainText(display(report.at("notice")) + QStringLiteral("\n") +
                          tr("四分割法の根拠: %1（%2）")
                              .arg(display(report.at("quarter_balance_basis").at("source")),
                                   display(report.at("quarter_balance_basis").at("note"))));
    const std::string off = construction::wallsOffNote(report);  // lane wallmove1: before all the rest
    fitWalls_->setVisible(!off.empty());
    if (!off.empty()) notice_->setPlainText(QString::fromStdString(off) + QStringLiteral("\n") + notice_->toPlainText());
    const auto& quarter = report.at("quarter_balance");
    quarter_->setRowCount(quarter.size());
    int q = 0;
    for (const auto& row : quarter) {
      quarter_->setItem(q, 0, new QTableWidgetItem(display(row.at("floor"))));
      quarter_->setItem(q, 1, new QTableWidgetItem(display(row.at("direction"))));
      for (int side = 0; side < 2; ++side) {
        QString text = tr("未評価");
        if (row.at("strips").size() == 2 && row.at("strips")[side].at("ratio").is_number()) {
          const double v = row.at("strips")[side].at("ratio").get<double>();
          text = QString::fromStdString(besideLimit(v, 1, 2, v < 1 - 1e-10));  // lane wallsafe1
        }
        quarter_->setItem(q, 2 + side, new QTableWidgetItem(text));
      }
      quarter_->setItem(q, 4, new QTableWidgetItem(row.at("wall_ratio").is_number()
                                                       ? QString::fromStdString(besideLimit(row.at("wall_ratio").get<double>(), 0.5, 2, row.at("status") == "fail"))
                                                       : tr("未評価")));
      QString verdict = row.at("status") == "pass"   ? tr("つり合いを満たす（四分割法のみ）")
                        : row.at("status") == "fail" ? tr("不適合（配置のつり合い）")
                        : construction::wallRowToConfirm(row) ? tr("要確認")  // lane wallpart1
                                                     : tr("未評価");
      if (row.contains("uncounted_walls")) verdict += " " + display(row.at("uncounted_walls").at("text"));
      if (const std::string off = construction::panelContactNote(report, row.value("floor", std::string()), row.value("direction", std::string()), true); !off.empty())
        verdict += " " + QString::fromStdString(off);  // lane outerface1
      auto* judged = new QTableWidgetItem(verdict + " " + reasons(row.at("reasons")));
      showMeaning(judged, meaningOfRow(row));
      quarter_->setItem(q++, 5, judged);
    }
    results_->setRowCount(report.at("rows").size());
    int r = 0;
    for (const auto& row : report.at("rows")) {
      int c = 0;
      for (const auto* key : {"floor", "direction", "existing_m", "earthquake_m", "wind_m", "required_m"}) {
        const auto v = row.value(key, json());
        results_->setItem(r, c++,
                          new QTableWidgetItem(v.is_null()     ? tr("未評価")
                                               : v.is_number() ? QString::number(v.get<double>(), 'f', 3)
                                                               : display(v)));
      }
      QString status = row.at("status") == "pass"   ? tr("必要以上（壁量比較のみ）")
                       : row.at("status") == "fail" ? tr("不適合（壁量不足）")
                       : construction::wallRowToConfirm(row) ? tr("要確認")  // lane wallpart1
                                                    : tr("未評価");
      status += " " + reasons(row.at("reasons"));
      if (row.contains("uncounted_walls")) status += " " + display(row.at("uncounted_walls").at("text"));
      for (const auto& w : report.at("walls"))
        if (!row.contains("walls_left_out") &&  // lane wallpart1: named in the row's own reasons
            w.at("floor") == row.at("floor") && w.at("direction") == row.at("direction") && !w.at("reasons").empty())
          status += " " + display(w.at("id")) + ": " + reasons(w.at("reasons"));
      if (const std::string bare = construction::panelContactNote(report, row.value("floor", std::string()), row.value("direction", std::string())); !bare.empty())
        status += QStringLiteral(" ") + QString::fromStdString(bare);  // lane outerface1
      for (const auto& notice : report.at("brace_notices"))  // lane gable1
        if (notice.at("floor") == row.at("floor") && notice.at("direction") == row.at("direction")) status += QStringLiteral(" ") + display(notice.at("text"));
      auto* judged = new QTableWidgetItem(status);
      showMeaning(judged, meaningOfRow(row));
      results_->setItem(r++, c, judged);
    }
    bool loadsMissing = false;  // lane blankwalk1 (S18): said here, given in another window: a way to it
    {  // lane lw1: where each storey's Lw came from, with its lines, or what it is missing
      QString text;
      for (const auto& row : report.at("rows")) {
        if (row.value("direction", std::string()) != "X") continue;
        const std::string route = row.value("lw_route", std::string());
        text += QStringLiteral("■ ") + display(row.value("name", json())) + QStringLiteral("：") +
                (route == "given_lw"       ? tr("入れた Lw を使いました（入力の値が先）")
                 : route == "given_weight" ? tr("入れた Σwi（累積荷重 kN）から計算しました（入力の値が先）")
                 : route == "model"        ? tr("モデルの荷重から計算しました")
                                           : tr("未評価（Lw が出ません）")) +
                QStringLiteral("\n");
        if (route == "given_lw") text += display(row.value("lw_basis", json())) + QStringLiteral("\n");
        for (const auto& l : row.value("lw_lines", json::array())) text += QStringLiteral("　") + display(l) + QStringLiteral("\n");
        const json m = row.value("lw_model", json::object());
        if (route != "model" && m.value("status", std::string()) == "ok")
          text += tr("　参考：モデルの荷重からは Lw = %1 cm/m²（Σwi %2 kN）")
                      .arg(m.at("lw_cm_m2").get<double>(), 0, 'f', 2)
                      .arg(m.at("sum_kn").get<double>(), 0, 'f', 1) +
                  QStringLiteral("\n");
        for (const auto& x : m.value("missing", json::array())) {
          text += tr("　モデルの荷重に足りない物：") + display(x) + QStringLiteral("\n");
          loadsMissing = true;
        }
        const json w = row.value("seismic_weight", json::object());
        if (route == "model" || route == "none")  // lane gable2
          for (const auto& x : w.value("undrawn_walls", json::array())) text += QStringLiteral("　") + display(x) + QStringLiteral("\n");
        if (w.contains("reading") && route == "model") text += QStringLiteral("　") + display(w.at("reading")) + QStringLiteral("\n");
        if (w.contains("not_included") && route == "model") text += QStringLiteral("　") + display(w.at("not_included")) + QStringLiteral("\n");
      }
      lwBasis_->setPlainText(withoutAiWords(text));
      loads_->setVisible(loadsMissing);
    }
    showColumns();  // lane colsize
    fitResults();
    {  // lane uiwin5
      const auto line = [&](const QString& name, const char* target, const json& rows) {
        QStringList said;
        for (const auto& row : rows) {
          const Meaning meaning = meaningOfRow(row);
          const QString word = meaning == Meaning::Good ? tr("足りる") : meaning == Meaning::Bad ? tr("足りない") : meaning == Meaning::Attention ? tr("要確認") : tr("未評価");
          said << tr("%1 %2").arg(display(row.at("name"))).arg(display(row.at("direction"))).toHtmlEscaped() + QStringLiteral(" ") + meaningSpan(meaning, marked(meaning, word), meaning == Meaning::Bad);
        }
        return said.isEmpty() ? QString() : QStringLiteral("<a href='%1'>%2</a>：%3").arg(QLatin1String(target), name, said.join(QStringLiteral("　")));
      };
      const QStringList lines{line(tr("壁量"), "results", report.at("rows")), line(tr("四分割"), "quarter", quarter)};
      verdict_->setText(lines.filter(QStringLiteral("<")).join(QStringLiteral("　　")));
      verdict_->setVisible(!verdict_->text().isEmpty());
    }
    status_->setText(
        tr("開いた時のモデルと、ここの入力での比較です。「保存」でモデルに入り、ファイルの保存・元に戻す・架構チェックに"
           "効きます。"));
  } catch (const std::exception& e) {
    status_->setText(refusal(QString::fromUtf8(e.what())));
  }
}
// Lane colsize: the columns' required sizes with the inputs being edited (only while the tab is shown: it takes off the frame).
void WallQuantityDialog::showColumns() {
  if (!columnResults_ || !tabs_ || tabs_->currentWidget() != columnPage_ || !snapshot_) return;
  columnResults_->setRowCount(0);
  try {
    doc::Document edited = *snapshot_;
    edited.settings().wallCalculation = construction::normalizeWallInputs(inputs());
    const auto rows = doc::columnRows(edited);
    columnResults_->setRowCount(static_cast<int>(rows.size()));
    int r = 0;
    for (const auto& c : rows) {
      const bool unread = !c.wdNm2 && !c.wdMissing.empty();  // lane lawaudit3
      const QStringList cells = {
          c.storey > 0 ? tr("%1階").arg(c.storey) : QString(), QString::fromStdString(c.role),
          QStringLiteral("%1×%2").arg(c.widthMm, 0, 'f', 0).arg(c.depthMm, 0, 'f', 0), QString::number(c.distanceMm, 'f', 0),
          c.wdNm2 ? QString::number(*c.wdNm2, 'f', 0) : unread ? tr("未評価") : tr("未入力"), c.requiredMm ? QString::number(*c.requiredMm, 'f', 1) : unread ? tr("未評価") : tr("未入力"),
          !c.requiredMm ? (unread ? tr("未評価") : tr("未入力")) : std::min(c.widthMm, c.depthMm) + 1e-9 >= *c.requiredMm ? tr("規定内") : tr("規定外")};
      for (int k = 0; k < cells.size(); ++k) columnResults_->setItem(r, k, new QTableWidgetItem(cells[k]));
      // Lane lawaudit3: how the Wd was made (which live load is for what), or why there is none.
      columnResults_->item(r, 4)->setToolTip(QString::fromStdString(unread ? c.wdMissing : c.wdSource.empty() ? c.wdBasis : c.wdSource));
      showMeaning(columnResults_->item(r, 6), cells[6] == tr("規定内") ? Meaning::Good : cells[6] == tr("規定外") ? Meaning::Bad : Meaning::Attention);  // lane uiwin5
      ++r;
    }
  } catch (const std::exception&) {
    // The status line says what is wrong with the inputs.
  }
}
void WallQuantityDialog::fitResults() {
  for (QTableWidget* t : {results_, quarter_}) {
    if (!t) continue;
    // The header, every row, and room for the sideways bar (the reasons are long): nothing scrolls up and down.
    int h = t->horizontalHeader()->sizeHint().height() + 2 * t->frameWidth() + t->horizontalScrollBar()->sizeHint().height();
    for (int r = 0; r < t->rowCount(); ++r) h += t->rowHeight(r);
    t->setFixedHeight(h + (t->rowCount() ? 0 : t->verticalHeader()->defaultSectionSize()));
  }
}

void WallQuantityDialog::reject() {
  // Lane bugfix3 (docs/lanes/bugfix3.md, review 2): inputs() throws on a cell it cannot read (「2730a」); an exception out
  // of reject() leaves the event loop and ends the program, with the unsaved model. A table that cannot be read is a table
  // that was changed: ask the same way (「保存して閉じる」 then says why it cannot be saved, 「保存しないで閉じる」 closes).
  bool changed = false;
  try {
    changed = inputs() != savedInputs_;
  } catch (const std::exception&) {
    changed = true;
  }
  if (changed) {
    QMessageBox ask(QMessageBox::Question, tr("木造の壁量"), tr("変えた入力をモデルに保存していません。保存しますか？"),
                    QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel, this);
    ask.setObjectName(QStringLiteral("wallQuantityUnsaved"));
    ask.button(QMessageBox::Save)->setText(tr("保存して閉じる"));
    ask.button(QMessageBox::Discard)->setText(tr("保存しないで閉じる"));
    ask.button(QMessageBox::Cancel)->setText(tr("戻る"));
    ask.setDefaultButton(QMessageBox::Cancel);
    const int answer = ask.exec();
    if (answer == QMessageBox::Cancel) return;
    if (answer == QMessageBox::Save) {
      const auto s = applyInputs();
      if (!s) {
        status_->setText(refusal(QString::fromStdString(s.message())));
        return;
      }
    }
  }
  QDialog::reject();
}

Status WallQuantityDialog::applyInputs() {
  refreshNow();
  if (report_.empty()) return Status::failure(status_->text().toStdString());
  const auto result = window_->modeler().setWallCalculation(inputs());
  if (result) {
    reload();
    status_->setText(tr("壁量の入力・係数表をモデルに保存しました（元に戻せます）。") +
                     (basis_->text().trimmed().isEmpty() ? tr("「荷重・面積・区域の入力根拠」が空なので、壁量の判定はまだ出ません。") : QString()));
  }
  return result;
}
Status WallQuantityDialog::exportCsv(const QString& path) {
  refreshNow();
  if (report_.empty()) return Status::failure(status_->text().toStdString());
  const auto bytes = construction::wallQuantityCsv(report_);
  QSaveFile file(path);
  if (!file.open(QIODevice::WriteOnly) ||
      file.write(bytes.data(), static_cast<qint64>(bytes.size())) != static_cast<qint64>(bytes.size()) ||
      !file.commit())
    return Status::failure(file.errorString().toStdString());
  return Status::success();
}
}  // namespace sbr::app
