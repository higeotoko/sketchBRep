#pragma once
// Lane gui2 (docs/453 §2.3): the rows choosing a bearing wall's kind and, for a 面材 row, its material and nail (lane
// facepanel, M-7: 告示1100号 別表第二), shared by the properties panel's 「耐力壁を入れる」 and the window 木造 ›
// 耐力壁を入れる..., so both put in the same thing (add_bearing_wall's kind and panel).
#include <QCheckBox>
#include <QComboBox>
#include <QFormLayout>
#include <QObject>
#include <QString>
#include <memory>
#include <string>
#include <nlohmann/json.hpp>

namespace sbr::app {
struct BearingWallKindRows {
  QComboBox* kind = nullptr;
  QComboBox* material = nullptr;
  QComboBox* nail = nullptr;
  QCheckBox* both = nullptr;  // lane refbuild1: the same 面材 on both faces

  // The rows 種類・面材・くぎ added to `form`; `kinds` is bearingWallChoices' kinds. The objects are named
  // <prefix>Kind, <prefix>PanelMaterial and <prefix>PanelNail.
  static BearingWallKindRows add(QFormLayout* form, QWidget* parent, const nlohmann::json& kinds, const QString& prefix) {
    BearingWallKindRows r;
    r.kind = new QComboBox(parent);
    r.kind->setObjectName(prefix + QStringLiteral("Kind"));
    for (const auto& k : kinds)
      r.kind->addItem(QObject::tr("%1（倍率 %2）").arg(QString::fromStdString(k.at("name").get<std::string>())).arg(k.value("ratio", 0.0)),
                      QString::fromStdString(k.at("id").get<std::string>()));
    if (const int at = r.kind->findData(QStringLiteral("brace_45x90")); at >= 0) r.kind->setCurrentIndex(at);
    r.kind->setToolTip(QObject::tr("壁量の表の行（告示1100号の壁の倍率）。筋かいは架構に筋かいを、面材は架構に面材の板・継ぎ目の間柱・受け材を入れます"));
    form->addRow(QObject::tr("種類"), r.kind);
    // The thickness comes from the wall type's 面材 layer (構造用合板 9 mm).
    r.material = new QComboBox(parent);
    r.material->setObjectName(prefix + QStringLiteral("PanelMaterial"));
    r.material->setToolTip(QObject::tr("面材の材料（告示1100号 別表第二の(い)欄）。厚さは壁の型の面材の層から"));
    r.nail = new QComboBox(parent);
    r.nail->setObjectName(prefix + QStringLiteral("PanelNail"));
    r.nail->setToolTip(QObject::tr("くぎの種類と間隔（外周／その他。告示1100号 別表第二の(ろ)欄）。表に合わない仕様は壁量に数えません"));
    form->addRow(QObject::tr("面材"), r.material);
    form->addRow(QObject::tr("くぎ"), r.nail);
    r.both = new QCheckBox(QObject::tr("両面に張る"), parent);
    r.both->setObjectName(prefix + QStringLiteral("PanelBoth"));
    r.both->setToolTip(QObject::tr("同じ面材を壁の両面に張ります。倍率は 2 面の和で、7 が上限です（告示1100号 第一第十三号・別表第十一(一)、第二第十三号）"));
    form->addRow(QString(), r.both);
    const auto shared = std::make_shared<nlohmann::json>(kinds);
    QComboBox *kind = r.kind, *material = r.material, *nail = r.nail;
    QCheckBox* both = r.both;
    const auto fill = [shared, kind, material, nail, both] {
      material->clear();
      nail->clear();
      const std::string id = kind->currentData().toString().toStdString();
      nlohmann::json panel;
      for (const auto& k : *shared)
        if (k.value("id", std::string()) == id && k.contains("panel")) panel = k.at("panel");
      material->setEnabled(panel.is_object());
      nail->setEnabled(panel.is_object());
      both->setEnabled(panel.is_object());
      if (!panel.is_object()) return;
      for (const auto& mat : panel.at("materials"))
        material->addItem(QString::fromStdString(mat.at("name").get<std::string>()), QString::fromStdString(mat.at("id").get<std::string>()));
      const double edge = panel.at("edge_spacing_max_mm").get<double>(), field = panel.at("field_spacing_max_mm").get<double>();
      for (const auto& n : panel.at("nails")) {
        const nlohmann::json spec = {{"nail", n}, {"edge_spacing_mm", edge}, {"field_spacing_mm", field}};
        nail->addItem(QObject::tr("%1 @外周 %2・その他 %3 mm").arg(QString::fromStdString(n.get<std::string>())).arg(edge).arg(field),
                      QString::fromStdString(spec.dump()));
      }
    };
    fill();
    QObject::connect(kind, qOverload<int>(&QComboBox::currentIndexChanged), kind, [fill](int) { fill(); });
    return r;
  }
  // add_bearing_wall's kind and, for a 面材 row, panel {material, nail, edge_spacing_mm, field_spacing_mm}.
  void write(nlohmann::json& args) const {
    args["kind"] = kind->currentData().toString().toStdString();
    if (material->isEnabled() && material->count() > 0) {
      nlohmann::json panel = nlohmann::json::parse(nail->count() > 0 ? nail->currentData().toString().toStdString() : "{}");
      panel["material"] = material->currentData().toString().toStdString();
      args["panel"] = panel;
      if (both->isEnabled() && both->isChecked()) args["kind2"] = args["kind"];
    }
  }
};
}  // namespace sbr::app
