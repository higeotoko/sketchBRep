// Lane structgui3: see StructuralDoors.h.
#include "StructuralDoors.h"

#include <QAction>
#include <QApplication>
#include <QBoxLayout>
#include <QDialog>
#include <QLabel>
#include <QPointer>
#include <QProgressDialog>
#include <QTimer>
#include <QComboBox>
#include <QCoreApplication>
#include <QLineEdit>
#include <memory>
#include <nlohmann/json.hpp>
#include <utility>

#include "InputLinks.h"
#include "MainWindow.h"
#include "Viewport.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/StructuralSteps.h"

namespace sbr::app {
QString structuralChapterAction(const std::string& chapter) {
  static const std::pair<const char*, const char*> doors[] = {
      {"route", "structuralRouteAction"},    {"seismic", "seismicLoadAction"},     {"wind", "windLoadAction"},   {"wall_lines", "wallLineAction"},       {"diaphragm", "floorDiaphragmAction"},
      {"joints", "jointCheckAction"},        {"members", "memberCheckAction"},     {"beam_details", "memberCheckAction"}, {"wind_beams", "memberCheckAction"}, {"posts", "postCheckAction"},
      {"sill", "sillCheckAction"},           {"eaves", "eaveCheckAction"},         {"ground", "groundStressAction"}, {"pressure", "foundationPressureAction"}, {"foundation_beams", "foundationBeamAction"}};
  for (const auto& [id, action] : doors)
    if (chapter == id) return QLatin1String(action);
  return {};
}

StructuralDoor structuralDoorOf(const std::string& text, const std::string& chapter) {
  const std::string step = doc::structuralStepOf(text, chapter);
  const auto has = [&](const char* word) { return text.find(word) != std::string::npos; };
  const auto window = [](const char* action, const QString& field) {
    StructuralDoor d;
    d.action = QLatin1String(action), d.field = field;
    return d;
  };
  const auto place = [](const char* where, const char* field = "") {
    StructuralDoor d;
    d.place = QLatin1String(where), d.field = QLatin1String(field);
    return d;
  };
  const auto named = [](const char* name) { return QString::fromLatin1(name); };
  const QString bolt = has("M16") ? QStringLiteral("M16") : QStringLiteral("M12");

  if (step == "bearing_walls") return window("bearingWallAction", QString());
  if (step == "foundation_shape") return window("foundationMatAction", QString());
  if (step == "differs" && has("基礎より上の建物")) return window("groundStressAction", has("短期の値") ? named("gs_loads_building_short_kn") : named("gs_loads_building_long_kn"));
  if (step == "site") return has("地名地番") || has("市区町村が分か") ? place("outline:address") : place("site_values");
  if (step == "snow") {
    if (chapter == "posts") return window("postCheckAction", has("垂直積雪量") ? named("postSnowDepth") : named("postSnowRegion"));
    if (chapter == "members" || has("柱と梁の検定の「積雪」")) return window("memberCheckAction", has("単位荷重") ? named("memberSnowUnit") : has("垂直積雪量") ? named("memberSnowDepth") : named("memberSnowRegion"));
    if (chapter == "pressure" && !has("かどうか"))  // lane structfig1: the depth all the snow's checks take; else the roof's own S
      return has("垂直積雪量") || has("単位荷重") ? window("memberCheckAction", has("単位荷重") ? named("memberSnowUnit") : named("memberSnowDepth")) : window("foundationPressureAction", named("fp_snow"));
    return window("seismicLoadAction", named("seismicHeavySnow"));
  }
  if (step == "roughness") return window("windLoadAction", named("windRoughness"));
  if (step == "soil") return window("seismicLoadAction", has("高さ") ? named("seismicHeight") : has("第2項の区域") ? named("seismicSoftGround") : named("seismicSoil"));
  if (step == "loads") return place("structure:7", "loadInputsTable");
  if (step == "other_loads") return window("seismicLoadAction", named("seismicOthers"));
  if (step == "beam_timber") return place("structure:8");  // (lane structwalk1: of the posts' chapter too: the 材 chosen there gives its Fcv)
  if (step == "column_timber") return chapter == "members" ? window("memberCheckAction", named("memberColumnTimber")) : window("postCheckAction", named("postTimberRow"));
  if (step == "sill_timber") return window("sillCheckAction", named("sillTimber"));  // (lane structwalk1: the same)
  if (step == "walls" && has("「モデルの高さを入れる」")) return window("wallQuantityAction", named("wallHeightsOfModel"));  // lane structfig1
  if (step == "walls") return window("wallLineAction", has("brace_length") ? named("wallLineLengthStandard") : has("beam_section") ? named("wallLineSection") : has("変形角") ? named("wallLineDriftBoard") : named("wallLineBraces"));
  if (step == "diaphragm") return window("floorDiaphragmAction", has("筋かい上端") || has("brace_plate") ? named("floorBracePlate") : has("継手") ? named("floorJoints") : named("floorSurfaces"));
  if (step == "joint_marks" || step == "model" || step == "beyond") {  // (beyond: nothing to type; where it is, is shown)
    StructuralDoor d;
    d.members = true, d.attributes = step == "joint_marks";
    return d;
  }
  if (step == "joint_strength") return chapter == "sill" ? window("sillCheckAction", named("sillJointInputs")) : window("jointCheckAction", has("筋かい") ? named("jointBraceInputTable") : named("jointCapacityTable"));
  if (step == "post_details") return window("postCheckAction", named("postTenon"));
  if (step == "beam_forces") return window("memberCheckAction", named("memberForceTable"));
  if (step == "beam_details")
    return window("memberCheckAction", has("せん断：") || has("仕口」の寸法") ? named("beamJointTable") : has("ボルトの穴") ? named("beamDetail_bolt_diameter_mm") : has("渡りあご") ? named("beamDetail_crossing_down_mm")
                                       : has("ほぞ穴") ? named("beamDetail_post_top_across_mm") : has("断面二次モーメント") ? named("beamDetail_sag_other") : named("beamDetail_beam_side_across_mm"));
  if (step == "sag") return window("memberCheckAction", named("windBeamInputTable"));
  if (step == "eaves") return window("eaveCheckAction", has("の入力の「耐風梁」で") ? named("eaveBeamInput") : has("ふき材") ? named("eaveRoofingInput") : has("軒桁") || has("梁") ? named("eaveBeamInput") : named("eaveTimberRow"));
  if (step == "anchors")
    return window("sillCheckAction", has("コーン状") ? named("sill_cone") : has("座彫り") ? named("sill_counterbore") : has("穴の幅") ? QStringLiteral("sill_hole_") + bolt : has("座金") ? QStringLiteral("sill_") + bolt + QStringLiteral("_washer")
                                     : has("先端") ? QStringLiteral("sillHook_") + bolt : has("定着長さ") ? QStringLiteral("sill_") + bolt + QStringLiteral("_embed_mm") : has("せん断耐力") ? QStringLiteral("sill_") + bolt + QStringLiteral("_shear_kn")
                                                                                          : QStringLiteral("sillSteel_") + bolt);
  if (step == "ground") {
    if (chapter == "pressure" && has("短期許容応力度")) return window("foundationPressureAction", named("fp_qa_short"));
    if (chapter == "ground") return window("groundStressAction", has("液状化") ? named("gs_ground_liquefaction") : named("gs_ground_table_row"));
    return place("structure:2");
  }
  if (step == "foundation") {
    if (has("設計基準強度 Fc")) return window("sillCheckAction", named("sill_fc"));
    if (has("鉄筋の種類")) return window("groundStressAction", named("gs_rebar_grade"));
    if (has("単位の重さ")) return window("foundationPressureAction", named("fp_concrete_unit"));
    if (has("屋根全体の")) return window("foundationPressureAction", named("fp_snow"));
  }
  if (step == "follows" && chapter == "pressure") {  // lane structfig1: what 風圧力 gives, or the person
    if (has("屋根の風の吹上げ")) return window("foundationPressureAction", named("fp_wind_lift"));
    if (has("1 階の下半分に当たる風の力")) return window("foundationPressureAction", has("風の力 Y") ? named("fp_wind_low_y") : named("fp_wind_low_x"));
  }
  if (step == "follows") {  // nothing to type: the chapter's window says how it stands
    return window(structuralChapterAction(chapter).toLatin1().constData(), QString());
  }
  return window(structuralChapterAction(chapter).toLatin1().constData(), QString());
}

namespace {
// The window comes up in its own loop: its field is found once it is there.
// Lane structwalk1: what is under 「いま入れる物」: the rest this window is asked for, and the same answer given in another one.
struct Banner {
  std::vector<StructuralAsk> also;
  QString sameSaid, sameRegion, sameSource;  // of the 多雪区域: what 建物の重さと地震力 holds (general | heavy) and its source
};
void inTheWindow(const QString& field, const QString& text, const std::shared_ptr<bool>& waits, const Banner& more = {}, bool again = false) {
  QTimer::singleShot(again ? 50 : 0, qApp, [field, text, waits, more] {
    if (!*waits) return;  // (it was refused, or it is closed)
    auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
    // (The 「読んでいます…」 of what is worked out before the window comes first, as long as it takes: it is not the window.)
    if (!dialog || !dialog->isVisible() || qobject_cast<QProgressDialog*>(dialog)) return inTheWindow(field, text, waits, more, true);
    if (!text.isEmpty() && !dialog->findChild<QLabel*>(QStringLiteral("structuralDoorBanner")))
      if (auto* box = qobject_cast<QVBoxLayout*>(dialog->layout())) {
        auto* banner = new QLabel(dialog);
        banner->setObjectName(QStringLiteral("structuralDoorBanner"));
        banner->setWordWrap(true);
        banner->setTextFormat(Qt::RichText);
        QString words = QStringLiteral("<b>") + QCoreApplication::translate("StructuralDoors", "いま入れる物：") + QStringLiteral("</b>") + text.toHtmlEscaped();
        if (!more.sameSaid.isEmpty()) words += QStringLiteral("<br>") + more.sameSaid.toHtmlEscaped() + QStringLiteral("　<a href=\"same:\">%1</a>").arg(QCoreApplication::translate("StructuralDoors", "同じ答えを入れる"));
        if (!more.also.empty()) {
          words += QStringLiteral("<br>") + QCoreApplication::translate("StructuralDoors", "この窓で、続けて入れる物（あと %1）：").arg(more.also.size());
          int n = 0;
          for (const auto& a : more.also) {
            if (++n > 6) {
              words += QStringLiteral("<br>・") + QCoreApplication::translate("StructuralDoors", "ほか %1").arg(more.also.size() - 6);
              break;
            }
            QString one = withoutAiWords(a.text);
            if (one.size() > 60) one = one.left(59) + QStringLiteral("…");
            words += QStringLiteral("<br>・") + one.toHtmlEscaped() + QStringLiteral("　<a href=\"field:%1\">%2</a>").arg(a.field, QCoreApplication::translate("StructuralDoors", "この欄へ"));
          }
        }
        banner->setText(words);
        QObject::connect(banner, &QLabel::linkActivated, dialog, [dialog, field, more](const QString& link) {
          if (link.startsWith(QStringLiteral("field:"))) return void(goToField(dialog, link.mid(6)));
          const QString side = field.startsWith(QStringLiteral("post")) ? QStringLiteral("post") : QStringLiteral("member");
          if (auto* region = dialog->findChild<QComboBox*>(side + QStringLiteral("SnowRegion"))) region->setCurrentIndex(std::max(0, region->findData(more.sameRegion)));
          if (auto* source = dialog->findChild<QLineEdit*>(side + QStringLiteral("SnowSource")); source && source->text().trimmed().isEmpty()) source->setText(more.sameSource);
          goToField(dialog, side + QStringLiteral("SnowRegion"));
        });
        banner->setStyleSheet(QStringLiteral("background: #fff4d6; color: #202124; border-left: 4px solid #b06000; padding: 6px;"));
        box->insertWidget(0, banner);
      }
    if (field.isEmpty()) return;
    QTimer::singleShot(0, dialog, [dialog = QPointer<QDialog>(dialog), field] {  // (after the layout took the banner in)
      if (dialog) goToField(dialog, field);
    });
  });
}
}  // namespace

bool sameStructuralWindow(const StructuralDoor& a, const StructuralDoor& b) {
  if (a.members || b.members) return false;
  if (!a.action.isEmpty() || !b.action.isEmpty()) return a.action == b.action;
  return a.place.section(QLatin1Char(':'), 0, 0) == b.place.section(QLatin1Char(':'), 0, 0) && !a.place.isEmpty();
}

QString openStructuralDoor(MainWindow* window, const StructuralDoor& door, const QString& text, const std::vector<doc::ObjectId>& members, const std::vector<StructuralAsk>& also) {
  const QString words = withoutAiWords(text);
  Banner more;
  more.also = also;
  if (door.field == QStringLiteral("memberSnowRegion") || door.field == QStringLiteral("postSnowRegion")) {
    const auto given = nlohmann::json::parse(window->modeler().document().settings().seismicInputs, nullptr, false);
    if (const auto snow = given.is_object() ? given.value("heavy_snow", nlohmann::json()) : nlohmann::json(); snow.is_object() && snow.contains("is") && snow.at("is").is_boolean()) {
      const bool heavy = snow.at("is").get<bool>();
      more.sameRegion = heavy ? QStringLiteral("heavy") : QStringLiteral("general");
      more.sameSource = QString::fromStdString(snow.value("source", std::string()));
      more.sameSaid = QCoreApplication::translate("StructuralDoors", "「建物の重さと地震力」には「%1」と入れてあります（出典：%2）。")
                          .arg(heavy ? QCoreApplication::translate("StructuralDoors", "多雪区域") : QCoreApplication::translate("StructuralDoors", "多雪区域ではない"), more.sameSource);
    }
  }
  const auto waits = std::make_shared<bool>(true);
  if (door.members) {
    std::vector<doc::ObjectId> there;
    for (const auto& id : members)
      if (window->modeler().document().find(id)) there.push_back(id);
    if (door.attributes) {  // lane structux1: the 金物 are the columns': with a 面材 or a 筋かい in the hand the attributes had no field for them
      std::vector<doc::ObjectId> columns;
      for (const auto& id : there) {
        const auto& a = window->modeler().document().find(id)->attributes;
        if (const auto kind = a.find("kind"); kind != a.end() && (kind->second == "column" || kind->second == "through_column")) columns.push_back(id);
      }
      if (!columns.empty()) there = std::move(columns);
    }
    // A 耐力壁 of the 壁量計算 alone has nothing in the model to go to: its line is in that window.
    if (there.empty() && text.contains(QStringLiteral("壁")))
      if (auto* walls = window->findChild<QAction*>(QStringLiteral("wallQuantityAction"))) {
        inTheWindow(QString(), words, waits);
        walls->trigger();
        *waits = false;
        return {};
      }
    if (there.empty()) return QCoreApplication::translate("StructuralDoors", "待っている部材が、モデルにもうありません");
    window->setSelection(there);
    window->viewport().fitObjects(there);
    if (door.attributes) window->showAttributes();
    window->setStatus(door.attributes ? QCoreApplication::translate("StructuralDoors", "%1 本を選びました。右の属性の「柱頭」「柱脚」で金物の記号を選びます").arg(there.size())
                                      : QCoreApplication::translate("StructuralDoors", "%1 本を 3D で選びました：%2").arg(there.size()).arg(words));
    return {};
  }
  if (!door.place.isEmpty()) {
    inTheWindow(door.field, words, waits, more);
    const QString why = window->openInputPlace(door.place);
    *waits = false;
    return why;
  }
  auto* action = door.action.isEmpty() ? nullptr : window->findChild<QAction*>(door.action);
  if (!action) return QCoreApplication::translate("StructuralDoors", "これを入れる窓は、まだありません");
  if (door.field == QStringLiteral("eaveBeamInput")) {  // lane structfig1: which of the house's beams it asks of: they come first in the table there
    std::vector<doc::ObjectId> there;
    for (const auto& id : members)
      if (window->modeler().document().find(id)) there.push_back(id);
    if (!there.empty()) window->setSelection(there);
  }
  inTheWindow(door.field, words, waits, more);
  action->trigger();
  *waits = false;
  return {};
}
}  // namespace sbr::app
