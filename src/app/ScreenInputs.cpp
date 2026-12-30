// Lane mcpaudit2 (docs/lanes/mcpaudit2.md): see ScreenInputs.h.
#include "ScreenInputs.h"

#include <cmath>
#include <functional>
#include <stdexcept>

#include <QCoreApplication>
#include <QDate>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFile>
#include <QFileInfo>
#include <QFormLayout>
#include <QHeaderView>
#include <QImage>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSettings>
#include <QTableWidget>
#include <QVBoxLayout>

#include "MaterialsPanel.h"
#include "UndoStep.h"
#include "Messages.h"
#include "Viewport.h"
#include "sbr/doc/Mep.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"

namespace sbr::app {

using json = nlohmann::json;

namespace {

QString tr(const char* text) { return QCoreApplication::translate("ScreenInputs", text); }

// The window's fields, a line for what is refused, and OK / キャンセル; `write` says why not.
bool ask(QDialog& dialog, QVBoxLayout* layout, const QString& ok, const std::function<Status()>& write) {
  auto* why = new QLabel(&dialog);
  why->setObjectName(QStringLiteral("inputRefusal"));
  why->setWordWrap(true);
  why->hide();
  layout->addWidget(why);
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
  buttons->button(QDialogButtonBox::Ok)->setText(ok);
  layout->addWidget(buttons);
  bool written = false;
  QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
  QObject::connect(buttons, &QDialogButtonBox::accepted, &dialog, [&] {
    const Status done = write();
    if (!done) {
      why->setText(userMessage(QString::fromStdString(done.message())));
      why->show();
      return;
    }
    written = true;
    dialog.accept();
  });
  dialog.exec();
  return written;
}

int presetOf(const std::string& name) {
  if (const auto index = MaterialsPanel::presetNamed(name)) return *index;
  throw std::runtime_error("定番の素材に「" + name + "」はありません（preset_materials の name の字のまま渡します）");
}

gp_Pnt pointOf(const json& a, const char* key) {
  const json p = a.value(key, json());
  if (!p.is_array() || p.size() != 3 || !p[0].is_number() || !p[1].is_number() || !p[2].is_number())
    throw std::runtime_error(std::string("'") + key + "' は [x, y, z]（mm、モデルの座標）です。自分の視点は eye と target の両方で決めます");
  return gp_Pnt(p[0].get<double>(), p[1].get<double>(), p[2].get<double>());
}

}  // namespace

std::string drawingProjectName(const doc::Document& document) {
  const auto outline = doc::projectOutline(document);
  if (const auto it = outline.find("project_name"); it != outline.end() && !it->second.empty()) return it->second;
  return QSettings().value(QStringLiteral("drawing/project")).toString().toStdString();
}

Result<doc::MaterialTexture> presetTexture(doc::Modeler& modeler, int index) {
  using R = Result<doc::MaterialTexture>;
  const auto& p = MaterialsPanel::presets()[static_cast<std::size_t>(index)];
  // A Qt resource: read through QFile (not a path the C++ library opens).
  QFile file(QString::fromUtf8(p.picture));
  if (!file.open(QIODevice::ReadOnly)) return R::failure(std::string("The picture of '") + p.name + "' is missing");
  const QByteArray bytes = file.readAll();
  if (QImage::fromData(bytes).isNull()) return R::failure(std::string("The picture of '") + p.name + "' cannot be read");
  // Embedded in the document (by its hash): the file opens anywhere.
  const std::string image = modeler.addTextureImage(bytes.toStdString(), QFileInfo(file.fileName()).fileName().toStdString());
  return doc::MaterialTexture{image, p.width, p.height, false};
}

Result<std::string> makePresetMaterial(doc::Modeler& modeler, int index) {
  using R = Result<std::string>;
  const auto& p = MaterialsPanel::presets()[static_cast<std::size_t>(index)];
  // Made and set up as one undo step; nothing is left of it on a failure.
  UndoStep step(modeler, "Add Material");
  auto id = modeler.createMaterial(p.name, p.color);
  if (!id) return R::failure(id.error());
  doc::Material m = *modeler.document().findMaterial(*id);
  m.opacity = p.opacity;
  m.metallic = p.metallic;
  m.roughness = p.roughness;
  m.reflectance = p.reflectance;
  if (p.usePicture) {
    auto texture = presetTexture(modeler, index);
    if (!texture) return R::failure(texture.error());
    m.texture = *texture;
  }
  if (const Status set = modeler.editMaterial(m); !set) return R::failure(set.message());
  step.keep();
  return id;
}

json presetMaterials(const doc::Document& document) {
  json out = json::array();
  for (const auto& p : MaterialsPanel::presets()) {
    json one{{"name", p.name}, {"color", {p.color.r, p.color.g, p.color.b}}, {"tile_mm", {p.width, p.height}},
             {"opacity", p.opacity}, {"picture", p.usePicture}, {"material", nullptr}};
    for (const doc::Material& m : document.materials())
      if (m.name == p.name) one["material"] = m.id;
    out.push_back(std::move(one));
  }
  return json{{"presets", out}};
}

json addPresetMaterials(doc::Modeler& modeler, const json& a) {
  const auto names = a.at("names").get<std::vector<std::string>>();
  if (names.empty()) throw std::runtime_error("names が空です（preset_materials の name を渡します）");
  UndoStep step(modeler, "Add Material");
  json out = json::array();
  if (a.contains("picture_for")) {
    if (names.size() != 1) throw std::runtime_error("picture_for の時は、画像を取る定番の name を 1 つだけ names に渡します");
    const std::string wanted = a.at("picture_for").get<std::string>();
    const doc::Material* m = modeler.document().findMaterial(wanted);
    if (!m)
      for (const doc::Material& one : modeler.document().materials())
        if (one.name == wanted) m = &one;
    if (!m) throw std::runtime_error("素材「" + wanted + "」がモデルにありません（list_materials の id か名前）");
    auto texture = presetTexture(modeler, presetOf(names.front()));
    if (!texture) throw std::runtime_error(texture.error());
    doc::Material changed = *m;
    changed.texture = *texture;
    if (const Status s = modeler.editMaterial(changed); !s) throw std::runtime_error(s.message());
    out.push_back({{"name", changed.name}, {"material", changed.id}, {"added", false}, {"picture", names.front()}});
  } else {
    for (const auto& name : names) {
      const int index = presetOf(name);
      std::string id;
      for (const doc::Material& m : modeler.document().materials())
        if (m.name == name) id = m.id;
      const bool there = !id.empty();
      if (!there) {
        const auto made = makePresetMaterial(modeler, index);
        if (!made) throw std::runtime_error(made.error());
        id = *made;
      }
      out.push_back({{"name", name}, {"material", id}, {"added", !there}});
    }
  }
  step.keep();
  return json{{"materials", out}};
}

json setCameraView(Viewport& viewport, const json& a) {
  doc::CameraState state;
  viewport.storeCamera(state);
  const gp_Pnt eye = pointOf(a, "eye"), target = pointOf(a, "target");
  if (eye.Distance(target) < 1.0) throw std::runtime_error("eye と target が同じ所です。見る所（target）から離した eye を渡します（mm）");
  const gp_Vec along(eye, target);
  gp_Vec up(0, 0, 1);
  if (a.contains("up")) {
    const gp_Pnt u = pointOf(a, "up");
    up = gp_Vec(u.X(), u.Y(), u.Z());
    if (up.Magnitude() < 1e-9) throw std::runtime_error("'up' は長さのある向きです（ふつうは [0, 0, 1]）");
  }
  if (up.Crossed(along).Magnitude() < 1e-6 * along.Magnitude() * up.Magnitude()) up = gp_Vec(0, 1, 0);  // straight down: north up
  state.eye = {eye.X(), eye.Y(), eye.Z()};
  state.target = {target.X(), target.Y(), target.Z()};
  state.up = {up.X(), up.Y(), up.Z()};
  if (a.contains("perspective")) state.perspective = a.at("perspective").get<bool>();
  // The scale is the height seen at the target; OCCT takes a perspective eye's distance from it (the eye given moved without this).
  if (!viewport.occView().IsNull())
    state.scale = 2.0 * eye.Distance(target) * std::tan(viewport.occView()->Camera()->FOVy() * M_PI / 360.0);
  viewport.restoreCamera(state);
  return json{{"view", "custom"}, {"eye", state.eye}, {"target", state.target}, {"perspective", state.perspective}};
}

bool editDrainBasis(doc::Modeler& modeler, QWidget* parent) {
  const doc::DrainBasis now = doc::drainBasisOf(modeler.document());
  QDialog dialog(parent);
  dialog.setObjectName(QStringLiteral("drainBasisDialog"));
  dialog.setWindowTitle(tr("排水管の太さと勾配の基準"));
  auto* layout = new QVBoxLayout(&dialog);
  auto* about = new QLabel(tr("排水の計算書で、引いた管の太さと勾配を何と比べるかです。法令に数はありません（令第129条の2の4・昭50建告第1597号）。"
                              "市の排水設備の指針などの数を、出どころと一緒に書きます。空のままにすると「未入力」と出ます。"));
  about->setWordWrap(true);
  layout->addWidget(about);
  auto* form = new QFormLayout;
  auto* name = new QLineEdit(QString::fromStdString(now.name));
  name->setObjectName(QStringLiteral("drainBasisName"));
  name->setPlaceholderText(tr("例：〇〇市 排水設備の指針"));
  auto* source = new QLineEdit(QString::fromStdString(now.source));
  source->setObjectName(QStringLiteral("drainBasisSource"));
  source->setPlaceholderText(tr("例：令和6年版 第3章 表3-2"));
  form->addRow(tr("基準の名前"), name);
  form->addRow(tr("出どころ"), source);
  layout->addLayout(form);
  auto* table = new QTableWidget(0, 2);
  table->setObjectName(QStringLiteral("drainBasisSlopes"));
  table->setHorizontalHeaderLabels({tr("この太さまで（mm）"), tr("勾配はこれ以上")});
  table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
  table->setToolTip(tr("例：65 と 1/50 なら、太さ 65 mm までの管は 1/50 以上の勾配が要る、と比べます"));
  const auto addRow = [table](const QString& size, const QString& slope) {
    const int r = table->rowCount();
    table->insertRow(r);
    table->setItem(r, 0, new QTableWidgetItem(size));
    table->setItem(r, 1, new QTableWidgetItem(slope));
  };
  for (const auto& s : now.slopes) addRow(QString::number(s.maxDiameter), QString::fromStdString(s.minSlope));
  layout->addWidget(table);
  auto* row = new QHBoxLayout;
  auto* add = new QPushButton(tr("行を足す"));
  add->setObjectName(QStringLiteral("drainBasisAdd"));
  auto* remove = new QPushButton(tr("選んだ行を消す"));
  row->addWidget(add);
  row->addWidget(remove);
  row->addStretch(1);
  layout->addLayout(row);
  for (auto* b : {add, remove}) b->setAutoDefault(false);
  QObject::connect(add, &QPushButton::clicked, &dialog, [&] { addRow({}, QStringLiteral("1/50")); });
  QObject::connect(remove, &QPushButton::clicked, &dialog, [&] {
    if (table->currentRow() >= 0) table->removeRow(table->currentRow());
  });
  return ask(dialog, layout, tr("この基準にする"), [&] {
    doc::DrainBasis b{name->text().trimmed().toStdString(), source->text().trimmed().toStdString(), {}};
    for (int r = 0; r < table->rowCount(); ++r) {
      const auto cell = [&](int c) { return table->item(r, c) ? table->item(r, c)->text().trimmed() : QString(); };
      if (cell(0).isEmpty() && cell(1).isEmpty()) continue;
      bool ok = false;
      const double size = cell(0).toDouble(&ok);
      if (!ok || !(size > 0)) return Status::failure(tr("%1 行目の太さは mm の数です").arg(r + 1).toStdString());
      if (cell(1).isEmpty()) return Status::failure(tr("%1 行目の勾配を 1/50 のように書きます").arg(r + 1).toStdString());
      b.slopes.push_back({size, cell(1).toStdString()});
    }
    return doc::setDrainBasis(modeler, b);
  });
}

bool confirmStageWithNote(doc::Modeler& modeler, int stage, QWidget* parent) {
  const doc::PermitConfirmation now = doc::permitConfirmation(modeler.document(), stage);
  QDialog dialog(parent);
  dialog.setObjectName(QStringLiteral("stageNoteDialog"));
  dialog.setWindowTitle(tr("工程 %1 の確認の記録").arg(stage));
  auto* layout = new QVBoxLayout(&dialog);
  auto* form = new QFormLayout;
  auto* by = new QLineEdit(QString::fromStdString(now.by));
  by->setObjectName(QStringLiteral("stageNoteBy"));
  auto* note = new QLineEdit(QString::fromStdString(now.note));
  note->setObjectName(QStringLiteral("stageNoteText"));
  note->setPlaceholderText(tr("例：市の窓口で確かめた（担当の名前・日）"));
  auto* on = new QLineEdit(now.state != "確認済み" ? QDate::currentDate().toString(Qt::ISODate) : QString::fromStdString(now.on));
  on->setObjectName(QStringLiteral("stageNoteOn"));
  form->addRow(tr("確認した人"), by);
  form->addRow(tr("メモ"), note);
  form->addRow(tr("確認した日"), on);
  layout->addLayout(form);
  return ask(dialog, layout, tr("この工程を確認した"), [&] {
    const QString day = on->text().trimmed();
    if (!QDate::fromString(day, Qt::ISODate).isValid()) return Status::failure(tr("確認した日は 2027-01-05 のように書きます").toStdString());
    return modeler.setPermitConfirmation(stage, true, by->text().trimmed().toStdString(), note->text().trimmed().toStdString(), day.toStdString());
  });
}

}  // namespace sbr::app
