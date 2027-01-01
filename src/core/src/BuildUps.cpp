// The parts' build-ups and their symbols (BuildUps.h).
#include "sbr/doc/BuildUps.h"
#include "sbr/doc/DrawnOnce.h"  // lane wronganswer1
#include "sbr/doc/Counted.h"

#include <algorithm>
#include <cmath>
#include <optional>
#include <set>
#include <tuple>

#include <Bnd_Box.hxx>
#include <nlohmann/json.hpp>

#include "sbr/doc/BuildUpPictures.h"  // lane finishspec1
#include "sbr/doc/Document.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/RoofBoards.h"  // lane panelfix2
#include "sbr/doc/SheetNotes.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SectionDetails.h"
#include "sbr/doc/SheetAgreement.h"

namespace sbr::doc {
namespace {
std::string kindOf(const Object& o) {
  const auto k = o.attributes.find("kind");
  return k == o.attributes.end() ? std::string() : k->second;
}
std::string figure(double v) {
  const long long tenths = std::llround(v * 10.0);
  return std::to_string(tenths / 10) + (tenths % 10 ? "." + std::to_string(std::llabs(tenths % 10)) : std::string());
}
void once(std::vector<std::string>& list, const std::string& word) {
  if (!word.empty() && std::find(list.begin(), list.end(), word) == list.end()) list.push_back(word);
}
// The floor level's name at or under a height (「1FL」).
std::string storeyAt(const Document& document, double z) {
  std::string name;
  double best = -1e300;
  for (const FloorLevel& l : document.settings().levels)
    if (isFloorLevelName(l.name) && l.elevation <= z + 600.0 && l.elevation > best) best = l.elevation, name = levelLabel(document, l.name);
  return name;
}
// Lane drawreview5: which roof it is: the storey it bears over (「2FL の上」), a 下屋 where another roof bears over a higher one.
// Empty when its bearing height or the storeys are not known.
std::string roofPlace(const Document& document, const Object& roof) {
  const auto under = [&](const Object& o) -> const FloorLevel* {
    const auto z = Modeler::roofBearingZ(document, o.id);
    const FloorLevel* best = nullptr;
    for (const FloorLevel& l : document.settings().levels)
      if (z && isFloorLevelName(l.name) && l.elevation < *z - 1000.0 && (!best || l.elevation > best->elevation)) best = &l;
    return best;
  };
  const FloorLevel* storey = under(roof);
  if (!storey) return {};
  const bool lower = std::any_of(document.objects().begin(), document.objects().end(), [&](const Object& o) {
    if (kindOf(o) != "roof" || !document.isVisible(o.id)) return false;
    const FloorLevel* other = under(o);
    return other && other->elevation > storey->elevation + 1.0;
  });
  return (lower ? "下屋 " : "") + levelLabel(document, storey->name) + " の上";
}
// The closed rooms, from the lowest storey, in the order the plans take them.
std::vector<RoomInfo> roomsUpwards(const Document& document) {
  std::vector<RoomInfo> rooms = Modeler::roomsIn(document);
  std::stable_sort(rooms.begin(), rooms.end(),
                   [](const RoomInfo& a, const RoomInfo& b) { return std::llround(a.at.Z() / 1000.0) < std::llround(b.at.Z() / 1000.0); });
  return rooms;
}
std::string joined(const std::vector<std::string>& list) {
  std::string out;
  for (const std::string& s : list) out += (out.empty() ? "" : "・") + s;
  return out;
}
// Lane workset3: places by 「、」: a room's own name has 「・」 in it (「食堂・居間」, 「玄関・ホール」).
std::string placesOf(const std::vector<std::string>& list) {
  std::string out;
  for (const std::string& s : list) out += (out.empty() ? "" : "、") + s;
  return out;
}
}  // namespace

std::map<ObjectId, std::string> roomPlaceNames(const Document& document) {
  std::map<ObjectId, std::string> out;
  std::map<std::string, std::set<std::string>> storeys;  // by the room's name
  const auto rooms = roomsUpwards(document);
  for (const RoomInfo& r : rooms) storeys[r.name].insert(storeyAt(document, r.at.Z()));
  for (const RoomInfo& r : rooms) {
    const std::string storey = storeyAt(document, r.at.Z());
    out[r.id] = r.name + (storeys[r.name].size() > 1 && !storey.empty() ? "（" + storey + "）" : "");
  }
  return out;
}

std::map<ObjectId, std::string> ceilingCodes(const Document& document) {
  std::map<ObjectId, std::string> out;
  std::vector<std::tuple<std::string, std::string, std::string>> kinds;
  for (const RoomInfo& room : roomsUpwards(document)) {
    const Object* marker = document.find(room.id);
    if (!marker) continue;
    const RoomFinish f = roomFinishOf(*marker);
    if (f.ceiling.empty() || f.noCeiling) continue;
    const auto key = std::make_tuple(f.ceiling, f.ceilingBase, f.cornice);
    auto it = std::find(kinds.begin(), kinds.end(), key);
    if (it == kinds.end()) it = kinds.insert(kinds.end(), key);
    out[room.id] = "C" + std::to_string(it - kinds.begin() + 1);
  }
  return out;
}

static BuildUps buildUpsMade(const Document& document) {
  BuildUps out;
  // One build-up, one symbol: a build-up any outer wall has is an outer wall's wherever it is (the wall between a room and the
  // one-storey roof beside it, a curved one), so the rest of the same walls are never listed again as inner ones.
  const auto keyOf = [](const Object& o, const Modeler::LayerUsage& usage) {
    std::string key = usage.setName + "|" + Modeler::insulationText(o);
    for (const auto& l : usage.layers) key += "|" + l.name + " " + figure(l.thickness);
    return key;
  };
  std::set<std::string> outer;
  for (const KanabakariCut& c : kanabakariCandidates(document))
    if (const Object* o = document.find(c.wall))
      if (const auto usage = Modeler::layerUsage(document, *o)) outer.insert(keyOf(*o, *usage));

  struct Part {
    const char* kind;
    const char* letters;
    const char* words;
    int outside;  // a wall: 1 the outer ones, 0 the others; -1: no matter
  };
  static const Part parts[] = {{"roof", "R", "屋根", -1}, {"wall", "W", "外壁", 1}, {"wall", "W", "内壁", 0}, {"slab", "FS", "床の構造", -1}};
  std::map<std::string, int> count;
  for (const Part& part : parts) {
    std::map<std::string, std::size_t> known;  // the build-up -> its place in the list
    for (const Object& o : document.objects()) {
      if (kindOf(o) != part.kind || o.shape.IsNull() || !document.isVisible(o.id)) continue;
      const Bnd_Box box = document.worldBounds(o);
      if (box.IsVoid()) continue;
      double x0, y0, z0, x1, y1, z1;
      box.Get(x0, y0, z0, x1, y1, z1);
      const std::string place = part.kind == std::string("roof") ? roofPlace(document, o) : storeyAt(document, part.kind == std::string("slab") ? z1 : z0);
      const auto usage = writtenLayers(document, o);  // lane panelfix2: a roof's 野地板 as the frame has it
      const bool given = usage && !usage->layers.empty();
      if (part.outside >= 0 && (given && outer.count(keyOf(o, *usage)) > 0) != (part.outside == 1)) continue;
      if (!given) {
        if (part.kind == std::string("slab")) {
          // Lane drawreview5 (例題E: the 1FL's 24 mm board was in no table): its thickness and place; what it is made of is not given.
          const double thick = std::round((z1 - z0) * 10.0) / 10.0;
          const std::string boards = floorBoardsOf(document, o);
          const std::string layers = boards.empty() ? "構成 未入力（モデルの床板の厚さ " + figure(thick) + "）" : boards;
          // Lane codereview14: by the words too: 12 mm of board with a finish of 12 is not a board of 24.
          auto it = std::find_if(out.bareFloors.begin(), out.bareFloors.end(), [&](const BuildUp& b) { return std::abs(b.thickness - thick) < 0.05 && b.layers == layers; });
          if (it == out.bareFloors.end()) {
            BuildUp b;
            b.code = "―";
            b.part = part.words;
            b.layers = layers;
            b.thickness = thick;
            b.insulation = Modeler::insulationText(o);
            if (!boards.empty()) b.cut = layersInWords(boards), std::reverse(b.cut.begin(), b.cut.end());  // (written from its underside)
            it = out.bareFloors.insert(out.bareFloors.end(), std::move(b));
          }
          once(it->places, place);
        } else
          once(out.bare, (part.outside >= 0 ? std::string("壁") : std::string(part.words)) + (place.empty() || part.kind == std::string("roof") ? "" : "（" + place + "）"));
        continue;
      }
      BuildUp b;
      b.part = part.words;
      b.name = usage->setName;
      b.insulation = Modeler::insulationText(o);
      b.insulationApart = (b.insulation.find("（外張り）") != std::string::npos || b.insulation.find("（内張り）") != std::string::npos) &&
                          insulatedLayers(document, o).empty();
      for (const auto& l : usage->layers) {
        b.layers += (b.layers.empty() ? "" : "＋") + l.name + (l.thickness > 0 ? " " + figure(l.thickness) : std::string());
        b.thickness += l.thickness;
        b.cut.push_back({l.name, {}, l.thickness, false});
      }
      // Lane finishspec1: which layer the insulation is in, what each is (a wall's), and the finish on the outside.
      if (b.insulation.find("充填") != std::string::npos)
        for (const std::size_t in : insulatedLayers(document, o))
          if (in < b.cut.size()) b.cut[in].insulated = true;
      if (part.kind == std::string("wall")) {
        const auto it = o.attributes.find("wall_layers");
        const auto roles = nlohmann::json::parse(it == o.attributes.end() ? std::string() : it->second, nullptr, false);
        for (std::size_t i = 0; roles.is_array() && i < roles.size() && i < b.cut.size(); ++i)
          if (roles[i].is_object()) b.cut[i].role = roles[i].value("role", std::string());
      }
      if (part.kind == std::string("roof") || (part.outside == 1 && (b.cut.front().role.empty() || b.cut.front().role == "finish"))) {
        b.finish = b.cut.front().name;
        b.base = b.name.empty() ? b.layers : b.name;  // (which of two build-ups with one finish it is)
      }
      // Lane workset3 (例題K: FS1's 65 mm was in no picture): a floor's with no timbers among its layers is between those under them.
      if (part.kind == std::string("slab") && b.insulation.find("充填") != std::string::npos && insulatedLayers(document, o).empty())
        if (const auto it = o.attributes.find("insulation"); it != o.attributes.end())
          if (const auto in = nlohmann::json::parse(it->second, nullptr, false); in.is_object() && in.contains("thickness_mm") && in.at("thickness_mm").is_number())
            b.insulationUnder = std::max(0.0, in.at("thickness_mm").get<double>());
      const std::string key = keyOf(o, *usage);
      auto it = known.find(key);
      if (it == known.end()) {
        b.code = part.letters + std::to_string(++count[part.letters]);
        it = known.emplace(key, out.list.size()).first;
        out.list.push_back(std::move(b));
      }
      once(out.list[it->second].places, place);
      out.ofObject[o.id] = out.list[it->second].code;
    }
  }

  // The rooms' floor finishes and ceilings.
  const auto rooms = roomsUpwards(document);
  const auto named = roomPlaceNames(document);  // lane workset3
  std::map<std::string, std::size_t> floors, ceilings;
  std::vector<BuildUp> ceilingRows, wallRows;
  std::map<std::string, std::size_t> wallFinishes;  // lane detailrest2
  out.ceilingOf = ceilingCodes(document);
  const auto withBase = [](const std::string& finish, const std::string& base) {
    if (base.empty() && finishIsUnit(finish)) return finish + "（下地なし：製品で納める）";  // lane refcompare4: as the 仕上げ表
    return finish + "＋下地 " + (base.empty() ? "未入力" : base);
  };
  for (const RoomInfo& room : rooms) {
    const Object* marker = document.find(room.id);
    if (!marker) continue;
    const RoomFinish f = roomFinishOf(*marker);
    if (!f.floor.empty()) {
      const std::string key = f.floor + "|" + f.floorBase;
      auto it = floors.find(key);
      if (it == floors.end()) {
        BuildUp b;
        b.code = "FF" + std::to_string(floors.size() + 1);
        b.part = "床の仕上げ";
        b.layers = withBase(f.floor, f.floorBase);
        b.finish = f.floor, b.base = f.floorBase;
        b.cut = layersInWords(f.floorBase.empty() ? f.floor : f.floor + "＋" + f.floorBase);
        it = floors.emplace(key, out.list.size()).first;
        out.list.push_back(std::move(b));
      }
      once(out.list[it->second].places, named.at(room.id));
      out.floorOf[room.id] = out.list[it->second].code;
    }
    if (!f.wall.empty()) {  // lane detailrest2
      const std::string key = f.wall + "|" + f.wallBase;
      auto it = wallFinishes.find(key);
      if (it == wallFinishes.end()) {
        BuildUp b;
        b.code = "WF" + std::to_string(wallFinishes.size() + 1);
        b.part = "壁の仕上げ";
        b.layers = withBase(f.wall, f.wallBase);
        b.finish = f.wall, b.base = f.wallBase;
        it = wallFinishes.emplace(key, wallRows.size()).first;
        wallRows.push_back(std::move(b));
      }
      once(wallRows[it->second].places, named.at(room.id));
      out.wallOf[room.id] = wallRows[it->second].code;
    }
    if (const auto code = out.ceilingOf.find(room.id); code != out.ceilingOf.end()) {
      auto it = ceilings.find(code->second);
      if (it == ceilings.end()) {
        BuildUp b;
        b.code = code->second;
        b.part = "天井";
        b.layers = withBase(f.ceiling, f.ceilingBase) + (f.cornice.empty() ? "" : "、廻り縁 " + f.cornice);
        b.finish = f.ceiling, b.base = f.ceilingBase;
        b.cut = layersInWords(f.ceilingBase.empty() ? f.ceiling : f.ceilingBase + "＋" + f.ceiling);
        it = ceilings.emplace(code->second, ceilingRows.size()).first;
        ceilingRows.push_back(std::move(b));
      }
      once(ceilingRows[it->second].places, named.at(room.id));
    }
  }
  for (BuildUp& b : wallRows) out.list.push_back(std::move(b));
  for (BuildUp& b : ceilingRows) out.list.push_back(std::move(b));
  return out;
}
std::string floorBoardsOf(const Document& document, const Object& slab) {
  if (kindOf(slab) != "slab") return {};
  const Bnd_Box box = document.worldBounds(slab);
  if (box.IsVoid()) return {};
  const gp_Pnt lo = box.CornerMin(), hi = box.CornerMax();
  std::optional<double> top;  // the boards'
  for (const Object& o : document.objects()) {
    if (kindOf(o) != "floor_sheathing" || o.shape.IsNull() || !counted(document, o)) continue;  // lane codereview14: the frame's, hidden or not
    const Bnd_Box b = document.worldBounds(o);
    if (b.IsVoid()) continue;
    const gp_Pnt l = b.CornerMin(), h = b.CornerMax();
    if (std::min(h.X(), hi.X()) - std::max(l.X(), lo.X()) < 100.0 || std::min(h.Y(), hi.Y()) - std::max(l.Y(), lo.Y()) < 100.0) continue;
    if (h.Z() < lo.Z() + 0.6 || l.Z() > hi.Z() - 0.6) continue;               // another storey's
    if (std::abs(l.Z() - lo.Z()) > 0.6 || h.Z() > hi.Z() + 0.6 || (top && std::abs(*top - h.Z()) > 0.6)) return {};
    top = h.Z();
  }
  if (!top) return {};
  // Over the boards up to the storey's FL (its finished face): the finish. Up to another height it is not known.
  const double over = hi.Z() - *top;
  if (over > 0.6 && std::none_of(document.settings().levels.begin(), document.settings().levels.end(),
                                 [&](const FloorLevel& l) { return isFloorLevelName(l.name) && std::abs(l.elevation - hi.Z()) < 0.6; }))
    return {};
  std::string words = "床下地合板（架構）", kind;
  for (const auto& given : Modeler::structuralMaterialsOf(document))
    if (given.role == "floor_sheathing") kind = given.material + (given.grade.empty() ? "" : " " + given.grade);
  return words + (kind.empty() ? std::string() : "：" + kind) + " " + figure(*top - lo.Z()) + (over > 0.6 ? "＋FL までの仕上げ " + figure(over) : std::string());
}

BuildUps buildUps(const Document& document) {  // lane perf7: worked out once while the model stays
  return document.keptButDevices<BuildUps>("build_ups", [&] { return buildUpsMade(document); });
}

draw::Table buildUpTable(const Document& document) {
  const BuildUps all = buildUps(document);
  draw::Table t;
  t.title = kBuildUpTableTitle;
  t.headers = {"記号", "部位", "構成（屋根・壁は外から、床は上から。数字は厚さ mm）", "厚さの計 (mm)", "断熱", "使う所"};
  if (all.list.empty()) return t;
  // Lane drawreview5: the floors without a build-up after those with one (before the rooms' finishes).
  std::vector<BuildUp> list = all.list;
  list.insert(std::find_if(list.begin(), list.end(), [](const BuildUp& b) { return b.part == "床の仕上げ" || b.part == "壁の仕上げ" || b.part == "天井"; }), all.bareFloors.begin(), all.bareFloors.end());
  for (const BuildUp& b : list)
    t.rows.push_back({b.code, b.part, (b.name.empty() ? "" : "【" + b.name + "】") + b.layers, b.thickness > 0 ? figure(b.thickness) : "—",
                      b.insulation.empty() ? "—" : b.insulation, b.places.empty() ? "—" : placesOf(b.places)});
  t.notes.push_back("矩計図・天井伏図は、この表の記号（R 屋根・W 壁・FS 床の構造・FF 床の仕上げ・WF 室の壁の仕上げ・C 天井）で部位を指します。"
                    "基礎伏図の F1 などは基礎の断面の記号で、この表の記号ではありません。");
  if (std::any_of(all.list.begin(), all.list.end(), [](const BuildUp& b) { return std::any_of(b.cut.begin(), b.cut.end(), [](const BuildUp::Layer& l) { return l.thickness > 0; }); }))
    t.notes.push_back("層の絵（切り口）は「部位の構成図」、仕上材のメーカー・品番・色は「仕上材の一覧」にあります。");  // lane finishspec1
  // Lane drawreview5 (例題K: R2 with 90 mm outside read 73.4 as R1): said, the sum stays the layers'.
  std::vector<std::string> apart;
  for (const BuildUp& b : all.list)
    if (b.insulationApart) once(apart, b.code);
  if (!apart.empty())
    t.notes.push_back(joined(apart) + " の外張り・内張りの断熱は層に入っていないので、構成と厚さの計に入れていません。厚さは「断熱」の欄です。");
  // Lane workset3.
  std::vector<std::string> under;
  for (const BuildUp& b : all.list)
    if (b.insulationUnder > 0.0) once(under, b.code);
  if (!under.empty()) t.notes.push_back(joined(under) + " の充填断熱は、床板の下の床組の間に入れます。構成と厚さの計に入れていません。厚さは「断熱」の欄です。");
  // (例題K: 「構造用合板 24」 in FS1 and again under every FF read as two boards)
  std::vector<std::string> both;
  for (const BuildUp& fs : all.list)
    for (const BuildUp& ff : all.list)
      if (fs.part == "床の構造" && ff.part == "床の仕上げ")
        for (const auto& a : fs.cut)
          for (const auto& b : ff.cut)
            if (a.thickness > 0.0 && std::abs(a.thickness - b.thickness) < 0.05 && b.name.find(a.name) != std::string::npos) once(both, a.name + " " + figure(a.thickness));
  if (!both.empty()) t.notes.push_back("FS（床の構造）と FF（床の仕上げ）の両方にある " + joined(both) + " は、同じ 1 枚の板です（二重に張る物ではありません）。");
  if (std::string differs = roofBoardNote(document); !differs.empty()) t.notes.push_back(std::move(differs));  // lane panelfix2
  if (std::string bath = bathFloorWords(document); !bath.empty()) t.notes.push_back(std::move(bath) + "。");  // lane wronganswer1
  if (!all.bare.empty()) t.notes.push_back("構成が未入力で、記号の無い部位：" + joined(all.bare));
  return t;
}
}  // namespace sbr::doc
