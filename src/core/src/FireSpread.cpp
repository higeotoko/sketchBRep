#include "sbr/doc/FireSpread.h"
#include "KeptArguments.h"  // lane fuzz1
#include "sbr/doc/BayWindow.h"  // docs/lanes/baywindow.md
#include "sbr/doc/OpenAir.h"  // lane drawreview7b
#include "sbr/doc/Region.h"
#include "sbr/doc/Schedules.h"  // lane persona1a: levelLabel

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>
#include <nlohmann/json.hpp>

#include <BRepAlgoAPI_Common.hxx>
#include <BRepAlgoAPI_Fuse.hxx>
#include <BRepBuilderAPI_MakeEdge.hxx>
#include <BRepBuilderAPI_MakeFace.hxx>
#include <BRepBuilderAPI_MakePolygon.hxx>
#include <BRepBuilderAPI_MakeWire.hxx>
#include <BRepExtrema_DistShapeShape.hxx>
#include <BRep_Builder.hxx>
#include <GC_MakeArcOfCircle.hxx>
#include <ShapeUpgrade_UnifySameDomain.hxx>
#include <Standard_Failure.hxx>
#include <TopExp_Explorer.hxx>
#include <TopTools_ListOfShape.hxx>
#include <TopoDS_Compound.hxx>
#include <TopoDS_Wire.hxx>

#include "sbr/doc/Modeler.h"
#include "sbr/doc/WallLevel.h"
#include "sbr/doc/Zoning.h"  // lane twozones1
#include "sbr/WallTypes.h"
#include <TopoDS_Edge.hxx>
#include <TopoDS_Face.hxx>

namespace sbr::doc {

std::string fireSpreadHandling(const Document& document) {
  const Region* r = regionOf(document);
  return r ? r->fireSpreadSource.url : std::string();
}

namespace {
using Json = nlohmann::json;
using Line = std::array<gp_Pnt, 2>;
constexpr const char* kAttr = "fire_spread_conditions";

std::string attr(const Object& object, const char* name) {
  const auto at = object.attributes.find(name);
  return at == object.attributes.end() ? std::string() : at->second;
}

gp_Pnt flat(const gp_Pnt& p) { return gp_Pnt(p.X(), p.Y(), 0); }

std::optional<std::size_t> roadIndex(const SiteBoundaryGeometry& geometry, const std::optional<Line>& road);

Json basisRecord(const SiteBoundary& site, const SiteBoundaryGeometry& geometry) {
  Json perimeter = Json::array();
  for (const auto& p : geometry.vertices) perimeter.push_back({p.X(), p.Y(), p.Z()});
  Json road;
  if (site.road) road = {{"edge", site.road->localEdge}, {"width", site.road->widthMm},
                        {"kind", site.road->kind}, {"source", site.road->source}};
  Json out = {{"vertices", perimeter}, {"site_source", site.source}, {"road", road}};
  // docs/369: a corner site's other roads (only when there are some, so a record kept before stays the same).
  for (const auto& other : site.otherRoads)
    out["other_roads"].push_back({{"edge", other.localEdge}, {"width", other.widthMm}, {"kind", other.kind},
                                  {"source", other.source}});
  return out;
}

// docs/369: the outline's edge numbers of every road (the first road first) with its width.
std::vector<std::pair<std::size_t, double>> roadIndices(const Document& document, const SiteBoundaryGeometry& geometry) {
  std::vector<std::pair<std::size_t, double>> out;
  for (const auto& r : document.siteRoadEdges(geometry))
    if (const auto i = roadIndex(geometry, r.edge)) out.emplace_back(*i, r.road->widthMm);
  return out;
}

std::optional<std::size_t> roadIndex(const SiteBoundaryGeometry& geometry, const std::optional<Line>& road) {
  if (!road) return std::nullopt;
  const auto a = std::find_if(geometry.vertices.begin(), geometry.vertices.end(), [&](const gp_Pnt& p) {
    return p.Distance((*road)[0]) <= tolerance::kLinear;
  });
  if (a == geometry.vertices.end()) return std::nullopt;
  return static_cast<std::size_t>(a - geometry.vertices.begin());
}

Line perimeterLine(const SiteBoundaryGeometry& geometry, std::size_t i) {
  return {flat(geometry.vertices[i]), flat(geometry.vertices[(i + 1) % geometry.vertices.size()])};
}

FireSpreadStudy::Basis roadCenter(const SiteBoundaryGeometry& geometry, std::size_t i, double width) {
  const Line edge = perimeterLine(geometry, i);
  const gp_Pnt origin = edge[0];
  const gp_Vec along = gp_Vec(edge[0], edge[1]).Normalized();
  double winding = 0, extent = width + 5000;
  for (std::size_t j = 0; j < geometry.vertices.size(); ++j) {
    const Line side = perimeterLine(geometry, j);
    const gp_Vec a(origin, side[0]), b(origin, side[1]);
    winding += a.Crossed(b).Z();
    extent = std::max(extent, std::abs(a.Dot(along)) + 5000);
  }
  const gp_Vec left(-along.Y(), along.X(), 0);
  const gp_Pnt mid = origin.Translated(left * (winding > 0 ? -width / 2 : width / 2));
  return {{mid.Translated(-along * extent), mid.Translated(along * extent)}, true,
          {mid, mid.Translated(gp_Vec(edge[0], edge[1]))}};
}

TopoDS_Shape contour(const FireSpreadStudy& study, const SiteBoundaryGeometry& geometry, double distance,
                     TopoDS_Shape& clippedBand) {
  BRepBuilderAPI_MakePolygon perimeter;
  for (const auto& point : geometry.vertices) perimeter.Add(flat(point));
  perimeter.Close();
  const TopoDS_Face site = BRepBuilderAPI_MakeFace(perimeter.Wire()).Face();
  TopoDS_Shape region;
  for (const auto& basis : study.bases) {
    const auto& [a, b] = basis.line;
    const gp_Vec shift = gp_Vec(a, b).Normalized() * distance;
    const gp_Vec side(-shift.Y(), shift.X(), 0);
    const gp_Pnt al = a.Translated(side), bl = b.Translated(side);
    const gp_Pnt ar = a.Translated(-side), br = b.Translated(-side);
    BRepBuilderAPI_MakeWire wire;
    wire.Add(BRepBuilderAPI_MakeEdge(al, bl).Edge());
    wire.Add(BRepBuilderAPI_MakeEdge(GC_MakeArcOfCircle(bl, b.Translated(shift), br).Value()).Edge());
    wire.Add(BRepBuilderAPI_MakeEdge(br, ar).Edge());
    wire.Add(BRepBuilderAPI_MakeEdge(GC_MakeArcOfCircle(ar, a.Translated(-shift), al).Value()).Edge());
    const TopoDS_Face band = BRepBuilderAPI_MakeFace(wire.Wire()).Face();
    if (region.IsNull()) region = band;
    else {
      BRepAlgoAPI_Fuse merge;
      TopTools_ListOfShape argument, tool;
      argument.Append(region);
      tool.Append(band);
      merge.SetArguments(argument);
      merge.SetTools(tool);
      merge.SetNonDestructive(true);
      merge.Build();
      if (!merge.IsDone() || merge.HasErrors()) throw Standard_Failure("Fire distance contour union failed");
      region = merge.Shape();
    }
  }
  if (region.IsNull()) return {};
  ShapeUpgrade_UnifySameDomain unified(region, true, true, false);
  unified.Build();
  BRep_Builder builder;
  TopoDS_Compound boundary;
  builder.MakeCompound(boundary);
  for (TopExp_Explorer edge(unified.Shape(), TopAbs_EDGE); edge.More(); edge.Next())
    builder.Add(boundary, edge.Current());
  KeptArguments<BRepAlgoAPI_Common> fill(site, unified.Shape());
  if (!fill.IsDone() || fill.HasErrors()) throw Standard_Failure("Fire distance band clipping failed");
  if (TopExp_Explorer(fill.Shape(), TopAbs_FACE).More()) clippedBand = fill.Shape();
  // Clip the contour itself. The portions of the site boundary inside the band are not limit lines.
  KeptArguments<BRepAlgoAPI_Common> clip(site, boundary);
  if (!clip.IsDone() || clip.HasErrors()) throw Standard_Failure("Fire distance contour clipping failed");
  return TopExp_Explorer(clip.Shape(), TopAbs_EDGE).More() ? clip.Shape() : TopoDS_Shape();
}

std::vector<FireSpreadStudy::Floor> floorsIn(const Document& document) {
  std::vector<FireSpreadStudy::Floor> floors;
  const auto& levels = document.settings().levels;
  for (const auto& level : levels) {
    // docs/369: a frame's own floor levels too ("木造架構 1 2FL"): the storey is the last word.
    // Lane bugfix2 (コードレビュー 15): 「1FL」「1F」「1階」 alike (lane bugfix4: floorLevelStorey); not a basement.
    const int storey = floorLevelStorey(level.name);
    if (storey <= 0) continue;
    floors.push_back({level.id, levelLabel(document, level.name), level.elevation, storey == 1 ? 3 : 5});  // lane persona1a (U-16)
  }
  std::sort(floors.begin(), floors.end(), [](const auto& a, const auto& b) { return a.z < b.z; });
  if (!floors.empty() && (floors.front().metres != 3 ||
      std::adjacent_find(floors.begin(), floors.end(), [](const auto& a, const auto& b) {
        return b.z - a.z <= tolerance::kLinear;
      }) != floors.end())) floors.clear();
  return floors;
}

void reviewOpenings(const Document& document, FireSpreadStudy& study) {
  using State = FireSpreadStudy::Status;
  const std::string zone = strictFireZone(document);
  const bool applies = zone == "fire" || zone == "quasi_fire";
  std::vector<TopoDS_Edge> references;
  for (const auto& b : study.bases) references.push_back(BRepBuilderAPI_MakeEdge(b.line[0], b.line[1]).Edge());
  OpenAir air(document);
  for (const auto& row : openingSchedule(document).rows) {
    const auto* host = document.find(row.host);
    if (!host) continue;
    const auto type = construction::wallType(attr(*host, "wall_type"));
    if (type && !type->exterior) continue;
    FireSpreadStudy::Opening result;
    result.row = row;
    const auto normal = Modeler::exteriorWallNormal(document, *host);
    const bool reverse = normal && normal->Dot(row.normal) < 0;
    const gp_Pnt face = row.center.Translated(gp_Vec(row.normal) * (reverse ? -row.depth : 0.0));
    const gp_Vec across = gp_Vec(-row.normal.Y(), row.normal.X(), 0).Normalized() * (row.width / 2);
    const gp_Pnt a = gp_Pnt(face.X(), face.Y(), row.bottom).Translated(-across);
    const gp_Pnt b = gp_Pnt(face.X(), face.Y(), row.bottom).Translated(across);
    const gp_Vec up(0, 0, row.height);
    result.marker = BRepBuilderAPI_MakePolygon(a, b, b.Translated(up), a.Translated(up), true).Wire();
    if (row.shape().raked()) {  // lane slopewin1: `across` runs from the left end to the right
      BRepBuilderAPI_MakePolygon outline;
      for (const auto& [s, z] : row.shape().outline())
        outline.Add(a.Translated(across * (2 * s / std::max(row.width, 1.0)) + gp_Vec(0, 0, z)));
      outline.Close();
      if (outline.IsDone()) result.marker = outline.Wire();
    }
    const std::string hostLevel = wallLevel(document, *host);
    const auto floor = std::find_if(study.floors.begin(), study.floors.end(), [&](const auto& f) { return hostLevel == f.id; });
    // Lane drawcheck §12 (ペルソナ 2 G-05): a storey is all its levels of one name (1FL and a frame's 「木造架構 1 1FL」 124 mm
    // over it): the opening from the lowest of its storey to the lowest of the next storey. The next level of any name was
    // taken: every opening of a house with a frame was 「開口の所属階を確認」, its distance and 防火設備 left out.
    const auto storeyOf = [](const std::string& name) {
      const auto space = name.find_last_of(' ');
      return space == std::string::npos ? name : name.substr(space + 1);
    };
    double from = 0, to = std::numeric_limits<double>::infinity();
    if (floor != study.floors.end()) {
      const std::string storey = storeyOf(floor->name);
      from = floor->z;
      for (const auto& f : study.floors) {
        if (storeyOf(f.name) == storey) from = std::min(from, f.z);
        else if (f.z > floor->z && f.z < to) to = f.z;
      }
    }
    if (study.changed || references.empty()) result.note = "基準線を確認";
    else if (!normal || std::abs(normal->Dot(row.normal)) < 1 - 1e-6) result.note = "壁種と外側を確認";
    // Lane drawreview7b: an outer build-up towards a place the walls enclose with no room made: never dropped, never passed.
    else if (const Beside side = row.inner ? Beside::Outside : air.beside(row.center, *normal, document.worldBounds(*host).CornerMin().Z()); side == Beside::Undecided)
      result.note = kUndecidedSide;
    else if (side == Beside::Inside) result.note = "要確認：外壁の外側が、壁と屋根で囲まれた中（室がまだ無い所など）";
    else if (floor == study.floors.end() || row.storeyZ() < from - tolerance::kLinear || row.bottom + row.height > to + tolerance::kLinear)
      result.note = "開口の所属階を確認";
    else {
      TopoDS_Shape opening = BRepBuilderAPI_MakeEdge(flat(a), flat(b)).Edge();
      // Lane baywindow: an opening that carries a bay window (出窓): the bay is a part of the building too (法2条6号),
      // so the distance is measured to the bay's outer outline.
      if (const auto bay = bayWindowOutlineAt(document, row.host, row.openingId); bay.size() >= 3) {
        BRepBuilderAPI_MakePolygon outlineOfBay;
        for (const gp_Pnt& p : bay) outlineOfBay.Add(flat(p));
        outlineOfBay.Close();
        if (outlineOfBay.IsDone()) opening = outlineOfBay.Wire();
      }
      double nearest = std::numeric_limits<double>::infinity();
      for (std::size_t i = 0; i < references.size(); ++i) {
        BRepExtrema_DistShapeShape measure(opening, references[i]);
        if (measure.IsDone() && measure.Value() < nearest) {
          nearest = measure.Value();
          result.basis = study.bases[i].road ? "道路中心線" : "隣地境界線";
        }
      }
      if (std::isfinite(nearest)) {
        result.distance = nearest;
        if (nearest <= floor->metres * 1000 + tolerance::kLinear) {
          result.status = applies ? State::EquipmentReview : State::InRange;
          result.note = applies ? "防火戸・防火サッシの仕様を照合"
                        // Lane review10: 法第61条 is of 防火・準防火地域: in a 法22条区域 (and with none) no 防火設備 is asked of it.
                        : zone == "article22" ? "防火設備の定め無し（法22条区域）"
                                                                          : "防火指定と開口部に適用する規定を確認";
          // docs/335: the 防火設備 given for it, to be compared with the product's documents.
          if (applies && !row.fireSpec.empty())
            result.note = "防火設備として入力：" + row.fireSpec +
                          (row.fireCertification.empty() ? std::string() : "（" + row.fireCertification + "）") + "。製品資料で照合";
          else if (applies) {
            result.status = State::EquipmentMissing;
            result.note = std::string("防火設備が未入力（法第61条：延焼のおそれのある部分の開口）") +
                          (row.cover.empty() && row.fittingType != "shutter" ? "" : "。シャッター・雨戸が付くだけでは防火設備としない（製品資料で確認）");  // lane fittings1
          }
        } else {
          result.status = State::BeyondStudiedLines;
          result.note = "基準線の網羅と個別条件を確認";
        }
      } else result.note = "開口と基準線の距離を取得できません";
    }
    study.openings.push_back(std::move(result));
  }
  std::stable_sort(study.openings.begin(), study.openings.end(), [](const auto& a, const auto& b) {
    return a.status < b.status;
  });
}
}  // namespace

sbr::Status Modeler::setFireSpreadConditions(const FireSpreadConditions& conditions) {
  const auto& site = document_.settings().siteBoundary;
  if (!site) return Status::failure("敷地境界を先に登録します");
  const auto* outline = document_.find(site->outline);
  if (!outline) return Status::failure("敷地境界の輪郭が見つかりません");
  const auto geometry = document_.siteBoundaryGeometry(site->outline);
  if (!geometry) return Status::failure(geometry.error());
  const bool clear = conditions.neighbors.empty() && !conditions.parallelRoad;
  const auto roads = roadIndices(document_, *geometry);  // docs/369: every road of the site
  auto neighbors = conditions.neighbors;
  std::sort(neighbors.begin(), neighbors.end());
  const bool onRoad = std::any_of(roads.begin(), roads.end(), [&](const auto& r) {
    return std::binary_search(neighbors.begin(), neighbors.end(), r.first);
  });
  if (std::adjacent_find(neighbors.begin(), neighbors.end()) != neighbors.end() ||
      (!neighbors.empty() && neighbors.back() >= geometry->vertices.size()) || onRoad)
    return Status::failure("道路と重ならない隣地境界を選びます");
  if (conditions.parallelRoad &&
      (roads.empty() || !document_.siteRoadsOnOutline(*geometry) ||
       std::any_of(roads.begin(), roads.end(), [](const auto& r) { return !(r.second > 0); })))
    return Status::failure("道路境界と確認した幅員を先に登録します");
  if (!clear && (conditions.source.size() > 300 || conditions.source.find_first_not_of(" \t") == std::string::npos ||
                 conditions.source.find_first_of("\r\n") != std::string::npos))
    return Status::failure("基準線の確認資料を1行、100字以内で入力します");
  const std::string value = clear ? std::string() : Json{{"neighbors", neighbors}, {"road", conditions.parallelRoad},
      {"source", conditions.source}, {"basis", basisRecord(*site, *geometry)}}.dump();
  if (value == attr(*outline, kAttr)) return Status::success();
  if (outline->locked) return Status::failure("敷地境界がロックされています");
  Object changed = *outline;
  if (clear) changed.attributes.erase(kAttr);
  else changed.attributes[kAttr] = value;
  history_.execute(Command{"Fire Spread Conditions",
      {ObjectDelta{outline->id, *outline, changed, document_.indexOf(outline->id)}}, {}});
  return Status::success();
}

static FireSpreadStudy fireSpreadStudyMade(const Document& document, bool contours, bool openings) {
  FireSpreadStudy out;
  const auto& site = document.settings().siteBoundary;
  const auto* outline = site ? document.find(site->outline) : nullptr;
  if (!outline) return out;
  const std::string stored = attr(*outline, kAttr);
  if (stored.empty()) return out;
  out.configured = true;
  out.floors = floorsIn(document);
  const auto geometry = document.siteBoundaryGeometry(site->outline);
  const Json saved = Json::parse(stored, nullptr, false);
  try {
    out.changed = !geometry || !saved.is_object() || saved.at("basis") != basisRecord(*site, *geometry);
    if (!out.changed) {
      const auto neighbors = saved.at("neighbors").get<std::vector<std::size_t>>();
      const bool useRoad = saved.at("road").get<bool>();
      const auto roads = roadIndices(document, *geometry);  // docs/369: every road of the site
      for (const auto i : neighbors) {
        if (i >= geometry->vertices.size() ||
            std::any_of(roads.begin(), roads.end(), [&](const auto& r) { return r.first == i; }))
          throw std::out_of_range("invalid fire boundary");
        const auto edge = perimeterLine(*geometry, i);
        out.bases.push_back({edge, false, edge});
      }
      if (useRoad) {
        if (roads.empty()) throw std::out_of_range("invalid fire road");
        for (const auto& [i, width] : roads) {
          if (!(width > 0)) throw std::out_of_range("invalid fire road");
          out.bases.push_back(roadCenter(*geometry, i, width));
        }
      }
      out.conditions = {neighbors, useRoad, saved.at("source").get<std::string>()};
      // Lane lawsafe1: the sides left out (a 隅切り, a side of 4 m or less between two roads, is not asked about).
      const std::size_t sides = geometry->vertices.size();
      const auto onRoad = [&](std::size_t i) {
        return useRoad && std::any_of(roads.begin(), roads.end(), [&](const auto& r) { return r.first == i; });
      };
      for (std::size_t i = 0; i < sides; ++i)
        if (!onRoad(i) && std::find(neighbors.begin(), neighbors.end(), i) == neighbors.end() &&
            !(onRoad((i + 1) % sides) && onRoad((i + sides - 1) % sides) &&
              geometry->vertices[i].Distance(geometry->vertices[(i + 1) % sides]) <= 4000.0))
          ++out.unregistered;
    }
  } catch (const std::exception&) {
    out.changed = true;
    out.bases.clear();
  }
  if (out.changed) out.issue = "敷地・道路の条件が変わりました。基準線を選び直します。";
  else if (out.floors.empty()) out.issue = "1FL などの階レベルを登録すると、階別表示と建具の照合ができます。";
  try {
    if (contours && geometry && !out.bases.empty()) {
      out.limits3 = contour(out, *geometry, 3000, out.band3);
      // Lane housefix2: the 5 m is for the storeys from the 2nd up: none of a house of one storey (its levels read).
      if (out.floors.empty() || std::any_of(out.floors.begin(), out.floors.end(), [](const auto& f) { return f.metres == 5; }))
        out.limits5 = contour(out, *geometry, 5000, out.band5);
    }
  } catch (const Standard_Failure&) {
    out.limits3.Nullify();
    out.limits5.Nullify();
    out.band3.Nullify();
    out.band5.Nullify();
    out.issue = "延焼ラインを描画できません。基準線と敷地の形状を確認します。";
  }
  if (openings) {
    try {
      reviewOpenings(document, out);
    } catch (const Standard_Failure&) {
      out.openings.clear();
      out.issue = "開口を照合できません。開口形状と基準線を確認します。";
    }
  }
  return out;
}
FireSpreadStudy fireSpreadStudy(const Document& document, bool contours, bool openings) {  // lane perf7: worked out once while the model stays
  const std::string name = std::string("fire_spread_study:") + (contours ? "c" : "") + (openings ? "o" : "");
  return document.kept<FireSpreadStudy>(name, [&] { return fireSpreadStudyMade(document, contours, openings); });
}

std::string fireSpreadStatus(FireSpreadStudy::Status status) {
  switch (status) {
    case FireSpreadStudy::Status::EquipmentMissing: return "防火設備が未入力";
    case FireSpreadStudy::Status::EquipmentReview: return "防火設備（入力済み）を照合";
    case FireSpreadStudy::Status::InRange: return "延焼範囲内";
    case FireSpreadStudy::Status::BeyondStudiedLines: return "登録線の範囲外";
    case FireSpreadStudy::Status::Unchecked: return "要確認";
  }
  return "要確認";
}

draw::Table fireSpreadTable(const FireSpreadStudy& study) {
  draw::Table table;
  table.title = "外壁開口部の延焼確認";
  table.headers = {"符号", "階", "壁", "品番", "距離 (m)", "基準線", "状態", "確認事項"};
  for (const auto& opening : study.openings) {
    const auto& row = opening.row;
    char distance[32]{};
    if (opening.distance) std::snprintf(distance, sizeof distance, "%.3f", *opening.distance / 1000);
    // Lane sectab (見2): the app's own name of the wall (「Wall 24」) is not a reader's: the opening's mark and storey say where.
    table.rows.push_back({row.mark, row.level, isAppDefaultName(row.hostName) ? std::string("外壁") : row.hostName,
                          // lane sheets3 (製図レビュー3 N-11): an opening with no product named says so (it was blank)
                          row.product.empty() ? std::string("未入力（建具の製品）") : row.product, distance, opening.basis,
                          fireSpreadStatus(opening.status), opening.note});
  }
  table.notes = {"建築基準法 第2条第6号・第61条。1階 3 m、2階以上 5 m。開口の外壁面全幅からの水平最短距離。",
                 // Lane siteplan1: said on the 配置図 before.
                 "防火上有効な公園・広場・川その他の空地・水面、耐火構造の壁、建物の角度による除外（法2条6号ただし書）は使っていない。",
                 "同一敷地内の別棟は個別確認。認定番号・仕様は製品資料で照合。"};
  if (!study.conditions.source.empty()) table.notes.push_back("基準線資料　" + study.conditions.source);
  if (!study.issue.empty()) table.notes.push_back(study.issue);
  return table;
}

}  // namespace sbr::doc
