#pragma once
// Lane gui2 (docs/453 §2.3, docs/455 §6): the inputs wave 1 added to generate_frame (docs/lanes/roofframe.md,
// docs/lanes/floorfound.md) on the timber frame window: roof_braces (小屋の火打梁), bath_floors (浴室の床組を抜く),
// floor_beams (2 階の大梁・小梁) and sections.floor_secondary_beam (小梁の断面). The same inputs the AI gives; a default is
// never written (made again, a value given before is taken back to the default with merge-patch null), so an older
// frame's inputs stay as they were. floor_buildup is lane ownerans1's and is not here.
#include <QCheckBox>
#include <QComboBox>
#include <QFormLayout>
#include <QLabel>
#include <QObject>
#include <nlohmann/json.hpp>
#include <string>

#include "sbr/ConstructionGuide.h"

namespace sbr::app {
struct FrameWave1Rows {
  QCheckBox* roofBraces = nullptr;
  QComboBox* bathFloors = nullptr;
  QComboBox* floorBeams = nullptr;
  QComboBox* secondaryBeam = nullptr;
  // Lane guidefix1 (docs/lanes/guide2.md 不具合 19): 2 階の大梁 (sections.floor_beam) and 胴差 (sections.rim_beam), given by the
  // AI only before.
  QComboBox* mainBeam = nullptr;
  QComboBox* rimBeam = nullptr;
  nlohmann::json initial;

  // `initial`: the frame's inputs (or the recipe's defaults); `guide`: the timber guide (roles, sections); `storeys`: the
  // window's 階数 (the second floor's beams only for two storeys).
  static FrameWave1Rows add(QFormLayout* form, QWidget* parent, const nlohmann::json& initial, const nlohmann::json& guide,
                            QComboBox* storeys) {
    using nlohmann::json;
    FrameWave1Rows r;
    r.initial = initial;
    auto* title = new QLabel(QObject::tr("<b>小屋組・床組</b>"), parent);
    title->setObjectName(QStringLiteral("timberWave1Title"));
    form->addRow(title);
    r.roofBraces = new QCheckBox(QObject::tr("小屋の出隅に火打梁を入れる"), parent);
    r.roofBraces->setObjectName(QStringLiteral("timberRoofBraces"));
    r.roofBraces->setChecked(!(initial.contains("roof_braces") && initial.at("roof_braces") == false));
    r.roofBraces->setToolTip(QObject::tr("屋根の区域ごと（2 階の屋根・下屋）に、小屋ばり組の出隅へ火打梁を入れます（既定）。"
                                         "外すと作らず、結果で知らせます（AI の generate_frame の roof_braces）"));
    form->addRow(r.roofBraces);
    r.bathFloors = new QComboBox(parent);
    r.bathFloors->setObjectName(QStringLiteral("timberBathFloors"));
    r.bathFloors->addItem(QObject::tr("抜く（ユニットバス・浴室だけの室を自動で）"), QStringLiteral("auto"));
    r.bathFloors->addItem(QObject::tr("抜かない"), QStringLiteral("none"));
    const json bath = initial.contains("bath_floors") ? initial.at("bath_floors") : json("auto");
    if (bath.is_array()) {
      r.bathFloors->addItem(QObject::tr("入力した範囲のまま（%1 か所。AI の bath_floors）").arg(bath.size()), QStringLiteral("keep"));
      r.bathFloors->setCurrentIndex(2);
    } else {
      r.bathFloors->setCurrentIndex(bath == false ? 1 : 0);
    }
    r.bathFloors->setToolTip(QObject::tr("浴室の床組（1 階の大引・根太・床束）を抜き、周りに土台を回します。ユニットバスを置いた室か、"
                                         "浴室だけの室を読みます（AI の generate_frame の bath_floors。範囲を通り芯の番号で渡すのは AI から）"));
    form->addRow(QObject::tr("浴室の床組"), r.bathFloors);
    r.floorBeams = new QComboBox(parent);
    r.floorBeams->setObjectName(QStringLiteral("timberFloorBeams"));
    r.floorBeams->addItem(QObject::tr("大梁 @1,820 と小梁 @910"), QStringLiteral("main_and_secondary"));
    r.floorBeams->addItem(QObject::tr("格子（どの通りも同じ梁。前の並べ方）"), QStringLiteral("grid"));
    r.floorBeams->setCurrentIndex(initial.value("floor_beams", std::string("main_and_secondary")) == "grid" ? 1 : 0);
    // lane/bugfix1 (R7): the main beams placed by distance, not every other grid line.
    r.floorBeams->setToolTip(QObject::tr("2 階の床梁の並べ方。既定は Y 方向の大梁を、壁の通りと、前の大梁から 1,820 mm 以内の最後の通り芯に"
                                         "（910 の格子では 1 本おき＝@1,820）、その間に X 方向の小梁を @910 で架けます"
                                         "（AI の generate_frame の floor_beams）"));
    form->addRow(QObject::tr("2 階の床梁"), r.floorBeams);
    r.secondaryBeam = new QComboBox(parent);
    r.secondaryBeam->setObjectName(QStringLiteral("timberSecondaryBeamSection"));
    r.secondaryBeam->addItem(QObject::tr("既定（梁の幅×150、慣行の目安・要確認）"), QString());
    const auto& sections = guide.at("sections");
    if (guide.at("roles").at("entries").contains("floor_beam"))
      for (const auto& id : guide.at("roles").at("entries").at("floor_beam").value("sections", json::array()))
        r.secondaryBeam->addItem(QString::fromStdString(construction::sectionLabel(sections, id.get<std::string>())),
                                 QString::fromStdString(id.get<std::string>()));
    const std::string chosen = initial.value("sections", json::object()).value("floor_secondary_beam", std::string());
    if (!chosen.empty()) {
      int at = r.secondaryBeam->findData(QString::fromStdString(chosen));
      if (at < 0) r.secondaryBeam->addItem(QString::fromStdString(chosen), QString::fromStdString(chosen)), at = r.secondaryBeam->count() - 1;
      r.secondaryBeam->setCurrentIndex(at);
    }
    r.secondaryBeam->setToolTip(QObject::tr("小梁の断面（AI の generate_frame の sections.floor_secondary_beam）。既定は床梁の幅×150 で、"
                                            "法の値ではないので結果で要確認と知らせます"));
    const auto section = [&](const char* role, const char* name, const QString& tip) {
      auto* box = new QComboBox(parent);
      box->setObjectName(QString::fromLatin1(name));
      const auto& entry = guide.at("roles").at("entries").at(role);
      const std::string usual = entry.value("default_section", std::string());
      box->addItem(QObject::tr("既定（%1）").arg(QString::fromStdString(construction::sectionLabel(sections, usual))), QString());
      for (const auto& id : entry.value("sections", json::array()))
        if (id.get<std::string>() != usual)
          box->addItem(QString::fromStdString(construction::sectionLabel(sections, id.get<std::string>())), QString::fromStdString(id.get<std::string>()));
      const std::string now = initial.value("sections", json::object()).value(role, std::string());
      if (!now.empty() && now != usual) {
        int at = box->findData(QString::fromStdString(now));
        if (at < 0) box->addItem(QString::fromStdString(now), QString::fromStdString(now)), at = box->count() - 1;
        box->setCurrentIndex(at);
      }
      box->setToolTip(tip);
      return box;
    };
    r.mainBeam = section("floor_beam", "timberMainBeamSection",
                         QObject::tr("2 階の大梁（床梁）の断面（AI の generate_frame の sections.floor_beam）。壁の上下に来る列もこの断面です。"
                                     "足りるかは ツール › 木造 の梁の確かめ（参考値）で見ます"));
    r.rimBeam = section("rim_beam", "timberRimBeamSection",
                        QObject::tr("2 階の床の外周の胴差の断面（AI の generate_frame の sections.rim_beam）。大梁だけ成を大きくした時は、"
                                    "胴差も同じ成にするかを確かめます"));
    form->addRow(QObject::tr("大梁の断面"), r.mainBeam);
    form->addRow(QObject::tr("胴差の断面"), r.rimBeam);
    form->addRow(QObject::tr("小梁の断面"), r.secondaryBeam);
    QComboBox *beams = r.floorBeams, *secondary = r.secondaryBeam, *mainBeam = r.mainBeam, *rimBeam = r.rimBeam;
    const auto sync = [beams, secondary, mainBeam, rimBeam, storeys] {
      const bool two = !storeys || storeys->currentData().toInt() == 2;
      beams->setEnabled(two);
      mainBeam->setEnabled(two);
      rimBeam->setEnabled(two);
      secondary->setEnabled(two && beams->currentData().toString() == QStringLiteral("main_and_secondary"));
    };
    QObject::connect(beams, qOverload<int>(&QComboBox::currentIndexChanged), beams, sync);
    if (storeys) QObject::connect(storeys, qOverload<int>(&QComboBox::currentIndexChanged), beams, sync);
    sync();
    return r;
  }

  // Writes the inputs into generate_frame's `inputs`. `replacing`: made again (a default goes back with null).
  void write(nlohmann::json& inputs, bool replacing) const {
    using nlohmann::json;
    const auto back = [&](const char* key) {
      if (replacing && initial.contains(key)) inputs[key] = nullptr;
    };
    if (!roofBraces->isChecked()) inputs["roof_braces"] = false;
    else back("roof_braces");
    const QString bath = bathFloors->currentData().toString();
    if (bath == QStringLiteral("none")) inputs["bath_floors"] = false;
    else if (bath == QStringLiteral("auto")) back("bath_floors");
    if (floorBeams->currentData().toString() == QStringLiteral("grid")) inputs["floor_beams"] = "grid";
    else back("floor_beams");
    for (const auto& [box, role] : {std::pair{mainBeam, "floor_beam"}, std::pair{rimBeam, "rim_beam"}}) {
      const std::string chosen = box->currentData().toString().toStdString();
      if (!chosen.empty()) inputs["sections"][role] = chosen;
      else if (replacing && initial.value("sections", json::object()).contains(role)) inputs["sections"][role] = nullptr;
    }
    const std::string section = secondaryBeam->currentData().toString().toStdString();
    if (!section.empty()) inputs["sections"]["floor_secondary_beam"] = section;
    else if (replacing && initial.value("sections", json::object()).contains("floor_secondary_beam"))
      inputs["sections"]["floor_secondary_beam"] = nullptr;
  }
};
}  // namespace sbr::app
