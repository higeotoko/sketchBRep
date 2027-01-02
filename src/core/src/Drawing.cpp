#include <BRepBuilderAPI_Copy.hxx>
#include "sbr/doc/FoundationDeep.h"  // lane refbuild6
#include "sbr/FrameLine.h"  // lane outerface1
#include "sbr/doc/HouseWords.h"  // lane housefix2
#include "ConcreteMark.h"  // docs/lanes/codereview17.md
#include "DrawingFronts.h"  // lane plainelev1
#include "sbr/ConstructionQuantity.h"
#include "KeptArguments.h"  // lane fuzz1
#include "LayerMarks.h"  // lane finishspec1
#include "MaterialMark.h"  // lane marks1
#include "sbr/ConstructionRoofFit.h"
#include "sbr/ConstructionRoofParts.h"  // lane roofparts1
#include "sbr/ConstructionGuide.h"
#include "sbr/ConstructionWall.h"
#include <nlohmann/json.hpp>
#include <set>
#include "sbr/draw/Drawing.h"

#include "PlainWords.h"
#include "sbr/doc/DrawnOnce.h"  // lane housefix1
#include "sbr/doc/CeilingPlan.h"
#include "sbr/doc/RoofParts.h"
#include "sbr/doc/ExteriorDevices.h"  // lane exterior3
#include "sbr/doc/ExteriorWorks.h"  // lane exterior1
#include "sbr/doc/RoofPlan.h"
#include "sbr/doc/PlanDetails.h"

#include "PlainFraming.h"  // lane plainframe1
#include "DrawMemo.h"  // lane perfdrawings2
#include "DrawHiddenJobs.h"  // lane perfdrawings3
#include "DrawTogether.h"  // lane drawspeed1
#include "sbr/Probe.h"
#include "WorkMarks.h"
#include "DrawingInternal.h"  // lane sitedraw
#include "SiteOutward.h"  // lane houses3
#include "sbr/draw/SheetCheck.h"
#include <map>
#include <regex>
#include <functional>
#include <optional>

#include "sbr/FittingExtras.h"  // lane fittings1
#include "sbr/OpeningSymbols.h"
#include "ThicknessText.h"  // lane tablefix
#include "sbr/doc/RegionOrdinances.h"  // lane tablefix 9
#include "sbr/doc/GroundLevel.h"
#include "sbr/doc/ShadowRegulation.h"  // lane nobori6: eaveBeamTopZ
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SheetNotes.h"  // lane permitreview2
#include "sbr/doc/SubmissionSet.h"  // lane persona5: lawNotJudgedAside
#include "sbr/doc/SheetParts.h"  // lane drawlabels (D-22)
#include "sbr/doc/ColumnCheck.h"
#include "sbr/doc/OtherColumns.h"  // lane housefix2
#include "sbr/doc/SepticTank.h"
#include "sbr/doc/SiteDrainage.h"
#include "sbr/doc/SiteFence.h"  // docs/lanes/fence.md
#include "sbr/doc/Lighting.h"  // docs/lanes/light1.md
#include "sbr/doc/Mep.h"  // docs/lanes/mep1.md
#include "sbr/doc/Porch.h"  // docs/lanes/porch.md
#include "sbr/doc/BayWindow.h"  // docs/lanes/baywindow.md
#include "sbr/doc/SectionRooms.h"  // lane hdraw
#include "sbr/doc/RoadZones.h"  // docs/lanes/height2.md
#include "sbr/doc/FireSpread.h"
#include "sbr/doc/FireCompartments.h"
#include "sbr/doc/FireEnvelope.h"  // docs/lanes/fire.md
#include "sbr/doc/DrawingStyle.h"  // docs/lanes/drawsmall.md
#include "sbr/doc/EarthFloor.h"  // docs/lanes/doma.md
#include "sbr/doc/LoweredFloor.h"
#include "sbr/doc/EnvelopeInputs.h"
#include "sbr/doc/SheetAgreement.h"  // lane drawpolish1 (insulatedLayers)
#include "sbr/doc/FoundationInsulation.h"  // lane energyfix  // docs/lanes/doma.md (the 基礎断熱's scope)
#include "sbr/doc/Region.h"  // docs/lanes/smallfix4.md
#include "sbr/doc/RegionalRules.h"  // docs/lanes/gfix.md
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Fixtures.h"  // docs/lanes/fixtures.md
#include "sbr/doc/Furnishing.h"  // docs/lanes/furniture1.md
#include "sbr/doc/AtticStorage.h"     // docs/lanes/rebarloft.md
#include "sbr/doc/FoundationRebar.h"  // docs/lanes/rebarloft.md
#include "sbr/doc/FoundationOutdoor.h"  // docs/lanes/porch2.md
#include "sbr/doc/HeightGround.h"  // lane permitread2
#include "sbr/doc/SiteFit.h"  // lane sitefix1
#include "sbr/doc/PileSheets.h"  // docs/lanes/pile2.md
#include "sbr/geom/Measure.h"
#include "sbr/geom/Stair.h"

#include <algorithm>
#include <atomic>  // lane perfdrawings3
#include <condition_variable>
#include <cstdlib>
#include <filesystem>
#include <mutex>
#include <sstream>
#include <thread>
#include <cmath>
#include <set>
#include <tuple>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>

#include <BRepAdaptor_Curve.hxx>
#include <GProp_GProps.hxx>
#include <BRepGProp.hxx>
#include <BRepAdaptor_Surface.hxx>
#include <BRepAlgoAPI_Common.hxx>
#include <BRepAlgoAPI_Cut.hxx>
#include <BRepBuilderAPI_MakeFace.hxx>
#include <BRepBuilderAPI_MakePolygon.hxx>
#include <BRepClass_FaceClassifier.hxx>
#include <BRepPrimAPI_MakePrism.hxx>
#include <gp_Pln.hxx>
#include <BRepBuilderAPI_MakeEdge.hxx>
#include <BRepExtrema_DistShapeShape.hxx>
#include <TopTools_ListOfShape.hxx>
#include <BRepAlgoAPI_Section.hxx>
#include <BRepBndLib.hxx>
#include <BRepPrimAPI_MakeBox.hxx>
#include <BRepTools.hxx>
#include <BRep_Builder.hxx>
#include <BRep_Tool.hxx>
#include <Bnd_Box.hxx>
#include <Bnd_Box2d.hxx>
#include <GCPnts_QuasiUniformDeflection.hxx>
#include <HLRAlgo_Projector.hxx>
#include <BinTools.hxx>  // lane perfdrawings3
#include <HLRBRep_Algo.hxx>
#include <HLRBRep_HLRToShape.hxx>
#include <Standard_Failure.hxx>
#include <TopExp.hxx>
#include <TopExp_Explorer.hxx>
#include <TopTools_IndexedMapOfShape.hxx>
#include <TopoDS.hxx>
#include <TopoDS_Compound.hxx>
#include <gp_Circ.hxx>
#include <gp_Pln.hxx>

#include "sbr/KernelError.h"
#include "sbr/doc/Document.h"

namespace sbr::draw {

const char* penLayerName(Pen pen) {
  switch (pen) {
    case Pen::Cut: return "CUT";
    case Pen::Visible: return "VISIBLE";
    case Pen::Hidden: return "HIDDEN";
    case Pen::Fill: return "FILL";
    case Pen::Grid: return "GRID";
    case Pen::GridLabel: return "GRID_LABEL";
    case Pen::Level: return "LEVEL";
    case Pen::Dimension: return "DIMENSION";
    case Pen::Text: return "TEXT";
    case Pen::Frame: return "FRAME";
    case Pen::TitleBlock: return "TITLE";
    case Pen::HeightLimit: return "HEIGHT_LIMIT";
    case Pen::HeightReview: return "HEIGHT_REVIEW";
    case Pen::FireLimit3: return "FIRE_LIMIT_3M";
    case Pen::FireLimit5: return "FIRE_LIMIT_5M";
    case Pen::FireCompartment: return "FIRE_COMPARTMENT";
    case Pen::Boundary: return "BOUNDARY";
    case Pen::Ground: return "GROUND";
    case Pen::Insulation: return "INSULATION";  // A6-2
    case Pen::Hatch: return "HATCH";  // lane marks1
  }
  return "0";
}

// docs/297: the width of each role. JIS Z 8312 4.1 (widths 0.13, 0.18, 0.25, 0.35, 0.5 ...; extra thick,
// thick and thin 4 : 2 : 1): what the plane cuts extra thick (0.5), what is seen beyond thick (0.25), the
// reference and helping lines thin (0.13: grids and their bubbles - JIS A 0150 10.2 -, levels, dimensions,
// hidden lines). The site's boundary thick dash-dot (0.25). The rest as before.
double penWidth(Pen pen) {
  switch (pen) {
    case Pen::Cut: return 0.5;
    case Pen::Visible: return 0.25;
    case Pen::Hidden: return 0.13;
    case Pen::Fill: return 0.0;
    case Pen::Grid: return 0.13;
    case Pen::GridLabel: return 0.13;
    case Pen::Level: return 0.13;
    case Pen::Dimension: return 0.13;
    case Pen::Text: return 0.18;
    case Pen::Frame: return 0.7;
    case Pen::TitleBlock: return 0.25;
    case Pen::HeightLimit: return 0.35;
    case Pen::HeightReview: return 0.25;
    case Pen::FireLimit3:
    case Pen::FireLimit5: return 0.25;
    case Pen::FireCompartment: return 0.38;
    case Pen::Boundary: return 0.25;
    case Pen::Ground: return 0.5;  // docs/303: the ground the building stands on, as heavy as the cut
    case Pen::Insulation: return 1.0;  // A6-2: the default (DrawingStyle.h); each line carries the project's own
    case Pen::Hatch: return 0.13;  // lane marks1 (kMarkWidth)
  }
  return 0.18;
}

std::vector<double> penDashes(Pen pen) {
  switch (pen) {
    case Pen::Hidden: return {1.5, 1.0};  // lane siteplan1: and no gap under 1 mm (two pixels of a whole A3 on the screen)
    case Pen::HeightReview: return {2.0, 1.0};
    // Lane siteplan1 (the owner: 「延焼ラインが実線で」): gaps of half a dash. With 5 mm dashes and 1.2 mm gaps the line read as
    // an unbroken one in the preview (a whole A3 on the screen: gaps of two or three pixels) and beside the chain lines.
    case Pen::FireLimit3: return {2.5, 1.5};
    case Pen::FireLimit5: return {6.0, 1.5, 0.6, 1.5, 0.6, 1.5};  // lane marks1: two dots, not the boundary's chain line
    case Pen::FireCompartment: return {6.0, 1.5, 0.6, 1.5, 0.6, 1.5};
    case Pen::Grid:
    case Pen::Level: return {8.0, 1.2, 0.6, 1.2};  // dash-dot
    case Pen::Boundary: return {10.0, 1.5, 0.8, 1.5};  // dash-dot, longer (a thick line)
    default: return {};
  }
}

std::vector<double> itemDashes(const Item& item) {  // lane hlast
  if (item.dash == 1) return {6.0, 1.5, 0.6, 1.5, 0.6, 1.5};  // 二点鎖線
  if (item.dash == 2) return {0.5, 1.0};                         // 点線
  if (item.dash == 3 || item.dash == 6 || item.dash == 7) return {4.0, 1.5};  // lane smallfix8: 長い破線 (地区計画の壁面の位置の限度の線); marks1: 通気・ガス
  if (item.dash == 4 || item.dash == 8) return {4.0, 1.2, 0.6, 1.2};          // lane marks1: 一点鎖線 (給水・引込み)
  if (item.dash == 5) return {};                                              // lane marks1: 実線 (給湯; its strokes are lines of their own)
  if (item.dash == 9) return {2.5, 1.2};                                      // lane marks1: 破線 (外壁後退ライン)
  return penDashes(item.pen);
}

namespace {
// Lane hdraw: the model height of the site plan's ±0 (the site ground's datum, when its height in the model is given), else 0.
// Lane layout (docs/406 その 14 の 2): or the GL round the building, when the person chose it ("level_datum":
// "building_gl"): the model's GL level (one named GL), else the model's 0.
double siteDatumZ(const doc::Document& document) {
  if (doc::drawingChoices(document).levelDatum == "building_gl") {
    for (const doc::FloorLevel& l : document.settings().levels)
      if (doc::isGroundLevelName(l.name)) return l.elevation;
    return 0.0;
  }
  const auto& site = document.settings().siteBoundary;
  return site && site->ground && site->ground->datumZ ? *site->ground->datumZ : 0.0;
}
// docs/351: the floor a stair comes up to, as the horizontal faces of its underside: the frame's floor boards
// (floor_sheathing, cut around the stairwell by the frame's floor_openings: their plan rectangles) and the slabs
// (create_slab, with the stairwell opened by open_floor_for_stair: their downward faces, holes and all). Only floors
// whose underside is within 400 of the stair's top and under the cut. What of the stair they cover is not seen in the
// plan of that floor.
struct FloorCover {
  TopoDS_Face face;  // horizontal, at the underside
  double underside = 0;
};
std::vector<FloorCover> floorCover(const doc::Document& document, double stairTop, double cutZ) {
  std::vector<FloorCover> out;
  for (const doc::Object& b : document.objects()) {
    const auto k = b.attributes.find("kind");
    if (k == b.attributes.end() || b.shape.IsNull()) continue;
    const bool boards = k->second == "floor_sheathing", slab = k->second == "slab";
    if (!boards && !slab) continue;
    const Bnd_Box box = document.worldBounds(b);
    if (box.IsVoid()) continue;
    double x0, y0, z0, x1, y1, z1;
    box.Get(x0, y0, z0, x1, y1, z1);
    if (z0 < stairTop - 400 || z0 > cutZ) continue;
    try {
      if (boards) {
        if (x1 - x0 < 1.0 || y1 - y0 < 1.0) continue;
        out.push_back({BRepBuilderAPI_MakeFace(gp_Pln(gp_Pnt(0, 0, z0), gp::DZ()), x0, x1, y0, y1).Face(), z0});
        continue;
      }
      for (TopExp_Explorer e(document.worldShape(b), TopAbs_FACE); e.More(); e.Next()) {
        const TopoDS_Face face = TopoDS::Face(e.Current());
        BRepAdaptor_Surface surface(face);
        if (surface.GetType() != GeomAbs_Plane) continue;
        gp_Dir normal = surface.Plane().Axis().Direction();
        if (face.Orientation() == TopAbs_REVERSED) normal.Reverse();
        if (normal.Z() > -1 + 1e-6) continue;  // only the downward faces
        Bnd_Box fb;
        BRepBndLib::Add(face, fb);
        double fx0, fy0, fz0, fx1, fy1, fz1;
        fb.Get(fx0, fy0, fz0, fx1, fy1, fz1);
        if (fz0 < stairTop - 400 || fz0 > cutZ) continue;
        out.push_back({face, (fz0 + fz1) / 2});
      }
    } catch (const Standard_Failure&) {
      continue;
    }
  }
  return out;
}
bool coveredBy(const std::vector<FloorCover>& cover, double x, double y) {
  for (const FloorCover& c : cover) {
    BRepClass_FaceClassifier inside(c.face, gp_Pnt(x, y, c.underside), 1e-3);
    if (inside.State() == TopAbs_IN) return true;
  }
  return false;
}

// Where the layers under the upper faces of `world` meet, cut by the upright `plane` (docs/151,
// docs/152): each upper face's cut moved `depth` into the solid at right angles to the face;
// those of two faces meeting at a point (a ridge, a hip) end where they cross.
void layerLinesUnderTops(const TopoDS_Shape& world, const gp_Pln& plane, const std::vector<double>& depths,
                         const std::function<void(const gp_Pnt&, const gp_Pnt&)>& add,
                         const std::function<bool(const TopoDS_Face&)>& without = {}) {
  struct Top {
    gp_Pnt a, b;
    gp_Vec m;  // in the plane, at right angles to a-b, moving 1 into the solid at right angles to the face
  };
  std::vector<Top> tops;
  const gp_Dir cutNormal = plane.Axis().Direction();
  for (TopExp_Explorer f(world, TopAbs_FACE); f.More(); f.Next()) {
    const TopoDS_Face face = TopoDS::Face(f.Current());
    BRepAdaptor_Surface s(face);
    if (s.GetType() != GeomAbs_Plane) continue;
    gp_Dir out = s.Plane().Axis().Direction();
    if (face.Orientation() == TopAbs_REVERSED) out.Reverse();
    if (out.Z() < 0.05) continue;  // not an upper face
    if (without && without(face)) continue;
    BRepAlgoAPI_Section cut(face, plane, Standard_False);
    cut.SetNonDestructive(Standard_True);
    cut.Build();
    if (!cut.IsDone()) continue;
    for (TopExp_Explorer e(cut.Shape(), TopAbs_EDGE); e.More(); e.Next()) {
      BRepAdaptor_Curve c(TopoDS::Edge(e.Current()));
      if (c.GetType() != GeomAbs_Line) continue;
      const gp_Pnt a = c.Value(c.FirstParameter()), b = c.Value(c.LastParameter());
      if (a.Distance(b) < 1e-6) continue;
      gp_Vec w = gp_Vec(cutNormal).Crossed(gp_Vec(a, b).Normalized());
      const double along = w.Dot(gp_Vec(out));
      if (std::abs(along) < 1e-6) continue;
      tops.push_back({a, b, w / -along});  // w / along points out: into the solid is the other way
    }
  }
  // Where the lines through p + s u and q + r v cross (in the plane); nothing when parallel.
  auto cross = [](const gp_Pnt& p, const gp_Vec& u, const gp_Pnt& q, const gp_Vec& v) -> std::optional<gp_Pnt> {
    const gp_Vec uv = u.Crossed(v);
    if (uv.SquareMagnitude() < 1e-12 * u.SquareMagnitude() * v.SquareMagnitude()) return std::nullopt;
    const double s = gp_Vec(p, q).Crossed(v).Dot(uv) / uv.SquareMagnitude();
    return p.Translated(u * s);
  };
  for (const double d : depths) {
    std::vector<std::pair<gp_Pnt, gp_Pnt>> lines;
    for (const Top& t : tops) lines.emplace_back(t.a.Translated(t.m * d), t.b.Translated(t.m * d));
    for (std::size_t i = 0; i < tops.size(); ++i) {
      for (std::size_t j = i + 1; j < tops.size(); ++j) {
        const gp_Pnt* ends[2][2] = {{&tops[i].a, &tops[i].b}, {&tops[j].a, &tops[j].b}};
        for (int ei = 0; ei < 2; ++ei) {
          for (int ej = 0; ej < 2; ++ej) {
            if (ends[0][ei]->Distance(*ends[1][ej]) > 1e-6) continue;
            const auto at = cross(lines[i].first, gp_Vec(lines[i].first, lines[i].second), lines[j].first,
                                  gp_Vec(lines[j].first, lines[j].second));
            if (!at) continue;
            (ei == 0 ? lines[i].first : lines[i].second) = *at;
            (ej == 0 ? lines[j].first : lines[j].second) = *at;
          }
        }
      }
    }
    for (const auto& [a, b] : lines)
      if (a.Distance(b) > 1e-6) add(a, b);
  }
}

constexpr double kOnPlane = 1e-4;  // mm: an edge / face on the cut plane

// Where the view puts world points: (u, v) on the sheet, w towards the viewer.
// docs/369: the road an elevation or section sees across (its edge running towards the viewer), out of every road of the
// site (a corner site has more than one); without one such, the first road with a width (the callers check the angle).
// Lane auditfix1 (審査 A-3): a height from the building's GL, 「GL±0」「GL-400」, with the site's datum's when the levels are
// written from another (例題H: 「±0（GL-400）」, its levels from the road's side).
std::string groupedMm(double mm) {
  char b[32];
  std::snprintf(b, sizeof b, "%.0f", std::abs(mm));
  std::string t = b;
  for (int i = static_cast<int>(t.size()) - 3; i > 0; i -= 3) t.insert(static_cast<std::size_t>(i), ",");
  return t;
}
std::string fromGlWords(const doc::Document& document, double z, double glZ) {
  const auto words = [](double mm) {
    const std::string t = groupedMm(mm);
    if (t == "0") return std::string("±0");
    return (mm < 0 ? "-" : "+") + t;  // (a DXF's cp932 has no U+2212)
  };
  const double datum = siteDatumZ(document);
  const std::string gl = "GL" + words(z - glZ);
  return std::abs(datum - glZ) < 0.5 ? gl : words(z - datum) + "（" + gl + "）";
}
// The words for a road's surface: its height, or that it is not entered (never guessed).
std::string roadSurfaceWords(const doc::Document& document, const doc::SiteRoad& road, double glZ) {
  const doc::RoadSurface surface = doc::roadSurfaceOf(document, road);
  return "路面の中心の高さ " + (surface.zMm ? fromGlWords(document, *surface.zMm, glZ) : std::string("未入力"));
}
std::optional<double> designGroundZ(const doc::Document& document) {
  std::optional<double> gl;
  for (const doc::FloorLevel& l : document.settings().levels)
    if (doc::isGroundLevelName(l.name) && l.name.find("平均") == std::string::npos) gl = l.elevation;
  return gl;
}
// Lane houses3: a height from the set's ±0: 「±0」, 「+360」, 「-950」.
std::string heightWords(double value) {
  const long long v = std::llround(value);
  return v == 0 ? std::string("±0") : (v > 0 ? "+" : "") + std::to_string(v);
}
struct SeenRoad {
  std::optional<doc::SiteBoundaryGeometry> boundary;
  std::optional<std::array<gp_Pnt, 2>> edge;
  doc::SiteRoad road;
  bool first = false;
};
// Lane ifix (例題I 誤-3): every road the view sees across (a site between two roads has one on each side), in the order of
// site_info's roads. The section and the elevation draw each of them (not the first only, which left the other side's
// road as 「敷地境界線」).
std::vector<SeenRoad> roadsSeenAcross(const doc::Document& document, const ViewSpec& spec) {
  std::vector<SeenRoad> out;
  const auto& site = document.settings().siteBoundary;
  if (!site || spec.withoutSite) return out;
  const auto boundary = document.siteBoundaryGeometry(site->outline);
  if (!boundary) return out;
  for (const auto& r : document.siteRoadEdges(*boundary)) {
    if (!(r.road->widthMm > 0)) continue;
    const gp_Vec along(r.edge[0], r.edge[1]);
    if (along.Magnitude() > 1.0 && std::abs(along.Normalized().Dot(gp_Vec(spec.frame.Direction()))) > 0.9)
      out.push_back(SeenRoad{*boundary, r.edge, *r.road, r.first});
  }
  return out;
}
// Lane smallfix9: a road other than the first, in the 令132条 zoning of the stored study (matched by its boundary), and
// the width the zone crossed by this view (just inside that boundary, where the view's plane meets it) gives it. Empty
// when the road is not in the zoning or no zone there uses it.
std::optional<std::pair<const doc::RoadZoneRoad*, doc::RoadZoneUse>> zonedRoadSlant(const doc::RoadZoning& zoning,
                                                                                  const std::array<gp_Pnt, 2>& edge,
                                                                                  const ViewSpec& spec) {
  const auto same = [](const gp_Pnt& a, const gp_Pnt& b) { return std::hypot(a.X() - b.X(), a.Y() - b.Y()) < 1.0; };
  for (const doc::RoadZoneRoad& r : zoning.roads) {
    if (!((same(r.edge[0], edge[0]) && same(r.edge[1], edge[1])) || (same(r.edge[0], edge[1]) && same(r.edge[1], edge[0]))))
      continue;
    const gp_Vec along(edge[0], edge[1]);
    const gp_Vec normal(spec.frame.Direction());
    const double d = along.Dot(normal);
    double t = 0.5;
    if (std::abs(d) > 1e-9) t = gp_Vec(edge[0], spec.frame.Location()).Dot(normal) / d;
    t = std::clamp(t, 0.0, 1.0);
    const gp_Pnt at(edge[0].X() + along.X() * t + r.inward.X(), edge[0].Y() + along.Y() * t + r.inward.Y(), 0);
    for (const doc::RoadZonePiece& piece : zoning.pieces) {
      bool inside = true;
      for (const auto& h : piece.halves) {
        const double st = zoning.roads[h.road].station(at);
        if (h.within ? st > h.atMm + 1.0 : st < h.atMm - 1.0) {
          inside = false;
          break;
        }
      }
      if (!inside) continue;
      for (const auto& use : piece.uses)
        if (use.road == r.index) return std::make_pair(&r, use);
    }
    return std::nullopt;
  }
  return std::nullopt;
}
std::optional<SeenRoad> roadSeenAcross(const doc::Document& document, const ViewSpec& spec) {
  const auto& site = document.settings().siteBoundary;
  if (!site || spec.withoutSite) return std::nullopt;
  const auto boundary = document.siteBoundaryGeometry(site->outline);
  if (!boundary) return std::nullopt;
  std::optional<SeenRoad> fallback;
  for (const auto& r : document.siteRoadEdges(*boundary)) {
    if (!(r.road->widthMm > 0)) continue;
    SeenRoad seen{*boundary, r.edge, *r.road, r.first};
    const gp_Vec along(r.edge[0], r.edge[1]);
    if (along.Magnitude() > 1.0 && std::abs(along.Normalized().Dot(gp_Vec(spec.frame.Direction()))) > 0.9) return seen;
    if (!fallback) fallback = std::move(seen);
  }
  return fallback;
}

// Lane roofframe (D-21): a 垂木 drawn on a 小屋伏図: the first ones (by number) of its run. The keys are
// ".../rafter/<n>[/left|/right]" (the frame's own roof) or "roof/fit/<roof>/rafter/<plane>/<n>[/<part>]" (a roof drawn).
// Lane drawreview6 (例題G S-15: no 垂木 at all on the second half of a 下屋伏図): `first`: the first of the run on this sheet, when
// the sheet is a part of the drawing.
bool rafterShown(const std::string& key, int first = 0) {
  const auto at = key.rfind("/rafter/");
  if (at == std::string::npos) return true;
  std::vector<std::string> parts;
  std::size_t from = at + 8;
  while (from <= key.size()) {
    const auto slash = key.find('/', from);
    parts.push_back(key.substr(from, slash == std::string::npos ? std::string::npos : slash - from));
    if (slash == std::string::npos) break;
    from = slash + 1;
  }
  const std::size_t n = key.rfind("roof/fit/", 0) == 0 ? 1 : 0;
  if (parts.size() <= n) return true;
  try {
    const int own = std::stoi(parts[n]);
    return own >= first && own < first + kRaftersShown;
  } catch (...) {
    return true;
  }
}

// The run a 垂木's key is of (the key but for its number) and its number; nullopt for a key with none.
std::optional<std::pair<std::string, int>> rafterRun(const std::string& key) {
  const auto at = key.rfind("/rafter/");
  if (at == std::string::npos) return std::nullopt;
  std::size_t from = at + 8;
  if (key.rfind("roof/fit/", 0) == 0) from = key.find('/', from) == std::string::npos ? key.size() : key.find('/', from) + 1;
  std::size_t to = from;
  while (to < key.size() && std::isdigit(static_cast<unsigned char>(key[to]))) ++to;
  if (to == from || to - from > 6) return std::nullopt;
  return std::make_pair(key.substr(0, from) + "#" + key.substr(to), std::stoi(key.substr(from, to - from)));
}
// Whether the 垂木 `o` is drawn: of its run, the first few; on a sheet that shows a part of the drawing (window), the first few there.
bool rafterDrawn(const doc::Document& d, const doc::Object& o, const std::string& key, const ViewSpec& spec) {
  const auto run = rafterRun(key);
  if (!spec.window || !run) return rafterShown(key);
  gp_Trsf toLocal;
  toLocal.SetTransformation(spec.frame);
  const auto here = [&](const doc::Object& r) {
    const Bnd_Box b = d.worldBounds(r).Transformed(toLocal);
    if (b.IsVoid()) return false;
    const auto& w = *spec.window;
    return b.CornerMax().X() > w[0] + 100.0 && b.CornerMin().X() < w[2] - 100.0 && b.CornerMax().Y() > w[1] + 100.0 && b.CornerMin().Y() < w[3] - 100.0;
  };
  if (!here(o)) return false;
  int first = run->second;
  for (const doc::Object& r : d.objects()) {
    const auto its = r.attributes.find("frame_key");
    if (its == r.attributes.end() || r.shape.IsNull() || its->second.find("/rafter/") == std::string::npos) continue;
    if (const auto other = rafterRun(its->second); other && other->first == run->first && other->second < first && here(r)) first = other->second;
  }
  return rafterShown(key, first);
}
// Lane drawreview6: the heights (from, to) the frame's level timbers stand at over a plan point, low to high.
std::vector<std::pair<double, double>> timbersAcross(const doc::Document& d, const gp_Pnt& p) {
  static const std::set<std::string> kLevel = {"sill", "rim_beam", "floor_beam", "eave_beam", "roof_beam", "lintel", "window_sill"};
  std::vector<std::pair<double, double>> out;
  for (const doc::Object& o : d.objects()) {
    const auto kind = o.attributes.find("kind");
    if (kind == o.attributes.end() || !kLevel.count(kind->second) || o.shape.IsNull() || !d.isVisible(o.id)) continue;
    const Bnd_Box b = d.worldBounds(o);
    if (b.IsVoid()) continue;
    const gp_Pnt lo = b.CornerMin(), hi = b.CornerMax();
    if (p.X() > lo.X() - 1 && p.X() < hi.X() + 1 && p.Y() > lo.Y() - 1 && p.Y() < hi.Y() + 1 && hi.Z() - lo.Z() < 700.0) out.push_back({lo.Z(), hi.Z()});
  }
  std::sort(out.begin(), out.end());
  return out;
}

// base503: the top of the 土台 under a wall's foot at a plan point (none within 400 mm: nothing).
std::optional<double> sillTopUnder(const doc::Document& d, const gp_Pnt& p, double foot) {
  std::optional<double> top;
  for (const doc::Object& o : d.objects()) {
    const auto kind = o.attributes.find("kind");
    if (kind == o.attributes.end() || kind->second != "sill" || o.shape.IsNull() || o.attributes.count("display_only") || !d.isVisible(o.id)) continue;
    const Bnd_Box b = d.worldBounds(o);
    if (b.IsVoid()) continue;
    const gp_Pnt lo = b.CornerMin(), hi = b.CornerMax();
    if (p.X() < lo.X() - 1 || p.X() > hi.X() + 1 || p.Y() < lo.Y() - 1 || p.Y() > hi.Y() + 1) continue;
    if (hi.Z() < foot + 1 && hi.Z() > foot - 400.0) top = std::max(top.value_or(-1e300), hi.Z());
  }
  return top;
}

// Lane draftfix: the 上がり框 drawn as one line (the step's edge), as plans at 1:50 and 1:100 draw it.
bool stepAsOneLine(const ViewSpec& spec) {
  return spec.kind == ViewKind::Plan && doc::storeyPlan(spec) && (spec.paperScale <= 0 || spec.paperScale > 30.0);
}
// The road's name on a drawing: 「前面道路（法42条1項1号道路）」. Lane drawcheck: a kind with its own brackets (「…道路（架空）」)
// is put after a colon, not in brackets: nested, its wrapped last line read 「（架空））」 (例題G's 道路斜線の検討図).
std::string roadName(const std::string& kind) {
  if (kind.empty()) return "前面道路";
  if (kind.find("（") != std::string::npos || kind.find("(") != std::string::npos) return "前面道路：" + kind;
  return "前面道路（" + kind + "）";
}

// everyRafter (lane drawreview5): the 垂木 a 小屋伏図 is of, those it leaves undrawn (rafterShown) too.
bool selected(const doc::Document& d, const doc::Object& o, const ViewSpec& spec, bool everyRafter = false) {
  if (!spec.includeHidden && !d.isVisible(o.id)) return false;
  // Lane sheeteyes2 (例題J: a lone 「＋」 40 mm wide floating under the 大引): a 鋼製束's mark is for the plans; a section has the post's
  // own sign from the 大引 down to the concrete (addFloorPostSigns).
  if (spec.kind == ViewKind::Section && o.attributes.count("display_only"))
    if (const auto kind = o.attributes.find("kind"); kind != o.attributes.end() && kind->second == "floor_post") return false;
  if (!spec.roles.empty()) {  // lane nobori3: the split 小屋伏図 (roofFramingSheets): by the member's role
    std::string role, key;
    for (const doc::Object* p = &o; p && (role.empty() || key.empty()); p = p->parent.empty() ? nullptr : d.find(p->parent)) {
      if (const auto it = p->attributes.find("kind"); it != p->attributes.end() && role.empty()) role = it->second;
      if (const auto it = p->attributes.find("frame_key"); it != p->attributes.end() && key.empty()) key = it->second;
    }
    const bool inKeys = spec.rolesInKeys.empty() || std::any_of(spec.rolesInKeys.begin(), spec.rolesInKeys.end(), [&](const std::string& k) {
                          return key.rfind(k, 0) == 0;
                        });  // lane nobori6: the 登り梁's roofs only
    const bool listed = inKeys && std::find(spec.roles.begin(), spec.roles.end(), role) != spec.roles.end();
    if (listed == spec.withoutRoles) return false;
  }
  if (!spec.within.empty() && o.id != spec.within && !d.isAncestor(spec.within, o.id)) return false;
  if (detail::offFoundationPart(o, spec)) return false;  // lane plainframe1: the 基礎伏図 and the 土台伏図
  // Lane structdraw (A-3): a 床伏図 draws the floor's framing: the sheathing (床下地合板) is not a body over it (the beams
  // read as hidden lines under it, its layout the strongest lines on the sheet); its layout is drawn thin and dashed over
  // the framing, its mark once (DrawingStructMarks.cpp).
  if (spec.framingPreset == "first_floor" || spec.framingPreset == "second_floor")
    if (const auto kind = o.attributes.find("kind"); kind != o.attributes.end() && kind->second == "floor_sheathing") return false;
  // Lane roofframe (D-21, docs/453 §4.2): on a 小屋伏図 the 下屋 apart (roofZone), and the 垂木 only in part: each run of
  // them (a roof plane's, a side's) is drawn by its first few (rafterShown), so the 母屋・束 under them read.
  if (spec.framingPreset == "roof") {
    std::string role, key, zone;
    for (const doc::Object* p = &o; p && (role.empty() || key.empty()); p = p->parent.empty() ? nullptr : d.find(p->parent)) {
      if (const auto it = p->attributes.find("kind"); it != p->attributes.end() && role.empty()) role = it->second;
      if (const auto it = p->attributes.find("frame_key"); it != p->attributes.end() && key.empty()) {
        key = it->second;
        if (const auto z = p->attributes.find("roof_zone"); z != p->attributes.end()) zone = z->second;
      }
    }
    if (!spec.roofZone.empty() && !key.empty() && (zone == "lower") != (spec.roofZone == "lower")) return false;
    if (role == "rafter" && !everyRafter && !key.empty() && !rafterDrawn(d, o, key, spec)) return false;
    // Lane readfix (見直し 8): a wall's 間柱 are of the 軸組図, not of a roof's framing (the short ones over a 下屋 were marked
    // on the 下屋伏図 as if they were its members).
    if (role == "stud") return false;
    // Lane roofparts1: the 野地板 lies over the whole framing (the beams would read as hidden lines under it): told in the notes.
    if (role == "roof_sheathing") return false;
  }
  // docs/260 (owner 2026-11-22 "書かないようにする"): a plan at 1:50 or larger (1:20...) leaves out
  // the site's outline: drawn, it took the paper (at 1:20 the drawing did not fit A1).
  // docs/406 3A (owner 2026-12-02): every scale larger than 1:100 (1:75, 1:60, 1:50, 1:20 ...) shows the building's
  // surroundings only; the site is on the site plan. 1:100 and smaller (1:200 ...) draw it as before.
  if (spec.kind == ViewKind::Plan && spec.paperScale > 0 && spec.paperScale < 100) {
    const auto& boundary = d.settings().siteBoundary;
    if (boundary && (o.id == boundary->outline || (boundary->ground && o.id == boundary->ground->outline))) return false;
  }
  // Lane draftfix (the owner 2026-12-16): a plan at 1:50 or smaller (1:100) does not draw the 上がり框 as it is seen (its
  // 120 mm read as a beam or a sill showing): the step's edge is one line (addEarthFloors). 1:30 and larger draw it.
  if (stepAsOneLine(spec)) {
    const auto kind = o.attributes.find("kind");
    if (kind != o.attributes.end() && kind->second == "entrance_step") return false;
  }
  if (spec.kind == ViewKind::SitePlan) {
    const auto& boundary = d.settings().siteBoundary;
    if (boundary && (o.id == boundary->outline || (boundary->ground && o.id == boundary->ground->outline)))
      return false;
    const auto kind = o.kind();
    if (kind != doc::ObjectKind::Solid && kind != doc::ObjectKind::Shell &&
        kind != doc::ObjectKind::Face && kind != doc::ObjectKind::Instance) return false;
  }
  if (std::find(spec.excludeTags.begin(), spec.excludeTags.end(), o.layer) != spec.excludeTags.end()) return false;
  // Lane pile2: the piles' solids (pipe and wing, under the ground) are not drawn on paper: a plan saw their wings, an
  // elevation their pipes under GL. The 基礎・土台伏図 and the 杭位置図 mark them (addPileMarks); the foundation's
  // section detail draws a pile's head.
  if (const auto kind = o.attributes.find("kind"); kind != o.attributes.end() && kind->second == "foundation_pile") return false;
  // Lane furniture1: the 造作 are of the construction set's 平面詳細図, 展開図 and 造作の図, which draw them themselves
  // (FurnishingSheets.h): the application's drawings are the same with and without them.
  if (const auto kind = o.attributes.find("kind"); kind != o.attributes.end() && kind->second == doc::kFurnishing) return false;
  // Lane mep1 段 2: a pipe's or a cable's run is drawn by the services plans only (addMepPlanMarks, its system's line).
  if (const auto kind = o.attributes.find("kind"); kind != o.attributes.end() && kind->second == "pipe_run") return false;
  // docs/lanes/roofparts1.md: the parts on a roof (軒樋…) are of the 屋根伏図, the elevations, the sections and the storeys'
  // plans; the site plan marks the 竪樋 as its drainage, and a framing or a calculation plan has none of them.
  // Lane houses3 (家 A-5): the 断熱範囲図 have none of them, but the details at 1:10 and 1:20 (their layers' own line width
  // given) show the insulation in its layer and the 軒樋 at the eave: it was named there with nothing drawn.
  const bool insulationRange = spec.insulation && (spec.kind == ViewKind::Plan || spec.layerLineWidth <= 0);
  if ((spec.kind == ViewKind::SitePlan || !spec.framingPreset.empty() || !spec.bracingFloor.empty() || insulationRange) &&
      o.attributes.count(doc::kRoofPartOf))
    return false;
  if (spec.pilePlan) {  // the 杭位置図: the foundation plans' concrete only
    bool part = false;
    for (const doc::Object& root : d.objects())
      if (root.attributes.count("foundation_plan") && (root.id == o.id || d.isAncestor(root.id, o.id))) {
        part = true;
        break;
      }
    if (!part) return false;
  }
  // Lane sitefix1 (review8 B-7): on a 平面詳細図 the posts and studs whose top is under the cut (a lower storey's, the
  // short ones under a window) are not cut there: seen from above through an opening they read as posts standing in it.
  if (spec.kind == ViewKind::Plan && doc::planDetail(spec) && !o.shape.IsNull()) {
    const auto kind = o.attributes.find("kind");
    if (kind != o.attributes.end() && (kind->second == "column" || kind->second == "through_column" || kind->second == "stud")) {
      const Bnd_Box b = d.worldBounds(o);
      if (!b.IsVoid() && b.CornerMax().Z() < spec.frame.Location().Z()) return false;
    }
  }
  if (!std::isnan(spec.wallsBelow) && !o.shape.IsNull()) {  // docs/298
    const auto kind = o.attributes.find("kind");
    if (kind != o.attributes.end() && kind->second == "wall") {
      const Bnd_Box b = d.worldBounds(o);
      if (!b.IsVoid()) {
        double x0, y0, z0, x1, y1, z1;
        b.Get(x0, y0, z0, x1, y1, z1);
        if (z1 <= spec.wallsBelow + 1.0) return false;
      }
    }
  }
  return spec.tags.empty() || std::find(spec.tags.begin(), spec.tags.end(), o.layer) != spec.tags.end();
}

// Lane drawmarks (M-8): the convex hull of points (anticlockwise; fewer than 3 points: none).
std::vector<gp_Pnt2d> convexHull(std::vector<gp_Pnt2d> p) {
  std::sort(p.begin(), p.end(), [](const gp_Pnt2d& a, const gp_Pnt2d& b) { return a.X() < b.X() || (a.X() == b.X() && a.Y() < b.Y()); });
  p.erase(std::unique(p.begin(), p.end(), [](const gp_Pnt2d& a, const gp_Pnt2d& b) { return a.Distance(b) < 1e-6; }), p.end());
  if (p.size() < 3) return {};
  const auto cross = [](const gp_Pnt2d& o, const gp_Pnt2d& a, const gp_Pnt2d& b) {
    return (a.X() - o.X()) * (b.Y() - o.Y()) - (a.Y() - o.Y()) * (b.X() - o.X());
  };
  std::vector<gp_Pnt2d> h(2 * p.size());
  std::size_t k = 0;
  for (std::size_t i = 0; i < p.size(); ++i) {
    while (k >= 2 && cross(h[k - 2], h[k - 1], p[i]) <= 1e-9) --k;
    h[k++] = p[i];
  }
  for (std::size_t i = p.size() - 1, t = k + 1; i-- > 0;) {
    while (k >= t && cross(h[k - 2], h[k - 1], p[i]) <= 1e-9) --k;
    h[k++] = p[i];
  }
  h.resize(k - 1);
  if (h.size() < 3) return {};
  return h;
}

struct Projection {
  gp_Ax3 frame;
  gp_Trsf toLocal;
  explicit Projection(const gp_Ax3& f) : frame(f) { toLocal.SetTransformation(f); }
  gp_Pnt local(const gp_Pnt& p) const { return p.Transformed(toLocal); }
  gp_Pnt2d uv(const gp_Pnt& p) const {
    const gp_Pnt l = local(p);
    return gp_Pnt2d(l.X(), l.Y());
  }
  gp_Dir localDir(const gp_Dir& d) const { return d.Transformed(toLocal); }
};

Item line(Pen pen, const gp_Pnt2d& a, const gp_Pnt2d& b) {
  Item i;
  i.kind = Item::Kind::Line;
  i.pen = pen;
  i.points = {a, b};
  return i;
}

// docs/lanes/struct2 (A7-2): the 床下の換気孔 (令第22条) on the 基礎・土台伏図, from the structural specifications
// (underfloor_vent, docs/397). With vents (換気孔): along each outer sill run of the frame (the foundation's outer stem
// under it), as few vents as keep them no farther apart than the spacing given, evenly (the first and last half a gap in
// from the ends, clear of the corners) and each moved off the columns and anchor bolts on the run (150 mm clear, to the
// middle of the nearest clear stretch; more vents when that opens a gap over the spacing): a small box across the stem
// with its diagonals (3 × 1.2 mm on paper),
// the legend naming them with the spacing and area. With 基礎パッキン: no marks, a note. Nothing without the input.
// Lane doma (docs/lanes/doma.md): the earth floors (土間) of the storey a plan shows (their floor at or under the cut,
// within a storey of it), each with its outline in the view and its middle.
struct EarthFloorOnPlan {
  doc::EarthFloorShape shape;
  std::vector<gp_Pnt2d> outline;
  gp_Pnt2d middle;
  bool lowered = false;  // lane refbuild3: a timber floor let down (LoweredFloor.h), not an earth floor
};
std::vector<EarthFloorOnPlan> earthFloorsOnPlan(const doc::Document& document, const ViewSpec& spec, const Projection& proj,
                                                bool lowered = false) {
  std::vector<EarthFloorOnPlan> out;
  const double z = spec.frame.Location().Z();
  std::vector<doc::EarthFloorShape> shapes;
  if (lowered)
    for (doc::LoweredFloorShape& l : doc::loweredFloorsIn(document)) {
      // Lane upperfloor1: a framing plan of one storey says its own storey's.
      if (spec.framingPreset == "second_floor" ? !l.upper() : (spec.framingPreset == "foundation" || spec.framingPreset == "first_floor") && l.upper()) continue;
      doc::EarthFloorShape s;
      s.room = l.room;
      s.name = l.name;
      s.outline = std::move(l.outline);
      s.floorZ = l.floorZ;
      s.floorOffset = -l.drop;
      shapes.push_back(std::move(s));
    }
  else shapes = doc::earthFloorsIn(document);
  for (doc::EarthFloorShape& s : shapes) {
    // (the 基礎・土台伏図 is cut under the floor: the storey over it)
    // (lane refbuild3: the 1階床伏図 is cut a little under the floor)
    const bool under = (spec.framingPreset == "foundation" && s.floorZ > z && s.floorZ < z + 2500.0) ||
                       (lowered && (spec.framingPreset == "first_floor" || spec.framingPreset == "second_floor") && s.floorZ > z && s.floorZ < z + 1000.0);
    if (!document.isVisible(s.room) || (!under && (s.floorZ > z + 1.0 || s.floorZ < z - 2500.0))) continue;
    EarthFloorOnPlan e;
    double u = 0, v = 0;
    for (const gp_Pnt& p : s.outline) {
      e.outline.push_back(proj.uv(gp_Pnt(p.X(), p.Y(), s.floorZ)));
      u += e.outline.back().X();
      v += e.outline.back().Y();
    }
    e.middle = gp_Pnt2d(u / static_cast<double>(e.outline.size()), v / static_cast<double>(e.outline.size()));
    e.shape = std::move(s);
    e.lowered = lowered;
    out.push_back(std::move(e));
  }
  return out;
}
std::string earthFloorLevelText(double offset) {
  const long long f = std::llround(offset);
  return f == 0 ? std::string("FL±0") : "FL" + std::string(f > 0 ? "+" : "-") + std::to_string(std::llabs(f));
}
// On a plan: a part of a room made an earth floor says so in itself (土間 and its floor from the FL; a whole room's is
// in the room's tag). On the 基礎・土台伏図: the 土間コンクリート's thickness and its top, where the foundation has it.
// Lane pile2 (docs/lanes/pile2.md): the piles (基礎ぐい) on the 基礎・土台伏図 and the 杭位置図: each pile's mark (⊕, its
// place as given: also a pile whose size is not given and so has no solid), and on the 杭位置図 its number (P1...) and,
// for a pile off a grid line, its distance from the nearest line each way (a pile on the lines is placed by the grid's
// spans). The piles' solids themselves are not drawn (selected()).
void addPileMarks(const doc::Document& document, const ViewSpec& spec, const Projection& proj, View& view) {
  if (spec.foundationPart == "sill") return;  // lane plainframe1 (6): the piles are the 基礎伏図's
  const auto plans = doc::pilePlans(document);
  if (plans.empty()) return;
  // On paper at the view's scale; a framing plan not given one is laid out at 1:50 (docs/295).
  const double paper = spec.paperScale > 0 ? spec.paperScale : 50.0;
  const double cutZ = spec.frame.Location().Z();
  // The middle of all the piles: a distance's dimension line goes from its pile towards it (inside the plan, clear of the
  // grid's spans and the overall dimensions outside).
  gp_XY middle(0, 0);
  int count = 0;
  for (const doc::PilePlan& plan : plans)
    for (const doc::PilePoint& p : plan.piles) middle += proj.uv(gp_Pnt(p.x, p.y, cutZ)).XY(), ++count;
  if (count) middle /= count;
  int marked = 0;
  for (const doc::PilePlan& plan : plans) {
    if (!spec.within.empty() && plan.foundation != spec.within && !document.isAncestor(spec.within, plan.foundation)) continue;
    for (const doc::PilePoint& p : plan.piles) {
      const gp_Pnt2d c = proj.uv(gp_Pnt(p.x, p.y, cutZ));
      for (Item& i : doc::pileMark(c, paper)) view.items.push_back(std::move(i));
      ++marked;
      if (!spec.pilePlan) continue;
      view.members.push_back({c, (plans.size() > 1 ? plan.name + " " : std::string()) + p.n});
      // The distances from the nearest grid line of each family, when the pile is off it.
      for (int family = 0; family < 2; ++family) {
        const GridMark* best = nullptr;
        double off = 0;
        for (const GridMark& g : view.grids) {
          if (g.family != family || !g.inPlan) continue;
          const gp_Vec2d n(-g.direction.Y(), g.direction.X());
          const double d = gp_Vec2d(g.point, c).Dot(n);
          if (!best || std::abs(d) < std::abs(off)) best = &g, off = d;
        }
        if (!best || std::abs(off) < 1.0) continue;
        const gp_Vec2d n(-best->direction.Y(), best->direction.X());
        const gp_Pnt2d foot = c.Translated(-n * off);
        char text[32];
        std::snprintf(text, sizeof text, "%.0f", std::abs(off));
        // The dimension line 4 mm on paper beside the pile, along the grid line, on the side of the piles' middle.
        gp_Vec2d along(best->direction.X(), best->direction.Y());
        if (along.Dot(gp_Vec2d(c.XY(), middle)) < 0) along.Reverse();
        view.dimensions.push_back({foot, c, along * (4.0 * paper), text});
      }
    }
  }
  if (!marked) return;
  view.symbols.insert("foundation_pile");
  // The framing plan's two notes go up with the others: at the foot of the sheet they met the legend's third row (the
  // pile's) (DrawingSheet leaves them out there when the pile's mark is drawn).
  view.calculationNotes.push_back("概略検討用／断面・接合未照査");
  if (spec.pilePlan) view.calculationNotes.push_back("杭の支持力・杭頭の接合は未照査（杭の仕様表）");  // lane structdraw (C-1): the 基礎 is drawn
  if (spec.pilePlan) {
    view.calculationNotes.push_back("杭の位置は基礎の計画の入力（杭の中心）。通り芯に乗らない杭は一番近い通り芯からの寸法を示します。");
    view.calculationNotes.push_back("杭の仕様は杭の仕様表、照合は基礎・地盤説明書の基礎ぐいの行によります。");
  }
}

// Lane draftfix (the owner 2026-12-16「下の梁が見えてる？」, 例題G 玄関): each 上がり框 of the earth floor as the line where the
// floor drops to it: of the step's plan box, the long side nearer the earth floor's middle (the other side meets the floor
// at its own height: no line there).
void addStepEdges(const doc::Document& document, const EarthFloorOnPlan& e, const Projection& proj, View& view) {
  gp_XY middle(0, 0);
  for (const gp_Pnt& p : e.shape.outline) middle += gp_XY(p.X(), p.Y());
  if (e.shape.outline.empty()) return;
  middle /= static_cast<double>(e.shape.outline.size());
  for (const doc::Object& o : document.objects()) {
    const auto kind = o.attributes.find("kind"), of = o.attributes.find("earth_floor_room");
    if (kind == o.attributes.end() || kind->second != "entrance_step" || of == o.attributes.end() || of->second != e.shape.room ||
        !document.isVisible(o.id))
      continue;
    // Lane refbuild3: the boards round a lowered floor stand under the walls' faces: the walls' lines are drawn there.
    if (const auto part = o.attributes.find("lowered_floor_part"); part != o.attributes.end() && part->second == "board") continue;
    const Bnd_Box b = document.worldBounds(o);
    if (b.IsVoid()) continue;
    double x0, y0, z0, x1, y1, z1;
    b.Get(x0, y0, z0, x1, y1, z1);
    const double z = e.shape.floorZ;
    gp_Pnt a, c;
    if (x1 - x0 >= y1 - y0) {
      const double y = std::abs(y0 - middle.Y()) < std::abs(y1 - middle.Y()) ? y0 : y1;
      a = gp_Pnt(x0, y, z), c = gp_Pnt(x1, y, z);
    } else {
      const double x = std::abs(x0 - middle.X()) < std::abs(x1 - middle.X()) ? x0 : x1;
      a = gp_Pnt(x, y0, z), c = gp_Pnt(x, y1, z);
    }
    view.items.push_back(line(Pen::Visible, proj.uv(a), proj.uv(c)));
  }
}
// Lane draftfix (the owner 2026-12-16): an earth floor told from the floor round it, as plans draw it: its finish's tile
// joints when its room's floor is given as タイル (the tile's size from 「300角」 and the like, else 300), else a light
// hatch (thin lines at 45°, 2 mm apart on paper), within its outline. Under the words (kFloorPatternLegend).
void addFloorPattern(const doc::Document& document, const EarthFloorOnPlan& e, double sp, View& view) {
  if (e.outline.size() < 3) return;
  std::string finish;
  if (const doc::Object* marker = document.find(e.shape.room)) finish = doc::roomFinishOf(*marker).floor;
  const bool tile = finish.find("タイル") != std::string::npos;
  double size = 300.0;
  if (tile) {
    std::smatch m;
    if (std::regex_search(finish, m, std::regex("([0-9]{2,4})\\s*(mm)?\\s*(角|□)"))) size = std::stod(m[1].str());
  }
  double u0 = 1e300, v0 = 1e300, u1 = -1e300, v1 = -1e300;
  for (const gp_Pnt2d& p : e.outline) u0 = std::min(u0, p.X()), v0 = std::min(v0, p.Y()), u1 = std::max(u1, p.X()), v1 = std::max(v1, p.Y());
  // The parts of the line p + t d inside the outline (even-odd).
  const auto clip = [&](const gp_Pnt2d& p, const gp_Vec2d& d) {
    std::vector<double> ts;
    for (std::size_t i = 0, j = e.outline.size() - 1; i < e.outline.size(); j = i++) {
      const gp_Vec2d s(e.outline[j], e.outline[i]);
      const double den = d.Crossed(s);
      if (std::abs(den) < 1e-12) continue;
      const gp_Vec2d w(p, e.outline[j]);
      const double t = w.Crossed(s) / den, k = w.Crossed(d) / den;
      if (k >= 0 && k < 1) ts.push_back(t);
    }
    std::sort(ts.begin(), ts.end());
    std::vector<std::pair<gp_Pnt2d, gp_Pnt2d>> parts;
    for (std::size_t i = 0; i + 1 < ts.size(); i += 2)
      if (ts[i + 1] - ts[i] > 1e-6) parts.push_back({p.Translated(d * ts[i]), p.Translated(d * ts[i + 1])});
    return parts;
  };
  const std::string legend = std::string(kFloorPatternLegend) +
                             (tile ? "タイル目地 " + std::to_string(static_cast<int>(std::lround(size))) + " 角（床の仕上げから）" : "網掛け（土間）");
  const auto put = [&](const gp_Pnt2d& a, const gp_Pnt2d& b) {
    Item l = line(Pen::Visible, a, b);
    l.legend = legend;
    l.rgb = 0x8C8C8C;
    l.width = 0.09;
    view.items.push_back(std::move(l));
  };
  if (tile) {
    for (double u = u0 + size; u < u1 - 1.0; u += size)
      for (const auto& [a, b] : clip(gp_Pnt2d(u, v0 - 1), gp_Vec2d(0, 1))) put(a, b);
    for (double v = v0 + size; v < v1 - 1.0; v += size)
      for (const auto& [a, b] : clip(gp_Pnt2d(u0 - 1, v), gp_Vec2d(1, 0))) put(a, b);
    return;
  }
  const double gap = 2.0 * sp * std::sqrt(2.0);  // along u between lines 2 mm apart at 45°
  for (double c = u0 - (v1 - v0); c < u1; c += gap)
    for (const auto& [a, b] : clip(gp_Pnt2d(c, v0), gp_Vec2d(1, 1))) put(a, b);
}
void addEarthFloors(const doc::Document& document, const ViewSpec& spec, const Projection& proj, View& view) {
  const bool foundation = spec.framingPreset == "foundation", floorFraming = spec.framingPreset == "first_floor" || spec.framingPreset == "second_floor";
  const double sp = spec.paperScale > 0 ? spec.paperScale : 100.0;
  std::vector<EarthFloorOnPlan> floors = earthFloorsOnPlan(document, spec, proj, true);  // lane refbuild3: the lowered floors too
  if (!floorFraming)
    for (EarthFloorOnPlan& e : earthFloorsOnPlan(document, spec, proj)) floors.push_back(std::move(e));
  for (const EarthFloorOnPlan& e : floors) {
    std::vector<std::string> lines;
    if (e.lowered && (foundation || floorFraming)) {
      lines = {foundation ? "この上の床を下げる" : "床を下げる", "(" + earthFloorLevelText(e.shape.floorOffset) + ")"};
      if (const std::string dug = foundation ? doc::deepFoundationWords(document, e.shape.room) : std::string(); !dug.empty())
        lines.push_back(dug);  // lane refbuild6: and the concrete under it
    } else if (e.lowered) {
      // the room's tag has its FL
    } else if (foundation) {
      bool concrete = false;
      for (const doc::Object& o : document.objects()) {
        const auto kind = o.attributes.find("kind"), of = o.attributes.find("earth_floor_room");
        concrete |= kind != o.attributes.end() && kind->second == "foundation_earth_floor" && of != o.attributes.end() &&
                    of->second == e.shape.room && document.isVisible(o.id);
      }
      if (!concrete) continue;
      lines = {"土間コンクリート", "t" + doc::thicknessText(e.shape.thickness) + "（天端 " + earthFloorLevelText(e.shape.floorOffset) + "）"};
    } else if (!e.shape.whole) {
      lines = {"土間", "(" + earthFloorLevelText(e.shape.floorOffset) + ")"};
    }
    // Lane draftfix (the owner 2026-12-16): the 上がり框's edge on the earth floor's side, one line (stepAsOneLine).
    if (!foundation && !floorFraming && stepAsOneLine(spec)) addStepEdges(document, e, proj, view);
    if (lines.empty()) {
      if (!foundation && !e.lowered) addFloorPattern(document, e, sp, view);
      continue;
    }
    const double step = 3.0 * sp;
    const std::vector<std::string> given = lines;
    double wordHeight = 2.5;  // lane draftfix: 2 mm as the last try in a crowded small earth floor
    const auto block = [&](const gp_Pnt2d& at) {
      std::vector<Item> out;
      for (std::size_t k = 0; k < lines.size(); ++k) {
        Item text;
        text.kind = Item::Kind::Text;
        text.pen = Pen::Text;
        text.hAlign = 1;
        text.vAlign = 1;
        text.height = wordHeight;  // lane drawcheck: the 基礎・土台伏図 as the plans: 2.5 mm, 2 mm only where crowded (was 2.0 always)
        text.text = lines[k];
        text.points = {gp_Pnt2d(at.X(), at.Y() + step * (static_cast<double>(lines.size()) - 1) / 2 - step * static_cast<double>(k))};
        out.push_back(std::move(text));
      }
      return out;
    };
    // In the earth floor, off the lines and words drawn there (a door's swing, a device, an arrow): its middle when
    // that is clear, else the nearest clear place in it, else its middle (the sheet's check then says so).
    double u0 = 1e300, v0 = 1e300, u1 = -1e300, v1 = -1e300;
    for (const gp_Pnt2d& p : e.outline) {
      u0 = std::min(u0, p.X());
      v0 = std::min(v0, p.Y());
      u1 = std::max(u1, p.X());
      v1 = std::max(v1, p.Y());
    }
    std::vector<Item> chosen = block(e.middle);
    bool placed = false;
    // Lane draftfix: first as clear of the lines as the sheet check asks (0.8 mm: the 上がり框's one line by 「(FL-180)」 in
    // 例題H), its two lines, then as one line (「土間 (FL-180)」, a small earth floor); then as close as before (0.3 mm).
    std::string joined;
    for (const std::string& l : given) joined += (joined.empty() ? "" : " ") + l;
    // Then (例題H: a small 土間 with a brace's mark in it, 「(FL-180)」 left on its middle over the mark) clear with no margin,
    // as the sheet check measures, one line then two; still in the earth floor (never out of it on a long leader).
    // Last, finer steps (0.5 mm) and the words 2 mm high (a 1-bay 土間 with a brace's mark in it, 例題H). Where none is
    // clear, its middle, as before (the sheet check names it); never out of the earth floor on a leader.
    // Lane drawcheck §11 (small_text): on the 基礎・土台伏図 never 2 mm: with no clear place in it at 2.5 mm, see below.
    for (int attempt = 0; attempt < (foundation ? 5 : 7) && !placed; ++attempt) {
    const double gap = attempt < 2 ? 0.8 : attempt == 2 ? 0.3 : 0.0;
    lines = attempt == 1 || attempt == 3 || attempt == 5 ? std::vector<std::string>{joined} : given;
    wordHeight = attempt >= 5 ? 2.0 : 2.5;
    const double stepMm = attempt >= 3 ? 0.5 : 1.5;
    const int rings = attempt >= 3 ? 36 : 12;
    for (int ring = 0; ring <= rings && !placed; ++ring)
      for (int i = -ring; i <= ring && !placed; ++i)
        for (int j = -ring; j <= ring && !placed; ++j) {
          if (std::max(std::abs(i), std::abs(j)) != ring) continue;
          const gp_Pnt2d at(e.middle.X() + i * stepMm * sp, e.middle.Y() + j * stepMm * sp);
          if (at.X() < u0 || at.X() > u1 || at.Y() < v0 || at.Y() > v1) continue;
          std::vector<Item> tried = block(at);
          bool clear = true;
          for (const Item& t : tried) clear = clear && textFitsInside(t, e.outline, sp, std::min(0.3, gap)) && textIsClear(t, view.items, sp, gap);
          if (!clear) continue;
          chosen = std::move(tried);
          placed = true;
        }
    }
    // Lane drawcheck §11 (例題E〜I: a small 玄関's 土間 among the stems and the anchors): no clear place in it at the readable
    // height. The slab's thickness and top in the sheet's notes (named by its room), and in the slab 「土間」 only, where that
    // is clear; never 2 mm, and never led out of the slab (a note led far out widened the drawing: its split moved).
    if (!placed && e.lowered) {  // lane refbuild3: no clear place: in the sheet's notes, by the room's name
      view.calculationNotes.push_back("下げた床：「" + e.shape.name + "」の床は " + earthFloorLevelText(e.shape.floorOffset));
      continue;
    }
    if (!placed && foundation) {
      view.calculationNotes.push_back("土間コンクリート（「" + e.shape.name + "」の土間）：" + given.back());
      lines = {"土間"};
      wordHeight = doc::kReadableTextHeight;
      for (int ring = 0; ring <= 36 && !placed; ++ring)
        for (int i = -ring; i <= ring && !placed; ++i)
          for (int j = -ring; j <= ring && !placed; ++j) {
            if (std::max(std::abs(i), std::abs(j)) != ring) continue;
            const gp_Pnt2d at(e.middle.X() + i * 0.5 * sp, e.middle.Y() + j * 0.5 * sp);
            if (at.X() < u0 || at.X() > u1 || at.Y() < v0 || at.Y() > v1) continue;
            std::vector<Item> tried = block(at);
            if (!textFitsInside(tried[0], e.outline, sp, 0.0) || !textIsClear(tried[0], view.items, sp, 0.0)) continue;
            chosen = std::move(tried);
            placed = true;
          }
      if (!placed) continue;
    }
    // Lane drawreview6 (例題G の設備図 1:150): the plans as the 基礎・土台伏図 above: not at 2 mm where 「土間」 alone is clear at the
    // readable height: its level then goes in the sheet's notes, by the room's name.
    if (!foundation && (!placed || wordHeight < doc::kReadableTextHeight - 0.05)) {
      const std::vector<std::string> small = lines;
      const double smallHeight = wordHeight;
      lines = {"土間"};
      wordHeight = doc::kReadableTextHeight;
      bool alone = false;
      for (int ring = 0; ring <= 36 && !alone; ++ring)
        for (int i = -ring; i <= ring && !alone; ++i)
          for (int j = -ring; j <= ring && !alone; ++j) {
            if (std::max(std::abs(i), std::abs(j)) != ring) continue;
            const gp_Pnt2d at(e.middle.X() + i * 0.5 * sp, e.middle.Y() + j * 0.5 * sp);
            if (at.X() < u0 || at.X() > u1 || at.Y() < v0 || at.Y() > v1) continue;
            std::vector<Item> tried = block(at);
            if (!textFitsInside(tried[0], e.outline, sp, 0.0) || !textIsClear(tried[0], view.items, sp, 0.0)) continue;
            chosen = std::move(tried);
            alone = true;
          }
      if (alone) view.calculationNotes.push_back("土間の高さ：「" + e.shape.name + "」の土間 " + earthFloorLevelText(e.shape.floorOffset) + "。");
      else lines = small, wordHeight = smallHeight;
    }
    for (Item& t : chosen) view.items.push_back(std::move(t));
    if (!foundation && !e.lowered) addFloorPattern(document, e, sp, view);
  }
}
void addUnderfloorVents(const doc::Document& document, const ViewSpec& spec, const Projection& proj, View& view) {
  const doc::StructuralSpecs specs = doc::structuralSpecsOf(document);
  if (specs.underfloorVent == "packing") {
    view.calculationNotes.push_back("床下の換気：" + doc::underfloorVentText(specs) +
                                    "（令第22条の換気孔に代えて基礎パッキンによる。換気孔の印は描いていない）");
    return;
  }
  if (specs.underfloorVent == "airtight") {  // lane sheetnotes
    view.calculationNotes.push_back("床下：" + doc::underfloorVentText(specs) + "（換気孔の印は描いていない）");
    return;
  }
  if (specs.underfloorVent != "vents") return;
  const double paper = spec.paperScale > 0 ? spec.paperScale : 100.0;
  // The outer sill runs (frame keys sill/x<at>/<n>, sill/y<at>/<n>; inner ones are sill/inner/...): per run, its line and
  // extent.
  struct Run {
    bool alongX = true;
    double line = 0, a = 1e300, b = -1e300, z = 0;
  };
  std::map<std::string, Run> runs;
  for (const doc::Object& o : document.objects()) {
    const auto key = o.attributes.find("frame_key");
    const auto kind = o.attributes.find("kind");
    if (key == o.attributes.end() || o.shape.IsNull() || !document.isVisible(o.id)) continue;
    if (kind != o.attributes.end() && (kind->second == "joint" || kind->second == "anchor_bolt")) continue;
    const std::string& k = key->second;
    if (k.rfind("sill/x", 0) != 0 && k.rfind("sill/y", 0) != 0) continue;
    const auto slash = k.rfind('/');
    if (slash <= 5) continue;
    if (!spec.within.empty() && o.id != spec.within && !document.isAncestor(spec.within, o.id)) continue;
    const Bnd_Box box = document.worldBounds(o);
    if (box.IsVoid()) continue;
    double x0, y0, z0, x1, y1, z1;
    box.Get(x0, y0, z0, x1, y1, z1);
    Run& r = runs[k.substr(0, slash)];
    r.alongX = k[5] == 'y';  // sill/y<at>: the run at y = at, along X
    r.line = r.alongX ? (y0 + y1) / 2 : (x0 + x1) / 2;
    r.a = std::min(r.a, r.alongX ? x0 : y0);
    r.b = std::max(r.b, r.alongX ? x1 : y1);
    r.z = std::max(r.z, z1);
  }
  // What a vent must keep clear of on a run (a vent cuts the stem): the columns and the anchor bolts on its line.
  std::vector<std::pair<gp_Pnt2d, double>> obstacles;  // plan point, half its size along the run
  for (const doc::Object& o : document.objects()) {
    const auto kind = o.attributes.find("kind");
    if (kind == o.attributes.end() || o.shape.IsNull()) continue;
    if (kind->second != "column" && kind->second != "through_column" && kind->second != "anchor_bolt") continue;
    const Bnd_Box box = document.worldBounds(o);
    if (box.IsVoid()) continue;
    double x0, y0, z0, x1, y1, z1;
    box.Get(x0, y0, z0, x1, y1, z1);
    obstacles.push_back({gp_Pnt2d((x0 + x1) / 2, (y0 + y1) / 2), std::max(x1 - x0, y1 - y0) / 2});
  }
  int count = 0;
  for (const auto& [prefix, r] : runs) {
    const double length = r.b - r.a;
    if (length <= 1.0) continue;
    // The clear stretches of the run between the columns and bolts on it (a vent 150 mm and more from them).
    constexpr double kClear = 150.0;
    std::vector<std::pair<double, double>> blocked;
    for (const auto& [p, half] : obstacles) {
      const double across = r.alongX ? p.Y() : p.X(), at = r.alongX ? p.X() : p.Y();
      if (std::abs(across - r.line) > 120.0 || at < r.a - half || at > r.b + half) continue;
      blocked.push_back({at - half - kClear, at + half + kClear});
    }
    const auto place = [&](double t) {  // t, or the middle of the clear stretch nearest it
      double lo = r.a, hi = r.b;
      bool inside = false;
      for (const auto& [b0, b1] : blocked) {
        if (t > b0 && t < b1) inside = true;
      }
      if (!inside) return t;
      double best = t, bestD = 1e300;
      std::vector<double> edges = {r.a};
      for (const auto& [b0, b1] : blocked) edges.push_back(b0), edges.push_back(b1);
      edges.push_back(r.b);
      std::sort(edges.begin(), edges.end());
      for (std::size_t i = 0; i + 1 < edges.size(); ++i) {
        lo = edges[i], hi = edges[i + 1];
        const double mid = (lo + hi) / 2;
        bool clear = hi - lo > 1.0;
        for (const auto& [b0, b1] : blocked) clear = clear && !(mid > b0 && mid < b1);
        if (clear && std::abs(mid - t) < bestD) best = mid, bestD = std::abs(mid - t);
      }
      return best;
    };
    // As few vents as keep them no farther apart than the spacing (and the ends no farther than it from the first and
    // last), evenly, each moved off the columns and bolts.
    const double spacing = specs.ventSpacingMm > 0 ? specs.ventSpacingMm : length;
    int n = std::max(1, static_cast<int>(std::ceil(length / spacing - 1e-9)));
    std::vector<double> at;
    for (int tries = 0; tries < 8; ++tries, ++n) {
      at.clear();
      for (int k = 0; k < n; ++k) at.push_back(place(r.a + length * (k + 0.5) / n));
      std::sort(at.begin(), at.end());
      at.erase(std::unique(at.begin(), at.end(), [](double p, double q) { return std::abs(p - q) < 1.0; }), at.end());
      bool fits = at.front() - r.a <= spacing + 1e-6 && r.b - at.back() <= spacing + 1e-6;
      for (std::size_t k = 0; k + 1 < at.size(); ++k) fits = fits && at[k + 1] - at[k] <= spacing + 1e-6;
      if (fits) break;
    }
    for (const double t : at) {
      const gp_Pnt2d c = proj.uv(r.alongX ? gp_Pnt(t, r.line, r.z) : gp_Pnt(r.line, t, r.z));
      const gp_Pnt2d along = proj.uv(r.alongX ? gp_Pnt(t + 1, r.line, r.z) : gp_Pnt(r.line, t + 1, r.z));
      gp_Vec2d u(c, along);
      if (u.Magnitude() < 1e-9) continue;
      u.Normalize();
      const gp_Vec2d v(-u.Y(), u.X());
      const double hl = 1.5 * paper, hw = 0.6 * paper;
      const gp_Pnt2d p00 = c.Translated(-u * hl - v * hw), p10 = c.Translated(u * hl - v * hw), p11 = c.Translated(u * hl + v * hw),
                     p01 = c.Translated(-u * hl + v * hw);
      Item box;
      box.kind = Item::Kind::Polyline;
      box.pen = Pen::Visible;
      box.closed = true;
      box.points = {p00, p10, p11, p01};
      view.items.push_back(std::move(box));
      view.items.push_back(line(Pen::Visible, p00, p11));
      view.items.push_back(line(Pen::Visible, p01, p10));
      ++count;
    }
  }
  if (count > 0) view.symbols.insert("underfloor_vent|" + doc::underfloorVentText(specs));
  else
    view.calculationNotes.push_back("床下の換気：" + doc::underfloorVentText(specs) + "（外周の土台が無いので、換気孔の印は描いていない）");
}

// The insulation mark (docs/216, docs/217): a zigzag from a to b (on the sheet, model mm) in a band
// `thickness` wide: swinging 30 % of it (10 at least), a peak every 50 % (20 at least; docs/219:
// and 1.2 mm on paper at 1:scale when the scale is known). Nothing when shorter than 1.
// The insulation's row in the legend: only for a mark in the part of the section the sheet shows (例題K 窓まわり: the floor's foam, off it).
bool inWindow(const ViewSpec& spec, const gp_Pnt2d& a, const gp_Pnt2d& b) {
  if (!spec.window) return true;
  const auto& w = *spec.window;
  return std::max(a.X(), b.X()) > w[0] && std::min(a.X(), b.X()) < w[2] && std::max(a.Y(), b.Y()) > w[1] && std::min(a.Y(), b.Y()) < w[3];
}
// Lane marks1: the insulation's mark (MaterialMark.h) in a straight band of `thickness` round the line a-b: the fibre's zigzag
// as one line, the boards' grid (words that name neither: the fibre's).
std::vector<Item> insulationZigzag(const gp_Pnt2d& a, const gp_Pnt2d& b, double thickness, double scale, const std::string& text) {
  const gp_Vec2d along(a, b);
  const double length = along.Magnitude();
  if (length < 1.0) return {};
  const gp_Vec2d half = gp_Vec2d(-along.Y(), along.X()) * (std::max(thickness, 1.0) / 2 / length);
  const MarkLines lines = materialMark({{a.Translated(half), b.Translated(half), b.Translated(-half), a.Translated(-half)}},
                                       insulationMarkOf(text) == MarkOf::Board ? MarkOf::Board : MarkOf::Fibre, scale > 0.0 ? scale : 100.0, along);
  if (lines.empty() || insulationMarkOf(text) == MarkOf::Board) return markItems(lines);
  Item zigzag;
  zigzag.kind = Item::Kind::Polyline;
  zigzag.pen = Pen::Hatch;
  zigzag.points.push_back(lines.front().first);
  for (const auto& l : lines) zigzag.points.push_back(l.second);
  return {std::move(zigzag)};
}

// docs/218: where the insulation marks were put ("layer", "core", "middle"), for the legend.
std::vector<std::string> insulationPlaceNotes(const std::set<std::string>& places) {
  std::vector<std::string> out;
  if (places.count("layer")) out.push_back("仕様（層）に断熱の層がある物は、その層の中に描いています");
  // base499 (drawreview7, 例題F・N: the floor's insulation is drawn between the 大引, and this said 「根太の層の中」 for the roof's): only
  // the timbers of the parts it was put in the layer of.
  std::string timbers;
  for (const auto& [part, words] : {std::pair{"壁", "柱・間柱"}, std::pair{"屋根", "垂木"}, std::pair{"床", "根太"}, std::pair{"天井", "下地"}})
    if (places.count(std::string("core/") + part)) timbers += (timbers.empty() ? "" : "・") + std::string(words);
  if (!timbers.empty()) out.push_back("充填の断熱は、仕様（層）の" + timbers + "の層の中に描いています");
  if (places.count("middle")) out.push_back("仕様（層）で位置の分からない断熱は、厚さの中ほどに描いた印です（層の位置ではありません）");
  // docs/lanes/rooflayers.md (A3-4): a ceiling's insulation as a layer of its own.
  if (places.count("members")) out.push_back("床の充填断熱は、床の板の下、大引・根太などの間に描いています");  // lane housefix1
  if (places.count("deep"))  // lane drawreview6 (例題E 部分詳細図: told as between the 根太, drawn under them)
    out.push_back("要確認：床の充填断熱が根太の高さより厚いため、根太の下（大引の間）に描いた所があります。入れる所は決まっていません");
  if (places.count("ceiling")) out.push_back("天井断熱は、天井板の上に別の層（断熱材の厚さ）として描いています");
  if (places.count("beam_top"))
    out.push_back("桁上断熱は、桁の上端（屋根の軒の高さ、無ければ上のレベル）から上に別の層として描いています（桁の上の面材は描いていません）");
  out.push_back("基準の値との比較はしていません");
  return out;
}

// An edge (already in local coordinates: x, y on the sheet) as items: lines
// and arcs exactly, other curves as polylines within `deflection`.
void addLocalEdge(const TopoDS_Edge& edge, Pen pen, double deflection, std::vector<Item>& out) {
  if (BRep_Tool::Degenerated(edge)) return;
  BRepAdaptor_Curve c(edge);
  const double f = c.FirstParameter(), l = c.LastParameter();
  if (!(l > f)) return;
  if (c.GetType() == GeomAbs_Line) {
    const gp_Pnt a = c.Value(f), b = c.Value(l);
    if (a.Distance(b) < 1e-9) return;
    out.push_back(line(pen, gp_Pnt2d(a.X(), a.Y()), gp_Pnt2d(b.X(), b.Y())));
    return;
  }
  if (c.GetType() == GeomAbs_Circle) {
    const gp_Circ circle = c.Circle();
    const gp_Dir axis = circle.Axis().Direction();
    if (std::abs(axis.Z()) > 1 - 1e-9) {
      // Seen square on: an arc. Its angles from the start and end points.
      const gp_Pnt a = c.Value(f), b = c.Value(l), centre = circle.Location();
      Item i;
      i.kind = Item::Kind::Arc;
      i.pen = pen;
      i.centre = gp_Pnt2d(centre.X(), centre.Y());
      i.radius = circle.Radius();
      double sweep = l - f;
      double s = std::atan2(a.Y() - centre.Y(), a.X() - centre.X());
      if (axis.Z() < 0) s = std::atan2(b.Y() - centre.Y(), b.X() - centre.X());  // clockwise: from the end
      if (sweep > 2 * M_PI - 1e-9) {
        sweep = 2 * M_PI;
        s = 0.0;
      }
      i.start = s;
      i.sweep = sweep;
      out.push_back(i);
      return;
    }
  }
  GCPnts_QuasiUniformDeflection sample(c, std::max(deflection, 1e-4), f, l);
  if (!sample.IsDone() || sample.NbPoints() < 2) return;
  Item i;
  i.kind = Item::Kind::Polyline;
  i.pen = pen;
  for (int k = 1; k <= sample.NbPoints(); ++k) {
    const gp_Pnt p = sample.Value(k);
    i.points.push_back(gp_Pnt2d(p.X(), p.Y()));
  }
  // Seen edge-on (e.g. a circle in an elevation): straight; keep the ends.
  if (i.points.size() > 2) {
    const gp_Vec2d d(i.points.front(), i.points.back());
    bool straight = d.Magnitude() > 1e-9;
    for (const gp_Pnt2d& q : i.points) {
      if (!straight) break;
      straight = std::abs(d.Crossed(gp_Vec2d(i.points.front(), q))) / d.Magnitude() < 1e-6;
    }
    if (straight) i.points = {i.points.front(), i.points.back()};
  }
  out.push_back(i);
}

void addLocalEdges(const TopoDS_Shape& shape, Pen pen, double deflection, std::vector<Item>& out) {
  if (shape.IsNull()) return;
  for (TopExp_Explorer e(shape, TopAbs_EDGE); e.More(); e.Next()) addLocalEdge(TopoDS::Edge(e.Current()), pen, deflection, out);
}

std::string metres(double distanceMm) {
  char value[64];
  std::snprintf(value, sizeof value, "%.3f m", distanceMm / 1000.0);
  return value;
}

std::optional<DimensionMark> roadClearance(const std::array<gp_Pnt2d, 2>& edge,
                                           const std::vector<Item>& visible) {
  const auto inPlane = [](const gp_Pnt2d& p) { return gp_Pnt(p.X(), p.Y(), 0); };
  BRepBuilderAPI_MakeEdge road(inPlane(edge[0]), inPlane(edge[1]));
  if (!road.IsDone()) return std::nullopt;

  // Rebuild the drawn curves as ordinary planar edges. HLR's projected
  // topology is not suitable for the B-rep distance solver on older OCCT.
  BRep_Builder builder;
  TopoDS_Compound projection;
  builder.MakeCompound(projection);
  for (const Item& item : visible) {
    if (item.kind == Item::Kind::Arc) {
      const gp_Ax2 axes(inPlane(item.centre), gp_Dir(0, 0, 1), gp_Dir(1, 0, 0));
      const gp_Circ circle(axes, item.radius);
      BRepBuilderAPI_MakeEdge arc(circle, item.start, item.start + item.sweep);
      if (arc.IsDone()) builder.Add(projection, arc.Edge());
    } else if (item.kind == Item::Kind::Line || item.kind == Item::Kind::Polyline) {
      for (std::size_t i = 1; i < item.points.size(); ++i) {
        BRepBuilderAPI_MakeEdge segment(inPlane(item.points[i - 1]), inPlane(item.points[i]));
        if (segment.IsDone()) builder.Add(projection, segment.Edge());
      }
    }
  }
  if (projection.NbChildren() == 0) return std::nullopt;

  BRepExtrema_DistShapeShape distance(road.Edge(), projection);
  if (!distance.IsDone() || distance.NbSolution() < 1) return std::nullopt;
  const auto a = distance.PointOnShape1(1), b = distance.PointOnShape2(1);
  return DimensionMark{gp_Pnt2d(a.X(), a.Y()), gp_Pnt2d(b.X(), b.Y()), gp_Vec2d(0, 0), metres(distance.Value())};
}

// The distance from a point to an item's line (lines, arcs, polylines).
double distanceTo(const Item& item, const gp_Pnt2d& p) {
  auto toSegment = [&](const gp_Pnt2d& a, const gp_Pnt2d& b) {
    const gp_Vec2d ab(a, b), ap(a, p);
    const double len2 = ab.SquareMagnitude();
    const double t = len2 > 0 ? std::clamp(ap.Dot(ab) / len2, 0.0, 1.0) : 0.0;
    return p.Distance(gp_Pnt2d(a.XY() + ab.XY() * t));
  };
  switch (item.kind) {
    case Item::Kind::Line: return toSegment(item.points[0], item.points[1]);
    case Item::Kind::Polyline: {
      double best = 1e300;
      for (std::size_t k = 1; k < item.points.size(); ++k) best = std::min(best, toSegment(item.points[k - 1], item.points[k]));
      return best;
    }
    case Item::Kind::Arc: {
      double a = std::atan2(p.Y() - item.centre.Y(), p.X() - item.centre.X()) - item.start;
      while (a < 0) a += 2 * M_PI;
      while (a > 2 * M_PI) a -= 2 * M_PI;
      if (a <= item.sweep + 1e-9) return std::abs(p.Distance(item.centre) - item.radius);
      const gp_Pnt2d e0(item.centre.X() + item.radius * std::cos(item.start), item.centre.Y() + item.radius * std::sin(item.start));
      const gp_Pnt2d e1(item.centre.X() + item.radius * std::cos(item.start + item.sweep),
                        item.centre.Y() + item.radius * std::sin(item.start + item.sweep));
      return std::min(p.Distance(e0), p.Distance(e1));
    }
    default: return 1e300;
  }
}

std::vector<gp_Pnt2d> samples(const Item& item) {
  std::vector<gp_Pnt2d> out;
  if (item.kind == Item::Kind::Arc) {
    for (double t : {0.1, 0.5, 0.9}) {
      const double a = item.start + item.sweep * t;
      out.push_back(gp_Pnt2d(item.centre.X() + item.radius * std::cos(a), item.centre.Y() + item.radius * std::sin(a)));
    }
  } else if (item.points.size() >= 2) {
    for (double t : {0.1, 0.5, 0.9}) {
      // Along the whole line (by points: enough for the check).
      const double at = t * (item.points.size() - 1);
      const std::size_t k = std::min<std::size_t>(static_cast<std::size_t>(at), item.points.size() - 2);
      const double s = at - k;
      out.push_back(gp_Pnt2d(item.points[k].XY() * (1 - s) + item.points[k + 1].XY() * s));
    }
  }
  return out;
}

// The loops of a planar face (local coordinates) as polygons.
void addFill(const TopoDS_Face& face, double deflection, std::vector<Item>& out) {
  Item fill;
  fill.kind = Item::Kind::Fill;
  fill.pen = Pen::Fill;
  const TopoDS_Wire outer = BRepTools::OuterWire(face);
  for (TopExp_Explorer w(face, TopAbs_WIRE); w.More(); w.Next()) {
    std::vector<Item> edges;
    addLocalEdges(w.Current(), Pen::Fill, deflection, edges);
    std::vector<gp_Pnt2d> loop;
    for (const Item& e : edges) {
      std::vector<gp_Pnt2d> pts;
      if (e.kind == Item::Kind::Arc) {
        const int n = std::max(8, static_cast<int>(std::ceil(e.sweep / (M_PI / 18))));
        for (int k = 0; k <= n; ++k) {
          const double a = e.start + e.sweep * k / n;
          pts.push_back(gp_Pnt2d(e.centre.X() + e.radius * std::cos(a), e.centre.Y() + e.radius * std::sin(a)));
        }
      } else {
        pts = e.points;
      }
      if (pts.empty()) continue;
      // Chain: each edge joined to the loop at its nearer end.
      if (!loop.empty() && pts.back().Distance(loop.back()) < pts.front().Distance(loop.back())) std::reverse(pts.begin(), pts.end());
      if (loop.empty() && edges.size() > 1) {
        // Start so that the next edge joins at our end.
        const Item& next = edges[1];
        const gp_Pnt2d n0 = next.kind == Item::Kind::Arc ? gp_Pnt2d(next.centre.X() + next.radius * std::cos(next.start),
                                                                     next.centre.Y() + next.radius * std::sin(next.start))
                                                          : next.points.front();
        const gp_Pnt2d n1 = next.kind == Item::Kind::Arc
                                ? gp_Pnt2d(next.centre.X() + next.radius * std::cos(next.start + next.sweep),
                                           next.centre.Y() + next.radius * std::sin(next.start + next.sweep))
                                : next.points.back();
        const double endJoin = std::min(pts.back().Distance(n0), pts.back().Distance(n1));
        const double startJoin = std::min(pts.front().Distance(n0), pts.front().Distance(n1));
        if (startJoin < endJoin) std::reverse(pts.begin(), pts.end());
      }
      loop.insert(loop.end(), pts.begin(), pts.end());
    }
    if (loop.size() < 3) continue;
    if (w.Current().IsSame(outer)) fill.points = loop;
    else fill.holes.push_back(loop);
  }
  if (fill.points.size() >= 3) out.push_back(fill);
}

// docs/173: hatching of the cut layers. A band of a cut face: where `across` (affine in the
// sheet's x, y: across = a0 + au x + av y) lies between lo and hi; `pattern` 1 single lines, 2
// crossed. Lines at 45 degrees on the sheet, `spacing` apart (view mm), clipped to the face's
// polygon (outer loop and holes, even-odd) and to the band.
struct HatchBand {
  double lo = 0.0, hi = 0.0;
  int pattern = 0;
};
// Lane structdraw (A-6): the pieces of the segment p-q inside the fill (its loops even-odd).
void clipToFill(const std::vector<const std::vector<gp_Pnt2d>*>& loops, const gp_Pnt2d& p, const gp_Pnt2d& q, std::vector<Item>& out) {
  const gp_Vec2d d(p, q);
  if (d.Magnitude() < 1e-9) return;
  std::vector<double> ts{0.0, 1.0};
  for (const auto* loop : loops) {
    const std::size_t m = loop->size();
    for (std::size_t k = 0; k < m; ++k) {
      const gp_Pnt2d& a = (*loop)[k];
      const gp_Pnt2d& b = (*loop)[(k + 1) % m];
      const gp_Vec2d e(a, b);
      const double den = d.X() * e.Y() - d.Y() * e.X();
      if (std::abs(den) < 1e-12) continue;
      const gp_Vec2d w(p, a);
      const double t = (w.X() * e.Y() - w.Y() * e.X()) / den, u = (w.X() * d.Y() - w.Y() * d.X()) / den;
      if (t > 0 && t < 1 && u >= 0 && u <= 1) ts.push_back(t);
    }
  }
  std::sort(ts.begin(), ts.end());
  const auto inside = [&](const gp_Pnt2d& c) {
    bool in = false;
    for (const auto* loop : loops) {
      const std::size_t m = loop->size();
      for (std::size_t k = 0, j = m - 1; k < m; j = k++) {
        const gp_Pnt2d& a = (*loop)[k];
        const gp_Pnt2d& b = (*loop)[j];
        if ((a.Y() > c.Y()) != (b.Y() > c.Y()) && c.X() < (b.X() - a.X()) * (c.Y() - a.Y()) / (b.Y() - a.Y()) + a.X()) in = !in;
      }
    }
    return in;
  };
  for (std::size_t k = 0; k + 1 < ts.size(); ++k) {
    if (ts[k + 1] - ts[k] < 1e-6) continue;
    const double mid = (ts[k] + ts[k + 1]) / 2;
    if (!inside(gp_Pnt2d(p.X() + d.X() * mid, p.Y() + d.Y() * mid))) continue;
    out.push_back(line(Pen::Visible, gp_Pnt2d(p.X() + d.X() * ts[k], p.Y() + d.Y() * ts[k]),
                       gp_Pnt2d(p.X() + d.X() * ts[k + 1], p.Y() + d.Y() * ts[k + 1])));
  }
}

// The part of a loop where lo <= a0 + au x + av y <= hi.
std::vector<gp_Pnt2d> withinBand(std::vector<gp_Pnt2d> loop, double a0, double au, double av, double lo, double hi) {
  for (const auto& [sign, limit] : {std::pair{1.0, lo}, std::pair{-1.0, hi}}) {
    const auto f = [&](const gp_Pnt2d& p) { return sign * (a0 + au * p.X() + av * p.Y() - limit); };
    std::vector<gp_Pnt2d> kept;
    for (std::size_t k = 0; k < loop.size(); ++k) {
      const gp_Pnt2d &a = loop[k], &b = loop[(k + 1) % loop.size()];
      const double fa = f(a), fb = f(b);
      if (fa >= 0) kept.push_back(a);
      if ((fa > 0 && fb < 0) || (fa < 0 && fb > 0)) kept.emplace_back(a.X() + (b.X() - a.X()) * fa / (fa - fb), a.Y() + (b.Y() - a.Y()) * fa / (fa - fb));
    }
    loop = std::move(kept);
  }
  return loop;
}

// `patterns`: the marks drawn (in `spec`'s window), for the legend.
void hatchFace(const Item& fill, double a0, double au, double av, const std::vector<HatchBand>& bands, double scale, std::vector<Item>& out,
               const ViewSpec* spec, std::set<int>& patterns) {
  if (fill.points.size() < 3 || scale <= 0.0) return;
  std::vector<const std::vector<gp_Pnt2d>*> loops{&fill.points};
  for (const auto& h : fill.holes) loops.push_back(&h);
  // Lane structdraw (A-6): each layer told apart: a line at every edge between two layers (the outer edges are the
  // body's own).
  const double g = std::hypot(au, av);
  if (g > 1e-9) {
    const gp_Vec2d gn(au / g, av / g), along(-av / g, au / g);
    double t0 = 1e300, t1 = -1e300;
    for (const gp_Pnt2d& q : fill.points) {
      const double t = along.X() * q.X() + along.Y() * q.Y();
      t0 = std::min(t0, t), t1 = std::max(t1, t);
    }
    // the point where `across` is v on the line t = 0 (across = a0 + g (gn . p))
    const auto at = [&](double v, double t) { return gp_Pnt2d(gn.X() * (v - a0) / g + along.X() * t, gn.Y() * (v - a0) / g + along.Y() * t); };
    for (std::size_t k = 0; k + 1 < bands.size(); ++k)
      if (std::abs(bands[k].hi - bands[k + 1].lo) < 0.5) clipToFill(loops, at(bands[k].hi, t0 - 1), at(bands[k].hi, t1 + 1), out);
  }
  // Lane marks1: each layer's mark (MaterialMark.h) in its own part of the face.
  for (const HatchBand& band : bands) {
    const MarkOf material = markOfPattern(band.pattern);
    if (material == MarkOf::None || band.hi - band.lo < 1e-6) continue;
    std::vector<MarkLoop> area;
    for (const auto* loop : loops) {
      MarkLoop part = g > 1e-9 ? withinBand(*loop, a0, au, av, band.lo, band.hi) : *loop;
      if (part.size() >= 3) area.push_back(std::move(part));
      else if (loop == loops.front()) break;
    }
    if (area.empty()) continue;
    const MarkLines lines = materialMark(area, material, scale, g > 1e-9 ? gp_Vec2d(-av / g, au / g) : gp_Vec2d(0, 0));
    if (std::any_of(lines.begin(), lines.end(), [&](const auto& l) { return !spec || inWindow(*spec, l.first, l.second); })) patterns.insert(band.pattern);
    for (Item& i : markItems(lines, markWidth(material))) out.push_back(std::move(i));
  }
}

// Which layers are hatched: structural timber crossed, plywood single lines (docs/173). Lane structdraw (A-6): insulation a
// zigzag (3); a structural layer the insulation is filled in (`filled`: the wall's, floor's or roof's insulation is 充填)
// the insulation too: at the cut it is the insulation between the studs or rafters, the members themselves being drawn
// where they are cut (矩計図の慣行: 構造材だけ木材の切り口).
// Lane structdraw (the research of 2026-12-17): 6 foam insulation (発泡系: a diagonal grid, 官庁営繕 作成基準 p.17), 3 fibre
// (繊維系: the zigzag, 品確法 住宅仕様書 図7-2); `filled` the pattern of the insulation filled in (0 none).
int insulationPatternOf(const std::string& words) {
  const MarkOf mark = insulationMarkOf(words);
  return mark == MarkOf::Board ? 6 : mark == MarkOf::Fibre ? 3 : 0;
}
// Lane draw4 (製図レビュー 3 N-5・A-6; JIS A 0150:1999 13.2.6「断面部分相互…を見分けるために、異なる…網掛け」, 13.6.1・付表2
// 材料構造表示記号「木材及び木造壁」「保温吸音材」（縮尺 1/20・1/50 程度は実形）, 13.6.3「表示記号にないものは…実形をかき、
// 所要の説明を記入する」): at a detail's scale (`detail`: 1:50 or finer, the 矩計図 and the 構造詳細図), a layer of spaced
// members (the wall's 柱・間柱 core, a floor's 根太・大引, a roof's 垂木) is not solid wood where it is cut: between the
// members it is the insulation filled in (`filled`), else the space (outlined, left blank); the members the cut does pass
// through are the frame's own bodies, crossed there (構造材だけ木材の切り口). At 1:100 a wall is one 木造壁 as before.
int hatchPattern(const std::string& name, const std::string& role, int filled = 0, bool detail = false) {
  if (const int p = insulationPatternOf(name)) return p;
  bool spaced = role == "core";
  for (const char* word : {"柱", "間柱", "根太", "垂木", "大引"}) spaced = spaced || name.find(word) != std::string::npos;
  if (detail && spaced) return name.find("通気") == std::string::npos ? filled : 0;  // lane drawpolish1: air, not insulation
  bool timber = spaced;
  for (const char* word : {"梁", "土台"}) timber = timber || name.find(word) != std::string::npos;
  if (timber) return filled ? filled : 2;
  for (const char* word : {"合板", "野地板", "面材"})
    if (name.find(word) != std::string::npos) return 1;
  if (detail)
    if (const MarkOf m = finishMarkOf(name); m != MarkOf::None) return patternOf(m);  // lane marks1
  if (detail && name.find("コンクリート") != std::string::npos) {  // lane marks1 (blocks, panels and forms are not)
    for (const char* word : {"ブロック", "パネル", "気泡", "型枠", "板"})
      if (name.find(word) != std::string::npos) return 0;
    return patternOf(doc::concreteByName(name));  // (codereview17: reinforced or plain only where it says so)
  }
  return 0;
}
// Lane marks1: the marks that need 1:10 or larger: the sheets' lines and the finishes'.
bool fineMark(int pattern) {
  const MarkOf m = markOfPattern(pattern);
  return m == MarkOf::Plywood || m == MarkOf::Plaster || m == MarkOf::TimberFinish || m == MarkOf::Tile || m == MarkOf::Tatami || m == MarkOf::Sheet;
}
// Lane marks1: a plan too small for a wall's layers (1:75, 1:100): its two faces with the posts between them, nothing filled.
bool plainWalls(const ViewSpec& spec) {
  return spec.kind == ViewKind::Plan && !doc::planDetail(spec) && std::max(spec.hatchScale, spec.paperScale) > kMarkedScale;
}
int filledInsulation(const doc::Object& o) {
  const std::string text = doc::Modeler::insulationText(o);
  if (text.find("充填") == std::string::npos) return 0;
  const int p = insulationPatternOf(text);
  return p ? p : 3;
}

std::string formatMm(double v) {
  char b[32];
  std::snprintf(b, sizeof b, "%.0f", std::round(v) == 0 ? 0.0 : v);
  return b;
}

}  // namespace

std::vector<Item> layerMarks(double x0, double y0, double x1, double y1, bool upright, const std::vector<LayerBand>& layers, double scale,
                             std::set<int>& patterns) {  // lane finishspec1
  std::vector<HatchBand> bands;
  double d = 0.0;
  for (const LayerBand& l : layers) {
    const int filled = l.filled.empty() ? 0 : insulationPatternOf(l.filled) ? insulationPatternOf(l.filled) : 3;
    bands.push_back({d, d + l.thickness, hatchPattern(l.name, l.role, filled, true)});
    if (scale > 10.0 && bands.back().pattern != 1 && fineMark(bands.back().pattern)) bands.back().pattern = 0;  // lane marks1
    d += l.thickness;
  }
  Item face;
  face.kind = Item::Kind::Fill;
  face.points = {gp_Pnt2d(x0, y0), gp_Pnt2d(x1, y0), gp_Pnt2d(x1, y1), gp_Pnt2d(x0, y1)};
  std::vector<Item> out;
  hatchFace(face, upright ? -x0 : y1, upright ? 1.0 : 0.0, upright ? 0.0 : -1.0, bands, scale, out, nullptr, patterns);
  return out;
}

std::vector<Item> insulationMark(const gp_Pnt2d& a, const gp_Pnt2d& b, double thickness, double scale, const std::string& text) {
  return insulationZigzag(a, b, thickness, scale, text);
}

namespace detail {
double levelDatumZ(const doc::Document& document) { return siteDatumZ(document); }  // lane nobori6
}  // namespace detail

ViewSpec planView(double cutZ) {
  ViewSpec s;
  s.kind = ViewKind::Plan;
  s.frame = gp_Ax3(gp_Pnt(0, 0, cutZ), gp::DZ(), gp::DX());
  return s;
}

namespace {
// Lane siteplan1: a fence on the 配置図: what it is, new or existing, how high; its name and remarks are on the 外構図 and its table.
std::string siteFenceWords(doc::SiteFence f) {
  f.name.clear(), f.note.clear(), f.thicknessMm = 0;
  return doc::fenceLabel(f);
}
}  // namespace

ViewSpec sitePlanView() {
  ViewSpec spec = planView(0);
  spec.kind = ViewKind::SitePlan;
  spec.title = "配置図（検討用）";
  spec.fill = spec.grid = spec.levels = spec.annotations = false;
  return spec;
}

ViewSpec sectionView(const gp_Pnt& point, const gp_Dir& towardsViewer) {
  ViewSpec s;
  s.kind = ViewKind::Section;
  gp_Vec n(towardsViewer.X(), towardsViewer.Y(), 0);
  if (n.Magnitude() < 1e-9) n = gp_Vec(0, -1, 0);
  const gp_Dir dir(n);
  const gp_Dir right = gp::DZ().Crossed(dir);  // up x towards-viewer: the sheet's right
  s.frame = gp_Ax3(point, dir, right);
  return s;
}

ViewSpec elevationView(const doc::Document& document, int side) {
  Bnd_Box all;
  for (const doc::Object& o : document.objects()) {
    if (!o.shape.IsNull() && document.isVisible(o.id)) all.Add(document.worldBounds(o));
  }
  double x0 = -1000, y0 = -1000, z0 = 0, x1 = 1000, y1 = 1000, z1 = 1000;
  if (!all.IsVoid()) all.Get(x0, y0, z0, x1, y1, z1);
  const double pad = 1000.0;
  ViewSpec s;
  s.kind = ViewKind::Elevation;
  s.plainWay = true;  // lane plainelev1
  // The viewer: south (-Y) looking north, east (+X), north (+Y), west (-X).
  static const gp_Dir viewers[4] = {gp_Dir(0, -1, 0), gp_Dir(1, 0, 0), gp_Dir(0, 1, 0), gp_Dir(-1, 0, 0)};
  const gp_Dir n = viewers[((side % 4) + 4) % 4];
  const gp_Pnt c((x0 + x1) / 2, (y0 + y1) / 2, 0);
  const double half = std::max(x1 - x0, y1 - y0) / 2 + pad;
  s.frame = gp_Ax3(c.Translated(gp_Vec(n) * half), n, gp::DZ().Crossed(n));
  return s;
}

Result<ViewSpec> framingView(const doc::Document& d, const std::string& preset, const std::string& within,
                             bool includeHidden, const std::vector<std::string>& tags) {
  try {
    const auto data = nlohmann::json::parse(construction::guideData("timber"));
    const auto& presets = data.at("outputs").at("framing_presets");
    if (!presets.contains(preset)) return Result<ViewSpec>::failure("Unknown framing preset: " + preset);
    if (!within.empty() && (!d.find(within) || !d.find(within)->isContainer()))
      return Result<ViewSpec>::failure("within must name a group");
    ViewSpec spec = planView(0);
    spec.within = within;
    spec.includeHidden = includeHidden;
    spec.tags =
        tags.empty() ? std::vector<std::string>{presets.at(preset).at("tag").get<std::string>()} : tags;
    spec.title = presets.at(preset).at("name");
    spec.hidden = presets.at(preset).value("hidden", true);
    spec.memberLabels = true;
    spec.framingPreset = preset;
    Bnd_Box all;
    for (const auto& o : d.objects())
      if (!o.shape.IsNull() && selected(d, o, spec)) all.Add(d.worldBounds(o));
    if (all.IsVoid())
      return Result<ViewSpec>::failure("Nothing to draw for the framing tag (check scope and visibility)");
    double x, y, z, X, Y, Z;
    all.Get(x, y, z, X, Y, Z);
    spec.frame.SetLocation(gp_Pnt(0, 0, Z + 10));
    return spec;
  } catch (const std::exception& e) {
    return Result<ViewSpec>::failure(e.what());
  }
}

namespace {
// docs/383: the view cut to a window (u0, v0, u1, v1).
bool inWindow(const gp_Pnt2d& p, const std::array<double, 4>& w) {
  return p.X() >= w[0] - 1e-9 && p.X() <= w[2] + 1e-9 && p.Y() >= w[1] - 1e-9 && p.Y() <= w[3] + 1e-9;
}
// Liang-Barsky: the part of a segment inside the window.
std::optional<std::pair<gp_Pnt2d, gp_Pnt2d>> clipSegment(const gp_Pnt2d& a, const gp_Pnt2d& b, const std::array<double, 4>& w) {
  double t0 = 0, t1 = 1;
  const double dx = b.X() - a.X(), dy = b.Y() - a.Y();
  const double p[4] = {-dx, dx, -dy, dy};
  const double q[4] = {a.X() - w[0], w[2] - a.X(), a.Y() - w[1], w[3] - a.Y()};
  for (int i = 0; i < 4; ++i) {
    if (std::abs(p[i]) < 1e-12) {
      if (q[i] < 0) return std::nullopt;
      continue;
    }
    const double t = q[i] / p[i];
    if (p[i] < 0) t0 = std::max(t0, t);
    else t1 = std::min(t1, t);
    if (t0 > t1) return std::nullopt;
  }
  return std::pair{gp_Pnt2d(a.X() + dx * t0, a.Y() + dy * t0), gp_Pnt2d(a.X() + dx * t1, a.Y() + dy * t1)};
}
// Sutherland-Hodgman: a closed outline cut by the window (the window's edge closes it).
std::vector<gp_Pnt2d> clipPolygon(const std::vector<gp_Pnt2d>& in, const std::array<double, 4>& w) {
  std::vector<gp_Pnt2d> out = in;
  for (int side = 0; side < 4 && !out.empty(); ++side) {
    const auto inside = [&](const gp_Pnt2d& p) {
      switch (side) {
        case 0: return p.X() >= w[0];
        case 1: return p.X() <= w[2];
        case 2: return p.Y() >= w[1];
        default: return p.Y() <= w[3];
      }
    };
    const auto cross = [&](const gp_Pnt2d& a, const gp_Pnt2d& b) {
      const double t = side == 0 ? (w[0] - a.X()) / (b.X() - a.X())
                     : side == 1 ? (w[2] - a.X()) / (b.X() - a.X())
                     : side == 2 ? (w[1] - a.Y()) / (b.Y() - a.Y())
                                 : (w[3] - a.Y()) / (b.Y() - a.Y());
      return gp_Pnt2d(a.X() + (b.X() - a.X()) * t, a.Y() + (b.Y() - a.Y()) * t);
    };
    std::vector<gp_Pnt2d> next;
    for (std::size_t i = 0; i < out.size(); ++i) {
      const gp_Pnt2d& cur = out[i];
      const gp_Pnt2d& prev = out[(i + out.size() - 1) % out.size()];
      if (inside(cur)) {
        if (!inside(prev)) next.push_back(cross(prev, cur));
        next.push_back(cur);
      } else if (inside(prev)) {
        next.push_back(cross(prev, cur));
      }
    }
    out = std::move(next);
  }
  return out.size() >= 3 ? out : std::vector<gp_Pnt2d>{};
}
// Lane sitefix1: across an upright cut, from the outer face of the first wall under a roof to the last one's (the walls the
// cut runs through that stand up to it); none: no wall there.
std::optional<std::pair<double, double>> spanOverWalls(const doc::Document& document, const doc::Object& roof, const gp_Pln& plane, const Projection& proj) {
  const Bnd_Box r = document.worldBounds(roof);
  if (r.IsVoid()) return std::nullopt;
  double from = 1e300, to = -1e300;
  for (const doc::Object& w : document.objects()) {
    const auto kind = w.attributes.find("kind");
    if (kind == w.attributes.end() || kind->second != "wall" || w.shape.IsNull() || !document.isVisible(w.id)) continue;
    const Bnd_Box b = document.worldBounds(w);
    if (b.IsVoid()) continue;
    const gp_Pnt lo = b.CornerMin(), hi = b.CornerMax();
    if (hi.X() < r.CornerMin().X() || lo.X() > r.CornerMax().X() || hi.Y() < r.CornerMin().Y() || lo.Y() > r.CornerMax().Y()) continue;
    if (hi.Z() < r.CornerMin().Z() - 300.0 || lo.Z() > r.CornerMax().Z()) continue;  // (a lower storey's; one on the roof's top)
    double nearest = 1e300, farthest = -1e300, u0 = 1e300, u1 = -1e300;
    for (const double x : {lo.X(), hi.X()})
      for (const double y : {lo.Y(), hi.Y()}) {
        const gp_Pnt p(x, y, lo.Z());
        const double d = gp_Vec(plane.Location(), p).Dot(gp_Vec(plane.Axis().Direction())), u = proj.uv(p).X();
        nearest = std::min(nearest, d), farthest = std::max(farthest, d), u0 = std::min(u0, u), u1 = std::max(u1, u);
      }
    if (nearest > 0 || farthest < 0) continue;
    from = std::min(from, u0), to = std::max(to, u1);
  }
  if (from >= to) return std::nullopt;
  return std::make_pair(from, to);
}
void clipToWindow(View& view, const std::array<double, 4>& w) {
  std::vector<Item> kept;
  // Lane shapes3 (E-2): on a plan with symbols (a 伏図 drawn in parts) a mark standing on the window's edge - a bolt's ○, a column's
  // □ and its × - is no member to be cut: halved, it was a shape the legend has not. Whole where its middle is inside, else left out.
  const auto smallMark = [&](const std::vector<gp_Pnt2d>& points) -> std::optional<bool> {
    if (view.symbols.empty() || points.size() < 2) return std::nullopt;
    double u0 = 1e300, v0 = 1e300, u1 = -1e300, v1 = -1e300;
    bool out = false, in = false;
    for (const auto& p : points) {
      u0 = std::min(u0, p.X()), v0 = std::min(v0, p.Y()), u1 = std::max(u1, p.X()), v1 = std::max(v1, p.Y());
      (inWindow(p, w) ? in : out) = true;
    }
    constexpr double kMark = 250.0;
    if (!in || !out || u1 - u0 > kMark || v1 - v0 > kMark) return std::nullopt;
    return inWindow(gp_Pnt2d((u0 + u1) / 2, (v0 + v1) / 2), w);
  };
  for (Item& i : view.items) {
    if (i.kind == Item::Kind::Line || i.kind == Item::Kind::Fill || (i.kind == Item::Kind::Polyline && i.closed))
      if (const auto whole = smallMark(i.points)) {
        if (*whole) kept.push_back(std::move(i));
        continue;
      }
    switch (i.kind) {
      case Item::Kind::Line:
        if (i.points.size() >= 2)
          if (const auto s = clipSegment(i.points[0], i.points[1], w)) {
            i.points = {s->first, s->second};
            kept.push_back(std::move(i));
          }
        break;
      case Item::Kind::Polyline:
        // Lane sheeteyes1: the 断熱ライン is a line, not a face: closed round the whole house, it is cut at the window's edge (the
        // edge closed it: a box of insulation round the empty room).
        if (i.closed && i.pen == Pen::Insulation && !i.points.empty()) {
          i.closed = false;
          i.points.push_back(i.points.front());
        }
        if (i.closed) {
          auto loop = clipPolygon(i.points, w);
          if (!loop.empty()) {
            i.points = std::move(loop);
            kept.push_back(std::move(i));
          }
        } else {
          for (std::size_t k = 0; k + 1 < i.points.size(); ++k)
            if (const auto s = clipSegment(i.points[k], i.points[k + 1], w)) {
              Item piece = i;
              piece.kind = Item::Kind::Line;
              piece.points = {s->first, s->second};
              kept.push_back(std::move(piece));
            }
        }
        break;
      case Item::Kind::Fill: {
        auto loop = clipPolygon(i.points, w);
        if (loop.empty()) break;
        i.points = std::move(loop);
        std::vector<std::vector<gp_Pnt2d>> holes;
        for (const auto& h : i.holes)
          if (auto c = clipPolygon(h, w); !c.empty()) holes.push_back(std::move(c));
        i.holes = std::move(holes);
        kept.push_back(std::move(i));
        break;
      }
      case Item::Kind::Arc:
        if (inWindow(i.centre, w)) kept.push_back(std::move(i));
        break;
      case Item::Kind::Text:
        if (!i.points.empty() && inWindow(i.points[0], w)) kept.push_back(std::move(i));
        break;
      case Item::Kind::Image:
        break;
    }
  }
  view.items = std::move(kept);
  view.grids.erase(std::remove_if(view.grids.begin(), view.grids.end(), [&](const GridMark& g) {
    const bool upright = std::abs(g.direction.Y()) > std::abs(g.direction.X());
    return upright ? (g.point.X() < w[0] || g.point.X() > w[2]) : (g.point.Y() < w[1] || g.point.Y() > w[3]);
  }), view.grids.end());
  // Lane drawmarks (§11): on a plan cut into parts (a framing plan's 区画), a grid line's point (where the layout starts its
  // line and puts its bubble from) brought into the window: the bubbles at the part's own edge, not at the building's.
  if (view.spec.kind == ViewKind::Plan)
    for (GridMark& g : view.grids) {
      const bool upright = std::abs(g.direction.Y()) > std::abs(g.direction.X());
      if (upright) g.point.SetY(std::clamp(g.point.Y(), w[1], w[3]));
      else g.point.SetX(std::clamp(g.point.X(), w[0], w[2]));
    }
  view.levels.erase(std::remove_if(view.levels.begin(), view.levels.end(), [&](const LevelMark& l) { return l.v < w[1] || l.v > w[3]; }), view.levels.end());
  view.dimensions.erase(std::remove_if(view.dimensions.begin(), view.dimensions.end(), [&](const DimensionMark& d) { return !inWindow(d.a, w) || !inWindow(d.b, w); }), view.dimensions.end());
  view.members.erase(std::remove_if(view.members.begin(), view.members.end(), [&](const View::MemberMark& m) { return !inWindow(m.at, w); }), view.members.end());
  view.bracingMarks.erase(std::remove_if(view.bracingMarks.begin(), view.bracingMarks.end(), [&](const View::BracingMark& m) { return !inWindow(m.at, w); }), view.bracingMarks.end());
  view.cuts.clear();
  view.roomTags.clear();
  view.roomAreas.clear();
  view.blanks.clear();
  view.minU = std::max(view.minU, w[0]);
  view.minV = std::max(view.minV, w[1]);
  view.maxU = std::min(view.maxU, w[2]);
  view.maxV = std::min(view.maxV, w[3]);
}
}  // namespace

// Lane f6 (ViewReplay): the views kept. Lane perfdrawings2: kept by all they are made of (DrawMemo.h): a view by its whole
// spec (of one model: the key the ViewReplay is given), and of a view made again its hidden lines, its cuts and the
// parts kept behind them by the bodies they are of; the papers by the views and tables laid out on them.
struct ViewCache {
  std::shared_ptr<memo::Store> store = std::make_shared<memo::Store>();
};
// `wholeCut`: with every body cut, off a detail's window too (lane drawspeed1).
static Result<View> makeViewNow(const doc::Document& document, const ViewSpec& spec, bool wholeCut = false);

// Lane perfdrawings3 (docs/lanes/perfdrawings3.md): the hidden lines of a view as a job of its own (DrawHiddenJobs.h). It
// reads nothing but its copies of the bodies (made on the thread that makes the view) and the way they are looked at: no
// document, no store, no shape of the model. So the jobs of several views can be worked out at once (prepareHiddenLines),
// each giving what it gives on the view's own thread.
using detail::HiddenJob;
namespace {
// OCCT's HLRBRep_Algo::Update (the bodies' edges and outlines read in) is not safe on two threads at once: run so, on
// copies of their own, it gave lines a last digit apart from the same job on one thread (the trial PerfDrawings3.HlrThreads:
// some jobs in each run on 16 threads; none with Update one at a time, nor with one worker thread alone). So in one
// process Update is done one at a time; the jobs worked out at once are worked out in processes of their own.
std::mutex gHlrUpdate;
}  // namespace
memo::HiddenLines detail::hiddenLinesOf(const HiddenJob& job) {
  memo::HiddenLines out;
  TopoDS_Shape seen;
  {
    std::istringstream in(job.bodies, std::ios::in | std::ios::binary);
    BinTools::Read(seen, in);
  }
  if (seen.IsNull()) throw Standard_Failure("the bodies could not be read back");
  Handle(HLRBRep_Algo) hlr = new HLRBRep_Algo();
  {
    std::lock_guard<std::mutex> oneAtATime(gHlrUpdate);
    hlr->Add(seen);
    hlr->Projector(HLRAlgo_Projector(job.axes));
    hlr->Update();
  }
  hlr->Hide();
  HLRBRep_HLRToShape lines(hlr);
  addLocalEdges(lines.VCompound(), Pen::Visible, job.deflection, out.visible);
  addLocalEdges(lines.OutLineVCompound(), Pen::Visible, job.deflection, out.visible);
  if (job.hidden) {
    addLocalEdges(lines.HCompound(), Pen::Hidden, job.deflection, out.hidden);
    addLocalEdges(lines.OutLineHCompound(), Pen::Hidden, job.deflection, out.hidden);
  }
  return out;
}
// Lane perf5: a body cut by a view's plane: the cut's lines, exactly, and the part of it behind the cut, in the view's box.
// Reads nothing but its bytes and the plane; the part is read back from its bytes here too, as when a worker gives it.
detail::BodyCut detail::cutOf(const std::string& body, const CutPlane& at) {
  BodyCut out;
  const TopoDS_Shape world = shapeOf(body);
  if (world.IsNull()) throw Standard_Failure("the body could not be read back");
  const gp_Dir n = at.frame.Direction();
  {
    BRepAlgoAPI_Section section(world, gp_Pln(at.frame.Location(), n), Standard_False);
    section.SetNonDestructive(Standard_True);
    section.Build();
    out.sectionDone = section.IsDone();
    if (out.sectionDone)
      addLocalEdges(section.Shape().Moved(TopLoc_Location(Projection(at.frame).toLocal)), Pen::Cut, at.deflection, out.lines);
  }
  BRepAlgoAPI_Common kept;
  TopTools_ListOfShape arguments, tools;
  arguments.Append(world);
  tools.Append(BRepPrimAPI_MakeBox(gp_Ax2(at.boxOrigin, n, at.frame.XDirection()), 2 * at.big, 2 * at.big, at.keepDepth).Shape());
  kept.SetArguments(arguments);
  kept.SetTools(tools);
  kept.SetNonDestructive(Standard_True);
  kept.Build();
  out.part.done = kept.IsDone() && !kept.Shape().IsNull();
  if (out.part.done) out.part.shape = shapeOf(shapeBytes(kept.Shape()));
  out.made = true;
  return out;
}
namespace {
using detail::hiddenLinesOf;

std::atomic<int> gDrawingThreads{0};  // 0: not set (the environment's SBR_DRAWING_THREADS, else the cores)
int defaultDrawingThreads() {
  if (const char* given = std::getenv("SBR_DRAWING_THREADS"))
    if (const int n = std::atoi(given); n > 0) return std::min(n, 64);
  const unsigned cores = std::thread::hardware_concurrency();
  // One core left to the window (the set is made on a thread of its own while the person works), at most 16.
  return cores <= 2 ? 1 : static_cast<int>(std::min(16u, cores - 1));
}
}  // namespace

int drawingThreads() {
  const int n = gDrawingThreads.load();
  return n > 0 ? n : defaultDrawingThreads();
}
void setDrawingThreads(int threads) { gDrawingThreads.store(std::max(0, threads)); }

int prepareHiddenLines(const doc::Document& document, const std::vector<ViewSpec>& specs) {
  memo::Store* const store = memo::current();
  const int threads = drawingThreads();
  if (threads <= 1 || specs.empty() || !store || store->document != &document) return 0;
  // The views not kept, each once, in the order given.
  std::vector<const ViewSpec*> batch;
  std::set<keys::Key> asked;
  for (const ViewSpec& spec : specs) {
    const keys::Key key = keys::keyOf("view", store->model, spec);
    if (store->views.find(key, store->run) || !asked.insert(key).second) continue;
    batch.push_back(&spec);
  }
  if (batch.size() < 2) return 0;
  const int madeBefore = store->counts.hiddenLinesMade;
  // Kept in the store as ever (asked for again below, it is given).
  // Lane drawspeed1: in turns (DrawTogether.h), each handing its turn on at its cuts and at its hidden lines.
  std::vector<std::function<void()>> steps;
  for (const ViewSpec* spec : batch) steps.push_back([&document, spec] { (void)makeView(document, *spec); });
  if (!detail::together(steps)) return 0;
  return store->counts.hiddenLinesMade - madeBefore;
}

std::vector<Result<View>> makeViews(const std::vector<std::pair<const doc::Document*, ViewSpec>>& asked) {
  std::vector<std::optional<Result<View>>> made(asked.size());
  if (asked.size() > 1) {
    std::vector<std::function<void()>> steps;
    for (std::size_t k = 0; k < asked.size(); ++k) steps.push_back([&made, &asked, k] { made[k] = makeView(*asked[k].first, asked[k].second); });
    (void)detail::together(steps);
  }
  std::vector<Result<View>> out;
  out.reserve(asked.size());
  for (std::size_t k = 0; k < asked.size(); ++k)  // not made in the batch (none, or it failed there): made here, or fails here
    out.push_back(made[k] ? std::move(*made[k]) : makeView(*asked[k].first, asked[k].second));
  return out;
}

// Section cut marks (docs/132), plans only: the marks of spec.cutMarks on the view. Nothing else of a view is made of
// the cut marks (they are added to it, and left out again of a view cut to a window: clipToWindow).
void detail::addCutLines(const ViewSpec& spec, View& view) {
  if (spec.kind != ViewKind::Plan) return;
  const Projection proj(spec.frame);
  if (!spec.bracingFloor.empty()) return;  // lane plainframe1: no cut marks on the bearing walls' and the metals' plans
  for (const ViewSpec::CutMark& c : spec.cutMarks) {
    const gp_Dir toward(c.towardsViewer.X(), c.towardsViewer.Y(), 0);
    const gp_Dir right = gp::DZ().Crossed(toward);
    const gp_Dir a = proj.localDir(right), l = proj.localDir(toward.Reversed());
    if (std::hypot(a.X(), a.Y()) < 1e-6 || std::hypot(l.X(), l.Y()) < 1e-6) continue;
    View::CutLine cut;
    cut.point = proj.uv(c.point);
    cut.along = gp_Dir2d(a.X(), a.Y());
    cut.look = gp_Dir2d(l.X(), l.Y());
    cut.label = c.label;
    cut.sheet = c.sheet;
    cut.ends = doc::planDetail(spec) ? 1 : 0;
    view.cuts.push_back(cut);
  }
}
std::shared_ptr<ViewCache> newViewCache() { return std::make_shared<ViewCache>(); }
ViewReplay::ViewReplay(std::shared_ptr<ViewCache> cache, const std::string& key, const doc::Document* document) {
  if (cache) use_ = std::make_shared<memo::Use>(cache->store, keys::keyOf("model", key), document);
}
ViewReplay::~ViewReplay() = default;
DrawingsKept drawingsKept(const ViewCache& cache) {
  const memo::Counts& c = cache.store->counts;
  return {c.viewsMade, c.viewsKept, c.hiddenLinesMade, c.hiddenLinesKept, c.cutsMade, c.cutsKept, c.papersMade, c.papersKept};
}
Result<View> makeView(const doc::Document& document, const ViewSpec& spec) {
  memo::Store* store = memo::current();
  // Of the model the store's views are of only (a helper may draw a view of a document of its own).
  if (!store || store->document != &document) return makeViewNow(document, spec);
  const keys::Key key = keys::keyOf("view", store->model, spec);
  if (const auto* kept = store->views.find(key, store->run)) {
    ++store->counts.viewsKept;
    return **kept;
  }
  // Lane perfdrawings2: a plan with cut marks is the plan made without them (asked for before, to choose its paper)
  // with the marks put on it: the marks are only added to a view (addCutLines), nothing else of it is made of them.
  if (!spec.cutMarks.empty()) {
    ViewSpec bare = spec;
    bare.cutMarks.clear();
    Result<View> marked = makeView(document, bare);
    if (marked) {
      marked.value().spec.cutMarks = spec.cutMarks;  // the view's spec is the one asked for
      if (!spec.window) detail::addCutLines(spec, marked.value());
    }
    return *store->views.put(key, std::make_shared<const Result<View>>(std::move(marked)), store->run);
  }
  const detail::Making making(key);  // lane drawspeed1: another step of the set may be at it
  if (const auto* kept = detail::inTogether() ? store->views.find(key, store->run) : nullptr) {
    ++store->counts.viewsKept;
    return **kept;
  }
  auto made = std::make_shared<const Result<View>>(makeViewNow(document, spec));
  ++store->counts.viewsMade;
  return *store->views.put(key, std::move(made), store->run);
}

Result<View> detail::viewWithAllCut(const doc::Document& document, const ViewSpec& spec) { return makeViewNow(document, spec, true); }
static Result<View> makeViewNow(const doc::Document& document, const ViewSpec& spec, bool wholeCut) {
  using R = Result<View>;
  const probe::Scope timed(spec.title.empty() ? "a view" : spec.title.c_str());  // lane perf5 (SBR_PROBE)
  if (!spec.within.empty() && (!document.find(spec.within) || !document.find(spec.within)->isContainer()))
    return R::failure("within must name a group");
  View view;
  // Lane light1: the storey's lights, switches, outlets and air conditioners, on its 電灯・コンセント図 only.
  std::optional<doc::ElectricalPlan> electrical;
  if (spec.electrical && spec.kind == ViewKind::Plan) electrical = doc::electricalPlan(document, spec);
  view.spec = spec;
  // Lane hdraw: the words' heights the project chose (DrawingStyle.h).
  const doc::TextHeights heights = doc::textHeights(document);
  view.levelTextHeight = heights.level;
  view.levelValueHeight = heights.levelValue;
  view.dimensionTextHeight = heights.dimension;
  view.noteTextHeight = heights.note;
  view.markTextHeight = heights.mark;  // lane draftfix2 (A-7)
  view.leaderAngle = doc::leaderAngle(document);
  const bool sitePlan = spec.kind == ViewKind::SitePlan;
  const bool exterior = sitePlan && doc::exteriorPlan(spec);  // lane exterior1: without the application's lines
  std::vector<std::pair<Item, std::vector<gp_Pnt2d>>> zoneLabels;  // docs/lanes/height2.md: placed at the end, where clear
  if ((spec.kind == ViewKind::Plan || sitePlan) && document.settings().siteNorth) {
    const double angle = std::remainder(document.settings().siteNorth->angle, 360.0) * std::acos(-1.0) / 180.0;
    const gp_Vec worldNorth(std::sin(angle), std::cos(angle), 0);
    const double u = worldNorth.Dot(gp_Vec(spec.frame.XDirection()));
    const double v = worldNorth.Dot(gp_Vec(spec.frame.YDirection()));
    if (std::hypot(u, v) > 1e-9) view.trueNorth = gp_Dir2d(u, v);
  }
  if (spec.framingPreset == doc::kRoofPlanPreset) return doc::roofPlanView(document, std::move(view));  // docs/lanes/roofspec.md
  const Projection proj(spec.frame);
  const gp_Dir n = spec.frame.Direction();
  const gp_Pln plane(spec.frame.Location(), n);
  const bool cutting = spec.kind == ViewKind::Plan || spec.kind == ViewKind::Section;
  // The whole model's size: the clipping box and the curve deflection.
  Bnd_Box all;
  std::optional<std::array<gp_Pnt2d, 2>> roadEdge;
  std::optional<DimensionMark> clearance;
  // Lane siteplan1: the 配置図 itself, not the 地盤面算出表's drawing nor the 外構図 (made from the same view).
  const bool plainSite = sitePlan && !exterior && spec.title != "地盤面算出表";
  if (sitePlan) {
    const auto& source = document.settings().siteBoundary;
    if (!source) return R::failure("敷地境界が未入力です。閉じた輪郭を選び、ファイルメニューから指定します");
    const auto boundary = document.siteBoundaryGeometry(source->outline);
    if (!boundary) return R::failure(boundary.error());
    Item outline;
    outline.kind = Item::Kind::Polyline;
    outline.pen = Pen::Boundary;  // docs/297
    outline.width = 0.5;  // lane siteplan1: the heaviest line of a site plan with the building's outline
    outline.closed = true;
    for (const gp_Pnt& vertex : boundary->vertices) {
      all.Add(vertex);
      outline.points.push_back(proj.uv(vertex));
    }
    view.items.push_back(std::move(outline));
    char area[64];
    std::snprintf(area, sizeof area, "%.3f", boundary->areaMm2 / 1e6);
    if (boundary->setbackMm2 > 0) {  // lane draw5 (令第2条第1項第1号 ただし書)
      char outlineArea[64], setback[64];
      std::snprintf(outlineArea, sizeof outlineArea, "%.3f", boundary->outlineAreaMm2 / 1e6);
      std::snprintf(setback, sizeof setback, "%.3f", boundary->setbackMm2 / 1e6);
      view.calculationNotes.push_back(std::string("敷地面積 ") + area + " m²（敷地境界 " + outlineArea + " m² − 法42条2項道路の後退部分 " + setback +
                                      " m²、令第2条第1項第1号ただし書）");
    } else {
      view.calculationNotes.push_back(std::string("敷地面積（敷地境界） ") + area + " m²");
    }
    if (!plainSite) view.calculationNotes.push_back("敷地境界：凡例の線　太線：建物の外形（壁芯）　細線：屋根");
    // docs/369: every road of the site (a corner site has more than one); the first one is the one the clearance is
    // measured to.
    const auto roads = document.siteRoadEdges(*boundary);
    for (const auto& roadOnEdge : roads) {
      const auto* edge = &roadOnEdge.edge;
      const auto edge2d = std::array<gp_Pnt2d, 2>{proj.uv((*edge)[0]), proj.uv((*edge)[1])};
      if (roadOnEdge.first) roadEdge = edge2d;
      const auto& road = *roadOnEdge.road;
      const auto entered = [](double mm) { return mm > 0 ? metres(mm) : std::string("未入力"); };
      const std::string which = roads.size() > 1 ? "道路 " + std::to_string(&roadOnEdge - roads.data() + 1) + "　" : "";
      // Lane auditfix1 (審査 A-3; 規則1条の3 表一(い) 配置図 「敷地と敷地の接する道の境界部分との高低差」): the road's surface against
      // the site's ground, in the road's own note and marked on the road.
      std::string surfaceWords, stepWords;
      if (spec.title != "地盤面算出表") {
        const double glZ = designGroundZ(document).value_or(siteDatumZ(document));
        const doc::RoadSurface surface = doc::roadSurfaceOf(document, road);
        stepWords = "　敷地と道路の高低差 未入力";
        if (surface.zMm) {
          const double step = *surface.zMm - glZ;
          surfaceWords = "路面の中心 " + fromGlWords(document, *surface.zMm, glZ);
          stepWords = "　敷地と道路の高低差 " + groupedMm(std::abs(step)) + " mm" +
                      (std::abs(step) < 0.5 ? "" : step < 0 ? "（道路が低い）" : "（道路が高い）");
        }
      }
      view.calculationNotes.push_back((which.empty() ? std::string("道路　") : which) + (road.kind.empty() ? std::string("種別 未入力") : road.kind) + "　幅員 " + entered(road.widthMm) +
          (plainSite && std::abs(road.frontageMm - (*edge)[0].Distance((*edge)[1])) < 1.0 ? std::string() : "　接道長 " + entered(road.frontageMm)) + stepWords);  // (the side's own dimension says it)
      if (!plainSite) view.calculationNotes.push_back("道路情報の根拠：" + road.source);
      // docs/302: the road itself when its width is given: its far side (thin), its centre line (dash-dot,
      // the line road setbacks and slant planes are measured from) and its width, as site plans show
      // the road in front; the lines run on past the site a little (the road goes on).
      if (road.widthMm > 0) {
        const gp_Pnt a = (*edge)[0], b = (*edge)[1];
        gp_Vec along(a, b);
        along.SetZ(0);
        if (along.Magnitude() > 1.0) {
          along.Normalize();
          const gp_Vec out = doc::detail::siteOutward(boundary->vertices, a, b);  // lane houses3
          const gp_Pnt mid((a.XYZ() + b.XYZ()) / 2);
          const double run = 1500.0;
          const auto at = [&](const gp_Pnt& p, double across, double past) {
            return gp_Pnt(p.X() + out.X() * across + along.X() * past, p.Y() + out.Y() * across + along.Y() * past, p.Z());
          };
          // docs/369: at a corner shared with another road (角地) the lines run on across that road (its width), and
          // the site's other side is that road, not a boundary going on.
          const auto cornerRoad = [&](const gp_Pnt& p) -> const doc::SiteRoad* {
            for (const auto& other : roads)
              if (&other != &roadOnEdge && (other.edge[0].Distance(p) < 1.0 || other.edge[1].Distance(p) < 1.0))
                return other.road;
            return nullptr;
          };
          const auto* cornerA = cornerRoad(a);
          const auto* cornerB = cornerRoad(b);
          const double runA = cornerA ? std::max(cornerA->widthMm, 0.0) : run;
          const double runB = cornerB ? std::max(cornerB->widthMm, 0.0) : run;
          const gp_Pnt farA = at(a, road.widthMm, -runA), farB = at(b, road.widthMm, runB);
          const gp_Pnt midA = at(a, road.widthMm / 2, -runA), midB = at(b, road.widthMm / 2, runB);
          for (const gp_Pnt& p : {farA, farB}) all.Add(p);
          view.items.push_back(line(Pen::Visible, proj.uv(farA), proj.uv(farB)));
          if (!cornerA) view.items.push_back(line(Pen::Visible, proj.uv(at(a, 0, -run)), proj.uv(a)));
          if (!cornerB) view.items.push_back(line(Pen::Visible, proj.uv(b), proj.uv(at(b, 0, run))));
          view.items.push_back(line(Pen::Grid, proj.uv(midA), proj.uv(midB)));
          // docs/378: the width near one end and the name in the rest of the run, so a long name ("前面道路（法42条1項1号
          // 道路）") at a smaller scale (A3: 1:150) does not run through the width's dimension.
          const double length = b.Distance(a);
          const double sp = spec.paperScale > 0 ? spec.paperScale : 100.0;
          double dimAlong = -length / 2 + std::clamp(length * 0.1, 300.0, 1500.0);
          // Lane sheets3 (製図レビュー3 B-1): at the end with more room from the drainage's marks and lines (the 公共ます,
          // the 最終汚水ます and its pipe to the road: 例題H's 「4,000」 sat on the 最終汚水ます's leader at the east end).
          {
            const doc::SiteDrainage drainage = doc::siteDrainageOf(document);
            std::vector<gp_Pnt> marks;
            for (const auto& p : drainage.points) marks.emplace_back(p.at[0], p.at[1], mid.Z());
            for (const auto& r : drainage.routes)
              for (const auto& p : r.points) marks.emplace_back(p[0], p[1], mid.Z());
            for (const auto& s : drainage.sewers)
              for (const auto& p : s.points) marks.emplace_back(p[0], p[1], mid.Z());
            const auto clearance = [&](double along) {
              const gp_Pnt p0 = at(mid, 0, along), p1 = at(mid, road.widthMm, along);
              const gp_Vec d(p0, p1);
              double best = 1e300;
              for (const gp_Pnt& m : marks) {
                const double t = d.SquareMagnitude() > 0 ? std::clamp(gp_Vec(p0, m).Dot(d) / d.SquareMagnitude(), 0.0, 1.0) : 0.0;
                best = std::min(best, m.Distance(p0.Translated(d * t)));
              }
              return best;
            };
            const double other = -dimAlong;
            if (!marks.empty() && clearance(other) > clearance(dimAlong) + 1.0) dimAlong = other;
          }
          DimensionMark width;
          width.a = proj.uv(at(mid, 0, dimAlong));
          width.b = proj.uv(at(mid, road.widthMm, dimAlong));
          char text[32];
          std::snprintf(text, sizeof text, "%.0f", road.widthMm);
          std::string grouped = text;
          for (int i = static_cast<int>(grouped.size()) - 3; i > 0; i -= 3) grouped.insert(static_cast<std::size_t>(i), ",");
          width.text = grouped;
          view.dimensions.push_back(width);
          Item name;
          name.kind = Item::Kind::Text;
          name.pen = Pen::Text;
          name.text = roadName(road.kind);
          name.height = 3.0;
          name.hAlign = 1;
          name.vAlign = 1;
          {
            double paperW = 0.0;  // the name's length on paper (mm): full-width characters as high as wide
            for (std::size_t i = 0; i < name.text.size();) {
              const unsigned char c = static_cast<unsigned char>(name.text[i]);
              const std::size_t n = c >= 0xF0 ? 4 : c >= 0xE0 ? 3 : c >= 0xC0 ? 2 : 1;
              paperW += (n == 1 ? 0.6 : 1.0) * name.height;
              i += n;
            }
            const double half = paperW * sp / 2, gap = 3.0 * sp;
            // The name in the rest of the run, on the other side of the width's dimension (lane sheets3: it may be at either end).
            const double toward = dimAlong < 0 ? 1.0 : -1.0;
            double centre = (dimAlong + toward * length / 2) / 2;
            if (toward > 0 && centre - half < dimAlong + gap) centre = dimAlong + gap + half;
            if (toward < 0 && centre + half > dimAlong - gap) centre = dimAlong - gap - half;
            name.points = {proj.uv(at(mid, road.widthMm * 0.75, centre))};
          }
          // docs/369: along the road (kept upright): a road running up the sheet (a corner site's other road) had its
          // name written across it, through its boundaries.
          {
            const gp_Vec2d run(proj.uv(a), proj.uv(b));
            double angle = std::atan2(run.Y(), run.X());
            if (angle > M_PI / 2 + 1e-9) angle -= M_PI;
            if (angle < -M_PI / 2 + 1e-9) angle += M_PI;
            name.angle = angle;
          }
          if (!surfaceWords.empty()) view.bracingMarks.push_back({proj.uv(at(mid, road.widthMm / 2, 0)), surfaceWords, 2.5});
          view.items.push_back(std::move(name));
          // docs/304: a road under 4 m entered as a 法42条2項 road: the setback line (道路後退線), 2 m from
          // the centre line on the site's side, in the boundary's pen (it becomes the road's boundary), with
          // the 2,000 from the centre line. The one-sided case (a cliff or river opposite: 4 m from the far
          // side) is not known from the input and is not drawn.
          if (road.widthMm < 4000.0 && doc::secondParagraphRoad(road.kind)) {
            const double across = road.widthMm / 2 - 2000.0;  // negative: inside the site
            view.items.push_back(line(Pen::Boundary, proj.uv(at(a, across, 0)), proj.uv(at(b, across, 0))));
            DimensionMark fromCentre;
            fromCentre.a = proj.uv(at(mid, road.widthMm / 2, b.Distance(a) / 8));
            fromCentre.b = proj.uv(at(mid, across, b.Distance(a) / 8));
            fromCentre.text = "2,000";
            view.dimensions.push_back(fromCentre);
            Item setback;
            setback.kind = Item::Kind::Text;
            setback.pen = Pen::Text;
            setback.text = "道路後退線";
            setback.height = 2.5;
            setback.hAlign = 1;
            setback.vAlign = 0;
            setback.points = {proj.uv(at(mid, across, -b.Distance(a) / 4))};
            view.items.push_back(std::move(setback));
          }
        }
      }
    }
    if (!document.siteRoadsOnOutline(*boundary)) {
      view.calculationNotes.push_back("道路側境界を再指定します（境界の辺が変わりました）");
    } else if (roads.empty()) {
      view.calculationNotes.push_back("道路側境界・道路情報は未入力");
    }
    // docs/lanes/height2.md: the zones of 令132条 on a site with two or more roads (the stored height study's): the
    // lines they are cut by and each zone's name; its roads and widths in the notes. Not on the 地盤面算出表 (the same
    // view under its own title, its own lines added after).
    if (const auto zoning = spec.title != "地盤面算出表" && !exterior ? doc::savedRoadZoning(document) : std::nullopt) {
      for (const auto& l : zoning->lines) view.items.push_back(line(Pen::HeightLimit, proj.uv(l[0]), proj.uv(l[1])));
      for (const auto& a : zoning->areas) {
        Item t;
        t.kind = Item::Kind::Text;
        t.pen = Pen::Text;
        t.text = a.name;
        t.height = 2.5;
        t.hAlign = 1;
        t.vAlign = 1;
        // Where to try it: the zone's middle, then spots inside its pieces (clear of the building, at the end).
        std::vector<gp_Pnt2d> spots{proj.uv(a.label)};
        // Lane sitedims (例題F「区域B（令132条3項）」): then a finer grid (the zone a strip beside the building, crossed by the
        // distances' and the checked points' lines: none of the first 25 was clear).
        const std::vector<double> coarse{0.5, 0.3, 0.7, 0.15, 0.85}, fine{0.1, 0.2, 0.4, 0.6, 0.8, 0.9};
        for (const auto& grid : {std::pair{&coarse, &coarse}, std::pair{&fine, &coarse}, std::pair{&coarse, &fine}, std::pair{&fine, &fine}})
        for (const auto& plan : a.plans) {
          double x0 = 1e300, y0 = 1e300, x1 = -1e300, y1 = -1e300;
          for (const auto& p : plan) x0 = std::min(x0, p.X()), y0 = std::min(y0, p.Y()), x1 = std::max(x1, p.X()), y1 = std::max(y1, p.Y());
          for (const double fv : *grid.first)
            for (const double fu : *grid.second) {
              const double x = x0 + fu * (x1 - x0), y = y0 + fv * (y1 - y0);
              bool in = false;
              for (std::size_t i = 0, j = plan.size() - 1; i < plan.size(); j = i++)
                if ((plan[i].Y() > y) != (plan[j].Y() > y) &&
                    x < (plan[j].X() - plan[i].X()) * (y - plan[i].Y()) / (plan[j].Y() - plan[i].Y()) + plan[i].X())
                  in = !in;
              if (in) spots.push_back(proj.uv(gp_Pnt(x, y, plan.front().Z())));
            }
        }
        zoneLabels.push_back({std::move(t), std::move(spots)});
        view.calculationNotes.push_back("道路斜線の" + a.name + "：" + a.uses);
      }
    } else if (spec.title != "地盤面算出表" && !exterior) {
      // docs/lanes/heightstale.md: a study kept for other roads (or another site) is not drawn with its old figures.
      const auto status = doc::heightStudyStatus(document);
      if (status.state == doc::HeightStudyState::RoadChanged)
        view.calculationNotes.push_back("道路の条件が変わりました：保存した高さの検討（道路斜線）は前の道路の物なので描いていません。高さの検討を開き直します");
      else if (status.state == doc::HeightStudyState::SiteChanged)
        view.calculationNotes.push_back("敷地の条件が変わりました：保存した高さの検討は前の敷地の物なので描いていません。高さの検討を開き直します");
    }
    // docs/369 (A8-4): the drainage (basins, pipes and the way the water goes, the public sewer) and the retaining walls,
    // as given (set_site_drainage): 規則第1条の3 表一 配置図 and 表五（三）.
    if (const auto drainage = doc::siteDrainageOf(document); !drainage.empty()) {
      const double sp = spec.paperScale > 0 ? spec.paperScale : 100.0;
      const double z = boundary->vertices.front().Z();
      const auto uv = [&](const std::array<double, 2>& p) {
        all.Add(gp_Pnt(p[0], p[1], z));
        return proj.uv(gp_Pnt(p[0], p[1], z));
      };
      const auto words = [&](const gp_Pnt2d& at, const std::string& text, double height, int hAlign, int vAlign,
                             double angle) {
        Item t;
        t.kind = Item::Kind::Text;
        t.pen = Pen::Text;
        t.text = text;
        t.height = height;
        t.hAlign = hAlign;
        t.vAlign = vAlign;
        t.angle = angle;
        t.points = {at};
        view.items.push_back(std::move(t));
      };
      const auto polyline = [&](const std::vector<std::array<double, 2>>& points, Pen pen) {
        Item l;
        l.kind = Item::Kind::Polyline;
        l.pen = pen;
        for (const auto& p : points) l.points.push_back(uv(p));
        view.items.push_back(l);
        return l.points;
      };
      // The longest piece of a line: its middle, the way along it (an angle kept upright) and the left normal.
      const auto middle = [](const std::vector<gp_Pnt2d>& pts) {
        std::size_t best = 0;
        for (std::size_t i = 1; i + 1 < pts.size(); ++i)
          if (pts[i].Distance(pts[i + 1]) > pts[best].Distance(pts[best + 1])) best = i;
        const gp_Pnt2d a = pts[best], b = pts[best + 1];
        gp_Vec2d along(a, b);
        if (along.Magnitude() > 1e-9) along.Normalize();
        else along = gp_Vec2d(1, 0);
        double angle = std::atan2(along.Y(), along.X());
        if (angle > M_PI / 2 + 1e-9) angle -= M_PI;
        if (angle < -M_PI / 2 - 1e-9) angle += M_PI;
        const gp_Vec2d left(-std::sin(angle), std::cos(angle));
        return std::tuple<gp_Pnt2d, double, gp_Vec2d>{gp_Pnt2d((a.XY() + b.XY()) / 2), angle, left};
      };
      const auto grouped = [](double v) {
        char buf[32];
        std::snprintf(buf, sizeof buf, "%.0f", v);
        std::string d = buf;
        for (int i = static_cast<int>(d.size()) - 3; i > 0; i -= 3) d.insert(static_cast<std::size_t>(i), ",");
        return d;
      };
      for (const auto& wall : drainage.walls) {
        const auto pts = polyline(wall.points, Pen::Cut);
        view.items.back().legend = detail::kRetainingWallLegend;  // lane marks1
        // ticks on the left of the line (the side it holds up), as retaining walls are drawn
        for (std::size_t i = 0; i + 1 < pts.size(); ++i) {
          gp_Vec2d along(pts[i], pts[i + 1]);
          const double length = along.Magnitude();
          if (length < 1e-6) continue;
          along /= length;
          const gp_Vec2d left(-along.Y(), along.X());
          for (double d = 1.0 * sp; d < length; d += 2.0 * sp) {
            const gp_Pnt2d p = pts[i].Translated(along * d);
            view.items.push_back(line(Pen::Visible, p, p.Translated(left * (1.2 * sp) - along * (0.6 * sp))));
          }
        }
        const auto [at, angle, left] = middle(pts);
        std::string text = std::string("擁壁（") + (wall.existing ? "既存" : "新設") +
                           (wall.structure.empty() ? std::string() : "・" + wall.structure) +
                           (wall.heightMm > 0 ? "・H=" + grouped(wall.heightMm) : std::string()) + "）";
        if (!wall.note.empty()) text += wall.note;
        (void)angle;
        // where it is clear (a leader back to the wall when moved), as the other words of a drawing
        view.bracingMarks.push_back(View::BracingMark::led(at.Translated(-left * (2.0 * sp)), at, text, 2.5));
      }
      for (const auto& sewer : drainage.sewers) {
        const auto pts = polyline(sewer.points, Pen::Visible);
        view.items.back().dash = 4;  // lane marks1: a thick chain line (the grids' and the centre lines' are thin)
        view.items.back().width = plainSite ? 0.25 : 0.5;  // lane siteplan1: the site plan's heavy chain line is the boundary's
        view.items.back().legend = detail::kSewerLegend;
        const auto [at, angle, left] = middle(pts);
        (void)angle;
        view.bracingMarks.push_back(View::BracingMark::led(at.Translated(left * (2.0 * sp)), at,
                                                               sewer.label.empty() ? std::string("公共下水道") : sewer.label, 2.5));
      }
      for (const auto& route : drainage.routes) {
        auto pts = polyline(route.points, Pen::Visible);
        // Lane marks1: from the edge of the one sign to the edge of the other (a line through 「公」 or a ×, else).
        for (const bool end : {false, true}) {
          gp_Pnt2d& tip = end ? pts.back() : pts.front();
          const gp_Vec2d d(tip, end ? pts[pts.size() - 2] : pts[1]);
          for (const auto& point : drainage.points) {
            if (uv(point.at).Distance(tip) > 1.0 || d.Magnitude() < 1e-6) continue;
            const double m = d.Magnitude(), edge = point.kind == "downspout" ? 0.8 * sp
                                                 : point.kind == "manhole" ? 1.6 * sp
                                                                           : 1.6 * sp * m / std::max(std::abs(d.X()), std::abs(d.Y()));
            if (m > edge + 2.0 * sp) tip.Translate(d * (edge / m));
            break;
          }
        }
        view.items.back().points = pts;
        view.items.back().legend = detail::kDrainRouteLegend;
        // the way the water goes: an arrowhead at the downstream end
        const gp_Pnt2d tip = pts.back(), from = pts[pts.size() - 2];
        gp_Vec2d back(tip, from);
        if (back.Magnitude() > 1e-6) {
          back.Normalize();
          const gp_Vec2d side(-back.Y(), back.X());
          for (double s : {1.0, -1.0})
            view.items.push_back(line(Pen::Visible, tip, tip.Translated(back * (2.0 * sp) + side * (s * 0.7 * sp))));
        }
        const auto [at, angle, left] = middle(pts);
        (void)angle;
        std::string text = doc::drainageRouteName(route.kind);
        if (!route.pipe.empty()) text += " " + route.pipe;
        if (!route.slope.empty()) text += " i=" + route.slope;
        if (exterior)  // lane refcompare5: for the work, what the two basins' 管底 give
          for (const doc::DrainageFall& f : doc::drainageFalls(drainage))
            if (&drainage.routes[f.route] == &route && !f.calculated)  // lane exterior3: not back from the slope itself
              text += "（管底から " + f.slope() + (f.uphill() || f.differs() ? "・要確認" : "") + "）";
        view.bracingMarks.push_back(View::BracingMark::led(at.Translated(left * (2.0 * sp)), at, text, view.markTextHeight));  // lane draftfix2 (A-7)
        // Lane drawpolish3 (例題E・F・N 配置図「雨水管 VUφ100」, its leader under 「汚 No.1」): the other places along the pipe.
        if (spec.workInFull)
          for (std::size_t i = 0; i + 1 < pts.size(); ++i)
            for (const double t : {0.35, 0.65, 0.2, 0.8})
              if (pts[i].Distance(pts[i + 1]) > 6.0 * sp) view.bracingMarks.back().seenAt.push_back(pts[i].Translated(gp_Vec2d(pts[i], pts[i + 1]) * t));
      }
      std::vector<gp_Pnt2d> siteOutline;  // lane drawsmall4
      for (const gp_Pnt& v : boundary->vertices) siteOutline.push_back(proj.uv(v));
      std::vector<std::vector<gp_Pnt2d>> roadBands;  // each road over its width, a little past the site
      for (const auto& r : document.siteRoadEdges(*boundary)) {
        gp_Vec along(r.edge[0], r.edge[1]);
        along.SetZ(0);
        if (r.road->widthMm <= 0 || along.Magnitude() < 1.0) continue;
        along.Normalize();
        const gp_Vec out = doc::detail::siteOutward(boundary->vertices, r.edge[0], r.edge[1]) * r.road->widthMm;
        const gp_Pnt a = r.edge[0].Translated(along * -3000.0), b = r.edge[1].Translated(along * 3000.0);
        roadBands.push_back({proj.uv(a), proj.uv(b), proj.uv(b.Translated(out)), proj.uv(a.Translated(out))});
      }
      for (const auto& point : drainage.points) {
        const gp_Pnt2d c = uv(point.at);
        const double r = 1.6 * sp;
        // Lane marks1: each kind's own sign, the same on every sheet and in the legend (mepSymbol).
        const std::string sign = "mep_mark:" + point.kind;
        for (Item& i : mepSymbol(sign, c, sp)) view.items.push_back(std::move(i));
        view.symbols.insert(sign);
        if (point.kind == "public_basin")  // the lines stop at its 「公」 (a dimension's, the 道路境界線's)
          view.blanks.push_back({c.Translated(gp_Vec2d(-1.4, -1.4) * sp), c.Translated(gp_Vec2d(1.4, 1.4) * sp)});
        // Lane rule13b: a 竪樋 at the wall (the rain's way starts there), 「竪」 and its name beside it.
        if (point.kind == "downspout") {
          const double h = 0.8 * sp;
          std::string text = "竪" + (point.name.empty() ? std::string() : " " + point.name);
          if (!point.note.empty()) text += " " + point.note;
          view.bracingMarks.push_back(View::BracingMark::led(c.Translated(gp_Vec2d(h * 3.0, h * 2.0)), c, text, view.markTextHeight));
          continue;
        }
        // its kind and name beside it, where clear (the pipes run through the basins' centres)
        const std::string mark = point.kind == "sewage_basin" ? "汚" : point.kind == "rain_basin" ? "雨" :
                                 point.kind == "public_basin" ? "公" : "M";
        std::string text = mark + (point.name.empty() ? std::string() : " " + point.name);
        // Lane siteplan1: the sign says the kind (the legend names it): its name alone, never 「雨 雨水浸透桝1」.
        const bool nameAlone = plainSite && !point.name.empty();
        if (nameAlone) text = point.name;
        if ((point.kind == "public_basin" || point.kind == "manhole") &&
            !(nameAlone && (point.name.find("公共") != std::string::npos || point.name.find("マンホール") != std::string::npos || point.name.find("人孔") != std::string::npos)))
          text = doc::drainagePointName(point.kind) + (point.name.empty() ? std::string() : " " + point.name);
        if (exterior)  // lane refcompare5: its number in the table of the ます, how deep, the 管底's height (m)
          text = doc::drainagePointCode(drainage, static_cast<std::size_t>(&point - drainage.points.data()));
        if (!point.note.empty()) text += " " + point.note;
        if (exterior && point.depthMm) text += " 深さ " + grouped(*point.depthMm);
        if (exterior && point.invertMm) {
          char level[32];
          const long long h = std::llround(*point.invertMm);
          std::snprintf(level, sizeof level, "%s%.3f", h > 0 ? "+" : h < 0 ? "-" : "±", std::llabs(h) / 1000.0);
          text += std::string(" 管底 ") + level;
        }
        view.bracingMarks.push_back(View::BracingMark::led(c.Translated(gp_Vec2d(r * 2.5, r * 1.5)), c, text, view.markTextHeight));  // lane draftfix2 (A-7)
        // Lane drawsmall4: one of the site's own (the public one is at the road anyhow): its words in the road say so.
        bool inSite = false;
        for (std::size_t i = 0, j = siteOutline.size() - 1; i < siteOutline.size(); j = i++)
          if ((siteOutline[i].Y() > c.Y()) != (siteOutline[j].Y() > c.Y()) &&
              c.X() < (siteOutline[j].X() - siteOutline[i].X()) * (c.Y() - siteOutline[i].Y()) / (siteOutline[j].Y() - siteOutline[i].Y()) + siteOutline[i].X())
            inSite = !inSite;
        if (inSite && (point.kind == "sewage_basin" || point.kind == "rain_basin") && !roadBands.empty()) {
          view.bracingMarks.back().notIn = roadBands;
          view.bracingMarks.back().longer = text + "（敷地内）";
        }
      }
      // Lane septic (docs/lanes/septic.md): the septic tank where it is (its size when given, else a mark), with
      // its name, people and where its water goes (表一（四） 配置図「浄化槽の位置及び…放流水の放流先又は放流方法」).
      const int tanks = static_cast<int>(drainage.septicTanks.size());
      for (int k = 0; k < tanks; ++k) {
        const doc::SepticTank& t = drainage.septicTanks[static_cast<std::size_t>(k)];
        const double hw = t.widthMm > 0 ? t.widthMm / 2 : 4.4 * sp, hl = t.lengthMm > 0 ? t.lengthMm / 2 : 1.7 * sp;
        Item box;
        box.kind = Item::Kind::Polyline;
        box.pen = Pen::Visible;
        box.closed = true;
        box.points = {uv({t.at[0] - hw, t.at[1] - hl}), uv({t.at[0] + hw, t.at[1] - hl}), uv({t.at[0] + hw, t.at[1] + hl}),
                      uv({t.at[0] - hw, t.at[1] + hl})};
        view.items.push_back(box);
        // Lane marks1: its name in it, not a cross (the crossed box is the 雨水ます).
        if (hw >= 4.2 * sp && hl >= 1.6 * sp)
          for (Item& i : mepSymbol("mep_mark:septic_tank", uv(t.at), sp))
            if (i.kind == Item::Kind::Text) view.items.push_back(std::move(i));
        view.symbols.insert("mep_mark:septic_tank");
        std::string text = doc::septicTankLabel(t, k, tanks);
        if (t.people) {
          char buf[32];
          std::snprintf(buf, sizeof buf, "%g", std::round(*t.people * 10) / 10);
          text += std::string("（処理対象人員 ") + buf + " 人）";
        }
        text += "→放流先：" + (t.discharge.empty() ? std::string("未入力") : t.discharge);
        view.bracingMarks.push_back(View::BracingMark::led(uv({t.at[0], t.at[1] + hl}).Translated(gp_Vec2d(0, 2.5 * sp)), uv({t.at[0], t.at[1] + hl}), text,
                                                               view.markTextHeight));
      }
      if (drainage.disposal == "septic") {
        std::string words = "汚水の処理：浄化槽";
        for (int k = 0; k < tanks; ++k) {
          const doc::SepticTank& t = drainage.septicTanks[static_cast<std::size_t>(k)];
          words += (k ? "／" : "　") + doc::septicTankLabel(t, k, tanks) + "の放流先又は放流方法：" +
                   (t.discharge.empty() ? std::string("未入力") : t.discharge);
        }
        if (tanks == 0) words += "（位置が未入力）";
        view.calculationNotes.push_back(words);
      } else if (drainage.disposal == "public_sewer") {
        view.calculationNotes.push_back("汚水の処理：公共下水道");
      }
      (void)words;
      if (drainage.walls.empty() && drainage.noRetainingWall) view.calculationNotes.push_back("擁壁：なし");
      if (!plainSite) view.calculationNotes.push_back("排水・擁壁の根拠：" + drainage.source);
    }
    // Lane rule13b (規則第1条の3 表一（い）配置図「…ためますその他これらに類する施設の位置及び排出経路」): the rain's way from
    // the roofs in one line, what is not given named 未入力 (with no drainage given at all too: the roofs' water has a way).
    if (const doc::RainRoute rain = doc::rainRoute(document); rain.roofs) view.calculationNotes.push_back(rain.words());
    // docs/lanes/fence.md: the fences as given (set_site_fences): 規則第1条の3 表二（一） 配置図「補強コンクリートブロック造の
    // 塀の位置」. The block (masonry) part as a double line its thickness apart (thick new, thin existing, dashed with
    // crosses removed); the fence part as ticks across the line; its kind, heights and status in words beside it.
    if (const auto fences = doc::siteFencesOf(document); !fences.fences.empty()) {
      const double sp = spec.paperScale > 0 ? spec.paperScale : 100.0;
      const double z = boundary->vertices.front().Z();
      const auto uv = [&](const std::array<double, 2>& p) {
        all.Add(gp_Pnt(p[0], p[1], z));
        return proj.uv(gp_Pnt(p[0], p[1], z));
      };
      const auto polyline = [&](const std::vector<std::array<double, 2>>& points, Pen pen) {
        Item l;
        l.kind = Item::Kind::Polyline;
        l.pen = pen;
        for (const auto& p : points) l.points.push_back(uv(p));
        view.items.push_back(l);
        return l.points;
      };
      bool removed = false;
      for (const auto& f : fences.fences) {
        const bool gone = f.status == "remove";
        const bool wallExisting = f.status == "existing" || (f.structure == "cb_fence" && f.baseExisting);
        const Pen wallPen = gone ? Pen::Hidden : wallExisting ? Pen::Visible : Pen::Cut;
        const Pen fencePen = gone ? Pen::Hidden : f.status == "existing" ? Pen::Visible : Pen::Cut;
        std::vector<gp_Pnt2d> centre;
        for (const auto& p : f.points) centre.push_back(uv(p));
        if (f.structure != "fence") {
          // the wall's two faces (at least 1 mm apart on paper, so they read as two lines)
          const double half = std::max(f.thicknessMm > 0 ? f.thicknessMm / 2 : 75.0, 0.5 * sp);
          const auto side = doc::offsetFenceLine(f.points, half), other = doc::offsetFenceLine(f.points, -half);
          polyline(side, wallPen);
          view.items.back().legend = detail::kBlockWallLegend;  // lane marks1
          polyline(other, wallPen);
          view.items.back().legend = detail::kBlockWallLegend;
          // the ends closed
          view.items.push_back(line(wallPen, uv(side.front()), uv(other.front())));
          view.items.push_back(line(wallPen, uv(side.back()), uv(other.back())));
        }
        if (f.structure == "fence" || f.structure == "cb_fence") {
          if (f.structure == "fence") polyline(f.points, fencePen), view.items.back().legend = detail::kFenceLegend;
          // ticks across the line, about every 1.5 mm on paper
          for (std::size_t i = 0; i + 1 < centre.size(); ++i) {
            gp_Vec2d along(centre[i], centre[i + 1]);
            const double length = along.Magnitude();
            if (length < 1e-6) continue;
            along /= length;
            const gp_Vec2d left(-along.Y(), along.X());
            for (double d = 0.75 * sp; d < length; d += 1.5 * sp) {
              const gp_Pnt2d p = centre[i].Translated(along * d);
              view.items.push_back(line(fencePen, p.Translated(left * (0.6 * sp)), p.Translated(-left * (0.6 * sp))));
              view.items.back().legend = detail::kFenceLegend;
            }
          }
        }
        if (gone) {  // crosses along a fence taken away
          removed = true;
          for (std::size_t i = 0; i + 1 < centre.size(); ++i) {
            gp_Vec2d along(centre[i], centre[i + 1]);
            const double length = along.Magnitude();
            if (length < 1e-6) continue;
            along /= length;
            const gp_Vec2d left(-along.Y(), along.X());
            for (double d = 1.5 * sp; d < length; d += 4.0 * sp) {
              const gp_Pnt2d p = centre[i].Translated(along * d);
              for (const double s : {1.0, -1.0})
                view.items.push_back(line(Pen::Visible, p.Translated((along * s + left) * (0.7 * sp)),
                                          p.Translated((-along * s - left) * (0.7 * sp))));
            }
          }
        }
        // the words beside the longest piece, on the right of the way it runs (retaining walls' words go on the left)
        std::size_t best = 0;
        for (std::size_t i = 1; i + 1 < centre.size(); ++i)
          if (centre[i].Distance(centre[i + 1]) > centre[best].Distance(centre[best + 1])) best = i;
        if (centre.size() >= 2) {
          gp_Vec2d along(centre[best], centre[best + 1]);
          if (along.Magnitude() > 1e-9) along.Normalize();
          else along = gp_Vec2d(1, 0);
          const gp_Vec2d right(along.Y(), -along.X());
          const gp_Pnt2d mid((centre[best].XY() + centre[best + 1].XY()) / 2);
          // Lane refcompare4: on the 外構図 by the 外構表's own mark (塀1…).
          const std::string mark = spec.framingPreset == doc::kExteriorPlanPreset ? "塀" + std::to_string(&f - fences.fences.data() + 1) + " " : std::string();
          view.bracingMarks.push_back(View::BracingMark::led(mid.Translated(right * (2.5 * sp)), mid, mark + (plainSite ? siteFenceWords(f) : doc::fenceLabel(f)), 2.5));
        }
      }
      std::string legend = "塀：太線 新設・細線 既存" + std::string(removed ? "・破線と× 撤去" : "") +
                "。高さは塀の足元の低い側の地盤（擁壁の上は天端）から";
      if (!plainSite) {  // lane siteplan1: each fence's words say new, existing or removed
        view.calculationNotes.push_back(legend);
        if (!fences.source.empty()) view.calculationNotes.push_back("塀の根拠：" + fences.source);
      }
    }
    if (source->ground) {
      const auto& ground = *source->ground;
      const auto report = document.siteGroundReport(ground);
      const auto placement = document.checkSiteGroundPlacement(ground);
      if (plainSite && (!placement || !report)) {
        view.calculationNotes.push_back("土地の高低：要確認（接地外周と測点を確かめる）");
      } else if (!placement) {
        view.calculationNotes.push_back("接地外周の参考平均は保留。" + placement.message());
      } else if (!report) {
        view.calculationNotes.push_back("接地外周は未評価。輪郭と測点を確認します");
      } else {
        Item contact;
        contact.kind = Item::Kind::Polyline;
        contact.pen = Pen::Hidden;
        contact.closed = true;
        contact.dash = 2;  // lane hlast (例題H の 3 回目の比べ 申9): 点線, its own legend row (not read as a roof's or the setback's)
        contact.legend = "建物の接地外周（P：測点）";
        Table evidence{"接地外周の高さ（参考）", {"辺", "長さ (m)", "始点高 (m)", "終点高 (m)", "長さ×平均高 (m²)"}, {}, {}};
        const auto decimal = [](double value) {
          char buf[96];
          std::snprintf(buf, sizeof buf, "%.3f", value);
          return std::string(buf);
        };
        const auto label = [](std::size_t i) { return "P" + std::to_string(i + 1); };
        for (std::size_t i = 0; i < report->vertices.size(); ++i) {
          const std::size_t j = (i + 1) % report->vertices.size();
          const auto& vertex = report->vertices[i];
          all.Add(vertex);
          contact.points.push_back(proj.uv(vertex));
          // docs/366 (A4-2): each point's height from the datum beside its name (規則1条の3 表一: 配置図に土地の高低).
          {
            const long long h = std::llround(report->heightsMm[i]);
            char height[32];
            std::snprintf(height, sizeof height, "%s%.3f", h > 0 ? "+" : h < 0 ? "-" : "±", std::llabs(h) / 1000.0);
            if (!plainSite) view.members.push_back({contact.points.back(), label(i) + " " + height});
          }
          const double a = report->heightsMm[i] / 1000;
          const double b = report->heightsMm[j] / 1000;
          const double length = report->lengthsMm[i] / 1000;
          evidence.rows.push_back({label(i) + "–" + label(j), decimal(length), decimal(a), decimal(b),
                                   decimal(length * (a / 2 + b / 2))});
        }
        // Lane siteplan1: the measured points P1… and the outline on the ground are the 地盤面算出表's drawing; the 配置図 has the
        // ground's heights (規則1条の3 表一（い）「土地の高低」), one mark for each height round the building.
        if (plainSite) detail::addGroundHeights(contact.points, report->heightsMm, view);
        else {
        view.items.push_back(std::move(contact));
        view.calculationNotes.push_back("P番号：建物の接地外周と測点（" + ground.datum + "からの高さ m）");
        }
        // docs/366 (A4-2): the 地盤面 itself, when the 地盤面算出表 has it.
        if (const auto study = doc::groundLevelStudy(document); study.state == "算出")
          view.calculationNotes.push_back(plainSite ? "高さの基準　±0：" + ground.datum + "　地盤面：" + (std::abs(study.levelMm) < 0.5 ? "±" : study.levelMm > 0 ? "+" : "") + metres(study.levelMm)
                                                    : "地盤面 " + ground.datum + (study.levelMm >= 0 ? "+" : "") + metres(study.levelMm) +
                                                          "（地盤面算出表）");
        else if (plainSite) view.calculationNotes.push_back("高さの基準　±0：" + ground.datum);
        evidence.rows.push_back({"合計", decimal(report->lengthMm / 1000), "", "", decimal(report->weightedSumMm2 / 1e6)});
        evidence.notes = {"参考平均（辺内を線形補間、長さで重み付け） " + metres(report->averageMm()),
                          "合計・参考平均は表示丸め前の値で計算",
                          "基準点 " + ground.datum, "確認資料 " + ground.source};
        if (!ground.placement) evidence.notes.push_back("建物との関連付けは未設定");
        evidence.notes.push_back("法令上の地盤面は地盤面算出表（令2条2項）で求める");
        view.siteGroundTable = std::move(evidence);
      }
    } else {
      view.calculationNotes.push_back(plainSite ? "土地の高低：未入力" : "接地外周・高さは未入力");
    }
    if (!view.trueNorth) view.notes.push_back("真北が未入力です");
  }
  for (const doc::Object& o : document.objects()) {
    if (!o.shape.IsNull() && selected(document, o, spec)) all.Add(document.worldBounds(o));
  }
  if (all.IsVoid() && spec.kind == ViewKind::Plan && !spec.bracingFloor.empty() && document.settings().wallCalculation != "{}") {
    // docs/208: the bracing walls of the calculation alone (a model with no geometry yet).
    all.Add(gp_Pnt(0, 0, 0));
    all.Add(gp_Pnt(1000, 1000, 1000));
  }
  if (all.IsVoid()) return R::failure("Nothing to draw: the model is empty or hidden");
  const double diag = std::sqrt(all.SquareExtent());
  const double deflection = std::max(0.05, diag * 1e-5);
  const double big = diag * 4 + 10000;
  // The side kept: towards -n from the plane (plans: below the cut).
  const double keepDepth = spec.kind == ViewKind::Plan && spec.depth > 0       ? spec.depth
                         : spec.kind == ViewKind::Section && spec.sectionDepth > 0 ? spec.sectionDepth
                                                                                   : big;
  const gp_Pnt boxOrigin = spec.frame.Location().Translated(gp_Vec(spec.frame.XDirection()) * -big +
                                                           gp_Vec(spec.frame.YDirection()) * -big + gp_Vec(n) * -keepDepth);
  try {
    (void)BRepPrimAPI_MakeBox(gp_Ax2(boxOrigin, n, spec.frame.XDirection()), 2 * big, 2 * big, keepDepth).Shape();
  } catch (const Standard_Failure& e) {
    return R::failure("Could not set up the view: " + kernelMessage(e));
  }

  // Lane perfdrawings2: the bodies put before the viewer, in their order, each with the key of the shape it is (none:
  // nothing is kept here). Their hidden lines are the ones kept when the same bodies are looked at the same way
  // (DrawMemo.h); the model's own shapes are copied only when the hidden lines are made.
  memo::Store* const store = memo::current();
  struct SeenPart {
    std::optional<keys::Key> key;
    TopoDS_Shape source;  // the model's shape, copied when the hidden lines are made
    TopoDS_Shape shape;   // or the shape itself (a copy made already, the part kept behind the cut, a fitting)
  };
  std::vector<SeenPart> seenParts;
  std::vector<detail::FacingOpening> facing;  // lane plainelev1
  bool anySeen = false;
  // Lane intersect (G-C): the bodies' hidden (softened) edges, not their outline here: left out of the seen lines.
  std::vector<std::vector<gp_Pnt2d>> hiddenEdgeLines2d;
  std::vector<Item> cut, fills, loose, layerLines, hatches, compartmentLines;
  std::vector<MarkLoop> concreteCuts;  // lane marks1: the foundation's, for the ground beside them
  const bool compartmentView = (spec.kind == ViewKind::Plan || spec.kind == ViewKind::Section) &&
      spec.within.empty() && spec.framingPreset.empty() && !spec.insulation && spec.bracingFloor.empty() && !spec.memberLabels;
  const auto compartmentLabel = [&](gp_Pnt2d at, const std::string& label, bool beside = false) {
    if (!spec.annotations) return;
    const double scale = spec.paperScale > 0 ? spec.paperScale : 100;
    if (beside) at.SetX(at.X() + 2.4 * scale);
    else at.SetY(at.Y() + 1.4 * scale);
    Item text;
    text.kind = Item::Kind::Text;
    text.pen = Pen::FireCompartment;
    text.points = {at};
    text.text = label;
    text.height = 2.5;
    text.hAlign = beside ? 0 : 1;
    compartmentLines.push_back(std::move(text));
  };
  std::set<doc::ObjectId> drawn, gridIds;
  // docs/217: sections with insulation marks: what was marked, by part ("壁" / "床" / "屋根") and
  // insulation, and what has insulation given but could not be marked.
  std::map<std::string, std::map<std::string, std::set<doc::ObjectId>>> insulationMarked;
  std::set<std::string> insulationNotMarked, insulationPlaces;
  std::vector<std::pair<doc::ObjectId, std::vector<std::array<double, 3>>>> cutStems;  // lane energyfix
  std::vector<InsulationPiece> insulationPieces;  // A6-2: the marks' pieces, for the 断熱ライン
  // Lane sheeteyes1: a plan that cuts studs of the frame draws them itself (the walls' core need not stand for them).
  // Lane sheeteyes2: a section's walls keep the 木造壁 of 付表2 unless other walls show insulation, whose zigzag it is taken for.
  const bool insulatedWalls = std::any_of(document.objects().begin(), document.objects().end(), [](const doc::Object& o) {
    const auto kind = o.attributes.find("kind");
    return kind != o.attributes.end() && kind->second == "wall" && !doc::Modeler::insulationText(o).empty();
  });
  const bool framedStuds = (spec.kind == ViewKind::Plan || spec.kind == ViewKind::Section) && std::any_of(document.objects().begin(), document.objects().end(), [&](const doc::Object& o) {
    const auto kind = o.attributes.find("kind");
    if (kind == o.attributes.end() || kind->second != "stud" || o.shape.IsNull() || !selected(document, o, spec)) return false;
    if (spec.kind == ViewKind::Section) return insulatedWalls;  // lane sheeteyes2
    const Bnd_Box b = document.worldBounds(o);
    return !b.IsVoid() && b.CornerMin().Z() < spec.frame.Location().Z() && b.CornerMax().Z() > spec.frame.Location().Z();
  });
  // docs/165: in plans, the cut lines of each wall of a build-up (its layers as the key), so
  // that where two walls of one build-up touch, the line between them can be left out.
  struct WallCut {
    std::string layers;
    std::size_t from = 0, to = 0;  // its items in `cut`
  };
  std::vector<WallCut> wallCuts;
  // Lane roofdraw: the rafters lying inside the roofs this view shows (see raftersInsideRoofs()).
  std::vector<doc::ObjectId> insideRoofs;
  {
    std::vector<doc::ObjectId> roofsShown;
    for (const doc::Object& o : document.objects()) {
      const auto kind = o.attributes.find("kind");
      if (kind != o.attributes.end() && kind->second == "roof" && !o.shape.IsNull() && selected(document, o, spec)) roofsShown.push_back(o.id);
    }
    insideRoofs = construction::raftersInsideRoofs(document, roofsShown);
  }
  // Lane drawfix2 (docs/453 D-9): the drawing set's plan of a storey over another (wallsBelow its floor): what of the
  // storeys below reaches past its floor outside it (a 下屋's roof and the walls fitted up to it) is not cut on it: the
  // roof is seen from above whole (細線), those walls are under it.
  std::optional<detail::StoreyFloor> storeyFloor;
  std::vector<const doc::Object*> lowerRoofs;  // seen from above whole: their fall marked (below)
  if (spec.kind == ViewKind::Plan && std::abs(n.Z()) > 1 - 1e-9 && !std::isnan(spec.wallsBelow) && doc::storeyPlan(spec) &&
      spec.bracingFloor.empty())
    storeyFloor = detail::storeyFloorOf(document, spec.wallsBelow, spec.frame.Location().Z());
  // Lane draw3 (製図レビュー その3 N-1, 施行規則第1条の3 表一 平面図「開口部の位置」): a storey's plan shows every opening of the
  // storey as an opening, whatever its height: a 腰高窓 or 高窓 over the cut and a 地窓 under it are cut open through the
  // plan's cut as the openings the cut passes (the wall opened over the opening's width, its fitting in the plan's pen); the
  // heights are the 建具表's and the elevations'. (They were drawn in the hidden pen over a wall left whole: unread.)
  // The storey: from its FL to the next (detail::storeyOfCut), by the opening's lowest edge.
  std::map<doc::ObjectId, std::vector<doc::Modeler::OpeningInfo>> openedThrough;
  if (spec.kind == ViewKind::Plan && std::abs(n.Z()) > 1 - 1e-9 && doc::storeyPlan(spec) && spec.bracingFloor.empty()) {
    const double cutZ = spec.frame.Location().Z();
    const auto [storeyBottom, storeyTop] = detail::storeyOfCut(document, cutZ, spec.depth);
    const auto past = detail::wallsPastStorey(document, storeyBottom, storeyTop);  // lane houses6a
    for (const doc::Object& host : document.objects()) {
      if (host.shape.IsNull() || !host.attributes.count("kind") || host.attributes.at("kind") != "wall") continue;
      const auto list = doc::Modeler::openingsIn(document, host.id);
      if (!list) continue;
      for (const auto& o : *list) {
        if (std::abs(o.normal.Z()) > 1e-6 || o.depth <= 0 || o.width <= 0) continue;
        // Lane slopewin1: cut where its top edge slopes, the wall is open over a part of the width only: opened over all of it.
        const bool cut = o.bottom < cutZ && cutZ < o.bottom + std::min(o.shape().leftHeight(), o.shape().rightHeight());
        if (cut || o.storeyZ() < storeyBottom - 1.0 || (o.bottom >= storeyTop - 1.0 && !past.count(host.id))) continue;
        openedThrough[host.id].push_back(o);
      }
    }
  }
  const auto openedNow = [&](const doc::ObjectId& id, const TopoDS_Shape& shape) -> TopoDS_Shape {
    const auto it = openedThrough.find(id);
    if (it == openedThrough.end()) return shape;
    const double cutZ = spec.frame.Location().Z();
    TopTools_ListOfShape tools;
    for (const auto& o : it->second) {
      const gp_Vec nn(o.normal.X(), o.normal.Y(), 0), u = gp_Vec(0, 0, 1).Crossed(nn);
      // From under the cut to the opening (over it), or from the opening to over the cut (under it).
      const bool over = o.bottom >= cutZ;
      const double z0 = over ? cutZ - 20.0 : std::min(cutZ - 20.0, o.bottom + o.height - 1.0), z1 = over ? o.bottom + 1.0 : cutZ + 20.0;
      const gp_Pnt face(o.center.X(), o.center.Y(), z0);
      const auto at = [&](double s, double d) { return face.Translated(u * s - nn * d); };
      try {
        BRepBuilderAPI_MakePolygon outline(at(-o.width / 2, -1.0), at(o.width / 2, -1.0), at(o.width / 2, o.depth + 1.0),
                                           at(-o.width / 2, o.depth + 1.0), Standard_True);
        const TopoDS_Face base = BRepBuilderAPI_MakeFace(outline.Wire()).Face();
        tools.Append(BRepPrimAPI_MakePrism(base, gp_Vec(0, 0, z1 - z0)).Shape());
      } catch (const Standard_Failure&) {
      }
    }
    if (tools.IsEmpty()) return shape;
    try {
      TopTools_ListOfShape arguments;
      arguments.Append(shape);
      BRepAlgoAPI_Cut cut;
      cut.SetArguments(arguments);
      cut.SetTools(tools);
      cut.SetNonDestructive(Standard_True);
      cut.Build();
      if (cut.IsDone() && !cut.Shape().IsNull()) return cut.Shape();
    } catch (const Standard_Failure&) {
    }
    return shape;
  };
  // Lane perf5: one shape for every plan of the storey (DrawMemo.h, `opened`), by all openedNow reads: the wall's shape,
  // its openings' places and sizes and the cut's height.
  const auto openThrough = [&](const doc::ObjectId& id, const TopoDS_Shape& shape) -> TopoDS_Shape {
    const auto it = openedThrough.find(id);
    if (it == openedThrough.end() || !store) return openedNow(id, shape);
    keys::Hasher h;
    keys::addAll(h, "opened", memo::shapeToken(*store, shape), spec.frame.Location().Z(), it->second.size());
    for (const auto& o : it->second) keys::addAll(h, o.center, o.normal, o.bottom, o.height, o.width, o.depth, o.dropLeft, o.dropRight);
    const keys::Key key = h.key();
    if (const TopoDS_Shape* before = store->opened.find(key, store->run)) return *before;
    return store->opened.put(key, openedNow(id, shape), store->run);
  };
  // Lane housefix1 (DrawnOnce.h): a board that is also a layer of a wall or a floor shown here is drawn once, and the floor
  // stops round a unit bath. A null shape: nothing of this body is drawn.
  doc::DrawnOnce once;
  bool frameBoardsShown = false;
  if (cutting && (spec.kind == ViewKind::Section || spec.kind == ViewKind::Plan)) {
    once = doc::drawnOnce(document);
    if (spec.kind == ViewKind::Section && !once.floors.empty())
      for (const doc::Object& o : document.objects())
        if (const auto k = o.attributes.find("kind"); k != o.attributes.end() && k->second == "floor_sheathing" && selected(document, o, spec)) {
          frameBoardsShown = true;
          break;
        }
  }
  // Lane plainelev1: a stair kept as one stepped solid is no concrete one: it is drawn with its treads, risers and side
  // boards (as the 階段の詳細図 draws it, StairDetails.cpp). The model's stays.
  std::map<doc::ObjectId, TopoDS_Shape> stairsOfBoards;
  if (spec.plainWay)
    for (const doc::Object& o : document.objects())
      if (const auto kind = o.attributes.find("kind"); kind != o.attributes.end() && kind->second == "stair" && doc::concreteMarkOf(document, o) == MarkOf::None)
        if (TopoDS_Shape boards = detail::stairOfBoards(document, o); !boards.IsNull()) stairsOfBoards.emplace(o.id, std::move(boards));
  const auto shapeNow = [&](const doc::Object& o) -> TopoDS_Shape {
    if (const auto boards = stairsOfBoards.find(o.id); boards != stairsOfBoards.end()) return boards->second;
    if (const auto board = once.boards.find(o.id); board != once.boards.end()) {
      const bool panel = o.attributes.count("kind") && o.attributes.at("kind") == "wall_panel";
      const bool shown = std::all_of(board->second.hosts.begin(), board->second.hosts.end(), [&](const doc::ObjectId& id) {
        const doc::Object* host = document.find(id);
        return host && selected(document, *host, spec);
      });
      if (shown && (panel || spec.kind == ViewKind::Section)) return board->second.rest;
    } else if (spec.kind == ViewKind::Section) {
      if (const auto floor = once.floors.find(o.id); floor != once.floors.end())
        return frameBoardsShown ? floor->second.drawn : floor->second.open;
    }
    return openThrough(o.id, document.worldShape(o));  // lane draw3 (N-1)
  };
  std::map<std::string, bool> bathsCut;  // the bathrooms without a floor this section goes through; the frame has members there
  // Lane tablefix 2: with the ground drawn as measured, not the flat outlines of the site and of the contact perimeter too.
  std::set<doc::ObjectId> flatGround;
  // Lane houses3 (家 D-2): on every upright section, not only those with the heights: the 矩計図, the 断熱範囲図 and the
  // details had the site's flat outline for the ground, about 1 m over the real one on a site out of level.
  const bool detailGround = spec.kind == ViewKind::Section && !spec.heightDims && std::abs(spec.frame.Direction().Z()) < 1e-6 &&
                            detail::groundOffLevel(document);
  if (detailGround || ((spec.kind == ViewKind::Section || spec.kind == ViewKind::Elevation) && spec.heightDims && detail::groundOffLevel(document))) {
    flatGround.insert(document.settings().siteBoundary->outline);
    flatGround.insert(document.settings().siteBoundary->ground->outline);
  }
  // Lane refbuild1: nor on a drawing of the building alone (the site's flat outline took the paper's width).
  if (const auto& site = document.settings().siteBoundary; site && spec.withoutSite && (spec.kind == ViewKind::Section || spec.kind == ViewKind::Elevation)) {
    flatGround.insert(site->outline);
    if (site->ground) flatGround.insert(site->ground->outline);
  }
  const auto stairOnPlan = [&](const doc::Object& o) {
    if (!(spec.kind == ViewKind::Plan && std::abs(n.Z()) > 1 - 1e-9)) return false;
    const auto kindOf = o.attributes.find("kind");
    return kindOf != o.attributes.end() && kindOf->second == "stair";
  };
  // Lane perf5: a body's own copy (DrawMemo.h, `copies`), made once for all the drawings of the set. Only read: where a
  // step may change what it works on, it has a copy of its own (needWorld below).
  const auto copyOf = [&](const keys::Key& bodyKey, const TopoDS_Shape& source) -> TopoDS_Shape {
    if (const TopoDS_Shape* before = store->copies.find(bodyKey, store->run)) return *before;
    return store->copies.put(bodyKey, BRepBuilderAPI_Copy(source, true, false).Shape(), store->run);
  };
  const auto boundsKeyOf = [&](const keys::Key& bodyKey) { return keys::keyOf("bounds", bodyKey, proj.toLocal); };
  const auto sectionKeyOf = [&](const keys::Key& bodyKey) { return keys::keyOf("section", bodyKey, spec.frame, deflection); };
  const auto partKeyOf = [&](const keys::Key& bodyKey) {
    return keys::keyOf("part", bodyKey, boxOrigin, n, spec.frame.XDirection(), big, keepDepth);
  };
  using BoxBefore = std::array<double, 7>;  // a body's box before this viewer: void (1), x0, y0, z0, x1, y1, z1
  const auto boxBefore = [&](const TopoDS_Shape& body) {
    Bnd_Box local;
    BRepBndLib::Add(body.Moved(TopLoc_Location(proj.toLocal)), local);
    BoxBefore box{1.0, 0, 0, 0, 0, 0, 0};
    if (!local.IsVoid()) {
      box[0] = 0.0;
      local.Get(box[1], box[2], box[3], box[4], box[5], box[6]);
    }
    return box;
  };
  const detail::CutPlane cutPlane{spec.frame, deflection, boxOrigin, big, keepDepth};
  // Lane drawspeed1 (docs/lanes/drawspeed1.md): a detail with nothing but its own part of the building on it (部分詳細図: no
  // grid, no levels, no dimensions of the whole) cut every timber of the house, nine of ten of them far off its window, and
  // the window then left their lines out. Such a timber is not cut, nor put before the viewer. Only those of which nothing
  // but lines comes: a body of layers, with insulation, a foundation's stem, a compartment's boundary are gone through as
  // ever (the 断熱ライン is of the whole cut). Its mark is not on the legend either: a mark is there when some of it is within
  // the window (hatchFace, lane marks1). How far the drawing reaches is looked at where it is cut to the window (`leftUncut`).
  const bool ownPartOnly = !wholeCut && spec.window && !spec.annotations && !spec.grid && !spec.levels && !spec.heightDims &&
                           !compartmentView && !sitePlan && spec.paperScale > 0;
  // Farther from the window than any words are led on the paper.
  const double offWindow = std::max(1000.0, 100.0 * spec.paperScale);
  Bnd_Box2d leftUncut;
  const auto offTheDetail = [&](const doc::Object& o, double u0, double v0, double z0, double u1, double v1, double z1) {
    if (!ownPartOnly) return false;
    const auto& w = *spec.window;
    if (u1 >= w[0] - offWindow && u0 <= w[2] + offWindow && v1 >= w[1] - offWindow && v0 <= w[3] + offWindow) return false;
    if (!o.attributes.count("frame_key") || !o.hiddenEdges.empty() || o.attributes.count("insulation") || o.attributes.count("wall_layers")) return false;
    if (z1 <= kOnPlane) return true;  // wholly behind the cut: seen lines alone
    // Across it: one solid (a member is a definition's instance), well on both sides, so that its cut is there for sure.
    if ((o.kind() != doc::ObjectKind::Solid && o.kind() != doc::ObjectKind::Instance) || z0 > -1.0 || z1 < 1.0) return false;
    int solids = 0;
    for (TopExp_Explorer e(o.shape, TopAbs_SOLID); e.More() && solids < 2; e.Next()) ++solids;
    if (solids != 1) return false;
    if (const auto kind = o.attributes.find("kind"); kind != o.attributes.end() && kind->second == "foundation_stem") return false;
    return !doc::Modeler::layerUsage(document, o) && doc::Modeler::typeLayerDepths(document, o).empty();
  };
  // Lane perf5: the bodies across the cut, cut by the workers and this thread together (DrawHiddenJobs.h) before the bodies
  // are gone through below, in their order, each finding its own in the store. What is not found below (a body that could
  // not be cut here) is cut there, the same way, with its note.
  std::set<keys::Key> cutNow;
  detail::Making making;  // lane drawspeed1: the cuts another step of the set is at are not made here too
  std::vector<keys::Key> madeElsewhere;
  if (store && cutting && !(spec.kind == ViewKind::Plan && !spec.bracingFloor.empty())) {
    std::vector<keys::Key> toCut;
    std::vector<std::string> bodies;
    std::set<keys::Key> asked;
    for (const doc::Object& o : document.objects()) {
      if (o.shape.IsNull() || !selected(document, o, spec) || flatGround.count(o.id) || o.attributes.count("grid_part") || stairOnPlan(o)) continue;
      const doc::ObjectKind kind = o.kind();
      if (kind != doc::ObjectKind::Solid && kind != doc::ObjectKind::Shell && kind != doc::ObjectKind::Face && kind != doc::ObjectKind::Instance) continue;
      try {
        const TopoDS_Shape source = shapeNow(o);
        if (source.IsNull()) continue;
        const keys::Key key = memo::shapeToken(*store, source);
        if (!asked.insert(key).second) continue;
        const keys::Key boundsKey = boundsKeyOf(key);
        const BoxBefore* kept = store->bounds.find(boundsKey, store->run);
        const BoxBefore box = kept ? *kept : store->bounds.put(boundsKey, boxBefore(copyOf(key, source)), store->run);
        if (box[0] != 0.0 || box[3] > kOnPlane || box[6] <= kOnPlane) continue;  // not across the cut
        if (offTheDetail(o, box[1], box[2], box[3], box[4], box[5], box[6])) continue;
        if (store->sections.find(sectionKeyOf(key), store->run) && store->parts.find(partKeyOf(key), store->run)) continue;
        if (!making.begin(partKeyOf(key))) {
          madeElsewhere.push_back(partKeyOf(key));
          continue;
        }
        bodies.push_back(detail::shapeBytes(source));
        toCut.push_back(key);
      } catch (const Standard_Failure&) {
      }
    }
    // Some to a job, of about one size together, a few jobs for each worker.
    std::size_t all = 0;
    for (const std::string& b : bodies) all += b.size();
    const std::size_t share = all / (static_cast<std::size_t>(std::max(drawingThreads(), 1)) * 4) + 1;
    std::vector<std::string> jobs;
    std::vector<std::vector<keys::Key>> of;
    for (std::size_t k = 0; k < bodies.size();) {
      std::vector<std::string> some;
      of.emplace_back();
      for (std::size_t size = 0; k < bodies.size() && size < share; ++k) {
        size += bodies[k].size();
        some.push_back(std::move(bodies[k]));
        of.back().push_back(toCut[k]);
      }
      jobs.push_back(detail::cutJob(cutPlane, some));
    }
    const std::vector<std::string> answers = detail::workedOutAll(detail::workersOf(*store), std::move(jobs));
    for (std::size_t k = 0; k < answers.size(); ++k) {
      std::vector<detail::BodyCut> cuts = detail::cutsIn(answers[k]);
      if (cuts.size() != of[k].size()) continue;
      for (std::size_t b = 0; b < cuts.size(); ++b) {
        if (!cuts[b].made) continue;
        const keys::Key key = sectionKeyOf(of[k][b]);
        store->sections.put(key, {cuts[b].sectionDone, std::move(cuts[b].lines)}, store->run);
        store->parts.put(partKeyOf(of[k][b]), std::move(cuts[b].part), store->run);
        ++store->counts.cutsMade;
        cutNow.insert(key);
      }
    }
    making.end();
    detail::waitForMade(madeElsewhere);
  }
  std::vector<const doc::Object*> outlined;  // lane plainframe1
  const std::set<std::string> offFrame = detail::notOnFrame(document, spec);
  for (const doc::Object& o : document.objects()) {
    if (o.shape.IsNull() || !selected(document, o, spec) || flatGround.count(o.id) || offFrame.count(o.id)) continue;
    // Lane structdraw (the coordinator's decision, S3 日本住宅・木材技術センター「確認申請図書の作成例（構造図）」pp.2-3 凡例
    // 「根太」): a 床伏図 draws the joists dashed and thin (DrawingStructMarks.cpp), not as bodies over the girders; they stay
    // members of the plan (their marks, the 部材符号表 and the take-off as before).
    if ((spec.framingPreset == "first_floor" || spec.framingPreset == "second_floor") && o.attributes.count("kind") &&
        o.attributes.at("kind") == "joist") {
      drawn.insert(o.id);
      continue;
    }
    // Lane plainframe1: the 軸組図's 筋かい・間柱・まぐさ・窓台 and the 大引 under 根太: drawn as outlines (PlainFraming.cpp).
    if (detail::drawnAsOutline(document, o, spec)) {
      outlined.push_back(&o);
      continue;
    }
    // Lane drawcheck (S3 p.1〜4 凡例「小屋束」「床束」): a 小屋束 on a 小屋伏図 and a 床束 on a 基礎・土台伏図 / 1階床伏図 are
    // drawn as their marks alone (the small open ○; the ring with its cross: DrawingStructMarks / below), not as bodies:
    // their own squares in the marks read 「○の中に□」, unlike the legend's samples and like a through column's □ in its
    // ring. They stay members of the plan (their marks, the 部材符号表).
    if (o.attributes.count("kind") &&
        ((spec.framingPreset == "roof" && o.attributes.at("kind") == "roof_post") ||
         ((spec.framingPreset == "foundation" || spec.framingPreset == "first_floor") && o.attributes.at("kind") == "floor_post"))) {
      drawn.insert(o.id);
      continue;
    }
    if (o.gridPin) gridIds.insert(o.gridPin->grid);
    if (o.attributes.count("grid_part")) continue;  // drawn from the grid itself
    // docs/333: a bracing plan (耐力壁図) is the MLIT manual's diagram: the walls as lines, the columns as
    // numbered squares, drawn below; the model's cut and seen geometry is left out.
    if (spec.kind == ViewKind::Plan && !spec.bracingFloor.empty()) continue;
    const doc::ObjectKind kind = o.kind();
    const bool body = kind == doc::ObjectKind::Solid || kind == doc::ObjectKind::Shell ||
                      kind == doc::ObjectKind::Face || kind == doc::ObjectKind::Instance;
    const bool curve = kind == doc::ObjectKind::Curve;
    if (!body && !curve) continue;
    const detail::LowerStoreyPart lower =
        storeyFloor && body ? detail::lowerStoreyPart(document, o, *storeyFloor) : detail::LowerStoreyPart::AsBefore;  // lane drawfix2
    if (lower == detail::LowerStoreyPart::LeftOut) continue;
    if (lower == detail::LowerStoreyPart::SeenFromAbove) lowerRoofs.push_back(&o);
    // Where it lies: in front of the cut (gone), behind (kept whole), or across.
    Bnd_Box local;
    // Even read-only OCCT algorithms can change topology bookkeeping flags.
    // Isolate their input, including geometry shared by component placements.
    TopoDS_Shape world;
    // Lane perfdrawings2: the body as a key (its shape in the model and where it stands), and its box before this
    // viewer as kept of it: the copy is made only when the body is cut or its hidden lines are made.
    TopoDS_Shape source;
    std::optional<keys::Key> bodyKey;
    keys::Key boundsKey;
    const std::array<double, 7>* boundsKept = nullptr;
    try {
      source = shapeNow(o);
      if (source.IsNull()) {  // lane housefix1: drawn as a layer of its wall or floor
        drawn.insert(o.id);
        continue;
      }
      if (store && !stairOnPlan(o)) {
        bodyKey = memo::shapeToken(*store, source);
        boundsKey = boundsKeyOf(*bodyKey);
        boundsKept = store->bounds.find(boundsKey, store->run);
      }
      // Lane drawspeed1: a body with a key is measured by the copy kept for the set (below), not by one more for each view.
      if (!boundsKept && !bodyKey) world = BRepBuilderAPI_Copy(source, true, false).Shape();
      // docs/351: in the plan of the floor a stair comes up to, its part under that floor's boards is not seen.
      if (spec.kind == ViewKind::Plan && std::abs(n.Z()) > 1 - 1e-9) {
        const auto kindOf = o.attributes.find("kind");
        if (kindOf != o.attributes.end() && kindOf->second == "stair") {
          const auto stair = doc::stairInWorld(document, o);
          const double cutZ = spec.frame.Location().Z();
          if (stair && stair->base + stair->rise < cutZ) {
            TopTools_ListOfShape tools;
            // Lane drawspeed1: the stair cut once for every plan of the storey (`opened`, DrawMemo.h), by all that goes in: the
            // stair as it stands and the boards over it.
            keys::Hasher under;
            if (store) keys::addAll(under, "stair under its floor", memo::shapeToken(*store, source), stair->base);
            for (const FloorCover& c : floorCover(document, stair->base + stair->rise, cutZ)) {
              const double low = stair->base - 10.0;
              if (c.underside - low < 1.0) continue;
              tools.Append(BRepPrimAPI_MakePrism(c.face, gp_Vec(0, 0, -(c.underside - low))).Shape());
              if (store) keys::addAll(under, memo::shapeContentKey(c.face), c.underside);
            }
            const TopoDS_Shape* const before = store && !tools.IsEmpty() ? store->opened.find(under.key(), store->run) : nullptr;
            if (before) {
              world = *before;
            } else if (!tools.IsEmpty()) {
              TopTools_ListOfShape arguments;
              arguments.Append(world);
              BRepAlgoAPI_Cut cut;
              cut.SetArguments(arguments);
              cut.SetTools(tools);
              cut.SetNonDestructive(Standard_True);  // lane fuzz1
              cut.Build();
              if (cut.IsDone()) world = cut.Shape();
              if (store) store->opened.put(under.key(), world, store->run);
            }
          }
          // A stair on a plan: the shape made here (cut under the floor or not), by all it holds.
          if (store) bodyKey = keys::keyOf("stair", memo::shapeContentKey(world));
        }
      }
      // Lane plainframe1: a 軸組図 is one line's frame, and the house's foundation is one body: only the part within the view's
      // depth. Else the foundation of the line behind runs on past the end of this one (an L-shaped house).
      if (const auto part = o.attributes.find("kind");
          detail::frameElevation(spec) && part != o.attributes.end() && part->second.rfind("foundation", 0) == 0) {
        keys::Hasher within;
        if (store) {
          keys::addAll(within, "foundation within", memo::shapeToken(*store, source), keepDepth);
          for (const gp_Dir& d : {n, spec.frame.XDirection()}) keys::addAll(within, d.X(), d.Y(), d.Z());
          keys::addAll(within, boxOrigin.X(), boxOrigin.Y(), boxOrigin.Z());
        }
        const TopoDS_Shape* const before = store ? store->opened.find(within.key(), store->run) : nullptr;
        if (before) {
          world = *before;
        } else {
          if (world.IsNull()) world = BRepBuilderAPI_Copy(source, true, false).Shape();
          TopTools_ListOfShape arguments, tools;
          arguments.Append(world);
          tools.Append(BRepPrimAPI_MakeBox(gp_Ax2(boxOrigin, n, spec.frame.XDirection()), 2 * big, 2 * big, keepDepth + big).Shape());
          BRepAlgoAPI_Common common;
          common.SetArguments(arguments);
          common.SetTools(tools);
          common.SetNonDestructive(Standard_True);
          common.Build();
          if (common.IsDone() && !common.HasErrors()) world = common.Shape();
          if (store) store->opened.put(within.key(), world, store->run);
        }
        TopExp_Explorer faces(world, TopAbs_FACE);
        if (!faces.More()) continue;  // all of it behind
        if (store) bodyKey = keys::keyOf("foundation within", memo::shapeContentKey(world));
        boundsKept = nullptr;
      }
    } catch (const Standard_Failure& e) {
      view.notes.push_back(o.name + ": " + kernelMessage(e));
      continue;
    }
    if (boundsKept) {
      if ((*boundsKept)[0] == 0.0)
        local.Update((*boundsKept)[1], (*boundsKept)[2], (*boundsKept)[3], (*boundsKept)[4], (*boundsKept)[5], (*boundsKept)[6]);
    } else {
      const BoxBefore box = boxBefore(world.IsNull() ? copyOf(*bodyKey, source) : world);
      if (box[0] == 0.0) local.Update(box[1], box[2], box[3], box[4], box[5], box[6]);
      if (store && bodyKey && !stairOnPlan(o) && boundsKey == boundsKeyOf(*bodyKey)) store->bounds.put(boundsKey, box, store->run);
    }
    if (local.IsVoid()) continue;
    // The copy, where the body itself is worked on (a loose line, a body across the cut).
    const auto needWorld = [&] {
      if (world.IsNull()) world = BRepBuilderAPI_Copy(source, true, false).Shape();
    };
    double ux0, uy0, uz0, ux1, uy1, uz1;
    local.Get(ux0, uy0, uz0, ux1, uy1, uz1);
    const bool gone = cutting && uz0 > kOnPlane && lower != detail::LowerStoreyPart::SeenFromAbove;
    const bool beyondDepth = !sitePlan && uz1 < -keepDepth;
    if (gone || beyondDepth) continue;
    // Lane houses2: a floor plan looks 400 under its floor (docs/251), and the frame's floor is not on it: where the floor's
    // beams are shallow (300) the heads of the storey below's columns came into that and stood as empty squares in this
    // storey's rooms. A column, stud or brace that ends under this floor is the storey below's: not on this plan.
    if (storeyFloor && uz0 < -keepDepth && spec.frame.Location().Z() + uz1 < storeyFloor->floorZ - 1.0 && doc::storeyPlan(spec)) {
      static const std::set<std::string> kUprights = {"column", "through_column", "stud", "brace"};
      const auto kindOf = o.attributes.find("kind");
      if (kindOf != o.attributes.end() && kUprights.count(kindOf->second)) continue;
    }
    const bool across = cutting && uz1 > kOnPlane && lower != detail::LowerStoreyPart::SeenFromAbove;
    if (spec.kind == ViewKind::Section)
      if (const auto floor = once.floors.find(o.id); floor != once.floors.end())
        for (std::size_t k = 0; k < floor->second.baths.size(); ++k) {
          double least = 1e300, most = -1e300, u0 = 1e300, u1 = -1e300;
          for (const gp_Pnt& p : floor->second.bathAreas[k]) {
            const gp_Pnt at = proj.local(p);
            least = std::min(least, at.Z()), most = std::max(most, at.Z()), u0 = std::min(u0, at.X()), u1 = std::max(u1, at.X());
          }
          if (spec.window && (u1 < (*spec.window)[0] + 200.0 || u0 > (*spec.window)[2] - 200.0)) continue;  // not on this piece
          if (least < -1.0 && most > 1.0) bathsCut[floor->second.baths[k]] = floor->second.bathFramed[k];
        }
    if (body && !o.hiddenEdges.empty()) {  // lane intersect
      for (const auto& l : doc::hiddenEdgeLines(o, document.worldTransform(o), n)) {
        std::vector<gp_Pnt2d> flat;
        for (const gp_Pnt& p : l) flat.push_back(proj.uv(p));
        hiddenEdgeLines2d.push_back(std::move(flat));
      }
    }
    if (body && offTheDetail(o, ux0, uy0, uz0, ux1, uy1, uz1)) {  // lane drawspeed1
      if (!across && std::find(insideRoofs.begin(), insideRoofs.end(), o.id) != insideRoofs.end()) continue;  // (below)
      leftUncut.Update(ux0, uy0, ux1, uy1);
      anySeen = true;
      ++view.objects;
      drawn.insert(o.id);
      continue;
    }
    try {
      if (curve) {
        needWorld();
        // Lane refbuild2: the line that parts two rooms where no wall stands: on the storey's own plan only, dotted.
        if (const auto kind = o.attributes.find("kind"); kind != o.attributes.end() && kind->second == "room_line") {
          if (spec.kind != ViewKind::Plan || sitePlan || !doc::storeyPlan(spec) || (cutting && uz1 < -spec.depth)) continue;
          const std::size_t from = loose.size();
          for (TopExp_Explorer e(world, TopAbs_EDGE); e.More(); e.Next())
            addLocalEdge(TopoDS::Edge(TopoDS::Edge(e.Current()).Moved(TopLoc_Location(proj.toLocal))), Pen::Visible, deflection, loose);
          for (std::size_t k = from; k < loose.size(); ++k) {
            loose[k].dash = 2;
            loose[k].legend = "室の境（壁の無い所）";
          }
          drawn.insert(o.id);
          continue;
        }
        // Loose lines: drawn where they lie on the kept side (not hidden by
        // the bodies: lines on a floor stay visible).
        for (TopExp_Explorer e(world, TopAbs_EDGE); e.More(); e.Next()) {
          const TopoDS_Edge edge = TopoDS::Edge(e.Current());
          BRepAdaptor_Curve c(edge);
          const gp_Pnt a = proj.local(c.Value(c.FirstParameter())), b = proj.local(c.Value(c.LastParameter()));
          const gp_Pnt mid = proj.local(c.Value((c.FirstParameter() + c.LastParameter()) / 2));
          if (cutting && std::max({a.Z(), b.Z(), mid.Z()}) > kOnPlane) {
            if (c.GetType() != GeomAbs_Line || std::min(a.Z(), b.Z()) > kOnPlane) continue;
            // A straight line across the cut: the part kept.
            const double t = a.Z() / (a.Z() - b.Z());
            const gp_Pnt at(a.XYZ() + (b.XYZ() - a.XYZ()) * t);
            const gp_Pnt kept = a.Z() <= kOnPlane ? a : b;
            loose.push_back(line(Pen::Visible, gp_Pnt2d(kept.X(), kept.Y()), gp_Pnt2d(at.X(), at.Y())));
            continue;
          }
          addLocalEdge(TopoDS::Edge(edge.Moved(TopLoc_Location(proj.toLocal))), Pen::Visible, deflection, loose);
        }
        ++view.objects;
        drawn.insert(o.id);
        continue;
      }
      if (!across) {
        // Lane roofdraw: a rafter inside a roof this view shows is the roof's 垂木 layer: not a body of its own here.
        if (std::find(insideRoofs.begin(), insideRoofs.end(), o.id) != insideRoofs.end()) continue;
        seenParts.push_back({bodyKey, source, world});
        anySeen = true;
        ++view.objects;
        drawn.insert(o.id);
        continue;
      }
      // Cut: the lines on the plane, exactly; the part kept seen beyond.
      // Non-destructive: the model's shapes are shared with the window
      // (drawings are made on another thread), never changed here.
      const auto worldCopy = [&]() -> const TopoDS_Shape& {  // lane perf5: made where a step below asks for it
        needWorld();
        return world;
      };
      // Lane drawspeed1: the parts of an upright line within this body (its layers' lines, its insulation's middle), once for the
      // views cut the same way (a wall in a 部分詳細図, a 断面図, a 展開図): by the body and the line, bit for bit.
      const auto withinBody = [&](const TopoDS_Edge& edge, double x, double y, const Bnd_Box& box) {
        using Parts = std::vector<std::pair<gp_Pnt, gp_Pnt>>;
        const keys::Key key = store && bodyKey ? keys::keyOf("upright within", *bodyKey, x, y, box.CornerMin().Z(), box.CornerMax().Z()) : keys::Key();
        if (const std::any* before = store && bodyKey ? store->others.find(key, store->run) : nullptr) return std::any_cast<Parts>(*before);
        Parts parts;
        KeptArguments<BRepAlgoAPI_Common> inside(edge, worldCopy());
        if (inside.IsDone())
          for (TopExp_Explorer e(inside.Shape(), TopAbs_EDGE); e.More(); e.Next()) {
            BRepAdaptor_Curve curve(TopoDS::Edge(e.Current()));
            parts.push_back({curve.Value(curve.FirstParameter()), curve.Value(curve.LastParameter())});
          }
        if (store && bodyKey) store->others.put(key, std::any(parts), store->run);
        return parts;
      };
      std::optional<detail::BodyCut> cutHere;  // lane perf5: not cut above (no store, a stair, a failure)
      const auto cutIt = [&]() -> detail::BodyCut& {
        if (!cutHere) cutHere = detail::cutOf(detail::shapeBytes(world.IsNull() ? source : world), cutPlane);
        return *cutHere;
      };
      const std::size_t cutFrom = cut.size();
      bool sectionDone = false;
      {
        // Lane perfdrawings2: the cut's lines of this body by this plane, as made before.
        const keys::Key sectionKey = bodyKey ? sectionKeyOf(*bodyKey) : keys::Key();
        const std::pair<bool, std::vector<Item>>* before = store && bodyKey ? store->sections.find(sectionKey, store->run) : nullptr;
        if (before) {
          if (!cutNow.count(sectionKey)) ++store->counts.cutsKept;  // lane perf5: else made above, for this view
          sectionDone = before->first;
          cut.insert(cut.end(), before->second.begin(), before->second.end());
        } else {
          sectionDone = cutIt().sectionDone;
          cut.insert(cut.end(), cutIt().lines.begin(), cutIt().lines.end());
          if (store && bodyKey) {
            ++store->counts.cutsMade;
            store->sections.put(sectionKey, {sectionDone, std::vector<Item>(cut.begin() + static_cast<std::ptrdiff_t>(cutFrom), cut.end())},
                                store->run);
          }
        }
      }
      // Lane energyfix: the foundation's stems the cut goes across, for their insulation's marks (made after the bodies).
      // (docs/467 §5: a plain section and the 矩計図 too)
      if (spec.kind == ViewKind::Section && spec.framingPreset.empty() && spec.bracingFloor.empty())
        if (const auto stemKind = o.attributes.find("kind"); stemKind != o.attributes.end() && stemKind->second == "foundation_stem") {
          std::vector<std::array<double, 3>> sides;  // u, v0, v1 of the upright lines
          for (std::size_t i = cutFrom; i < cut.size(); ++i)
            if (const auto& p = cut[i].points; p.size() == 2 && std::abs(p[0].X() - p[1].X()) < 1.0 && std::abs(p[0].Y() - p[1].Y()) > 100.0)
              sides.push_back({p[0].X(), std::min(p[0].Y(), p[1].Y()), std::max(p[0].Y(), p[1].Y())});
          std::sort(sides.begin(), sides.end());
          cutStems.push_back({o.id, std::move(sides)});
        }
      if (compartmentView && cut.size() > cutFrom) {
        const auto record = doc::fireCompartmentBoundary(o);
        if (record) {
          std::optional<gp_Pnt2d> anchor;
          double length = 0;
          bool upright = false;
          for (std::size_t i = cutFrom; i < cut.size(); ++i) {
            const auto& item = cut[i];
            if (item.kind == Item::Kind::Line && item.points.size() == 2) {
              const auto& a = item.points[0];
              const auto& b = item.points[1];
              const double span = a.Distance(b);
              const gp_Pnt2d mid((a.X() + b.X()) / 2, (a.Y() + b.Y()) / 2);
              const bool vertical = std::abs(a.Y() - b.Y()) > std::abs(a.X() - b.X());
              if (span > length + kOnPlane || (anchor && std::abs(span - length) <= kOnPlane &&
                  (vertical ? mid.X() > anchor->X() : mid.Y() > anchor->Y()))) {
                anchor = mid;
                length = span;
                upright = vertical;
              }
            }
            compartmentLines.push_back(item);
            compartmentLines.back().pen = Pen::FireCompartment;
          }
          if (anchor) compartmentLabel(*anchor, record->mark, upright);
        }
      }
      if (spec.kind == ViewKind::Plan && std::abs(n.Z()) > 1 - 1e-9) {
        const auto kindAttr = o.attributes.find("kind"), layersAttr = o.attributes.find("wall_layers");
        if (kindAttr != o.attributes.end() && kindAttr->second == "wall" && layersAttr != o.attributes.end() && !layersAttr->second.empty())
          wallCuts.push_back({layersAttr->second, cutFrom, cut.size()});
      }
      // A floor / roof of a type with layers (docs/151, docs/152), cut upright: thin lines where
      // its layers meet, under its upper faces (across a roof's slope), mitred where two meet.
      if (sectionDone && std::abs(n.Z()) < 1e-9) {
        const std::vector<double> depths = doc::Modeler::typeLayerDepths(document, o);
        // (a side of a skylight's opening is no upper face: docs/lanes/roofparts1.md)
        const auto openingSide = [&](const TopoDS_Face& face) { return doc::roofOpeningSide(o, face, document.worldTransform(o)); };
        if (!depths.empty()) layerLinesUnderTops(worldCopy(), plane, depths, [&](const gp_Pnt& a, const gp_Pnt& b) {
          layerLines.push_back(line(Pen::Visible, proj.uv(a), proj.uv(b)));
        }, openingSide);
        // A wall of a build-up (docs/156): upright lines where its layers cross the cut, broken
        // where the cut passes through its openings.
        const auto planes = doc::Modeler::wallLayerPlanes(document, o);
        if (!planes.empty()) {
          const Bnd_Box box = geom::exactBounds(worldCopy());
          const gp_Pnt c = plane.Location();
          for (const auto& [p, m] : planes) {
            // Both planes upright: they meet in an upright line through (x, y).
            const double a1 = n.X(), b1 = n.Y(), c1 = a1 * c.X() + b1 * c.Y();
            const double a2 = m.X(), b2 = m.Y(), c2 = a2 * p.X() + b2 * p.Y();
            const double det = a1 * b2 - a2 * b1;
            if (std::abs(det) < 1e-9) continue;  // the cut runs along the wall
            const double x = (c1 * b2 - c2 * b1) / det, y = (a1 * c2 - a2 * c1) / det;
            BRepBuilderAPI_MakeEdge upright(gp_Pnt(x, y, box.CornerMin().Z() - 1), gp_Pnt(x, y, box.CornerMax().Z() + 1));
            if (!upright.IsDone()) continue;
            for (const auto& [e0, e1] : withinBody(upright.Edge(), x, y, box)) {
              if (e0.Distance(e1) > 1e-6) layerLines.push_back(line(Pen::Visible, proj.uv(e0), proj.uv(e1)));
            }
          }
        }
        // docs/217: the insulation mark in the cut: up a wall's middle (broken at its openings, as
        // the layer lines), along a floor or roof at half its depth under its upper faces.
        if (spec.insulation && spec.kind == ViewKind::Section) {
          if (auto band = doc::Modeler::insulationBand(document, o)) {
            const std::string kindName = o.attributes.at("kind");
            const std::string part = band->middle ? "壁" : kindName == "slab" ? "床" : band->place == "beam_top" ? "桁上"
                                   : kindName == "ceiling" ? "天井" : "屋根";
            const std::size_t before = layerLines.size();
            std::string place = band->place;
            const auto floor = once.floors.find(o.id);
            const nlohmann::json given = nlohmann::json::parse(o.attributes.at("insulation"), nullptr, false);
            const std::string placement = given.is_object() ? given.value("placement", std::string()) : std::string();
            // Lane housefix1 (docs/lanes/houses2.md §6 1): a floor's 充填 insulation is between its members, under its boards.
            const bool betweenMembers = kindName == "slab" && band->place != "layer" && floor != once.floors.end() &&
                                        floor->second.onMembers && (placement.empty() || placement == "fill");
            // Lane drawpolish1: a roof's insulation is over the rooms: not in its eaves.
            const auto over = kindName == "roof" ? spanOverWalls(document, o, plane, proj) : std::nullopt;
            auto mark = [&](gp_Pnt a, gp_Pnt b) {
              if (over) {
                const double ua = proj.uv(a).X(), ub = proj.uv(b).X();
                if (std::abs(ub - ua) > 1e-6) {
                  double t0 = (over->first - ua) / (ub - ua), t1 = (over->second - ua) / (ub - ua);
                  if (t0 > t1) std::swap(t0, t1);
                  t0 = std::max(t0, 0.0), t1 = std::min(t1, 1.0);
                  if (t0 >= t1) return;
                  const gp_Vec along(a, b);
                  b = a.Translated(along * t1), a = a.Translated(along * t0);
                }
              }
              // Lane drawreview6 (例題E 矩計図: the 胴差's cut drawn full of the wall's insulation): not over the timbers across the wall.
              std::vector<std::pair<gp_Pnt, gp_Pnt>> pieces{{a, b}};
              if (band->middle && std::abs(a.Z() - b.Z()) > 1.0) {
                if (a.Z() > b.Z()) std::swap(a, b);
                pieces.clear();
                double from = a.Z();
                const auto put = [&](double z0, double z1) {
                  if (z1 - z0 > 30.0) pieces.push_back({gp_Pnt(a.X(), a.Y(), z0), gp_Pnt(a.X(), a.Y(), z1)});
                };
                for (const auto& [z0, z1] : timbersAcross(document, a)) {
                  if (z1 <= from || z0 >= b.Z()) continue;
                  put(from, z0);
                  from = std::max(from, z1);
                }
                put(from, b.Z());
              }
              bool any = false;
              for (const auto& [p, q] : pieces)
                for (Item& z : insulationZigzag(proj.uv(p), proj.uv(q), band->thickness, spec.paperScale, band->text)) layerLines.push_back(std::move(z)), any = true;
              if (const int pattern = insulationPatternOf(band->text); any && pattern != 0 && inWindow(spec, proj.uv(a), proj.uv(b))) view.hatchPatterns.insert(pattern);
              if (any) insulationPieces.push_back({proj.uv(a), proj.uv(b), o.id});  // A6-2
            };
            if (band->middle) {
              const auto& [p, m] = *band->middle;
              const gp_Pnt c = plane.Location();
              const double a1 = n.X(), b1 = n.Y(), c1 = a1 * c.X() + b1 * c.Y();
              const double a2 = m.X(), b2 = m.Y(), c2 = a2 * p.X() + b2 * p.Y();
              const double det = a1 * b2 - a2 * b1;
              if (std::abs(det) > 1e-9) {  // not when the cut runs along the wall
                const double x = (c1 * b2 - c2 * b1) / det, y = (a1 * c2 - a2 * c1) / det;
                const Bnd_Box box = geom::exactBounds(worldCopy());
                BRepBuilderAPI_MakeEdge upright(gp_Pnt(x, y, box.CornerMin().Z() - 1), gp_Pnt(x, y, box.CornerMax().Z() + 1));
                if (upright.IsDone()) {
                  for (const auto& [e0, e1] : withinBody(upright.Edge(), x, y, box)) mark(e0, e1);
                }
              }
            } else if (betweenMembers) {
              place = "members";
              const double asked = given.value("thickness_mm", 0.0), thickness = asked > 0.0 ? asked : 45.0;
              const double z1 = floor->second.insulationTop(thickness), z0 = z1 - thickness;
              if (z1 < floor->second.underside - 5.0) insulationPlaces.insert("deep");  // lane drawreview6
              std::vector<std::array<double, 2>> spans;  // where the cut goes through the floor
              for (std::size_t i = cutFrom; i < cut.size(); ++i)
                if (const auto& p = cut[i].points; p.size() == 2 && std::abs(p[0].Y() - p[1].Y()) < 0.5 && std::abs(p[0].X() - p[1].X()) > 1.0)
                  spans.push_back({std::min(p[0].X(), p[1].X()), std::max(p[0].X(), p[1].X())});
              std::sort(spans.begin(), spans.end());
              std::vector<std::array<double, 2>> joined;
              for (const auto& s : spans) {
                if (!joined.empty() && s[0] <= joined.back()[1] + 1.0) joined.back()[1] = std::max(joined.back()[1], s[1]);
                else joined.push_back(s);
              }
              // (the view's own heights: up on the paper from the plane's own point)
              const double base = proj.uv(plane.Location()).Y() - plane.Location().Z();
              const double v0 = base + z0, v1 = base + z1;
              const auto members = doc::membersInBand(document, proj.toLocal, z0, z1);
              const auto bay = [&](double a, double b) {
                if (b - a < 30.0) return;
                if (auto z = insulationZigzag(gp_Pnt2d(a, (v0 + v1) / 2), gp_Pnt2d(b, (v0 + v1) / 2), thickness, spec.paperScale, band->text); !z.empty()) {
                  for (Item& i : z) layerLines.push_back(std::move(i));
                  if (const int pattern = insulationPatternOf(band->text); pattern != 0 && inWindow(spec, gp_Pnt2d(a, v0), gp_Pnt2d(b, v1))) view.hatchPatterns.insert(pattern);
                }
                if (asked > 0.0) layerLines.push_back(line(Pen::Visible, gp_Pnt2d(a, v0), gp_Pnt2d(b, v0)));
              };
              for (const auto& s : joined) {
                double from = s[0];
                for (const auto& m : members) {
                  if (m[1] <= from || m[0] >= s[1]) continue;
                  bay(from, m[0]);
                  from = m[1];
                }
                bay(from, s[1]);
                insulationPieces.push_back({gp_Pnt2d(s[0], (v0 + v1) / 2), gp_Pnt2d(s[1], (v0 + v1) / 2), o.id});  // A6-2: unbroken
              }
            } else {
              // Lane drawpolish3 (例題K 部分詳細図: 65 mm of insulation as a zigzag inside the 36 mm of boards): a floor's
              // insulation that is in none of its layers is between the timbers under it, at a detail's scale drawn there.
              double under = 0.0;
              if (kindName == "slab" && spec.hatchScale > 0.0 && spec.hatchScale <= 20.0 && doc::insulatedLayers(document, o).empty())
                if (const Bnd_Box box = geom::exactBounds(worldCopy()); !box.IsVoid()) {
                  // Lane drawpolish4 (例題E 部分詳細図: 65 mm of insulation as thick as the 24 mm board over it): as thick as it is given.
                  if (const auto given = nlohmann::json::parse(o.attributes.count("insulation") ? o.attributes.at("insulation") : std::string(), nullptr, false);
                      given.is_object() && given.contains("thickness_mm") && given.at("thickness_mm").is_number() && given.at("thickness_mm").get<double>() > 1.0)
                    band->thickness = given.at("thickness_mm").get<double>();
                  under = box.CornerMax().Z() - box.CornerMin().Z() - band->depth + band->thickness / 2;
                }
              const auto markUnder = [&](const gp_Pnt& a, const gp_Pnt& b) {
                const gp_Vec down(0, 0, -under);
                mark(a.Translated(down), b.Translated(down));
                if (under > 0.0) {  // its lower face
                  const gp_Vec half(0, 0, -band->thickness / 2);
                  layerLines.push_back(line(Pen::Visible, proj.uv(a.Translated(down + half)), proj.uv(b.Translated(down + half))));
                }
              };
              layerLinesUnderTops(worldCopy(), plane, {band->depth}, markUnder, openingSide);
              if (!band->edges.empty() && layerLines.size() > before)  // A3-4: the ceiling insulation's own layer
                layerLinesUnderTops(worldCopy(), plane, band->edges, [&](const gp_Pnt& a, const gp_Pnt& b) {
                  layerLines.push_back(line(Pen::Visible, proj.uv(a), proj.uv(b)));
                }, openingSide);
            }
            insulationPlaces.insert(place == "core" ? "core/" + part : place);
            if (layerLines.size() > before) insulationMarked[part][band->text].insert(o.id);
            else insulationNotMarked.insert(part + "：" + band->text);
          }
        }
      }
      // Lane perfdrawings2: the part of this body kept behind the cut (in the view's box), as made before.
      memo::KeptPart keptPart;
      const keys::Key partKey = bodyKey ? partKeyOf(*bodyKey) : keys::Key();
      if (const memo::KeptPart* before = store && bodyKey ? store->parts.find(partKey, store->run) : nullptr) {
        keptPart = *before;
      } else {
        keptPart = cutIt().part;
        if (store && bodyKey) store->parts.put(partKey, keptPart, store->run);
      }
      const TopoDS_Shape& keptShape = keptPart.shape;
      if (!keptPart.done) {
        view.notes.push_back("'" + o.name + "' could not be cut: drawn uncut");
        seenParts.push_back({bodyKey, source, worldCopy()});
      } else {
        seenParts.push_back({bodyKey ? std::optional<keys::Key>(partKey) : std::nullopt, TopoDS_Shape(), keptShape});
        // docs/173: the bands of its layers on the cut, as an affine function of the world point.
        std::vector<HatchBand> bands;
        std::function<double(const gp_Pnt&)> acrossOf;
        std::optional<std::array<double, 2>> studs;  // base503: the wall's 柱・間柱 layer, across the wall
        // docs/lanes/rooflayers.md: a roof's depth below each of its slopes (each affine); the cut is hatched slope by
        // slope, each over the part of the cut where that slope is the nearest.
        std::vector<std::function<double(const gp_Pnt&)>> acrossSlopes;
        // Lane marks1: where the materials have their marks nothing is filled with grey (they are read in black and white).
        const bool markedCut = spec.hatchScale > 0.0 && (spec.kind == ViewKind::Section ? spec.hatchScale <= kMarkedScale : spec.kind == ViewKind::Plan && spec.hatchScale <= 20.0);
        const bool linesOnly = spec.plainWay && spec.kind == ViewKind::Section;  // lane plainelev1: concrete by its lines at 1:100 too, no grey
        const int concrete = markedCut || linesOnly ? patternOf(doc::concreteMarkOf(document, o)) : 0;
        const bool plainWall = plainWalls(spec) && o.attributes.count("kind") && o.attributes.at("kind") == "wall";
        if (spec.hatchScale > 0.0) {
          const bool detailHatch = spec.hatchScale <= 50.0 ||  // lane draw4: a detail's scale (1:50 or finer)
                                   (spec.workInFull && (spec.mep || spec.framingPreset == doc::kCeilingPlanPreset));  // lane sitefix2 (B-6)
          const auto usage = doc::Modeler::layerUsage(document, o);
          // Lane drawpolish1: at a detail's scale the insulation only in the layers it is given for (a layer named as it: not
          // between the studs too).
          const std::vector<std::size_t> insulated = detailHatch ? doc::insulatedLayers(document, o) : std::vector<std::size_t>{};
          const auto filledIn = [&](std::size_t layer) {
            return !detailHatch || std::find(insulated.begin(), insulated.end(), layer) != insulated.end() ? filledInsulation(o) : 0;
          };
          // Lane drawpolish4 (例題J A-A 断面: a zigzag in a partition and a roof with no insulation): nor on a section at 1:100.
          // Lane drawreview5 (例題G・J・K: the same at 1:60, where 1:50 does not go on the paper): nor at any scale from there up.
          const bool smallSection = (spec.workInFull || spec.forWork) && spec.kind == ViewKind::Section && !detailHatch;
          if (usage && usage->wall) {
            const auto planes = doc::Modeler::wallLayerPlanes(document, o);
            const nlohmann::json layers = nlohmann::json::parse(o.attributes.count("wall_layers") ? o.attributes.at("wall_layers") : "[]", nullptr, false);
            if (!planes.empty() && layers.is_array() && layers.size() == usage->layers.size()) {
              // Across the wall from its drawn line (to its left): the layers' edges e0, e1, ...
              std::vector<double> e{usage->offset};
              for (const auto& l : usage->layers) e.push_back(e.back() + (usage->towardsLeft ? l.thickness : -l.thickness));
              const gp_Pnt p0 = planes.front().first;
              const gp_Vec m(planes.front().second);
              const double e1 = e[1];
              acrossOf = [p0, m, e1](const gp_Pnt& w) { return gp_Vec(p0, w).Dot(m) + e1; };
              for (std::size_t k = 0; k < usage->layers.size(); ++k) {
                int pattern = hatchPattern(usage->layers[k].name, layers[k].value("role", std::string()), filledIn(k), detailHatch);
                // Lane sheeteyes1: on a plan whose studs and posts are drawn themselves, the space between them in a wall with
                // no insulation is left blank: the timber's crossed lines in so narrow a band read as the insulation's zigzag.
                // Lane sheeteyes2 (例題F・N): the same on a section, whose studs and posts are cut and crossed themselves.
                if (pattern == 2 && (spec.kind == ViewKind::Plan || spec.kind == ViewKind::Section) && framedStuds) pattern = 0;
                if (pattern == 2 && smallSection) pattern = 0;
                bands.push_back({std::min(e[k], e[k + 1]), std::max(e[k], e[k + 1]), pattern});
                if (detailHatch && spec.kind == ViewKind::Section && std::abs(n.Z()) < 1e-6 && layers[k].value("role", std::string()) == "core")
                  studs = {std::min(e[k], e[k + 1]), std::max(e[k], e[k + 1])};
              }
              std::sort(bands.begin(), bands.end(), [](const HatchBand& l, const HatchBand& r) { return l.lo < r.lo; });
            }
          } else if (usage && o.attributes.count("kind") && o.attributes.at("kind") == "slab" && std::abs(n.Z()) < 0.5) {
            // A floor cut upright: its layers from its top down.
            const double top = geom::exactBounds(worldCopy()).CornerMax().Z();
            acrossOf = [top](const gp_Pnt& w) { return top - w.Z(); };
            double d = 0.0;
            for (std::size_t k = 0; k < usage->layers.size(); ++k) {
              const auto& l = usage->layers[k];
              bands.push_back({d, d + l.thickness, hatchPattern(l.name, "", filledIn(k), detailHatch)});
              d += l.thickness;
            }
          } else if (usage && o.attributes.count("kind") && o.attributes.at("kind") == "roof") {
            // docs/lanes/rooflayers.md: a roof cut upright: its layers from its slopes down, across the slope. A point's
            // depth is the least of its distances below the upper faces' planes (near a ridge, the nearer slope's).
            for (TopExp_Explorer f(worldCopy(), TopAbs_FACE); f.More(); f.Next()) {
              BRepAdaptor_Surface s(TopoDS::Face(f.Current()));
              if (s.GetType() != GeomAbs_Plane) continue;
              gp_Dir out = s.Plane().Axis().Direction();
              if (f.Current().Orientation() == TopAbs_REVERSED) out.Reverse();
              if (out.Z() < 0.05 || doc::roofOpeningSide(o, TopoDS::Face(f.Current()), document.worldTransform(o))) continue;
              const gp_Pnt p = s.Plane().Location();
              const gp_Vec m(out);
              // One function per plane (faces of one slope share it).
              bool same = false;
              for (const auto& g : acrossSlopes) same = same || (std::abs(g(p)) < 1e-6 && std::abs(g(p.Translated(m)) + 1.0) < 1e-6);
              if (!same) acrossSlopes.push_back([p, m](const gp_Pnt& w) { return gp_Vec(w, p).Dot(m); });
            }
            if (!acrossSlopes.empty()) {
              double d = 0.0;
              for (std::size_t k = 0; k < usage->layers.size(); ++k) {
                const auto& l = usage->layers[k];
                const int pattern = hatchPattern(l.name, "", filledIn(k), detailHatch);
                bands.push_back({d, d + l.thickness, pattern == 2 && smallSection ? 0 : pattern});
                d += l.thickness;
              }
            }
          } else if (const auto board = o.attributes.find("kind"); !usage && markedCut && std::abs(n.Z()) < 0.5 && board != o.attributes.end() &&
                                                                   board->second == "floor_sheathing") {
            // Lane marks1: the floor's plywood cut upright: the sheets' lines (at 1:10 and larger, below).
            const Bnd_Box box = geom::exactBounds(worldCopy());
            const double top = box.CornerMax().Z();
            acrossOf = [top](const gp_Pnt& w) { return top - w.Z(); };
            bands.push_back({0.0, top - box.CornerMin().Z(), patternOf(MarkOf::Plywood)});
          } else if (const auto k = o.attributes.find("kind"); !usage && k != o.attributes.end() && o.attributes.count("frame_key") &&
                                                                 !o.attributes.count("display_only")) {
            // Lane structdraw (A-6): a frame member cut (土台・桁・胴差・梁・柱・垂木 ...) is structural timber: its cut
            // crossed as the legend's 構造用の木材の切り口 (it was a grey fill, the wall's core crossed instead).
            static const std::set<std::string> kTimber = {"sill", "floor_girder", "joist", "rim_beam", "floor_beam", "eave_beam",
                                                          "roof_beam", "rafter", "purlin", "ridge", "sloped_beam", "eave_arm", "verge_arm", "fascia", "column",
                                                          "through_column", "stud", "roof_post", "hip_rafter", "valley_rafter",
                                                          "roof_nuki", "roof_sway_brace",  // lane sway1
                                                          "lintel", "window_sill", "blocking"};  // lane marks1
            // Lane draw3 (製図レビュー その3 N-2: one sign for one thing): on a floor plan the columns and studs the cut passes
            // are marked by their plan symbols (管柱 ⊠, 通し柱 in its ring, 間柱 the diagonal, below): their cut is not crossed
            // again as the members' cut, nor listed twice in the legend.
            const bool markedBySymbol = spec.kind == ViewKind::Plan && std::abs(n.Z()) > 1 - 1e-9 && doc::storeyPlan(spec) &&
                                        spec.bracingFloor.empty() &&
                                        (k->second == "column" || k->second == "through_column" || k->second == "stud");
            // Lane drawreview7: the × is the mark of a member's end grain (木口). One the cut runs along (a 大引, a joist or a
            // post in the plane of a 展開図) has none: its × was two lines metres long, cut off by the picture's edge.
            const auto cutAlong = [&] {
              double longest = 600.0;  // (a short block is marked however it is cut)
              bool along = false;
              for (TopExp_Explorer e(worldCopy(), TopAbs_EDGE); e.More(); e.Next()) {
                const TopoDS_Edge& edge = TopoDS::Edge(e.Current());
                if (BRep_Tool::Degenerated(edge)) continue;
                const BRepAdaptor_Curve c(edge);
                if (c.GetType() != GeomAbs_Line) continue;
                const double length = c.LastParameter() - c.FirstParameter();
                if (length > longest + 1e-6) longest = length, along = std::abs(c.Line().Direction().Dot(n)) < 0.5;
              }
              return along;
            };
            if (kTimber.count(k->second) && !markedBySymbol && !cutAlong()) {
              // the main members a × over the cut (5), the auxiliary ones one diagonal (4) (建築工事標準詳細図 p.3)
              static const std::set<std::string> kAuxiliary = {"stud", "joist", "rafter", "eave_arm", "verge_arm", "fascia", "blocking", "roof_post", "roof_nuki", "roof_sway_brace"};
              acrossOf = [](const gp_Pnt&) { return 0.0; };
              bands.push_back({-1.0, 1.0, kAuxiliary.count(k->second) ? 4 : 5});
            }
          } else if (markedCut && k != o.attributes.end() && (k->second == "entrance_step" || (k->second == "stair" && doc::stairInWorld(document, o) && (stairsOfBoards.count(o.id) || doc::stairInWorld(document, o)->style == "boards")))) {
            // Lane marks1: the 上がり框, and a stair of boards: what is seen of them is finished wood.
            acrossOf = [](const gp_Pnt&) { return 0.0; };
            bands.push_back({-1.0, 1.0, patternOf(MarkOf::TimberFinish)});
          } else if (!usage && concrete != 0) {
            acrossOf = [](const gp_Pnt&) { return 0.0; };
            bands.push_back({-1.0, 1.0, concrete});
          }
          // The sheets' lines only where there is room for them between a sheet's two faces (1:10 and larger); lane marks1:
          // the finishes' marks too.
          if (spec.hatchScale > 10.0)
            for (HatchBand& b : bands)
              if (fineMark(b.pattern)) b.pattern = 0;
          if (plainWall) bands.clear();
        }
        // The cut areas: faces of the kept part on the plane (solids only).
        if ((spec.fill || !bands.empty()) && (kind == doc::ObjectKind::Solid || kind == doc::ObjectKind::Instance)) {
          for (TopExp_Explorer f(keptShape, TopAbs_FACE); f.More(); f.Next()) {
            const TopoDS_Face face = TopoDS::Face(f.Current());
            BRepAdaptor_Surface s(face);
            if (s.GetType() != GeomAbs_Plane) continue;
            const gp_Pln p = s.Plane();
            if (!p.Axis().Direction().IsParallel(n, 1e-9) || plane.Distance(p.Location()) > kOnPlane) continue;
            std::vector<Item> faceFill;
            addFill(TopoDS::Face(face.Moved(TopLoc_Location(proj.toLocal))), deflection, faceFill);
            if (!bands.empty() && acrossOf && !faceFill.empty()) {
              // across(x, y) on the sheet: the world point of (x, y) on the cut.
              const gp_Trsf toWorld = proj.toLocal.Inverted();
              const double c0 = acrossOf(gp_Pnt(0, 0, 0).Transformed(toWorld));
              const double cu = acrossOf(gp_Pnt(1, 0, 0).Transformed(toWorld)) - c0;
              const double cv = acrossOf(gp_Pnt(0, 1, 0).Transformed(toWorld)) - c0;
              std::vector<HatchBand> drawnBands = bands;  // lane structdraw (A-6)
              if (spec.insulation)
                for (HatchBand& b : drawnBands)
                  if (b.pattern == 3 || b.pattern == 6) b.pattern = 0;
              hatchFace(faceFill.front(), c0, cu, cv, drawnBands, spec.hatchScale, hatches, &spec, view.hatchPatterns);
              if (concrete != 0 && concrete != patternOf(MarkOf::Earth) && o.attributes.at("kind") != "porch") concreteCuts.push_back(faceFill.front().points);
              // base503 (例題 7 軒の矩計図・浴室まわり: a white gap between the wall's foot at the FL and the 土台): the wall's body
              // starts at the FL, its 柱・間柱 stand on the 土台: that layer goes on down to it.
              if (const auto foot = studs && std::abs(cv) < 1e-9 && std::abs(cu) > 0.5 ? doc::Modeler::wallFootZ(document, o) : std::nullopt) {
                double u0 = ((*studs)[0] - c0) / cu, u1 = ((*studs)[1] - c0) / cu;
                if (u0 > u1) std::swap(u0, u1);
                const double v = proj.uv(plane.Location()).Y() - plane.Location().Z() + *foot, um = (u0 + u1) / 2;
                const Item& cutFace = faceFill.front();
                // (this face of the cut stands on the foot there: not one over an opening)
                bool stands = false;
                for (std::size_t k = 0; k < cutFace.points.size(); ++k) {
                  const gp_Pnt2d &a = cutFace.points[k], &b = cutFace.points[(k + 1) % cutFace.points.size()];
                  stands = stands || (std::abs(a.Y() - v) < 0.5 && std::abs(b.Y() - v) < 0.5 && std::min(a.X(), b.X()) < um && std::max(a.X(), b.X()) > um);
                }
                const auto top = stands ? sillTopUnder(document, gp_Pnt(um, v, 0).Transformed(toWorld), *foot) : std::nullopt;
                if (const double down = top ? *foot - *top : 0.0; down > 1.0) {
                  Item strip = cutFace;
                  strip.holes.clear();
                  strip.points = {gp_Pnt2d(u0, v - down), gp_Pnt2d(u1, v - down), gp_Pnt2d(u1, v), gp_Pnt2d(u0, v)};
                  if (spec.fill && !markedCut && !linesOnly) fills.push_back(std::move(strip));
                  hatches.push_back(line(Pen::Visible, gp_Pnt2d(u0, v - down), gp_Pnt2d(u0, v)));
                  hatches.push_back(line(Pen::Visible, gp_Pnt2d(u1, v - down), gp_Pnt2d(u1, v)));
                }
              }
            } else if (!bands.empty() && !acrossSlopes.empty() && !faceFill.empty()) {
              // docs/lanes/rooflayers.md: slope by slope, over the part of the cut nearest that slope.
              const gp_Trsf toWorld = proj.toLocal.Inverted();
              struct Affine {
                double a0, au, av;
              };
              std::vector<Affine> fs;
              for (const auto& g : acrossSlopes) {
                const double a0 = g(gp_Pnt(0, 0, 0).Transformed(toWorld));
                fs.push_back({a0, g(gp_Pnt(1, 0, 0).Transformed(toWorld)) - a0, g(gp_Pnt(0, 1, 0).Transformed(toWorld)) - a0});
              }
              // Lane sitefix1 (review8 A-3): the insulation filled in a roof is over the rooms, not in the eaves.
              const bool insulated = std::any_of(bands.begin(), bands.end(), [](const HatchBand& b) { return b.pattern == 3 || b.pattern == 6; });
              const auto overWalls = spec.forWork && insulated ? spanOverWalls(document, o, plane, proj) : std::nullopt;
              // Lane drawpolish1: where the insulation is marked by its own zigzag, not a second one from the layers' patterns.
              std::vector<HatchBand> roofBands = bands;
              if (spec.insulation)
                for (HatchBand& b : roofBands)
                  if (b.pattern == 3 || b.pattern == 6) b.pattern = 0;
              for (std::size_t i = 0; i < fs.size(); ++i) {
                Item part = faceFill.front();
                part.holes.clear();
                for (std::size_t j = 0; j < fs.size() && part.points.size() >= 3; ++j) {
                  if (j == i) continue;
                  // Keep where slope i is the nearer: f_i - f_j <= 0 (Sutherland-Hodgman, one half-plane).
                  const auto h = [&](const gp_Pnt2d& q) {
                    return (fs[i].a0 - fs[j].a0) + (fs[i].au - fs[j].au) * q.X() + (fs[i].av - fs[j].av) * q.Y();
                  };
                  std::vector<gp_Pnt2d> kept;
                  for (std::size_t k = 0; k < part.points.size(); ++k) {
                    const gp_Pnt2d& a = part.points[k];
                    const gp_Pnt2d& b = part.points[(k + 1) % part.points.size()];
                    const double ha = h(a), hb = h(b);
                    if (ha <= 0) kept.push_back(a);
                    if ((ha < 0) != (hb < 0) && std::abs(ha - hb) > 1e-12) {
                      const double t = ha / (ha - hb);
                      kept.emplace_back(a.X() + t * (b.X() - a.X()), a.Y() + t * (b.Y() - a.Y()));
                    }
                  }
                  part.points = std::move(kept);
                }
                if (part.points.size() < 3) continue;
                if (!overWalls) {
                  hatchFace(part, fs[i].a0, fs[i].au, fs[i].av, roofBands, spec.hatchScale, hatches, &spec, view.hatchPatterns);
                  continue;
                }
                std::vector<HatchBand> eaveBands = bands;  // past the walls: the layers without the insulation
                for (HatchBand& b : eaveBands)
                  if (b.pattern == 3 || b.pattern == 6) b.pattern = 0;
                const auto& [from, to] = *overWalls;
                for (const auto& [u0, u1, its] : {std::tuple{-1e9, from, &eaveBands}, std::tuple{from, to, &roofBands}, std::tuple{to, 1e9, &eaveBands}}) {
                  Item piece = part;
                  piece.points = clipPolygon(part.points, {u0, -1e9, u1, 1e9});
                  if (piece.points.size() >= 3) hatchFace(piece, fs[i].a0, fs[i].au, fs[i].av, *its, spec.hatchScale, hatches, &spec, view.hatchPatterns);
                }
              }
            }
            if (spec.fill && !markedCut && !plainWall && !linesOnly)
              for (Item& f : faceFill) fills.push_back(std::move(f));
          }
        }
      }
      anySeen = true;
      ++view.objects;
      drawn.insert(o.id);
    } catch (const Standard_Failure& e) {
      view.notes.push_back("'" + o.name + "' left out: " + kernelMessage(e));
    }
  }

  // The fittings of the openings (docs/146): seen in elevations, and in sections where they lie
  // wholly on the kept side (the cut itself goes through the hole).
  if (spec.kind != ViewKind::Plan && anySeen) {
    std::set<std::string> hosts(drawn.begin(), drawn.end());
    // Lane perfdrawings2: the fittings of these hosts once for the model (the elevations and sections of a set ask for
    // the same ones), each with the key of all its shape holds.
    struct Fittings {
      std::vector<FittingSolid> solids;
      std::vector<keys::Key> keys;
    };
    std::shared_ptr<const Fittings> fittings;
    const bool ofModel = store && store->document == &document;
    // Lane look3: the products' own frames (lane sashmodel1: in the sections too, the plain form; at a small scale less).
    const FittingUse use = drawingUse(spec.paperScale > 0 ? spec.paperScale : 100.0);
    const keys::Key fittingsKey = ofModel ? keys::keyOf("fittings", store->model, hosts, static_cast<int>(use)) : keys::Key();
    if (const std::any* before = ofModel ? store->others.find(fittingsKey, store->run) : nullptr)
      fittings = std::any_cast<std::shared_ptr<const Fittings>>(*before);
    if (!fittings) {
      auto made = std::make_shared<Fittings>();
      if (!ofModel) {
        made->solids = fittingSolids(document, &hosts, use);
        if (store)
          for (const FittingSolid& f : made->solids) made->keys.push_back(memo::shapeContentKey(f.shape));
      } else {
        // Lane perf5: the same, wall by wall, each wall's once for the model (the sections and the 軸組図 each show other
        // walls, and made them all again): fittingSolids gives the bay windows' of the hosts asked for, then each wall's in
        // the document's order.
        const auto put = [&](const FittingSolid& f, const keys::Key& key) { made->solids.push_back(f), made->keys.push_back(key); };
        for (const FittingSolid& f : doc::bayWindowFittings(document, &hosts, use)) put(f, memo::shapeContentKey(f.shape));
        for (const doc::Object& wall : document.objects()) {
          if (!hosts.count(wall.id) || !wall.attributes.count("opening_fittings")) continue;
          const keys::Key wallKey = keys::keyOf("wall fittings", store->model, wall.id, static_cast<int>(use));
          std::shared_ptr<const Fittings> its;
          if (const std::any* before = store->others.find(wallKey, store->run)) its = std::any_cast<std::shared_ptr<const Fittings>>(*before);
          if (!its) {
            const std::set<std::string> alone{wall.id};
            auto now = std::make_shared<Fittings>();
            now->solids = fittingSolids(document, &alone, use);
            const auto bays = static_cast<std::ptrdiff_t>(doc::bayWindowFittings(document, &alone, use).size());  // given above
            now->solids.erase(now->solids.begin(), now->solids.begin() + bays);
            for (const FittingSolid& f : now->solids) now->keys.push_back(memo::shapeContentKey(f.shape));
            its = now;
            store->others.put(wallKey, std::any(its), store->run);
          }
          for (std::size_t k = 0; k < its->solids.size(); ++k) put(its->solids[k], its->keys[k]);
        }
      }
      fittings = made;
      if (ofModel) store->others.put(fittingsKey, std::any(fittings), store->run);
    }
    // base502 (例題K の矩計図): the openings wholly past the depth the view sees: their wall ends there, and the window stood
    // in the air. By the opening, and a wall's thickness past the depth: a 展開図 sees to just past the far wall's face,
    // and its windows' panes stand further in.
    std::set<std::pair<std::string, std::string>> pastDepth;
    if (cutting && keepDepth < big) {
      constexpr double kInWall = 200.0;
      std::map<std::pair<std::string, std::string>, double> front;
      for (const FittingSolid& f : fittings->solids) {
        Bnd_Box local;
        BRepBndLib::Add(f.shape.Moved(TopLoc_Location(proj.toLocal)), local);
        if (local.IsVoid()) continue;
        const auto [it, first] = front.emplace(std::make_pair(f.host, f.openingId), local.CornerMax().Z());
        if (!first) it->second = std::max(it->second, local.CornerMax().Z());
      }
      for (const auto& [opening, z] : front)
        if (z < -keepDepth - kInWall) pastDepth.insert(opening);
    }
    std::set<std::size_t> instead;
    if (spec.plainWay && std::abs(n.Z()) < 1e-6 && (spec.paperScale <= 0 || spec.paperScale > 30.0)) {  // lane plainelev1 (larger: the sash as the model has it)
      facing = detail::facingOpenings(document, spec, hosts, fittings->solids, instead, pastDepth);
      for (const detail::FacingOpening& f : facing)
        seenParts.push_back({store ? std::optional<keys::Key>(memo::shapeContentKey(f.board)) : std::nullopt, TopoDS_Shape(), f.board});
    }
    for (std::size_t k = 0; k < fittings->solids.size(); ++k) {
      if (instead.count(k)) continue;
      const FittingSolid& f = fittings->solids[k];
      Bnd_Box local;
      BRepBndLib::Add(f.shape.Moved(TopLoc_Location(proj.toLocal)), local);
      if (local.IsVoid()) continue;
      double ux0, uy0, uz0, ux1, uy1, uz1;
      local.Get(ux0, uy0, uz0, ux1, uy1, uz1);
      // Lane sitefix1 (review8 B-3): on the construction set's sections a fitting the cut runs through is drawn cut (its
      // frame, sash and glass as they stand in the opening): it was left out, and a 掃き出し窓 cut off its middle was a hole.
      // Lane sheeteyes2: on the permit's 矩計図 too (a section of one wall, in a window): 「サッシ AD2」 pointed at an empty hole.
      if (cutting && (spec.forWork || spec.window) && uz0 < -kOnPlane && uz1 > kOnPlane) {
        BRepAlgoAPI_Section across(f.shape, plane, Standard_False);
        across.SetNonDestructive(Standard_True);
        across.Build();
        if (across.IsDone())
          for (TopExp_Explorer e(across.Shape(), TopAbs_EDGE); e.More(); e.Next()) {
            const BRepAdaptor_Curve curve(TopoDS::Edge(e.Current()));
            const int pieces = curve.GetType() == GeomAbs_Line ? 1 : 12;
            Item outline;
            outline.kind = pieces == 1 ? Item::Kind::Line : Item::Kind::Polyline;
            outline.pen = Pen::Cut;
            for (int i = 0; i <= pieces; ++i)
              outline.points.push_back(proj.uv(curve.Value(curve.FirstParameter() + (curve.LastParameter() - curve.FirstParameter()) * i / pieces)));
            view.items.push_back(std::move(outline));
          }
        continue;
      }
      if (cutting && uz1 > kOnPlane) continue;
      if (pastDepth.count({f.host, f.openingId})) continue;
      seenParts.push_back({store ? std::optional<keys::Key>(fittings->keys[k]) : std::nullopt, TopoDS_Shape(), f.shape});
    }
  }
  if (spec.kind == ViewKind::Elevation && anySeen)  // lane fittings1: what of the 雨戸・シャッター here is a sign
    for (std::string& note : fittingNotes(document, std::set<std::string>(drawn.begin(), drawn.end()), false, std::nullopt, spec.frame.Direction()))
      view.calculationNotes.push_back(std::move(note));
  // Where two walls of one build-up touch in the cut (a corner, mitred or butted, or two walls in
  // one line), the line between them is left out of both: the walls read as one (docs/165).
  std::vector<Item> seams;
  {
    const double same = std::max(1e-3, diag * 1e-7);
    // The parts of straight line `a` that lie on straight line `b` (parameters along a, 0..1).
    auto overlap = [&](const Item& a, const Item& b) -> std::optional<std::pair<double, double>> {
      if (a.kind != Item::Kind::Line || b.kind != Item::Kind::Line) return std::nullopt;
      const gp_Pnt2d &p = a.points[0], &q = a.points[1];
      const gp_Vec2d d(p, q);
      const double len = d.Magnitude();
      if (len < same) return std::nullopt;
      const gp_Vec2d u = d / len;
      auto off = [&](const gp_Pnt2d& r) { return std::abs(u.Crossed(gp_Vec2d(p, r))); };
      if (off(b.points[0]) > same || off(b.points[1]) > same) return std::nullopt;
      double t0 = u.Dot(gp_Vec2d(p, b.points[0])) / len, t1 = u.Dot(gp_Vec2d(p, b.points[1])) / len;
      if (t0 > t1) std::swap(t0, t1);
      t0 = std::max(t0, 0.0);
      t1 = std::min(t1, 1.0);
      if ((t1 - t0) * len < same) return std::nullopt;
      return std::make_pair(t0, t1);
    };
    std::vector<std::vector<std::pair<double, double>>> drop(cut.size());
    for (std::size_t i = 0; i < wallCuts.size(); ++i)
      for (std::size_t j = 0; j < wallCuts.size(); ++j) {
        if (i == j || wallCuts[i].layers != wallCuts[j].layers) continue;
        for (std::size_t a = wallCuts[i].from; a < wallCuts[i].to; ++a)
          for (std::size_t b = wallCuts[j].from; b < wallCuts[j].to; ++b)
            if (const auto o = overlap(cut[a], cut[b])) drop[a].push_back(*o);
      }
    std::vector<Item> kept;
    for (std::size_t a = 0; a < cut.size(); ++a) {
      if (drop[a].empty()) {
        kept.push_back(std::move(cut[a]));
        continue;
      }
      std::sort(drop[a].begin(), drop[a].end());
      const gp_Pnt2d p = cut[a].points[0], q = cut[a].points[1];
      auto at = [&](double s) { return gp_Pnt2d(p.XY() + (q.XY() - p.XY()) * s); };
      double from = 0.0;
      for (const auto& [d0, d1] : drop[a]) {
        if (d0 > from) kept.push_back(line(cut[a].pen, at(from), at(d0)));
        if (d1 > from) seams.push_back(line(cut[a].pen, at(std::max(from, d0)), at(d1)));
        from = std::max(from, d1);
      }
      if (from < 1.0) kept.push_back(line(cut[a].pen, at(from), at(1.0)));
    }
    // Pieces shorter than the tolerance left by the splitting are not lines.
    cut.clear();
    for (Item& k : kept)
      if (k.kind != Item::Kind::Line || k.points[0].Distance(k.points[1]) >= same) cut.push_back(std::move(k));
  }

  // Seen beyond, hidden lines removed (all bodies together: each hides the others).
  std::vector<Item> visible, hidden;
  if (anySeen && !seenParts.empty()) {
    // Lane perfdrawings2: the hidden lines of the same bodies in the same order, looked at the same way, as made before.
    std::optional<keys::Key> hiddenKey;
    if (store) {
      keys::Hasher h;
      keys::addAll(h, "hidden lines", spec.frame.Location(), n, spec.frame.XDirection(), deflection, spec.hidden, seenParts.size());
      bool all = true;
      for (const SeenPart& part : seenParts) {
        if (!part.key) all = false;
        else keys::add(h, *part.key);
      }
      if (all) hiddenKey = h.key();
    }
    const memo::HiddenLines* before = hiddenKey ? store->hiddenLines.find(*hiddenKey, store->run) : nullptr;
    std::optional<detail::Making> makingLines;  // lane drawspeed1: another step of the set may be at them
    if (!before && hiddenKey && detail::inTogether()) {
      makingLines.emplace(*hiddenKey);
      before = store->hiddenLines.find(*hiddenKey, store->run);
    }
    if (before) {
      ++store->counts.hiddenLinesKept;
      visible = before->visible;
      hidden = before->hidden;
    } else {
      try {
        // Lane perfdrawings3: the bodies as copies of their own (the model's shapes, and the parts and fittings kept
        // for other views too, are not touched by the hidden lines), so the work can be done on another thread.
        HiddenJob job;
        job.axes = gp_Ax2(spec.frame.Location(), n, spec.frame.XDirection());
        job.deflection = deflection;
        job.hidden = spec.hidden;
        // The model's own shapes copied first, as before this lane: a shape put in a compound is marked as not free (OCCT),
        // and the model's shapes are not to be changed (their saved form would be).
        BRep_Builder builder;
        TopoDS_Compound seen;
        builder.MakeCompound(seen);
        // Lane perf5: the copy kept for this set, once in a compound (a body there twice is two bodies, each its own copy).
        std::set<keys::Key> added;
        for (const SeenPart& part : seenParts) {
          if (!part.shape.IsNull()) builder.Add(seen, part.shape);
          else if (store && part.key && added.insert(*part.key).second) builder.Add(seen, copyOf(*part.key, part.source));
          else builder.Add(seen, BRepBuilderAPI_Copy(part.source, true, false).Shape());
        }
        job.bodies = detail::bodiesOf(seen);
        seen.Nullify();  // not held while the lines are worked out
        // Lane perfdrawings3: a view of several on the way (DrawTogether.h) hands the job to a worker process and its turn on.
        std::optional<memo::HiddenLines> given;
        if (detail::WorkerPool* const pool = store && detail::inTogether() ? detail::workersOf(*store) : nullptr; detail::stepOf(pool)) {
          const auto ticket = pool->submit(detail::bytesOf(job));
          std::string().swap(job.bodies);  // in the ticket: not held twice while the view waits
          given = detail::hiddenLinesIn(detail::answerInTurn(*pool, ticket));
          if (!given)
            if (auto back = detail::hiddenJobOf(pool->jobOf(ticket))) job = std::move(*back);
        }
        memo::HiddenLines made = given ? std::move(*given) : hiddenLinesOf(job);
        visible = made.visible;
        hidden = made.hidden;
        if (hiddenKey) {
          ++store->counts.hiddenLinesMade;
          store->hiddenLines.put(*hiddenKey, std::move(made), store->run);
        }
      } catch (const Standard_Failure& e) {
        view.notes.push_back("Hidden lines could not be worked out: " + kernelMessage(e));
      }
    }
    if (!hiddenEdgeLines2d.empty()) {  // lane intersect: softened / hidden edges are not lines on the drawing
      const auto onHiddenEdge = [&](const Item& item) {
        const std::vector<gp_Pnt2d> at = samples(item);
        if (at.empty()) return false;
        const double tol = std::max(0.5, deflection);
        for (const auto& l : hiddenEdgeLines2d) {
          bool all = true;
          for (const gp_Pnt2d& p : at) {
            double best = 1e300;
            for (std::size_t k = 1; k < l.size(); ++k) {
              const gp_Vec2d ab(l[k - 1], l[k]), ap(l[k - 1], p);
              const double len2 = ab.SquareMagnitude();
              const double t = len2 > 0 ? std::clamp(ap.Dot(ab) / len2, 0.0, 1.0) : 0.0;
              best = std::min(best, p.Distance(gp_Pnt2d(l[k - 1].XY() + ab.XY() * t)));
            }
            if (best > tol) {
              all = false;
              break;
            }
          }
          if (all) return true;
        }
        return false;
      };
      visible.erase(std::remove_if(visible.begin(), visible.end(), onHiddenEdge), visible.end());
      hidden.erase(std::remove_if(hidden.begin(), hidden.end(), onHiddenEdge), hidden.end());
    }
  }
  if (sitePlan) {
    if (roadEdge) {
      try {
        clearance = roadClearance(*roadEdge, visible);
      } catch (const Standard_Failure& e) {
        view.notes.push_back("Road clearance could not be worked out: " + kernelMessage(e));
      }
    }
    if (visible.empty() && !plainSite) view.calculationNotes[1] = "敷地境界：凡例の線　建物の上面投影なし";
    {  // lane siteplan1: the walls' outline thick over a pale fill, the roofs thin and unbroken (SitePlanMarks.cpp)
      std::vector<Item> outline;
      detail::siteBuildingLines(document, spec, visible, hidden, outline);
      for (Item& i : outline)
        if (i.kind == Item::Kind::Fill) view.items.insert(view.items.begin(), std::move(i));  // under every line
        else visible.push_back(std::move(i));
    }
    // Lane sitedraw: with walls, the drawing's distances are from the boundary lines to the walls (SitePlanMarks.cpp); the
    // distance to the projection stays a note then (drawn as before without walls).
    std::vector<std::string> marksNotes;
    bool wallDistances = false;
    // Lane tablefix 9: the cliff given, after the 擁壁's words where they are (no line of its own on a full sheet). Lane
    // permitreview2: on the 地盤面算出表's plan too (it said 「擁壁：なし」 alone beside a 配置図 with a cliff).
    const auto addCliff = [&] {
      const std::string cliff = doc::cliffPlanNote(document);
      if (cliff.empty()) return;
      const auto wall = std::find(view.calculationNotes.begin(), view.calculationNotes.end(), std::string("擁壁：なし"));
      if (wall != view.calculationNotes.end()) *wall += "　" + cliff;
      else view.calculationNotes.push_back(cliff);
    };
    if (spec.title == "地盤面算出表" && !exterior) addCliff();
    if (spec.title != "地盤面算出表" && !exterior) {
      const auto before = view.calculationNotes.size();
      wallDistances = detail::addSitePlanMarks(document, spec, view, all);
      detail::addDistrictSitePlanMarks(document, spec, view);  // lane district2
      addCliff();
      marksNotes.assign(view.calculationNotes.begin() + static_cast<std::ptrdiff_t>(before), view.calculationNotes.end());
      view.calculationNotes.resize(before);
    }
    if (clearance && wallDistances) {
      // Lane refcompare1: the drawing has the distances to the walls (and the eaves): not a second one, to the projection.
    } else if (clearance) {
      if (!plainSite) view.calculationNotes.push_back("道路側境界から建物上面投影線までの最短距離（参考） " + clearance->text + doc::roadClearancePart(document, clearance->text));
      if (!exterior && !wallDistances && clearance->a.Distance(clearance->b) > tolerance::kLinear) view.dimensions.push_back(*clearance);
    } else if (roadEdge) {
      view.calculationNotes.push_back("道路側境界からの距離は未評価（建物投影を確認します）");
    }
    if (!plainSite) view.calculationNotes.push_back("法令上の道路・接道は未評価（地盤面は地盤面算出表）");
    for (auto& note : marksNotes) view.calculationNotes.push_back(std::move(note));
  }
  // A seen line lying on a cut line is that cut line: drawn once, thick.
  const double same = std::max(1e-3, diag * 1e-7);
  auto onCut = [&](const Item& item) {
    for (const gp_Pnt2d& p : samples(item)) {
      bool on = false;
      for (const Item& c : cut) {
        if (distanceTo(c, p) < same) {
          on = true;
          break;
        }
      }
      if (!on) return false;
    }
    return true;
  };
  for (Item& f : fills) view.items.push_back(std::move(f));
  auto onSeam = [&](const Item& item) {
    if (seams.empty()) return false;
    for (const gp_Pnt2d& p : samples(item)) {
      bool on = false;
      for (const Item& s : seams) {
        if (distanceTo(s, p) < same) {
          on = true;
          break;
        }
      }
      if (!on) return false;
    }
    return true;
  };
  const std::size_t bodyLinesFrom = view.items.size();  // lane plainelev1: what the ground hides of them (cutAtGround)
  for (Item& v : visible) {
    if ((cut.empty() || !onCut(v)) && !onSeam(v)) view.items.push_back(std::move(v));
  }
  for (Item& h : hidden) view.items.push_back(std::move(h));
  view.objects += detail::addMemberOutlines(document, spec, outlined, drawn, view);  // lane plainframe1
  if (detail::framingPlan(spec) || detail::frameElevation(spec)) detail::dropHiddenOnSeen(view);
  // Lane drawfix2 (docs/453 D-9): where a roof runs into a wall standing over it (a 下屋 against the storey above): the
  // two bodies make no edge there, so the roofing read as the wall; the line where they meet, as seen.
  if (spec.kind == ViewKind::Elevation && spec.within.empty())
    for (const auto& [a, b] : detail::roofWallMeetLines(document, spec.frame.Direction(), deflection))
      view.items.push_back(line(Pen::Visible, proj.uv(a), proj.uv(b)));
  // Lane plainelev1: the windows and doors seen from the front, and an elevation's roofing, where nothing is before them.
  if (spec.plainWay && anySeen && (!facing.empty() || spec.kind == ViewKind::Elevation)) {
    detail::InFront bodies(spec.frame);
    for (const SeenPart& part : seenParts) bodies.add(part.shape.IsNull() ? part.source : part.shape);
    std::vector<Item> fronts;
    if (spec.kind == ViewKind::Elevation) detail::addRoofingLines(document, spec, std::set<std::string>(drawn.begin(), drawn.end()), bodies, fronts);
    for (const detail::FacingOpening& f : facing) detail::addSeenOf(f, bodies, fronts);
    for (Item& i : fronts) view.items.push_back(std::move(i));
  }
  const std::size_t bodyLinesTo = view.items.size();
  for (Item& l : loose) view.items.push_back(std::move(l));
  for (Item& l : layerLines) {  // over the fills
    if (spec.layerLineWidth > 0.0 && l.kind == Item::Kind::Line && l.pen == Pen::Visible) l.width = spec.layerLineWidth;  // rooflayers
    view.items.push_back(std::move(l));
  }
  for (Item& h : hatches) view.items.push_back(std::move(h));     // docs/173
  // Door / window symbols of the openings this plan cuts through, to their real width and
  // the wall's thickness (OpeningSymbols.h).
  // Lane ceiling1: the 天井伏図 has no doors' swings nor openings' marks (CeilingPlan.cpp draws where the openings are).
  const bool ceilingPlan = spec.framingPreset == doc::kCeilingPlanPreset;
  if (spec.kind == ViewKind::Plan && std::abs(n.Z()) > 1 - 1e-9 && !ceilingPlan) {
    // Lane draftfix (A-3〜A-5): a floor plan (平面図) is laid out with its three tiers of dimensions (DrawingSheet.cpp).
    view.floorPlan = spec.annotations && spec.grid && (!spec.window || doc::planDetail(spec)) && doc::storeyPlan(spec) && !spec.memberLabels &&
                     spec.bracingFloor.empty() && !spec.columnJoints && !spec.insulation && !spec.pilePlan && spec.roles.empty() &&
                     spec.within.empty() && spec.roofZone.empty();
    SymbolOptions symbols;
    symbols.z = spec.frame.Location().Z();
    symbols.only = &drawn;
    if (spec.paperScale > 0) symbols.paper = spec.paperScale;  // lane marks1
    symbols.oneLine = view.floorPlan && symbols.paper >= 75.0;  // lane plainplan1
    const auto addSymbols = [&](const SymbolOptions& which) {
      const std::size_t first = view.items.size();
      for (const TopoDS_Edge& e : openingSymbols(document, which))
        addLocalEdge(TopoDS::Edge(e.Moved(TopLoc_Location(proj.toLocal))), Pen::Visible, deflection, view.items);
      if (symbols.oneLine)
        for (std::size_t k = first; k < view.items.size(); ++k) view.items[k].width = 0.18;
    };
    addSymbols(symbols);
    // Lane drawfix2 (docs/453 D-8): every opening of the storey is on its plan. The ones the cut does not pass through
    // (a 腰高窓 or 高窓 whose sill is over FL+1100, a 地窓 under it): lane draw3 (N-1) their walls are cut open through the
    // cut (openThrough, above) and their fittings drawn as the others', in the plan's pen; their marks as the others'.
    SymbolOptions beyond = symbols;
    beyond.beyondCut = true;
    {
      const auto [bottom, top] = detail::storeyOfCut(document, symbols.z, spec.depth);
      beyond.storeyBottom = bottom;
      beyond.storeyTop = top;
    }
    if (view.floorPlan)  // lane fittings1
      for (std::string& note : fittingNotes(document, drawn, true, std::pair{beyond.storeyBottom, beyond.storeyTop}, std::nullopt))
        view.calculationNotes.push_back(std::move(note));
    const std::set<std::string> past = detail::wallsPastStorey(document, beyond.storeyBottom, beyond.storeyTop);  // lane houses6a
    beyond.pastStorey = &past;
    addSymbols(beyond);
    // Where the layers of walls of a build-up meet, in the cut (docs/124): thin lines. Lane draw3 (N-1): not across the
    // openings cut open through the cut (the model's layer lines stop at the openings the cut passes only).
    // Not on a bracing plan (docs/333: its walls are single lines): it draws no bodies, so `drawn` is empty there, which
    // wallLayerLines takes as every wall (例題H A-53: the layers of all of them, a 下屋's reaching past the floor too).
    const auto layerEdges = spec.bracingFloor.empty() && !plainWalls(spec) ? doc::Modeler::wallLayerLines(document, symbols.z, drawn)
                                                      : std::vector<std::pair<gp_Pnt, gp_Pnt>>{};
    for (const auto& [a, b] : layerEdges) {
      std::vector<std::pair<double, double>> gaps;  // along a→b, 0..1
      const gp_Vec ab(a, b);
      const double len = ab.Magnitude();
      if (len > 1e-6)
        for (const auto& [host, list] : openedThrough)
          for (const auto& o : list) {
            const gp_Vec nn(o.normal.X(), o.normal.Y(), 0), u = gp_Vec(0, 0, 1).Crossed(nn);
            if (std::abs(ab.Normalized().Dot(u)) < 0.99) continue;
            // Within the wall's thickness from the opening's face, along the opening's width.
            const gp_Vec fromFace(gp_Pnt(o.center.X(), o.center.Y(), a.Z()), a);
            const double into = -fromFace.Dot(nn);
            if (into < -2.0 || into > o.depth + 2.0) continue;
            const double c = -fromFace.Dot(u) / len * (ab.Normalized().Dot(u) > 0 ? 1.0 : -1.0);
            const double half = o.width / 2 / len;
            gaps.emplace_back(c - half, c + half);
          }
      std::sort(gaps.begin(), gaps.end());
      double from = 0.0;
      const auto put = [&](double t0, double t1) {
        if (t1 - t0 <= 1e-6) return;
        view.items.push_back(line(Pen::Visible, proj.uv(a.Translated(ab * t0)), proj.uv(a.Translated(ab * t1))));
        if (doc::planDetail(spec)) view.items.back().width = spec.layerLineWidth;  // lane plandetail
      };
      for (const auto& [g0, g1] : gaps) {
        if (g1 <= from || g0 >= 1.0) continue;
        put(from, std::max(from, g0));
        from = std::max(from, g1);
      }
      if (from < 1.0) put(from, 1.0);
    }
    // Stairs (docs/112): the walking line up to the cut with its arrow, the break line, "上".
    for (const doc::Object& o : document.objects()) {
      if (!drawn.count(o.id)) continue;
      const auto kind = o.attributes.find("kind");
      if (kind == o.attributes.end() || kind->second != "stair") continue;
      const auto stair = doc::stairInWorld(document, o);
      if (!stair) continue;
      const auto marks = geom::stairPlanMarks(*stair, symbols.z);
      if (!marks) continue;
      auto uv = [&](const gp_Pnt& p) { return proj.uv(gp_Pnt(p.X(), p.Y(), symbols.z)); };
      const auto onTreads = [&](const doc::Object& of) {  // lane drawpolish3: the stair's own plan
        std::vector<gp_Pnt2d> out;
        if (const Bnd_Box box = document.worldBounds(of); !box.IsVoid()) out = {uv(box.CornerMin()), uv(box.CornerMax())};
        return out;
      };
      // Lane marks1: the walking line from the foot up, a small open ring where it begins and its head where it goes to.
      const auto stairWalk = [&](const std::vector<std::pair<gp_Pnt, gp_Pnt>>& way, bool foot) {
        const double paper = spec.paperScale > 0 ? spec.paperScale : 100.0, ring = foot ? 0.75 * paper : 0.0;
        for (std::size_t i = 0; i < way.size(); ++i) {
          gp_Pnt2d a = uv(way[i].first);
          const gp_Pnt2d b = uv(way[i].second);
          const gp_Vec2d d(a, b);
          if (i == 0 && foot && d.Magnitude() > ring + 1.0) {
            Item start;
            start.kind = Item::Kind::Arc;
            start.pen = Pen::Visible;
            start.centre = a;
            start.radius = ring;
            start.sweep = 2 * M_PI;
            view.items.push_back(std::move(start));
            a.Translate(d.Normalized() * ring);
          }
          view.items.push_back(line(Pen::Visible, a, b));
          if (i + 1 != way.size() || d.Magnitude() < 1e-9) continue;
          for (const double turn : {0.45, -0.45}) view.items.push_back(line(Pen::Visible, b, b.Translated(d.Normalized().Rotated(turn) * (-2.0 * paper))));
        }
      };
      // docs/351: a stair coming up to this floor (its top under the cut, the floor's boards round it): its walking line where
      // the stairwell shows it. "上" by the foot belongs to the floor below.
      const std::vector<FloorCover> cover = stair->base + stair->rise < symbols.z
                                                ? floorCover(document, stair->base + stair->rise, symbols.z)
                                                : std::vector<FloorCover>{};
      if (!cover.empty() && marks->walk.size() >= 2) {
        std::vector<std::pair<gp_Pnt, gp_Pnt>> seen;  // from the foot up
        for (std::size_t i = 1; i < marks->walk.size(); ++i) {
          const gp_Pnt a = marks->walk[i - 1], b = marks->walk[i];
          const int steps = std::max(1, static_cast<int>(a.Distance(b) / 20.0));
          int from = -1;
          for (int k = 0; k <= steps; ++k) {
            const double t = static_cast<double>(k) / steps;
            const gp_Pnt p(a.XYZ() + (b.XYZ() - a.XYZ()) * t);
            const bool open = !coveredBy(cover, p.X(), p.Y());
            if (open && from < 0) from = k;
            if ((!open || k == steps) && from >= 0) {
              const int to = open ? k : k - 1;
              if (to > from)
                seen.emplace_back(gp_Pnt(a.XYZ() + (b.XYZ() - a.XYZ()) * (static_cast<double>(from) / steps)),
                                  gp_Pnt(a.XYZ() + (b.XYZ() - a.XYZ()) * (static_cast<double>(to) / steps)));
              from = -1;
            }
          }
        }
        // Lane marks1: as on the storey below: the ring where it begins, the head where it comes up; the way is always up.
        if (!seen.empty()) stairWalk(seen, seen.front().first.Distance(marks->walk.front()) < 25.0);
        continue;
      }
      std::vector<std::pair<gp_Pnt, gp_Pnt>> way;
      for (std::size_t i = 1; i < marks->walk.size(); ++i) way.emplace_back(marks->walk[i - 1], marks->walk[i]);
      stairWalk(way, true);
      for (std::size_t i = 1; i < marks->breakLine.size(); ++i)
        view.items.push_back(line(Pen::Visible, uv(marks->breakLine[i - 1]), uv(marks->breakLine[i])));
      // Lane drawfix2 (docs/453 D-10): the stair past the break line (over the cut) in the hidden pen, its treads and
      // sides, so the storey's plan shows the whole stair where the storey above shows it (the same place, width and
      // turns), as plans draw what is over the cut.
      if (stair->base < symbols.z && symbols.z < stair->base + stair->rise) {
        const std::size_t from = view.items.size();
        for (const auto& [a, b] : detail::partOverCutLines(document.worldShape(o), symbols.z))
          if (uv(a).Distance(uv(b)) > 1.0) view.items.push_back(line(Pen::Hidden, uv(a), uv(b)));
        for (std::size_t i = from; i < view.items.size(); ++i) view.items[i].legend = detail::kStairOverCutLegend;
      }
      if (spec.annotations) {
        Item up;
        up.kind = Item::Kind::Text;
        up.pen = Pen::Text;
        up.points = {uv(marks->label)};
        // Lane marks1: before the foot, past the ring where the walking line begins.
        if (marks->walk.size() >= 2)
          if (const gp_Vec2d d(uv(marks->walk[0]), uv(marks->walk[1])); d.Magnitude() > 1.0)
            up.points = {uv(marks->walk[0]).Translated(d.Normalized() * (-3.0 * (spec.paperScale > 0 ? spec.paperScale : 100.0)))};
        // docs/369: close by where clear (over the treads it ran through their lines), as an opening's mark
        View::BracingMark mark{up.points.front(), "上", 2.5, true};
        // lane drawfix2 (D-10): by its own stair (within 600 of its plan), not wherever a clear place is (例題N: over
        // the bath next to it).
        const Bnd_Box box = document.worldBounds(o);
        if (!box.IsVoid()) {
          double x0, y0, z0, x1, y1, z1;
          box.Get(x0, y0, z0, x1, y1, z1);
          const gp_Pnt2d a = uv(gp_Pnt(x0 - 600, y0 - 600, 0)), b = uv(gp_Pnt(x1 + 600, y1 + 600, 0));
          mark.lo = gp_Pnt2d(std::min(a.X(), b.X()), std::min(a.Y(), b.Y()));
          mark.hi = gp_Pnt2d(std::max(a.X(), b.X()), std::max(a.Y(), b.Y()));
          mark.within = mark.nearOnly = true;
          if (spec.workInFull || spec.forWork) mark.on = onTreads(o);
        }
        view.bracingMarks.push_back(mark);
      }
    }
    // Their marks, the same as in the door and window schedule (docs/104), beside the
    // opening on the side it was cut from.
    if (spec.annotations) {
      // Lane persona3a (K-14): which side of an outer wall's opening is out, by this storey's rooms (the sheet's room areas
      // are every storey's: a 2F window over a 下屋's room was turned round, its dimension put on the far side).
      std::optional<std::vector<doc::RoomInfo>> storeyRooms;
      const auto inStoreyRoom = [&](const gp_Pnt& p) {
        if (!storeyRooms) {
          storeyRooms.emplace();
          for (doc::RoomInfo& room : doc::Modeler::roomsIn(document))
            if (room.closed && room.centre.size() >= 3 && room.at.Z() >= beyond.storeyBottom - 1.0 && room.at.Z() < beyond.storeyTop - 1.0)
              storeyRooms->push_back(std::move(room));
        }
        for (const doc::RoomInfo& room : *storeyRooms) {
          bool inside = false;
          for (std::size_t i = 0, j = room.centre.size() - 1; i < room.centre.size(); j = i++) {
            const gp_Pnt& a = room.centre[i];
            const gp_Pnt& b = room.centre[j];
            if ((a.Y() > p.Y()) != (b.Y() > p.Y()) && p.X() < (b.X() - a.X()) * (p.Y() - a.Y()) / (b.Y() - a.Y()) + a.X()) inside = !inside;
          }
          if (inside) return true;
        }
        return false;
      };
      for (const doc::OpeningRow& r : doc::openingSchedule(document).rows) {
        const bool cut = !(symbols.z < r.bottom || symbols.z >= r.bottom + r.height);
        // lane drawfix2 (D-8): and the storey's openings over or under the cut (drawn in the hidden pen above)
        if (!drawn.count(r.host) || (!cut && (r.storeyZ() < beyond.storeyBottom - 1.0 || (r.bottom >= beyond.storeyTop - 1.0 && !past.count(r.host))))) continue;
        Item mark;
        mark.kind = Item::Kind::Text;
        mark.pen = Pen::Text;
        if (r.forStair || doc::bareOpening(r)) continue;  // lane detailrest2, lane plainplan1
        mark.points = {proj.uv(gp_Pnt(r.center.X(), r.center.Y(), symbols.z).Translated(gp_Vec(r.normal) * 300.0))};
        mark.text = r.mark;
        mark.height = 2.5;
        mark.hAlign = 1;
        mark.vAlign = 1;
        // docs/353: placed on the sheet, where it is clear of the lines and words there (a door's swing, an
        // undercut's arrow, a detector's symbol): an interior door's "WD1" sat on them.
        // Lane plandetail: the detail places them itself (PlanDetails.cpp), with its own dimensions.
        if (!doc::planDetail(spec)) {
          View::BracingMark named{mark.points.front(), mark.text, mark.height, true};
          named.target = proj.uv(gp_Pnt(r.center.X(), r.center.Y(), symbols.z));  // lane drawpolish1: in the opening
          named.area = true;
          // Lane plainplan1: right beside the opening on either side, a little along it, before it is looked for farther off on a
          // leader (the floor plans and the services').
          if (spec.bracingFloor.empty() && spec.framingPreset.empty() && !spec.insulation) {
            const double paper = spec.paperScale > 0 ? spec.paperScale : 100.0;
            const gp_Vec n3(r.normal);
            const gp_Pnt c(r.center.X(), r.center.Y(), symbols.z);
            const gp_Pnt2d mid = proj.uv(c), ahead = proj.uv(c.Translated(n3));
            const gp_Vec2d out(mid, ahead);
            if (out.Magnitude() > 1e-9) {
              const gp_Vec2d n2 = out.Normalized(), a2(-n2.Y(), n2.X());
              const double halfWide = 0.3 * mark.height * static_cast<double>(mark.text.size()) * paper, halfHigh = 0.5 * mark.height * paper;
              const double reach = std::abs(n2.X()) * halfWide + std::abs(n2.Y()) * halfHigh;
              const double spread = std::max(r.width / 2, 1.0 * paper);
              for (const double gap : {0.7, 1.4, 2.4})
                for (const double along : {0.0, 0.35, -0.35, 0.7, -0.7, 1.0, -1.0})
                  for (const double side : {1.0, -1.0}) {
                    // The opening's middle is on one face of the wall: the other face is its depth away.
                    const double off = (side > 0 ? 0.0 : r.depth) + gap * paper + reach;
                    named.others.push_back(mid.Translated(n2 * (side * off) + a2 * (along * spread)));
                  }
            }
          }
          view.bracingMarks.push_back(std::move(named));
        }
        // Lane draftfix (A-3): an outer wall's opening, for the floor plan's openings' tier (its edges along the wall).
        if (!r.inner && r.width > 0) {
          const gp_Vec along = gp_Vec(r.normal).Crossed(gp_Vec(0, 0, 1));
          if (along.Magnitude() > 1e-9) {
            const gp_Pnt c(r.center.X(), r.center.Y(), symbols.z);
            const gp_Vec half = along.Normalized() * (r.width / 2);
            const gp_Vec away = gp_Vec(r.normal) * (r.depth / 2 + 300.0);
            const bool ahead = inStoreyRoom(c.Translated(away)), behind = inStoreyRoom(c.Translated(-away));
            const bool known = ahead != behind;  // a room of the storey on one side only: that side is in
            const gp_Pnt2d mid = proj.uv(c), outer = proj.uv(c.Translated(gp_Vec(r.normal) * (known && ahead ? -1.0 : 1.0)));
            const gp_Vec2d out(mid, outer);
            if (out.Magnitude() > 1e-9)
              view.outerOpenings.push_back({proj.uv(c.Translated(-half)), proj.uv(c.Translated(half)), out.Normalized(), known});
          }
        }
      }
    }
  }
  // Lane drawfix2 (docs/453 D-9): a roof of a storey below seen from above (a 下屋): an arrow down its fall in the middle
  // of its outline and its pitch (寸勾配), as plans mark the roofs they look down on.
  if (spec.annotations && !lowerRoofs.empty()) {
    struct LowerSlope {
      double x, y;
      std::array<double, 2> fall;
      double pitch;
    };
    const std::vector<doc::RoofSlope> lowerSlopes = doc::roofReading(document).slopes;
    for (const doc::Object* roof : lowerRoofs) {
      const auto stored = roof->attributes.find("roof_spec");
      if (stored == roof->attributes.end()) continue;
      const auto j = nlohmann::json::parse(stored->second, nullptr, false);
      if (!j.is_object() || !j.contains("outline") || !j.at("outline").is_array() || j.at("outline").empty()) continue;
      const auto fall = j.value("fall", std::vector<double>{});
      const double pitch = j.value("pitch", 0.0);
      const bool oneFall = fall.size() >= 2 && std::hypot(fall[0], fall[1]) > 1e-9;  // a hip has none kept
      if (!(pitch > 0)) continue;
      // Lane houses3 (家 C-5): one arrow a slope, down its own fall, as the 屋根伏図 has them: a 下屋 round two sides had one,
      // by the fall kept for a roof of one slope, up the slope.
      std::vector<LowerSlope> slopes;
      for (const doc::RoofSlope& s : lowerSlopes) {
        const double steep = std::hypot(s.a, s.b);
        if (s.roof != roof->id || s.loops.empty() || s.loops.front().size() < 3 || steep < 0.005) continue;
        const auto& loop = s.loops.front();
        double twice = 0, mx = 0, my = 0;
        const gp_XY o = loop.front();
        for (std::size_t i = 0; i < loop.size(); ++i) {
          const gp_XY p = loop[i] - o, q = loop[(i + 1) % loop.size()] - o;
          const double k = p.X() * q.Y() - q.X() * p.Y();
          twice += k, mx += (p.X() + q.X()) * k, my += (p.Y() + q.Y()) * k;
        }
        if (std::abs(twice) < 2.0e5) continue;  // under 0.1 m2: no room for one
        slopes.push_back({o.X() + mx / (3 * twice), o.Y() + my / (3 * twice), {-s.a / steep, -s.b / steep}, std::round(steep * 1000.0) / 100.0});
      }
      if (slopes.empty() && oneFall) {
        double cx = 0, cy = 0;
        std::size_t count = 0;
        for (const auto& p : j.at("outline"))
          if (p.is_array() && p.size() >= 2 && p[0].is_number() && p[1].is_number()) cx += p[0].get<double>(), cy += p[1].get<double>(), ++count;
        if (!count) continue;
        slopes.push_back({cx / static_cast<double>(count), cy / static_cast<double>(count), {fall[0], fall[1]}, pitch});
      }
      for (const LowerSlope& one : slopes) {
      const double cx = one.x, cy = one.y, pitch = one.pitch;
      const std::array<double, 2> fall = one.fall;
      const double z = spec.frame.Location().Z(), paper = spec.paperScale > 0 ? spec.paperScale : 100.0;
      const gp_Vec2d down = [&] {
        const gp_Pnt2d a = proj.uv(gp_Pnt(cx, cy, z)), b = proj.uv(gp_Pnt(cx + fall[0], cy + fall[1], z));
        return gp_Vec2d(a, b).Normalized();
      }();
      const gp_Pnt2d mid = proj.uv(gp_Pnt(cx, cy, z));
      const double len = 6.0 * paper;
      const gp_Pnt2d tail = mid.Translated(-down * (len / 2)), tip = mid.Translated(down * (len / 2));
      view.items.push_back(line(Pen::Visible, tail, tip));
      for (const double turn : {0.45, -0.45}) view.items.push_back(line(Pen::Visible, tip, tip.Translated(down.Rotated(turn).Reversed() * (1.5 * paper))));
      char words[48];
      std::snprintf(words, sizeof words, "勾配 %g/10", std::round(pitch * 100) / 100);
      View::BracingMark pitchMark{tail.Translated(gp_Vec2d(-down.Y(), down.X()) * (2.0 * paper)), words, 2.5, true};
      pitchMark.target = mid;  // lane drawpolish1: on the arrow
      view.bracingMarks.push_back(std::move(pitchMark));
      }
    }
  }
  // Lane reviewfix1 (review10 §2 の 7): a 庇 on the storeys' plans: over the cut in dashes (the overhead lines of a plan) on the
  // storey under it, and as seen from above on the storey over it (it lies under that floor's depth of view). Its three
  // outer sides from the wall's face, as it was made.
  if (spec.annotations && spec.kind == ViewKind::Plan && std::abs(n.Z()) > 1 - 1e-9 && spec.framingPreset.empty() && spec.bracingFloor.empty() &&
      !spec.insulation && !spec.mep && !spec.electrical && !spec.memberLabels && spec.within.empty()) {
    const double cutZ = spec.frame.Location().Z();
    double nextFloor = 1e300, floorBelow = -1e300;
    const double floor = spec.wallsBelow;  // NaN: not a storey's plan of the set
    for (const doc::FloorLevel& l : document.settings().levels) {
      if (!doc::isFloorLevelName(l.name)) continue;
      if (l.elevation > cutZ) nextFloor = std::min(nextFloor, l.elevation);
      if (!std::isnan(floor) && l.elevation < floor - 1000.0) floorBelow = std::max(floorBelow, l.elevation);
    }
    int overhead = 0;
    for (const doc::Object& o : document.objects()) {
      const auto kind = o.attributes.find("kind");
      const auto kept = o.attributes.find("canopy");
      if (kind == o.attributes.end() || kind->second != "canopy" || kept == o.attributes.end() || o.shape.IsNull() || !document.isVisible(o.id)) continue;
      const Bnd_Box b = document.worldBounds(o);
      if (b.IsVoid()) continue;
      const double z0 = b.CornerMin().Z(), z1 = b.CornerMax().Z();
      const bool over = z0 > cutZ && z0 < nextFloor;
      const bool under = !std::isnan(floor) && floorBelow > -1e299 && z1 < floor && z0 > floorBelow;
      if (!over && !under) continue;
      const auto j = nlohmann::json::parse(kept->second, nullptr, false);
      if (!j.is_object()) continue;
      const auto face = j.value("face", std::vector<double>{}), out = j.value("out", std::vector<double>{});
      const double half = j.value("width", 0.0) / 2, depth = j.value("depth", 0.0);
      if (face.size() < 2 || out.size() < 2 || !(half > 0) || !(depth > 0)) continue;
      const gp_Trsf world = document.worldTransform(o);
      const auto at = [&](double along, double away) {
        return proj.uv(gp_Pnt(face[0] - out[1] * along + out[0] * away, face[1] + out[0] * along + out[1] * away, 0).Transformed(world));
      };
      Item edge;
      edge.kind = Item::Kind::Polyline;
      edge.pen = over ? Pen::Hidden : Pen::Visible;
      edge.points = {at(-half, 0), at(-half, depth), at(half, depth), at(half, 0)};
      view.items.push_back(std::move(edge));
      overhead += over;
    }
    if (overhead) view.calculationNotes.push_back("外壁の外の破線は上の庇の先。");
  }
  if ((sitePlan && !exterior) || (spec.kind == ViewKind::Plan && spec.framingPreset.empty() &&
                   !spec.memberLabels && spec.bracingFloor.empty() && !spec.insulation && spec.within.empty() &&
                   !spec.mep)) {  // lane sitefix2 (A-9); lane plainplan1: nor the application's services (the floor plan has them)
    const auto fire = doc::fireSpreadStudy(document, true, false);
    if (fire.configured && !fire.issue.empty()) view.calculationNotes.push_back(fire.issue);
    if (!fire.conditions.source.empty() && !plainSite) {  // lane siteplan1: the site plan's is on the table 「外壁・軒裏・開口部の延焼確認」
      view.calculationNotes.push_back("延焼ラインの基準線資料　" + fire.conditions.source);
      // Lane permitread3: 「例外と防火設備は別途照合」 named no paper to look at; the 配置図 is to show the 空地・水面・耐火構造の壁 that
      // 法第2条第6号's proviso takes out (規則第1条の3 表一（い）): none is taken out here, and it says so.
      view.calculationNotes.push_back("延焼ラインは登録した基準線からの範囲。" +
                                      std::string(sitePlan ? "防火上有効な公園・広場・川その他の空地・水面、耐火構造の壁、建物の角度による除外（法2条6号ただし書）は使っていない。" : "") +
                                      "外壁・軒裏の構造と防火設備は「外壁・軒裏・開口部の延焼確認」の表。");
    }
    if (sitePlan) detail::gatherSiteSources(view.calculationNotes);  // lane refcompare1
    int threshold = 0;
    if (!sitePlan) {
      for (const auto& floor : fire.floors) {
        if (floor.z >= spec.frame.Location().Z()) break;
        threshold = floor.metres;
      }
    }
    // docs/369: the words of the fire spread lines are placed where they are clear (a leader back to the line when
    // moved), as the other words of a drawing: on plans they were written over the 防 of fire doors, the detectors and
    // the walls, and on a site plan across a road's centre line.
    const auto addFireLabel = [&](gp_Pnt2d at, Pen pen, const char* label) {
      (void)pen;
      // lane drawpolish1: a leader to the line itself, not to the place beside it
      view.bracingMarks.push_back(View::BracingMark::led(at.Translated(gp_Vec2d(0, 0.9 * (spec.paperScale > 0 ? spec.paperScale : 100.0))), at, label, 2.5));
    };
    // Lane drawreview6 (例題G A-22: 「1階 3 m」 and 「2階以上 5 m」 on leaders along one upright line, each read as the other's): the two lines
    // are named at different places along them (`part` of the longest stretch).
    const auto addContour = [&](const TopoDS_Shape& shape, Pen pen, const char* label, double part) {
      if (shape.IsNull()) return;
      const auto start = view.items.size();
      addLocalEdges(shape.Moved(TopLoc_Location(proj.toLocal)), pen, deflection, view.items);
      if (plainSite) return;  // lane siteplan1: named on the line itself, when the drawing is finished (finishSitePlan)
      if (start == view.items.size() || (!sitePlan && !spec.annotations)) return;
      const Item* longest = nullptr;
      double length = 0;
      for (std::size_t i = start; i < view.items.size(); ++i) {
        const auto& item = view.items[i];
        if (item.kind != Item::Kind::Line || item.points.size() != 2) continue;
        const double current = item.points[0].Distance(item.points[1]);
        if (current > length) { length = current; longest = &item; }
      }
      gp_Pnt2d at;
      if (longest) {
        const auto& a = longest->points[0];
        const auto& b = longest->points[1];
        // (from its left, or lower, end whichever way it is drawn)
        const bool turned = std::abs(b.X() - a.X()) > 1.0 ? b.X() < a.X() : b.Y() < a.Y();
        const double t = turned ? 1.0 - part : part;
        at.SetCoord(a.X() + (b.X() - a.X()) * t, a.Y() + (b.Y() - a.Y()) * t);
      } else {
        const auto& item = view.items[start];
        if (!item.points.empty()) at = item.points.front();
        else if (item.kind == Item::Kind::Arc) {
          const double angle = item.start + item.sweep / 2;
          at = item.centre.Translated(gp_Vec2d(std::cos(angle), std::sin(angle)) * item.radius);
        } else return;
      }
      addFireLabel(at, pen, label);
    };
    if (sitePlan) {
      for (const auto& basis : fire.bases) {
        if (!basis.road) continue;
        const auto a = proj.uv(basis.visibleLine[0]), b = proj.uv(basis.visibleLine[1]);
        if (plainSite) {
          // Lane siteplan1: the road's own centre line is drawn from its width; the line given for the fire spread over it again
          // (a hand's breadth beside it, where the site's side is not quite the road's way) only when it is another line.
          const bool same = std::any_of(view.items.begin(), view.items.end(), [&](const Item& i) {
            if (i.kind != Item::Kind::Line || i.pen != Pen::Grid || i.points.size() != 2) return false;
            const gp_Vec2d d(i.points[0], i.points[1]);
            const gp_Pnt2d mid((a.XY() + b.XY()) / 2);
            return d.Magnitude() > 1.0 && std::abs(d.Normalized().Crossed(gp_Vec2d(i.points[0], mid))) < 500.0;
          });
          if (!same) view.items.push_back(line(Pen::Grid, a, b));
          continue;
        }
        view.items.push_back(line(Pen::Level, a, b));
        // docs/369: a quarter along: the road's width is written at the middle and its name three quarters along.
        addFireLabel(gp_Pnt2d(a.X() + (b.X() - a.X()) / 4, a.Y() + (b.Y() - a.Y()) / 4), Pen::Level, "道路中心線（延焼の基準）");
      }
    }
    if (sitePlan || threshold == 3) addContour(fire.limits3, Pen::FireLimit3, "延焼ライン 1階 3 m", sitePlan ? 0.35 : 0.5);
    if (sitePlan || threshold == 5) addContour(fire.limits5, Pen::FireLimit5, "延焼ライン 2階以上 5 m", sitePlan ? 0.65 : 0.5);
  }
  for (Item& c : cut) view.items.push_back(std::move(c));
  if (compartmentView && spec.kind == ViewKind::Plan && std::abs(n.Z()) > 1 - 1e-9) {
    const double z = spec.frame.Location().Z();
    for (const auto& entry : doc::fireCompartmentReview(document, true)) {
      if (!drawn.count(entry.host)) continue;
      if (entry.part == doc::FireCompartmentRow::Part::FloorOpening && !entry.marker.IsNull()) {
        Bnd_Box hole;
        BRepBndLib::Add(entry.marker, hole);
        if (hole.IsVoid()) continue;
        const auto hi = hole.CornerMax();
        if (hi.Z() > z + kOnPlane || hi.Z() < z - (spec.depth > 0 ? spec.depth : 1500.0)) continue;
        addLocalEdges(entry.marker.Moved(TopLoc_Location(proj.toLocal)), Pen::FireCompartment, deflection, compartmentLines);
        Bnd_Box projected;
        BRepBndLib::Add(entry.marker.Moved(TopLoc_Location(proj.toLocal)), projected);
        const auto topRight = projected.CornerMax();
        const auto left = projected.CornerMin();
        compartmentLabel(gp_Pnt2d((left.X() + topRight.X()) / 2, topRight.Y()), entry.boundary.mark + " / 床開口");
        continue;
      }
      if (!entry.wallOpening) continue;
      const auto& op = *entry.wallOpening;
      if (z < op.bottom || z >= op.bottom + op.height) continue;
      const gp_Vec across(-op.normal.Y() * op.width / 2, op.normal.X() * op.width / 2, 0);
      const gp_Pnt center = gp_Pnt(op.center.X(), op.center.Y(), z).Translated(gp_Vec(op.normal) * (-op.depth / 2));
      compartmentLines.push_back(line(Pen::FireCompartment, proj.uv(center.Translated(-across)), proj.uv(center.Translated(across))));
      compartmentLabel(proj.uv(center), entry.boundary.mark + " / " + entry.openingMark);
    }
  }
  if (!compartmentLines.empty()) {
    view.calculationNotes.push_back("二点鎖線（青緑） 防火区画の登録部材と開口部。仕様は防火区画・開口部確認表を参照。");
    for (auto& item : compartmentLines) view.items.push_back(std::move(item));
  }

  std::vector<detail::ColumnTag> columnTags;  // lane drawlabels
  // Lane sheeteyes2: the 床束 at the cut (within half a 大引 of it): an upright from the 大引 to the concrete under it.
  if (spec.kind == ViewKind::Section && spec.annotations) {
    struct Box {
      double x0, y0, z0, x1, y1, z1;
    };
    std::vector<Box> girders, concrete, posts;
    for (const doc::Object& o : document.objects()) {
      const auto kind = o.attributes.find("kind");
      if (kind == o.attributes.end() || o.shape.IsNull() || !document.isVisible(o.id)) continue;
      const bool girder = kind->second == "floor_girder", post = kind->second == "floor_post" && o.attributes.count("display_only"),
                 base = kind->second.rfind("foundation", 0) == 0 && !o.isContainer();
      if (!girder && !post && !base) continue;
      const Bnd_Box b = document.worldBounds(o);
      if (b.IsVoid()) continue;
      Box box;
      b.Get(box.x0, box.y0, box.z0, box.x1, box.y1, box.z1);
      (girder ? girders : post ? posts : concrete).push_back(box);
    }
    bool named = false;
    for (const Box& p : posts) {
      const gp_Pnt c((p.x0 + p.x1) / 2, (p.y0 + p.y1) / 2, (p.z0 + p.z1) / 2);
      if (std::abs(gp_Vec(spec.frame.Location(), c).Dot(n)) > 60.0) continue;
      const auto over = [&](const Box& b) { return c.X() > b.x0 - 1 && c.X() < b.x1 + 1 && c.Y() > b.y0 - 1 && c.Y() < b.y1 + 1; };
      double under = 1e300, base = -1e300;
      for (const Box& g : girders)
        if (over(g) && g.z0 > p.z0) under = std::min(under, g.z0);
      for (const Box& g : concrete)
        if (over(g) && g.z1 < c.Z() + 1.0) base = std::max(base, g.z1);
      if (under > 1e299 || base < -1e299 || under - base < 50.0) continue;
      const gp_Pnt2d low = proj.uv(gp_Pnt(c.X(), c.Y(), base)), high = proj.uv(gp_Pnt(c.X(), c.Y(), under));
      for (const double side : {-15.0, 15.0}) view.items.push_back(line(Pen::Visible, low.Translated(gp_Vec2d(side, 0)), high.Translated(gp_Vec2d(side, 0))));
      for (const gp_Pnt2d& end : {low, high}) view.items.push_back(line(Pen::Visible, end.Translated(gp_Vec2d(-45.0, 0)), end.Translated(gp_Vec2d(45.0, 0))));
      if (!named) view.calculationNotes.push_back("大引の下の縦の 2 本線は床束（位置と高さの記号。製品の形ではない）");
      named = true;
    }
  }
  // docs/208: the bracing walls of one storey of the wall calculation and its quarter division.
  if (spec.kind == ViewKind::Plan && !spec.bracingFloor.empty()) {
    const auto made = construction::checkWallQuantity(document);
    const nlohmann::json report = made ? nlohmann::json::parse(*made, nullptr, false) : nlohmann::json();
    const double z = spec.frame.Location().Z();
    const auto at = [&](const nlohmann::json& xy) {
      return proj.uv(gp_Pnt(xy.at(0).get<double>(), xy.at(1).get<double>(), z));
    };
    int walls = 0;
    const auto symbols = made ? construction::wallSymbols(*made) : std::map<std::string, std::string>();
    const double paperScale = spec.paperScale > 0 ? spec.paperScale : 100.0;
    // docs/333: the model's walls as the manual's 耐力壁図 draws them: 一般壁 a thin line along the middle of the wall,
    // 開口部 a double line (0.5 mm apart on paper each side); the bearing walls of the calculation thick, below.
    const auto below = detail::lowerStoreyWalls(document, spec);  // lane tablefix 1: a 下屋's walls reaching past this floor
    std::vector<std::pair<gp_Pnt2d, gp_Pnt2d>> leftOutWalls;  // lane houses6a: drawn dashed, below
    if (report.is_object() && !spec.columnJoints)
      for (const auto& w : report.value("walls", nlohmann::json::array()))
        if (w.value("floor", std::string()) == spec.bracingFloor && w.contains("start") && w.contains("end") &&
            w.value("status", std::string()) != "evaluated")
          leftOutWalls.emplace_back(at(w.at("start")), at(w.at("end")));
    for (const auto& run : doc::Modeler::wallLines(document, z)) {
      const doc::Object* wall = document.find(run.wall);
      if (!wall || !document.isVisible(run.wall) || below.count(run.wall)) continue;
      if (std::find(spec.excludeTags.begin(), spec.excludeTags.end(), wall->layer) != spec.excludeTags.end()) continue;
      if (!spec.tags.empty() && std::find(spec.tags.begin(), spec.tags.end(), wall->layer) == spec.tags.end()) continue;
      const gp_Pnt2d a = proj.uv(run.a), b = proj.uv(run.b);
      if (a.Distance(b) < 1.0) continue;
      if (!run.opening) {
        // Lane houses6a: not under a bearing wall left out of the wall quantity: its dashed line on this one read as solid.
        std::vector<std::pair<double, double>> dashed;
        const double length = a.Distance(b);
        const gp_Vec2d way = gp_Vec2d(a, b) / length;
        for (const auto& [p, q] : leftOutWalls) {
          const gp_Vec2d ap(a, p), aq(a, q);
          if (std::abs(ap.Crossed(way)) > 60.0 || std::abs(aq.Crossed(way)) > 60.0) continue;
          const double t0 = std::max(0.0, std::min(ap.Dot(way), aq.Dot(way))), t1 = std::min(length, std::max(ap.Dot(way), aq.Dot(way)));
          if (t1 - t0 > 1.0) dashed.emplace_back(t0, t1);
        }
        std::sort(dashed.begin(), dashed.end());
        dashed.emplace_back(length, length);
        double from = 0.0;
        for (const auto& [t0, t1] : dashed) {
          if (t0 - from > 1.0) {
            view.items.push_back(line(Pen::Visible, a.Translated(way * from), a.Translated(way * t0)));
            view.items.back().width = kGeneralWallWidth;  // lane drawsmall3: at 0.25 a partition on a grid line read as the grid line
          }
          from = std::max(from, t1);
        }
        view.symbols.insert("wall_general");
        continue;
      }
      gp_Vec2d across(a, b);
      across.Normalize();
      across = gp_Vec2d(-across.Y(), across.X()) * (0.8 * paperScale);  // lane structdraw (D-3): 0.5 read as one line
      view.items.push_back(line(Pen::Visible, a.Translated(across), b.Translated(across)));
      view.items.push_back(line(Pen::Visible, a.Translated(-across), b.Translated(-across)));
      view.symbols.insert("wall_opening");
    }
    // docs/333: the columns standing at the cut as small squares with their numbers (from the top row down, left
    // to right in each row), a through column's square ringed, as the manual's 耐力壁図 (柱 □n, 通し柱 ◎n).
    {
      struct Column {
        gp_Pnt2d at;
        bool through;
        int rank;  // lane drawlabels: which keeps its number on it when two stand close (through, column, 窓柱・戸の柱)
      };
      std::vector<Column> columns;
      for (const doc::Object& o : document.objects()) {
        const auto kind = o.attributes.find("kind");
        if (kind == o.attributes.end() || (kind->second != "column" && kind->second != "through_column") || o.shape.IsNull() ||
            !document.isVisible(o.id))
          continue;
        if (std::find(spec.excludeTags.begin(), spec.excludeTags.end(), o.layer) != spec.excludeTags.end()) continue;
        if (!spec.tags.empty() && std::find(spec.tags.begin(), spec.tags.end(), o.layer) == spec.tags.end()) continue;
        const Bnd_Box box = construction::lineBounds(document, o);  // lane outerface1: numbered as the N values number them
        if (box.IsVoid()) continue;
        double x0, y0, z0, x1, y1, z1;
        box.Get(x0, y0, z0, x1, y1, z1);
        if (z < z0 || z > z1) continue;
        const bool through = kind->second == "through_column";
        columns.push_back({proj.uv(gp_Pnt((x0 + x1) / 2, (y0 + y1) / 2, z)), through,
                           through ? 0 : o.attributes.count("opening_post") ? 2 : 1});
      }
      std::sort(columns.begin(), columns.end(), [](const Column& l, const Column& r) {
        const long long ly = std::llround(l.at.Y()), ry = std::llround(r.at.Y());
        return ly != ry ? ly > ry : l.at.X() < r.at.X();
      });
      // docs/360: the 柱頭柱脚金物算定平面図: each numbered column's joint from the N value calculation, beside it
      // (placed clear on the sheet, a leader back to it), as the MLIT manual's 柱頭柱脚金物算定平面図 (10-2..10-4).
      if (spec.columnJoints) {
        const auto made = construction::columnNValues(document);
        const nlohmann::json n = made ? nlohmann::json::parse(*made, nullptr, false) : nlohmann::json();
        int written = 0;
        std::set<std::string> used;  // lane structdraw (A-8): the marks written, for their rows
        bool holdDowns = false;
        int installedWritten = 0, installedShort = 0;  // lane fix3
        bool apart = false;  // lane plainframe1: a column whose head and foot differ
        std::vector<std::string> entries;
        for (const auto& c : n.is_object() ? n.value("columns", nlohmann::json::array()) : nlohmann::json::array()) {
          if (c.value("floor_id", std::string()) != spec.bracingFloor || !c.contains("at")) continue;
          const gp_Pnt2d at = proj.uv(gp_Pnt(c.at("at").at(0).get<double>(), c.at("at").at(1).get<double>(), z));
          std::string text;
          if (c.value("status", std::string()) != "evaluated") {
            text = "未定";
          } else {
            const std::string head = c.value("head", std::string()), foot = c.value("foot", std::string());
            used.insert(head), used.insert(foot);
            // Lane structdraw (A-8): a column taking an 引き寄せ金物 (へ)〜(ぬ) at its head or foot: a thick square round it.
            const auto hd = [](const std::string& m) {
              for (const char* k : {"(へ)", "(と)", "(ち)", "(り)", "(ぬ)"})
                if (m == k) return true;
              return false;
            };
            if (hd(head) || hd(foot)) {
              const double h = 1.7 * paperScale;
              Item square;
              square.kind = Item::Kind::Polyline;
              square.pen = Pen::Cut;
              square.closed = true;
              square.points = {at.Translated(gp_Vec2d(-h, -h)), at.Translated(gp_Vec2d(h, -h)), at.Translated(gp_Vec2d(h, h)),
                               at.Translated(gp_Vec2d(-h, h))};
              view.items.push_back(std::move(square));
              holdDowns = true;
            }
            const bool headThrough = head.find("通し柱") != std::string::npos, footThrough = foot.find("通し柱") != std::string::npos;
            text = headThrough ? "脚" + foot : footThrough ? "頭" + head : head == foot ? head : head + "／" + foot;  // lane plainframe1
            apart = apart || (!headThrough && !footThrough && head != foot);
            // Lane fix3 (docs/lanes/fix3.md): the 金物 entered at the ends (set_column_joints, the properties panel) beside
            // the method needed: 「付」 and what is put, NG at an end lower than needed (a thick triangle by the column).
            const nlohmann::json put = c.value("installed", nlohmann::json::object());
            bool entered = false;
            for (const auto& [e, v] : put.items()) entered = entered || v.is_string();
            if (entered) {
              const auto rank = [](const std::string& mark) {
                const auto& methods = construction::jointMethods();
                for (std::size_t k = 0; k < methods.size(); ++k)
                  if (methods[k].mark == mark) return static_cast<int>(k);
                return -1;
              };
              std::string have, bad;
              for (const char* e : {"head", "foot"}) {
                if (!put.contains(e)) continue;
                const std::string part = std::string(e) == "head" ? "柱頭" : "柱脚";
                const std::string mark = put.at(e).is_string() ? put.at(e).get<std::string>() : std::string("未入力");
                have += (have.empty() ? "" : "・") + (put.size() > 1 ? part : std::string()) + mark;
                if (put.at(e).is_string() && rank(mark) < rank(c.value(e, std::string()))) bad += (bad.empty() ? "" : "・") + part;
              }
              entries.push_back(have);  // lane plainframe1: the 柱頭柱脚金物算定表 has what is put, not the plan
              if (!bad.empty()) {
                text += " NG";
                const double h = 2.2 * paperScale;
                Item triangle;
                triangle.kind = Item::Kind::Polyline;
                triangle.pen = Pen::Cut;
                triangle.closed = true;
                triangle.points = {at.Translated(gp_Vec2d(-h, -0.6 * h)), at.Translated(gp_Vec2d(h, -0.6 * h)), at.Translated(gp_Vec2d(0, 1.1 * h))};
                view.items.push_back(std::move(triangle));
                ++installedShort;
              }
              ++installedWritten;
            }
          }
          view.bracingMarks.push_back(View::BracingMark::led(gp_Pnt2d(at.X() - 1.5 * paperScale, at.Y() + 2.0 * paperScale), at, text, 2.5));  // lane drawcheck: 2.5 mm (was 2.0)
          ++written;
        }
        // Lane plainframe1: the marks' rows are the legend's (the metals' table), on the same paper.
        if (written == 0) view.calculationNotes.push_back("N値計算の結果がありません（柱頭柱脚金物算定表を参照）");
        if (apart) view.calculationNotes.push_back("「／」の前は柱頭、後は柱脚の接合方法。");
        // Lane housefix2: the numbered columns with no letter beside them: how they are joined.
        if (const std::string others = doc::otherColumnNote(document, spec.bracingFloor); !others.empty()) view.calculationNotes.push_back(others);
        if (installedWritten > 0)  // lane fix3
          view.leftOutWords.push_back("［付…］：その柱の端に付けた金物の接合方法（入れた記号）は柱頭柱脚金物算定表。" +
                                      (installedShort > 0 ? "太い△と NG：要る接合方法より低い端（" + std::to_string(installedShort) + " 本）。"
                                                          : std::string("要る接合方法より低い端はありません。")));
        if (installedShort > 0) view.calculationNotes.push_back("太い△と NG：要る接合方法より低い金物が付いている端。");
        // Lane structdraw (A-8): what each mark on this plan is (the table 表三 as the N value calculation uses it).
        double below = -1e300;
        std::string legend;
        for (const auto& j : construction::jointMethods()) {
          if (used.count(j.mark)) {
            char range[64];
            if (below < -1e299) std::snprintf(range, sizeof range, "N≦%g", j.upTo);
            else std::snprintf(range, sizeof range, "%g＜N≦%g", below, j.upTo);
            std::string r = range;
            const auto order = static_cast<char>('a' + (&j - construction::jointMethods().data()));
            view.symbols.insert(std::string("mark_row|") + order + "|" + j.mark + "|" + j.abbreviation + "　" + r);  // lane plainframe1
            legend = j.mark;
          }
          below = j.upTo;
        }
        if (holdDowns) view.calculationNotes.push_back("太い□の柱：引き寄せ金物（（へ）〜（ぬ））の要る柱。");
      }
      // Lane drawlabels (docs/454 §3): the numbers are written once the drawing is finished (DrawingColumnTags.cpp):
      // two close columns' squares were written on each other, and over the ring of a through column beside them.
      for (std::size_t i = 0; i < columns.size(); ++i)
        columnTags.push_back({columns[i].at, std::to_string(i + 1), columns[i].through, columns[i].rank});
    }
    // Lane sitefix3 (C-4): the construction set's 柱頭柱脚金物算定平面図 has the joints' marks alone (the letters, the areas and
    // the 四分割's values are the 耐力壁配置図's): mixed in one row, which mark was which post's could not be followed.
    // Lane plainframe1: of every set. The 四分割's values are on a figure of their own (spec.quarterParts).
    const bool jointsOnly = spec.columnJoints;
    if (report.is_object()) {
      // Lane hdraw (例題H の最後の比べ #2): a 耐力壁 and a 準耐力壁等 on the same interval (熊本の作成例 0-10's A and a on one
      // frame) take one mark, "A・a": two marks there stepped each other off the frame, out of the building.
      const auto sameInterval = [](const nlohmann::json& l, const nlohmann::json& r) {
        const auto near = [](const nlohmann::json& p, const nlohmann::json& q) {
          return std::abs(p.at(0).get<double>() - q.at(0).get<double>()) < 1 && std::abs(p.at(1).get<double>() - q.at(1).get<double>()) < 1;
        };
        return (near(l.at("start"), r.at("start")) && near(l.at("end"), r.at("end"))) ||
               (near(l.at("start"), r.at("end")) && near(l.at("end"), r.at("start")));
      };
      const auto drawnHere = [&](const nlohmann::json& w) {
        return w.value("floor", std::string()) == spec.bracingFloor && w.contains("start") && w.contains("end");
      };
      const auto symbolOf = [&](const nlohmann::json& w) {
        const std::string key = construction::wallSymbolKey(report, w);
        return symbols.count(key) ? symbols.at(key) : w.value("spec", std::string());
      };
      const auto& allWalls = report.value("walls", nlohmann::json::array());
      std::set<std::string> wallRows;  // lane plainframe1
      for (const auto& w : allWalls) {
        if (!drawnHere(w)) continue;
        const gp_Pnt2d a = at(w.at("start")), b = at(w.at("end"));
        Item line;
        line.kind = Item::Kind::Line;
        line.pen = w.value("status", std::string()) == "evaluated" ? Pen::Cut : Pen::Hidden;
        if (line.pen == Pen::Cut) line.width = kBearingWallWidth;
        line.points = {a, b};
        if (line.pen == Pen::Hidden && a.Distance(b) > 1.0) {
          // Lane houses6a: both faces dashed, 0.8 mm off as an opening's: one dashed line on the grid line was not seen at all.
          gp_Vec2d across(a, b);
          across.Normalize();
          across = gp_Vec2d(-across.Y(), across.X()) * (0.8 * paperScale);
          for (const gp_Vec2d& off : {across, across.Reversed()}) {
            line.points = {a.Translated(off), b.Translated(off)};
            view.items.push_back(line);
          }
          line.points = {a, b};
        } else
          view.items.push_back(line);
        // docs/332: the wall symbol (壁記号) of its specification beside the wall, on the side away from the brace
        // marks (docs/331); the specifications, ratios and lengths are in the tables 耐力壁仕様一覧 / 存在壁量の算定.
        const bool semiWall = w.value("kind", std::string()) == "semi";
        std::string label = symbolOf(w);
        bool folded = false;  // a 準耐力壁等 whose letter is on its 耐力壁's mark
        for (const auto& o : allWalls) {
          if (&o == &w || !drawnHere(o) || (o.value("kind", std::string()) == "semi") == semiWall || !sameInterval(w, o)) continue;
          if (semiWall) folded = true;
          else if (const std::string small = symbolOf(o); label.find(small) == std::string::npos) label += "・" + small;
        }
        gp_Vec2d wallDir(a, b);
        gp_Pnt2d at((a.X() + b.X()) / 2, (a.Y() + b.Y()) / 2);
        const gp_Pnt2d onWall = at;  // lane drawpolish1
        std::vector<gp_Pnt2d> others, along;  // lane sheeteyes2; drawreview6
        if (wallDir.Magnitude() > 1.0) {
          wallDir.Normalize();
          if (wallDir.X() < -1e-9 || (std::abs(wallDir.X()) <= 1e-9 && wallDir.Y() < 0)) wallDir.Reverse();
          const gp_Vec2d off = gp_Vec2d(wallDir.Y(), -wallDir.X()) * (100.0 + 2.5 * paperScale);
          at.Translate(off);
          // Lane sheeteyes2 (例題E の A-64〜67): with its place taken the letter went round about, to a window's side: first the
          // rest of its own wall, on either side of it, near and a little further off.
          const double half = std::max(0.0, a.Distance(b) / 2 - 1.5 * paperScale);
          for (const double t : {0.5, -0.5, 0.85, -0.85}) along.push_back(onWall.Translated(wallDir * (half * t)));  // lane drawreview6
          for (const double away : {1.0, 1.6})
            for (const double side : {1.0, -1.0})
              for (const double t : {0.0, 0.35, -0.35, 0.7, -0.7, 1.0, -1.0})
                others.push_back(onWall.Translated(wallDir * (half * t)).Translated(off * (side * away)));
        }
        if (!jointsOnly && w.value("status", std::string()) == "evaluated") {  // lane plainframe1: what the letter is, with its ratio, in the legend
          const std::string kind = w.value("spec", std::string());
          const nlohmann::json entries = report.contains("table_snapshot") && report.at("table_snapshot").is_object()
                                             ? report.at("table_snapshot").value("entries", nlohmann::json::object()) : nlohmann::json::object();
          const nlohmann::json entry = entries.contains(kind) ? entries.at(kind) : nlohmann::json::object();
          const nlohmann::json ratio = !semiWall && entry.contains("ratio") ? entry.at("ratio") : w.contains("ratio") ? w.at("ratio") : nlohmann::json();
          char times[32] = "";
          if (ratio.is_number()) std::snprintf(times, sizeof times, "　倍率 %g", std::floor(ratio.get<double>() * 100 + 1e-6) / 100);
          if (const std::string letter = symbolOf(w); wallRows.insert(letter).second)
            view.symbols.insert("mark_row|" + letter + "|" + letter + "|" + (semiWall ? std::string("準耐力壁等") : entry.value("name", kind)) + times);
        }
        if (!folded && !jointsOnly) {
          view.bracingMarks.push_back(View::BracingMark::led(at, onWall, label, 2.5));
          view.bracingMarks.back().others = std::move(others);
          view.bracingMarks.back().alongIt = std::move(along);
        }
        // docs/397 (A1-8): a 準耐力壁等 (告示1100号 別表第十) drawn apart from the 耐力壁: its thick line with short ticks
        // across every 3 mm on paper.
        const bool semi = w.value("kind", std::string()) == "semi";
        if (semi && line.pen == Pen::Cut && wallDir.Magnitude() > 1e-9) {
          const gp_Vec2d across(-wallDir.Y(), wallDir.X());
          const double step = 3.0 * paperScale, tick = 0.8 * paperScale, length = a.Distance(b);
          const gp_Vec2d along = gp_Vec2d(a, b) / length;
          for (double t = step / 2; t < length; t += step) {
            const gp_Pnt2d p = a.Translated(along * t);
            Item mark;
            mark.kind = Item::Kind::Line;
            mark.pen = Pen::Visible;
            mark.points = {p.Translated(across * tick), p.Translated(across * -tick)};
            view.items.push_back(std::move(mark));
          }
          view.symbols.insert("semi_bearing_wall");
        } else if (line.pen == Pen::Cut) {
          view.symbols.insert("bearing_wall");  // docs/333
        }
        ++walls;
      }
      for (const auto& row : report.value("quarter_balance", nlohmann::json::array())) {
        if (!spec.quarterParts || jointsOnly || row.value("floor", std::string()) != spec.bracingFloor) continue;
        // docs/349: the side parts of a row together span the plan; each note points at the middle of its part's
        // outer edge (the building's side), not its centre, so its leader stays short and off the plan.
        double bx0 = 1e300, by0 = 1e300, bx1 = -1e300, by1 = -1e300;
        for (const auto& strip : row.value("strips", nlohmann::json::array())) {
          if (!strip.contains("rect")) continue;
          const auto& r = strip.at("rect");
          bx0 = std::min(bx0, r.at(0).at(0).get<double>());
          by0 = std::min(by0, r.at(0).at(1).get<double>());
          bx1 = std::max(bx1, r.at(1).at(0).get<double>());
          by1 = std::max(by1, r.at(1).at(1).get<double>());
        }
        for (const auto& strip : row.value("strips", nlohmann::json::array())) {
          if (!strip.contains("rect")) continue;
          const auto& r = strip.at("rect");
          const double x0 = r.at(0).at(0).get<double>(), y0 = r.at(0).at(1).get<double>(), x1 = r.at(1).at(0).get<double>(), y1 = r.at(1).at(1).get<double>();
          double ax = (x0 + x1) / 2, ay = (y0 + y1) / 2;
          const auto near = [](double p, double q) { return std::abs(p - q) < 1.0; };
          if (near(y0, by0) && !near(y1, by1)) ay = y0;
          else if (near(y1, by1) && !near(y0, by0)) ay = y1;
          else if (near(x0, bx0) && !near(x1, bx1)) ax = x0;
          else if (near(x1, bx1) && !near(x0, bx0)) ax = x1;
          Item box;
          box.kind = Item::Kind::Polyline;
          box.pen = Pen::Hidden;
          box.closed = true;
          box.points = {proj.uv(gp_Pnt(x0, y0, z)), proj.uv(gp_Pnt(x1, y0, z)), proj.uv(gp_Pnt(x1, y1, z)), proj.uv(gp_Pnt(x0, y1, z))};
          view.items.push_back(box);
          // docs/393: a side part with no value to work out its need (a 下屋 without the single-storey value) has a null
          // need: said so (value() of a null threw and the drawing set failed).
          const auto metresOf = [&](const char* key) -> std::string {
            if (!strip.contains(key) || !strip.at(key).is_number()) return "未評価";
            char v[32];
            std::snprintf(v, sizeof v, "%.2fm", strip.at(key).get<double>());
            return v;
          };
          // Lane review10: which of the direction's two side parts (they had one name: 「X 側端」 twice).
          // Lane structdraw (A-8): its result by it (存在 ≧ 必要: 充足), 2.5 mm as the other words.
          std::string words = row.value("direction", std::string()) + " " +
                              doc::stripSideWord(document, row.value("direction", std::string()), strip.value("side", std::string())) +
                              "の側端 必要" + metresOf("required_m") + " 存在" + metresOf("existing_m");
          if (strip.contains("required_m") && strip.at("required_m").is_number() && strip.contains("existing_m") &&
              strip.at("existing_m").is_number())
            words += construction::wallRowToConfirm(row) ? "　要確認"  // lane wallpart1: a wall left out may turn it either way
                     : strip.at("existing_m").get<double>() + 1e-9 >= strip.at("required_m").get<double>() ? "　充足" : "　不足";
          view.bracingMarks.push_back({proj.uv(gp_Pnt(ax, ay, z)), words, 2.5});  // lane drawcheck: 2.5 mm (was 2.0)
          // docs/lanes/struct2 (A1-9): the ground of the side part's floor area (its 区画 and the formula) and of its need.
          if (strip.contains("area_basis"))
            view.calculationNotes.push_back("四分割 " + row.value("direction", std::string()) + " " +
                                            doc::stripSideWord(document, row.value("direction", std::string()), strip.value("side", std::string())) + "の側端部分：床面積 " +
                                            strip.at("area_basis").get<std::string>() + "　必要 " +
                                            strip.value("required_basis", std::string("未評価")) +
                                            (strip.value("upper_floor", std::string()) == "none" && strip.contains("lw_basis")
                                                 ? "（下屋：平屋としての値。根拠は四分割の表）"
                                                 : std::string()));
        }
      }
    }
    if (walls == 0) view.leftOutWords.push_back("この階の耐力壁は、壁量の計算の入力にありません");
    if (!leftOutWalls.empty()) view.calculationNotes.push_back("破線：壁量に入れていない壁。");
    if (spec.quarterParts) view.calculationNotes.push_back("破線の枠：四分割の側端部分。");
    // Lane wallpart1 (docs/406 その 33): the walls left out, by name, on the storey's own sheet.
    if (const std::string left = construction::leftOutNote(report, spec.bracingFloor); !left.empty()) view.calculationNotes.push_back(left);
    if (!jointsOnly)  // lane outerface1: the 面材 standing off their timbers
      if (const std::string off = construction::panelContactNote(report, spec.bracingFloor, "", true); !off.empty()) view.calculationNotes.push_back(off);
    if (!jointsOnly)  // lane gable1: the single braces that all lean one way
      for (const auto& row : report.value("brace_notices", nlohmann::json::array()))
        if (row.value("floor", std::string()) == spec.bracingFloor) view.calculationNotes.push_back(row.value("sheet_text", std::string()));  // (its reason and proposal made the drawing smaller: the check has them)
  }

  // docs/247: the words in the insulation ranges, placed after the room tags (so they keep clear of them).
  struct RangeLabel {
    double u0, v0, u1, v1;
    std::string text;
  };
  std::vector<RangeLabel> rangeLabels;
  std::vector<Item> crossLines;  // the ranges' crosses, drawn after the words (kept clear of them)
  // docs/216: the insulation of the walls the plan cuts (a zigzag along the middle of each), with a
  // legend; the floors' and roofs' insulation listed (not drawn on a plan).
  if (spec.kind == ViewKind::Plan && spec.insulation) {
    const double z = spec.frame.Location().Z();
    std::map<std::string, std::set<doc::ObjectId>> walls;
    std::set<std::string> places;
    const auto below = detail::lowerStoreyWalls(document, spec);  // lane tablefix 1: counted on their own storey's sheet
    for (const auto& run : doc::Modeler::insulationRuns(document, z)) {
      if (below.count(run.wall)) continue;
      auto zigzag = insulationZigzag(proj.uv(run.a), proj.uv(run.b), run.thickness, spec.paperScale, run.text);
      if (zigzag.empty()) continue;
      for (Item& i : zigzag) view.items.push_back(std::move(i));
      insulationPieces.push_back({proj.uv(run.a), proj.uv(run.b), run.wall});  // A6-2
      walls[run.text].insert(run.wall);
      places.insert(run.place == "core" ? "core/壁" : run.place);
    }
    // docs/221, docs/222: the insulated floor of this storey and the roof seen from it, as ranges the
    // way the examples for 省エネ drawings show them: the outline and a cross (×) over it, thin, with
    // the part and the insulation written inside (the roof's a little above the middle).
    std::map<std::string, std::map<std::string, int>> areas;  // part -> insulation -> count
    for (const auto& area : doc::Modeler::insulationAreas(document, z)) {
      const std::size_t from = view.items.size();
      addLocalEdges(area.outline.Moved(TopLoc_Location(proj.toLocal)), Pen::Visible, deflection, view.items);
      if (view.items.size() == from) continue;
      double u0 = 1e300, v0 = 1e300, u1 = -1e300, v1 = -1e300;
      for (std::size_t k = from; k < view.items.size(); ++k)
        for (const gp_Pnt2d& p : view.items[k].points) {
          u0 = std::min(u0, p.X());
          v0 = std::min(v0, p.Y());
          u1 = std::max(u1, p.X());
          v1 = std::max(v1, p.Y());
        }
      if (u0 > u1) continue;
      // The cross: the diagonals of the range's box, kept where they lie in the range.
      if (!area.region.IsNull()) {
        const Bnd_Box box = geom::exactBounds(area.region);
        if (!box.IsVoid()) {
          const gp_Pnt lo = box.CornerMin(), hi = box.CornerMax();
          const double zm = (lo.Z() + hi.Z()) / 2;
          const gp_Pnt corners[2][2] = {{gp_Pnt(lo.X(), lo.Y(), zm), gp_Pnt(hi.X(), hi.Y(), zm)},
                                        {gp_Pnt(lo.X(), hi.Y(), zm), gp_Pnt(hi.X(), lo.Y(), zm)}};
          for (const auto& d : corners) {
            if (d[0].Distance(d[1]) < 1.0) continue;
            BRepBuilderAPI_MakeEdge diagonal(d[0], d[1]);
            if (!diagonal.IsDone()) continue;
            KeptArguments<BRepAlgoAPI_Common> inside(diagonal.Edge(), area.region);
            if (!inside.IsDone()) continue;
            // Lane housefix2: the floor's cross and the ceiling's lay on one another in one line: the ones overhead are dashed,
            // each with its row in the legend.
            const std::size_t first = crossLines.size();
            addLocalEdges(inside.Shape().Moved(TopLoc_Location(proj.toLocal)), Pen::Visible, deflection, crossLines);
            for (std::size_t k = first; k < crossLines.size(); ++k) {
              if (area.part != "床") crossLines[k].dash = 3;
              crossLines[k].legend = area.part + "断熱の範囲（×印）";
            }
          }
        }
      }
      // docs/247: the part only ("床断熱"): the insulation is in the legend. The whole text was wider
      // than a house at 1:100 and lay on the room tags and the cross (the sheet check found it).
      rangeLabels.push_back({u0, v0, u1, v1, area.part + "断熱"});
      ++areas[area.part][area.text];
    }
    if (areas.count("屋根")) {  // lane permitread2 (例題H: the × over an open porch under the house's own roof, the section's range stopping at the wall)
      std::string porches;
      for (const doc::PorchInfo& p : doc::porchesIn(document)) {
        // Under the house's own roof: found over it, or its recess (寄り付き型); no storey between (a floor or a room over it).
        if (p.roof.empty() && (p.spec.type != "recessed" || !p.canopy.empty())) continue;
        const gp_Pnt middle = p.face.Translated(gp_Vec(p.along) * ((p.u0 + p.u1) / 2) + gp_Vec(p.out) * ((p.v0 + p.v1) / 2));
        const auto storeyOver = [&](const doc::Object& o) {
          const auto k = o.attributes.find("kind");
          if (k == o.attributes.end() || (k->second != "slab" && k->second != "room")) return false;
          const Bnd_Box box = document.worldBounds(o);
          return !box.IsVoid() && box.CornerMin().Z() > p.topZ + 1500 && middle.X() > box.CornerMin().X() && middle.X() < box.CornerMax().X() &&
                 middle.Y() > box.CornerMin().Y() && middle.Y() < box.CornerMax().Y();
        };
        if (std::any_of(document.objects().begin(), document.objects().end(), storeyOver)) continue;
        const gp_Pnt2d at = proj.uv(middle);
        if (std::any_of(rangeLabels.begin(), rangeLabels.end(), [&](const RangeLabel& r) {
              return r.text == "屋根断熱" && at.X() > r.u0 && at.X() < r.u1 && at.Y() > r.v0 && at.Y() < r.v1;
            }))
          porches += (porches.empty() ? "「" : "」「") + p.name;
      }
      if (!porches.empty())
        view.calculationNotes.push_back("屋根の×印は屋根の形の範囲です。屋外の" + porches + "」の上は、断熱の範囲に入りません（断熱ラインは外壁まで。断面の断熱範囲図）。");
    }
    if (!walls.empty()) {  // lane sheeteyes2 (例題E・F・G)
      double floor = -1e300;
      for (const doc::FloorLevel& l : document.settings().levels)
        if (doc::isFloorLevelName(l.name) && l.elevation <= z + 1.0) floor = std::max(floor, l.elevation);
      if (floor > -1e299)
        if (std::string bays = doc::bayWindowInsulationNote(document, floor, true); !bays.empty()) view.calculationNotes.push_back(std::move(bays));
    }
    // Lane doma (docs/lanes/doma.md): the earth floors of this storey as ranges too: the outline and 土間床等 in it (the
    // floor's insulation range stops at it: the floor is opened there). Where the foundation's stems carry insulation
    // for the earth floors only (基礎断熱 of the 土間床等: envelope_inputs foundation scope earth), the 断熱ライン goes round
    // the earth floor along its stems.
    // Lane energyfix: 基礎断熱 on the storey over the foundation, whatever its scope: said with its insulation (a house
    // insulated at its whole foundation read 「入力がありません」).
    const std::string stemInsulation = [&]() -> std::string {
      double top = -1e300;
      for (const doc::FoundationStemInsulation& s : doc::foundationStemInsulation(document))
        if (const doc::Object* o = document.find(s.id); o && !s.text.empty() && !o->shape.IsNull())
          if (const Bnd_Box b = document.worldBounds(*o); !b.IsVoid()) top = std::max(top, b.CornerMax().Z());
      return top < z && z - top < 3000.0 ? doc::foundationInsulationText(document) : std::string();
    }();
    if (!stemInsulation.empty()) view.calculationNotes.push_back("基礎断熱：基礎の立上りの断熱　" + stemInsulation);
    {
      const auto earths = earthFloorsOnPlan(document, spec, proj);
      bool stemsInsulated = false;
      if (!earths.empty()) {
        const doc::EnvelopeInputs envelope = doc::envelopeInputs(document);
        const doc::Object* stem = envelope.foundation.any ? document.find(envelope.foundation.stem) : nullptr;
        stemsInsulated = stem && envelope.foundation.scope == "earth" && !doc::Modeler::insulationText(*stem).empty();
      }
      for (const EarthFloorOnPlan& e : earths) {
        Item outline;
        outline.kind = Item::Kind::Polyline;
        outline.pen = Pen::Visible;
        outline.closed = true;
        outline.points = e.outline;
        double u0 = 1e300, v0 = 1e300, u1 = -1e300, v1 = -1e300;
        for (const gp_Pnt2d& p : e.outline) {
          u0 = std::min(u0, p.X());
          v0 = std::min(v0, p.Y());
          u1 = std::max(u1, p.X());
          v1 = std::max(v1, p.Y());
        }
        view.items.push_back(std::move(outline));
        rangeLabels.push_back({u0, v0, u1, v1, "土間床等"});
        if (stemsInsulated)
          for (std::size_t k = 0; k < e.outline.size(); ++k)
            insulationPieces.push_back({e.outline[k], e.outline[(k + 1) % e.outline.size()], e.shape.room});
        view.calculationNotes.push_back("土間床等の範囲：「" + e.shape.name + "」の土間（" + earthFloorLevelText(e.shape.floorOffset) + "）。" +
                                        (stemsInsulated ? "周りの基礎の立上りに断熱（基礎断熱）"
                                         : !stemInsulation.empty() ? "建物の基礎断熱（外周の基礎の立上り）の内側"
                                                        : "周りの基礎の立上りの断熱は入力がありません（基礎の立上りに断熱を入れると、断熱ラインが土間を回ります）"));
      }
    }
    if (walls.empty()) view.calculationNotes.push_back("この階で切る壁に、断熱の入力はありません");
    for (const auto& [text, ids] : walls)
      view.calculationNotes.push_back("波線：壁の断熱　" + text + "（" + std::to_string(ids.size()) + " 枚）");
    for (const char* part : {"床", "天井", "桁上", "屋根"}) {  // docs/236: ceilings; docs/lanes/rooflayers.md: 桁上断熱
      const auto it = areas.find(part);
      if (it == areas.end()) continue;
      const std::string name = std::string(part) == "床"     ? "この階の床"
                               : std::string(part) == "天井" ? "この階の天井"
                               : std::string(part) == "桁上" ? "この階の桁上"
                                                             : "屋根";
      for (const auto& [text, count] : it->second)
        view.calculationNotes.push_back("×印の範囲：" + name + "の断熱　" + text + "（" + std::to_string(count) + " 個）");
    }
    for (std::string& note : insulationPlaceNotes(places)) view.calculationNotes.push_back(std::move(note));
  }
  if (!bathsCut.empty())  // lane wronganswer1
    if (std::string words = doc::bathFloorWords(document, true); !words.empty()) view.calculationNotes.push_back(std::move(words));
  for (const auto& [name, framed] : bathsCut)  // lane housefix1 (docs/lanes/houses2.md §6 2)
    view.calculationNotes.push_back("「" + name + "」の下は、" + (framed ? "ユニットバスが基礎に載るので" : "床組が無いので") +
                                    "、床の板と床の断熱を描いていません（浴室の下の断熱の取り方は確かめていません）" +
                                    (framed ? "。要確認：架構に大引・根太などが残っています（架構を作り直すと抜けます）" : ""));
  // docs/217: the legend of a section's insulation marks.
  // docs/467 §5 (例題H A-10・A-11・A-16): and on a plain section and the 矩計図 as a band at its true thickness, as the
  // foundation's own section draws it (they had none, and the 矩計図's leader named the concrete).
  if (spec.kind == ViewKind::Section && (spec.insulation || !cutStems.empty())) {
    // Lane energyfix: 基礎断熱: a mark on the face of the outermost stems cut (inside unless given outside), as the
    // foundation's own section draws the band.
    if (!cutStems.empty() && !detail::frameElevation(spec)) {  // lane plainframe1: the 軸組図 is the frame only
      double left = 1e300, right = -1e300;
      for (const auto& [id, sides] : cutStems)
        if (!sides.empty()) left = std::min(left, sides.front()[0]), right = std::max(right, sides.back()[0]);
      // Lane houses2 (例題J・K, all four readers): insulated for the 土間床等 only, the bands were at every outer stem and none at
      // the stems between the earth floor and the underfloor: on the stems round the earth floors, on their side of it.
      const bool earthOnly = doc::foundationInsulationForEarthOnly(document);
      const gp_Trsf toWorld = proj.toLocal.Inverted();
      for (const doc::FoundationStemInsulation& s : doc::foundationStemInsulation(document)) {
        const auto cutStem = std::find_if(cutStems.begin(), cutStems.end(), [&](const auto& c) { return c.first == s.id; });
        if (s.text.empty() || cutStem == cutStems.end()) continue;
        const auto& sides = cutStem->second;
        bool marked = false, outOfWindow = false;
        const auto mark = [&](const std::array<double, 3>& outer, const std::array<double, 3>& inner, double inward) {
          if (std::abs(outer[0] - inner[0]) > 600.0) return;  // cut along the stem
          const double u = s.placement == "outside" ? outer[0] - inward * s.thickness / 2 : inner[0] + inward * s.thickness / 2;
          const auto& face = s.placement == "outside" ? outer : inner;
          if (spec.window && (u < (*spec.window)[0] || u > (*spec.window)[2] || face[2] < (*spec.window)[1] || face[1] > (*spec.window)[3])) {
            outOfWindow = true;  // a detail of another part of the section
            return;
          }
          if (const int pattern = insulationPatternOf(s.text); pattern != 0) view.hatchPatterns.insert(pattern);
          if (!spec.insulation) {
            Item band;  // thin, with the walls' zigzag in it (the 断熱ライン's pen read as a line of its own)
            band.kind = Item::Kind::Polyline;
            band.pen = Pen::Visible;
            band.width = 0.13;
            band.closed = true;
            const double h = s.thickness / 2;
            band.points = {gp_Pnt2d(u - h, face[1]), gp_Pnt2d(u + h, face[1]), gp_Pnt2d(u + h, face[2]), gp_Pnt2d(u - h, face[2])};
            view.items.push_back(std::move(band));
            for (Item& i : insulationZigzag(gp_Pnt2d(u, face[1]), gp_Pnt2d(u, face[2]), s.thickness, spec.paperScale, s.text)) view.items.push_back(std::move(i));
            view.stemInsulationAt.push_back(gp_Pnt2d(u, face[1] + (face[2] - face[1]) * 0.35));
            marked = true;
            return;
          }
          auto zigzag = insulationZigzag(gp_Pnt2d(u, face[1]), gp_Pnt2d(u, face[2]), s.thickness, spec.paperScale, s.text);
          if (zigzag.empty()) return;
          for (Item& i : zigzag) view.items.push_back(std::move(i));
          // Lane marks1: its two faces (no body of its own is cut there).
          for (const double side : {-s.thickness / 2, s.thickness / 2}) {
            Item edge = line(Pen::Visible, gp_Pnt2d(u + side, face[1]), gp_Pnt2d(u + side, face[2]));
            edge.width = 0.13;
            view.items.push_back(std::move(edge));
          }
          insulationPieces.push_back({gp_Pnt2d(u, face[1]), gp_Pnt2d(u, face[2]), s.id});
          marked = true;
        };
        if (earthOnly) {
          for (std::size_t i = 0; i + 1 < sides.size(); ++i) {
            const double middle = (sides[i][0] + sides[i + 1][0]) / 2, width = sides[i + 1][0] - sides[i][0];
            if (width < 50.0 || width > 350.0) continue;  // a stem's two faces
            const auto into = doc::intoEarthFloorAt(document, gp_Pnt(middle, sides[i][1], 0).Transformed(toWorld), width / 2 + 60.0);
            if (!into) continue;
            const double toward = gp_Vec(*into).Transformed(proj.toLocal).X();
            if (std::abs(toward) < 0.5) continue;  // cut along it
            if (toward > 0) mark(sides[i], sides[i + 1], 1.0);
            else mark(sides[i + 1], sides[i], -1.0);
          }
          if (marked) insulationMarked["基礎"][s.text + "（土間床等のまわりだけ）"].insert(s.id);
          continue;
        }
        if (sides.size() >= 2 && std::abs(sides.front()[0] - left) < 1.0) mark(sides[0], sides[1], 1.0);
        if (sides.size() >= 2 && std::abs(sides.back()[0] - right) < 1.0) mark(sides.back(), sides[sides.size() - 2], -1.0);
        if (marked) insulationMarked["基礎"][s.text].insert(s.id);
        else if (!outOfWindow) insulationNotMarked.insert("基礎：" + s.text);
      }
    }
    if (spec.insulation) {
    if (insulationMarked.empty()) view.calculationNotes.push_back("この断面で切る壁・床・屋根に、断熱の入力はありません");
    for (const char* part : {"壁", "床", "天井", "桁上", "屋根", "基礎"}) {  // docs/lanes/rooflayers.md: 桁上断熱
      const auto it = insulationMarked.find(part);
      if (it == insulationMarked.end()) continue;
      for (const auto& [text, ids] : it->second) {
        // (lane drawsmall3: 例題H's one roof cut on this section beside 「2 個」 on the plan's sheet read as another count)
        view.calculationNotes.push_back(std::string("波線：") + part + "の断熱　" + text + "（この断面で切る物 " + std::to_string(ids.size()) + " 個）");
        // Lane sectab (例題H の 2 回目の比べ 見11): the material and thickness written on the drawing too, led to the middle of
        // the longest of its marks here (熊本の作成例 0-12 の断面：屋根 95＋95・外壁 95・基礎 50), placed clear as the other marks.
        // Lane workset4 (例題G 室内の戸まわり: the floor's insulation drawn with no name, its piece's middle past the window): of a
        // detail of part of the section, the part of each piece that is in it.
        std::optional<InsulationPiece> longest;
        for (const InsulationPiece& whole : insulationPieces) {
          if (!ids.count(whole.owner)) continue;
          InsulationPiece p = whole;
          if (spec.window) {
            const auto& w = *spec.window;
            const gp_Vec2d d(whole.a, whole.b);
            double t0 = 0, t1 = 1;
            const auto keep = [&](double from, double step, double lo, double hi) {
              if (std::abs(step) < 1e-9) {
                if (from < lo || from > hi) t1 = -1;
                return;
              }
              const double x = (lo - from) / step, y = (hi - from) / step;
              t0 = std::max(t0, std::min(x, y)), t1 = std::min(t1, std::max(x, y));
            };
            keep(whole.a.X(), d.X(), w[0], w[2]), keep(whole.a.Y(), d.Y(), w[1], w[3]);
            if (t1 <= t0) continue;
            p.a = whole.a.Translated(d * t0), p.b = whole.a.Translated(d * t1);
          }
          if (!longest || p.a.Distance(p.b) > longest->a.Distance(longest->b)) longest = p;
        }
        if (longest)
          view.bracingMarks.push_back({gp_Pnt2d((longest->a.X() + longest->b.X()) / 2, (longest->a.Y() + longest->b.Y()) / 2),
                                       std::string(part) + "の断熱　" + text, 2.5});
      }
    }
    for (const std::string& t : insulationNotMarked)
      view.calculationNotes.push_back(t + "：この断面では印を描けませんでした（壁に沿って切っている等）");
    for (std::string& note : insulationPlaceNotes(insulationPlaces)) view.calculationNotes.push_back(std::move(note));
    }
  }
  // A6-2 (docs/lanes/drawsmall.md): the 断熱ライン, as 熊本県's 省エネ仕様基準適合説明図 (記載例) draws the insulation on its
  // plans and section: one coloured thick line along the marks, unbroken (across the openings, the walls' and the roof's
  // marks met), in the pen the project sets (DrawingStyle.h). Under the marks and the walls: the first items drawn.
  if (spec.insulation && !insulationPieces.empty()) {
    const doc::LinePen pen = doc::insulationLinePen(document);
    std::vector<Item> lines;
    for (std::vector<gp_Pnt2d>& points : insulationLines(insulationPieces, 600.0)) {
      if (points.size() < 2) continue;
      Item line;
      line.kind = Item::Kind::Polyline;
      line.pen = Pen::Insulation;
      line.rgb = pen.rgb;
      line.width = pen.width;
      line.closed = points.size() > 3 && points.front().Distance(points.back()) < 0.5;
      if (line.closed) points.pop_back();
      line.points = std::move(points);
      lines.push_back(std::move(line));
    }
    view.items.insert(view.items.begin(), lines.begin(), lines.end());
    for (View::RoomTag& tag : view.roomTags) tag.item += lines.size();
    if (!lines.empty()) view.calculationNotes.push_back("太線：断熱ライン（断熱材の位置を一続きに。色・太さは図面のペンの設定）");
  }

  // The extent of the model's lines (annotations are placed around it).
  bool first = true;
  auto extend = [&](const gp_Pnt2d& p) {
    if (first) {
      view.minU = view.maxU = p.X();
      view.minV = view.maxV = p.Y();
      first = false;
      return;
    }
    view.minU = std::min(view.minU, p.X());
    view.maxU = std::max(view.maxU, p.X());
    view.minV = std::min(view.minV, p.Y());
    view.maxV = std::max(view.maxV, p.Y());
  };
  for (const Item& i : view.items) {
    if (i.kind == Item::Kind::Arc) {
      extend(gp_Pnt2d(i.centre.X() - i.radius, i.centre.Y() - i.radius));
      extend(gp_Pnt2d(i.centre.X() + i.radius, i.centre.Y() + i.radius));
    }
    for (const gp_Pnt2d& p : i.points) extend(p);
  }

  // Section cut marks (docs/132): plans only.
  detail::addCutLines(spec, view);
  // Grids: lines across the view with their names; spans between them.
  if (spec.grid) {
    for (const doc::Object& o : document.objects()) {
      const auto* node = std::get_if<doc::GroupNode>(&o.recipe.base);
      if (!node || !node->grid || (!spec.includeHidden && !document.isVisible(o.id))) continue;
      if (!spec.within.empty() && o.id != spec.within && !document.isAncestor(spec.within, o.id) &&
          !gridIds.count(o.id))
        continue;
      if (!spec.tags.empty() && !gridIds.empty() && !gridIds.count(o.id)) continue;
      const gp_Trsf w = document.worldTransform(o);
      for (int family = 0; family < 2; ++family) {
        const auto& axes = family == 0 ? node->grid->x : node->grid->y;
        const gp_Dir along = (family == 0 ? gp::DY() : gp::DX()).Transformed(w);
        for (const doc::GridAxis& a : axes) {
          const gp_Pnt on = (family == 0 ? gp_Pnt(a.offset, 0, 0) : gp_Pnt(0, a.offset, 0)).Transformed(w);
          GridMark m;
          m.name = a.name;
          m.family = family;
          if (spec.kind == ViewKind::Plan) {
            const gp_Dir d = proj.localDir(along);
            m.point = proj.uv(on);
            m.direction = gp_Dir2d(d.X(), d.Y());
            m.inPlan = true;
          } else {
            // Seen in a section / elevation: the axes running towards the viewer.
            if (!along.IsParallel(n, 1e-6)) continue;
            m.point = proj.uv(on);
            m.direction = gp_Dir2d(0, 1);
          }
          view.grids.push_back(m);
        }
      }
    }
  }
  // docs/lanes/fire.md (A8-7): on the outer walls in the 延焼のおそれのある部分 facing the viewer, their fire construction
  // (and the eaves') as chosen; nothing when none is chosen.
  if (spec.kind == ViewKind::Elevation && spec.annotations && !spec.window)
    for (const auto& label : doc::fireElevationLabels(document, n))
    {
      // Lane drawreview5: only the places seen (off the openings: addElevationOpeningMarks); with none, a note and no leader.
      std::vector<gp_Pnt2d> places;
      for (const auto& p : label.places)
        if (detail::seenFromViewer(document, p.at, n, p.on, 1e7)) places.push_back(proj.uv(p.at));
      if (places.empty()) {
        view.calculationNotes.push_back(doc::fireElevationNote(label.text));
        continue;
      }
      View::BracingMark mark{places.front(), label.text, 2.5};
      mark.seenAt.assign(places.begin() + 1, places.end());
      view.bracingMarks.push_back(std::move(mark));
    }
  // docs/lanes/firedraw.md (A8-7): the 延焼のおそれのある部分 on the walls facing the viewer (from the fire lines).
  if (spec.kind == ViewKind::Elevation && spec.annotations && !spec.window) detail::addRoofPartElevationMarks(document, spec, view);
  if (spec.kind == ViewKind::Elevation && spec.annotations && !spec.window) {
    // docs/lanes/smallfix.md (A8-7): the boxes of one distance that touch on the view (walls side by side, a wall's
    // stretches) are one range with one set of words, beside it (example F's east elevation had the same words twice,
    // far from the range: each box's words did not fit inside it and went over the drawing).
    struct Range {
      int metres;
      double u0, v0, u1, v1;
    };
    std::vector<Range> ranges;
    double wallsFrom = 1e300, wallsTo = -1e300;  // the walls' extent across the view
    for (const doc::Object& o : document.objects()) {
      const auto kind = o.attributes.find("kind");
      if (kind == o.attributes.end() || kind->second != "wall" || o.shape.IsNull() || !document.isVisible(o.id)) continue;
      const Bnd_Box b = document.worldBounds(o);
      if (b.IsVoid()) continue;
      for (const gp_Pnt& c : {b.CornerMin(), b.CornerMax()}) wallsFrom = std::min(wallsFrom, proj.uv(c).X()), wallsTo = std::max(wallsTo, proj.uv(c).X());
    }
    for (const auto& area : doc::fireSpreadAreas(document, n)) {
      Range r{area.metres, 1e300, 1e300, -1e300, -1e300};
      for (const gp_Pnt& c : area.corners) {
        const gp_Pnt2d p = proj.uv(c);
        r.u0 = std::min(r.u0, p.X()), r.v0 = std::min(r.v0, p.Y()), r.u1 = std::max(r.u1, p.X()), r.v1 = std::max(r.v1, p.Y());
      }
      // Lane plainelev1: the range as thin lines a little inside the building's outline (they lay on the walls' own lines, and the
      // two distances' on each other); an edge that is the distance itself stays where it is.
      const double sp = spec.paperScale > 0 ? spec.paperScale : 100.0, in = (area.metres == 3 ? 1.0 : 1.8) * sp;
      const auto inside = [&](const gp_Pnt2d& p) {
        const bool narrow = r.u1 - r.u0 < 4 * in || r.v1 - r.v0 < 4 * in;
        double u = p.X(), v = p.Y();
        if (narrow) return p;
        if (u - r.u0 < 1.0 && u - wallsFrom < 300.0) u += in;
        else if (r.u1 - u < 1.0 && wallsTo - u < 300.0) u -= in;
        if (v - r.v0 < 1.0) v += in;
        else if (r.v1 - v < 1.0) v -= in;
        return gp_Pnt2d(u, v);
      };
      for (std::size_t i = 0; i < area.corners.size(); ++i) {
        const gp_Pnt2d p = inside(proj.uv(area.corners[i])), q = inside(proj.uv(area.corners[(i + 1) % area.corners.size()]));
        if (p.Distance(q) <= 0.5) continue;
        view.items.push_back(line(area.metres == 3 ? Pen::FireLimit3 : Pen::FireLimit5, p, q));
        view.items.back().width = 0.13;
      }
      ranges.push_back(r);
    }
    constexpr double touch = 10.0;  // mm on the model: boxes this close are one range
    for (bool joined = true; joined;) {
      joined = false;
      for (std::size_t i = 0; i < ranges.size() && !joined; ++i)
        for (std::size_t j = i + 1; j < ranges.size() && !joined; ++j) {
          Range& a = ranges[i];
          const Range& b = ranges[j];
          if (a.metres != b.metres || b.u0 > a.u1 + touch || a.u0 > b.u1 + touch || b.v0 > a.v1 + touch || a.v0 > b.v1 + touch)
            continue;
          a.u0 = std::min(a.u0, b.u0), a.v0 = std::min(a.v0, b.v0), a.u1 = std::max(a.u1, b.u1), a.v1 = std::max(a.v1, b.v1);
          ranges.erase(ranges.begin() + static_cast<std::ptrdiff_t>(j));
          joined = true;
        }
    }
    std::set<int> named;  // lane plainelev1: each distance named once; its dashes say the rest
    for (const Range& r : ranges) {
      if (!named.insert(r.metres).second) continue;
      View::BracingMark mark{gp_Pnt2d(r.u1, (r.v0 + r.v1) / 2), r.metres == 3 ? "延焼のおそれ（1階 3 m）" : "延焼のおそれ（2階以上 5 m）",
                             view.markTextHeight};  // lane draftfix2 (A-7)
      mark.beside = true;
      mark.lo = gp_Pnt2d(r.u0, r.v0);
      mark.hi = gp_Pnt2d(r.u1, r.v1);
      view.bracingMarks.push_back(mark);
    }
  }
  std::string dimensionBasis;  // lane drawfix2 (D-11)
  std::size_t openingHeightsFrom = 0, openingHeightsTo = 0;  // lane drawpolish2: openingHeightsClearOfNames below
  double openingHeightsWay = 1;
  if (detailGround)  // lane houses3 (家 D-2): the ground as measured where this section cuts the 接地外周, with its height
    if (const auto gl = designGroundZ(document)) {
      const double sp = spec.paperScale > 0 ? spec.paperScale : 50.0;
      double u0 = 1e300, u1 = -1e300, v0 = -1e300, v1 = 1e300;
      if (spec.window) {
        u0 = (*spec.window)[0], v0 = (*spec.window)[1], u1 = (*spec.window)[2], v1 = (*spec.window)[3];
      } else {
        for (const Item& i : view.items)
          for (const gp_Pnt2d& p : i.points) u0 = std::min(u0, p.X()), u1 = std::max(u1, p.X());
        u0 -= 10.0 * sp, u1 += 10.0 * sp;
      }
      if (u1 > u0) {
        const detail::GroundProfile ground = detail::groundProfile(document, spec, *gl, siteDatumZ(document), u0, u1);
        const auto vOf = [&](double z) { return proj.uv(gp_Pnt(spec.frame.Location().X(), spec.frame.Location().Y(), z)).Y(); };
        const auto shown = [&](double v) { return v >= v0 && v <= v1; };
        bool drawn = false;
        // Lane marks1: the ground's mark (MaterialMark.h) outside the building: past what is cut of its foundation.
        for (std::size_t i = 0; i + 1 < ground.line.size(); ++i) {
          const gp_Pnt2d a(ground.line[i].X(), vOf(ground.line[i].Y())), b(ground.line[i + 1].X(), vOf(ground.line[i + 1].Y()));
          if (a.Distance(b) < 1e-6 || (!shown(a.Y()) && !shown(b.Y())) || std::max(a.X(), b.X()) < u0 || std::min(a.X(), b.X()) > u1) continue;
          view.items.push_back(line(Pen::Ground, a, b));
          drawn = true;
          if (spec.hatchScale > 0 && spec.hatchScale <= kMarkedScale && a.X() < b.X() - 1e-6) {
            const auto between = [&](double from, double to) {
              from = std::max({from, a.X(), u0}), to = std::min({to, b.X(), u1});
              if (to - from < 1.0) return;
              const auto on = [&](double u) { return gp_Pnt2d(u, a.Y() + (b.Y() - a.Y()) * (u - a.X()) / (b.X() - a.X())); };
              for (Item& m : markItems(groundMark({on(from), on(to)}, spec.hatchScale))) view.items.push_back(std::move(m));
              view.hatchPatterns.insert(patternOf(MarkOf::Ground));
            };
            // (at the height of the surface: over a footing the earth goes on to the stem)
            double left = 1e300, right = -1e300;
            for (const MarkLoop& l : concreteCuts)
              for (std::size_t k = 0; k < l.size(); ++k) {
                const gp_Pnt2d &p = l[k], &q = l[(k + 1) % l.size()];
                const double y = std::clamp(a.Y() + (b.Y() - a.Y()) * ((p.X() + q.X()) / 2 - a.X()) / (b.X() - a.X()), std::min(a.Y(), b.Y()), std::max(a.Y(), b.Y()));
                if (y < std::min(p.Y(), q.Y()) - 1e-6 || y > std::max(p.Y(), q.Y()) + 1e-6) continue;
                left = std::min({left, p.X(), q.X()}), right = std::max({right, p.X(), q.X()});
              }
            if (left > right) between(-1e300, 1e300);
            else between(-1e300, left), between(right, 1e300);
          }
          // its height, where it is not the GL and there is room for the words
          const double from = std::max(std::min(a.X(), b.X()), u0), to = std::min(std::max(a.X(), b.X()), u1), z = ground.line[i].Y();
          if (std::abs(ground.line[i + 1].Y() - z) >= 1.0 || std::abs(z - *gl) < 1.0 || to - from < 6.0 * sp) continue;
          // Lane drawsmall4 (例題E・F・G・N 矩計図: 「地盤 +31」 beside the footing, its leader lost under other words): on a short
          // piece at the drawing's edge, at the end away from the building, right under the line.
          const bool atLeft = spec.window && from < u0 + 1.0, atRight = spec.window && to > u1 - 1.0;
          const bool brief = atLeft != atRight && to - from < 40.0 * sp;
          const gp_Pnt2d on(brief ? (atLeft ? from + 8.0 * sp : to - 8.0 * sp) : (from + to) / 2, a.Y());
          view.bracingMarks.push_back(View::BracingMark::led(on.Translated(gp_Vec2d(0, (brief ? -2.6 : -4.5) * sp)), on, "地盤 " + heightWords(z - (detail::frameElevation(spec) ? detail::framingDatumZ(document) : siteDatumZ(document))), 2.5));
        }
        if (drawn && !ground.note.empty()) view.calculationNotes.push_back(ground.note);
      }
    }
  if (spec.heightDims && (spec.kind == ViewKind::Elevation || spec.kind == ViewKind::Section)) {
    // docs/296: heights from the ground as the submitted elevations and sections give them.
    std::optional<double> ground;
    std::string groundName;
    const auto study = doc::groundLevelStudy(document);
    if (study.state == "算出" && study.levelZ) {
      ground = *study.levelZ;
      groundName = "平均地盤面";
    } else {
      for (const doc::FloorLevel& l : document.settings().levels)
        if (doc::isGroundLevelName(l.name)) ground = l.elevation, groundName = l.name;
    }
    double top = -1e300, eave = -1e300, right = -1e300, leftEdge = 1e300;
    for (const doc::Object& o : document.objects()) {
      if (o.shape.IsNull() || !document.isVisible(o.id)) continue;
      const auto kind = o.attributes.find("kind");
      if (kind == o.attributes.end()) continue;
      const std::string& k = kind->second;
      if (k != "wall" && k != "roof" && k != "slab" && k != "balcony" && k != "canopy") continue;
      const Bnd_Box b = document.worldBounds(o);
      if (b.IsVoid()) continue;
      double x0, y0, z0, x1, y1, z1;
      b.Get(x0, y0, z0, x1, y1, z1);
      top = std::max(top, z1);
      // docs/345: a wall fitted up to a roof (its gable running to the ridge) has its eaves where the roof bears on it.
      if (k == "wall") {
        double wallEave = z1;
        if (const auto r = o.attributes.find("top_roof"); r != o.attributes.end())
          if (const auto bearing = doc::Modeler::roofBearingZ(document, r->second)) wallEave = std::min(z1, *bearing);
        eave = std::max(eave, wallEave);
      }
      for (double x : {x0, x1})
        for (double y : {y0, y1}) {
          right = std::max(right, proj.uv(gp_Pnt(x, y, 0)).X());
          leftEdge = std::min(leftEdge, proj.uv(gp_Pnt(x, y, 0)).X());
        }
    }
    // Lane nobori6 (例題N A): the 軒の高さ as the rows measure it (令2条1項7号: the 敷桁・軒桁's top when the frame has one),
    // not where the roof bears on the wall: a 登り梁 roof raised over the 桁 wrote the roof's height (6,405 for 6,200).
    if (const auto beam = doc::eaveBeamTopZ(document)) eave = *beam;
    // docs/320: where this view meets the site's boundary (a section: where the cut crosses the outline; an
    // elevation: the outline's ends), in view U.
    const auto siteBoundaryUs = [&]() {
      std::vector<double> us;
      const auto& site = document.settings().siteBoundary;
      if (!site || spec.withoutSite) return us;
      const auto outline = document.siteBoundaryGeometry(site->outline);
      if (!outline) return us;
      const auto& points = outline->vertices;
      if (spec.kind == ViewKind::Section) {
        for (std::size_t i = 0; i < points.size(); ++i) {
          const gp_Pnt a = proj.local(points[i]), c = proj.local(points[(i + 1) % points.size()]);
          if ((a.Z() > 0) == (c.Z() > 0)) continue;
          const double t = a.Z() / (a.Z() - c.Z());
          us.push_back(a.X() + (c.X() - a.X()) * t);
        }
      } else if (!points.empty()) {
        double lo = 1e300, hi = -1e300;
        for (const gp_Pnt& q : points) {
          const double u = proj.uv(q).X();
          lo = std::min(lo, u);
          hi = std::max(hi, u);
        }
        us = {lo, hi};
      }
      return us;
    };
    // docs/355: when this view sees the road across on the building's right (an elevation or section facing along
    // the road's edge, docs/305), the height dimensions go on the left: on the right they ran through the road's
    // boundaries, its name and the road slant.
    bool roadRight = false;
    if (const auto seen = roadSeenAcross(document, spec); seen && right > leftEdge) {
      const auto& edge = seen->edge;
      const gp_Vec along = edge ? gp_Vec((*edge)[0], (*edge)[1]) : gp_Vec();
      if (edge && along.Magnitude() > 1.0 && std::abs(along.Normalized().Dot(gp_Vec(spec.frame.Direction()))) > 0.9) {
        const gp_Pnt mid(((*edge)[0].XYZ() + (*edge)[1].XYZ()) / 2);
        roadRight = proj.uv(mid).X() > (leftEdge + right) / 2;
      }
    }
    // The height dimensions start past a site boundary close to the building's side (not on top of it).
    double side = roadRight ? leftEdge : right;
    const double outward = roadRight ? -1.0 : 1.0;
    if (right > -1e299) {
      const double sp = spec.paperScale > 0 ? spec.paperScale : 100.0;
      // docs/355: as far out as the dimensions reach (the last at 26 mm, its value beside it), and past the
      // boundary's name, which stands on the boundary's right (on the left side it faces the building).
      bool moved = false;
      for (const double u : siteBoundaryUs()) {
        const double past = (u - side) * outward;
        if (past > -1.0 && past < 40.0 * sp) {
          side = roadRight ? std::min(side, u) : std::max(side, u);
          moved = true;
        }
      }
      // Lane ifix (例題I 誤-3): a site between two roads seen across has a road on this side too (its boundaries, name and
      // width are drawn now): the dimensions go past that road's far side, not through its words.
      for (const SeenRoad& r : roadsSeenAcross(document, spec)) {
        if (!r.edge) continue;
        const double near = proj.uv(gp_Pnt(((*r.edge)[0].XYZ() + (*r.edge)[1].XYZ()) / 2)).X();
        const double past = (near - side) * outward;
        if (past < -1.0 || past > 40.0 * sp) continue;
        side = near + outward * r.road.widthMm;
        moved = true;
      }
      if (moved && !roadRight) side += 4.0 * sp;
    }
    if (ground && top > *ground && right > -1e299) {
      const double sp = spec.paperScale > 0 ? spec.paperScale : 100.0;
      const auto grouped = [](double v) {
        char b[32];
        std::snprintf(b, sizeof b, "%.0f", v);
        std::string d = b;
        for (int i = static_cast<int>(d.size()) - 3; i > 0; i -= 3) d.insert(static_cast<std::size_t>(i), ",");
        return d;
      };
      const auto at = [&](double z) { return proj.uv(gp_Pnt(spec.frame.Location().X(), spec.frame.Location().Y(), z)).Y(); };
      // The storeys (floor levels above the ground, up to the eaves).
      std::vector<double> chain{*ground};
      std::vector<doc::FloorLevel> floors;
      for (const doc::FloorLevel& l : document.settings().levels)
        if (doc::isFloorLevelName(l.name) && l.elevation > *ground + 1.0 && (eave < -1e299 || l.elevation < eave - 1.0))
          floors.push_back(l);
      std::sort(floors.begin(), floors.end(), [](const auto& a, const auto& b) { return a.elevation < b.elevation; });
      for (const auto& l : floors) chain.push_back(l.elevation);
      if (eave > -1e299 && eave > chain.back() + 1.0) chain.push_back(eave);
      for (std::size_t i = 0; i + 1 < chain.size(); ++i)
        view.dimensions.push_back({gp_Pnt2d(side, at(chain[i])), gp_Pnt2d(side, at(chain[i + 1])), gp_Vec2d(outward * 10.0 * sp, 0),
                                   grouped(chain[i + 1] - chain[i])});
      if (eave > *ground + 1.0)
        view.dimensions.push_back({gp_Pnt2d(side, at(*ground)), gp_Pnt2d(side, at(eave)), gp_Vec2d(outward * 18.0 * sp, 0),
                                   "軒の高さ " + grouped(eave - *ground)});
      view.dimensions.push_back({gp_Pnt2d(side, at(*ground)), gp_Pnt2d(side, at(top)), gp_Vec2d(outward * 26.0 * sp, 0),
                                 "最高の高さ " + grouped(top - *ground)});
      // Lane look2 (docs/lanes/look2.md): an elevation's column of heights has the 軒高 and the 最高高さ too, from the same
      // ±0 as the levels (the dimensions keep the heights from the ground).
      if (spec.kind == ViewKind::Elevation && spec.levels) {
        if (eave > *ground + 1.0) {
          LevelMark m;
          m.v = at(eave);
          m.name = "軒高";
          m.elevation = eave - siteDatumZ(document);
          m.height = true;
          view.levels.push_back(m);
        }
        LevelMark m;
        m.v = at(top);
        m.name = "最高高さ";
        m.elevation = top - siteDatumZ(document);
        m.height = true;
        view.levels.push_back(m);
      }
      // Lane draftfix2 (A-13): the openings' heights on the building's other side (the height dimensions' extension lines
      // ran through them beyond).
      openingHeightsFrom = view.dimensions.size();
      if (spec.annotations) detail::addElevationOpeningMarks(document, spec, view, roadRight ? right : leftEdge, -outward);
      openingHeightsTo = view.dimensions.size();
      openingHeightsWay = -outward;
      // Lane drawfix2 (docs/453 D-11): how the 軒の高さ and the overhangs are taken, the same on every sheet (the 矩計図 too):
      // written after the ±0's words (one line more put an elevation at 1:150).
      const auto beamTop = doc::eaveBeamTopZ(document);
      const auto highWall = beamTop ? doc::highWallTopZ(document, *beamTop) : std::nullopt;  // lane houses3
      dimensionBasis = std::string(beamTop ? "軒の高さは軒桁の上端（令2条1項7号）" : "軒の高さは屋根を支える壁の上端") +
                       (highWall ? "。片流れの高い側の壁の上端はそれより " + grouped(*highWall - *beamTop) + " 高い（要確認）" : std::string()) +
                       "、軒の出は壁芯から";
      if (groundName == "平均地盤面") {
        LevelMark m;
        m.v = at(*ground);
        m.name = "平均地盤面";
        m.elevation = *ground - siteDatumZ(document);  // lane hdraw: from the site plan's ±0
        view.levels.push_back(m);
      }
    }
    // docs/319: the height study's lowest limit along this section, with the governing limit's name per run.
    if (!spec.heightEnvelope.empty()) {
      const double sp = spec.paperScale > 0 ? spec.paperScale : 100.0;
      const auto vOf = [&](double z) { return proj.uv(gp_Pnt(spec.frame.Location().X(), spec.frame.Location().Y(), z)).Y(); };
      std::string previous;
      // Up to 2 m above the building (as the elevations' road slant): above it the limit says nothing more here.
      double cap = (top > -1e299 ? top : 0.0) + 2000.0;
      // Lane auditfix1 (審査 A-10; 規則第1条の3 表二 「各部分の高さの限度」): a limit wholly above that is drawn all the same, from
      // its lowest point (高度地区 from 10 m over a 7.4 m house: the note was there, the line nowhere).
      double lowestLimit = 1e300;
      for (const auto& span : spec.heightEnvelope) lowestLimit = std::min({lowestLimit, span.a.Y(), span.b.Y()});
      if (lowestLimit < cap + 6000.0) cap = std::max(cap, lowestLimit + 2000.0);
      std::map<std::string, double> lowestOf;  // per limit, the lowest height drawn
      double firstU = 1e300, lastU = -1e300;
      for (const auto& span : spec.heightEnvelope) firstU = std::min({firstU, span.a.X(), span.b.X()}), lastU = std::max({lastU, span.a.X(), span.b.X()});
      std::set<std::string> startShown;
      // Lane plainelev1: where a slant starts: its 立上り on the boundary, upright from the ground with its height; a road's, its line on
      // down to the road it is measured from.
      const auto showStart = [&](const ViewSpec::EnvelopeSpan& span) {
        const gp_Pnt2d &low = span.a.Y() <= span.b.Y() ? span.a : span.b, &high = span.a.Y() <= span.b.Y() ? span.b : span.a;
        if (span.words.empty() || low.Y() > cap || startShown.count(span.source) || (std::abs(low.X() - firstU) > 1.0 && std::abs(low.X() - lastU) > 1.0)) return;
        Item start;
        if (span.rise > 0 && std::abs(low.Y() - span.from - span.rise) < 60.0) {
          start = line(Pen::HeightLimit, gp_Pnt2d(low.X(), vOf(span.from)), gp_Pnt2d(low.X(), vOf(low.Y())));
          const double out = std::abs(low.X() - firstU) <= 1.0 ? -1 : 1;
          view.dimensions.push_back({gp_Pnt2d(low.X(), vOf(span.from)), gp_Pnt2d(low.X(), vOf(low.Y())), gp_Vec2d(out * 4.0 * sp, 0), groupedMm(span.rise)});
        } else if (span.rise <= 0 && span.source == "道路斜線" && low.Y() > span.from + 1.0 && high.Y() - low.Y() > 1.0) {
          const double run = (low.Y() - span.from) * (low.X() - high.X()) / (high.Y() - low.Y());
          if (std::abs(run) > 30000.0) return;
          start = line(Pen::HeightLimit, gp_Pnt2d(low.X(), vOf(low.Y())), gp_Pnt2d(low.X() + run, vOf(span.from)));
        } else {
          return;
        }
        start.width = 0.18;
        startShown.insert(span.source);
        view.items.push_back(std::move(start));
      };
      for (const auto& span : spec.heightEnvelope) showStart(span);
      std::set<std::string> namedLimit;
      for (const auto& given : spec.heightEnvelope) {
        auto span = given;
        if (span.a.Y() > cap && span.b.Y() > cap) continue;
        const auto clip = [&](gp_Pnt2d& high, const gp_Pnt2d& low) {
          if (high.Y() <= cap) return;
          const double t = (cap - low.Y()) / (high.Y() - low.Y());
          high = gp_Pnt2d(low.X() + (high.X() - low.X()) * t, cap);
        };
        clip(span.a, span.b);
        clip(span.b, span.a);
        const gp_Pnt2d a(span.a.X(), vOf(span.a.Y())), b(span.b.X(), vOf(span.b.Y()));
        view.items.push_back(line(Pen::HeightLimit, a, b));
        const double low = std::min(span.a.Y(), span.b.Y());
        if (const auto it = lowestOf.find(span.source); it == lowestOf.end() || low < it->second) lowestOf[span.source] = low;
        // Lane plainelev1: its name once, on its longest stretch; one too short for its words has them run out away from the
        // stretch of another limit it meets (道路斜線 and 高度地区 were written over one another at their corner).
        const std::size_t here = static_cast<std::size_t>(&given - spec.heightEnvelope.data());
        const auto lengthOf = [&](const ViewSpec::EnvelopeSpan& e) { return e.a.Y() > cap && e.b.Y() > cap ? 0.0 : e.a.Distance(e.b); };
        std::size_t from = here, to = here, longest = here;
        while (from > 0 && spec.heightEnvelope[from - 1].source == span.source) --from;
        while (to + 1 < spec.heightEnvelope.size() && spec.heightEnvelope[to + 1].source == span.source) ++to;
        for (std::size_t k = from; k <= to; ++k)
          if (lengthOf(spec.heightEnvelope[k]) > lengthOf(spec.heightEnvelope[longest]) + 1.0 ||
              (k < longest && lengthOf(spec.heightEnvelope[k]) > lengthOf(spec.heightEnvelope[longest]) - 1.0)) longest = k;
        if (longest != here) continue;
        if (!namedLimit.insert(span.source).second && from > 0 && spec.heightEnvelope[from - 1].source == previous) continue;
        previous = span.source;
        Item label;
        label.kind = Item::Kind::Text;
        label.pen = Pen::HeightLimit;
        label.text = span.words.empty() ? span.source : span.source + " " + span.words;
        label.height = 2.5;
        label.hAlign = 1;
        label.vAlign = 0;
        label.angle = std::atan2(b.Y() - a.Y(), b.X() - a.X());
        std::size_t letters = 0;
        for (const unsigned char c : label.text) letters += (c & 0xC0) != 0x80;
        const double wide = 0.8 * label.height * static_cast<double>(letters) * sp, length = std::max(1.0, a.Distance(b));
        double along = 0.5;
        if (wide > length) {
          if (to + 1 < spec.heightEnvelope.size()) along = 1.0 - wide / 2 / length;
          else if (from > 0) along = wide / 2 / length;
        }
        label.points = {gp_Pnt2d(a.X() + (b.X() - a.X()) * along, a.Y() + (b.Y() - a.Y()) * along + 1.0 * sp)};
        view.items.push_back(std::move(label));
      }
      // Lane review10: the limits that are on this section, named (all four were, whatever the study had), and 隣地斜線's remark
      // only with it.
      std::map<std::string, double> lowestAll;
      std::string sources;
      for (const auto& span : spec.heightEnvelope) {
        const double low = std::min(span.a.Y(), span.b.Y());
        const auto [it, fresh] = lowestAll.try_emplace(span.source, low);
        if (fresh) sources += (sources.empty() ? "" : "・") + span.source;
        it->second = std::min(it->second, low);
      }
      view.calculationNotes.push_back(
          "高さ制限：入力した値（高さの検討・計画概要）による、この断面での制限（" + sources + "）。斜線・高度地区は所ごとに一番低い物。" +
          (lowestAll.count("隣地斜線") ? "隣地斜線は近似。" : "") + "未確認の範囲は描いていない。" + doc::lawNotJudgedAside());  // lane persona5
      if (lowestAll.count("隣地斜線") || lowestAll.count("北側斜線") || lowestAll.count("高度地区"))  // lane permitread2
        if (const std::string from = doc::heightStudyGroundNote(document); !from.empty()) view.calculationNotes.push_back(from);
      if (!lowestOf.empty()) {  // lane auditfix1: the limits' heights in figures, from the sheet's ±0
        std::string words;
        for (const auto& [source, z] : lowestOf) {
          const double h = z - siteDatumZ(document);
          words += (words.empty() ? "" : "、") + source + " " + (h < 0 ? "-" : "+") + groupedMm(h);
        }
        view.calculationNotes.push_back("各部分の高さの限度：線で示す。描いた線の一番低い所の高さ " + words);
        std::string above;  // lane review10: those too far up to draw, said (a limit was left out without a word)
        for (const auto& [source, z] : lowestAll)
          if (!lowestOf.count(source)) {
            // Lane permitread2 (例題J・K): a slant's spans are only where it is the lowest limit: its height there is not its own lowest.
            const bool ruled = source == "道路斜線" || source == "隣地斜線" || source == "北側斜線" || source == "高度地区";
            const std::string at = "+" + groupedMm(z - siteDatumZ(document));
            above += (above.empty() ? "" : "、") + source + (ruled ? "（ほかの制限より低くなる所だけで " + at + " から）" : " " + at);
          }
        if (!above.empty()) view.calculationNotes.push_back("ほかの限度（図の上に出るので線は描いていない。一番低い所の高さ）：" + above);
      } else if (lowestLimit < 1e299) {
        view.calculationNotes.push_back("各部分の高さの限度：この断面では一番低い所でも建物の最も高い所より " +
                                        groupedMm(lowestLimit - (top > -1e299 ? top : 0.0)) + " mm 上（線は描いていない）");
      }
      // Lane sheeteyes2: a limit that is not among the spans at all (the others above the ones drawn are told above, with their heights).
      if (!lowestOf.empty() && !spec.heightEnvelopeAbove.empty() && !lowestAll.count(spec.heightEnvelopeAbove))
        view.calculationNotes.push_back(spec.heightEnvelopeAbove + "：この断面では、線で示した制限より上か、図の範囲より上なので、線は描いていない");
      if (const std::string rest = doc::article56RestNote(document); !rest.empty()) view.calculationNotes.push_back(rest);  // lane permitread2
      detail::addDistrictSectionNotes(spec, view);  // lane district2
    }
    if (!spec.heightEnvelopeNote.empty()) view.calculationNotes.push_back(spec.heightEnvelopeNote);  // lane blankwalk4
    // docs/303: the ground line (GL): the level named GL (or the study's GL), across the building and a
    // little past it, extra thick, with the ground symbol (short thin slanted strokes) under it, as the
    // submitted elevations and sections draw the ground. Not drawn without a GL: no ground is guessed.
    {
      std::optional<double> gl = study.glZ;
      if (!gl) gl = designGroundZ(document);
      double left = 1e300, rightmost = -1e300;
      for (const doc::Object& o : document.objects()) {
        if (o.shape.IsNull() || !document.isVisible(o.id)) continue;
        const auto kind = o.attributes.find("kind");
        if (kind == o.attributes.end()) continue;
        const std::string& k = kind->second;
        if (k != "wall" && k != "roof" && k != "slab" && k != "balcony" && k != "canopy" && k != "foundation") continue;
        const Bnd_Box b = document.worldBounds(o);
        if (b.IsVoid()) continue;
        double x0, y0, z0, x1, y1, z1;
        b.Get(x0, y0, z0, x1, y1, z1);
        for (double x : {x0, x1})
          for (double y : {y0, y1}) {
            const double u = proj.uv(gp_Pnt(x, y, 0)).X();
            left = std::min(left, u);
            rightmost = std::max(rightmost, u);
          }
      }
      if (gl && rightmost > left) {
        const double sp = spec.paperScale > 0 ? spec.paperScale : 100.0;
        const double v = proj.uv(gp_Pnt(spec.frame.Location().X(), spec.frame.Location().Y(), *gl)).Y();
        double u0 = left - 10.0 * sp, u1 = rightmost + 10.0 * sp;
        std::vector<double> drawnBoundaries;  // docs/320: the uprights drawn (the road's), not drawn again
        std::vector<std::pair<double, double>> roadEdges;  // lane houses3: how far each road's side reaches across the view
        // docs/305: the road in front, when this view sees it across (the road runs towards the viewer):
        // its boundary, the far side and, for a narrow 2項 road, the setback lines, upright from the ground,
        // with the road's width under the ground, as the submitted elevations show 前面道路.
        std::vector<SeenRoad> seenRoads = roadsSeenAcross(document, spec);  // lane ifix (誤-3): each road seen across
        std::optional<doc::RoadZoning> zoning;  // lane smallfix9: read once, for a road other than the first
        bool zoningRead = false;
        // Lane auditfix1 (審査 A-3): each road is drawn at its own height, not on the GL's line: the ground's line over the road
        // (and past its far side, where the height is not known) at the road's.
        struct RoadGround {
          double u, direction, v;  // the site-side boundary, the way the road is from it, the road's height in the view
        };
        std::vector<RoadGround> roadGrounds;
        const auto viewV = [&](double z) {
          return proj.uv(gp_Pnt(spec.frame.Location().X(), spec.frame.Location().Y(), z)).Y();
        };
        if (seenRoads.empty())
          if (auto one = roadSeenAcross(document, spec)) seenRoads.push_back(std::move(*one));
        for (const SeenRoad& seenRoad : seenRoads) {
          const SeenRoad* seen = &seenRoad;
          const auto& boundary = seen->boundary;
          const auto& edge = seen->edge;
          const gp_Vec along = edge ? gp_Vec((*edge)[0], (*edge)[1]) : gp_Vec();
          if (edge && along.Magnitude() > 1.0 && std::abs(along.Normalized().Dot(gp_Vec(spec.frame.Direction()))) > 0.9) {
            const doc::SiteRoad& road = seen->road;
            const gp_Vec out = doc::detail::siteOutward(boundary->vertices, (*edge)[0], (*edge)[1]);  // lane houses3
            const gp_Pnt mid(((*edge)[0].XYZ() + (*edge)[1].XYZ()) / 2);
            const auto uAt = [&](double across) {
              return proj.uv(gp_Pnt(mid.X() + out.X() * across, mid.Y() + out.Y() * across, mid.Z())).X();
            };
            const doc::RoadSurface surface = doc::roadSurfaceOf(document, road);
            const double v = viewV(surface.zMm ? *surface.zMm : surface.startZMm ? *surface.startZMm : *gl);  // the road's
            const double height = std::max(top - *gl, 3000.0) * 0.6;
            const double vTop = proj.uv(gp_Pnt(spec.frame.Location().X(), spec.frame.Location().Y(), *gl + height)).Y();
            std::vector<std::pair<std::size_t, std::size_t>> uprightItems;  // each upright's line and name (lane drawcheck §11)
            const auto upright = [&](double across, Pen pen, const char* label) {
              const double u = uAt(across);
              uprightItems.push_back({view.items.size(), view.items.size() + 1});
              view.items.push_back(line(pen, gp_Pnt2d(u, v), gp_Pnt2d(u, vTop)));
              Item name;
              name.kind = Item::Kind::Text;
              name.pen = Pen::Text;
              name.text = label;
              name.height = 2.5;
              name.angle = M_PI / 2;
              name.hAlign = 2;
              name.vAlign = 2;
              name.points = {gp_Pnt2d(u + 0.6 * sp, vTop)};
              view.items.push_back(std::move(name));
              u0 = std::min(u0, u - 5.0 * sp);
              u1 = std::max(u1, u + 5.0 * sp);
              drawnBoundaries.push_back(u);
            };
            upright(0, Pen::Boundary, "道路境界線");
            const double e0 = proj.uv((*edge)[0]).X(), e1 = proj.uv((*edge)[1]).X();
            roadEdges.emplace_back(std::min(e0, e1), std::max(e0, e1));
            upright(road.widthMm, Pen::Boundary, "道路境界線（向かい側）");  // lane hdraw (#19): which of the two
            const bool setback = road.widthMm < 4000.0 && doc::secondParagraphRoad(road.kind);
            if (setback) {
              upright(road.widthMm / 2 - 2000.0, Pen::Boundary, "道路後退線");
              upright(road.widthMm / 2 + 2000.0, Pen::Boundary, "道路後退線");
            }
            const auto grouped = [](double value) {
              char buf[32];
              std::snprintf(buf, sizeof buf, "%.0f", value);
              std::string d = buf;
              for (int i = static_cast<int>(d.size()) - 3; i > 0; i -= 3) d.insert(static_cast<std::size_t>(i), ",");
              return d;
            };
            const double ua = uAt(0), ub = uAt(road.widthMm);
            roadGrounds.push_back({ua, ub > ua ? 1.0 : -1.0, v});
            view.bracingMarks.push_back({gp_Pnt2d((ua + ub) / 2, v), "前面道路の" + roadSurfaceWords(document, road, *gl), 2.5});
            if (spec.kind == ViewKind::Section && surface.zMm) {
              char text[96];
              std::snprintf(text, sizeof text, "前面道路の路面の中心から建築物の最高の部分まで %.3f m", (top - *surface.zMm) / 1000.0);
              view.calculationNotes.push_back(text);
            }
            view.dimensions.push_back({gp_Pnt2d(std::min(ua, ub), v), gp_Pnt2d(std::max(ua, ub), v), gp_Vec2d(0, -8.0 * sp),
                                       grouped(road.widthMm)});
            if (setback) {
              const double sa = uAt(road.widthMm / 2 - 2000.0), sb = uAt(road.widthMm / 2 + 2000.0);
              view.dimensions.push_back({gp_Pnt2d(std::min(sa, sb), v), gp_Pnt2d(std::max(sa, sb), v), gp_Vec2d(0, -14.0 * sp), "4,000"});
            }
            // docs/317: the road slant of the person's height study, up to a little above the building. docs/369 gave
            // another road of a corner site no slant; lane smallfix9: it gets its own, from the 令132条 zoning of the
            // stored study (RoadZones.h), at the width the zone crossed by this view gives that road.
            struct Slant {
              double start = 0, datumZ = 0, slope = 0, applicationMm = 0;
              std::string label, note;
            };
            std::optional<Slant> slant;
            if (seen->first && spec.roadSlant && spec.roadSlant->slope > 0 && spec.roadSlant->applicationMm > 0) {
              const auto& s = *spec.roadSlant;
              char text[96];
              std::snprintf(text, sizeof text, "道路斜線（勾配 %g、適用距離 %.0f m）", s.slope, s.applicationMm / 1000.0);
              char note[400];
              std::snprintf(note, sizeof note,
                            "道路斜線：高さの検討に入力した値（勾配 %g、適用距離 %.1f m、建物の後退 %.3f m）による。%s",
                            s.slope, s.applicationMm / 1000.0, s.setbackMm / 1000.0, doc::lawNotJudgedAside());  // lane persona5
              slant = Slant{road.widthMm + s.setbackMm, s.datumZ, s.slope, s.applicationMm, text, note};
            } else if (!seen->first && spec.roadSlant) {
              if (!zoningRead) {
                zoningRead = true;
                zoning = doc::savedRoadZoning(document);
              }
              if (zoning && zoning->slope > 0 && zoning->applicationMm > 0)
                if (auto zoned = zonedRoadSlant(*zoning, *edge, spec)) {
                  const auto& [r, use] = *zoned;
                  const auto metresText = [](double mm) {
                    char b[32];
                    std::snprintf(b, sizeof b, "%.2f", mm / 1000.0);
                    std::string t = b;
                    while (t.back() == '0') t.pop_back();
                    if (t.back() == '.') t.pop_back();
                    return t;
                  };
                  char text[160];
                  std::snprintf(text, sizeof text, "道路斜線（%s、勾配 %g、適用距離 %.0f m）", r->name.c_str(), zoning->slope,
                                zoning->applicationMm / 1000.0);
                  // One line (a longer one left its last 「。」 alone on the next line in 例題I's west elevation).
                  std::string note = "道路斜線（" + r->name + "）：令132条の区域で幅員 " + metresText(use.widthMm) + " m とみなす（道路 " +
                                     metresText(r->widthMm) + " m、建物の後退 " + metresText(r->setbackMm) +
                                     " m、保存した高さの検討）。" + doc::lawNotJudgedAside();  // lane persona5
                  slant = Slant{use.widthMm + use.parkMm + r->setbackMm, r->roadZMm, zoning->slope, zoning->applicationMm, text,
                                note};
                }
            }
            if (slant) {
              const Slant& s = *slant;
              const double start = s.start;  // across, from the site-side boundary outwards
              double run = s.applicationMm;
              // Up to a little above the building, but at least past the building's face on the road side (where
              // the slant is read against it), and never past the application distance.
              const double cap = std::max(top, *gl) + 2000.0;
              const double perAcross = uAt(1.0) - uAt(0.0);  // view u per mm across
              double nearAcross = 0;
              if (std::abs(perAcross) > 1e-9)
                nearAcross = std::max((left - uAt(0.0)) / perAcross, (rightmost - uAt(0.0)) / perAcross);
              nearAcross = std::min(nearAcross, 0.0);  // the building is on the site side (across <= 0)
              const double toBuilding = start - nearAcross + 1000.0;
              run = std::min(s.applicationMm, std::max(toBuilding, (cap - s.datumZ) / s.slope));
              const auto vAt = [&](double z) {
                return proj.uv(gp_Pnt(spec.frame.Location().X(), spec.frame.Location().Y(), z)).Y();
              };
              if (run > 0) {
                const gp_Pnt2d from(uAt(start), vAt(s.datumZ)), to(uAt(start - run), vAt(s.datumZ + run * s.slope));
                view.items.push_back(line(Pen::HeightLimit, from, to));
                Item label;
                label.kind = Item::Kind::Text;
                label.pen = Pen::HeightLimit;
                label.text = s.label;
                label.height = 2.5;
                label.hAlign = 1;
                label.vAlign = 0;
                label.angle = std::atan2(to.Y() - from.Y(), to.X() - from.X());
                if (label.angle > M_PI / 2) label.angle -= M_PI;
                if (label.angle < -M_PI / 2) label.angle += M_PI;
                label.points = {gp_Pnt2d((from.X() + to.X()) / 2, (from.Y() + to.Y()) / 2 + 1.0 * sp)};
                view.items.push_back(std::move(label));
                view.calculationNotes.push_back(s.note);
                u0 = std::min({u0, from.X(), to.X()});
                u1 = std::max({u1, from.X(), to.X()});
              }
            }
            Item name;
            name.kind = Item::Kind::Text;
            name.pen = Pen::Text;
            name.text = roadName(road.kind);
            name.height = 3.0;
            name.hAlign = 1;
            name.vAlign = 0;
            name.points = {gp_Pnt2d((ua + ub) / 2, v + 1.5 * sp)};
            // docs/369: a name wider than the road (a narrow road, a long kind) ran across its boundaries: the kind
            // goes on a second line, smaller as far as 2 mm when it is still too wide.
            const auto paperWidth = [](const std::string& s, double height) {
              double n = 0;
              for (std::size_t i = 0; i < s.size(); ++i) {
                const unsigned char c = static_cast<unsigned char>(s[i]);
                if ((c & 0xC0) == 0x80) continue;
                n += c >= 0xE0 ? 1.0 : 0.6;
              }
              return n * height;
            };
            const double room = std::abs(ub - ua) / sp - 1.0;  // paper mm between the boundaries, a little clear
            if (!road.kind.empty() && paperWidth(name.text, name.height) > room) {
              Item kind = name;
              // lane drawcheck: a kind with its own brackets (「…道路（架空）」) in 〔〕, not in （） again: nested, its last line
              // read 「（架空））」. As wide as before, so it is broken into lines as before.
              kind.text = road.kind.find("（") != std::string::npos || road.kind.find("(") != std::string::npos ? "〔" + road.kind + "〕"
                                                                                                                 : "（" + road.kind + "）";
              // lane drawcheck §11 (small_text): never under the readable height (was 2 mm); a kind still too wide is broken into
              // lines below, as before.
              kind.height = std::clamp(room / std::max(paperWidth(kind.text, 1.0), 1e-9), doc::kReadableTextHeight, 3.0);
              name.text = "前面道路";
              // docs/lanes/gfix.md (例題G 5): still too wide at 2 mm (a 4 m road at 1:150 with a long kind): the kind
              // on as many lines as it takes, each within the road (broken between characters, before a "（" where
              // one is near), the last on the ground line's level as before.
              std::vector<std::string> lines;
              if (paperWidth(kind.text, kind.height) > room) {
                std::string current;
                for (std::size_t i = 0; i < kind.text.size();) {
                  const unsigned char c = static_cast<unsigned char>(kind.text[i]);
                  const std::size_t n = c >= 0xF0 ? 4 : c >= 0xE0 ? 3 : c >= 0xC0 ? 2 : 1;
                  const std::string ch = kind.text.substr(i, n);
                  if (!current.empty() && paperWidth(current + ch, kind.height) > room) {
                    // Back to the last "（" in the line when it leaves at least half the line.
                    const std::size_t open = current.rfind("（");
                    if (open != std::string::npos && open > 0 && paperWidth(current.substr(0, open), kind.height) >= room / 2) {
                      lines.push_back(current.substr(0, open));
                      current = current.substr(open);
                    } else {
                      lines.push_back(current);
                      current.clear();
                    }
                  }
                  current += ch;
                  i += n;
                }
                if (!current.empty()) lines.push_back(current);
              } else {
                lines.push_back(kind.text);
              }
              double above = 1.5;
              for (auto line = lines.rbegin(); line != lines.rend(); ++line) {
                Item part = kind;
                part.text = *line;
                part.points = {gp_Pnt2d((ua + ub) / 2, v + above * sp)};
                above += kind.height + 0.6;
                view.items.push_back(std::move(part));
              }
              name.points = {gp_Pnt2d((ua + ub) / 2, v + (above + 0.4) * sp)};
            }
            // Lane drawcheck §11 (例題I の B-B 断面図・東・西立面図): the uprights' names written down from their tops reached
            // the road's words by the ground on a low house (a one-storey's uprights are short, 「道路境界線（向かい側）」 27 mm
            // long, on the road's side of its line): the uprights stand up so far that each name's foot is 1 mm over the
            // road's name.
            {
              const double wordsTop = name.points.front().Y() + name.height * sp;
              double lift = 0;
              for (const auto& [l, t] : uprightItems) {
                const Item& word = view.items[t];
                const double foot = word.points.front().Y() - paperWidth(word.text, word.height) * sp;
                lift = std::max(lift, wordsTop + 1.0 * sp - foot);
              }
              if (lift > 0)
                for (const auto& [l, t] : uprightItems) {
                  view.items[l].points.back().SetY(view.items[l].points.back().Y() + lift);
                  view.items[t].points.front().SetY(view.items[t].points.front().Y() + lift);
                }
            }
            view.items.push_back(std::move(name));
          }
        }
        // docs/320: the site's boundary where this view meets it (a section: where the cut crosses the outline; an
        // elevation: the outline's ends), upright from the ground with its name, as the height limits start there.
        {
          {
            const std::vector<double> us = siteBoundaryUs();
            const double h = std::max(top - *gl, 3000.0) * 0.5;
            const double vTop = proj.uv(gp_Pnt(spec.frame.Location().X(), spec.frame.Location().Y(), *gl + h)).Y();
            for (const double u : us) {
              if (std::any_of(drawnBoundaries.begin(), drawnBoundaries.end(), [&](double d) { return std::abs(d - u) < 1.0; }))
                continue;
              // Lane houses3 (家 A-6): an elevation's site end that is a corner of the road's own side is that boundary, drawn as
              // the 道路境界線 at the side's middle: a second upright 0.5 m off it stood in the road on a site out of square.
              if (spec.kind == ViewKind::Elevation &&
                  std::any_of(roadEdges.begin(), roadEdges.end(), [&](const auto& e) { return u > e.first - 1.0 && u < e.second + 1.0; }))
                continue;
              // Lane sitedraw (例題H の抜け 13): a boundary within a few mm (paper) of one drawn with its name (a 2項 road's
              // boundary at the site's end, a slanting side): its line, without a second name over the first.
              const bool named = std::any_of(drawnBoundaries.begin(), drawnBoundaries.end(),
                                             [&](double d) { return std::abs(d - u) < 4.0 * sp; });
              drawnBoundaries.push_back(u);
              view.items.push_back(line(Pen::Boundary, gp_Pnt2d(u, v), gp_Pnt2d(u, vTop)));
              if (named) continue;
              Item name;
              name.kind = Item::Kind::Text;
              name.pen = Pen::Text;
              name.text = "敷地境界線";
              name.height = 2.5;
              name.angle = M_PI / 2;
              name.hAlign = 2;
              name.vAlign = 2;
              name.points = {gp_Pnt2d(u + 0.6 * sp, vTop)};
              view.items.push_back(std::move(name));
              u0 = std::min(u0, u - 5.0 * sp);
              u1 = std::max(u1, u + 5.0 * sp);
            }
          }
        }
        detail::addZoneBorderOnSection(document, spec, v, proj.uv(gp_Pnt(spec.frame.Location().X(), spec.frame.Location().Y(), std::max(top, *gl) + 7.0 * sp)).Y(), view);  // lane permitread3
        const std::vector<bool> fencesNamed = spec.withoutSite ? std::vector<bool>{} : detail::addElevationSiteMarks(document, spec, *gl, left, rightmost, view, u0, u1);  // lane sitedraw
        detail::addDistrictElevationMarks(document, spec, view, fencesNamed);  // lane district2
        const auto groundLine = [&](const gp_Pnt2d& a, const gp_Pnt2d& b) {  // lane plainelev1: heavier than the cut
          Item i = line(Pen::Ground, a, b);
          if (spec.plainWay) i.width = detail::kGroundWidth;
          return i;
        };
        // Lane tablefix 2: the ground as measured round the building (GroundProfile.cpp), else the GL's level line.
        const detail::GroundProfile ground = detail::groundProfile(document, spec, *gl, siteDatumZ(document), u0, u1);
        for (std::size_t i = 0; i + 1 < ground.line.size(); ++i) {
          const gp_Pnt2d &a = ground.line[i], &b = ground.line[i + 1];
          double from = a.X(), to = b.X();
          for (const RoadGround& r : roadGrounds) (r.direction > 0 ? to = std::min(to, r.u) : from = std::max(from, r.u));
          if (!(to > from)) continue;
          const auto at = [&](double u) { return v + a.Y() + (b.X() > a.X() ? (b.Y() - a.Y()) * (u - a.X()) / (b.X() - a.X()) : 0.0) - *gl; };
          view.items.push_back(groundLine( gp_Pnt2d(from, at(from)), gp_Pnt2d(to, at(to))));
        }
        if (spec.plainWay && spec.kind == ViewKind::Elevation) {  // lane plainelev1: the footings under the ground are not seen
          std::vector<gp_Pnt2d> surface;
          for (const gp_Pnt2d& p : ground.line) surface.emplace_back(p.X(), v + p.Y() - *gl);
          detail::cutAtGround(view.items, bodyLinesFrom, bodyLinesTo, surface);
        }
        const auto roadAt = [&](double u) -> const RoadGround* {
          for (const RoadGround& r : roadGrounds)
            if ((u - r.u) * r.direction > 0) return &r;
          return nullptr;
        };
        for (const RoadGround& r : roadGrounds) {
          const double end = r.direction > 0 ? u1 : u0, site = v + ground.at(r.u) - *gl;
          if (std::abs(site - r.v) > 0.5) view.items.push_back(groundLine( gp_Pnt2d(r.u, site), gp_Pnt2d(r.u, r.v)));
          view.items.push_back(groundLine( gp_Pnt2d(std::min(r.u, end), r.v), gp_Pnt2d(std::max(r.u, end), r.v)));
        }
        // A section along the road (not across it): the height among the notes.
        if (spec.kind == ViewKind::Section && !spec.insulation && !spec.withoutSite && roadGrounds.empty())
          if (const auto& site = document.settings().siteBoundary; site && site->road)
            view.calculationNotes.push_back("前面道路の" + roadSurfaceWords(document, *site->road, *gl) + "（この断面は道路を横切らない）");
        // Past the building's ends, under the line, put where nothing is drawn when the sheet is laid out. Between them the
        // spans and the foundation's lines leave no place by the line: the note gives those heights with their points.
        // Lane drawpolish3: a point at a road's boundary has its words on the site's side of it (in the road they read as the
        // road's height: 例題E・F・N の立面図「地盤 +150」).
        const auto wordsAt = [&](double u) {
          for (const RoadGround& r : roadGrounds)
            if (std::abs(u - r.u) < 9.0 * sp || (u - r.u) * r.direction > 0) return r.u - r.direction * 9.0 * sp;
          return u;
        };
        for (auto [at, words] : ground.labels) {
          if (at.X() >= left && at.X() <= rightmost) {  // lane sheeteyes2: under a balcony or an eave past the walls: beyond it, where the ground goes on level
            for (const double u : at.X() - left < rightmost - at.X() ? std::array<double, 2>{left - 300.0, rightmost + 300.0} : std::array<double, 2>{rightmost + 300.0, left - 300.0})
              if (u > u0 && u < u1 && !roadAt(u) && std::abs(ground.at(u) - at.Y()) < 1.0) {
                at.SetX(u);
                break;
              }
          }
          if (at.X() < left || at.X() > rightmost) view.bracingMarks.push_back(View::BracingMark::led(gp_Pnt2d(wordsAt(at.X()), v + at.Y() - *gl - 4.5 * sp), gp_Pnt2d(at.X(), v + at.Y() - *gl), words, 2.5));
        }
        if (!ground.note.empty()) view.calculationNotes.push_back(ground.note);
        if (spec.kind == ViewKind::Section && !spec.insulation && !spec.withoutSite)  // lane tablefix 9: the whole of it on the sections
          if (const std::string cliff = doc::cliffSectionNote(document); !cliff.empty()) view.calculationNotes.push_back(cliff);
        if (spec.kind == ViewKind::Section && !spec.insulation && !spec.withoutSite)  // lane permitreview2 (規則1条の3 表二（十六）)
          if (std::string under = doc::underfloorSectionNote(document); !under.empty()) view.calculationNotes.push_back(std::move(under));
        // The symbol only past the building's ends: under the building the span dimensions are read. Lane marks1: at 1:50 and larger
        // (MaterialMark.h); on a smaller drawing the thick line alone is the ground.
        if (sp <= kMarkedScale)
          for (const auto& [from, to] : {std::make_pair(u0, left), std::make_pair(rightmost, u1)})
            for (std::size_t i = 0; i + 1 < ground.line.size(); ++i) {
              const gp_Pnt2d &a = ground.line[i], &b = ground.line[i + 1];
              double lo = std::max(a.X(), from), hi = std::min(b.X(), to);
              for (const RoadGround& r : roadGrounds) (r.direction > 0 ? hi = std::min(hi, r.u) : lo = std::max(lo, r.u));
              if (hi - lo < 1.0) continue;
              const auto on = [&](double u) { return gp_Pnt2d(u, v + a.Y() + (b.Y() - a.Y()) * (u - a.X()) / (b.X() - a.X()) - *gl); };
              for (Item& m : markItems(groundMark({on(lo), on(hi)}, sp))) view.items.push_back(std::move(m));
              view.hatchPatterns.insert(patternOf(MarkOf::Ground));
            }
      }
    }
    {
      const double sp = spec.paperScale > 0 ? spec.paperScale : 100.0;
    // docs/300: the roof's pitch (寸勾配) beside each slope seen sideways: a small right triangle with
    // its long side along the slope, "10" under it and the rise beside it, as elevations write 4/10.
    const gp_Dir viewer = spec.frame.Direction();
    const gp_Dir rightward = spec.frame.XDirection();
    for (const doc::Object& o : document.objects()) {
      if (o.shape.IsNull() || !document.isVisible(o.id)) continue;
      const auto kind = o.attributes.find("kind");
      if (kind == o.attributes.end() || kind->second != "roof") continue;
      double pitch = 4.0;
      if (const auto stored = o.attributes.find("roof_spec"); stored != o.attributes.end()) {
        const auto j = nlohmann::json::parse(stored->second, nullptr, false);
        if (j.is_object() && j.contains("pitch") && j.at("pitch").is_number()) pitch = j.at("pitch").get<double>();
      }
      if (!(pitch > 0)) continue;
      // Lane sectab (例題H の 2 回目の比べ 申3): the marks on what this drawing shows of the roof. A section: a roof the cut
      // goes through, its slopes the cut crosses (a roof wholly past the cut stands behind the rooms cut, one before it
      // is gone). An elevation: its slopes and ends seen, nothing else of the building before them (a lower roof behind
      // the storey above or the building's other side, e.g. one cut away under the storey above, is not written on
      // the walls in front of it).
      const bool section = spec.kind == ViewKind::Section;
      const auto depthOf = [&](const gp_Pnt& p) { return proj.local(p).Z(); };  // towards the viewer; the cut at 0
      const auto shown = [&](const gp_Pnt& p) {
        return detail::seenFromViewer(document, p, viewer, o.id, section ? std::max(0.0, -depthOf(p)) : 1e7);
      };
      if (section) {
        double d0 = 1e300, d1 = -1e300;
        for (TopExp_Explorer v(document.worldShape(o), TopAbs_VERTEX); v.More(); v.Next()) {
          const double d = depthOf(BRep_Tool::Pnt(TopoDS::Vertex(v.Current())));
          d0 = std::min(d0, d), d1 = std::max(d1, d);
        }
        if (!(d0 < -kOnPlane && d1 > kOnPlane)) continue;
      }
      struct PitchAt {
        gp_Pnt2d at;     // the slope's centre
        int falls;       // which way the slope falls (+1: to the right)
        double u0, u1;   // docs/lanes/gfix.md: the slope's run across the view
      };
      std::vector<PitchAt> marks;
      for (TopExp_Explorer f(document.worldShape(o), TopAbs_FACE); f.More(); f.Next()) {
        const TopoDS_Face face = TopoDS::Face(f.Current());
        BRepAdaptor_Surface surface(face);
        if (surface.GetType() != GeomAbs_Plane) continue;
        gp_Dir n = surface.Plane().Axis().Direction();
        if (face.Orientation() == TopAbs_REVERSED) n.Reverse();
        if (n.Z() < 0.1 || n.Z() > 0.99) continue;  // the upper slopes only
        if (doc::roofOpeningSide(o, face, document.worldTransform(o))) continue;  // docs/lanes/roofparts1.md
        const gp_Vec h(n.X(), n.Y(), 0.0);
        if (std::abs(h.Normalized().Dot(gp_Vec(viewer))) > 0.2) continue;  // not seen sideways here
        GProp_GProps props;
        BRepGProp::SurfaceProperties(face, props);
        if (section) {  // a slope the cut crosses
          double d0 = 1e300, d1 = -1e300;
          for (TopExp_Explorer v(face, TopAbs_VERTEX); v.More(); v.Next()) {
            const double d = depthOf(BRep_Tool::Pnt(TopoDS::Vertex(v.Current())));
            d0 = std::min(d0, d), d1 = std::max(d1, d);
          }
          if (!(d0 < -kOnPlane && d1 > kOnPlane)) continue;
        } else if (!shown(props.CentreOfMass())) {
          continue;
        }
        const gp_Pnt2d at = proj.uv(props.CentreOfMass());
        const int falls = h.Dot(gp_Vec(rightward)) > 0 ? 1 : -1;
        double u0 = at.X(), u1 = at.X();
        for (TopExp_Explorer v(face, TopAbs_VERTEX); v.More(); v.Next()) {
          const double u = proj.uv(BRep_Tool::Pnt(TopoDS::Vertex(v.Current()))).X();
          u0 = std::min(u0, u);
          u1 = std::max(u1, u);
        }
        bool near = false;
        for (const auto& m : marks) near |= m.falls == falls;
        if (!near) marks.push_back({at, falls, u0, u1});
      }
      // docs/301: the overhangs (軒の出・けらばの出): from the lines the roof bears on (the walls' centre
      // lines, the roof's outline) to the roof's ends, above the roof, as the submitted elevations give them.
      if (const auto stored = o.attributes.find("roof_spec"); stored != o.attributes.end()) {
        const auto j = nlohmann::json::parse(stored->second, nullptr, false);
        if (j.is_object() && j.contains("outline") && j.at("outline").is_array()) {
          double o0 = 1e300, o1 = -1e300;
          const gp_Trsf w = document.worldTransform(o);
          for (const auto& corner : j.at("outline")) {
            if (!corner.is_array() || corner.size() < 2) continue;
            const gp_Pnt p = gp_Pnt(corner[0].get<double>(), corner[1].get<double>(), 0).Transformed(w);
            const double u = proj.uv(gp_Pnt(p.X(), p.Y(), 0)).X();
            o0 = std::min(o0, u);
            o1 = std::max(o1, u);
          }
          const Bnd_Box rb = document.worldBounds(o);
          if (o1 > o0 && !rb.IsVoid()) {
            double x0, y0, z0, x1, y1, z1;
            rb.Get(x0, y0, z0, x1, y1, z1);
            double r0 = 1e300, r1 = -1e300;
            for (double x : {x0, x1})
              for (double y : {y0, y1}) {
                const double u = proj.uv(gp_Pnt(x, y, 0)).X();
                r0 = std::min(r0, u);
                r1 = std::max(r1, u);
              }
            const double v = proj.uv(gp_Pnt(spec.frame.Location().X(), spec.frame.Location().Y(), z1)).Y();
            const auto grouped = [](double value) {
              char buf[32];
              std::snprintf(buf, sizeof buf, "%.0f", value);
              std::string d = buf;
              for (int i = static_cast<int>(d.size()) - 3; i > 0; i -= 3) d.insert(static_cast<std::size_t>(i), ",");
              return d;
            };
            // Lane sectab (申3): an end's overhang where that end is seen (its corner nearest the viewer, in an elevation).
            const auto endSeen = [&](bool low) {
              if (section) return true;
              std::optional<gp_Pnt> best;
              for (TopExp_Explorer v(document.worldShape(o), TopAbs_VERTEX); v.More(); v.Next()) {
                const gp_Pnt p = BRep_Tool::Pnt(TopoDS::Vertex(v.Current()));
                const double u = proj.uv(p).X();
                if (std::abs(u - (low ? r0 : r1)) > 1.0) continue;
                if (!best || depthOf(p) > depthOf(*best)) best = p;
              }
              return !best || shown(*best);
            };
            // Lane hlast (例題H の 3 回目の比べ 申3): at the eave's height at that end (the top of the roof's edge there), not at
            // the roof's highest point: a lean-to's overhang seen past the building's end was written at the storey
            // above's wall height, in the air. Above it by 5 mm and by what the slope rises over the overhang, so the line
            // stays over the roof's top between the wall's line and the eave.
            const auto eaveV = [&](bool low) {
              const double end = low ? r0 : r1;
              double zLow = 1e300;
              std::vector<double> zs;
              for (TopExp_Explorer ex(document.worldShape(o), TopAbs_VERTEX); ex.More(); ex.Next()) {
                const gp_Pnt p = BRep_Tool::Pnt(TopoDS::Vertex(ex.Current()));
                if (std::abs(proj.uv(p).X() - end) > 1.0) continue;
                zs.push_back(p.Z());
                zLow = std::min(zLow, p.Z());
              }
              if (zs.empty()) return v;
              double zEave = zLow;  // the edge's top: the highest of the end's points within a roof's thickness of its lowest
              for (const double z : zs)
                if (z <= zLow + 400.0) zEave = std::max(zEave, z);
              return proj.uv(gp_Pnt(spec.frame.Location().X(), spec.frame.Location().Y(), std::min(zEave, z1))).Y();
            };
            if (o0 - r0 > 1.0 && endSeen(true)) {
              const double ve = eaveV(true);
              view.dimensions.push_back({gp_Pnt2d(r0, ve), gp_Pnt2d(o0, ve), gp_Vec2d(0, 5.0 * sp + (o0 - r0) * pitch / 10.0), grouped(o0 - r0)});
            }
            if (r1 - o1 > 1.0 && endSeen(false)) {
              const double ve = eaveV(false);
              view.dimensions.push_back({gp_Pnt2d(o1, ve), gp_Pnt2d(r1, ve), gp_Vec2d(0, 5.0 * sp + (r1 - o1) * pitch / 10.0), grouped(r1 - o1)});
            }
          }
        }
      }
      const double leg = 6.0 * sp;
      std::vector<Item> inTheWay;
      for (const auto& [centre, falls, su0, su1] : marks) {
        // docs/lanes/gfix.md (例題G 3): where the mark is clear of the lines already drawn (a hipped roof seen from its
        // side has its hips and the lower roof's lines round the slope's centre): along the slope (keeping its height
        // above it) and further up, within the slope's run; else where it was.
        char pitchText[16];
        std::snprintf(pitchText, sizeof pitchText, "%g", std::round(pitch * 100) / 100);
        const double riseText = 2.5 * 0.6 * static_cast<double>(std::strlen(pitchText));  // paper mm
        const auto clearAt = [&](const gp_Pnt2d& b) {
          const double x0 = std::min(b.X(), b.X() + falls * leg) - (falls < 0 ? 0.0 : (0.8 + riseText) * sp),
                       x1 = std::max(b.X(), b.X() + falls * leg) + (falls < 0 ? (0.8 + riseText) * sp : 0.0);
          const double y0 = b.Y() - (0.6 + 2.5) * sp, y1 = b.Y() + leg * pitch / 10.0;
          Item box;
          box.kind = Item::Kind::Text;
          box.height = (y1 - y0) / sp;
          box.text.assign(static_cast<std::size_t>(std::ceil((x1 - x0) / sp / (0.6 * box.height))), '0');
          box.hAlign = 1;
          box.vAlign = 1;
          box.points = {gp_Pnt2d((x0 + x1) / 2, (y0 + y1) / 2)};
          // Its numbers as they will be written ("10" under it, the rise beside it): what a reader must see clear first.
          Item ten;
          ten.kind = Item::Kind::Text;
          ten.text = "10";
          ten.height = 2.5;
          ten.hAlign = 1;
          ten.vAlign = 2;
          ten.points = {gp_Pnt2d(b.X() + falls * leg / 2, b.Y() - 0.6 * sp)};
          Item rise = ten;
          rise.text = pitchText;
          rise.hAlign = falls > 0 ? 2 : 0;
          rise.vAlign = 1;
          rise.points = {gp_Pnt2d(b.X() - falls * 0.8 * sp, b.Y() + leg * pitch / 20.0)};
          int hits = 0;  // the lines and words it would be written over: 100 for each over its numbers
          std::vector<Item> one(1);
          for (const Item& i : inTheWay) {
            one.front() = i;
            if (!textIsClear(ten, one, sp, 0.3) || !textIsClear(rise, one, sp, 0.3)) hits += 100;
            else if (!textIsClear(box, one, sp, 0.5)) ++hits;
          }
          return hits;
        };
        gp_Pnt2d at = centre;
        {
          // The lines the sheet stops short of words (grid, level, hidden, fire spread, height limit) are not in the way.
          inTheWay.clear();
          for (const Item& i : view.items)
            if (i.pen != Pen::Grid && i.pen != Pen::Level && i.pen != Pen::Hidden && i.pen != Pen::FireLimit3 &&
                i.pen != Pen::FireLimit5 && i.pen != Pen::HeightLimit && i.pen != Pen::HeightReview)
              inTheWay.push_back(i);
          // Lane hlast: and the dimensions drawn with the sheet (the overhangs now at their eaves, beside the slopes):
          // their lines and values.
          for (const DimensionMark& d : view.dimensions) {
            const gp_Pnt2d da(d.a.XY() + d.offset.XY()), db(d.b.XY() + d.offset.XY());
            for (const auto& [p, q] : {std::pair{d.a, da}, std::pair{d.b, db}, std::pair{da, db}}) inTheWay.push_back(line(Pen::Dimension, p, q));
            Item value;
            value.kind = Item::Kind::Text;
            value.text = d.text;
            value.height = view.dimensionTextHeight;
            value.hAlign = 1;
            value.vAlign = 1;
            value.points = {gp_Pnt2d((da.X() + db.X()) / 2, (da.Y() + db.Y()) / 2 + (1.0 + view.dimensionTextHeight / 2) * sp)};
            inTheWay.push_back(std::move(value));
          }
          // Along the whole run of the slope and on past its low end, the eave (a lower roof under the storey above has
          // the storey's lines over the middle of its slopes, room past the eave), never past its high end (that climbs
          // beside the roof above, and would be read as that roof's); close over it first, then up to 16 mm above it;
          // where nothing is clear, where the fewest lines are under it.
          const double lo = su0 - centre.X() - (falls < 0 ? 4.0 * leg : 0.0);
          const double hi = su1 - centre.X() + (falls > 0 ? 4.0 * leg : 0.0);
          int best = -1;
          for (const double up : {7.0, 4.0, 10.0, 13.0, 16.0}) {
            for (int k = 0; k <= 60 && best != 0; ++k) {
              const double dx = (k % 2 ? 1.0 : -1.0) * ((k + 1) / 2) * leg * 0.75;
              if (dx < std::min(lo, 0.0) - 1e-9 || dx > std::max(hi, 0.0) + 1e-9) continue;
              // Past the eave at the eave's height (not on down the slope's line, onto the wall under it).
              const double along = std::clamp(dx, std::min(su0 - centre.X(), 0.0), std::max(su1 - centre.X(), 0.0));
              const gp_Pnt2d c(centre.X() + dx, centre.Y() - falls * along * pitch / 10.0);
              const gp_Pnt2d b(c.X() - falls * leg / 2, c.Y() + up * sp);
              const int hits = clearAt(b);
              if (best < 0 || hits < best) {
                best = hits;
                at = gp_Pnt2d(c.X(), c.Y() + (up - 7.0) * sp);
              }
            }
            if (best == 0) break;
          }
        }
        const gp_Pnt2d base(at.X() - falls * leg / 2, at.Y() + 7.0 * sp);  // above the slope
        const gp_Pnt2d corner(base.X() + falls * leg, base.Y());
        const gp_Pnt2d top(base.X(), base.Y() + leg * pitch / 10.0);
        Item triangle;
        triangle.kind = Item::Kind::Polyline;
        triangle.pen = Pen::Dimension;
        triangle.closed = true;
        triangle.points = {top, base, corner};
        view.items.push_back(std::move(triangle));
        Item ten;
        ten.kind = Item::Kind::Text;
        ten.pen = Pen::Dimension;
        ten.text = "10";
        ten.height = 2.5;
        ten.hAlign = 1;
        ten.vAlign = 2;
        ten.points = {gp_Pnt2d((base.X() + corner.X()) / 2, base.Y() - 0.6 * sp)};
        view.items.push_back(ten);
        Item rise = ten;
        char value[16];
        std::snprintf(value, sizeof value, "%g", std::round(pitch * 100) / 100);
        rise.text = value;
        rise.hAlign = falls > 0 ? 2 : 0;
        rise.vAlign = 1;
        rise.points = {gp_Pnt2d(base.X() - falls * 0.8 * sp, (base.Y() + top.Y()) / 2)};
        view.items.push_back(rise);
      }
    }
    }
  }
  if (spec.levels && spec.kind != ViewKind::Plan) {
    // Lane hdraw (例題H の最後の比べ #17): a frame's own levels are named after it ("木造架構 1 2FL"); with one frame in the
    // model its name is left off the sheet (2FL), with more it stays (which frame's 2FL).
    // Lane hdraw (例題H の最後の比べ #6): one ±0 for the set: when the site's ground gives its datum's height in the model, the
    // levels are written from that datum, as the site plan's points are (熊本の作成例 0-7: GL+400 over the road's ±0).
    const std::string basis = dimensionBasis.empty() ? std::string() : "。" + dimensionBasis;  // lane drawfix2 (D-11)
    if (detail::frameElevation(spec)) {  // lane plainframe1: from the design GL (plainNotes says how far the site's datum is)
      view.levelDatum = "設計GL";
    } else if (doc::drawingChoices(document).levelDatum == "building_gl") {  // lane layout (docs/406 その 14 の 2)
      view.calculationNotes.push_back("高さの ±0：建物の周りの GL" + basis);
      view.levelDatum = "建物の周りの GL";  // lane look2
    } else if (const auto& site = document.settings().siteBoundary; site && site->ground && site->ground->datumZ) {
      view.calculationNotes.push_back("高さの ±0：" + (site->ground->datum.empty() ? std::string("敷地の基準点") : site->ground->datum) + "（配置図と同じ）" + basis);
      view.levelDatum = (site->ground->datum.empty() ? std::string("敷地の基準点") : site->ground->datum) + "（配置図と同じ）";
    } else {
      if (!dimensionBasis.empty()) view.calculationNotes.push_back(dimensionBasis);
      // Lane look2: the heights are from the model's 0; said as 「GL」 only when a GL is there (else nothing, as before).
      for (const doc::FloorLevel& l : document.settings().levels)
        if (doc::isGroundLevelName(l.name) && std::abs(l.elevation - siteDatumZ(document)) < 0.5) view.levelDatum = "GL";
    }
    // Lane draw4 (製図レビュー 3 N-6, docs/406 その 12 の 2 ④): an elevation writes the GL and the floors' FL (its height
    // dimensions the 軒の高さ and 最高の高さ); the 基礎天端・土台天端 and a frame's other levels are the sections' and the
    // 矩計図's, unless the person chose every level (drawing choice elevation_levels "all").
    const bool everyLevel = spec.kind != ViewKind::Elevation || doc::drawingChoices(document).elevationLevels == "all";
    const auto onElevation = [](const std::string& name) {
      return doc::isFloorLevelName(name) || doc::floorLevelStorey(name) != 0 || name.find("GL") != std::string::npos || name.find("地盤面") != std::string::npos;
    };
    for (const doc::FloorLevel& l : document.settings().levels) {
      LevelMark m;
      m.v = proj.uv(gp_Pnt(spec.frame.Location().X(), spec.frame.Location().Y(), l.elevation)).Y();
      m.name = l.name;
      m.elevation = l.elevation - (detail::frameElevation(spec) ? detail::framingDatumZ(document) : siteDatumZ(document));  // lane hdraw: from the site plan's ±0; lane plainframe1
      m.name = doc::levelLabel(document, m.name);  // lane basestd1: kept where two levels have the label
      if (!everyLevel && !onElevation(m.name)) continue;
      view.levels.push_back(m);
    }
    if (detail::frameElevation(spec)) {  // lane plainframe1: the 軒高 and the 最高の高さ, as the elevations have them
      double top = -1e300;
      for (const doc::Object& o : document.objects()) {
        const auto kind = o.attributes.find("kind");
        if (kind == o.attributes.end() || kind->second != "roof" || o.shape.IsNull() || !document.isVisible(o.id)) continue;
        if (const Bnd_Box b = document.worldBounds(o); !b.IsVoid()) top = std::max(top, b.CornerMax().Z());
      }
      const auto add = [&](const char* name, double z) {
        LevelMark m;
        m.v = proj.uv(gp_Pnt(spec.frame.Location().X(), spec.frame.Location().Y(), z)).Y();
        m.name = name;
        m.elevation = z - detail::framingDatumZ(document);
        m.height = true;
        view.levels.push_back(m);
      };
      if (const auto eave = doc::eaveBeamTopZ(document)) add("軒高", *eave);
      if (top > -1e299) add("最高の高さ", top);
    }
  }
  // docs/334: the room tags' line blocks and the devices drawn, so a tag can step off a device.
  struct TagBlock {
    std::size_t first, count;
    doc::ObjectId room;  // docs/354
    gp_Pnt2d at;         // the room's marker
  };
  std::vector<TagBlock> tagBlocks;
  // Lane doma: the placing of the room tags (docs/354), once where it always was and once more after the marks drawn
  // later (the bracing marks beside the walls): a tag stepped aside (off an earth floor's step, say) is not left on one.
  std::function<void()> placeRoomTags;
  bool roomTagsPlaced = false;
  if (spec.annotations) {
    std::optional<std::map<doc::ObjectId, std::string>> roomTags;
    std::map<doc::ObjectId, std::vector<std::string>> roomLines;  // docs/298
    std::map<doc::ObjectId, std::vector<gp_Pnt2d>> roomOutlines;
    std::vector<gp_Pnt2d> devicePoints;
    if (electrical) {  // lane light1: before the rooms' names are placed, which keep off them
      devicePoints = electrical->points;
      view.items.insert(view.items.end(), electrical->items.begin(), electrical->items.end());
    }
    std::vector<doc::RoomCeiling> roomCeilingList;
    bool roomCeilingsRead = false;
    for (const doc::Object& o : document.objects()) {
      if (!selected(document, o, spec) || o.attributes.count("grid_part")) continue;
      const gp_Trsf w = document.worldTransform(o);
      if (const auto* d = std::get_if<doc::LinearDimension>(&o.recipe.base)) {
        const gp_Pnt a = d->start.Transformed(w), b = d->end.Transformed(w);
        const gp_Vec off = d->offset.Transformed(w);
        // Only dimensions lying in the view's plane direction.
        if (std::abs(gp_Vec(a, b).Dot(gp_Vec(n))) > 1e-6 || std::abs(off.Dot(gp_Vec(n))) > 1e-6) continue;
        if (cutting && proj.local(a).Z() > kOnPlane) continue;
        if (cutting && spec.kind == ViewKind::Plan && spec.depth > 0 && proj.local(a).Z() < -spec.depth) continue;  // docs/251
        DimensionMark m;
        m.a = proj.uv(a);
        m.b = proj.uv(b);
        const gp_Pnt offEnd = proj.local(a.Translated(off));
        m.offset = gp_Vec2d(offEnd.X() - m.a.X(), offEnd.Y() - m.a.Y());
        m.text = d->text.empty() ? formatMm(a.Distance(b)) : d->text;
        view.dimensions.push_back(m);
      } else if (const auto* t = std::get_if<doc::TextNote>(&o.recipe.base)) {
        const gp_Pnt p = t->position.Transformed(w);
        // docs/lanes/fixtures.md: a sanitary fixture, on the plan of its storey (as a device), drawn at its true size.
        if (const auto kind = o.attributes.find("kind"); kind != o.attributes.end() && kind->second == "fixture") {
          if (spec.kind != ViewKind::Plan || !doc::storeyPlan(spec) || !spec.bracingFloor.empty() || spec.insulation) continue;
          const double cutZ = spec.frame.Location().Z();
          double nextFloor = cutZ + 3000.0;
          for (const doc::FloorLevel& l : document.settings().levels)
            if (doc::isFloorLevelName(l.name) && l.elevation > cutZ + 1.0) nextFloor = std::min(nextFloor, l.elevation);
          const double lowest = cutZ - (spec.depth > 0 ? spec.depth : 1500.0);
          if (p.Z() < lowest || p.Z() >= nextFloor) continue;
          const auto product = o.attributes.find("fixture_product");
          const doc::FixtureProduct* fixture = product == o.attributes.end() ? nullptr : doc::fixtureProduct(product->second);
          if (!fixture) continue;
          gp_Vec2d front(0, -1);
          if (const auto a = o.attributes.find("fixture_front"); a != o.attributes.end()) {
            double x = 0, y = 0;
            if (std::sscanf(a->second.c_str(), "%lf %lf", &x, &y) == 2 && std::hypot(x, y) > 1e-9) {
              const gp_Dir d = proj.localDir(gp_Dir(x, y, 0).Transformed(w));
              if (std::hypot(d.X(), d.Y()) > 1e-9) front = gp_Vec2d(d.X(), d.Y()).Normalized();
            }
          }
          const auto mirror = o.attributes.find("fixture_mirror");
          for (Item& item : fixtureSymbol(*fixture, proj.uv(p), front, mirror != o.attributes.end() && mirror->second == "1")) {
            if (spec.mep) item.rgb = 0;  // lane refcompare5: kept black by paleServicesUnderlay
            view.items.push_back(std::move(item));
          }
          continue;
        }
        // docs/334: a device, on the plan of its storey (from the floor the plan looks down to, up to the next floor
        // level above the cut), drawn as its symbol; on no other view.
        if (const auto kind = o.attributes.find("kind"); kind != o.attributes.end() && kind->second == "device") {
          doc::Document::readsDevices();
          if (spec.kind != ViewKind::Plan || !doc::storeyPlan(spec) || !spec.bracingFloor.empty() || spec.insulation) continue;
          // Lane light1: the lights, switches, outlets and air conditioners only on the 電灯・コンセント図, which has no others.
          if (const auto light = o.attributes.find("device"); electrical || (light != o.attributes.end() && doc::isLightDeviceKind(light->second))) continue;
          // Lane exterior3: the site's own on the 外構図; a 散水栓 on the work's services plan too.
          else if (light != o.attributes.end() && doc::isSiteDeviceKind(light->second) && !(light->second == "ground_tap" && spec.mep && spec.workInFull)) continue;
          const double cutZ = spec.frame.Location().Z();
          double nextFloor = cutZ + 3000.0;
          for (const doc::FloorLevel& l : document.settings().levels)
            if (doc::isFloorLevelName(l.name) && l.elevation > cutZ + 1.0) nextFloor = std::min(nextFloor, l.elevation);
          const double lowest = spec.mep ? doc::mepPlanLowest(document, cutZ, spec.depth) : cutZ - (spec.depth > 0 ? spec.depth : 1500.0);
          if (!roomCeilingsRead) roomCeilingList = doc::roomCeilings(document), roomCeilingsRead = true;
          const gp_Pnt inStorey(p.X(), p.Y(), doc::deviceStoreyZ(roomCeilingList, p));  // lane houses6a: under a 勾配天井
          if (inStorey.Z() < lowest || inStorey.Z() >= nextFloor) continue;
          // docs/lanes/gfix.md (例題G 1): not one above its room's ceiling (in the space over it; stage 3 asks).
          if (const auto ceiling = doc::ceilingOver(roomCeilingList, inStorey); ceiling && p.Z() > *ceiling + 1.0) continue;
          // Lane houses5: nor one of the storey below (a detector high on its ceiling, within the depth the plan looks down).
          if (doc::deviceOfStoreyBelow(roomCeilingList, inStorey, cutZ)) continue;
          const auto device = o.attributes.find("device");
          if (device == o.attributes.end() || device->second == doc::kCeilingHatchKind) continue;  // lane ceiling1: the 天井伏図's
          // Lane mep1: the services' points on the services plans (with the water heater), the others on the plans.
          if (spec.mep ? doc::mepSystemOf(device->second).empty() : doc::isMepDeviceKind(device->second)) continue;
          gp_Vec2d airflow(1, 0);
          if (const auto a = o.attributes.find("device_airflow"); a != o.attributes.end()) {
            double x = 0, y = 0;
            if (std::sscanf(a->second.c_str(), "%lf %lf", &x, &y) == 2 && std::hypot(x, y) > 1e-9) {
              const gp_Dir d = proj.localDir(gp_Dir(x, y, 0).Transformed(w));
              if (std::hypot(d.X(), d.Y()) > 1e-9) airflow = gp_Vec2d(d.X(), d.Y()).Normalized();
            }
          }
          const double unit = spec.paperScale > 0 ? spec.paperScale : 100.0;
          for (Item& item : deviceSymbol(device->second, proj.uv(p), airflow, unit)) {
            if (device->second == "undercut") item.width = 0.13;  // lane plainplan1
            if (spec.mep && item.rgb < 0) item.rgb = 0;  // lane refcompare5
            view.items.push_back(std::move(item));
          }
          devicePoints.push_back(proj.uv(p));
          const auto note = o.attributes.find("device_note");
          const auto fuel = o.attributes.find("device_fuel");  // lane review10: the legend's words (DrawingSheet.cpp)
          const std::string electric =
              device->second == "cooking_appliance" && fuel != o.attributes.end() && fuel->second == "electric" ? "electric:" : "";
          view.symbols.insert("device:" + device->second + "|" + electric + (note != o.attributes.end() ? note->second : std::string()));
          // docs/lanes/smallfix4.md (A2-4): the 住宅用防災機器's ordinance (the region's fire prevention ordinance) for the
          // legend, when the region's data holds it.
          if (device->second == "smoke_detector" || device->second == "heat_detector")
            if (const doc::Region* region = doc::regionOf(document); region && !region->homeFireAlarms.source.url.empty()) {
              const auto& s = region->homeFireAlarms.source;
              view.symbols.insert("home_fire_alarm_law|" + (s.citation.empty() ? s.title : s.citation));
            }
          continue;
        }
        if (cutting && proj.local(p).Z() > kOnPlane) continue;
        // docs/251: as deep as the plan looks and no deeper: the rooms of the storey below were
        // written on the upper plan through its floor (the AI's look at the hands-on pictures).
        if (cutting && spec.kind == ViewKind::Plan && spec.depth > 0 && proj.local(p).Z() < -spec.depth) continue;
        Item text;
        text.kind = Item::Kind::Text;
        text.pen = Pen::Text;
        text.points = {proj.uv(p)};
        text.text = t->text;
        // A room's tag: its name and its area as the walls are now (docs/104).
        if (const auto kind = o.attributes.find("kind"); kind != o.attributes.end() && kind->second == "room") {
          // docs/247: a plan's only (the sheet check found the tags on the floor line of elevations and
          // sections), and centred on the marker (written to its right, it ran over walls and doors).
          if (spec.kind != ViewKind::Plan || doc::planDetail(spec)) continue;  // lane plandetail: placed by PlanDetails.cpp
          text.hAlign = 1;
          text.vAlign = 1;
          if (!roomTags) {
            roomTags.emplace();
            for (const doc::RoomRow& r : doc::roomSchedule(document).rows) {
              (*roomTags)[r.id] = doc::roomTagText(document, r);  // lane ifix (誤-2): the permit's areas
              // docs/298: on a plan, the name with the area and the ceiling height under it, a line each,
              // as the submitted plans write them (one line ran over the walls).
              if (spec.bracingFloor.empty() && r.closed && r.counted) {
                const auto fixed = [](double v, int places) {
                  char buf[32];
                  std::snprintf(buf, sizeof buf, "%.*f", places, v);
                  return std::string(buf);
                };
                std::vector<std::string> lines{r.name, "(" + doc::permitArea(document, r.centreArea) + ")"};  // lane ifix (誤-2)
                if (r.ceilingHeight > 0) lines.push_back((r.ceilingSloped ? "(平均CH" : "(CH") + fixed(r.ceilingHeight, 0) + ")");  // base503: a 勾配天井's is its average
                // docs/321: the room's floor from the storey's FL, when the person gave it (FL-180). Lane plainplan1: only where it
                // is another height than the storey's FL: 「(FL±0)」 in every room said nothing.
                if (const long long f = std::llround(r.floorOffset.value_or(0.0)); f != 0)
                  lines.push_back("(FL" + std::string(f > 0 ? "+" : "-") + std::to_string(std::llabs(f)) + ")");
                if (electrical) lines.resize(1);  // lane light1: the name only
                if (doc::isVoidRoom(r.name, r.use)) lines.resize(1);  // lane houses2: no floor there, so no area and no CH of its own
                roomLines[r.id] = std::move(lines);
              }
            }
            if (!spec.bracingFloor.empty()) {
              for (const doc::RoomInfo& room : doc::Modeler::roomsIn(document)) {
                if (!room.closed || !room.problem.empty()) continue;
                auto& outline = roomOutlines[room.id];
                for (const gp_Pnt& corner : room.innerKnown ? room.inner : room.centre) outline.push_back(proj.uv(corner));
              }
            }
          }
          if (!spec.bracingFloor.empty()) continue;  // lane sitefix3 (C-4); lane plainframe1: no rooms on the structure's plans
          if (const auto tag = roomTags->find(o.id); tag != roomTags->end()) text.text = tag->second;
          if (const auto lines = roomLines.find(o.id); lines != roomLines.end() && !t->target) {
            const double sp = spec.paperScale > 0 ? spec.paperScale : 100.0;
            const double step = 3.2 * sp;  // paper mm between lines
            const gp_Pnt2d at = text.points.front();
            const double top = at.Y() + step * (static_cast<double>(lines->second.size()) - 1) / 2;
            tagBlocks.push_back({view.items.size(), lines->second.size(), o.id, at});
            for (std::size_t k = 0; k < lines->second.size(); ++k) {
              Item line = text;
              line.text = lines->second[k];
              line.height = k == 0 ? heights.room : heights.dimension;  // lane hdraw: the project's sizes (3.0 / 2.5 as before)
              line.points = {gp_Pnt2d(at.X(), top - step * static_cast<double>(k))};
              view.items.push_back(std::move(line));
            }
            continue;
          }
          const auto outline = roomOutlines.find(o.id);
          if (!t->target && outline != roomOutlines.end())
            view.roomTags.push_back({view.items.size(), std::move(outline->second)});
        }
        text.height = 3.5;
        view.items.push_back(text);
        if (t->target) view.items.push_back(line(Pen::Text, proj.uv(t->target->Transformed(w)), proj.uv(p)));
      }
    }
    // docs/334: a room's tag that would lie over a device (a detector in the middle of the room, as they often are)
    // steps down below it, the device keeping its place (where it is, is what the plan shows).
    if (!devicePoints.empty() && !tagBlocks.empty()) {
      const double sp = spec.paperScale > 0 ? spec.paperScale : 100.0;
      const auto widthOf = [](const Item& i) {  // paper mm: full-width characters a height wide, others 0.6
        double w = 0;
        for (std::size_t k = 0; k < i.text.size();) {
          const unsigned char c = static_cast<unsigned char>(i.text[k]);
          const std::size_t n = c < 0x80 ? 1 : c < 0xE0 ? 2 : c < 0xF0 ? 3 : 4;
          w += (n >= 3 ? 1.0 : 0.6) * i.height;
          k += n;
        }
        return w;
      };
      const double reach = 3.6 * sp;  // a device symbol's half size and a gap (paper mm)
      for (const TagBlock& b : tagBlocks) {
        double x0 = 1e300, x1 = -1e300, y0 = 1e300, y1 = -1e300;
        for (std::size_t k = b.first; k < b.first + b.count; ++k) {
          const Item& i = view.items[k];
          const double half = widthOf(i) * sp / 2, h = i.height * sp / 2;
          x0 = std::min(x0, i.points.front().X() - half);
          x1 = std::max(x1, i.points.front().X() + half);
          y0 = std::min(y0, i.points.front().Y() - h);
          y1 = std::max(y1, i.points.front().Y() + h);
        }
        double drop = 0;
        for (const gp_Pnt2d& d : devicePoints)
          if (d.X() > x0 - reach && d.X() < x1 + reach && d.Y() > y0 - reach && d.Y() < y1 + reach)
            drop = std::max(drop, y1 - (d.Y() - reach));
        if (drop <= 0) continue;
        for (std::size_t k = b.first; k < b.first + b.count; ++k) view.items[k].points.front().SetY(view.items[k].points.front().Y() - drop);
      }
    }
    // docs/354: a room's tag inside its room and off the lines drawn there (walls, a stair, a door's swing, the
    // devices): where it is when that is so; else the nearest place in the room that is; else, when the room has
    // no such place (a hall over its stair, a WC), its lines as one ("ホール・階段 (3.31 m²) (CH2400)") placed on the
    // sheet where it is clear, with a leader back to the room's marker. Nothing of it is left out.
    placeRoomTags = [&view, &spec, &proj, &document, &tagBlocks, &roomTagsPlaced]() {
      if (tagBlocks.empty()) return;
      const double sp = spec.paperScale > 0 ? spec.paperScale : 100.0;
      std::map<doc::ObjectId, std::vector<gp_Pnt2d>> inside;
      std::set<doc::ObjectId> byWallLines;  // lane drawpolish2
      std::map<doc::ObjectId, std::string> names;  // lane sheeteyes2
      for (const doc::RoomInfo& room : doc::Modeler::roomsIn(document)) {
        if (!room.closed) continue;
        // Lane drawpolish2 (例題H M-01: 「キッチン (9.93 m²) (CH2400)」 in the sheet's margin): a room whose wall faces give no
        // simple outline (a wing wall, a counter) is looked for places in by its wall lines' (壁芯); the walls' own lines are
        // drawn, so its words keep off them all the same.
        auto& outline = inside[room.id];
        names[room.id] = room.name;
        for (const gp_Pnt& corner : room.innerKnown ? room.inner : room.centre) outline.push_back(proj.uv(corner));
        if (!room.innerKnown) byWallLines.insert(room.id);
      }
      if (!roomTagsPlaced)
        for (const auto& [id, outline] : inside)
          if (outline.size() >= 3) view.roomAreas.push_back(outline);  // docs/366
      roomTagsPlaced = true;
      for (const TagBlock& b : tagBlocks) {
        const auto outline = inside.find(b.room);
        // Lane layout: a room with no outline at all is looked at too (it was passed over, its name left on the lines): kept
        // off the other rooms' floors and within 9 mm of its marker instead of inside its outline.
        const bool known = outline != inside.end() && outline->second.size() >= 3;
        if (view.items[b.first].text.empty()) continue;  // written on the sheet with a leader already
        const auto onAnotherRoom = [&](const Item& t) {
          const double hw = 0.6 * t.height * sp * static_cast<double>(t.text.size()) / 3.0, hh = t.height * sp / 2;  // roughly
          const gp_Pnt2d c = t.points.front();
          for (const gp_Pnt2d& q : {c, gp_Pnt2d(c.X() - hw, c.Y() - hh), gp_Pnt2d(c.X() + hw, c.Y() + hh), gp_Pnt2d(c.X() - hw, c.Y() + hh),
                                    gp_Pnt2d(c.X() + hw, c.Y() - hh)})
            for (const auto& [id, area] : inside) {
              if (id == b.room || area.size() < 3 || byWallLines.count(id)) continue;
              bool in = false;
              for (std::size_t i = 0, j = area.size() - 1; i < area.size(); j = i++)
                if ((area[i].Y() > q.Y()) != (area[j].Y() > q.Y()) &&
                    q.X() < (area[j].X() - area[i].X()) * (q.Y() - area[i].Y()) / (area[j].Y() - area[i].Y()) + area[i].X())
                  in = !in;
              if (in) return true;
            }
          return false;
        };
        std::vector<Item> others;
        others.reserve(view.items.size());
        // Lane hlast (例題H の 3 回目の比べ 見17): not the lines the sheet stops short of words (the 延焼ライン's ranges, the
        // grid and level lines, the height limits): counted, a 納戸 crossed by the 1 階 3 m line had its name put out of it
        // though there was room (they are cut back at the words when the sheet is laid out, and the check does not see them).
        const auto stopsAtWords = [](Pen pen) {
          return pen == Pen::FireLimit3 || pen == Pen::FireLimit5 || pen == Pen::Grid || pen == Pen::Level || pen == Pen::HeightLimit ||
                 pen == Pen::HeightReview || pen == Pen::Hidden;  // the dashed lines stop at the words too (docs/357)
        };
        for (std::size_t k = 0; k < view.items.size(); ++k)
          if ((k < b.first || k >= b.first + b.count) && !stopsAtWords(view.items[k].pen)) others.push_back(view.items[k]);
        const auto fits = [&](double dx, double dy) {
          for (std::size_t k = b.first; k < b.first + b.count; ++k) {
            Item moved = view.items[k];
            moved.points.front().SetCoord(moved.points.front().X() + dx, moved.points.front().Y() + dy);
            // Lane layout: clear of the lines by the sheet check's own gap (0.8 mm): at 0.3 a name was "placed" where the
            // check then found a line through it (例題H's キッチン, 2 階ホール), and never went to the margin's column.
            if (known && !textFitsInside(moved, outline->second, sp, 0.3)) return false;
            if ((!known || byWallLines.count(b.room)) && onAnotherRoom(moved)) return false;  // a room within the wall lines
            if (!textIsClear(moved, others, sp, 0.8)) return false;
          }
          return true;
        };
        if (fits(0, 0)) continue;
        bool placed = false;
        const double step = 1.5 * sp;
        for (int ring = 1; ring <= (known ? 16 : 6) && !placed; ++ring)
          for (int i = -ring; i <= ring && !placed; ++i)
            for (int j = -ring; j <= ring && !placed; ++j) {
              if (std::max(std::abs(i), std::abs(j)) != ring || !fits(i * step, j * step)) continue;
              for (std::size_t k = b.first; k < b.first + b.count; ++k)
                view.items[k].points.front().SetCoord(view.items[k].points.front().X() + i * step,
                                                      view.items[k].points.front().Y() + j * step);
              placed = true;
            }
        if (placed) continue;
        std::string one;
        for (std::size_t k = b.first; k < b.first + b.count; ++k) one += (one.empty() ? "" : " ") + view.items[k].text;
        // Lane draftfix (製図レビュー A-11, the owner 2026-12-16 玄関): the name stays in its room, as plans write it: its
        // lines as one line where that fits (a low room), else the name alone (the area and the ceiling height are in the
        // room table, and a note says which rooms). Only a room too small for its name too is named outside, close by
        // (a short leader; the margin's column after that).
        if (known && b.count > 1) {
          const auto tryAs = [&](const std::string& words) {
            Item probe = view.items[b.first];
            probe.text = words;
            for (int ring = 0; ring <= 16; ++ring)
              for (int i = -ring; i <= ring; ++i)
                for (int j = -ring; j <= ring; ++j) {
                  if (std::max(std::abs(i), std::abs(j)) != ring) continue;
                  Item moved = probe;
                  moved.points.front().SetCoord(probe.points.front().X() + i * step, probe.points.front().Y() + j * step);
                  if (!textFitsInside(moved, outline->second, sp, 0.3) || !textIsClear(moved, others, sp, 0.8)) continue;
                  if (byWallLines.count(b.room) && onAnotherRoom(moved)) continue;
                  view.items[b.first] = moved;
                  for (std::size_t k = b.first + 1; k < b.first + b.count; ++k) view.items[k].text.clear();
                  return true;
                }
            return false;
          };
          if (tryAs(one)) continue;
          // Lane marks1 (例題E 1 階 洗面・浴室, its 床下点検口 in the way of four lines): the name with its area under it, before the
          // name alone.
          if (b.count > 2) {
            const auto shortened = [&] {
              const std::vector<Item> kept(view.items.begin() + static_cast<std::ptrdiff_t>(b.first), view.items.begin() + static_cast<std::ptrdiff_t>(b.first + b.count));
              for (int ring = 0; ring <= 16; ++ring)
                for (int i = -ring; i <= ring; ++i)
                  for (int j = -ring; j <= ring; ++j) {
                    if (std::max(std::abs(i), std::abs(j)) != ring) continue;
                    bool clear = true;
                    std::vector<Item> two{kept[0], kept[1]};
                    for (Item& t : two) {
                      t.points.front().SetCoord(t.points.front().X() + i * step, t.points.front().Y() + j * step);
                      clear = clear && textFitsInside(t, outline->second, sp, 0.3) && textIsClear(t, others, sp, 0.8) && !(byWallLines.count(b.room) && onAnotherRoom(t));
                    }
                    if (!clear) continue;
                    view.items[b.first] = two[0], view.items[b.first + 1] = two[1];
                    for (std::size_t k = b.first + 2; k < b.first + b.count; ++k) view.items[k].text.clear();
                    return true;
                  }
              return false;
            };
            if (shortened()) {
              const std::string note = "天井高・床の高さを書く場所が無い室（仕上げ表）：";
              const auto of = names.find(b.room);
              const std::string name = of != names.end() && !of->second.empty() ? of->second : view.items[b.first].text;
              auto it = std::find_if(view.calculationNotes.begin(), view.calculationNotes.end(), [&](const std::string& n) { return n.rfind(note, 0) == 0; });
              if (it == view.calculationNotes.end()) view.calculationNotes.push_back(note + name);
              else if (it->find(name) == std::string::npos) *it += "・" + name;
              continue;
            }
          }
          // Lane sheeteyes2 (例題J の平面図の注3 「クローゼット・クローゼット」): these tags are placed more than once, and the
          // first line may hold the area and the height already ("クローゼット (0.83 m²) (CH2400)"): the room's own name.
          const auto named = names.find(b.room);
          const std::string name = named != names.end() && !named->second.empty() ? named->second : view.items[b.first].text;
          const auto nameOnly = [&] {
            // Lane drawreview5: the 室の表 has no ceiling heights (the 仕上げ表 has them).
            const std::string note = "室名だけを書いた室（面積は室の表、天井高は仕上げ表）：";
            auto it = std::find_if(view.calculationNotes.begin(), view.calculationNotes.end(),
                                   [&](const std::string& n) { return n.rfind(note, 0) == 0; });
            if (it == view.calculationNotes.end()) view.calculationNotes.push_back(note + name);
            else if (it->find(name) == std::string::npos) *it += "・" + name;
          };
          if (tryAs(name)) {
            nameOnly();
            continue;
          }
          // Lane draw3 (製図レビュー その3 A-11): a room with no clear place for its name alone either (a トイレ full of its
          // 便器 and its door's swing): its name alone goes to the sheet, which writes it just outside on a short leader,
          // else in the room over the thin lines there (stopped short of it), and only then in the margin's column; the
          // area and the ceiling height are in the room table, as for the rooms above (the long words went to the margin
          // on a leader across the plan: 例題H A-08 トイレ・洗面脱衣室・床の間).
          nameOnly();
          one = name;
        }
        for (std::size_t k = b.first; k < b.first + b.count; ++k) view.items[k].text.clear();  // written once, on the sheet
        view.bracingMarks.push_back({b.at, one, 2.5, false, true});
      }
    };
    placeRoomTags();
  }
  // Lane drawcheck §11 (例題I の断熱範囲図「天井断熱」 on a brace's mark): the braces' marks are drawn before the ranges' words
  // are placed (and the zones' names), so those keep off them too; they were drawn after, and the words lay on them.
  // docs/330, docs/331: the braces (筋かい) the cut passes, as the MLIT manual for timber houses' permit drawings
  // (改正建築基準法 2階建ての木造一戸建て住宅等の確認申請・審査マニュアル, 耐力壁図 legend) draws them: beside the
  // wall line, an open right triangle for a single brace, its upright side at the brace's head (柱頭), and an open
  // isosceles triangle for crossed braces (ダブル). Plans and bracing plans; framing plans draw the members.
  if (spec.kind == ViewKind::Plan && spec.framingPreset.empty() && !electrical && !spec.mep) {
    const double cutZ = spec.frame.Location().Z();
    const double paper = spec.paperScale > 0 ? spec.paperScale : 100.0;
    struct BraceEnds {
      gp_Pnt2d foot, head;
    };
    std::vector<BraceEnds> found;
    for (const doc::Object& o : document.objects()) {
      const auto kind = o.attributes.find("kind");
      if (kind == o.attributes.end() || kind->second != "brace" || o.shape.IsNull() || !document.isVisible(o.id)) continue;
      if (std::find(spec.excludeTags.begin(), spec.excludeTags.end(), o.layer) != spec.excludeTags.end()) continue;
      if (!spec.tags.empty() && std::find(spec.tags.begin(), spec.tags.end(), o.layer) == spec.tags.end()) continue;
      const TopoDS_Shape shape = document.worldShape(o);
      std::optional<gp_Pnt> low, high;
      for (TopExp_Explorer v(shape, TopAbs_VERTEX); v.More(); v.Next()) {
        const gp_Pnt p = BRep_Tool::Pnt(TopoDS::Vertex(v.Current()));
        if (!low || p.Z() < low->Z()) low = p;
        if (!high || p.Z() > high->Z()) high = p;
      }
      if (!low || !high || cutZ < low->Z() || cutZ > high->Z()) continue;
      const BraceEnds ends{proj.uv(*low), proj.uv(*high)};
      if (ends.foot.Distance(ends.head) < 1.0) continue;
      found.push_back(ends);
    }
    // Crossed braces: two braces over the same stretch of wall, their foot and head swapped (within 200 mm).
    const double near = 200.0;
    std::vector<bool> paired(found.size(), false);
    // (the wall's half, about, and a gap. Lane plainplan1: smaller and by the wall on a storey's plan, where the rooms are read; the
    // bracing plans, whose matter they are, keep theirs.)
    const bool roomsRead = doc::storeyPlan(spec) && spec.bracingFloor.empty() && !spec.insulation;
    const double base = (roomsRead ? 2.6 : 4.0) * paper, rise = (roomsRead ? 1.1 : 1.4) * paper, gap = roomsRead ? 75.0 + 0.9 * paper : 100.0 + 0.8 * paper;
    const auto triangle = [&](const gp_Pnt2d& a, const gp_Pnt2d& b, const gp_Pnt2d& c) {
      Item outline;
      outline.kind = Item::Kind::Polyline;
      outline.pen = Pen::Visible;
      outline.closed = true;
      outline.points = {a, b, c};
      view.items.push_back(std::move(outline));
    };
    for (std::size_t i = 0; i < found.size(); ++i) {
      if (paired[i]) continue;
      bool crossed = false;
      for (std::size_t j = i + 1; j < found.size() && !crossed; ++j)
        if (!paired[j] && found[i].foot.Distance(found[j].head) < near && found[i].head.Distance(found[j].foot) < near)
          crossed = paired[j] = true;
      const gp_Pnt2d a = found[i].foot, b = found[i].head;
      gp_Vec2d along(a, b);
      along.Normalize();
      // One side for every mark: the normal of the wall's direction taken along +u (or +v when the wall runs along v).
      gp_Vec2d wall = along;
      if (wall.X() < -1e-9 || (std::abs(wall.X()) <= 1e-9 && wall.Y() < 0)) wall.Reverse();
      const gp_Vec2d side(-wall.Y(), wall.X());
      const gp_Pnt2d mid((a.X() + b.X()) / 2, (a.Y() + b.Y()) / 2);
      const gp_Pnt2d centre = mid.Translated(side * gap);
      if (crossed) {
        triangle(centre.Translated(-wall * (base / 2)), centre.Translated(wall * (base / 2)), centre.Translated(side * rise));
        view.symbols.insert("brace_double");
      } else {
        const gp_Pnt2d footEnd = centre.Translated(-along * (base / 2)), headEnd = centre.Translated(along * (base / 2));
        triangle(footEnd, headEnd, headEnd.Translated(side * rise));
        view.symbols.insert("brace");
      }
    }
  }
  // docs/247: each range's words where no line runs through them and no other words lie: tried along
  // the top of the range first (the cross's diagonals are near the corners there), then lower; the
  // first place the sheet check finds clear. The ranges' words one under another when they share it.
  if (!rangeLabels.empty()) {
    const double scale = spec.paperScale > 0 ? spec.paperScale : 100.0;
    Sheet probe;
    probe.scale = scale;
    probe.paperWidth = probe.paperHeight = 1e12;
    probe.items = view.items;
    probe.items.insert(probe.items.end(), crossLines.begin(), crossLines.end());  // the crosses avoided too
    // Lane hdraw (例題H の最後の比べ #14): and the openings' marks (WD2), placed by their openings on the sheet later.
    for (const View::BracingMark& m : view.bracingMarks) {
      if (!m.opening) continue;
      Item mark;
      mark.kind = Item::Kind::Text;
      mark.pen = Pen::Text;
      mark.text = m.text;
      mark.height = m.height;
      mark.hAlign = 1;
      mark.vAlign = 1;
      mark.points = {m.at};
      probe.items.push_back(std::move(mark));
    }
    for (const RangeLabel& r : rangeLabels) {
      Item label;
      label.kind = Item::Kind::Text;
      label.pen = Pen::Text;
      label.text = r.text;
      label.height = 2.5;
      label.hAlign = 1;
      label.vAlign = 1;
      const double w = r.u1 - r.u0, d = r.v1 - r.v0;
      std::optional<gp_Pnt2d> chosen;
      for (const double fv : {0.12, 0.2, 0.3, 0.4, 0.6, 0.7, 0.8, 0.88}) {
        for (const double fu : {0.5, 0.35, 0.65, 0.25, 0.75, 0.15, 0.85}) {
          label.points = {gp_Pnt2d(r.u0 + fu * w, r.v1 - fv * d)};
          probe.items.push_back(label);
          bool clear = true;
          for (const SheetFinding& f : checkSheet(probe, 100000))
            if ((f.kind == "line_through_text" || f.kind == "text_on_text") && (f.text == r.text || f.other == r.text)) clear = false;
          probe.items.pop_back();
          if (clear) {
            chosen = label.points[0];
            break;
          }
        }
        if (chosen) break;
      }
      if (!chosen) {
        // Lane drawcheck §11 (例題I の断熱範囲図「天井断熱」: a range 17 mm wide, every place in it on its walls' lines): no
        // clear place in the range, its words beside its box (else further out on a leader), as a range's words are
        // (DrawingSheet's placeBracingMarks, `beside`), not on the lines in its middle.
        View::BracingMark mark;
        mark.at = gp_Pnt2d((r.u0 + r.u1) / 2, (r.v0 + r.v1) / 2);
        mark.text = r.text;
        mark.height = label.height;
        mark.beside = true;
        mark.lo = gp_Pnt2d(r.u0, r.v0);
        mark.hi = gp_Pnt2d(r.u1, r.v1);
        view.bracingMarks.push_back(mark);
        continue;
      }
      label.points = {*chosen};
      probe.items.push_back(label);
      view.items.push_back(label);
    }
  }
  // docs/lanes/height2.md: the zones' names (令132条) on the first spot the sheet check finds clear.
  if (!zoneLabels.empty()) {
    Sheet probe;
    probe.scale = spec.paperScale > 0 ? spec.paperScale : 100.0;
    probe.paperWidth = probe.paperHeight = 1e12;
    // Lane sitedims (例題F): not the height limits' lines (the zones' own cut lines among them), which stop short of the
    // words on the sheet (DrawingSheet.cpp, docs/341): in a thin zone every spot was refused for them.
    for (const Item& i : view.items)
      if (!(i.kind == Item::Kind::Line && i.points.size() == 2 && (i.pen == Pen::HeightLimit || i.pen == Pen::HeightReview)))
        probe.items.push_back(i);
    // Lane hdraw: and the dimensions' lines (drawn on the sheet later; a site plan's outer sizes ran through a zone's name).
    for (const DimensionMark& d : view.dimensions) {
      Item dimensionLine;
      dimensionLine.kind = Item::Kind::Line;
      dimensionLine.pen = Pen::Dimension;
      dimensionLine.points = {gp_Pnt2d(d.a.XY() + d.offset.XY()), gp_Pnt2d(d.b.XY() + d.offset.XY())};
      probe.items.push_back(dimensionLine);
      // Lane sitedims (例題F・I「区域B（令132条3項）」): and its extension lines, as DrawingSheet.cpp draws them (1 mm off
      // the measured point to 1.5 mm past the dimension line): a distance's ran through the zone's name.
      if (d.offset.Magnitude() > 1e-9) {
        const gp_Vec2d o = d.offset.Normalized();
        for (const gp_Pnt2d& p : {d.a, d.b}) {
          dimensionLine.points = {gp_Pnt2d(p.XY() + o.XY() * (1.0 * probe.scale)),
                                  gp_Pnt2d(p.XY() + d.offset.XY() + o.XY() * (1.5 * probe.scale))};
          probe.items.push_back(dimensionLine);
        }
      }
    }
    for (auto& [label, spots] : zoneLabels) {
      std::optional<gp_Pnt2d> chosen;
      // Lane sitedims (例題F「区域B（令132条3項）」): level first, then upright (a zone along a road running up the sheet is a
      // tall strip, its level width crossed by the road's side's dimension inside the site).
      for (std::size_t k = 0; k < 2 * spots.size() && !chosen; ++k) {
        const gp_Pnt2d& at = spots[k % spots.size()];
        label.angle = k < spots.size() ? 0.0 : M_PI / 2;
        label.points = {at};
        probe.items.push_back(label);
        bool clear = true;
        for (const SheetFinding& f : checkSheet(probe, 100000))
          if ((f.kind == "line_through_text" || f.kind == "text_on_text") && (f.text == label.text || f.other == label.text)) clear = false;
        probe.items.pop_back();
        if (clear) {
          chosen = at;
          break;
        }
      }
      if (!chosen) label.angle = 0.0;
      label.points = {chosen ? *chosen : spots.front()};
      probe.items.push_back(label);
      view.items.push_back(label);
    }
  }
  // docs/247: the crosses stop short of the words they would run through (room tags, the ranges' words).
  if (!crossLines.empty()) {
    const double scale = spec.paperScale > 0 ? spec.paperScale : 100.0;
    std::vector<const Item*> words;
    for (const Item& i : view.items)
      if (i.kind == Item::Kind::Text) words.push_back(&i);
    std::vector<Item> kept;
    for (const Item& c : crossLines) {
      if (c.kind != Item::Kind::Line || c.points.size() != 2) {
        kept.push_back(c);
        continue;
      }
      for (const auto& [p, q] : clearOfText(c.points[0], c.points[1], words, scale, 0.8)) {
        Item piece = c;
        piece.points = {p, q};
        kept.push_back(piece);
      }
    }
    view.items.insert(view.items.end(), kept.begin(), kept.end());
  }
  // docs/327: a plan circles the through columns (通し柱) its cut passes, as submitted plans mark them: a circle
  // round the column's square (docs/328: not larger; it was drawn at least 1.8 mm on paper, twice the column).
  if (spec.kind == ViewKind::Plan && (doc::storeyPlan(spec) || ceilingPlan) && spec.bracingFloor.empty()) {
    const double cutZ = spec.frame.Location().Z();
    const double paper = spec.paperScale > 0 ? spec.paperScale : 100.0;
    for (const doc::Object& o : document.objects()) {
      const auto kind = o.attributes.find("kind");
      // docs/340: and every column and stud the cut passes gets the plan symbol of its cut, as the owner's sheet of
      // symbols gives them: 管柱 (and 通し柱, in its ring) a crossed square, 間柱 one diagonal.
      if (kind == o.attributes.end() || o.shape.IsNull() || !document.isVisible(o.id)) continue;
      const bool through = kind->second == "through_column", column = kind->second == "column", stud = kind->second == "stud";
      if (!through && !column && !stud) continue;
      if (stud && ceilingPlan) continue;  // lane ceiling1: not among the bodies it draws
      if (std::find(spec.excludeTags.begin(), spec.excludeTags.end(), o.layer) != spec.excludeTags.end()) continue;
      if (!spec.tags.empty() && std::find(spec.tags.begin(), spec.tags.end(), o.layer) == spec.tags.end()) continue;
      const Bnd_Box b = document.worldBounds(o);
      if (b.IsVoid()) continue;
      double x0, y0, z0, x1, y1, z1;
      b.Get(x0, y0, z0, x1, y1, z1);
      if (cutZ < z0 || cutZ > z1) continue;
      const gp_Pnt2d c00 = proj.uv(gp_Pnt(x0, y0, cutZ)), c11 = proj.uv(gp_Pnt(x1, y1, cutZ)), c01 = proj.uv(gp_Pnt(x0, y1, cutZ)),
                     c10 = proj.uv(gp_Pnt(x1, y0, cutZ));
      // Lane plainplan1: on a small-scale floor plan its cut (0.5 mm round a column of 1 mm) and its ⊠ ran into a black dot:
      // both thin there, inside the walls' thick lines.
      const bool small = view.floorPlan && paper >= 75.0;
      const std::size_t own = view.items.size();
      if (small) {
        const double lx = std::min(c00.X(), c11.X()) - 1.0, hx = std::max(c00.X(), c11.X()) + 1.0, ly = std::min(c00.Y(), c11.Y()) - 1.0,
                     hy = std::max(c00.Y(), c11.Y()) + 1.0;
        for (Item& i : view.items)
          if (i.pen == Pen::Cut && !i.points.empty() && std::all_of(i.points.begin(), i.points.end(), [&](const gp_Pnt2d& p) {
                return p.X() > lx && p.X() < hx && p.Y() > ly && p.Y() < hy;
              }))
            i.width = 0.18;
      }
      view.items.push_back(line(Pen::Visible, c00, c11));
      if (!stud) view.items.push_back(line(Pen::Visible, c01, c10));
      // Lane submitset (模擬審査 S-2: 平面図に柱・通し柱が読めない): the column's square drawn too, as the structure drawings'
      // ⊠ (DrawingStructMarks.cpp columnSymbol): inside a wall's thick cut lines the crossing alone did not read.
      if (!stud)
        for (const auto& [p, q] : {std::pair{c00, c10}, std::pair{c10, c11}, std::pair{c11, c01}, std::pair{c01, c00}})
          view.items.push_back(line(Pen::Visible, p, q));
      if (small)
        for (std::size_t k = own; k < view.items.size(); ++k) view.items[k].width = 0.13;
      if (stud) {
        view.symbols.insert("stud_cut");
        continue;
      }
      if (column) {
        view.symbols.insert("column_cut");
        continue;
      }
      // Lane submitset (模擬審査 S-2, 施行規則 第1条の3 表一（い）「通し柱…の位置」): as the structure drawings ring it (the
      // large ○ round the □, at least 1.5 mm on paper; DrawingStructMarks.cpp), not just round its corners (docs/328): at
      // 1:100 a ring 0.9 mm round a 120 column lay under the wall's cut lines and the plan had no 通し柱 to read.
      // Lane symscale: one size for every ring (detail::throughRingRadius), told to the legend.
      detail::throughRing(view, proj.uv(gp_Pnt((x0 + x1) / 2, (y0 + y1) / 2, cutZ)), detail::throughRingRadius(document, paper), paper);
      view.symbols.insert("through_column");
    }
  }
  // docs/364: the 基礎・土台伏図 marks the anchor bolts (●, 0.8 mm radius on paper) and the sills' joints (▽ beside the sill) the
  // frame generator placed (docs/362: MLIT manual 本編 p.122 図3-41). The bolts are drawn as the sheet shows them,
  // not as their small model (a 12 mm cylinder under the sill would be lost at 1:50).
  doc::cutBeamsAtCrossings(document, spec, view);  // lane sitefix2 (B-14)
  if (spec.kind == ViewKind::Plan && spec.framingPreset == "foundation") addPileMarks(document, spec, proj, view);  // lane pile2
  doc::addFloorHoleMarks(document, spec, proj.toLocal, view);  // lane drawlabels (D-22): the stairwell crossed and named
  detail::addSlopedBeamMarks(document, spec, drawn, view);  // lane nobori3: the 登り梁's fall, ridge line, tops and pitch
  if (spec.kind == ViewKind::Plan && spec.framingPreset == "roof" && (spec.roles.empty() || !spec.withoutRoles))  // lane roofparts1
    for (const auto& line : construction::roofPartLines(document, spec.roofZone))
      view.calculationNotes.push_back(line.name + "：" + line.words + (line.role == "roof_sheathing" ? "。板は描いていない（下の材が読めるように）。割付け・水平構面の強さは未評価。" : "。強さ・留め付けは未評価。"));
  detail::addFloorFramingMarks(document, spec, drawn, view);  // lane floorfound (D-18・D-24): sills, columns, joints
  detail::addPostMarks(document, spec, view);  // lane posts (D-5・D-15・D-16): 上階柱・受け梁, through columns, 跳ね出し
  detail::addStructureColumnMarks(document, spec, view);  // lane structdraw (A-1・A-2): columns, hold-down anchors
  if (spec.kind == ViewKind::Plan && spec.framingPreset == "foundation" && !spec.pilePlan) {
    const double paper = spec.paperScale > 0 ? spec.paperScale : 100.0;
    for (const doc::Object& o : document.objects()) {
      const auto kind = o.attributes.find("kind");
      if (kind == o.attributes.end() || o.shape.IsNull() || !document.isVisible(o.id)) continue;
      const auto key = o.attributes.find("frame_key");
      const bool bolt = kind->second == "anchor_bolt";
      const bool joint = kind->second == "joint" && key != o.attributes.end() && key->second.rfind("sill/", 0) == 0;
      if (!bolt && !joint) continue;
      if (joint && spec.foundationPart == "concrete") continue;  // lane plainframe1
      if (!spec.within.empty() && o.id != spec.within && !document.isAncestor(spec.within, o.id)) continue;
      const Bnd_Box b = document.worldBounds(o);
      if (b.IsVoid()) continue;
      double x0, y0, z0, x1, y1, z1;
      b.Get(x0, y0, z0, x1, y1, z1);
      const gp_Pnt2d c = proj.uv(gp_Pnt((x0 + x1) / 2, (y0 + y1) / 2, z1));
      Item mark;
      mark.kind = Item::Kind::Fill;
      mark.pen = Pen::Visible;
      if (bolt) {
        // Lane structdraw (S3 p.1 凡例: ○ M12 アンカーボルト（土台緊結用）; open per 官庁営繕 作成基準 p.5)
        const double r = 0.8 * paper;
        mark.kind = Item::Kind::Polyline;
        mark.closed = true;
        for (int k = 0; k < 16; ++k)
          mark.points.push_back(c.Translated(gp_Vec2d(r * std::cos(k * M_PI / 8), r * std::sin(k * M_PI / 8))));
        view.symbols.insert("anchor_bolt");
      } else {
        // Lane structdraw (A-4): on the sill, a short line across it at the joint and a small ▼ by it (the ▽ beside the
        // sill floated in the bays).
        const bool alongX = key->second.rfind("sill/y", 0) == 0 || key->second.rfind("sill/inner/y", 0) == 0;
        detail::jointTick(view, c, alongX ? gp_Vec2d(1, 0) : gp_Vec2d(0, 1), 0.5 * std::max(x1 - x0, y1 - y0), paper);
        view.symbols.insert("sill_joint");
        continue;
      }
      view.items.push_back(std::move(mark));
    }
    if (spec.foundationPart != "sill") {  // lane plainframe1: the concrete's own are on the 基礎伏図
    addUnderfloorVents(document, spec, proj, view);  // docs/lanes/struct2 (A7-2)
    if (spec.pilePlan || doc::deepFoundations(document).empty()) addEarthFloors(document, spec, proj, view);  // docs/lanes/doma.md; else after the posts, clear of them
    for (Item& i : doc::foundationPassageMarks(document, spec, proj.toLocal, &view.calculationNotes)) {  // docs/lanes/rebarloft.md
      // Lane drawlabels (docs/454 §3, 例題H「人通口 W600」 on the next stem's lines): the words placed where they are clear
      // on the sheet, as the other marks (a leader back when moved).
      // Lane structdraw (A-9): its point is the opening itself (FoundationRebar.cpp), so the leader ends on the stem's gap.
      if (i.kind == Item::Kind::Text && !i.points.empty()) view.bracingMarks.push_back({i.points.front(), i.text, i.height});
      else view.items.push_back(std::move(i));
    }
    for (Item& i : doc::foundationOutdoorMarks(document, spec, proj.toLocal, view.calculationNotes)) view.items.push_back(std::move(i));  // docs/lanes/porch2.md
    }
  }
  // Lane framefix (D-2, docs/453 §4.2): the floor posts (床束) on the 基礎・土台伏図 and the 1階床伏図, each as the usual
  // symbol (a circle with a cross, 1.2 mm radius on paper): a 鋼製束 is a mark of the frame (its tag 金物, left out of the
  // framing plan's tags), so the plans showed no post at all. A timber post is marked the same way over its own lines.
  if (spec.kind == ViewKind::Plan && (spec.framingPreset == "foundation" || spec.framingPreset == "first_floor") && !spec.pilePlan)  // lane wronganswer1
    if (std::string words = doc::bathFloorWords(document); !words.empty()) view.calculationNotes.push_back(std::move(words));
  if (spec.kind == ViewKind::Plan && (spec.framingPreset == "foundation" || spec.framingPreset == "first_floor") && !spec.pilePlan) {
    const double paper = spec.paperScale > 0 ? spec.paperScale : 100.0;
    int posts = 0;
    if (spec.foundationPart != "concrete")  // lane plainframe1
    for (const doc::Object& o : document.objects()) {
      const auto kind = o.attributes.find("kind");
      if (kind == o.attributes.end() || kind->second != "floor_post" || !o.attributes.count("frame_key")) continue;
      if (!spec.includeHidden && !document.isVisible(o.id)) continue;
      if (!spec.within.empty() && o.id != spec.within && !document.isAncestor(spec.within, o.id)) continue;
      const Bnd_Box b = document.worldBounds(o);
      if (b.IsVoid()) continue;
      double x0, y0, z0, x1, y1, z1;
      b.Get(x0, y0, z0, x1, y1, z1);
      const gp_Pnt2d c = proj.uv(gp_Pnt((x0 + x1) / 2, (y0 + y1) / 2, z1));
      const double r = 1.2 * paper, d = r * std::sqrt(0.5);
      Item circle;
      circle.kind = Item::Kind::Polyline;
      circle.pen = Pen::Visible;
      circle.closed = true;
      for (int k = 0; k < 24; ++k) circle.points.push_back(c.Translated(gp_Vec2d(r * std::cos(k * M_PI / 12), r * std::sin(k * M_PI / 12))));
      view.items.push_back(std::move(circle));
      view.items.push_back(line(Pen::Visible, c.Translated(gp_Vec2d(-d, -d)), c.Translated(gp_Vec2d(d, d))));
      view.items.push_back(line(Pen::Visible, c.Translated(gp_Vec2d(-d, d)), c.Translated(gp_Vec2d(d, -d))));
      ++posts;
    }
    if (posts > 0) view.symbols.insert("floor_post");
    if (spec.framingPreset == "foundation" && spec.foundationPart != "sill" && !doc::deepFoundations(document).empty()) addEarthFloors(document, spec, proj, view);  // lane refbuild6
  }
  if (spec.kind == ViewKind::Plan && (spec.framingPreset == "first_floor" || spec.framingPreset == "second_floor")) addEarthFloors(document, spec, proj, view);  // lane refbuild3
  // Lane roofframe (D-21, docs/453 §4.2): on a 小屋伏図 / 下屋伏図 each 小屋束 (roof_post) as a circle (1.2 mm radius on
  // paper) at its plan centre: seen from above it is under the 母屋・棟木 it carries and was not read at all. The 垂木 are
  // drawn in part (selected(): the first few of each run), told under the drawing.
  if (spec.kind == ViewKind::Plan && spec.framingPreset == "roof") {
    const double paper = spec.paperScale > 0 ? spec.paperScale : 100.0;
    int posts = 0, rafters = 0, hidden = 0;
    for (const doc::Object& o : document.objects()) {
      const auto kind = o.attributes.find("kind");
      if (kind == o.attributes.end() || !o.attributes.count("frame_key")) continue;
      if (kind->second == "rafter") {
        if (!spec.includeHidden && !document.isVisible(o.id)) continue;
        if (!spec.within.empty() && o.id != spec.within && !document.isAncestor(spec.within, o.id)) continue;
        if (const auto z = o.attributes.find("roof_zone");
            !spec.roofZone.empty() && (z != o.attributes.end() && z->second == "lower") != (spec.roofZone == "lower"))
          continue;
        ++rafters;
        hidden += !rafterDrawn(document, o, o.attributes.at("frame_key"), spec);
        continue;
      }
      // Lane sway1 (docs/lanes/sway1.md): the 振れ止め under the 母屋・棟木 (小屋貫 / 桁行筋かい) - hidden under them from above -
      // as a dashed line along its length, named in the legend (令46条3項: show the 振れ止め on the drawings).
      if ((kind->second == "roof_nuki" || kind->second == "roof_sway_brace") && selected(document, o, spec)) {
        const Bnd_Box sb = document.worldBounds(o);
        if (sb.IsVoid()) continue;
        double x0, y0, z0, x1, y1, z1;
        sb.Get(x0, y0, z0, x1, y1, z1);
        const bool alongX = x1 - x0 >= y1 - y0;
        const double cx = (x0 + x1) / 2, cy = (y0 + y1) / 2;
        Item sway;
        sway.kind = Item::Kind::Line;
        sway.pen = Pen::Hidden;
        sway.points = {proj.uv(alongX ? gp_Pnt(x0, cy, z1) : gp_Pnt(cx, y0, z1)), proj.uv(alongX ? gp_Pnt(x1, cy, z1) : gp_Pnt(cx, y1, z1))};
        sway.legend = kind->second == "roof_nuki" ? "小屋貫（振れ止め・母屋／棟木の下、桁行方向）" : "桁行筋かい（振れ止め・小屋束の面、桁行方向）";
        view.items.push_back(std::move(sway));
        view.symbols.insert("roof_sway");
        continue;
      }
      if (kind->second != "roof_post" || !selected(document, o, spec)) continue;
      const Bnd_Box b = document.worldBounds(o);
      if (b.IsVoid()) continue;
      double x0, y0, z0, x1, y1, z1;
      b.Get(x0, y0, z0, x1, y1, z1);
      const gp_Pnt2d c = proj.uv(gp_Pnt((x0 + x1) / 2, (y0 + y1) / 2, z1));
      // Lane structdraw (A-5): a solid small square (■), its own size or 1.2 mm at least: the ring (○) is the through
      // column's alone (例題N's 小屋伏図 read a corner's 通し柱 and a 小屋束 alike).
      // (the research of 2026-12-17: S3 p.4 凡例「小屋束」 a small ○, nothing filled per 官庁営繕 作成基準 p.5; the through
      // column's ring is the large one round its square)
      const double r = 0.6 * paper;
      Item ring;
      ring.kind = Item::Kind::Polyline;
      ring.pen = Pen::Visible;
      ring.closed = true;
      for (int k = 0; k < 24; ++k) ring.points.push_back(c.Translated(gp_Vec2d(r * std::cos(k * M_PI / 12), r * std::sin(k * M_PI / 12))));
      view.items.push_back(std::move(ring));
      ++posts;
    }
    if (posts > 0) view.symbols.insert("roof_post");
    // Lane sheetfix1 (A-10): no 振れ止め drawn because there is none: said.
    if (posts > 0)
      if (const doc::RoofSwayReading sway = doc::roofSwayReading(document); sway.missing())
        view.calculationNotes.push_back(std::string("小屋組の振れ止め（令第46条第3項）：小屋貫・桁行筋かいはモデルにありません") + (sway.given ? "（仕様表の記載による）。" : "（未入力）。"));
    if (hidden > 0)
      view.calculationNotes.push_back("垂木は一部を示す（全 " + std::to_string(rafters) + " 本、同じ間隔で全面に入れる）。");
  }
  // docs/335: openings given as 防火設備: 防 in a small box just outside the wall by the opening, as the MLIT manual's
  // plan marks them, on the plan of the storey whose walls the cut passes; the legend names their specification.
  // Lane workfix1: not on the construction set's 電灯・コンセント図 (the plan's words are left out there, the box stayed empty).
  if (spec.kind == ViewKind::Plan && spec.framingPreset.empty() && spec.bracingFloor.empty() && !spec.insulation && !spec.electricalInFull &&
      !spec.mep) {
    const double cutZ = spec.frame.Location().Z();
    const double sp = spec.paperScale > 0 ? spec.paperScale : 100.0;
    for (const doc::OpeningRow& row : doc::openingSchedule(document).rows) {
      if (row.fireSpec.empty()) continue;
      const doc::Object* host = document.find(row.host);
      if (!host || !document.isVisible(row.host)) continue;
      if (std::find(spec.excludeTags.begin(), spec.excludeTags.end(), host->layer) != spec.excludeTags.end()) continue;
      if (!spec.tags.empty() && std::find(spec.tags.begin(), spec.tags.end(), host->layer) == spec.tags.end()) continue;
      const Bnd_Box b = document.worldBounds(*host);
      if (b.IsVoid()) continue;
      double x0, y0, z0, x1, y1, z1;
      b.Get(x0, y0, z0, x1, y1, z1);
      if (cutZ < z0 || cutZ > z1) continue;
      // lane drawfix2 (D-9): not on a wall of the storey below left out of this plan (fitted up to a 下屋 past the cut)
      if (storeyFloor && detail::lowerStoreyPart(document, *host, *storeyFloor) == detail::LowerStoreyPart::LeftOut) continue;
      gp_Dir outward = row.normal;
      gp_Pnt face(row.center.X(), row.center.Y(), cutZ);
      bool cutFromOutside = true;
      if (const auto exterior = doc::Modeler::exteriorWallNormal(document, *host)) {
        if (exterior->Dot(row.normal) < 0) {
          face.Translate(gp_Vec(*exterior) * row.depth);
          cutFromOutside = false;
        }
        outward = *exterior;
      }
      // Lane baywindow: an opening that carries a bay window (出窓): outside the bay (its walls and its roof's edge).
      {
        double reach = 0.0;
        for (const gp_Pnt& p : doc::bayWindowOutlineAt(document, row.host, row.openingId))
          reach = std::max(reach, gp_Vec(gp_Pnt(face.X(), face.Y(), 0), gp_Pnt(p.X(), p.Y(), 0)).Dot(gp_Vec(outward)) + 100.0);
        face.Translate(gp_Vec(outward) * reach);
      }
      // docs/lanes/sash.md (3): a hinged leaf opening to the outside (a 玄関ドア) sweeps its arc out to its own width there:
      // the box goes past the opening's end instead, clear of the arc and the open leaf.
      const bool leafOutside = row.swingToFace && *row.swingToFace == cutFromOutside;  // lane housefix2: by the leaf, not its words
      const gp_Dir local = proj.localDir(outward);
      if (std::hypot(local.X(), local.Y()) < 1e-9) continue;
      const gp_Vec2d out(local.X(), local.Y());
      const double half = 1.6 * sp;
      // Beside the opening's mark (AW1...), which sits outside at its middle: along the wall past the mark's half
      // width (its characters 0.6 x 2.5 mm each) and the box's.
      const gp_Vec2d along(-out.Normalized().Y(), out.Normalized().X());
      const double markHalf = 0.6 * 2.5 * static_cast<double>(std::max<std::size_t>(row.mark.size(), 3)) / 2 * sp;
      const double past = leafOutside ? std::max(markHalf, row.width / 2) : markHalf;
      const gp_Pnt2d c = proj.uv(face).Translated(out.Normalized() * (half + 1.0 * sp) + along * (past + half + 0.8 * sp));
      Item box;
      box.kind = Item::Kind::Polyline;
      box.pen = Pen::Visible;
      box.closed = true;
      box.points = {gp_Pnt2d(c.X() - half, c.Y() - half), gp_Pnt2d(c.X() + half, c.Y() - half), gp_Pnt2d(c.X() + half, c.Y() + half),
                    gp_Pnt2d(c.X() - half, c.Y() + half)};
      view.items.push_back(std::move(box));
      Item word;
      word.kind = Item::Kind::Text;
      word.pen = Pen::Text;
      word.points = {c};
      word.text = "防";
      word.height = 2.4;
      word.hAlign = 1;
      word.vAlign = 1;
      view.items.push_back(std::move(word));
      view.symbols.insert("fire_equipment|" + row.fireSpec);
    }
  }
  // A2-2 (docs/lanes/drawsmall.md): the 空気の流れ of the ventilation path table's ways (docs/338, docs/384) on the plan
  // of the rooms' storey, as 豊中市's シックハウス平面図記載例 draws them: an arrow across each room, once for a way two
  // 居室 share. Plans with the devices only (not framing, bracing or insulation plans).
  // Lane sheeteyes1: not on the services' plan: it draws neither the vents nor the fans the arrows go between.
  if (spec.kind == ViewKind::Plan && spec.framingPreset.empty() && spec.bracingFloor.empty() && !spec.insulation && !spec.mep) {
    const double cutZ = spec.frame.Location().Z();
    double nextFloor = cutZ + 3000.0;
    for (const doc::FloorLevel& l : document.settings().levels)
      if (doc::isFloorLevelName(l.name) && l.elevation > cutZ + 1.0) nextFloor = std::min(nextFloor, l.elevation);
    const double lowest = cutZ - (spec.depth > 0 ? spec.depth : 1500.0);
    std::set<std::tuple<long long, long long, long long, long long>> seen;
    for (const doc::VentilationPathRow& row : doc::ventilationPaths(document))
      for (const doc::VentilationPathRow::Step& step : row.steps) {
        if (step.floor < lowest || step.floor >= nextFloor) continue;
        const gp_Pnt2d a = proj.uv(step.from), b = proj.uv(step.to);
        if (!seen.insert({std::llround(a.X()), std::llround(a.Y()), std::llround(b.X()), std::llround(b.Y())}).second) continue;
        std::vector<gp_Pnt2d> outline;
        for (const gp_Pnt& p : step.outline) outline.push_back(proj.uv(p));
        view.airflows.push_back({a, b, step.room, std::move(outline)});
      }
    if (!view.airflows.empty()) view.symbols.insert("airflow");
  }
  // Lane doma (docs/lanes/doma.md): the earth floors' words on a plan, after everything drawn in the rooms (so they
  // keep off it), then the room tags once more: off the bracing marks and the earth floors' words too.
  if (spec.kind == ViewKind::Plan && doc::storeyPlan(spec) && spec.bracingFloor.empty() && !spec.insulation)
    addEarthFloors(document, spec, proj, view);
  // Lane rebarloft (docs/lanes/rebarloft.md): the 小屋裏物置 on the plan of the storey it is used from and on the sections.
  if (!detail::frameElevation(spec))  // lane plainframe1: the 軸組図 is the frame only
  for (Item& i : doc::atticStorageItems(document, spec, proj.toLocal, view.bracingMarks)) view.items.push_back(std::move(i));
  // Lane porch (docs/lanes/porch.md): the porches' and outside steps' words and the steps' way up.
  for (Item& i : doc::porchItems(document, spec, proj.toLocal, view.bracingMarks)) view.items.push_back(std::move(i));
  // Lane baywindow (docs/lanes/baywindow.md): the bay windows' words and the glass of their side windows.
  for (Item& i : doc::bayWindowItems(document, spec, proj.toLocal, view.bracingMarks)) view.items.push_back(std::move(i));
  // Lane hdraw (例題H の最後の比べ #3): the sections' rooms, their names and ceiling heights (規則 第1条の3 表一).
  doc::addBalconyWords(document, spec, proj.toLocal, view.bracingMarks);  // lane hdraw (#13)
  if (spec.kind == ViewKind::Plan && spec.framingPreset.empty() && placeRoomTags) placeRoomTags();
  detail::addBeamsAbove(document, spec, view);  // lane submitset
  std::vector<std::string> sectionWords;  // lane plainframe1: the sections written once for a kind of member
  if (spec.memberLabels) {
    const auto quantities = construction::takeOff(
        document,
        nlohmann::json{{"tags", spec.tags}, {"within", spec.within}, {"visible_only", !spec.includeHidden}}
            .dump());
    if (!quantities) return R::failure(quantities.error());
    const auto report = nlohmann::json::parse(*quantities);
    // Lane framegen (M-8, framerules §5.4): the letters of the lintels' and the window sills' marks (roles.json
    // mark_prefix, MG・MD) are not the usual ones, so the drawing says what they are. Lane drawlabels (D-19): every
    // role has letters of its own now (DD 土台, DS 胴差 ...: ConstructionQuantity.cpp), so the drawing says them all.
    // Lane ownerans1: one letter may stand for several roles (G: 床梁・小屋梁・登り梁), each name said once.
    std::map<std::string, std::vector<std::string>> openingLetters;
    const auto materials = doc::Modeler::structuralMaterialsOf(document);
    const auto materialOf = [&](const std::string& role) {
      if (construction::materialWithPart(role)) return std::string();  // lane roofux1fix
      for (const auto& m : materials)
        if (m.role == role) return m.material;
      if (role == "wall_panel" || role == "floor_sheathing") return std::string();  // lane houses2: 「それ以外」 is the timber's
      for (const auto& m : materials)
        if (m.role == "default") return m.material;
      return std::string();
    };
    // Lane structdraw (C-2): each mark's count and lengths from the take-off's rows (the marks differ by length).
    std::map<std::string, std::pair<int, std::set<long>>> markRows;
    for (const auto& part : report.at("parts")) {
      auto& r = markRows[part.value("mark", std::string())];
      ++r.first;
      if (part.contains("length_mm") && part.at("length_mm").is_number()) r.second.insert(std::lround(part.at("length_mm").get<double>()));
    }
    const auto gradeOf = [&](const std::string& role) {
      if (construction::materialWithPart(role)) return std::string("—");  // no structural grade
      for (const auto& m : materials)
        if (m.role == role) return m.grade;
      if (role == "wall_panel" || role == "floor_sheathing") return std::string();
      for (const auto& m : materials)
        if (m.role == "default") return m.grade;
      return std::string();
    };
    for (const auto& part : report.at("parts")) {
      if (!drawn.count(part.at("id").get<std::string>())) continue;
      const auto& at = part.at("position");
      const gp_Pnt p(at[0].get<double>(), at[1].get<double>(), at[2].get<double>());
      const double depth = proj.local(p).Z();
      // Lane drawmarks (M-8): its outline as seen here (the convex hull of its corners), for its leader and words; and
      // where the view's plane cuts it, the cut's corners (its straight edges through the plane).
      std::vector<gp_Pnt2d> body, cut;
      if (const doc::Object* o = document.find(part.at("id").get<std::string>()); o && !o->shape.IsNull()) {
        const TopoDS_Shape shape = document.worldShape(*o);
        std::vector<gp_Pnt2d> corners;
        for (TopExp_Explorer v(shape, TopAbs_VERTEX); v.More(); v.Next())
          corners.push_back(proj.uv(BRep_Tool::Pnt(TopoDS::Vertex(v.Current()))));
        body = convexHull(std::move(corners));
        if (cutting && spec.kind == ViewKind::Section)
          for (TopExp_Explorer e(shape, TopAbs_EDGE); e.More(); e.Next()) {
            TopoDS_Vertex v0, v1;
            TopExp::Vertices(TopoDS::Edge(e.Current()), v0, v1);
            if (v0.IsNull() || v1.IsNull()) continue;
            const gp_Pnt a = proj.local(BRep_Tool::Pnt(v0)), b = proj.local(BRep_Tool::Pnt(v1));
            if (a.Z() * b.Z() >= 0) continue;
            const double t = a.Z() / (a.Z() - b.Z());
            cut.emplace_back(a.X() + (b.X() - a.X()) * t, a.Y() + (b.Y() - a.Y()) * t);
          }
      }
      // Lane drawmarks (M-8, the 「冂」 of framerules §3): a member the 軸組図's plane cuts (a 梁・桁・母屋・垂木 crossing
      // the grid line) is drawn as its cut, which with no fill was a bare box (例題F Y1 at X12: the 下屋's 105 square,
      // its lower side under a mark's blank, read 「冂」). It is drawn as a cut structural timber is (the crossed square,
      // as the plans' 管柱 of docs/340 and the 構造材 of the usual drawing symbols), told in the legend.
      if (cut = convexHull(std::move(cut)); cut.size() == 4) {
        view.items.push_back(line(Pen::Cut, cut[0], cut[2]));
        view.items.push_back(line(Pen::Cut, cut[1], cut[3]));
        view.symbols.insert("member_cut");
      }
      if (cutting && (depth > kOnPlane || depth < -keepDepth)) continue;
      const std::string mark = part.at("mark").get<std::string>();
      const std::string role = part.value("role", std::string());
      {
        std::string letters = mark;
        while (!letters.empty() && std::isdigit(static_cast<unsigned char>(letters.back()))) letters.pop_back();
        auto& names = openingLetters[letters];
        const std::string name = part.value("role_name", role);
        if (std::find(names.begin(), names.end(), name) == names.end()) names.push_back(name);
      }
      gp_Pnt2d pointed = proj.uv(p);
      // Lane sitefix3 (C-3): on the construction set's 軸組図 the leader's end is on what is drawn: a rafter running away from
      // the line is drawn for the depth of the view only, and its middle may be behind that (the mark pointed at nothing).
      if (cutting && spec.workInFull && spec.kind == ViewKind::Section && spec.sectionDepth > 0)
        if (const doc::Object* o = document.find(part.at("id").get<std::string>()); o && !o->shape.IsNull()) {
          std::vector<gp_Pnt2d> seen;
          const TopoDS_Shape shape = document.worldShape(*o);
          for (TopExp_Explorer e(shape, TopAbs_EDGE); e.More(); e.Next()) {
            TopoDS_Vertex v0, v1;
            TopExp::Vertices(TopoDS::Edge(e.Current()), v0, v1);
            if (v0.IsNull() || v1.IsNull()) continue;
            const gp_Pnt a = proj.local(BRep_Tool::Pnt(v0)), b = proj.local(BRep_Tool::Pnt(v1));
            double from = 0.0, to = 1.0;  // the part of the edge between the plane and the view's depth
            const double run = b.Z() - a.Z();
            if (std::abs(run) < 1e-9) {
              if (a.Z() > 1e-6 || a.Z() < -spec.sectionDepth - 1e-6) continue;
            } else {
              const double t0 = (0.0 - a.Z()) / run, t1 = (-spec.sectionDepth - a.Z()) / run;
              from = std::max(from, std::min(t0, t1)), to = std::min(to, std::max(t0, t1));
              if (from > to) continue;
            }
            for (const double t : {from, to}) seen.emplace_back(a.X() + (b.X() - a.X()) * t, a.Y() + (b.Y() - a.Y()) * t);
          }
          seen = convexHull(std::move(seen));
          if (seen.size() >= 3) {
            double u0 = 1e300, u1 = -1e300, w0 = 1e300, w1 = -1e300;
            for (const gp_Pnt2d& q : seen) u0 = std::min(u0, q.X()), u1 = std::max(u1, q.X()), w0 = std::min(w0, q.Y()), w1 = std::max(w1, q.Y());
            if (pointed.X() < u0 - 1 || pointed.X() > u1 + 1 || pointed.Y() < w0 - 1 || pointed.Y() > w1 + 1) {
              pointed = gp_Pnt2d((u0 + u1) / 2, (w0 + w1) / 2);
            }
            body = seen;  // (the mark is moved along it below: along what is drawn only)
          }
        }
      // Lane workset2 (例題K: a beam across the line a 伏図 is parted at had its mark on one of the two sheets): on the other too, in
      // the middle of what is drawn there.
      if (spec.workInFull && spec.kind == ViewKind::Plan && spec.window && body.size() >= 3) {
        const auto& w = *spec.window;
        double u0 = 1e300, u1 = -1e300, v0 = 1e300, v1 = -1e300;
        for (const gp_Pnt2d& q : body) u0 = std::min(u0, q.X()), u1 = std::max(u1, q.X()), v0 = std::min(v0, q.Y()), v1 = std::max(v1, q.Y());
        const bool level = std::min(u1 - u0, v1 - v0) < 400.0, out = pointed.X() < w[0] || pointed.X() > w[2] || pointed.Y() < w[1] || pointed.Y() > w[3];
        u0 = std::max(u0, w[0]), u1 = std::min(u1, w[2]), v0 = std::max(v0, w[1]), v1 = std::min(v1, w[3]);
        if (level && u1 > u0 && v1 > v0 && std::max(u1 - u0, v1 - v0) > 800.0) {
          if (out) pointed = gp_Pnt2d((u0 + u1) / 2, (v0 + v1) / 2);
          body = {gp_Pnt2d(u0, v0), gp_Pnt2d(u1, v0), gp_Pnt2d(u1, v1), gp_Pnt2d(u0, v1)};  // (the mark is moved along it below: not off the sheet)
        }
      }
      view.members.push_back({pointed, mark + " " + part.at("section").get<std::string>(), std::move(body), role,
                              part.value("role_name", role),
                              part.contains("part_material") ? part.at("part_material").get<std::string>() : materialOf(role)});  // lane roofparts1
      {  // lane structdraw (C-2)
        const auto& r = markRows[mark];
        std::string lengths;
        for (const long v : r.second) lengths += (lengths.empty() ? "" : "・") + std::to_string(v);
        view.members.back().lengths = lengths;
        view.members.back().count = r.first;
        view.members.back().grade = gradeOf(role);
      }
    }
    const bool plain = detail::framingPlan(spec) || detail::frameElevation(spec);  // lane plainframe1: no marks on the drawing
    if (!openingLetters.empty() && !plain) {
      std::string legend;
      for (const auto& [letters, names] : openingLetters) {
        std::string joined;
        for (const auto& n : names) joined += (joined.empty() ? "" : "・") + n;
        legend += (legend.empty() ? "" : "　") + letters + "：" + joined;
      }
      view.calculationNotes.push_back("部材符号の頭の字　" + legend);
    }
    if (!report.at("complete").get<bool>())
      view.notes.push_back("部材情報の不足・編集後の寸法など、拾い出しに未評価があります");
    // docs/307: a row of the same member at an even pitch (joists, rafters, studs) is marked once, in
    // the middle of the row, with its pitch ("J01 45×60 @455"), as framing plans write it; the members
    // are all still drawn. Rows of 3 or more, side by side along one direction, the same distance apart.
    // Lane drawlabels (D-19): the 「@」 only for the members that are set out in rows (根太・垂木・間柱・大引・床束・
    // 母屋・小屋束・登り梁・転び止め): columns side by side keep a mark each (例題F Y1「C05 105×105 @910」), and the
    // pieces of one member laid end to end (a 胴差 or a 土台 between columns) are one member with one mark, no 「@」
    // (「B20 120×240 @910」).
    std::vector<View::MemberMark> marks = std::move(view.members);
    view.members.clear();
    std::vector<bool> done(marks.size(), false);
    // Lane housefix1 (docs/lanes/houses2.md §6 3): the distance the 間柱 and the 大引 are set out at is to what stands next to
    // them in their row, a column or a 土台 too: marks go by length, and between two of the same mark there may be others
    // (「@910」 for studs at 455 between columns, 「@3640」 for 大引 at 910).
    std::vector<std::array<std::vector<double>, 2>> beside(marks.size());  // by the axis they stand along
    {
      static const std::map<std::string, std::set<std::string>> kNext = {{"stud", {"stud", "column", "through_column"}},
                                                                        {"floor_girder", {"floor_girder", "sill"}}};
      const auto sideOf = [](const View::MemberMark& m, int axis) {
        std::array<double, 2> r{1e300, -1e300};
        for (const gp_Pnt2d& p : m.body) {
          const double v = axis == 0 ? p.X() : p.Y();
          r = {std::min(r[0], v), std::max(r[1], v)};
        }
        return r;
      };
      for (std::size_t k = 0; k < marks.size(); ++k) {
        const auto next = kNext.find(marks[k].role);
        if (next == kNext.end() || marks[k].body.size() < 3) continue;
        for (const int axis : {0, 1}) {
          const auto a = sideOf(marks[k], axis), c = sideOf(marks[k], 1 - axis);
          if (a[1] - a[0] > c[1] - c[0] + 1.0) continue;  // it runs along this axis: not side by side (a cut end is square)
          double before = 1e300, after = 1e300;
          for (std::size_t j = 0; j < marks.size(); ++j) {
            if (j == k || !next->second.count(marks[j].role) || marks[j].body.size() < 3) continue;
            const auto b = sideOf(marks[j], axis), d = sideOf(marks[j], 1 - axis);
            const bool post = marks[j].role == "column" || marks[j].role == "through_column";
            if ((!post && b[1] - b[0] > d[1] - d[0] + 1.0) || std::min(c[1], d[1]) - std::max(c[0], d[0]) < 0.5 * std::min(c[1] - c[0], d[1] - d[0])) continue;
            const double by = (b[0] + b[1] - a[0] - a[1]) / 2;
            if (by > 1.0) after = std::min(after, by);
            else if (by < -1.0) before = std::min(before, -by);
          }
          for (const double by : {before, after})
            if (by < 1e200) beside[k][static_cast<std::size_t>(axis)].push_back(by);
        }
      }
      const std::map<std::string, double> setOut = doc::usualSpacing(document);  // of the model: not a view's odd ends
      for (std::size_t k = 0; k < marks.size(); ++k)
        for (const auto& by : beside[k])
          for (const double v : by)
            if (const auto usual = setOut.find(marks[k].role); usual != setOut.end() && std::abs(v - usual->second) < 1.0)
              marks[k].spacing = usual->second;
    }
    // A vertical member's mark (a column, a stud) is put in the middle of the longest part of it clear of the level
    // members across it: a through column's middle is at the 2FL, where the 胴差's mark is (D-19「2FL の帯に 2 符号」).
    {
      struct Span {
        double u0, u1, v0, v1;
      };
      const auto spanOf = [](const View::MemberMark& m) -> std::optional<Span> {
        if (m.body.size() < 3) return std::nullopt;
        Span s{1e300, -1e300, 1e300, -1e300};
        for (const gp_Pnt2d& p : m.body) {
          s.u0 = std::min(s.u0, p.X()), s.u1 = std::max(s.u1, p.X());
          s.v0 = std::min(s.v0, p.Y()), s.v1 = std::max(s.v1, p.Y());
        }
        return s;
      };
      std::vector<Span> level;
      for (const auto& m : marks)
        if (const auto s = spanOf(m); s && s->u1 - s->u0 > 3 * (s->v1 - s->v0)) level.push_back(*s);
      for (auto& m : marks) {
        const auto s = spanOf(m);
        if (!s || s->v1 - s->v0 < 3 * (s->u1 - s->u0)) continue;
        std::vector<std::pair<double, double>> under;
        for (const Span& l : level)
          if (l.u0 < s->u1 && l.u1 > s->u0 && l.v1 > s->v0 && l.v0 < s->v1) under.push_back({l.v0, l.v1});
        if (under.empty()) continue;
        std::sort(under.begin(), under.end());
        double from = s->v0, best = -1, at = m.at.Y();
        for (const auto& [a, b] : under) {
          if (a - from > best) best = a - from, at = (from + a) / 2;
          from = std::max(from, b);
        }
        if (s->v1 - from > best) best = s->v1 - from, at = (from + s->v1) / 2;
        if (best > 0) m.at.SetY(at);
      }
    }
    // Lane sitefix3 (C-3): a 筋かい's mark on the construction set's 軸組図 is pointed where no post or stud crosses it (its
    // middle is where the 間柱 is: two leaders to one point, and which was which could not be told).
    if (spec.workInFull && spec.kind == ViewKind::Section) {
      const auto extent = [](const View::MemberMark& m, int axis) {
        double lo = 1e300, hi = -1e300;
        for (const gp_Pnt2d& p : m.body) lo = std::min(lo, axis == 0 ? p.X() : p.Y()), hi = std::max(hi, axis == 0 ? p.X() : p.Y());
        return std::make_pair(lo, hi);
      };
      for (auto& m : marks) {
        if (m.role != "brace" || m.body.size() < 4) continue;
        gp_Pnt2d a = m.body[0], b = m.body[1];
        for (const gp_Pnt2d& p : m.body)
          for (const gp_Pnt2d& q : m.body)
            if (p.Distance(q) > a.Distance(b)) a = p, b = q;
        const gp_Vec2d along(a, b);
        if (std::abs(along.X()) < 1.0 || std::abs(along.Y()) < 1.0) continue;
        const gp_Pnt2d middle = m.at;
        for (const double t : {0.0, 0.1, -0.1, 0.15, -0.15, 0.2, -0.2, 0.25, -0.25}) {
          const gp_Pnt2d p = middle.Translated(along * t);
          const bool crossed = std::any_of(marks.begin(), marks.end(), [&](const View::MemberMark& o) {
            if (&o == &m || o.body.size() < 3 || o.role == "brace") return false;
            const auto [u0, u1] = extent(o, 0);
            const auto [w0, w1] = extent(o, 1);
            return p.X() > u0 - 60 && p.X() < u1 + 60 && p.Y() > w0 - 60 && p.Y() < w1 + 60;
          });
          if (crossed) continue;
          m.at = p;
          break;
        }
      }
    }
    // Lane sitefix3 (C-5): a 土台's mark points beside a 人通口, not into it (the 人通口's own leader ends there).
    if (spec.workInFull && spec.kind == ViewKind::Plan && spec.framingPreset == "foundation")
      for (const doc::Object& root : document.objects()) {
        const auto stored = root.attributes.find("foundation_plan");
        if (stored == root.attributes.end() || !document.isVisible(root.id)) continue;
        const nlohmann::json plan = nlohmann::json::parse(stored->second, nullptr, false);
        if (!plan.is_object() || !plan.contains("inputs")) continue;
        for (const auto& p : doc::foundationPassageRows(plan)) {
          if (!p.is_object() || !p.contains("at") || !p.at("at").is_array() || p.at("at").size() != 2 || !p.contains("along")) continue;
          const double ax = p.at("along")[0].get<double>(), ay = p.at("along")[1].get<double>(), reach = p.value("width", 600.0) / 2 + 100.0;
          const gp_Pnt middle(p.at("at")[0].get<double>(), p.at("at")[1].get<double>(), 0);
          const gp_Pnt2d c = proj.uv(middle), to = proj.uv(middle.Translated(gp_Vec(ax, ay, 0)));
          const gp_Vec2d along(c, to);
          if (along.Magnitude() < 0.5) continue;
          for (auto& m : marks) {
            if (m.role != "sill" || m.body.size() < 3) continue;
            const double at = gp_Vec2d(c, m.at).Dot(along), off = std::abs(gp_Vec2d(c, m.at).Crossed(along));
            if (off > 100.0 || std::abs(at) >= reach) continue;
            double lo = 1e300, hi = -1e300;  // the 土台 itself, along it
            for (const gp_Pnt2d& b : m.body) lo = std::min(lo, gp_Vec2d(c, b).Dot(along)), hi = std::max(hi, gp_Vec2d(c, b).Dot(along));
            if (const bool after = hi - reach >= -reach - lo; after ? hi > reach + 100.0 : lo < -reach - 100.0)
              m.at.Translate(along * ((after ? reach : -reach) - at));
          }
        }
      }
    // Lane drawreview6 (例題N Y5通り軸組図: G07's leader ended on the cut of the beam across its middle, and read as that one's): on a
    // section a beam's mark points beside the cut ends that lie over its middle.
    if (spec.kind == ViewKind::Section) {
      struct Extent {
        double u0 = 1e300, u1 = -1e300, v0 = 1e300, v1 = -1e300;
      };
      std::vector<Extent> extents(marks.size());
      for (std::size_t k = 0; k < marks.size(); ++k)
        for (const gp_Pnt2d& p : marks[k].body)
          extents[k] = {std::min(extents[k].u0, p.X()), std::max(extents[k].u1, p.X()), std::min(extents[k].v0, p.Y()), std::max(extents[k].v1, p.Y())};
      static const std::set<std::string> kBeams = {"sill", "floor_girder", "rim_beam", "floor_beam", "eave_beam", "roof_beam", "ridge", "purlin"};
      const double clearBy = 1.0 * (spec.paperScale > 0 ? spec.paperScale : 100.0);
      for (std::size_t k = 0; k < marks.size(); ++k) {
        const Extent& own = extents[k];
        if (marks[k].body.size() < 3 || !kBeams.count(marks[k].role) || own.u1 - own.u0 < 3 * (own.v1 - own.v0)) continue;
        const auto over = [&](double u) {
          for (std::size_t j = 0; j < marks.size(); ++j) {
            const Extent& o = extents[j];
            if (j == k || marks[j].body.size() < 3 || !kBeams.count(marks[j].role) || o.u1 - o.u0 > 2 * (o.v1 - o.v0)) continue;
            if (marks[k].at.Y() > o.v0 && marks[k].at.Y() < o.v1 && u > o.u0 - clearBy && u < o.u1 + clearBy) return true;
          }
          return false;
        };
        if (!over(marks[k].at.X())) continue;
        for (const double part : {0.1, 0.15, 0.2, 0.25, 0.3, 0.35, 0.4}) {
          const double u = marks[k].at.X() - part * (own.u1 - own.u0), w = marks[k].at.X() + part * (own.u1 - own.u0);
          if (u > own.u0 + clearBy && !over(u)) marks[k].at.SetX(u);
          else if (w < own.u1 - clearBy && !over(w)) marks[k].at.SetX(w);
          else continue;
          break;
        }
      }
    }
    static const std::set<std::string> kInRows = {"joist", "rafter", "stud", "floor_girder", "floor_post", "purlin",
                                                  "roof_post", "sloped_beam", "eave_arm", "verge_arm", "blocking", "floor_sheathing",
                                                  "roof_nuki", "roof_sway_brace"};  // lane sway1
    for (const int axis : {0, 1}) {
      const auto along = [&](std::size_t k) { return axis == 0 ? marks[k].at.X() : marks[k].at.Y(); };
      const auto across = [&](std::size_t k) { return axis == 0 ? marks[k].at.Y() : marks[k].at.X(); };
      std::map<std::pair<std::string, long long>, std::vector<std::size_t>> rows;
      for (std::size_t k = 0; k < marks.size(); ++k)
        if (!done[k]) rows[{marks[k].text, std::llround(across(k))}].push_back(k);
      for (auto& [key, row] : rows) {
        std::sort(row.begin(), row.end(), [&](std::size_t x, std::size_t y) { return along(x) < along(y); });
        std::size_t start = 0;
        while (start + 2 < row.size()) {
          const double step = along(row[start + 1]) - along(row[start]);
          std::size_t end = start + 1;
          while (end + 1 < row.size() && std::abs(along(row[end + 1]) - along(row[end]) - step) < 1.0) ++end;
          // side by side: each narrower along the row than the step (pieces end to end are one member, below)
          bool sideBySide = true;
          for (std::size_t k = start; k <= end && sideBySide; ++k) {
            double lo = 1e300, hi = -1e300;
            for (const gp_Pnt2d& p : marks[row[k]].body) lo = std::min(lo, axis == 0 ? p.X() : p.Y()), hi = std::max(hi, axis == 0 ? p.X() : p.Y());
            sideBySide = marks[row[k]].body.empty() || hi - lo < step - 1.0;
            // Lane drawreview5 (例題K 「OB02 大引 @3640」): on a plan a long member lying along the row is in one line with the
            // next (a gap between them), not beside it: the step is no pitch.
            static const std::set<std::string> kLong = {"joist", "rafter", "floor_girder", "purlin", "sloped_beam", "eave_arm", "verge_arm"};
            if (sideBySide && spec.kind == ViewKind::Plan && kLong.count(marks[row[k]].role)) {
              double lo2 = 1e300, hi2 = -1e300;
              for (const gp_Pnt2d& p : marks[row[k]].body) lo2 = std::min(lo2, axis == 0 ? p.Y() : p.X()), hi2 = std::max(hi2, axis == 0 ? p.Y() : p.X());
              sideBySide = marks[row[k]].body.empty() || hi - lo <= hi2 - lo2 + 1.0;
            }
          }
          // Lane housefix1: 間柱 and 大引 with nothing next to them on this view are not a row (「@3640」 of 大引 at 910): each its mark.
          if ((marks[row[start]].role == "stud" || marks[row[start]].role == "floor_girder") && marks[row[start]].body.size() >= 3)
            sideBySide = sideBySide && std::any_of(row.begin() + static_cast<std::ptrdiff_t>(start), row.begin() + static_cast<std::ptrdiff_t>(end) + 1,
                                                   [&](std::size_t k) { return !beside[k][static_cast<std::size_t>(axis)].empty(); });
          // Lane drawpolish3 (例題K 部材符号表「OB02 大引 @3640」 where the 大引 stand at 910): with a member of another mark
          // between two of them the step is not the members' pitch: each its own mark, no 「@」.
          bool alone = true;
          for (std::size_t j = 0; alone && spec.workInFull && j < marks.size(); ++j) {
            const View::MemberMark& r = marks[row[start]];
            if (marks[j].role != r.role || marks[j].text == r.text) continue;
            if (along(j) < along(row[start]) + 1.0 || along(j) > along(row[end]) - 1.0) continue;
            const auto reach = [&](const View::MemberMark& m) {
              double lo = axis == 0 ? m.at.Y() : m.at.X(), hi = lo;
              for (const gp_Pnt2d& p : m.body) lo = std::min(lo, axis == 0 ? p.Y() : p.X()), hi = std::max(hi, axis == 0 ? p.Y() : p.X());
              return std::make_pair(lo, hi);
            };
            const auto [lo, hi] = reach(r);
            const auto [lo2, hi2] = reach(marks[j]);
            alone = hi2 < lo + 1.0 || lo2 > hi - 1.0;
          }
          // Lane drawreview5 (例題K 「OB05 大引 @1820」): nor a 土台 between two 大引: it carries the floor as they do, and is no
          // mark here (the 床伏図 has it as an outline).
          if (alone && sideBySide && spec.workInFull && spec.kind == ViewKind::Plan && end - start >= 2 && marks[row[start]].role == "floor_girder") {
            double lo = 1e300, hi = -1e300;  // the 大引's reach across the row
            for (const gp_Pnt2d& p : marks[row[start]].body) lo = std::min(lo, axis == 0 ? p.Y() : p.X()), hi = std::max(hi, axis == 0 ? p.Y() : p.X());
            for (const doc::Object& o : document.objects()) {
              const auto kind = o.attributes.find("kind");
              if (kind == o.attributes.end() || kind->second != "sill" || o.attributes.count("display_only") || o.shape.IsNull() || !document.isVisible(o.id)) continue;
              const Bnd_Box b = document.worldBounds(o);
              if (b.IsVoid()) continue;
              const gp_Pnt2d p = proj.uv(b.CornerMin()), q = proj.uv(b.CornerMax());
              const auto [a0, a1] = std::minmax({axis == 0 ? p.X() : p.Y(), axis == 0 ? q.X() : q.Y()});
              const auto [c0, c1] = std::minmax({axis == 0 ? p.Y() : p.X(), axis == 0 ? q.Y() : q.X()});
              // one that lies across the row's way, as the 大引 do (not the one their ends are on)
              if (a1 - a0 > c1 - c0 || (a0 + a1) / 2 < along(row[start]) + 1.0 || (a0 + a1) / 2 > along(row[end]) - 1.0) continue;
              if (c1 > lo + 1.0 && c0 < hi - 1.0) alone = false;
            }
          }
          if (step > 1.0 && end - start >= 2 && sideBySide && alone && kInRows.count(marks[row[start]].role)) {
            View::MemberMark one = marks[row[(start + end) / 2]];
            // Lane housefix1: the most frequent distance to what stands next to them, where the row has such (above).
            double every = step;
            std::map<long long, int> next;
            for (std::size_t k = start; k <= end; ++k)
              for (const double by : beside[row[k]][static_cast<std::size_t>(axis)]) ++next[std::llround(by)];
            int most = 0;
            for (const auto& [by, n] : next)
              if (n > most && static_cast<double>(by) < step + 1.0) every = static_cast<double>(by), most = n;
            if (most > 0) {  // lane drawfix2: as they are, not to the millimetre (the 割付's note beside said 447.5 for 448)
              double sum = 0;
              int n = 0;
              for (std::size_t k = start; k <= end; ++k)
                for (const double by : beside[row[k]][static_cast<std::size_t>(axis)])
                  if (std::abs(by - every) < 0.6) sum += by, ++n;
              if (n > 0) every = sum / n;
            }
            if (!next.empty()) one.spacing = every;
            one.text += " @" + placing::tenths(every);
            view.members.push_back(one);
            for (std::size_t k = start; k <= end; ++k) done[row[k]] = true;
            start = end + 1;
          } else {
            ++start;
          }
        }
      }
    }
    // (after the rows at a pitch: two rafters meeting at the ridge are each in their rows)
    bool countedRows = false;  // lane sitefix2
    // The pieces of one member laid end to end along their length (each reaching the next, the same mark): one mark in
    // the middle of the run.
    for (const int axis : {0, 1}) {
      const auto lohi = [&](std::size_t k, int a) {
        double lo = 1e300, hi = -1e300;
        for (const gp_Pnt2d& p : marks[k].body) lo = std::min(lo, a == 0 ? p.X() : p.Y()), hi = std::max(hi, a == 0 ? p.X() : p.Y());
        return std::make_pair(lo, hi);
      };
      std::map<std::pair<std::string, long long>, std::vector<std::size_t>> rows;
      for (std::size_t k = 0; k < marks.size(); ++k) {
        if (done[k] || marks[k].body.size() < 3) continue;
        const auto [lo, hi] = lohi(k, axis);
        const auto [clo, chi] = lohi(k, 1 - axis);
        if (hi - lo < 3 * (chi - clo)) continue;  // not long this way
        rows[{marks[k].text, std::llround(axis == 0 ? marks[k].at.Y() : marks[k].at.X())}].push_back(k);
      }
      for (auto& [key, row] : rows) {
        std::sort(row.begin(), row.end(), [&](std::size_t x, std::size_t y) { return lohi(x, axis).first < lohi(y, axis).first; });
        std::size_t start = 0;
        while (start < row.size()) {
          std::size_t end = start;
          double reach = lohi(row[start], axis).second;
          while (end + 1 < row.size() && lohi(row[end + 1], axis).first <= reach + 1.0) reach = std::max(reach, lohi(row[++end], axis).second);
          // Lane sitefix2 (B-14): on the construction set's 床伏図 each 床梁 has its own mark (its range reads by its ends);
          // four or more of one mark in a row, one mark with how many.
          const bool counted = spec.workInFull && spec.kind == ViewKind::Plan && marks[row[start]].role == "floor_beam";
          // Lane drawpolish3 (例題F・N 2階床伏図「G02 240 続き4本」 for two in a row): a beam of a lower tier in the same line
          // bridges the others' gap: it lies over them, not after them; each of such a line its own mark.
          bool over = false;
          for (std::size_t k = start; k < end && !over; ++k) over = lohi(row[k + 1], axis).first < lohi(row[k], axis).second - 1.0;
          if (counted && (end - start < 3 || over)) {
            start = end + 1;
            continue;
          }
          if (end > start) {
            // on the piece nearest the run's middle (at that piece's own point: the mark names what is there)
            const double mid = (lohi(row[start], axis).first + reach) / 2;
            std::size_t best = start;
            for (std::size_t k = start; k <= end; ++k) {
              const auto [lo, hi] = lohi(row[k], axis);
              const auto [blo, bhi] = lohi(row[best], axis);
              if (std::abs((lo + hi) / 2 - mid) < std::abs((blo + bhi) / 2 - mid)) best = k;
            }
            view.members.push_back(marks[row[best]]);
            if (counted) view.members.back().text += doc::kInARow + std::to_string(end - start + 1) + "本", countedRows = true;
            for (std::size_t k = start; k <= end; ++k) done[row[k]] = true;
          }
          start = end + 1;
        }
      }
    }
    if (countedRows && !plain) view.calculationNotes.push_back("「続き n本」：同じ符号の床梁が同じ線に n 本続いています（1 本の範囲は梁の端から端まで）。");
    // Lane frame-roof: the rafters that run into a 隅木 or a 谷木 (配付け垂木) stand side by side at an even pitch,
    // each a little shorter than the one before, so each has a mark of its own and their middles lie on a slanted
    // line. Such a row (3 or more, the same section, an even step along and across) is marked once
    // ("R05 ほか 45×60 @448": its lowest mark and the others); every mark is still in the take-off.
    {
      struct Parsed {
        std::string letters, section;
        int number = 0;
      };
      std::vector<Parsed> parsed(marks.size());
      for (std::size_t k = 0; k < marks.size(); ++k) {
        const std::string& text = marks[k].text;
        std::size_t i = 0;
        while (i < text.size() && std::isalpha(static_cast<unsigned char>(text[i]))) ++i;
        std::size_t j = i;
        while (j < text.size() && std::isdigit(static_cast<unsigned char>(text[j]))) ++j;
        if (i == 0 || j == i || j >= text.size() || text[j] != ' ') continue;
        parsed[k] = {text.substr(0, i), text.substr(j), std::atoi(text.substr(i, j - i).c_str())};
      }
      for (const int axis : {0, 1}) {
        const auto along = [&](std::size_t k) { return axis == 0 ? marks[k].at.X() : marks[k].at.Y(); };
        const auto across = [&](std::size_t k) { return axis == 0 ? marks[k].at.Y() : marks[k].at.X(); };
        std::vector<std::size_t> order;
        for (std::size_t k = 0; k < marks.size(); ++k)
          if (!done[k] && parsed[k].letters == "R") order.push_back(k);
        std::sort(order.begin(), order.end(), [&](std::size_t x, std::size_t y) {
          return along(x) != along(y) ? along(x) < along(y) : across(x) < across(y);
        });
        for (std::size_t a = 0; a < order.size(); ++a) {
          if (done[order[a]]) continue;
          for (std::size_t b = a + 1; b < order.size(); ++b) {
            const std::size_t first = order[a], second = order[b];
            const double step = along(second) - along(first), drift = across(second) - across(first);
            if (step > 1000.0) break;
            if (done[second] || step <= 1.0 || std::abs(drift) > step || parsed[second].section != parsed[first].section)
              continue;
            std::vector<std::size_t> row{first, second};
            for (std::size_t c = b + 1; c < order.size(); ++c) {
              const std::size_t next = order[c];
              if (done[next] || parsed[next].section != parsed[first].section) continue;
              if (std::abs(along(next) - along(row.back()) - step) < 1.0 &&
                  std::abs(across(next) - across(row.back()) - drift) < 1.0)
                row.push_back(next);
              else if (along(next) - along(row.back()) > step + 1.0)
                break;
            }
            if (row.size() < 3) continue;
            int low = parsed[first].number, high = low;  // high: whether the marks differ
            for (const std::size_t k : row) {
              low = std::min(low, parsed[k].number);
              high = std::max(high, parsed[k].number);
              done[k] = true;
            }
            View::MemberMark one = marks[row[row.size() / 2]];
            char text[96];
            if (low == high)
              std::snprintf(text, sizeof text, "R%02d%s @%s", low, parsed[first].section.c_str(), placing::tenths(step).c_str());
            else
              std::snprintf(text, sizeof text, "R%02d ほか%s @%s", low, parsed[first].section.c_str(), placing::tenths(step).c_str());
            one.text = text;
            view.members.push_back(one);
            break;
          }
        }
      }
    }
    for (std::size_t k = 0; k < marks.size(); ++k)
      if (!done[k]) view.members.push_back(marks[k]);
    if (plain) sectionWords = detail::sectionsInsteadOfMarks(spec, marks, view);  // lane plainframe1
  }
  // docs/344: the wall quantity's notice on the drawings of the structure only (bracing plans, framing plans and
  // elevations), not on every plan, section and elevation. Lane ifix (例題I 誤-4): not on the 杭位置図 either (its notes are
  // the piles' only: addPileMarks).
  // Lane structdraw (C-1): not on the framing plans (伏図): the 壁量 is the bracing plans' and the tables' (it filled the top
  // of every 伏図 and split them into parts).
  std::string wallBasis;
  if (!sitePlan && !spec.pilePlan && document.settings().wallCalculation != "{}" && !spec.bracingFloor.empty()) {
    // Lane plainframe1: the quantity needed and what it comes to are the 壁量計算表's; the plan does not say where its range ends.
    const auto wall = construction::checkWallQuantity(document);
    if (wall) {
      const std::string notice = nlohmann::json::parse(*wall).at("notice").get<std::string>();
      view.leftOutWords.push_back(notice);
      const auto from = notice.find("壁量の根拠: "), to = from == std::string::npos ? from : notice.find("。", from);
      if (to != std::string::npos) wallBasis = notice.substr(from, to - from);
    }
    else view.leftOutWords.push_back("壁量は未評価: " + wall.error());
  }
  if (!doc::storeyPlan(spec) && !spec.pilePlan) {  // lane ifix (誤-4): the 杭位置図 has the piles' notes only
    view.notes.push_back(
        "意匠・概略の検討用。断面・接合の照査は行っていません。符号は同じ対象条件の拾い出し表に対応します");
    // Lane structdraw (C-1): only when there is no foundation plan (its shape and sizes are drawn and detailed otherwise).
    bool foundationPlan = false;
    for (const doc::Object& o : document.objects()) foundationPlan = foundationPlan || o.attributes.count("foundation_plan");
    if (spec.framingPreset == "foundation" && !foundationPlan)
      view.notes.push_back("選択タグの形状だけを描きます。基礎形状の有無・寸法は別途確認します");
  }
  // Lane drawlabels (docs/454 §3): the columns' numbers, clear of each other and of the finished drawing's lines.
  detail::placeColumnTags(view, std::move(columnTags), spec.paperScale > 0 ? spec.paperScale : 100.0);
  // Lane hdraw (例題H の最後の比べ #14): the room tags looked at once more, the drawing finished (the lines drawn after they
  // were placed, a counter's or a stair's, the openings' marks, ran through a name or an area left where it was).
  if (placeRoomTags) placeRoomTags();
  // Lane hdraw (例題H の最後の比べ #3): the sections' rooms, their names and ceiling heights (規則 第1条の3 表一), the drawing
  // finished (the roofs' pitch marks were drawn after them and the CH was put on them).
  {
    std::vector<Item> ceilings;
    doc::addSectionRooms(document, spec, proj.toLocal, view.items, view.dimensions, view.dimensionTextHeight, view.bracingMarks, ceilings);
    for (Item& i : ceilings) view.items.push_back(std::move(i));
  }
  // Lane structdraw (D-2): a 軸組図's levels are the ones within its members' height (and one step over: the 桁天端 of a
  // storey drawn); the levels of a storey not on this line are left off.
  if (spec.kind == ViewKind::Section && spec.memberLabels && !view.parts.empty()) {
    double top = -1e300;
    for (const View::MemberMark& mk : view.parts)
      for (const gp_Pnt2d& p : mk.body) top = std::max(top, p.Y());
    if (top > -1e299)
      view.levels.erase(std::remove_if(view.levels.begin(), view.levels.end(), [&](const LevelMark& l) { return l.v > top + (l.height ? 5000.0 : 100.0); }),
                        view.levels.end());
  }
  if (spec.mep && spec.kind == ViewKind::Plan) doc::addMepPlanMarks(document, spec, view);  // lane mep1
  if (doc::planDetail(spec)) doc::addPlanDetailMarks(document, spec, view);  // lane plandetail
  if (spec.framingPreset == doc::kCeilingPlanPreset) doc::addCeilingPlanMarks(document, spec, view);  // lane ceiling1
  if (exterior) doc::addExteriorPlanMarks(document, spec, view);  // lane exterior1
  else if (plainSite) doc::addSitePlanExterior(document, spec, view);  // lane housefix2
  if (plainSite) detail::finishSitePlan(document, spec, view);  // lane siteplan1
  // Lane drawreview6 (例題J): a dimension put on the site plan after the road was named (the 北側斜線の検討位置, out to the road's
  // far side) ran through the name: the name slides along its road to the nearest place clear of it, within the road.
  if (sitePlan) {
    const double sp = spec.paperScale > 0 ? spec.paperScale : 100.0;
    std::vector<Item> lines;
    for (const DimensionMark& d : view.dimensions) {
      const gp_Pnt2d da(d.a.XY() + d.offset.XY()), db(d.b.XY() + d.offset.XY());
      for (const auto& [p, q] : {std::pair{d.a, da}, std::pair{d.b, db}, std::pair{da, db}}) lines.push_back(line(Pen::Dimension, p, q));
    }
    for (const Item& i : view.items)  // (the checked place's distance is a line, no dimension mark)
      if (i.kind == Item::Kind::Line && i.pen == Pen::Dimension) lines.push_back(i);
    for (std::size_t k = 0; k < view.items.size(); ++k) {
      const Item name = view.items[k];
      if (name.kind != Item::Kind::Text || name.pen != Pen::Text || name.points.empty() || name.text.rfind("前面道路", 0) != 0) continue;
      if (textIsClear(name, lines, sp, 0.5)) continue;
      std::vector<Item> all = lines;
      for (std::size_t j = 0; j < view.items.size(); ++j)
        if (j != k) all.push_back(view.items[j]);
      const gp_Vec2d along(std::cos(name.angle), std::sin(name.angle));
      // The road's own lines along the name: as far as the longest of them reaches (the name's half length and 1 mm inside).
      double letters = 0;
      for (std::size_t i = 0; i < name.text.size(); ++i)
        if (const auto c = static_cast<unsigned char>(name.text[i]); (c & 0xC0) != 0x80) letters += c >= 0xE0 ? 1.0 : 0.6;
      const double half = (letters * name.height / 2 + 1.0) * sp;
      double from = 0, to = 0;
      for (const Item& i : view.items) {
        if (i.kind != Item::Kind::Line || i.pen == Pen::Dimension || i.pen == Pen::Text || i.pen == Pen::Grid || i.points.size() != 2) continue;
        const gp_Vec2d a(name.points[0], i.points[0]), b(name.points[0], i.points[1]);
        if (std::abs(a.Crossed(along)) > 20000.0 || std::abs(gp_Vec2d(i.points[0], i.points[1]).Crossed(along)) > 1.0) continue;
        const double lo = std::min(a.Dot(along), b.Dot(along)), hi = std::max(a.Dot(along), b.Dot(along));
        if (lo < 0 && hi > 0 && hi - lo > to - from) from = lo, to = hi;
      }
      for (double step = 1.0 * sp; step < to - from; step += 1.0 * sp) {
        bool moved = false;
        for (const double way : {1.0, -1.0}) {
          const double by = way * step;
          if (by - half < from || by + half > to) continue;
          Item tried = name;
          tried.points[0].Translate(along * by);
          if (!textIsClear(tried, all, sp, 0.5)) continue;
          view.items[k] = std::move(tried);
          moved = true;
          break;
        }
        if (moved) break;
      }
    }
  }
  if (electrical) doc::finishElectricalPlan(document, *electrical, view);  // lane light1
  // Lane sitefix1: what does not fit as drawn, on the sheets it is read on; every set's (docs/406 その 30), not only the
  // construction set's.
  if (doc::siteFitSheet(spec.title)) {
    std::vector<doc::SiteFit> fits = doc::siteFits(document);
    if (!spec.workInFull && !spec.forWork) fits.erase(std::remove_if(fits.begin(), fits.end(), [](const doc::SiteFit& f) { return f.workOnly; }), fits.end());
    // Lane drawreview5: a timber's joint on the 伏図 that is of that timber (例題N: the 下屋's 垂木 told on the 小屋伏図).
    if (spec.kind == ViewKind::Plan && !spec.framingPreset.empty())
      fits.erase(std::remove_if(fits.begin(), fits.end(),
                                [&](const doc::SiteFit& f) {
                                  static const std::set<std::string> kOfTimber = {"column_short", "stub_beam", "rafter_span", "beam_over_receiver"};  // lane workset2
                                  return (f.kind.rfind("joint_", 0) == 0 || kOfTimber.count(f.kind)) && std::none_of(f.ids.begin(), f.ids.end(), [&](const doc::ObjectId& id) {
                                           const doc::Object* o = document.find(id);
                                           return o && selected(document, *o, spec, true);
                                         });
                                }),
                 fits.end());
    for (std::string& note : doc::siteFitNotes(fits, spec.title)) view.calculationNotes.push_back(std::move(note));
  }
  if (spec.workInFull) doc::addWorkMarks(document, spec, view);  // lane sitefix2
  else doc::addFloorTopNote(document, spec, view);  // lane drawreview6
  if (detail::framingPlan(spec) || detail::frameElevation(spec) || !spec.bracingFloor.empty()) detail::plainNotes(document, spec, sectionWords, view);  // lane plainframe1
  // (which table the ratios are of, and when: on every sheet with the calculation's values - the repository's rule)
  if (!spec.bracingFloor.empty() && !wallBasis.empty()) view.calculationNotes.push_back(wallBasis);
  detail::openingHeightsClearOfNames(view, openingHeightsFrom, openingHeightsTo, openingHeightsWay, spec.paperScale > 0 ? spec.paperScale : 100.0);
  // Lane drawpolish2: a storey's plans besides its 平面図 (which keeps its own in the layout).
  if (spec.kind == ViewKind::Plan && std::abs(n.Z()) > 1 - 1e-9 && !view.floorPlan &&
      (ceilingPlan || (spec.framingPreset.empty() && !spec.pilePlan && (doc::storeyPlan(spec) || !spec.bracingFloor.empty() || spec.insulation))))
    detail::gridsOfStorey(view);
  // Lane drawspeed1: the drawing reaches as far as its lines do, within the window. Where it does not fill the window and a
  // timber left uncut may have reached farther that way, it is made with them all.
  if (!leftUncut.IsVoid()) {
    const auto& w = *spec.window;
    double u0, v0, u1, v1;
    leftUncut.Get(u0, v0, u1, v1);
    if ((view.minU > w[0] && u0 < view.minU) || (view.minV > w[1] && v0 < view.minV) || (view.maxU < w[2] && u1 > view.maxU) ||
        (view.maxV < w[3] && v1 > view.maxV))
      return makeViewNow(document, spec, true);
  }
  if (spec.window) clipToWindow(view, *spec.window);  // docs/383
  if (view.items.empty() && view.grids.empty()) {
    return R::failure(cutting ? "Nothing on this side of the cut: check the cut height or the side looked at"
                              : "Nothing to draw from this side");
  }
  return view;
}

std::vector<Item> deviceSymbol(const std::string& kind, const gp_Pnt2d& at, const gp_Vec2d& airflow, double unit) {
  std::vector<Item> out;
  const gp_Vec2d f = airflow.Magnitude() > 1e-12 ? airflow.Normalized() : gp_Vec2d(1, 0);
  const gp_Vec2d s(-f.Y(), f.X());
  const auto P = [&](double along, double across) { return at.Translated(f * (along * unit) + s * (across * unit)); };
  const auto seg = [&](const gp_Pnt2d& a, const gp_Pnt2d& b) {
    Item i;
    i.kind = Item::Kind::Line;
    i.pen = Pen::Visible;
    i.points = {a, b};
    out.push_back(i);
  };
  const auto ring = [&](const gp_Pnt2d& c, double r) {
    Item i;
    i.kind = Item::Kind::Arc;
    i.pen = Pen::Visible;
    i.centre = c;
    i.radius = r * unit;
    i.start = 0;
    i.sweep = 2 * M_PI;
    out.push_back(i);
  };
  const auto word = [&](const std::string& w, double height) {
    Item i;
    i.kind = Item::Kind::Text;
    i.pen = Pen::Text;
    i.points = {at};
    i.text = w;
    i.height = height;
    i.hAlign = 1;
    i.vAlign = 1;
    out.push_back(i);
  };
  const auto box = [&](double halfAlong, double halfAcross) {
    Item i;
    i.kind = Item::Kind::Polyline;
    i.pen = Pen::Visible;
    i.closed = true;
    i.points = {P(-halfAlong, -halfAcross), P(halfAlong, -halfAcross), P(halfAlong, halfAcross), P(-halfAlong, halfAcross)};
    out.push_back(i);
  };
  const auto arrow = [&](double from, double to) {  // a line along the air's way with its head at `to`
    seg(P(from, 0), P(to, 0));
    seg(P(to, 0), P(to - 0.8, 0.45));
    seg(P(to, 0), P(to - 0.8, -0.45));
  };
  if (kind == "smoke_detector" || kind == "heat_detector") {
    ring(at, 1.7);
    word(kind == "smoke_detector" ? "煙" : "熱", 2.0);
  } else if (kind == "exhaust_fan") {
    // ⊕ with the air leaving: a circle crossed, a line through it and the arrow beyond.
    ring(at, 1.1);
    seg(P(-0.78, -0.78), P(0.78, 0.78));
    seg(P(-0.78, 0.78), P(0.78, -0.78));
    seg(P(-2.2, 0), P(-1.1, 0));
    arrow(1.1, 3.0);
  } else if (kind == "range_hood") {
    box(1.6, 1.0);
    ring(P(-0.6, 0), 0.5);
    ring(P(0.6, 0), 0.5);
    arrow(1.6, 3.4);
  } else if (kind == "supply_vent") {
    // A line with two ticks across it and the arrow into the room.
    arrow(-2.4, 2.4);
    seg(P(-0.5, -0.7), P(-0.5, 0.7));
    seg(P(0.3, -0.7), P(0.3, 0.7));
  } else if (kind == "undercut") {
    arrow(-2.5, 2.5);
  } else if (kind == "water_heater") {
    box(1.8, 1.0);
    seg(P(-1.8, -1.0), P(1.8, 1.0));
  } else if (kind == "cooking_appliance") {
    // docs/337: a cooktop: its outline and three burners.
    box(1.8, 1.3);
    ring(P(-0.8, -0.5), 0.45);
    ring(P(0.8, -0.5), 0.45);
    ring(P(0, 0.55), 0.45);
  } else if (kind == "floor_hatch" || kind == doc::kCeilingHatchKind) {
    // (lane marks1: the floor's as the ceiling's; it was a dashed square)
    // Lane ceiling1: 点検口 is a crossed square (建築工事設計図書作成基準 令和2年改定 別表1), here in its frame: the crossed square
    // alone is the 管柱's on these sheets (docs/340).
    box(1.5, 1.5);
    box(1.0, 1.0);
    seg(P(-1.0, -1.0), P(1.0, 1.0));
    seg(P(-1.0, 1.0), P(1.0, -1.0));
  } else {
    if (const doc::SiteDeviceKind* site = doc::siteDeviceKind(kind)) {  // lane exterior3
      box(1.7, 1.7);
      Item w;
      w.kind = Item::Kind::Text;
      w.pen = Pen::Text;
      w.points = {at};
      w.text = site->word, w.height = 2.5, w.hAlign = w.vAlign = 1;
      out.push_back(std::move(w));
    }
    for (Item& i : mepSymbol(kind, at, unit)) out.push_back(std::move(i));  // lane mep1
    // Lane ceiling1: a kind with no symbol of its own yet is still seen, and the legend (of the same symbol) names it.
    // The lights and the like have theirs (lane light1), the same on the 天井伏図 as on the 電灯・コンセント図.
    if (kind.rfind("light:", 0) == 0) out = lightSample(kind, at, unit);  // the legend's sample ("light:<order>.<variant>")
    else if (doc::isLightDeviceKind(kind)) out = lightSymbol(kind, at, gp_Vec2d(airflow), unit);
    if (out.empty()) ring(at, 1.2), ring(at, 0.3);
  }
  return out;
}

}  // namespace sbr::draw
