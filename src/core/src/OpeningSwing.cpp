#include "sbr/doc/OpeningSwing.h"

#include <cmath>
#include <cstdio>
#include <optional>
#include <vector>

#include <nlohmann/json.hpp>

#include "sbr/doc/Document.h"
#include "sbr/doc/Schedules.h"

namespace sbr::doc {
struct OpeningSwing::Rooms {
  struct Room {
    RoomInfo info;
    int depth = 1;  // how far in: a hall 0, a 居室 1, a washroom 2, a bath, a toilet, a store 3
  };
  std::vector<Room> list;
};

namespace {
int depthOf(const std::string& name, const std::string& kind) {
  for (const char* word : {"収納", "納戸", "物入", "押入", "クローゼット", "クロゼット", "WIC", "ＷＩＣ", "食品庫", "倉庫", "パントリー"})
    if (name.find(word) != std::string::npos) return 3;
  if (kind == "bath" || kind == "toilet" || kind == "storage") return 3;
  if (kind == "washroom") return 2;
  if (kind == "entrance" || kind == "hall") return 0;
  return 1;
}
bool within(const std::vector<gp_Pnt>& outline, const gp_Pnt& p) {
  bool inside = false;
  for (std::size_t i = 0, j = outline.size() - 1; i < outline.size(); j = i++) {
    const gp_Pnt &a = outline[i], &b = outline[j];
    if ((a.Y() > p.Y()) != (b.Y() > p.Y()) && p.X() < (b.X() - a.X()) * (p.Y() - a.Y()) / (b.Y() - a.Y()) + a.X()) inside = !inside;
  }
  return inside;
}
}  // namespace

OpeningSwing::OpeningSwing(const Document& document) : document_(document) {}
OpeningSwing::~OpeningSwing() = default;

bool OpeningSwing::roomAtFace(const Object& wall, const Modeler::OpeningInfo& opening) const {
  if (!rooms_) {
    rooms_ = std::make_unique<Rooms>();
    for (RoomInfo& r : Modeler::roomsIn(document_)) {
      if (!r.closed || r.centre.size() < 3) continue;
      const Object* marker = document_.find(r.id);
      const RoomFinish finish = marker ? roomFinishOf(*marker) : RoomFinish{};
      const std::string kind = finish.kind.empty() ? guessRoomKind(r.name, finish.use) : finish.kind;
      const int depth = depthOf(r.name, kind);
      rooms_->list.push_back({std::move(r), depth});
    }
  }
  const auto at = [&](const gp_Pnt& p) {
    const Rooms::Room* best = nullptr;
    for (const Rooms::Room& r : rooms_->list) {
      const double z = r.info.at.Z();
      // of the opening's own storey: the highest floor not over its foot
      if (z > opening.storeyZ() + 1.0 || opening.bottom - z > 2500.0 || (best && best->info.at.Z() >= z)) continue;
      if (within(r.info.centre, p)) best = &r;
    }
    return best;
  };
  const gp_Vec away = gp_Vec(opening.normal) * (opening.depth / 2 + 200.0);
  const gp_Pnt middle = opening.center.Translated(gp_Vec(opening.normal) * (-opening.depth / 2));
  const Rooms::Room *face = at(middle.Translated(away)), *back = at(middle.Translated(-away));
  if (face && back) {
    if (face->depth != back->depth) return face->depth > back->depth;
    return face->info.centreArea < back->info.centreArea - 1.0;
  }
  if (face || back) return face != nullptr;
  if (const auto out = Modeler::exteriorWallNormal(document_, wall)) return out->Dot(opening.normal) < 0;
  return false;
}

bool OpeningSwing::roomAtFace(const ObjectId& wall, const std::string& openingId) const {
  const Object* host = document_.find(wall);
  if (!host) return false;
  const auto list = Modeler::openingsIn(document_, wall);
  if (!list) return false;
  for (const Modeler::OpeningInfo& o : *list)
    if (o.id == openingId) return roomAtFace(*host, o);
  return false;
}

std::string swingWords(std::string label, bool exchange) {
  if (!exchange) return label;
  const std::string in = "内開き", out = "外開き";
  if (const auto at = label.find(in); at != std::string::npos) return label.replace(at, in.size(), out);
  if (const auto at = label.find(out); at != std::string::npos) return label.replace(at, out.size(), in);
  return label;
}

std::string swingFittingName(const std::string& fittingJson, bool roomAtFace) {
  const nlohmann::json f = nlohmann::json::parse(fittingJson, nullptr, false);
  if (!f.is_object()) return {};
  const std::string type = f.value("type", std::string());
  const std::string way = (f.value("swing", std::string("in")) == "out") != roomAtFace ? "外開き" : "内開き";
  if (type == "swing_single") return std::string("片開き ") + (f.value("hinge", std::string("left")) == "right" ? "右吊元" : "左吊元") + "・" + way;
  if (type == "swing_double") return "両開き " + way;
  if (type == "swing_unequal") {
    const double child = f.value("child", 300.0);
    char text[48];
    std::snprintf(text, sizeof text, "（子扉 %g）", child);
    return "親子開き " + way + (std::abs(child - 300.0) > 0.5 ? text : "");
  }
  if (type == "folding") return (f.value("fold", std::string()) == "both" ? "折れ戸 両側へたたむ・" : "折れ戸 ") + way;
  return {};
}
}  // namespace sbr::doc
