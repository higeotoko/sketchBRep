// Lane mcpaudit2 (docs/lanes/mcpaudit2.md): see KeptInputs.h.
#include "KeptInputs.h"

#include <cmath>
#include <stdexcept>

#include "HeightTwoApi.h"
#include "ToldBeside.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"

namespace sbr::api::kept {
namespace {

using json = nlohmann::json;

void must(const Status& s) {
  if (!s) throw std::runtime_error(s.message());
}

std::string attribute(const doc::Object& o, const char* key) {
  const auto it = o.attributes.find(key);
  return it == o.attributes.end() ? std::string() : it->second;
}

json objectOf(const std::string& text) {
  json j = json::parse(text, nullptr, false);
  return j.is_object() ? j : json::object();
}

double number(const json& a, const char* key, const char* where, double low, double high, const char* unit) {
  const std::string name = std::string(where) + "." + key;
  if (!a.contains(key) || !a.at(key).is_number()) throw std::runtime_error(name + "（" + unit + "）を数で渡します");
  const double v = a.at(key).get<double>();
  if (!std::isfinite(v) || v < low || v > high) {
    const auto text = [](double x) {
      const json j = x == std::floor(x) ? json(static_cast<long long>(x)) : json(x);
      return j.dump();
    };
    throw std::runtime_error(name + " は " + text(low) + "〜" + text(high) + " " + unit + " です（渡した値 " + a.at(key).dump() + "）");
  }
  return v;
}

const doc::Object& found(const doc::Modeler& m, const std::string& id) {
  const doc::Object* o = m.document().find(id);
  if (!o) throw std::runtime_error("Object not found: " + id);
  return *o;
}

}  // namespace

void setRoomDaylight(doc::Modeler& m, const json& a) {
  const std::string id = a.at("id").get<std::string>();
  const json now = objectOf(attribute(found(m, id), "room_daylight"));
  must(m.setRoomDaylight(id, a.contains("kind") ? a.at("kind").get<std::string>() : now.value("kind", std::string()),
                         a.contains("ventilation") ? a.at("ventilation").get<std::string>() : now.value("ventilation", std::string())));
}

void setEnergyRoute(doc::Modeler& m, const json& a) {
  std::string route, source;
  int region = 0;
  if (const auto& site = m.document().settings().siteBoundary)
    if (const doc::Object* o = m.document().find(site->outline)) {
      route = attribute(*o, "energy_route");
      source = attribute(*o, "energy_source");
      const std::string kept = attribute(*o, "energy_region");
      region = kept.empty() ? 0 : std::atoi(kept.c_str());
    }
  if (a.contains("route")) route = a.at("route").get<std::string>();
  if (a.contains("region")) region = a.at("region").get<int>();
  if (a.contains("source")) source = a.at("source").get<std::string>();
  must(m.setEnergyRoute(route, region, source));
}

void setInsulation(doc::Modeler& m, const json& a) {
  const auto ids = a.at("ids").get<std::vector<doc::ObjectId>>();
  const auto text = [&](const char* key) { return a.contains(key) ? a.at(key).get<std::string>() : std::string(); };
  const auto value = [&](const char* key) { return a.contains(key) ? a.at(key).get<double>() : 0.0; };
  const auto exposure = a.contains("exposure") ? std::optional<std::string>(text("exposure")) : std::nullopt;
  if (a.contains("material")) {
    must(m.setInsulation(ids, text("material"), value("thickness_mm"), value("conductivity"), value("resistance"), text("placement"),
                         text("source"), text("position"), exposure));
    return;
  }
  bool some = false;
  for (const char* key : {"thickness_mm", "conductivity", "resistance", "placement", "source", "position"}) some = some || a.contains(key);
  if (!some) {
    if (!exposure)
      throw std::runtime_error("変える値がありません。断熱を入れる時は material・thickness_mm・source（と conductivity か resistance）、"
                               "取る時は material: \"\"、外気に接するかだけなら exposure を渡します");
    must(m.setInsulationExposure(ids, *exposure));
    return;
  }
  if (ids.empty()) throw std::runtime_error("ids が空です。断熱を変える壁・床・屋根・天井・基礎の立上りの id を渡します（list_objects）");
  const int before = m.history().groupDepth();
  m.history().beginGroup("Insulation");
  try {
    for (const auto& id : ids) {
      const doc::Object& o = found(m, id);
      const json now = objectOf(attribute(o, "insulation"));
      if (now.empty())
        throw std::runtime_error("「" + o.name + "」にはまだ断熱がありません。初めて入れる時は material・thickness_mm・source も渡します");
      double thickness = now.value("thickness_mm", 0.0), conductivity = now.value("conductivity", 0.0), resistance = now.value("resistance", 0.0);
      const bool thicker = a.contains("thickness_mm") && std::abs(value("thickness_mm") - thickness) > 1e-9;
      if (a.contains("thickness_mm")) thickness = value("thickness_mm");
      if (a.contains("conductivity")) conductivity = value("conductivity");
      if (a.contains("resistance")) {
        resistance = value("resistance");
      } else if (resistance > 0 && (thicker || a.contains("conductivity"))) {
        // The R kept was for the thickness and λ before.
        if (!(conductivity > 0))
          throw std::runtime_error("「" + o.name + "」の熱抵抗 " + now.at("resistance").dump() +
                                   " m²·K/W は前の厚さの値です。新しい厚さの resistance（か conductivity）も渡します");
        resistance = 0;
        tellBeside("「" + o.name + "」の熱抵抗（前の厚さ・λの値）を外しました。熱抵抗は厚さ ÷ 熱伝導率で数えます");
      }
      must(m.setInsulation({id}, now.value("material", std::string()), thickness, conductivity, resistance,
                           a.contains("placement") ? text("placement") : now.value("placement", std::string()),
                           a.contains("source") ? text("source") : now.value("source", std::string()),
                           a.contains("position") ? text("position") : now.value("position", std::string()), exposure));
    }
  } catch (...) {
    m.history().abortTo(before);
    throw;
  }
  m.history().endGroup();
}

void setHeightStudy(doc::Modeler& m, const json& a) {
  if (a.value("clear", false)) {
    must(m.setHeightStudyText("{}"));
    return;
  }
  if (!m.document().settings().siteBoundary) throw std::runtime_error("先に敷地境界を指定します（AI は set_site_boundary）");
  // On from the study there is (for this site: heightStudyToReopen, as the screen opens it); null takes a part away.
  doc::HeightLimitStudy s = doc::heightStudyToReopen(m.document()).value_or(doc::HeightLimitStudy{});
  const auto given = [&](const char* key) { return a.contains(key) && !a.at(key).is_null(); };
  const double tall = 1000000;  // mm: a model's Z within 1 km
  if (given("ground_z")) s.groundZMm = number(a, "ground_z", "set_height_study", -tall, tall, "mm");
  if (a.contains("road")) {
    s.road.reset();
    if (given("road")) {
      const json& r = a.at("road");
      if (!r.is_object()) throw std::runtime_error("road は {edge_z (mm), slope, width_m, distance_m, setback_m} です");
      s.road = doc::HeightLimitStudy::Road{
          number(r, "edge_z", "road", -tall, tall, "mm"), number(r, "slope", "road", 0, 10, "（1.25・1.5 など、水平 1 に対する高さ）"),
          doc::RoadHeightPlaneRange{number(r, "width_m", "road", 0, 200, "m") * 1000, number(r, "distance_m", "road", 0, 200, "m") * 1000,
                                    (r.contains("setback_m") ? number(r, "setback_m", "road", 0, 50, "m") : 0.0) * 1000}};
      if (!(s.road->slope > 0) || !(s.road->range.roadWidthMm > 0) || !(s.road->range.applicationDistanceMm > 0))
        throw std::runtime_error("道路斜線の勾配・幅員・適用距離は 0 より大きい値です");
    }
  }
  if (a.contains("neighbor")) {
    s.neighbor.reset();
    if (given("neighbor")) {
      const json& n = a.at("neighbor");
      if (!n.is_object()) throw std::runtime_error("neighbor は {rise_m, slope} です");
      s.neighbor = doc::HeightLimitStudy::Neighbor{number(n, "rise_m", "neighbor", 0, 100, "m") * 1000,
                                                   number(n, "slope", "neighbor", 0, 10, "（1.25・2.5、水平 1 に対する高さ）")};
      if (!(s.neighbor->slope > 0)) throw std::runtime_error("neighbor.slope は 0 より大きい値です（1.25・2.5 など）");
    }
  }
  if (a.contains("north_rise_m")) {
    s.northRiseMm.reset();
    if (given("north_rise_m")) {
      const double rise = a.at("north_rise_m").get<double>();
      if (rise != 5 && rise != 10)
        throw std::runtime_error("north_rise_m は 5 か 10 です（北側斜線の無い用途地域では、north_rise_m を書きません。前に入れた値を外すのは null）");
      s.northRiseMm = rise * 1000;
    }
  }
  if (given("district")) s.district = a.at("district").get<bool>();
  if (given("single_north_road")) s.singleNorthRoadConfirmed = a.at("single_north_road").get<bool>();
  if (a.contains("boundaries")) {
    s.boundaries.clear();
    if (given("boundaries")) {
      const auto at = [](const json& p) {
        if (!p.is_array() || p.size() != 3 || !p[0].is_number() || !p[1].is_number() || !p[2].is_number())
          throw std::runtime_error("boundaries は [[[x,y,z],[x,y,z]], ...] です（モデルの座標、mm。確かめた隣地境界の辺）");
        return gp_Pnt(p[0].get<double>(), p[1].get<double>(), p[2].get<double>());
      };
      for (const auto& e : a.at("boundaries")) {
        if (!e.is_array() || e.size() != 2) (void)at(json());
        s.boundaries.push_back({at(e[0]), at(e[1])});
      }
    }
  }
  s.roads.clear();  // readStudyRoads: those given, else the stored ones
  height2::readStudyRoads(m.document(), a, s);  // docs/lanes/height2.md
  must(m.setHeightStudyText(doc::heightStudyText(m.document(), s)));
}

json setMaterialTexture(doc::Modeler& m, const std::string& material, const std::string& bytes, const std::string& name, int pixelsWide,
                        int pixelsHigh, const json& a) {
  if (pixelsWide <= 0 || pixelsHigh <= 0)
    throw std::runtime_error("画像として読めません：" + name + "（PNG・JPEG・BMP・GIF のファイルを file に渡します）");
  const doc::Material* now = m.document().findMaterial(material);
  if (!now) throw std::runtime_error("Material not found: " + material);
  doc::Material changed = *now;
  const double ratio = static_cast<double>(pixelsHigh) / pixelsWide;
  // As the screen's (MainWindow::setMaterialTexture): a width already set stays, a new picture starts 1 m wide.
  double width = now->texture ? now->texture->width : 1000.0, height = width * ratio;
  if (a.contains("width")) width = a.at("width").get<double>(), height = width * ratio;
  if (a.contains("height")) {
    height = a.at("height").get<double>();
    if (!a.contains("width")) width = height / ratio;
  }
  if (!(width > 0) || !(height > 0) || width > 1e6 || height > 1e6)
    throw std::runtime_error("width・height は 1 枚の実寸（mm）で、0 より大きく 1,000,000 までの値です");
  changed.texture = doc::MaterialTexture{m.addTextureImage(bytes, name), width, height,
                                         a.contains("colorize") ? a.at("colorize").get<bool>() : now->texture && now->texture->colorize};
  must(m.editMaterial(changed));
  return json{{"width", width}, {"height", height}, {"pixels", {pixelsWide, pixelsHigh}}};
}

}  // namespace sbr::api::kept
