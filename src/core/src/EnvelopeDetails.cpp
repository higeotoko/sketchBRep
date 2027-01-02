#include "sbr/doc/EnvelopeDetails.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <utility>
#include <vector>

#include <Bnd_Box.hxx>
#include <gp_Pnt.hxx>
#include <gp_Trsf.hxx>
#include <BRep_Tool.hxx>
#include <TopExp_Explorer.hxx>
#include <TopoDS.hxx>
#include <TopoDS_Vertex.hxx>

#include <map>
#include <set>

#include <nlohmann/json.hpp>

#include "sbr/ConstructionRoofParts.h"  // lane roofux1fix
#include "sbr/doc/HouseWords.h"  // lane housefix2
#include "sbr/ConstructionQuantity.h"  // lane structdraw (A-10)
#include "sbr/doc/BuildUps.h"  // lane drawreview5
#include "sbr/doc/ColumnCheck.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/FireEnvelope.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/RoofBoards.h"  // lane panelfix2
#include "sbr/doc/RoofLayers.h"  // docs/lanes/rooflayers.md
#include "sbr/doc/Roofing.h"  // docs/lanes/owner-small.md
#include "sbr/doc/SheetAgreement.h"

#include "ThicknessText.h"  // lane tablefix

namespace sbr::doc {
namespace {

std::string kindOf(const Object& o) {
  const auto k = o.attributes.find("kind");
  return k == o.attributes.end() ? std::string() : k->second;
}

std::string mm(double v) {
  char text[32];
  std::snprintf(text, sizeof text, "%.0f", v);
  return text;
}

struct Box {
  double x0 = 0, y0 = 0, z0 = 0, x1 = 0, y1 = 0, z1 = 0;
};

std::optional<Box> boxOf(const Document& document, const Object& o) {
  if (o.shape.IsNull()) return std::nullopt;
  const Bnd_Box b = document.worldBounds(o);
  if (b.IsVoid()) return std::nullopt;
  Box out;
  b.Get(out.x0, out.y0, out.z0, out.x1, out.y1, out.z1);
  return out;
}

}  // namespace

std::optional<EnvelopeDetail> eaveDetail(const Document& document) {
  // The roof that reaches furthest to -Y (the southmost eave) and the outer wall under it.
  const Object* roof = nullptr;
  Box roofBox;
  for (const Object& o : document.objects()) {
    if (kindOf(o) != "roof" || !document.isVisible(o.id)) continue;
    const auto b = boxOf(document, o);
    if (b && (!roof || b->y0 < roofBox.y0)) {
      roof = &o;
      roofBox = *b;
    }
  }
  if (!roof) return std::nullopt;
  const Object* wall = nullptr;
  Box wallBox;
  for (const Object& o : document.objects()) {
    if (kindOf(o) != "wall" || !document.isVisible(o.id)) continue;
    const auto b = boxOf(document, o);
    if (!b || b->x1 - b->x0 < b->y1 - b->y0) continue;  // a wall running along X (its face to -Y)
    if (b->x1 < roofBox.x0 || b->x0 > roofBox.x1 || b->y0 < roofBox.y0) continue;  // under the roof
    if (b->z1 < roofBox.z0 - 1500 || b->z1 > roofBox.z1) continue;                // its top near the eave
    // The southmost such wall; of two, the taller (the one the eave stands on). Lane sheeteyes1: of walls on one line, compared
    // by their middles: a window's frame proud of the lower storey's face made that wall the southmost, and the detail was cut
    // through the 下屋 beside the eave (例題F: 「軒の出 600」 over nothing).
    const double line = (b->y0 + b->y1) / 2, lineNow = (wallBox.y0 + wallBox.y1) / 2;
    if (!wall || line < lineNow - 300.0 || (std::abs(line - lineNow) <= 300.0 && b->z1 > wallBox.z1 + 1.0)) {
      wall = &o;
      wallBox = *b;
    }
  }
  if (!wall) return std::nullopt;
  // Lane sheets3 (製図レビュー3 N-4): the 軒の出 from the line the roof bears on, as every sheet gives it (the elevations, the
  // 矩計図 and the 種類の表 read the roof's own value: from its outline, the walls' 通り芯). It was from the middle of the wall's
  // box here (735 for the 750 of the others: the wall's layers are not even about its 通り芯) and from the outer face in the
  // table (654). Without an outline under the wall: the box's middle, as before.
  double bearing = (wallBox.y0 + wallBox.y1) / 2;
  if (const auto stored = roof->attributes.find("roof_spec"); stored != roof->attributes.end()) {
    const auto j = nlohmann::json::parse(stored->second, nullptr, false);
    if (j.is_object() && j.contains("outline") && j.at("outline").is_array()) {
      const gp_Trsf w = document.worldTransform(*roof);
      double best = 1e300;
      for (const auto& corner : j.at("outline"))
        if (corner.is_array() && corner.size() >= 2 && corner[0].is_number() && corner[1].is_number()) {
          const gp_Pnt p = gp_Pnt(corner[0].get<double>(), corner[1].get<double>(), 0).Transformed(w);
          if (p.X() >= wallBox.x0 - 1 && p.X() <= wallBox.x1 + 1) best = std::min(best, p.Y());
        }
      if (best >= roofBox.y0 && best <= wallBox.y1 + 1) bearing = best;
    }
  }

  // The section through the wall, seen from +X (its outside, -Y, on the left).
  // Lane draw4 (製図レビュー 3 N-5; JIS A 0150:1999 12.1「断面の見る位置と方向…は、伝達する情報のニーズに合わせて選ぶ」, the
  // 矩計図's own rule, SectionDetails.cpp cutAlong): where the wall is as it mostly is (一般部): its middle, else the
  // nearest of 3/8, 5/8, 1/4, 3/4, 1/8, 7/8 of it that is clear of the walls across it within the strip the detail shows
  // (a wall in the cut's plane was drawn as one cut face: the room behind the eave all the timber's cross), of its
  // openings, and of the posts standing in it (a post cut along its length is a column, not the wall); then clear of the
  // walls and openings only; else its middle.
  const double from = std::max(wallBox.x0, roofBox.x0), to = std::min(wallBox.x1, roofBox.x1);  // lane sheeteyes1: under the roof
  double x = (from + to) / 2;
  {
    const double y0 = roofBox.y0 - 300, y1 = wallBox.y1 + 1500;
    std::vector<std::pair<double, double>> across, openings, posts;  // (centre, half width) along X
    for (const Object& o : document.objects()) {
      if (&o == wall || !document.isVisible(o.id)) continue;
      const auto b = boxOf(document, o);
      // within the heights the detail shows (from below the wall's top to over the eave)
      const double z0 = std::min(roofBox.z0, wallBox.z1) - 1200, z1 = std::max(roofBox.z0, wallBox.z1) + 900;
      if (!b || b->z1 < z0 || b->z0 > z1) continue;
      const std::string kind = kindOf(o);
      if (kind == "wall" && b->y1 - b->y0 > b->x1 - b->x0 && b->y1 > y0 && b->y0 < y1)
        across.push_back({(b->x0 + b->x1) / 2, (b->x1 - b->x0) / 2 + 150.0});
      const bool post = o.attributes.count("frame_key") && (kind == "column" || kind == "through_column" || kind == "stud");
      if (post && b->y1 > wallBox.y0 - 1 && b->y0 < wallBox.y1 + 1) posts.push_back({(b->x0 + b->x1) / 2, (b->x1 - b->x0) / 2 + 30.0});
      // a beam running across the wall (along Y) in the strip: cut along its length too
      if (o.attributes.count("frame_key") && !post && b->y1 - b->y0 > 3 * (b->x1 - b->x0) && b->y1 > y0 && b->y0 < y1)
        posts.push_back({(b->x0 + b->x1) / 2, (b->x1 - b->x0) / 2 + 30.0});
    }
    if (const auto made = Modeler::openingsIn(document, wall->id))
      for (const auto& op : *made) openings.push_back({op.center.X(), op.width / 2 + 100.0});
    const auto clearOf = [](double at, const std::vector<std::pair<double, double>>& things) {
      return std::none_of(things.begin(), things.end(), [&](const auto& t) { return std::abs(at - t.first) < t.second; });
    };
    bool found = false;
    for (const bool withPosts : {true, false})
      for (const double f : {0.5, 0.375, 0.625, 0.25, 0.75, 0.125, 0.875}) {
        if (found) break;
        const double at = from + (to - from) * f;
        if (clearOf(at, across) && clearOf(at, openings) && (!withPosts || clearOf(at, posts))) {
          x = at;
          found = true;
        }
      }
  }
  const double eaveZ = roofBox.z0;
  draw::ViewSpec spec = draw::sectionView(gp_Pnt(x, (wallBox.y0 + wallBox.y1) / 2, eaveZ), gp_Dir(1, 0, 0));
  spec.title = "外壁・軒先の断面";
  spec.paperScale = 20;
  spec.hatchScale = 20;
  spec.layerLineWidth = 0.35;  // docs/lanes/rooflayers.md: the layers told apart at 1:20 (the pen's own 0.25; the cut 0.5)
  spec.insulation = true;      // docs/lanes/rooflayers.md: the insulation in its layer (walls, the ceiling's 天井断熱・桁上断熱)
  spec.sectionDepth = 200;
  spec.grid = false;
  spec.levels = false;
  // The window: from the eave's edge (and a little past it) to well inside the wall, from below the wall's top to above
  // the roof's edge.
  const auto uv = [&](double y, double z) {
    const gp_Vec d(spec.frame.Location(), gp_Pnt(x, y, z));
    return gp_Pnt2d(d.Dot(gp_Vec(spec.frame.XDirection())), d.Dot(gp_Vec(spec.frame.YDirection())));
  };
  const gp_Pnt2d a = uv(roofBox.y0 - 300, std::min(eaveZ, wallBox.z1) - 1200);
  const gp_Pnt2d b = uv(wallBox.y1 + 1500, std::max(eaveZ, wallBox.z1) + 900);
  spec.window = std::array<double, 4>{std::min(a.X(), b.X()), std::min(a.Y(), b.Y()), std::max(a.X(), b.X()),
                                      std::max(a.Y(), b.Y())};
  auto made = draw::makeView(document, spec);
  if (!made) return std::nullopt;
  EnvelopeDetail out;
  out.view = std::move(*made);
  out.view.spec.title = "構造詳細図（外壁・軒先の断面）";
  // Lane houses2: a verge is said to be one (lane codereview2: on the drawing as in its table).
  double lowEdge = 1e300, highEdge = -1e300;
  for (TopExp_Explorer e(roof->shape, TopAbs_VERTEX); e.More(); e.Next()) {
    const gp_Pnt p = BRep_Tool::Pnt(TopoDS::Vertex(e.Current())).Transformed(document.worldTransform(*roof));
    if (p.Y() > roofBox.y0 + 30.0) continue;
    lowEdge = std::min(lowEdge, p.Z());
    highEdge = std::max(highEdge, p.Z());
  }
  const bool verge = highEdge - lowEdge > 600.0;  // the edge climbs: a gable
  // Lane structdraw (A-10): a detail says what it draws (詳細図の慣行): the wall's centre line (通り芯), the eaves' reach from
  // it, the frame's members it cuts by their names and sections (as the 矩計図 names them), and that the wall goes on below.
  {
    draw::View& view = out.view;
    const double core = bearing;
    const double low = std::min(eaveZ, wallBox.z1) - 1100, high = std::max(eaveZ, wallBox.z1) + 800;
    draw::Item axis;
    axis.kind = draw::Item::Kind::Line;
    axis.pen = draw::Pen::Grid;
    axis.points = {uv(core, low), uv(core, high)};
    view.items.push_back(axis);
    view.bracingMarks.push_back(draw::View::BracingMark::led(uv(core, high).Translated(gp_Vec2d(0, 3.0 * 20)), uv(core, high), "外壁の通り芯", 2.5));
    if (core - roofBox.y0 > 1.0)
      view.dimensions.push_back({uv(roofBox.y0, eaveZ), uv(core, eaveZ), gp_Vec2d(0, -std::max(0.0, eaveZ - low) * 0.5),
                                 (verge ? "けらばの出 " : "軒の出 ") + mm(core - roofBox.y0)});
    std::map<std::string, std::pair<double, std::pair<gp_Pnt2d, std::string>>> nearest;
    static const std::set<std::string> kNamed = {"eave_beam", "rafter", "purlin", "roof_beam", "sloped_beam", "eave_arm", "verge_arm", "fascia", "rim_beam",
                                                 "floor_beam", "column", "through_column", "stud"};
    if (const auto taken = construction::takeOff(document)) {
      const auto report = nlohmann::json::parse(*taken, nullptr, false);
      for (const auto& part : report.is_object() ? report.value("parts", nlohmann::json::array()) : nlohmann::json::array()) {
        const std::string role = part.value("role", std::string());
        if (!kNamed.count(role)) continue;
        const Object* o = document.find(part.value("id", std::string()));
        if (!o || !document.isVisible(o->id)) continue;
        const auto b = boxOf(document, *o);
        if (!b || b->x0 > x + 1 || b->x1 < x - 1) continue;  // not cut here
        if (b->y1 < roofBox.y0 - 300 || b->y0 > wallBox.y1 + 1500 || b->z1 < low || b->z0 > high) continue;
        const double y = std::clamp((b->y0 + b->y1) / 2, roofBox.y0, wallBox.y1 + 1500),
                     z = std::clamp((b->z0 + b->z1) / 2, low + 100, high - 100);
        const double distance = std::abs(y - core) + std::abs(z - eaveZ) * 0.5;
        const std::string words = part.value("role_name", role) + " " + part.value("section", std::string());
        auto it = nearest.find(role);
        if (it == nearest.end() || distance < it->second.first) nearest[role] = {distance, {uv(y, z), words}};
      }
    }
    for (const auto& [role, found] : nearest) view.members.push_back({found.second.first, found.second.second});
    for (const auto& line : construction::roofPartLines(document))  // lane roofmat1: the ones cut here
      if (line.role == "roof_sheathing" || (line.role == "verge_arm") == verge) view.calculationNotes.push_back(line.name + "（架構の部材）：" + line.words + "。");
    if (nearest.count("fascia")) view.calculationNotes.push_back(construction::kEaveFlashingNote);  // lane roofux1fix
    view.calculationNotes.push_back(std::string("外壁の下は省略（全体は矩計図）。") + (verge ? "この断面は妻側です。けらばの出" : "軒の出") + "は外壁の通り芯から屋根の端まで。");
    if (std::string note = shieldedEavesNote(document); !note.empty()) view.calculationNotes.push_back(std::move(note));  // lane permitread2
  }

  // The table of the build-ups.
  draw::Table& t = out.table;
  t.title = "外壁・屋根の構成";
  t.headers = {"部位", "層（外から・上から）", "厚さ (mm)", "断熱"};
  const auto layers = [&](const Object& o, const std::string& part) {
    const auto usage = writtenLayers(document, o);
    if (!usage || usage->layers.empty()) {
      t.rows.push_back({part, kindOf(o) == "roof" ? "層の入力なし（屋根のプロパティの「屋根の構成」で選ぶと出ます）"
                                             : "層の入力なし（種類で層を決めると出ます）", "", ""});
      return;
    }
    const std::string insulation = Modeler::insulationText(o);
    const std::vector<std::size_t> in = insulatedLayers(document, o);  // lane drawpolish1: beside the layer it is in
    for (std::size_t i = 0; i < usage->layers.size(); ++i)
      t.rows.push_back({i == 0 ? part + (usage->setName.empty() ? "" : "（" + usage->setName + "）") : "", usage->layers[i].name,
                        thicknessText(usage->layers[i].thickness), i == (in.empty() ? 0 : in.front()) ? insulation : ""});
  };
  layers(*wall, "外壁");
  // Lane drawreview5: every roof build-up of the house (例題K: the 下屋's own insulation was on no row), each said where it is;
  // one build-up: 「屋根」 alone, as before.
  const BuildUps codes = buildUps(document);
  const auto codeOf = [&](const Object& o) {
    const auto it = codes.ofObject.find(o.id);
    return it == codes.ofObject.end() ? std::string() : it->second;
  };
  std::vector<std::pair<const BuildUp*, const Object*>> otherRoofs;
  std::string roofWords = "屋根";
  bool insulationApart = false;
  for (const BuildUp& b : codes.list) {
    if (b.code == codeOf(*wall) || b.code == codeOf(*roof)) insulationApart = insulationApart || b.insulationApart;
    if (b.part != "屋根" || b.code == codeOf(*roof)) continue;
    for (const Object& o : document.objects())
      if (codeOf(o) == b.code) {
        otherRoofs.push_back({&b, &o});
        insulationApart = insulationApart || b.insulationApart;
        break;
      }
  }
  const auto roofPart = [](const BuildUp& b) {
    std::string places;
    for (const std::string& p : b.places) places += (places.empty() ? "・" : "、") + p;
    return "屋根" + places;
  };
  if (!otherRoofs.empty())
    for (const BuildUp& b : codes.list)
      if (b.code == codeOf(*roof)) roofWords = roofPart(b);
  layers(*roof, roofWords);
  // docs/lanes/rooflayers.md (A3-4): the insulation of the ceilings under this roof, as a layer of its own.
  for (const ObjectId& c : insulatedCeilingsUnder(document, *roof))
    if (const Object* ceiling = document.find(c)) {
      const auto layer = ceilingInsulationLayer(document, *ceiling);
      t.rows.push_back({layer && layer->position == "beam_top" ? "桁上の断熱" : "天井の断熱", Modeler::insulationText(*ceiling),
                        layer ? thicknessText(layer->thickness) : "", layer && layer->position == "beam_top" ? "外皮（桁上断熱）" : "外皮（天井断熱）"});
      break;  // one: the table is the eave's
    }
  for (const auto& [b, o] : otherRoofs) layers(*o, roofPart(*b));
  // docs/lanes/rooflayers.md (A8-6): the roofing and how it is fixed, from the build-up chosen for the roof.
  const construction::RoofType* roofType = roofTypeOf(*roof);
  // docs/lanes/owner-small.md: which one was used, and 要確認 when the two disagree.
  const RoofingText roofing = roofingText(document, {roof});
  t.rows.push_back({"屋根ふき材の種別", roofing.text, "", roofing.state == "要確認" ? "要確認：" + roofing.note : ""});
  if (roofType) {
    // docs/lanes/smallrules.md (A8-6): a tile roof's 平部 against the region's V0.
    const TileFastening tiles = tileFastening(document, *roof);
    for (std::size_t i = 0; i < roofType->fixing.size(); ++i) {
      if (roofType->fixing[i].rfind("けらば：", 0) == 0 && !roofHasVerge(*roof)) continue;  // lane housefix2: a 寄棟 has none
      const bool flat = tiles.tile && roofType->fixing[i].rfind("平部：", 0) == 0;
      t.rows.push_back({i == 0 ? "屋根ふき材の取付け" : "", flat ? tiles.line : roofType->fixing[i], "",
                        flat && tiles.state == "要確認" ? "要確認" : ""});
    }
  } else {
    t.rows.push_back({"屋根ふき材の取付け", "未入力（屋根のプロパティの「屋根の構成」で選ぶと、告示109号 第1 の取付けを書きます）", "", ""});
  }
  // Lane houses2: the wall's outer face from its layers (its box's edge is a window's frame proud of it: 484 for the 504), and
  // a verge said to be one (例題K's southmost side is the gable: 「軒の出 450」 for a house whose eaves are 600).
  double face = wallBox.y0;
  if (const auto layers = wall->attributes.find("wall_layers"); layers != wall->attributes.end()) {
    const auto j = nlohmann::json::parse(layers->second, nullptr, false);
    double out = 0;
    bool core = false;
    if (j.is_array())
      for (const auto& l : j) {
        const double thickness = l.value("thickness", 0.0);
        if (l.value("role", std::string()) == "core") {
          out += thickness / 2, core = true;
          break;
        }
        out += thickness;
      }
    if (core && bearing - out >= wallBox.y0 - 1.0) face = bearing - out;
  }
  t.rows.push_back({verge ? "けらばの出" : "軒の出", mm(std::max(0.0, bearing - roofBox.y0)) + "（外壁の通り芯から。外壁の外面から " +
                                 mm(std::max(0.0, face - roofBox.y0)) + "）" + (verge ? "。この断面は妻側です（軒の出は矩計図・立面図）" : ""), "", ""});
  // docs/lanes/firedraw.md (A8-6): the fire construction as chosen (構造・材料の入力 › 防火の仕様, set_fire_envelope).
  const FireEnvelope fire = fireEnvelopeOf(document);
  // Lane sectab (例題H の 2 回目の比べ E・申7): nothing chosen where no rule applies (stage 10's row 対象外: a 法22条区域's eaves)
  // is 「対象外（why）」, not 「未入力」 (there is nothing to give). 未入力 only where the rule applies or is not known.
  const std::vector<PermitCheck> fireChecks = fireEnvelopeChecks(document);
  const auto chosen = [&](const std::string& code, const std::string& cert, const std::string& checkItem) {
    const FireSpecOption* o = fireSpecOption(code);
    if (!o) {
      for (const PermitCheck& c : fireChecks)
        if (c.item.rfind(checkItem, 0) == 0 && c.state == "対象外") {
          std::string why = c.details.substr(0, c.details.find('\n'));
          if (const auto said = why.find("この部分の構造の規定は掛かりません"); said != std::string::npos) why.erase(said);
          if (const auto stop = why.find("。"); stop != std::string::npos) why.erase(stop);  // its first sentence: the zone and scale
          while (why.size() >= 3 && why.compare(why.size() - 3, 3, "。") == 0) why.erase(why.size() - 3);
          return "対象外（" + why + "）";
        }
      return std::string("未入力（構造・材料の入力 › 防火の仕様）");
    }
    return o->label + "（" + o->basis + (o->certified ? "　認定 " + cert : std::string()) + "）";
  };
  t.rows.push_back({"外壁の防火の仕様", chosen(fire.wall, fire.wallCert, "外壁の防火"), "", ""});
  // Lane auditfix2 (審査の目 B-5): with the 軒天's words when no fire construction is chosen, and 「対象外」 said together with the
  // construction still to be written (the elevations of a 法22条区域 state the 軒裏 all the same).
  std::string eaveWords = chosen(fire.eave, fire.eaveCert, "軒裏の防火");
  if (!fireSpecOption(fire.eave)) {
    if (const std::string soffit = soffitWords(document); !soffit.empty()) eaveWords = soffit + "（外部仕上げの軒天）";
    else if (eaveWords.rfind("対象外", 0) == 0 && !fireSpreadWalls(document).walls.empty())
      eaveWords += "。立面図に書く構造は未入力（防火の仕様）";
  }
  t.rows.push_back({"軒裏の防火の仕様", eaveWords, "", ""});
  t.rows.push_back({"屋根の防火の仕様", chosen(fire.roof, fire.roofCert, "屋根の構造"), "", ""});
  const FireLayerReview review = fireLayerReview(document);
  if (review.state == "参考値内" || review.state == "要確認") {
    std::string text = "参考値内（" + review.compared + "）";
    for (const auto& issue : review.issues)
      if (issue.wall == wall->id) text = "要確認：" + issue.text + "（仕様は " + review.compared + "）";
    if (text.rfind("参考値内", 0) == 0 && !review.issues.empty())
      text = "この壁は参考値内。ほかの外壁 " + std::to_string(review.issues.size()) + " 枚が要確認（外壁の層と防火の仕様）";
    t.rows.push_back({"外壁の層と仕様", text, "", ""});
  }
  t.notes = {"層はモデルの外壁と屋根の種類から。断面は構造詳細図（外壁・軒先の断面）（1:20）。",
             "防火の仕様は構造・材料の入力の「防火の仕様」で選んだ物（層から自動では当てていない）。地域・規模による要否と延焼のおそれの"
             "ある部分の照合は、外壁・軒裏・開口部の延焼確認の表。"};
  if (insulationApart) t.notes.push_back("外張り・内張りの断熱は層に入っていません。厚さは「断熱」の欄です。");
  std::vector<ObjectId> shown = {roof->id, wall->id};
  for (const auto& [b, o] : otherRoofs) shown.push_back(o->id);
  if (const std::string over = insulationDepthWarning(document, shown); !over.empty())  // lane sheeteyes1
    t.notes.push_back("要確認：" + over);
  if (roofType) {
    t.notes.insert(t.notes.end(), roofType->notes.begin(), roofType->notes.end());
    t.notes.push_back(construction::roofFixingBasis());
  }
  // Lane sheets3 (製図レビュー3 N-11): the 厚さ and 断熱 of a row that has none (the roofing, the 軒の出, the fire specs) read
  // 「―」: the table's second page (its right columns) was blank down most of its rows.
  bool dashed = false;
  for (auto& row : t.rows)
    for (std::size_t c = 2; c < row.size(); ++c)
      if (row[c].empty() && !row[0].empty()) {
        row[c] = "―";
        dashed = true;
      }
  if (dashed) t.notes.push_back("―：該当なし。");
  return out;
}

}  // namespace sbr::doc
