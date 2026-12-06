// Lane porch (docs/lanes/porch.md, docs/428 §4 の 6・8): ポーチを付ける / 段を付ける on the screen. A door picked in the
// properties (its row's 「この扉にポーチを付ける...」 or 「この扉の外に段を付ける...」), or a porch picked (「ポーチを直す...」),
// opens this window: its kind, sizes, height, steps, posts and wing walls, enclosure and the canopy over it. OK runs
// doc::makePorch / doc::changePorch (one undo step; a canopy asked for is made in the same step) and says how it counts
// (floor area and building area, with their sources).
#include "MainWindow.h"
#include "Messages.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QSpinBox>
#include <QVBoxLayout>

#include <cmath>
#include <nlohmann/json.hpp>

#include "sbr/doc/Document.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Porch.h"

namespace sbr::app {
namespace {
using json = nlohmann::json;

QDoubleSpinBox* lengthBox(double value, double low, double high, QWidget* parent) {
  auto* s = new QDoubleSpinBox(parent);
  s->setDecimals(0);
  s->setRange(low, high);
  s->setSingleStep(10);
  s->setSuffix(QStringLiteral(" mm"));
  s->setValue(value);
  return s;
}
}  // namespace

void MainWindow::showPorchDialog(const doc::ObjectId& id, int openingIndex, const QString& type) {
  const doc::Document& document = modeler_.document();
  const doc::Object* object = document.find(id);
  if (!object) {
    reportError(tr("ポーチを付ける扉の壁が見つかりません"));
    return;
  }
  std::optional<doc::PorchInfo> current = doc::porchOf(document, *object);
  doc::PorchSpec base;
  if (current) {
    base = current->spec;
  } else {
    const auto kind = object->attributes.find("kind");
    if (kind == object->attributes.end() || kind->second != "wall" || openingIndex < 1) {
      reportError(tr("扉（開口）を選んでから「ポーチを付ける」を押してください（壁を選び、プロパティの開口の行から）"));
      return;
    }
    base.host = id;
    base.opening = std::to_string(openingIndex);
    base.type = type.isEmpty() ? std::string("canopy") : type.toStdString();
  }
  const auto doors = doc::Modeler::openingsIn(document, base.host);
  double doorWidth = 800.0;
  std::size_t doorIndex = 0;
  if (doors)
    for (const auto& d : *doors)
      if (d.id == base.opening || std::to_string(d.index) == base.opening) {
        doorWidth = d.width;
        doorIndex = d.index;
      }

  QDialog dialog(this);
  dialog.setObjectName(QStringLiteral("porchDialog"));
  const bool ground0 = base.type == "ground";
  dialog.setWindowTitle(current ? tr("ポーチを直す") : ground0 ? tr("段を付ける") : tr("ポーチを付ける"));
  auto* layout = new QVBoxLayout(&dialog);
  auto* head = new QLabel(tr("扉の前に、ポーチ（土間・タイルの床と段）または地面の段を置きます。床は地面（GL）から上端まで、段は前に並びます。"
                             "寸法は描くための値で、法令の値ではありません。床面積・建築面積の扱いは OK の後に出ます。Ctrl+Z 1 回で戻せます。"),
                          &dialog);
  head->setWordWrap(true);
  layout->addWidget(head);
  auto* form = new QFormLayout;
  auto* kind = new QComboBox(&dialog);
  kind->setObjectName(QStringLiteral("porchType"));
  kind->addItem(tr("ひさし型（庇の下、または屋根なし）"), QStringLiteral("canopy"));
  kind->addItem(tr("寄り付き型（外壁の凹みの中）"), QStringLiteral("recessed"));
  kind->addItem(tr("地面の段（勝手口の段・屋根の無いテラス）"), QStringLiteral("ground"));
  kind->setCurrentIndex(std::max(0, kind->findData(QString::fromStdString(base.type))));
  form->addRow(tr("種類"), kind);
  auto* width = lengthBox(base.width > 0 ? base.width : doorWidth + (ground0 ? 200.0 : 600.0), 300, 10000, &dialog);
  width->setObjectName(QStringLiteral("porchWidth"));
  form->addRow(tr("幅（壁に沿って）"), width);
  auto* depth = lengthBox(base.depth > 0 ? base.depth : ground0 ? 600.0 : 910.0, 200, 5000, &dialog);
  depth->setObjectName(QStringLiteral("porchDepth"));
  form->addRow(tr("奥行（壁の面から）"), depth);
  auto* shift = lengthBox(base.shift, -5000, 5000, &dialog);
  shift->setObjectName(QStringLiteral("porchShift"));
  shift->setToolTip(tr("扉の中心からのずれ（外から見て右が＋）"));
  form->addRow(tr("扉の中心からのずれ"), shift);
  auto* autoTop = new QCheckBox(tr("自動（扉の奥の土間に合わせる。土間が無ければ扉の下端 −180。地面の段は扉の下端から 1 段下）"), &dialog);
  autoTop->setObjectName(QStringLiteral("porchTopAuto"));
  const double groundZ = current ? current->groundZ : 0.0;
  auto* top = lengthBox(current ? current->topZ - current->groundZ : 420.0, 0, 2000, &dialog);
  top->setObjectName(QStringLiteral("porchTop"));
  top->setToolTip(tr("GL からポーチの床の上端まで"));
  autoTop->setChecked(!current);
  top->setEnabled(current.has_value());
  connect(autoTop, &QCheckBox::toggled, top, [top](bool on) { top->setEnabled(!on); });
  form->addRow(tr("床の高さ"), autoTop);
  form->addRow(tr("（GL から）"), top);
  auto* steps = new QSpinBox(&dialog);
  steps->setObjectName(QStringLiteral("porchSteps"));
  steps->setRange(-1, 12);
  steps->setSpecialValueText(tr("自動（蹴上 180 以下）"));
  steps->setValue(current ? current->spec.steps : -1);
  form->addRow(tr("前の段の数"), steps);
  auto* tread = lengthBox(base.tread, 150, 1000, &dialog);
  tread->setObjectName(QStringLiteral("porchTread"));
  form->addRow(tr("踏面"), tread);
  auto* posts = new QComboBox(&dialog);
  posts->setObjectName(QStringLiteral("porchPosts"));
  posts->addItem(tr("なし"), QStringLiteral("none"));
  posts->addItem(tr("前の両角に柱"), QStringLiteral("front_corners"));
  bool hasPosts = false, wallLeft = false, wallRight = false;
  for (const auto& p : base.posts) {
    if (!p.wall) hasPosts = true;
    else (p.along < 0 ? wallLeft : wallRight) = true;
  }
  if (hasPosts) posts->addItem(tr("今のまま（%1 本）").arg(std::count_if(base.posts.begin(), base.posts.end(), [](const auto& p) { return !p.wall; })),
                               QStringLiteral("keep"));
  posts->setCurrentIndex(hasPosts ? 2 : 0);
  form->addRow(tr("柱"), posts);
  auto* walls = new QComboBox(&dialog);
  walls->setObjectName(QStringLiteral("porchWingWalls"));
  walls->addItem(tr("なし"), QStringLiteral("none"));
  walls->addItem(tr("左（外から見て）"), QStringLiteral("left"));
  walls->addItem(tr("右（外から見て）"), QStringLiteral("right"));
  walls->addItem(tr("両側"), QStringLiteral("both"));
  walls->setCurrentIndex(wallLeft && wallRight ? 3 : wallLeft ? 1 : wallRight ? 2 : 0);
  form->addRow(tr("袖壁"), walls);
  auto* enclosed = new QCheckBox(tr("シャッター・扉・囲い等を常設する（屋内的用途：床面積に入れる）"), &dialog);
  enclosed->setObjectName(QStringLiteral("porchEnclosed"));
  enclosed->setChecked(base.enclosed);
  form->addRow(tr("囲い"), enclosed);
  // The canopy over the door: there is one, or make one in the same step.
  const bool hasCanopy = current ? !current->canopy.empty() : [&] {
    for (const doc::Object& o : document.objects()) {
      const auto k = o.attributes.find("kind"), h = o.attributes.find("host");
      if (k == o.attributes.end() || k->second != "canopy" || h == o.attributes.end() || h->second != base.host) continue;
      const auto op = o.attributes.find("opening");
      if (doors && op != o.attributes.end())
        for (const auto& d : *doors)
          if (d.id == op->second && d.index == doorIndex) return true;
    }
    return false;
  }();
  auto* canopy = new QCheckBox(hasCanopy ? tr("この扉の庇の下（庇はあります）") : tr("庇も付ける（出はポーチの奥行＋100）"), &dialog);
  canopy->setObjectName(QStringLiteral("porchCanopy"));
  canopy->setChecked(hasCanopy);
  canopy->setEnabled(!hasCanopy);
  form->addRow(tr("庇"), canopy);
  auto* recessB = lengthBox(base.recessWidth, 0, 10000, &dialog);
  recessB->setObjectName(QStringLiteral("porchRecessWidth"));
  recessB->setSpecialValueText(tr("自動（ポーチの幅）"));
  auto* recessA = lengthBox(base.recessDepth, 0, 10000, &dialog);
  recessA->setObjectName(QStringLiteral("porchRecessDepth"));
  recessA->setSpecialValueText(tr("自動（壁芯からポーチの先まで）"));
  form->addRow(tr("寄り付きの間口 b"), recessB);
  form->addRow(tr("寄り付きの奥行 a（壁芯から）"), recessA);
  auto* finish = new QLineEdit(QString::fromStdString(base.finish), &dialog);
  finish->setObjectName(QStringLiteral("porchFinish"));
  form->addRow(tr("仕上げ"), finish);
  layout->addLayout(form);
  const auto follow = [&] {
    const QString t = kind->currentData().toString();
    const bool g = t == QStringLiteral("ground");
    for (QWidget* w : {static_cast<QWidget*>(posts), static_cast<QWidget*>(walls), static_cast<QWidget*>(enclosed), static_cast<QWidget*>(canopy)})
      w->setEnabled(!g && (w != canopy || !hasCanopy));
    recessA->setEnabled(t == QStringLiteral("recessed"));
    recessB->setEnabled(t == QStringLiteral("recessed"));
  };
  connect(kind, &QComboBox::currentIndexChanged, &dialog, follow);
  follow();
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
  buttons->button(QDialogButtonBox::Ok)->setText(current ? tr("作り直す") : tr("付ける"));
  layout->addWidget(buttons);
  connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
  connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
  if (dialog.exec() != QDialog::Accepted) return;

  json args{{"type", kind->currentData().toString().toStdString()}, {"width", width->value()}, {"depth", depth->value()},
            {"shift", shift->value()}, {"steps", steps->value()}, {"tread", tread->value()}, {"enclosed", enclosed->isChecked()},
            {"recess", {recessB->value(), recessA->value()}}, {"finish", finish->text().trimmed().toStdString()}};
  if (autoTop->isChecked()) args["top"] = nullptr;
  else args["top"] = (current ? groundZ : [&] {
    for (const auto& l : document.settings().levels)
      if (doc::isGroundLevelName(l.name)) return l.elevation;
    return 0.0;
  }()) + top->value();
  const bool onGround = args["type"] == "ground";
  if (onGround) {
    args["posts"] = "none";
    args["wing_walls"] = "none";
    args["enclosed"] = false;
  } else {
    if (posts->currentData().toString() != QStringLiteral("keep")) args["posts"] = posts->currentData().toString().toStdString();
    args["wing_walls"] = walls->currentData().toString().toStdString();
  }
  modeler_.history().beginGroup(current ? "Change Porch" : "Porch");
  if (!onGround && canopy->isChecked() && !hasCanopy) {
    doc::Modeler::CanopySpec c;
    c.depth = std::min(5000.0, depth->value() + 100.0);
    c.extra = std::clamp((width->value() - doorWidth) / 2 + std::abs(shift->value()), 0.0, 2000.0);
    const auto made = modeler_.makeCanopy(base.host, doorIndex, c);
    if (!made) {
      modeler_.history().abortGroup();
      reportError(tr("庇を付けられません: %1").arg(userMessage(QString::fromStdString(made.error()))));
      return;
    }
    args["canopy"] = *made;
  }
  const auto spec = doc::porchSpecFromJson(args.dump(), base);
  const auto done = !spec ? Result<doc::ObjectId>::failure(spec.error())
                          : current ? doc::changePorch(modeler_, id, *spec) : doc::makePorch(modeler_, *spec);
  if (!done) {
    modeler_.history().abortGroup();
    reportError(tr("ポーチを置けません: %1").arg(userMessage(QString::fromStdString(done.error()))));
    refreshPanels();
    return;
  }
  modeler_.history().endGroup();
  setSelection({*done});
  // How it counts, as the area table works it out.
  QStringList lines;
  const json all = json::parse(doc::porchesJson(modeler_.document()), nullptr, false);
  for (const json& p : all.value("porches", json::array())) {
    if (p.value("id", std::string()) != *done) continue;
    lines << tr("%1：%2　GL+%3").arg(QString::fromStdString(p.value("name", std::string())), QString::fromStdString(p.value("type_label", std::string())))
                 .arg(p.value("gl_offset", 0.0), 0, 'f', 0);
    lines << tr("床面積：") + QString::fromStdString(p.at("floor_area").value("text", std::string()));
    lines << tr("建築面積：") + QString::fromStdString(p.at("building_area").value("text", std::string()));
    for (const auto& l : p.value("look_at", json::array())) lines << tr("見る事：") + QString::fromStdString(l.get<std::string>());
  }
  setStatus((current ? tr("ポーチを作り直しました") : onGround ? tr("段を付けました") : tr("ポーチを付けました")) + tr("（Ctrl+Z で戻せます）"));
  refreshPanels();
  QMessageBox box(QMessageBox::Information, dialog.windowTitle(), lines.join(QLatin1Char('\n')), QMessageBox::Ok, this);
  box.setObjectName(QStringLiteral("porchResult"));
  box.exec();
}

}  // namespace sbr::app
