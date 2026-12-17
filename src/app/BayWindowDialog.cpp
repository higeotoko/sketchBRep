// Lane baywindow (docs/lanes/baywindow.md, docs/428 §4 の 5): 出窓にする on the screen. A window opening picked in the
// properties (its row's 「この窓を出窓にする...」), or a bay window picked (「出窓を直す...」), opens this window: its shape,
// how far it stands out, its walls, roof, what is under it, its windows and the room's ceiling. While the values change
// it says how the bay would count (住指発第115号 1(10) イ・ロ・ハ, 神奈川県取扱基準 1-2-10). OK runs doc::makeBayWindow /
// doc::changeBayWindow (one undo step) and says how it counts.
#include "NumberFields.h"  // lane persona1b (G-06)
#include "MainWindow.h"
#include "Messages.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QVBoxLayout>

#include <cmath>
#include <nlohmann/json.hpp>

#include "sbr/doc/BayWindow.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/Modeler.h"

namespace sbr::app {
namespace {
using json = nlohmann::json;

QDoubleSpinBox* lengthBox(double value, double low, double high, QWidget* parent) {
  auto* s = new NumberSpinBox(NumberSpinBox::Kind::Plain, parent);
  s->setDecimals(0);
  s->setRange(low, high);
  s->setSingleStep(10);
  s->setSuffix(QStringLiteral(" mm"));
  s->setValue(value);
  return s;
}
}  // namespace

void MainWindow::showBayWindowDialog(const doc::ObjectId& id, int openingIndex) {
  const doc::Document& document = modeler_.document();
  const doc::Object* object = document.find(id);
  if (!object) {
    reportError(tr("出窓を付ける壁が見つかりません"));
    return;
  }
  const std::optional<doc::BayWindowInfo> current = doc::bayWindowOf(document, *object);
  doc::BayWindowSpec base;
  if (current) {
    base = current->spec;
  } else {
    const auto kind = object->attributes.find("kind");
    if (kind == object->attributes.end() || kind->second != "wall" || openingIndex < 1) {
      reportError(tr("窓（開口）を選んでから「出窓にする」を押してください（平面で窓をクリックするか壁を選び、プロパティの開口の行の「この窓に付ける ▾」から）"));
      return;
    }
    base.host = id;
    base.opening = std::to_string(openingIndex);
  }
  const auto openings = doc::Modeler::openingsIn(document, base.host);
  double openingWidth = 1650.0, openingHeight = 1100.0, sill = 800.0;
  bool found = false;
  if (openings)
    for (const auto& o : *openings)
      if (o.id == base.opening || std::to_string(o.index) == base.opening) {
        openingWidth = o.width;
        openingHeight = o.height;
        sill = o.sill;
        found = true;
      }
  if (!found && !current) {
    reportError(tr("その開口が壁にありません"));
    return;
  }

  QDialog dialog(this);
  dialog.setObjectName(QStringLiteral("bayWindowDialog"));
  dialog.setWindowTitle(current ? tr("出窓を直す") : tr("出窓にする"));
  auto* layout = new QVBoxLayout(&dialog);
  auto* head = new QLabel(
      (current ? tr("この窓の出窓（台・袖・前面・屋根）を直します。") : tr("この窓の外に出窓（台・袖・前面・屋根）を付けます。")) +
      tr("壁の開口（幅 %1 × 高さ %2、下端は壁の足元から %3）はそのまま出窓の奥の穴になり、"
         "建具（記号・製品・採光）は出窓の前面に描きます。台の高さ・窓の大きさを変える時は、先に開口を直します。"
         "床面積に入れない条件：台の上面が床から 30 cm 以上、外壁面からの出が 50 cm 未満、見付け面積の 1/2 以上が窓"
         "（住指発第115号 1(10)、神奈川県建築基準法取扱基準 1-2-10）。Ctrl+Z 1 回で戻せます。")
          .arg(openingWidth, 0, 'f', 0)
          .arg(openingHeight, 0, 'f', 0)
          .arg(sill, 0, 'f', 0),
      &dialog);
  head->setWordWrap(true);
  layout->addWidget(head);
  auto* form = new QFormLayout;
  auto* shape = new QComboBox(&dialog);
  shape->setObjectName(QStringLiteral("bayShape"));
  shape->addItem(tr("箱（袖が直角）"), QStringLiteral("box"));
  shape->addItem(tr("台形（袖が斜め）"), QStringLiteral("trapezoid"));
  shape->addItem(tr("三角（2 面が先で合う）"), QStringLiteral("triangle"));
  shape->setCurrentIndex(std::max(0, shape->findData(QString::fromStdString(base.shape))));
  form->addRow(tr("袖の形"), shape);
  auto* depth = lengthBox(base.depth, 100, 1500, &dialog);
  depth->setObjectName(QStringLiteral("bayDepth"));
  depth->setToolTip(tr("壁の外面から、出窓の一番外の面まで（50 cm 以上で床面積に入ります）"));
  form->addRow(tr("外壁面からの出 d"), depth);
  auto* inset = lengthBox(base.inset, 0, 3000, &dialog);
  inset->setObjectName(QStringLiteral("bayInset"));
  inset->setSpecialValueText(tr("自動（出と同じ＝45°）"));
  form->addRow(tr("台形の袖の入り（壁に沿って）"), inset);
  auto* thickness = lengthBox(base.thickness, 30, 300, &dialog);
  thickness->setObjectName(QStringLiteral("bayThickness"));
  form->addRow(tr("出窓の壁の厚さ"), thickness);
  auto* baseThickness = lengthBox(base.baseThickness, 20, 500, &dialog);
  baseThickness->setObjectName(QStringLiteral("bayBaseThickness"));
  form->addRow(tr("台の厚さ"), baseThickness);
  auto* under = new QComboBox(&dialog);
  under->setObjectName(QStringLiteral("bayUnder"));
  under->addItem(tr("なし（台の下は外気）"), QStringLiteral("open"));
  under->addItem(tr("地袋を設ける（床面積に入ります）"), QStringLiteral("storage"));
  under->setCurrentIndex(std::max(0, under->findData(QString::fromStdString(base.under))));
  form->addRow(tr("台の下"), under);
  auto* roof = new QComboBox(&dialog);
  roof->setObjectName(QStringLiteral("bayRoof"));
  roof->addItem(tr("下屋（出窓だけの片流れの屋根）"), QStringLiteral("lean_to"));
  roof->addItem(tr("板（水平の屋根・庇）"), QStringLiteral("flat"));
  roof->addItem(tr("建物の屋根・軒と一体（下屋でない：床面積に入ります）"), QStringLiteral("integrated"));
  roof->setCurrentIndex(std::max(0, roof->findData(QString::fromStdString(base.roof))));
  form->addRow(tr("上（屋根）"), roof);
  auto* ceilingAbove = lengthBox(base.ceilingAbove, 0, 1500, &dialog);
  ceilingAbove->setObjectName(QStringLiteral("bayCeilingAbove"));
  ceilingAbove->setToolTip(tr("出窓の天井を、開口の上端からどれだけ上げるか（室の天井以上になると床面積に入ります）"));
  form->addRow(tr("出窓の天井（開口の上端から）"), ceilingAbove);
  auto* roomCeiling = lengthBox(base.roomCeiling.value_or(0.0), 0, 10000, &dialog);
  roomCeiling->setObjectName(QStringLiteral("bayRoomCeiling"));
  roomCeiling->setSpecialValueText(tr("自動（室の仕上げの天井高）"));
  roomCeiling->setToolTip(tr("室の床から天井まで。0 の時は、この窓のある室の天井高（室の仕上げ）を使います"));
  form->addRow(tr("室の天井高"), roomCeiling);
  auto* front = new QCheckBox(tr("前面に窓（箱・台形）"), &dialog);
  front->setObjectName(QStringLiteral("bayFront"));
  front->setChecked(base.front.window);
  form->addRow(tr("窓"), front);
  auto* sides = new QComboBox(&dialog);
  sides->setObjectName(QStringLiteral("baySides"));
  sides->addItem(tr("自動（箱：壁、台形・三角：窓）"), QStringLiteral("auto"));
  sides->addItem(tr("両袖とも窓"), QStringLiteral("both"));
  sides->addItem(tr("左の袖だけ窓（外から見て）"), QStringLiteral("left"));
  sides->addItem(tr("右の袖だけ窓（外から見て）"), QStringLiteral("right"));
  sides->addItem(tr("両袖とも壁"), QStringLiteral("none"));
  sides->setCurrentIndex(!base.sidesGiven ? 0 : base.left.window && base.right.window ? 1 : base.left.window ? 2 : base.right.window ? 3 : 4);
  form->addRow(tr("袖の窓"), sides);
  auto* frontHeight = lengthBox(base.front.height, 0, 5000, &dialog);
  frontHeight->setObjectName(QStringLiteral("bayFrontHeight"));
  frontHeight->setSpecialValueText(tr("自動（台の上面から天井まで）"));
  form->addRow(tr("前面の窓の高さ"), frontHeight);
  auto* shelf = lengthBox(base.shelf, 0, 5000, &dialog);
  shelf->setObjectName(QStringLiteral("bayShelf"));
  shelf->setSpecialValueText(tr("なし"));
  shelf->setToolTip(tr("出窓の中に独立した棚等（物を置く部分）がある時、その幅。その部分だけ床面積に入ります"));
  form->addRow(tr("棚等の独立した部分の幅"), shelf);
  auto* shelfSide = new QComboBox(&dialog);
  shelfSide->setObjectName(QStringLiteral("bayShelfSide"));
  shelfSide->addItem(tr("左（外から見て）"), QStringLiteral("left"));
  shelfSide->addItem(tr("右（外から見て）"), QStringLiteral("right"));
  shelfSide->setCurrentIndex(base.shelfSide == "right" ? 1 : 0);
  form->addRow(tr("棚等の側"), shelfSide);
  layout->addLayout(form);
  auto* verdict = new QLabel(&dialog);
  verdict->setObjectName(QStringLiteral("bayVerdict"));
  verdict->setWordWrap(true);
  layout->addWidget(verdict);

  const auto args = [&] {
    json a{{"shape", shape->currentData().toString().toStdString()}, {"depth", depth->value()}, {"inset", inset->value()},
           {"thickness", thickness->value()}, {"base_thickness", baseThickness->value()},
           {"under", under->currentData().toString().toStdString()}, {"roof", roof->currentData().toString().toStdString()},
           {"ceiling_above", ceilingAbove->value()},
           {"shelf", {{"width", shelf->value()}, {"side", shelfSide->currentData().toString().toStdString()}}},
           {"front", {{"window", front->isChecked()}, {"height", frontHeight->value()}}}};
    if (roomCeiling->value() > 0) a["room_ceiling"] = roomCeiling->value();
    else a["room_ceiling"] = nullptr;
    const QString s = sides->currentData().toString();
    if (s == QStringLiteral("auto")) {
      a["sides_given"] = false;
    } else {
      a["left"] = {{"window", s == QStringLiteral("both") || s == QStringLiteral("left")}};
      a["right"] = {{"window", s == QStringLiteral("both") || s == QStringLiteral("right")}};
    }
    return a;
  };
  // What the three conditions give with the values as they are (the same numbers the area table works out after OK).
  const auto follow = [&] {
    inset->setEnabled(shape->currentData().toString() == QStringLiteral("trapezoid"));
    front->setEnabled(shape->currentData().toString() != QStringLiteral("triangle"));
    frontHeight->setEnabled(front->isEnabled() && front->isChecked());
    shelfSide->setEnabled(shelf->value() > 0);
    QStringList lines;
    lines << (sill >= 300.0 - 1e-6 ? tr("イ　台の上面は床から %1（30 cm 以上）").arg(sill, 0, 'f', 0)
                                   : tr("イ　台の上面は床から %1：30 cm 未満なので床面積に入ります").arg(sill, 0, 'f', 0));
    lines << (depth->value() < 500.0 - 1e-6 ? tr("ロ　出 %1（50 cm 未満）").arg(depth->value(), 0, 'f', 0)
                                            : tr("ロ　出 %1：50 cm 以上なので床面積に入ります").arg(depth->value(), 0, 'f', 0));
    lines << tr("ハ（見付けの 1/2 以上が窓）と天井・屋根・地袋・棚の判定は、付けた後に数字つきで出ます。");
    verdict->setText(lines.join(QLatin1Char('\n')));
  };
  for (QComboBox* box : {shape, under, roof, sides, shelfSide}) connect(box, &QComboBox::currentIndexChanged, &dialog, follow);
  for (QDoubleSpinBox* box : {depth, shelf}) connect(box, &QDoubleSpinBox::valueChanged, &dialog, follow);
  connect(front, &QCheckBox::toggled, &dialog, follow);
  follow();
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
  buttons->button(QDialogButtonBox::Ok)->setText(current ? tr("作り直す") : tr("出窓にする"));
  layout->addWidget(buttons);
  connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
  connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
  if (dialog.exec() != QDialog::Accepted) return;

  const auto spec = doc::bayWindowSpecFromJson(args().dump(), base);
  const auto done = !spec ? Result<doc::ObjectId>::failure(spec.error())
                          : current ? doc::changeBayWindow(modeler_, id, *spec) : doc::makeBayWindow(modeler_, *spec);
  if (!done) {
    reportError(tr("出窓を付けられません: %1").arg(userMessage(QString::fromStdString(done.error()))));
    refreshPanels();
    return;
  }
  setSelection({*done});
  QStringList lines;
  const json all = json::parse(doc::bayWindowsJson(modeler_.document()), nullptr, false);
  for (const json& b : all.value("bay_windows", json::array())) {
    if (b.value("id", std::string()) != *done) continue;
    const json j = b.value("judgement", json::object());
    lines << tr("%1：%2").arg(QString::fromStdString(b.value("name", std::string())), QString::fromStdString(j.value("state", std::string())));
    lines << QString::fromStdString(j.value("text", std::string()));
    for (const auto& l : b.value("look_at", json::array())) lines << tr("見る事：") + QString::fromStdString(l.get<std::string>());
  }
  setStatus((current ? tr("出窓を作り直しました") : tr("出窓を付けました")) + tr("（Ctrl+Z で戻せます）"));
  refreshPanels();
  QMessageBox box(QMessageBox::Information, dialog.windowTitle(), lines.join(QLatin1Char('\n')), QMessageBox::Ok, this);
  box.setObjectName(QStringLiteral("bayWindowResult"));
  box.exec();
}

}  // namespace sbr::app
