#include "FittingExtrasRow.h"

#include <cmath>

#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QObject>
#include <QVBoxLayout>

#include "sbr/FittingExtras.h"

namespace sbr::app {
using json = nlohmann::json;

QWidget* fittingExtrasRow(const json& current, int index, bool enabled, const std::vector<std::string>& problems,
                          const std::function<void(const json&)>& edited) {
  const std::string type = current.value("type", std::string("none")), cover = current.value("cover", std::string("none"));
  const bool covers = draw::takesCover(type);
  const bool slides = type == "sliding_single" || type == "sliding_bi" || type == "sliding_pocket" || type == "sliding_triple";
  if (!covers && !slides && type != "shutter") return nullptr;
  auto* all = new QWidget;
  all->setObjectName(QStringLiteral("openingExtras%1").arg(index));
  auto* rows = new QVBoxLayout(all);
  rows->setContentsMargins(0, 0, 0, 0);
  auto* line = new QHBoxLayout;
  rows->addLayout(line);
  if (covers) {
    auto* box = new QComboBox;
    box->setObjectName(QStringLiteral("openingCover%1").arg(index));
    struct Choice {
      const char* label;
      const char* cover;
      const char* side;
    };
    for (const Choice& c : {Choice{"雨戸・シャッターなし", "none", ""}, Choice{"窓シャッター", "shutter", ""}, Choice{"雨戸・戸袋 左", "amado", "left"},
                            Choice{"雨戸・戸袋 右", "amado", "right"}, Choice{"雨戸・戸袋 両側", "amado", "both"}}) {
      box->addItem(QObject::tr(c.label), QStringList{QString::fromLatin1(c.cover), QString::fromLatin1(c.side)});
      if (cover == c.cover && (cover != "amado" || current.value("cover_side", std::string("right")) == c.side)) box->setCurrentIndex(box->count() - 1);
    }
    box->setEnabled(enabled);
    box->setToolTip(QObject::tr("窓の外に付く雨戸・窓シャッター（左右は屋外から見て）。窓を動かしても大きさを変えても付いて来ます。"
                                "防火設備かどうかは、製品の資料を見て「防火設備」に入れます"));
    QObject::connect(box, &QComboBox::activated, box, [box, current, edited] {
      const QStringList chosen = box->currentData().toStringList();
      const std::string to = chosen.value(0).toStdString();
      json next = current;
      if (current.value("cover", std::string("none")) != to)  // the sizes were the other one's
        for (const char* key : {"case_height", "case_depth", "case_width"}) next.erase(key);
      next["cover"] = to;
      next.erase("cover_side");
      if (to == "amado") next["cover_side"] = chosen.value(1).toStdString();
      edited(next);
    });
    line->addWidget(box, 1);
  }
  const auto size = [&](const char* key, double high, const QString& prefix, const QString& tip) {
    auto* spin = new QDoubleSpinBox;
    spin->setDecimals(0);
    spin->setRange(0, high);
    spin->setSpecialValueText(prefix + QObject::tr("未入力"));
    spin->setPrefix(prefix);
    spin->setKeyboardTracking(false);
    spin->setFocusPolicy(Qt::StrongFocus);
    spin->setValue(current.value(key, 0.0));
    spin->setObjectName(QStringLiteral("opening_%1_%2").arg(QLatin1String(key)).arg(index));
    spin->setToolTip(tip);
    spin->setEnabled(enabled);
    const double before = spin->value();
    const std::string k = key;
    QObject::connect(spin, &QDoubleSpinBox::editingFinished, spin, [spin, before, k, current, edited] {
      if (std::abs(spin->value() - before) < 1e-9) return;
      json next = current;
      if (spin->value() > 0) next[k] = spin->value();
      else next.erase(k);
      edited(next);
    });
    line->addWidget(spin);
  };
  if (type == "shutter" || cover == "shutter") {
    size("case_height", 1000, QObject::tr("ケース高 "), QObject::tr("シャッターのケースの高さ（mm）。製品が決まったら入れます。0 で未入力"));
    size("case_depth", 1000, QObject::tr("ケース出 "), QObject::tr("シャッターのケースの出（mm）。製品が決まったら入れます。0 で未入力"));
  } else if (cover == "amado") {
    size("case_width", 6000, QObject::tr("戸袋幅 "), QObject::tr("雨戸の戸袋の幅（mm）。製品が決まったら入れます。0 で未入力"));
    size("case_depth", 1000, QObject::tr("戸袋出 "), QObject::tr("雨戸の戸袋の出（mm）。製品が決まったら入れます。0 で未入力"));
  }
  if (slides) {
    auto* hung = new QCheckBox(QObject::tr("上吊り"));
    hung->setObjectName(QStringLiteral("openingHung%1").arg(index));
    hung->setChecked(current.value("hung", std::string()) == "top");
    hung->setEnabled(enabled);
    hung->setToolTip(QObject::tr("床にレールの無い、上から吊る引戸。建具表の種類に「上吊り」と出ます"));
    QObject::connect(hung, &QCheckBox::clicked, hung, [current, edited](bool on) {
      json next = current;
      if (on) next["hung"] = "top";
      else next.erase("hung");
      edited(next);
    });
    line->addWidget(hung);
  }
  if (!problems.empty()) {
    QStringList words;
    for (const std::string& p : problems) words << QString::fromStdString(p);
    auto* note = new QLabel(words.join(QLatin1Char('\n')));
    note->setObjectName(QStringLiteral("openingExtrasNote%1").arg(index));
    note->setWordWrap(true);
    rows->addWidget(note);
  }
  return all;
}
}  // namespace sbr::app
