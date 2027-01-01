#include "sbr/ConstructionFoundation.h"
#include "sbr/ConstructionFrame.h"
#include "sbr/FrameMemberNotes.h"  // lane sameid1: frameRootOf
#include "sbr/FoundationPiles.h"
#include "sbr/Codec.h"
#include "GroundWork.h"  // lane houses6b: dampProofUnderGround
#include "sbr/KernelError.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/FoundationDeep.h"  // docs/lanes/refbuild6.md
#include "sbr/doc/FoundationDeepWork.h"  // docs/lanes/digdetail1.md
#include "sbr/doc/FoundationRebar.h"
#include "sbr/doc/UnderfloorReach.h"
#include "sbr/doc/FoundationStepPassage.h"  // docs/lanes/stepcrawl1.md
#include "sbr/doc/PileSheets.h"  // docs/lanes/pile2.md
#include "sbr/doc/Porch.h"  // docs/lanes/porch2.md
#include "sbr/geom/Measure.h"
#include <TopExp_Explorer.hxx>
#include <BRepAdaptor_Curve.hxx>
#include <BRepAdaptor_Surface.hxx>
#include <BRepAlgoAPI_Common.hxx>
#include <BRepTools.hxx>
#include <BRepTools_WireExplorer.hxx>
#include <IntCurvesFace_ShapeIntersector.hxx>
#include <gp_Lin.hxx>
#include <BRep_Tool.hxx>
#include <TopoDS.hxx>
#include <TopTools_ListOfShape.hxx>
#include <algorithm>
#include <functional>
#include <cmath>
#include <deque>
#include <map>
#include <optional>
#include <set>
#include <stdexcept>
#include <nlohmann/json.hpp>

namespace {
using namespace sbr;
using namespace sbr::doc;
using json = nlohmann::json;
constexpr const char* kManifest = "foundation_plan";
void need(bool yes, const std::string& why) { if (!yes) throw std::runtime_error(why); }
void allowed(const json& j, const std::set<std::string>& keys) {
  need(j.is_object(), "objectが必要です");
  for (const auto& [key, unused] : j.items()) need(keys.count(key), "不明な項目: " + key);
}
double dimension(const json& j, const char* key, double fallback, bool zero = false) {
  if (!j.contains(key)) return fallback;
  need(j[key].is_number(), std::string(key) + "は数値です");
  const double value = j[key].get<double>();
  need(std::isfinite(value) && value <= 1e6 && (zero ? value >= 0 : value > 0.01), std::string(key) + "が範囲外です");
  return value;
}
json point(const gp_Pnt& p) {
  return {std::round(p.X()*1e6)/1e6, std::round(p.Y()*1e6)/1e6, std::round(p.Z()*1e6)/1e6};
}
std::string attr(const Object& o, const Document& d, const std::string& key) {
  if (const auto it = o.attributes.find(key); it != o.attributes.end()) return it->second;
  const auto* instance = std::get_if<ComponentInstance>(&o.recipe.base);
  const auto* def = instance ? d.findDefinition(instance->definitionId) : nullptr;
  if (def && def->objects.size() == 1) {
    const auto it = def->objects[0].attributes.find(key);
    if (it != def->objects[0].attributes.end()) return it->second;
  }
  return {};
}
// Lane frameinputs (抜-1): the packing a strip / mat plan takes when packing_mm is not given: the gap the sills' frame
// leaves between its sills and its 基礎天端 level (sill_packing of generate_frame), else the planning 20 mm.
double defaultPacking(const Document& d, const std::set<ObjectId>& sills) {
  for (const auto& id : sills)
    if (const auto gap = construction::framePacking(d, id); gap && *gap >= 0 && *gap <= 100) return *gap;
  return 20;
}
struct Sill { ObjectId id; gp_Pnt a, b; double bottom; double width = 0; };  // width: the sill's own (docs/362)
struct PadSite { ObjectId id; gp_Pnt center; double bottom; };
// An opening through an interior stem (人通口). Lane rebarloft: a strip foundation's too; `fromTop`: cut from the stem's
// top down (a strip foundation's, by default), else from its bottom up (a mat's, by default: as before).
struct Passage {
  double x=0, y=0, width=600, height=330; bool fromTop=false;
  // Lane stepcrawl1: through the wall of a step (from: "step"), from z0 up to z1; along the wall (ax, ay).
  bool step=false; double z0=0, z1=0, ax=1, ay=0;
};
// Lane stepcrawl1 (docs/lanes/stepcrawl1.md): a 人通口 through the wall between two underfloors of different depths as given:
// its lower edge `sill` over the higher side's concrete.
struct StepGiven { double x=0, y=0, width=0, height=0, sill=0; };
struct Sources {
  json inputs, rows = json::array();
  std::vector<Sill> lines;
  std::vector<PadSite> sites;
  std::vector<Passage> passages;
  std::vector<StepGiven> stepGiven;  // lane stepcrawl1: from: "step"; those that fit are among `passages` too (stepPassagesOf)
  json stepRows=json::array();       // each as made, or why it is not: the plan's record (manifest step_passages)
  // Lane floorfound (D-12): the entrance gaps (a sill cut at a 玄関 door, the frame's attribute entrance_cut) as runs of
  // their own (ids "entrance:<sill>"): the outline, the footing and the slab go on under them; the stem is lowered there to
  // the earth floor's top (entranceTop()).
  std::set<ObjectId> entranceRuns;
  json passageNotes=json::array();  // D-13: the passages added so every underfloor compartment is reached
  // Lane bugfix1 (review 1): the rows of the passages added (made again each time from the stems): the plan's record
  // (manifest auto_passages), not the person's inputs.
  json autoRows=json::array();
  json passageChecks=json::array();  // lane found2: each passage against 審査マニュアル 図3-35 (FoundationRebar.h foundationPassageCheck)
  std::string type="strip";
  bool pads=false, mat=false;
  double padWidth=0,padDepth=0,padHeight=0;
  std::string signature, key;
  double top=0, stemWidth=0, stemHeight=0, footWidth=0, footHeight=0, packing=0, slabThickness=0, edgeWidth=0, edgeDepth=0, innerWidth=0, innerDepth=0;
  // Lane houses6b (C-4): how far over the footings' top the 防湿コンクリート lies (damp_proof_top_z; 0: on the footings).
  double dampRaise=0;
  double dampProof=0;  // docs/lanes/smallfix3.md: 防湿コンクリート (土間) inside a strip foundation, its thickness (0 = none)
  // Lane porch2 (例題I 抜-6): the interior stems' own width and height (0: as the outer ones'); the runs found interior
  // (set when the outline is known).
  double innerStemWidth=0, innerStemHeight=0;
  std::set<ObjectId> innerRuns;
  double innerWidthOf() const { return innerStemWidth>0?innerStemWidth:stemWidth; }
  double innerHeightOf() const { return innerStemHeight>0?innerStemHeight:stemHeight; }
  bool innerDiffers() const { return std::abs(innerWidthOf()-stemWidth)>1e-6 || std::abs(innerHeightOf()-stemHeight)>1e-6; }
  // Lane porch2 (例題I 抜-7・抜-8): the footings of the porches' and slopes' posts (独立柱の基礎) and the terrace
  // foundations under their floors (テラス基礎), from the porches as they are now ("porch_footings") and from points
  // given ("post_footings"). Each a plan polygon with its top and bottom (world mm); a terrace also its edge bands.
  struct Outdoor { std::string kind, from; std::vector<gp_Pnt> outline; double top=0, bottom=0; std::vector<std::vector<gp_Pnt>> edges; double edgeBottom=0; };
  std::vector<Outdoor> outdoor;
  json outdoorRows=json::array();
  std::string outdoorSignature;
  void readOutdoor(const Document& d) {
    for (const char* key : {"inner_stem_width","inner_stem_height"})
      if (inputs.contains(key) && inputs[key].is_null()) inputs.erase(key);
    if (inputs.contains("inner_stem_width")) {
      innerStemWidth=dimension(inputs,"inner_stem_width",0); need(innerStemWidth>=60 && innerStemWidth<=600,"内部の立上りの幅は60〜600mmです");
      inputs["inner_stem_width"]=innerStemWidth;
    }
    if (inputs.contains("inner_stem_height")) {
      innerStemHeight=dimension(inputs,"inner_stem_height",0);
      need(innerStemHeight<=stemHeight+1e-6,"内部の立上りの高さは外周の立上り以下にします（天端は土台の下）");
      inputs["inner_stem_height"]=innerStemHeight;
    }
    if (inputs.contains("porch_footings") && (inputs["porch_footings"].is_null() || inputs["porch_footings"]==false)) inputs.erase("porch_footings");
    if (inputs.contains("post_footings") && inputs["post_footings"].is_null()) inputs.erase("post_footings");
    if (inputs.contains("porch_footings")) {
      json given=inputs["porch_footings"].is_object()?inputs["porch_footings"]:json::object();
      need(inputs["porch_footings"].is_object() || inputs["porch_footings"]==true,"porch_footingsはtrueか{post,terrace}です");
      allowed(given,{"post","terrace","posts_only","source"});
      json post=given.value("post",json::object()), terrace=given.value("terrace",json::object());
      allowed(post,{"width","depth","rebar","hardware"}); allowed(terrace,{"thickness","edge_width","edge_depth"});
      // Planning sizes (for drawing; no law's values): a 600 square footing 400 deep under GL, a 150 slab with 150 × 250 edges.
      const double pw=dimension(post,"width",600), pd=dimension(post,"depth",400);
      const double tt=dimension(terrace,"thickness",150), ew=dimension(terrace,"edge_width",150), ed=dimension(terrace,"edge_depth",250,true);
      need(pw>=150 && pw<=3000 && pd>=100 && pd<=3000,"独立柱の基礎は幅150〜3000・深さ100〜3000mmです");
      need(tt>=50 && tt<=1000 && ew>=60 && ew<=1000 && ed<=3000,"テラス基礎は厚さ50〜1000・縁の幅60〜1000・深さ0〜3000mmです");
      post["width"]=pw; post["depth"]=pd; terrace["thickness"]=tt; terrace["edge_width"]=ew; terrace["edge_depth"]=ed;
      given["post"]=post; given["terrace"]=terrace;
      const bool postsOnly=given.value("posts_only",false);
      inputs["porch_footings"]=given;
      for (const PorchInfo& p : porchesIn(d)) {
        if (p.spec.type=="ground") continue;  // steps on the ground: no foundation
        const gp_Vec out(p.out), along(p.along);
        const auto at=[&](double u, double v){ return gp_Pnt(p.face.X()+along.X()*u+out.X()*v, p.face.Y()+along.Y()*u+out.Y()*v, 0); };
        for (const PorchPost& q : p.spec.posts) {
          if (q.wall) continue;
          const gp_Pnt c=at(q.along,q.out);
          Outdoor f; f.kind="foundation_post_footing"; f.from=p.id; f.top=p.groundZ; f.bottom=p.groundZ-pd;
          f.outline={gp_Pnt(c.X()-pw/2*along.X()-pw/2*out.X(), c.Y()-pw/2*along.Y()-pw/2*out.Y(),0),
                     gp_Pnt(c.X()+pw/2*along.X()-pw/2*out.X(), c.Y()+pw/2*along.Y()-pw/2*out.Y(),0),
                     gp_Pnt(c.X()+pw/2*along.X()+pw/2*out.X(), c.Y()+pw/2*along.Y()+pw/2*out.Y(),0),
                     gp_Pnt(c.X()-pw/2*along.X()+pw/2*out.X(), c.Y()-pw/2*along.Y()+pw/2*out.Y(),0)};
          outdoorRows.push_back({{"kind","post"},{"from",p.id},{"name",p.name},{"at",{std::round(c.X()*1e3)/1e3,std::round(c.Y()*1e3)/1e3}},
                                 {"top_z",f.top},{"bottom_z",f.bottom},{"width",pw}});
          outdoor.push_back(std::move(f));
        }
        if (postsOnly) continue;
        Outdoor t; t.kind="foundation_terrace"; t.from=p.id; t.top=p.groundZ; t.bottom=p.groundZ-tt; t.edgeBottom=t.bottom-ed;
        t.outline={at(p.u0,p.v0),at(p.u1,p.v0),at(p.u1,p.v1),at(p.u0,p.v1)};
        if (ed>0) {  // edge bands inside its sides, but not along the wall's face (the house's own foundation is there)
          const auto band=[&](double u0, double v0, double u1, double v1){ t.edges.push_back({at(u0,v0),at(u1,v0),at(u1,v1),at(u0,v1)}); };
          band(p.u0,p.v1-ew,p.u1,p.v1);
          if (p.v0>1.0) band(p.u0,p.v0,p.u1,p.v0+ew);
          band(p.u0,p.v0,p.u0+ew,p.v1); band(p.u1-ew,p.v0,p.u1,p.v1);
        }
        json corners=json::array(); for (const auto& c : t.outline) corners.push_back({std::round(c.X()*1e3)/1e3,std::round(c.Y()*1e3)/1e3});
        outdoorRows.push_back({{"kind","terrace"},{"from",p.id},{"name",p.name},{"outline",corners},{"top_z",t.top},{"bottom_z",t.bottom},
                               {"edge_bottom_z",t.edgeBottom}});
        outdoor.push_back(std::move(t));
      }
    }
    if (inputs.contains("post_footings")) {
      need(inputs["post_footings"].is_array() && inputs["post_footings"].size()<=50,"post_footingsは50個までの配列です");
      for (const auto& e : inputs["post_footings"]) {
        allowed(e,{"at","width","depth","top_z","rebar","hardware"});
        need(e.contains("at") && e["at"].is_array() && e["at"].size()==2 && e["at"][0].is_number() && e["at"][1].is_number(),"独立柱の基礎のatは平面の点[x,y]（mm）です");
        const double x=e["at"][0].get<double>(), y=e["at"][1].get<double>(), w=dimension(e,"width",600), dp=dimension(e,"depth",400);
        need(e.contains("top_z") && e["top_z"].is_number(),"独立柱の基礎のtop_z（天端の高さmm）を指定します");
        Outdoor f; f.kind="foundation_post_footing"; f.from="post_footings"; f.top=e["top_z"].get<double>(); f.bottom=f.top-dp;
        f.outline={gp_Pnt(x-w/2,y-w/2,0),gp_Pnt(x+w/2,y-w/2,0),gp_Pnt(x+w/2,y+w/2,0),gp_Pnt(x-w/2,y+w/2,0)};
        outdoorRows.push_back({{"kind","post"},{"from","post_footings"},{"at",{x,y}},{"top_z",f.top},{"bottom_z",f.bottom},{"width",w}});
        outdoor.push_back(std::move(f));
      }
    }
    outdoorSignature=outdoorRows.empty()?std::string():codec::sha256Hex(outdoorRows.dump());
  }
  // Lane doma (docs/428 P0'): the earth floors (玄関の土間) between the stems: each a concrete slab of `thickness` whose
  // top is at `top` (world mm), over `outline` (plan mm), with the fill under it down to the foundation's floor (the
  // mat's slab top; a strip foundation's footing top or 防湿コンクリート top) when `fill`.
  struct EarthFloor { std::string room; std::vector<gp_Pnt> outline; double top=0, thickness=0; bool fill=true; };
  std::vector<EarthFloor> earthFloors;
  void readEarthFloors() {
    if (!inputs.contains("earth_floors")) return;
    need(inputs["earth_floors"].is_array() && inputs["earth_floors"].size()<=50, "earth_floorsは50個までの配列です");
    json normalized=json::array();
    for (const auto& e : inputs["earth_floors"]) {
      allowed(e, {"room", "outline", "top_z", "thickness", "fill"});
      need(e.contains("outline") && e["outline"].is_array() && e["outline"].size()>=3 && e["outline"].size()<=200,
           "土間のoutlineは平面の点[x,y]（mm）を3〜200個です");
      EarthFloor f; f.room=e.value("room",std::string());
      json points=json::array();
      for (const auto& p : e["outline"]) {
        need(p.is_array() && p.size()==2 && p[0].is_number() && p[1].is_number(), "土間のoutlineは平面の点[x,y]（mm）です");
        const double x=p[0].get<double>(), y=p[1].get<double>();
        need(std::isfinite(x) && std::isfinite(y) && std::abs(x)<1e9 && std::abs(y)<1e9, "土間の位置が範囲外です");
        f.outline.emplace_back(x,y,0); points.push_back({x,y});
      }
      double area=0; for (std::size_t i=0;i<f.outline.size();++i) { const auto& a=f.outline[i], &b=f.outline[(i+1)%f.outline.size()]; area+=a.X()*b.Y()-b.X()*a.Y(); }
      need(std::abs(area)>1.0, "土間のoutlineが面になっていません");
      if (area<0) { std::reverse(f.outline.begin(),f.outline.end()); std::reverse(points.begin(),points.end()); }
      need(e.contains("top_z") && e["top_z"].is_number(), "土間のtop_z（土間の上端の高さmm）を指定します");
      f.top=e["top_z"].get<double>(); need(std::isfinite(f.top) && std::abs(f.top)<1e9, "土間の上端が範囲外です");
      f.thickness=dimension(e,"thickness",150);
      need(!e.contains("fill") || e["fill"].is_boolean(), "fillはtrue/falseです"); f.fill=e.value("fill",true);
      const double floor=top-stemHeight+(mat?0:dampRaise+dampProof);
      need(f.top-f.thickness>=floor-1e-6, mat ? "土間コンクリートの下端が耐圧盤の上端より下になります。土間の高さ・厚さか、立上りの高さを直します"
                                             : "土間コンクリートの下端が底盤（防湿コンクリート）の上端より下になります。土間の高さ・厚さか、立上りの高さを直します");
      json row={{"outline",points},{"top_z",f.top},{"thickness",f.thickness},{"fill",f.fill}};
      if (!f.room.empty()) row["room"]=f.room;
      normalized.push_back(row); earthFloors.push_back(std::move(f));
    }
    inputs["earth_floors"]=normalized;
  }
  // Lane refbuild6 (docs/lanes/refbuild6.md): the places where the foundation's bottom goes down with a floor let down over it
  // (deep_zones, written by lower_floor's dig): over `outline` (plan mm, the stems' centre lines) the slab, or the footings
  // round it and the 防湿コンクリート, lie `depth` lower; the stems round it go down with them; the concrete outside is thickened
  // on a slope that runs `slope` outwards over that depth (0: upright). Nothing without the input.
  struct DeepZone { std::string room; std::vector<gp_Pnt> outline; double depth=0, slope=0; };
  std::vector<DeepZone> deepZones;
  std::vector<ObjectId> deepRooms(double x, double y) const {  // lane stepcrawl1: the rooms of the places dug down at the point, or on whose side it is
    std::vector<ObjectId> out;
    for (const auto& z : deepZones) {
      if (z.room.empty()) continue;
      for (std::size_t i=0;i<z.outline.size();++i) {
        const gp_Pnt &a=z.outline[i], &b=z.outline[(i+1)%z.outline.size()];
        const double dx=b.X()-a.X(), dy=b.Y()-a.Y(), l2=dx*dx+dy*dy; if (l2<1) continue;
        const double t=std::clamp(((x-a.X())*dx+(y-a.Y())*dy)/l2,0.0,1.0);
        if (std::hypot(x-a.X()-t*dx,y-a.Y()-t*dy)<=100) { out.push_back(z.room); break; }
      }
    }
    return out;
  }
  void readDeepZones() {
    if (!inputs.contains("deep_zones")) return;
    if (inputs["deep_zones"].is_null() || (inputs["deep_zones"].is_array() && inputs["deep_zones"].empty())) { inputs.erase("deep_zones"); return; }
    need(inputs["deep_zones"].is_array() && inputs["deep_zones"].size()<=20, "deep_zonesは20か所までの配列です");
    json normalized=json::array();
    for (const auto& e : inputs["deep_zones"]) {
      allowed(e, {"room", "outline", "depth", "slope"});
      need(e.contains("outline") && e["outline"].is_array() && e["outline"].size()>=3 && e["outline"].size()<=200,
           "掘り下げる範囲のoutlineは平面の点[x,y]（mm）を3〜200個です");
      DeepZone z; z.room=e.value("room",std::string());
      for (const auto& p : e["outline"]) {
        need(p.is_array() && p.size()==2 && p[0].is_number() && p[1].is_number(), "掘り下げる範囲のoutlineは平面の点[x,y]（mm）です");
        const double x=p[0].get<double>(), y=p[1].get<double>();
        need(std::isfinite(x) && std::isfinite(y) && std::abs(x)<1e9 && std::abs(y)<1e9, "掘り下げる範囲の位置が範囲外です");
        z.outline.emplace_back(x,y,0);
      }
      z.depth=dimension(e,"depth",0); need(z.depth>=10 && z.depth<=1500, "掘り下げる深さ（depth）は10〜1500mmです");
      z.slope=dimension(e,"slope",z.depth,true); need(z.slope<=3000, "斜めの打ち増しの幅（slope）は0〜3000mmです");
      double area=0; for (std::size_t i=0;i<z.outline.size();++i) { const auto& a=z.outline[i], &b=z.outline[(i+1)%z.outline.size()]; area+=a.X()*b.Y()-b.X()*a.Y(); }
      need(std::abs(area)>1.0, "掘り下げる範囲が面になっていません");
      if (area<0) std::reverse(z.outline.begin(),z.outline.end());
      json points=json::array(); for (const auto& p : z.outline) points.push_back({p.X(),p.Y()});
      json row={{"outline",points},{"depth",z.depth},{"slope",z.slope}};
      if (!z.room.empty()) row["room"]=z.room;
      normalized.push_back(row); deepZones.push_back(std::move(z));
    }
    inputs["deep_zones"]=normalized;
  }
  // Lane pile1 (docs/lanes/pile1.md): the piles (基礎ぐい) as given, normalized (FoundationPiles.cpp); none: no key.
  void readPiles() {
    if (!inputs.contains("piles")) return;
    const json piles = construction::piles::normalize(inputs["piles"]);
    if (piles.is_null() || (piles["spec"].empty() && piles["at"].empty())) inputs.erase("piles");
    else inputs["piles"] = piles;
  }
  Sources(const Document& d, const json& requested) {
    inputs = requested;
    type=inputs.value("type",std::string("strip"));
    need(type=="strip" || type=="pads" || type=="mat","typeはstrip/pads/matです");pads=type=="pads";mat=type=="mat";
    if(pads) {
      allowed(inputs,{"type","sources","width","depth","height","top_z","piles","pad_axial_kn","pad_axial_source","pad_unit_weight"});readPiles();
      // Lane found2: the 独立基礎's 接地圧 (FoundationGround.cpp): the post's long-term axial force (the designer's, with its source)
      // and the concrete's unit weight (shown, changeable: 24 kN/m3 when not given).
      if(inputs.contains("pad_axial_kn")) {
        need(inputs["pad_axial_kn"].is_number() && inputs["pad_axial_kn"].get<double>()>0 && inputs["pad_axial_kn"].get<double>()<=2000,"pad_axial_knは柱の長期軸力（kN、0を超え2000以下）です");
        need(inputs.contains("pad_axial_source") && inputs["pad_axial_source"].is_string() && !inputs["pad_axial_source"].get<std::string>().empty(),"pad_axial_sourceに軸力の出どころ（設計者の軸力表など）を入れます");
      }
      if(inputs.contains("pad_unit_weight"))
        need(inputs["pad_unit_weight"].is_number() && inputs["pad_unit_weight"].get<double>()>=10 && inputs["pad_unit_weight"].get<double>()<=30,"pad_unit_weightはコンクリートの単位体積重量（kN/m3、10〜30）です");
      need(inputs.contains("sources") && inputs["sources"].is_array(),"実在する床束・柱のsources配列を指定します");
      std::set<ObjectId> ids;for(const auto& id:inputs["sources"]) ids.insert(id.get<std::string>());
      need(!ids.empty() && ids.size()<=200,"床束・柱を1〜200本選択します。未選定の目印は対象にできません");
      padWidth=dimension(inputs,"width",300);padDepth=dimension(inputs,"depth",300);padHeight=dimension(inputs,"height",150);
      inputs["sources"]=ids;inputs["width"]=padWidth;inputs["depth"]=padDepth;inputs["height"]=padHeight;
      if(inputs.contains("top_z")) {
        need(inputs["top_z"].is_number(),"top_zは高さmmです");top=inputs["top_z"].get<double>();
        need(std::isfinite(top) && std::abs(top)<1e9,"束石天端が範囲外です");
      }
      for(const auto& id:ids) {
        const auto* original=d.find(id);need(original,"参照部材がありません: "+id);
        const auto role=attr(*original,d,"kind");
        need(role=="floor_post" || role=="column" || role=="through_column","床束・柱を選択します: "+id);
        need(attr(*original,d,"display_only")!="true","未選定の目印ではなく実部材を指定します: "+original->name);
        const auto expanded=construction::frameMemberObject(d,*original);const auto& own=expanded?*expanded:*original;
        const auto* member=std::get_if<LinearMember>(&own.recipe.base);
        need(member && own.recipe.modifiers.empty() && member->section.kind==geom::Section::Kind::Rectangle,
             "加工・任意形状・非矩形の部材は未対応です: "+original->name);
        const auto world=d.parentTransform(*original)*own.transform;
        const auto axis=gp_Vec(member->start,member->end).Transformed(world);
        need(axis.Magnitude()>1 && gp_Dir(axis).IsParallel(gp::DZ(),1e-6),"鉛直な床束・柱を指定します: "+original->name);
        const auto bounds=geom::exactBounds(d.worldShape(*original));need(!bounds.IsVoid(),"部材形状がありません");
        const auto lo=bounds.CornerMin(),hi=bounds.CornerMax();
        need(padWidth+1e-4>=hi.X()-lo.X() && padDepth+1e-4>=hi.Y()-lo.Y(),"束石の幅・奥行が部材下面を覆っていません: "+original->name);
        const double bottom=std::round(lo.Z()*1e6)/1e6;
        gp_Pnt center((lo.X()+hi.X())/2,(lo.Y()+hi.Y())/2,bottom);
        sites.push_back({id,center,bottom});
        rows.push_back({{"id",id},{"name",original->name},{"base_z",bottom},{"center",point(center)},
                        {"stamp",construction::frameFingerprint(own)}});
      }
      key="pads:sources:"+inputs["sources"].dump();signature=codec::sha256Hex(rows.dump());
      if(!inputs.contains("top_z")) top=sites.front().bottom;
      return;
    }
    if (mat) allowed(inputs, {"type", "frame", "sources", "stem_width", "stem_height", "slab_thickness", "edge_width", "edge_depth", "inner_width", "inner_depth",
                              "packing_mm", "top_z", "passages", "passages_auto", "earth_floors", "rebar", "piles",
                              "inner_stem_width", "inner_stem_height", "porch_footings", "post_footings", "deep_zones", "deep_work"});  // lane porch2, refbuild6
    else allowed(inputs, {"type", "frame", "sources", "stem_width", "stem_height", "footing_width", "footing_thickness", "packing_mm", "top_z",
                          "damp_proof_thickness", "damp_proof_top_z", "earth_floors", "passages", "passages_auto", "rebar", "piles",
                          "inner_stem_width", "inner_stem_height", "porch_footings", "post_footings", "deep_zones", "deep_work"});  // lane porch2, refbuild6
    readPiles();
    need(inputs.contains("frame") != inputs.contains("sources"), "frameまたはsources（土台ID）のどちらか一つを指定します（frame は generate_frame の答えの frame、架構の id です）");
    std::set<ObjectId> ids;
    if (inputs.contains("frame")) {
      const std::string frame = inputs["frame"].get<std::string>();
      const auto* root = d.find(frame);
      need(root && root->isContainer(), "土台の対象グループがありません（inputs.frame は generate_frame が返す frame の id）");
      for (const auto& id : d.subtree(frame)) {
        const auto* o = d.find(id);
        if (o && attr(*o, d, "kind") == "sill" && attr(*o, d, "display_only") != "true") ids.insert(id);
      }
      key = "frame:" + frame;
    } else {
      need(inputs["sources"].is_array(), "sourcesは土台IDの配列です");
      for (const auto& id : inputs["sources"]) ids.insert(id.get<std::string>());
      inputs["sources"] = ids;
      key = "sources:" + inputs["sources"].dump();
    }
    need(!ids.empty() && ids.size() <= 200, "水平な土台を1〜200本指定します");
    double lowest = 1e300, highest = -1e300;
    for (const auto& id : ids) {
      const auto* original = d.find(id);
      need(original && attr(*original, d, "kind") == "sill" && attr(*original, d, "material_class") == "timber" &&
           attr(*original, d, "display_only") != "true", "土台を参照できません: " + id);
      auto expanded = construction::frameMemberObject(d, *original);
      const auto& own = expanded ? *expanded : *original;
      const auto* member = std::get_if<LinearMember>(&own.recipe.base);
      need(member && own.recipe.modifiers.empty(), "手編集・任意形状の土台は未対応です: " + id);
      need(member->section.kind==geom::Section::Kind::Rectangle,"矩形断面の土台を指定します: "+id);
      const auto frame = geom::memberFrame(member->start, member->end, member->up, member->roll);
      need(frame.ok(), frame.error());
      const auto world = d.parentTransform(*original) * own.transform;
      need(frame->XDirection().Transformed(world).IsParallel(gp::DZ(),1e-6) ||
           frame->YDirection().Transformed(world).IsParallel(gp::DZ(),1e-6),"断面が傾いた土台は未対応です: "+id);
      const gp_Vec centre = -gp_Vec(frame->XDirection()) * (member->anchor.across * member->section.width/2) -
                           gp_Vec(frame->YDirection()) * (member->anchor.up * member->section.depth/2);
      const auto a = member->start.Translated(centre).Transformed(world), b = member->end.Translated(centre).Transformed(world);
      need(a.Distance(b) > 1 && std::abs(a.Z()-b.Z()) < 1e-6, "傾いた土台・短すぎる土台は未対応です: " + id);
      const auto bounds = geom::exactBounds(d.worldShape(*original));
      need(!bounds.IsVoid(), "土台の形状がありません");
      const double bottom = std::round(bounds.CornerMin().Z()*1e6)/1e6;
      lowest = std::min(lowest, bottom); highest = std::max(highest, bottom);
      lines.push_back({id, a, b, bottom, member->section.width});
      rows.push_back({{"id", id}, {"name", original->name}, {"start", point(a)}, {"end", point(b)},
                     {"sill_bottom_z", bottom}, {"stamp", construction::frameFingerprint(own)}});
    }
    need(highest-lowest < .001, "高さの異なる土台が混在しています。段差基礎は未対応です。対象を分けます");
    // Lane floorfound (D-12): a sill piece ending at a 玄関 door (entrance_cut "end") and the next piece on its line
    // starting past the door (entrance_cut "start"): the gap between them is a run of its own, a lowered stem.
    // Lane bugfix1 (review 4): a frame made since tells each door's width on the piece ending at it (entrance_gap_after):
    // the gap is that piece's end and that width on along its line, one for each door (two doors on one line no longer
    // pair the first door's piece with the second door's). A frame made before: the pieces paired as before.
    bool gapsTold = false;
    for (const auto& a : lines)
      if (const auto* o = d.find(a.id); o && !attr(*o, d, "entrance_gap_after").empty()) gapsTold = true;
    if (gapsTold) {
      std::vector<Sill> gaps;
      for (const auto& a : lines) {
        const auto* o = d.find(a.id);
        const std::string told = o ? attr(*o, d, "entrance_gap_after") : std::string();
        if (told.empty()) continue;
        const gp_Vec u(a.a, a.b);
        const double width = std::atof(told.c_str());
        if (u.Magnitude() < 1 || !(width > 1 && width < 10000)) continue;
        gaps.push_back({"entrance:" + a.id, a.b, a.b.Translated(gp_Vec(gp_Dir(u)) * width), a.bottom, a.width});
      }
      for (auto& g : gaps) { entranceRuns.insert(g.id); lines.push_back(std::move(g)); }
    } else {
      std::vector<Sill> gaps;
      for (const auto& a : lines) {
        const auto* o = d.find(a.id);
        if (!o || attr(*o, d, "entrance_cut") != "end") continue;
        const gp_Vec u(a.a, a.b);
        if (u.Magnitude() < 1) continue;
        const gp_Dir along(u);
        const Sill* next = nullptr; double best = 1e300;
        for (const auto& b : lines) {
          const auto* q = d.find(b.id);
          if (!q || attr(*q, d, "entrance_cut") != "start") continue;
          const gp_Vec v(a.b, b.a);
          const double ahead = v.Dot(gp_Vec(along)), off = v.Crossed(gp_Vec(along)).Magnitude();
          if (off > 1 || ahead < 100 || ahead > 4000 || !gp_Vec(b.a, b.b).IsParallel(u, 1e-6)) continue;
          if (ahead < best) { best = ahead; next = &b; }
        }
        if (next) gaps.push_back({"entrance:" + a.id, a.b, next->a, a.bottom, a.width});
      }
      for (auto& g : gaps) { entranceRuns.insert(g.id); lines.push_back(std::move(g)); }
    }
    // Mat: the stem stands on the slab, so its default height is the rise above the slab top.
    stemWidth = dimension(inputs, "stem_width", 150); stemHeight = dimension(inputs, "stem_height", mat ? 400 : 600);
    packing = dimension(inputs, "packing_mm", defaultPacking(d, ids), true);
    if (inputs.contains("passages") && inputs["passages"].is_null()) inputs.erase("passages");
    if (inputs.contains("passages")) {
      // Lane bugfix1 (review 1): the 20 are the given ones; added ones read back from a plan saved before (marked "auto")
      // are not counted (they are made again from the stems, not kept).
      need(inputs["passages"].is_array(), "passagesは20個までの配列です");
      std::size_t given = 0;
      for (const auto& p : inputs["passages"]) given += !(p.is_object() && p.value("auto", false));
      need(given <= 20, "passagesは20個までの配列です");
      json normalized = json::array();
      for (const auto& p : inputs["passages"]) {
        allowed(p, {"at", "width", "height", "from", "reinforcement", "along", "auto", "reinforcement_from", "why_here", "bolts_unavoidable", "sill_joint", "sill"});
        if (p.value("auto", false)) continue;  // lane floorfound (D-13): made again each time from the stems
        need(p.contains("at") && p["at"].is_array() && p["at"].size() == 2 && p["at"][0].is_number() && p["at"][1].is_number(),
             "人通口のatは平面の点[x,y]（mm）です");
        const bool step = p.contains("from") && p["from"] == "step";  // lane stepcrawl1
        need(!step || (p.contains("width") && p.contains("height")), "段差の壁の人通口（from: \"step\"）は、幅（width）と高さ（height）を指定します（決まった寸法は無いので、既定の値はありません）");
        need(step || !p.contains("sill"), "人通口の下端（sill）は、段差の壁の人通口（from: \"step\"）だけの項目です");
        need(!p.contains("sill") || !p["sill"].is_number() || p["sill"].get<double>() >= 0, "人通口の下端（sill）は、高い側の底盤の上端から上へ測ります（0 以上）。底盤より下には開けられません");
        Passage passage{p["at"][0].get<double>(), p["at"][1].get<double>(), dimension(p, "width", 600), dimension(p, "height", 330)};
        need(std::isfinite(passage.x) && std::isfinite(passage.y) && std::abs(passage.x) < 1e9 && std::abs(passage.y) < 1e9, "人通口の位置が範囲外です");
        need(step || passage.height < stemHeight, "人通口の高さは立上り高さ未満にします");
        const std::string from = p.value("from", std::string(mat ? "bottom" : "top"));
        need(step || from == "top" || from == "bottom", "人通口のfromはtop（立上りの天端から下へ）かbottom（立上りの下から上へ）です。掘り下げた所の段差の壁はstep");
        passage.fromTop = from == "top";
        // The run it is on (along: its direction, written back for the drawings).
        const Sill* best=nullptr; double bestDistance=1e300;
        for (const auto& line : lines) {
          const gp_Vec axis(line.a,line.b); const double length=axis.Magnitude();
          const double s=gp_Vec(line.a,gp_Pnt(passage.x,passage.y,line.a.Z())).Dot(axis)/length;
          if (s<-1e-6 || s>length+1e-6) continue;
          const double distance=gp_Pnt(passage.x,passage.y,line.a.Z()).Distance(line.a.Translated(axis*(s/length)));
          if (distance<=stemWidth/2+1e-6 && distance<bestDistance) { best=&line; bestDistance=distance; }
        }
        // (none: refused when the stems are made; a plan read back after its sills moved stays readable)
        json row = {{"at", {passage.x, passage.y}}, {"width", passage.width}, {"height", passage.height}};
        if (best) {
          const gp_Dir along(gp_Vec(best->a,best->b));
          row["along"] = {std::round(along.X()*1e6)/1e6, std::round(along.Y()*1e6)/1e6};
        }
        if (from != (mat ? "bottom" : "top")) row["from"] = from;
        if (p.contains("reinforcement") && !p["reinforcement"].is_null()) {
          json r = doc::normalizePassageReinforcement(p["reinforcement"], step);
          if (!r.empty()) row["reinforcement"] = r;
        }
        if (step) {  // lane stepcrawl1: whether it fits is seen when the stems are made (stepPassagesOf)
          row["sill"] = dimension(p, "sill", 0, true);
          stepGiven.push_back({passage.x, passage.y, passage.width, passage.height, row["sill"].get<double>()});
          normalized.push_back(row);
          continue;
        }
        passages.push_back(passage);
        normalized.push_back(row);
      }
      inputs["passages"] = normalized;
    }
    // Lane rebarloft: the rebar as given (告示1347号 第一 の照合は FoundationGround / FoundationRebar で).
    if (inputs.contains("rebar")) {
      json rebar = doc::normalizeFoundationRebar(inputs["rebar"], mat);
      if (rebar.is_null() || rebar.empty()) inputs.erase("rebar"); else inputs["rebar"] = rebar;
    }
    if (mat) {
      slabThickness = dimension(inputs, "slab_thickness", 150);
      inputs["slab_thickness"]=slabThickness;
      // 根入れ部: a band under the outer stems below the slab bottom (0 = none).
      edgeWidth = dimension(inputs, "edge_width", 300); edgeDepth = dimension(inputs, "edge_depth", 150, true);
      need(edgeWidth >= stemWidth, "根入れ部の幅は立上り幅以上にします");
      inputs["edge_width"]=edgeWidth; inputs["edge_depth"]=edgeDepth;
      // 地中梁 under the interior stems (off unless a depth is given).
      innerWidth = dimension(inputs, "inner_width", 300); innerDepth = dimension(inputs, "inner_depth", 0, true);
      need(innerWidth >= stemWidth, "地中梁の幅は立上り幅以上にします");
      inputs["inner_width"]=innerWidth; inputs["inner_depth"]=innerDepth;
    } else {
      footWidth = dimension(inputs, "footing_width", 450); footHeight = dimension(inputs, "footing_thickness", 150);
      need(footWidth >= stemWidth, "底盤幅は立上り幅以上にします");
      inputs["footing_width"]=footWidth; inputs["footing_thickness"]=footHeight;
      if (inputs.contains("damp_proof_thickness")) {
        dampProof = dimension(inputs, "damp_proof_thickness", 0, true);
        need(dampProof < stemHeight, "防湿コンクリートの厚さは立上り高さ未満にします");
        inputs["damp_proof_thickness"] = dampProof;
      }
    }
    top = lowest-packing;
    if (inputs.contains("top_z")) {
      need(inputs["top_z"].is_number(), "top_zは高さmmです"); top = inputs["top_z"].get<double>();
      need(std::isfinite(top) && std::abs(top)<1e9, "基礎天端が範囲外です");
    }
    inputs["stem_width"]=stemWidth; inputs["stem_height"]=stemHeight; inputs["packing_mm"]=packing;
    if (inputs.contains("damp_proof_top_z")) {
      if (!(dampProof > 0)) inputs.erase("damp_proof_top_z");  // the slab taken out: its height goes with it
      else {
        need(inputs["damp_proof_top_z"].is_number(), "damp_proof_top_z（防湿コンクリートの上端の高さmm）は数です");
        const double at = inputs["damp_proof_top_z"].get<double>();
        need(std::isfinite(at) && at >= top-stemHeight+dampProof-1e-6 && at < top, "防湿コンクリートの上端は、底盤の上端＋厚さ以上、基礎天端より下にします");
        dampRaise = std::max(0.0, at-dampProof-(top-stemHeight));
        need(dampRaise < 1e-6 || !inputs.contains("deep_zones") || inputs["deep_zones"].empty(),
             "防湿コンクリートの高さの指定（damp_proof_top_z）は、基礎の底を掘り下げた所がある基礎では未対応です");
      }
    }
    readEarthFloors();
    readOutdoor(d);  // lane porch2
    readDeepZones();  // lane refbuild6
    if (inputs.contains("deep_work")) {  // lane digdetail1: kept as given, also while nothing is dug down
      const json work = doc::normalizeDeepWork(inputs["deep_work"], mat);
      if (work.is_null()) inputs.erase("deep_work"); else inputs["deep_work"] = work;
    }
    // The type is part of the stored inputs so a later merge-patch cannot change it unnoticed.
    if (mat) inputs["type"]="mat";
    signature = codec::sha256Hex(rows.dump());
  }
  double siteTop(const PadSite& site) const {return inputs.contains("top_z")?top:site.bottom;}
  // Lane floorfound (D-12): the top of the stem under a 玄関 door: the underside of the earth floor's concrete there (土間天端
  // less its thickness; the earth floor whose outline is nearest the door, within a stem's width and 300 mm), so the 土間
  // コンクリート goes on over the stem to the threshold and no sill or stem stands up in the doorway (玄関は基礎を下げる);
  // without an earth floor in this plan, 150 under the foundation's top (told in the result).
  double entranceTop(const Sill& line) const {
    const gp_Pnt mid((line.a.X()+line.b.X())/2,(line.a.Y()+line.b.Y())/2,0);
    double best=1e300, at=top-150;
    for (const auto& f : earthFloors) {
      for (std::size_t i=0;i<f.outline.size();++i) {
        const gp_Pnt a=f.outline[i], b=f.outline[(i+1)%f.outline.size()];
        const gp_Vec ab(a,b); const double len2=ab.SquareMagnitude(); if (len2<1e-9) continue;
        const double t=std::clamp(gp_Vec(a,mid).Dot(ab)/len2,0.0,1.0);
        const double dist=mid.Distance(a.Translated(ab*t));
        if (dist<best && dist<=stemWidth+300) { best=dist; at=f.top-f.thickness; }
      }
    }
    return std::clamp(at, top-stemHeight+100, top);
  }
};
std::string rootStamp(const Object& root, const Document& d) {
  Object world = root; world.attributes.erase(kManifest); world.transform = d.worldTransform(root);
  return construction::frameFingerprint(world);
}
// What a person puts on a part that is no change of its shape: the insulation (基礎断熱, set_insulation) with whether it meets the
// outside air (insulation_exposure), and the envelope inputs (set_envelope_inputs). A plan with them is not "modified", so a plan
// made again takes them over without asking: one list for both (lane refbuild6fix: the exposure was in the one and not the other).
// Everything else set by hand (another attribute, a name, a paint, a tag, hidden) makes the plan "modified": asked about first.
constexpr const char* kPersonKeys[]={"insulation","envelope","insulation_exposure"};
Object withoutPersonKeys(Object part) {
  for (const char* key : kPersonKeys) part.attributes.erase(key);
  return part;
}
bool modified(const Object& root, const Document& d, const json& manifest) {
  if (rootStamp(root,d) != manifest.at("root_stamp")) return true;
  const auto children = d.subtree(root.id);
  if (children.size() != manifest.at("parts").size()+1) return true;
  for (const auto& [id, stamp] : manifest.at("parts").items()) {
    const auto* o = d.find(id);
    if (!o || o->parent != root.id) return true;
    // docs/lanes/exampleh.md: the stems' insulation (基礎断熱, set_insulation) and envelope inputs (its scope,
    // set_envelope_inputs; docs/lanes/energy3.md) are inputs on the part, not a change of the foundation's shape: they do
    // not make the plan "modified".
    // Lane houses2: and the insulation's exposure (外気に接する部分, set_insulation; lane energyext).
    if (construction::frameFingerprint(withoutPersonKeys(*o)) != stamp) return true;
  }
  return false;
}
double overlapVolume(const TopoDS_Shape& a,const TopoDS_Shape& b) {
  if(geom::exactBounds(a).IsOut(geom::exactBounds(b))) return 0;
  TopTools_ListOfShape arguments,tools;arguments.Append(a);tools.Append(b);
  BRepAlgoAPI_Common common;common.SetArguments(arguments);common.SetTools(tools);common.SetNonDestructive(true);common.Build();
  need(common.IsDone(),"基礎どうしの重なりを確認できません");return std::abs(geom::volume(common.Shape()));
}
// docs/362: how far a band of the given width goes past one end of its sill. A sill end at (or near) another sill
// across it, a corner or a T, wherever along that sill's axis it ends (at the axis, at its face, or through to its
// outer face), takes the band to the far face of that sill's band, so the bands meet flush at the corner and nothing
// sticks out; a free end (or a joint, end to end with the next piece) takes it past the sill's end by the half of
// how much wider the band is than the sill. `all` is every sill of the plan, so a subset (the outer runs) still
// sees the others.
double reach(const Sill& line, bool atEnd, const std::vector<Sill>& all, double width) {
  const gp_Vec u(line.a, line.b);
  if (u.Magnitude() < 1e-9) return width/2;
  const gp_Dir along(u);
  const gp_Pnt p = atEnd ? line.b : line.a;
  const gp_Vec out = gp_Vec(along) * (atEnd ? 1.0 : -1.0);
  double best = 1e300, beyond = 0;
  for (const auto& other : all) {
    if (other.id == line.id) continue;  // itself (a subset holds copies)
    const gp_Vec v(other.a, other.b); const double length = v.Magnitude();
    if (length < 1e-9 || std::abs(gp_Vec(along).Dot(v / length)) > 1e-6) continue;
    const gp_Vec rel(other.a, gp_Pnt(p.X(), p.Y(), other.a.Z()));
    const double d = rel.Dot(out), t = rel.Dot(v / length);
    const double reachOf = std::max(line.width, other.width) / 2 + 1;
    if (std::abs(d) > reachOf || t < -other.width/2 - 1 || t > length + other.width/2 + 1) continue;
    if (std::abs(d) < best) { best = std::abs(d); beyond = d; }
  }
  if (best < 1e299) return width/2 - beyond;
  return std::max(width - line.width, 0.0) / 2;
}
// A straight run of the given width along a sill axis, its ends extended as reach() says.
Recipe band(const Sill& line, double width, double base, double height, const std::vector<Sill>& all) {
  const gp_Dir along(gp_Vec(line.a, line.b)), normal = gp::DZ().Crossed(along);
  const double before = reach(line, false, all, width), after = reach(line, true, all, width);
  auto origin = line.a.Translated(-gp_Vec(along)*before-gp_Vec(normal)*(width/2)); origin.SetZ(base);
  geom::SketchPlane plane; plane.origin=origin; plane.normal=gp::DZ(); plane.xDir=along;
  Recipe recipe; recipe.base=RectangleProfile{plane, line.a.Distance(line.b)+before+after, width};
  recipe.modifiers.push_back(ExtrudeOp{height});
  return recipe;
}
BooleanOperand operand(Recipe recipe) {
  BooleanOperand o; o.recipe=std::make_shared<Recipe>(std::move(recipe)); return o;
}
Recipe unionOf(const std::vector<Sill>& lines, double width, double base, double height, const std::vector<Sill>& all) {
  BooleanFeature unioned; unioned.kind = BooleanKind::Union;
  for (const auto& line : lines) unioned.operands.push_back(operand(band(line, width, base, height, all)));
  return unioned.operands.size()==1 ? *unioned.operands[0].recipe : Recipe{unioned,{}};
}
Recipe unionOf(const Sources& plan, double width, double base, double height) { return unionOf(plan.lines, width, base, height, plan.lines); }
// Lane porch2: the stems, the interior runs at their own width and height (on the same base); `grow` widens both.
// Lane floorfound (D-12): `lowered`: the stems as made (the entrance runs at their own lowered top); else (a cutter, an
// outline) every run at the height given.
Recipe stemsOf(const Sources& plan, double base, double outerHeight, double innerHeight, double grow=0, bool lowered=false) {
  const bool low=lowered && !plan.entranceRuns.empty();
  if (!low && (plan.innerRuns.empty() || !plan.innerDiffers())) return unionOf(plan, plan.stemWidth+grow, base, outerHeight);
  std::vector<Sill> outer, inner;
  BooleanFeature both; both.kind=BooleanKind::Union;
  for (const auto& line : plan.lines) {
    if (low && plan.entranceRuns.count(line.id)) {
      both.operands.push_back(operand(band(line, plan.stemWidth+grow, base, std::max(plan.entranceTop(line)-base, 1.0), plan.lines)));
      continue;
    }
    (plan.innerDiffers() && plan.innerRuns.count(line.id) ? inner : outer).push_back(line);
  }
  if (!outer.empty()) both.operands.push_back(operand(unionOf(outer, plan.stemWidth+grow, base, outerHeight, plan.lines)));
  if (!inner.empty()) both.operands.push_back(operand(unionOf(inner, plan.innerWidthOf()+grow, base, innerHeight, plan.lines)));
  return both.operands.size()==1 ? *both.operands[0].recipe : Recipe{both,{}};
}
double stemBase(const Sources& plan) { return plan.top-plan.stemHeight; }
Object part(const Document& d, const ObjectId& root, const std::string& kind, const std::string& name, Recipe recipe) {
  Object o; o.id=generateObjectId(); o.parent=root; o.layer="基礎・土台"; o.name=name;
  o.attributes={{"kind", kind}, {"material_class", "rc"}, {"foundation_owner",root}};
  o.recipe=std::move(recipe);
  const auto built = rebuild(o,d.regenContext()); need(built.ok(),built.message());
  return o;
}
Object network(const Document& d, const Sources& plan, const ObjectId& root, bool footing) {
  const double width = footing ? plan.footWidth : plan.stemWidth;
  const double height = footing ? plan.footHeight : plan.stemHeight;
  const double base = stemBase(plan)-(footing ? plan.footHeight : 0);
  if (!footing) return part(d, root, "foundation_stem", "基礎立上り（計画）", stemsOf(plan, base, plan.stemHeight, plan.innerHeightOf(), 0, true));
  return part(d, root, footing ? "foundation_footing" : "foundation_stem",
              footing ? "基礎底盤（計画）" : "基礎立上り（計画）", unionOf(plan, width, base, height));
}

// --- Mat foundation (べた基礎) --------------------------------------------------
// The slab fills the outer outline of the stem network: the outer wire of the
// stems' joined bottom face. Inner walls only divide it, so they are inside.
std::vector<gp_Pnt> outline(const Document& d, const Sources& plan) {
  Object probe; probe.recipe=unionOf(plan, plan.stemWidth, stemBase(plan), plan.stemHeight);
  const auto built=rebuild(probe,d.regenContext()); need(built.ok(),built.message());
  std::vector<TopoDS_Face> bottoms;
  for (TopExp_Explorer e(probe.shape,TopAbs_FACE);e.More();e.Next()) {
    const auto face=TopoDS::Face(e.Current());
    BRepAdaptor_Surface surface(face);
    if (surface.GetType()!=GeomAbs_Plane) continue;
    gp_Dir n=surface.Plane().Axis().Direction(); if (face.Orientation()==TopAbs_REVERSED) n.Reverse();
    if (n.IsParallel(gp::DZ(),1e-9) && std::abs(surface.Plane().Location().Z()-stemBase(plan))<1e-6 && n.Z()<0) bottoms.push_back(face);
  }
  need(bottoms.size()==1,"土台が一つにつながっていません。外周が一続きの土台を対象にします");
  int wires=0; for (TopExp_Explorer w(bottoms[0],TopAbs_WIRE);w.More();w.Next()) ++wires;
  need(wires>=2,"土台が閉じた外周を作っていません。べた基礎・防湿コンクリートは外周の土台が一周つながっている必要があります");
  std::vector<gp_Pnt> points;
  for (BRepTools_WireExplorer w(BRepTools::OuterWire(bottoms[0]),bottoms[0]);w.More();w.Next()) {
    gp_Pnt p=BRep_Tool::Pnt(w.CurrentVertex()); p.SetZ(0);
    need(BRepAdaptor_Curve(w.Current()).GetType()==GeomAbs_Line,"曲線を含む外周は未対応です");
    points.push_back(p);
  }
  // Drop points on a straight run, then turn the loop counter-clockwise (slab normal +Z).
  std::vector<gp_Pnt> corners;
  for (std::size_t i=0;i<points.size();++i) {
    const auto& prev=points[(i+points.size()-1)%points.size()], &here=points[i], &next=points[(i+1)%points.size()];
    if (gp_Vec(prev,here).Crossed(gp_Vec(here,next)).Magnitude()>1e-6*gp_Vec(prev,here).Magnitude()*gp_Vec(here,next).Magnitude()) corners.push_back(here);
  }
  need(corners.size()>=3,"外周の形を読み取れません");
  double area=0; for (std::size_t i=0;i<corners.size();++i) { const auto& a=corners[i], &b=corners[(i+1)%corners.size()]; area+=a.X()*b.Y()-b.X()*a.Y(); }
  if (area<0) std::reverse(corners.begin(),corners.end());
  return corners;
}
bool insideOutline(const std::vector<gp_Pnt>& loop, double x, double y) {
  bool in=false;
  for (std::size_t i=0,j=loop.size()-1;i<loop.size();j=i++) {
    const auto& a=loop[i], &b=loop[j];
    if ((a.Y()>y)!=(b.Y()>y) && x<(b.X()-a.X())*(y-a.Y())/(b.Y()-a.Y())+a.X()) in=!in;
  }
  return in;
}
Object slab(const Document& d, const Sources& plan, const ObjectId& root, const std::vector<gp_Pnt>& loop) {
  std::vector<gp_Pnt> points; const double bottom=stemBase(plan)-plan.slabThickness;
  for (auto p : loop) { p.SetZ(bottom); points.push_back(p); }
  Recipe recipe; recipe.base=PolygonProfile{points}; recipe.modifiers.push_back(ExtrudeOp{plan.slabThickness});
  return part(d, root, "foundation_slab", "べた基礎 耐圧盤（計画）", std::move(recipe));
}
// docs/lanes/smallfix3.md: 防湿コンクリート (the 土間 inside a strip foundation): it fills the outer outline of the
// stems from the footing's top (the stems' bottom) up by its thickness, the stems taken out of it so no concrete is
// counted twice. A steel floor post stands on it (工程 8「土台・柱の支え」 finds concrete under the post).
Object dampProofSlab(const Document& d, const Sources& plan, const ObjectId& root, const std::vector<gp_Pnt>& loop) {
  std::vector<gp_Pnt> points; const double bottom=stemBase(plan)+plan.dampRaise;
  for (auto p : loop) { p.SetZ(bottom); points.push_back(p); }
  Recipe prism; prism.base=PolygonProfile{points}; prism.modifiers.push_back(ExtrudeOp{plan.dampProof});
  BooleanFeature cut; cut.kind=BooleanKind::Subtract;
  cut.operands.push_back(operand(std::move(prism)));
  cut.operands.push_back(operand(stemsOf(plan, bottom, plan.dampProof, plan.dampProof)));
  return part(d, root, "foundation_damp_proof", "防湿コンクリート（土間・計画）", Recipe{cut,{}});
}
// Lane houses6b (C-4): the fill between the footings' top and a 防湿コンクリート laid higher (damp_proof_top_z).
Object dampProofFill(const Document& d, const Sources& plan, const ObjectId& root, const std::vector<gp_Pnt>& loop) {
  std::vector<gp_Pnt> points; const double bottom=stemBase(plan);
  for (auto p : loop) { p.SetZ(bottom); points.push_back(p); }
  Recipe prism; prism.base=PolygonProfile{points}; prism.modifiers.push_back(ExtrudeOp{plan.dampRaise});
  BooleanFeature cut; cut.kind=BooleanKind::Subtract;
  cut.operands.push_back(operand(std::move(prism)));
  cut.operands.push_back(operand(stemsOf(plan, bottom, plan.dampRaise, plan.dampRaise)));
  Object fill=part(d, root, "foundation_earth_fill", "防湿コンクリートの下の埋め戻し（計画）", Recipe{cut,{}});
  fill.attributes["material_class"]="fill";
  return fill;
}
// Lane doma (docs/428 P0'): an earth floor's concrete (土間コンクリート) and the fill under it, between the stems (the
// stems taken out of both, so no concrete is counted twice and nothing runs under a sill).
std::vector<Object> earthFloorParts(const Document& d, const Sources& plan, const ObjectId& root) {
  std::vector<Object> out;
  const double floor=stemBase(plan)+(plan.mat?0:plan.dampRaise+plan.dampProof);
  for (const auto& f : plan.earthFloors) {
    const auto between=[&](double base, double height) {
      std::vector<gp_Pnt> points; for (auto p : f.outline) { p.SetZ(base); points.push_back(p); }
      Recipe prism; prism.base=PolygonProfile{points}; prism.modifiers.push_back(ExtrudeOp{height});
      BooleanFeature cut; cut.kind=BooleanKind::Subtract;
      cut.operands.push_back(operand(std::move(prism)));
      cut.operands.push_back(operand(stemsOf(plan, base, height, height, 0, true)));  // lane floorfound: over a lowered stem
      return Recipe{cut,{}};
    };
    const double bottom=f.top-f.thickness;
    Object slab=part(d, root, "foundation_earth_floor", "土間コンクリート（計画）", between(bottom, f.thickness));
    need(!slab.shape.IsNull() && geom::volume(slab.shape)>1.0, "土間の範囲が立上りの上だけです。土間の範囲を広げます");
    if (!f.room.empty()) slab.attributes["earth_floor_room"]=f.room;
    out.push_back(std::move(slab));
    if (f.fill && bottom-floor>1.0) {
      Object fill=part(d, root, "foundation_earth_fill", "土間下の埋め戻し（計画）", between(floor, bottom-floor));
      fill.attributes["material_class"]="fill";
      if (!f.room.empty()) fill.attributes["earth_floor_room"]=f.room;
      out.push_back(std::move(fill));
    }
  }
  return out;
}
// Lane porch2 (例題I 抜-7・抜-8): the porches' posts' footings (独立柱の基礎) and the terrace foundations (テラス基礎: a slab
// under each porch / slope floor from the ground down, with edge bands under its sides). The house's own foundation is
// taken out of them (a band round every sill as wide as its widest part, all the way down), and the post footings out of
// the terraces, so no concrete is counted twice. A pile may stand under them (concreteKind).
std::vector<Object> outdoorParts(const Document& d, const Sources& plan, const ObjectId& root) {
  std::vector<Object> out;
  if (plan.outdoor.empty()) return out;
  double low=1e300, high=-1e300;
  for (const auto& o : plan.outdoor) { low=std::min({low,o.bottom,o.edges.empty()?o.bottom:o.edgeBottom}); high=std::max(high,o.top); }
  const double wide=std::max({plan.stemWidth, plan.innerWidthOf(), plan.mat?plan.edgeWidth:plan.footWidth, plan.mat?plan.innerWidth:0.0});
  const auto house=[&]{ return unionOf(plan, wide, low-10, high-low+20); };
  const auto prismOf=[&](const std::vector<gp_Pnt>& outline, double z0, double z1) {
    std::vector<gp_Pnt> points; for (auto q : outline) { q.SetZ(z0); points.push_back(q); }
    double area=0; for (std::size_t i=0;i<points.size();++i) { const auto& a=points[i], &b=points[(i+1)%points.size()]; area+=a.X()*b.Y()-b.X()*a.Y(); }
    if (area<0) std::reverse(points.begin(),points.end());
    Recipe r; r.base=PolygonProfile{points}; r.modifiers.push_back(ExtrudeOp{z1-z0}); return r;
  };
  BooleanFeature posts; posts.kind=BooleanKind::Union;
  BooleanFeature terraces; terraces.kind=BooleanKind::Union;
  for (const auto& o : plan.outdoor) {
    if (o.kind=="foundation_post_footing") posts.operands.push_back(operand(prismOf(o.outline,o.bottom,o.top)));
    else {
      terraces.operands.push_back(operand(prismOf(o.outline,o.bottom,o.top)));
      for (const auto& e : o.edges) terraces.operands.push_back(operand(prismOf(e,o.edgeBottom,o.bottom+1)));
    }
  }
  const auto joined=[](BooleanFeature f){ return f.operands.size()==1 ? *f.operands[0].recipe : Recipe{f,{}}; };
  std::optional<Recipe> postRecipe;
  if (!posts.operands.empty()) {
    BooleanFeature cut; cut.kind=BooleanKind::Subtract;
    cut.operands.push_back(operand(joined(posts))); cut.operands.push_back(operand(house()));
    postRecipe=Recipe{cut,{}};
    Object made=part(d, root, "foundation_post_footing", "独立柱の基礎（計画）", *postRecipe);
    need(!made.shape.IsNull() && geom::volume(made.shape)>1.0, "独立柱の基礎が家の基礎の中だけです。柱の位置を確かめます");
    out.push_back(std::move(made));
  }
  if (!terraces.operands.empty()) {
    BooleanFeature cut; cut.kind=BooleanKind::Subtract;
    cut.operands.push_back(operand(joined(terraces))); cut.operands.push_back(operand(house()));
    if (postRecipe) cut.operands.push_back(operand(joined(posts)));
    Object made=part(d, root, "foundation_terrace", "テラス基礎（計画）", Recipe{cut,{}});
    need(!made.shape.IsNull() && geom::volume(made.shape)>1.0, "テラス基礎が家の基礎の中だけです。ポーチ・スロープの形を確かめます");
    out.push_back(std::move(made));
  }
  return out;
}
// A stem is outer when the ground just beside it, at its middle, is outside the outline.
bool outerRun(const Sources& plan, const Sill& line, const std::vector<gp_Pnt>& loop) {
  const gp_Dir along(gp_Vec(line.a,line.b)), normal=gp::DZ().Crossed(along);
  const gp_Pnt middle((line.a.X()+line.b.X())/2,(line.a.Y()+line.b.Y())/2,0);
  for (double side : {-1.0, 1.0}) {
    const gp_Pnt probe=middle.Translated(gp_Vec(normal)*(side*(plan.stemWidth/2+1)));
    if (!insideOutline(loop,probe.X(),probe.Y())) return true;
  }
  return false;
}
// Lane drawreview6 (例題H Y9・X6: no 根入れ部 under a stretch of the outside wall that runs on into the house as one 土台): the outer and
// the interior stretches of a run, cut where the outline leaves it (at the run across it there).
std::pair<std::vector<Sill>, std::vector<Sill>> outerAndInner(const Sources& plan, const std::vector<gp_Pnt>& loop) {
  std::pair<std::vector<Sill>, std::vector<Sill>> out;
  for (const Sill& line : plan.lines) {
    const gp_Vec run(line.a, line.b);
    const double length = run.Magnitude();
    std::vector<double> stops{0.0, length};
    if (length > 1.0) {
      const gp_Vec along = run / length;
      for (const gp_Pnt& p : loop) {
        const gp_Vec v(line.a, gp_Pnt(p.X(), p.Y(), line.a.Z()));
        double t = v.Dot(along);
        if (v.Crossed(along).Magnitude() > plan.stemWidth/2+2 || t < plan.stemWidth || t > length-plan.stemWidth) continue;
        double nearest = plan.stemWidth;
        for (const Sill& other : plan.lines) {  // at the axis of the run across it
          const gp_Vec w(other.a, other.b);
          if (other.id == line.id || w.Magnitude() < 1.0 || std::abs(w.Normalized().Dot(along)) > 1e-3) continue;
          const double s = gp_Vec(line.a, other.a).Dot(along), reaches = std::max(line.width, plan.stemWidth);
          const gp_Vec to(gp_Pnt(line.a.X()+along.X()*s, line.a.Y()+along.Y()*s, other.a.Z()), other.a);
          const gp_Vec to2(gp_Pnt(line.a.X()+along.X()*s, line.a.Y()+along.Y()*s, other.b.Z()), other.b);
          if (to.Dot(to2) > 0 && std::min(to.Magnitude(), to2.Magnitude()) > reaches) continue;  // it does not come to this run
          if (std::abs(s-v.Dot(along)) < nearest) nearest = std::abs(s-v.Dot(along)), t = s;
        }
        stops.push_back(t);
      }
    }
    std::sort(stops.begin(), stops.end());
    std::vector<std::pair<bool, std::array<double, 2>>> pieces;
    for (std::size_t i=0; i+1<stops.size(); ++i) {
      if (stops[i+1]-stops[i] < 1.0 && stops.size() > 2) continue;
      Sill piece=line;
      if (length > 1.0) piece.a=line.a.Translated(run*(stops[i]/length)), piece.b=line.a.Translated(run*(stops[i+1]/length));
      const bool outside=outerRun(plan, piece, loop);
      if (!pieces.empty() && pieces.back().first==outside) pieces.back().second[1]=stops[i+1];
      else pieces.push_back({outside, {stops[i], stops[i+1]}});
    }
    if (pieces.size() <= 1) { (outerRun(plan, line, loop) ? out.first : out.second).push_back(line); continue; }  // as it is
    for (const auto& [outside, part] : pieces) {
      Sill piece=line;
      piece.a=line.a.Translated(run*(part[0]/length)); piece.b=line.a.Translated(run*(part[1]/length));
      (outside ? out.first : out.second).push_back(piece);
    }
  }
  return out;
}
// 根入れ部 (edge footing): a band centred under each outer stem, below the slab
// bottom, joined at the corners. Its depth is below the slab, not below a ground level.
std::optional<Object> edges(const Document& d, const Sources& plan, const ObjectId& root, const std::vector<gp_Pnt>& loop) {
  if (plan.edgeDepth <= 0) return std::nullopt;
  const std::vector<Sill> outer = outerAndInner(plan, loop).first;
  need(!outer.empty(), "外周の立上りを読み取れません");
  const double base = stemBase(plan)-plan.slabThickness-plan.edgeDepth;
  return part(d, root, "foundation_edge_footing", "べた基礎 外周の根入れ部（計画）",
              unionOf(outer, plan.edgeWidth, base, plan.edgeDepth, plan.lines));
}
// 地中梁 (ground beams): a band under each interior stem below the slab bottom. It is
// clipped to the slab outline (nothing sticks out of the house) and the outer edge
// footing is taken out of it, so no concrete is counted twice.
std::optional<Object> groundBeams(const Document& d, const Sources& plan, const ObjectId& root, const std::vector<gp_Pnt>& loop) {
  if (plan.innerDepth <= 0) return std::nullopt;
  const auto [outer, inner] = outerAndInner(plan, loop);
  if (inner.empty()) return std::nullopt;
  const double slabBottom = stemBase(plan)-plan.slabThickness, base = slabBottom-plan.innerDepth;
  BooleanFeature clipped; clipped.kind=BooleanKind::Intersect;
  clipped.operands.push_back(operand(unionOf(inner, plan.innerWidth, base, plan.innerDepth, plan.lines)));
  {
    std::vector<gp_Pnt> points; for (auto p : loop) { p.SetZ(base); points.push_back(p); }
    Recipe prism; prism.base=PolygonProfile{points}; prism.modifiers.push_back(ExtrudeOp{plan.innerDepth});
    clipped.operands.push_back(operand(std::move(prism)));
  }
  Recipe beams{clipped,{}};
  if (plan.edgeDepth > 0) {
    BooleanFeature cut; cut.kind=BooleanKind::Subtract;
    cut.operands.push_back(operand(std::move(beams)));
    cut.operands.push_back(operand(unionOf(outer, plan.edgeWidth, slabBottom-plan.edgeDepth, plan.edgeDepth, plan.lines)));
    beams=Recipe{cut,{}};
  }
  return part(d, root, "foundation_ground_beam", "べた基礎 内部の地中梁（計画）", std::move(beams));
}
// The stems with each passage cut through one interior run. A passage on an
// outer run, on a junction or off every run is refused (nothing is moved).
// Lane rebarloft: a strip foundation's stems too (`loop` null when its outline cannot be read: no outer-run check).
Object matStems(const Document& d, const Sources& plan, const ObjectId& root, const std::vector<gp_Pnt>* loop) {
  Recipe stems=stemsOf(plan, stemBase(plan), plan.stemHeight, plan.innerHeightOf(), 0, true);  // lane porch2: interior runs their own
  if (plan.passages.empty()) return part(d, root, "foundation_stem", "基礎立上り（計画）", std::move(stems));
  BooleanFeature cut; cut.kind=BooleanKind::Subtract; cut.operands.push_back(operand(std::move(stems)));
  std::vector<TopoDS_Shape> boxes;
  for (const auto& p : plan.passages) {
    const Sill* best=nullptr; double bestDistance=1e300, at=0;
    for (const auto& line : plan.lines) {
      const gp_Vec axis(line.a,line.b); const double length=axis.Magnitude();
      const double s=gp_Vec(line.a,gp_Pnt(p.x,p.y,line.a.Z())).Dot(axis)/length;
      if (s<-1e-6 || s>length+1e-6) continue;
      const double distance=gp_Pnt(p.x,p.y,line.a.Z()).Distance(line.a.Translated(axis*(s/length)));
      if (distance<=plan.stemWidth/2+1e-6 && distance<bestDistance) { best=&line; bestDistance=distance; at=s; }
    }
    need(best,"人通口の位置に立上りがありません。内部の立上りの上を指定します");
    if (!p.step && plan.innerRuns.count(best->id)) need(p.height<plan.innerHeightOf(),"人通口の高さは内部の立上りの高さ未満にします");  // lane porch2
    const gp_Dir along(gp_Vec(best->a,best->b)), normal=gp::DZ().Crossed(along);
    const gp_Pnt centre=best->a.Translated(gp_Vec(along)*at);
    if (loop) for (double side : {-1.0, 1.0}) {
      const gp_Pnt probe=centre.Translated(gp_Vec(normal)*(side*(plan.stemWidth/2+1)));
      need(insideOutline(*loop,probe.X(),probe.Y()),"外周の立上りには人通口を開けられません。内部の立上りを指定します");
    }
    Sill run{best->id, centre.Translated(-gp_Vec(along)*(p.width/2)), centre.Translated(gp_Vec(along)*(p.width/2)), best->bottom};
    // The cutter is one stem width plus 1 mm each side, from the slab top up (from the stem's top down: 1 mm over it).
    Recipe cutter; {
      // Lane porch2: as wide as the wider stems; from the top of an interior run at its own height.
      const double cutWidth=std::max(plan.stemWidth, plan.innerWidthOf());
      const double runTop=plan.innerRuns.count(best->id) ? stemBase(plan)+plan.innerHeightOf() : plan.top;
      auto origin=run.a.Translated(-gp_Vec(normal)*(cutWidth/2+1)); origin.SetZ(p.step ? p.z0 : p.fromTop ? runTop-p.height : stemBase(plan));
      geom::SketchPlane plane; plane.origin=origin; plane.normal=gp::DZ(); plane.xDir=along;
      cutter.base=RectangleProfile{plane, p.width, cutWidth+2}; cutter.modifiers.push_back(ExtrudeOp{p.height+(p.fromTop?1.0:0.0)});
    }
    Object probe; probe.recipe=cutter; const auto built=rebuild(probe,d.regenContext()); need(built.ok(),built.message());
    for (const auto& line : plan.lines) {
      if (&line==best || p.step) continue;  // (a step's: seen by stepPassagesOf)
      const gp_Vec other(line.a,line.b);
      const bool collinear=other.IsParallel(gp_Vec(best->a,best->b),1e-9) &&
                           gp_Vec(best->a,line.a).Crossed(gp_Vec(along)).Magnitude()<1e-6;
      if (collinear) continue;
      Object crossing; crossing.recipe=band(line, plan.stemWidth, stemBase(plan), plan.stemHeight, plan.lines);
      const auto made=rebuild(crossing,d.regenContext()); need(made.ok(),made.message());
      need(overlapVolume(probe.shape,crossing.shape)<=.001,"人通口が立上りの交差部にかかります。位置か幅を変えます");
    }
    for (const auto& other : boxes) need(overlapVolume(probe.shape,other)<=.001,"人通口どうしが重なります");
    boxes.push_back(probe.shape);
    cut.operands.push_back(operand(std::move(cutter)));
  }
  return part(d, root, "foundation_stem", "基礎立上り（計画）", Recipe{cut,{}});
}
// Lane sheetfix1 (A-5, A-6): what stands on the stems near a 人通口: the columns (each with its half sizes) and the anchor bolts.
struct StemColumn { gp_Pnt at; double halfX, halfY; };
std::vector<StemColumn> stemColumns(const Document& d, const Sources& plan) {
  std::vector<StemColumn> columns;
  for (const auto& o : d.objects()) {
    const std::string kind=attr(o,d,"kind");
    if ((kind!="column" && kind!="through_column") || o.shape.IsNull()) continue;
    const auto b=d.worldBounds(o); if (b.IsVoid()) continue;
    if (std::abs(b.CornerMin().Z()-plan.lines.front().bottom)>600) continue;
    columns.push_back({gp_Pnt((b.CornerMin().X()+b.CornerMax().X())/2,(b.CornerMin().Y()+b.CornerMax().Y())/2,0),
                       (b.CornerMax().X()-b.CornerMin().X())/2,(b.CornerMax().Y()-b.CornerMin().Y())/2});
  }
  return columns;
}
std::vector<gp_Pnt> stemBolts(const Document& d, const Sources& plan) {
  std::vector<gp_Pnt> bolts;
  for (const auto& o : d.objects()) {
    if (attr(o,d,"kind")!="anchor_bolt") continue;
    const auto b=d.worldBounds(o); if (b.IsVoid()) continue;
    if (std::abs((b.CornerMin().Z()+b.CornerMax().Z())/2-plan.lines.front().bottom)>1000) continue;
    bolts.push_back(gp_Pnt((b.CornerMin().X()+b.CornerMax().X())/2,(b.CornerMin().Y()+b.CornerMax().Y())/2,0));
  }
  return bolts;
}
// The columns either side of a 人通口 (its middle at s from the run's start) on the straight stem it is in: the run and those
// that go on in line with it (a sill is cut at its joints and where another crosses; the stem and the posts' spacing are not).
struct PassageFit { std::optional<double> span, near; };
PassageFit passageFit(const Sources& plan, const std::vector<StemColumn>& columns, const Sill& line, double stemWidth, double s, double width) {
  PassageFit out;
  const gp_Vec u(line.a,line.b); const double len=u.Magnitude(); if (len<1) return out;
  const gp_Dir along(u);
  const auto place=[&](const gp_Pnt& p){ const gp_Vec v(line.a,gp_Pnt(p.X(),p.Y(),line.a.Z())); const double t=v.Dot(gp_Vec(along)); return std::pair{t,std::sqrt(std::max(0.0,v.SquareMagnitude()-t*t))}; };
  double from=0,to=len;
  for (bool more=true; more;) {
    more=false;
    for (const auto& l : plan.lines) {
      const auto [a,offA]=place(l.a); const auto [b,offB]=place(l.b);
      if (offA>5 || offB>5) continue;
      const double lo=std::min(a,b), hi=std::max(a,b);
      if (hi<from-250 || lo>to+250 || (lo>=from-1e-6 && hi<=to+1e-6)) continue;
      from=std::min(from,lo); to=std::max(to,hi); more=true;
    }
  }
  std::optional<double> lo,hi; double loHalf=0,hiHalf=0;
  for (const auto& col : columns) {
    const auto [t,off]=place(col.at);
    if (off>stemWidth/2+1 || t<from-stemWidth/2-1 || t>to+stemWidth/2+1) continue;
    const double half=std::abs(along.X())*col.halfX+std::abs(along.Y())*col.halfY;
    if (t<=s) { if (!lo || t>*lo) { lo=t; loHalf=half; } }
    else if (!hi || t<*hi) { hi=t; hiHalf=half; }
  }
  if (lo && hi) out.span=*hi-*lo;
  double best=1e300;
  if (lo) best=std::min(best,std::max(0.0,(s-width/2)-(*lo+loHalf)));
  if (hi) best=std::min(best,std::max(0.0,(*hi-hiHalf)-(s+width/2)));
  if (best<1e299) out.near=best;
  return out;
}
// Lane floorfound (D-13, docs/453 §4.2): the underfloor compartments (床下の区画: the floor's area inside the outer stems,
// parted by the interior stems; an earth floor's area is no underfloor) all reached through 人通口. The compartments are
// found on a 50 mm raster of the plan; each interior run divides the two it lies between. Starting from the passages
// given (inputs.passages), passages are added on interior runs (one for each pair of compartments still apart, as few as
// join them all: a spanning tree, the longest shared runs first) until every compartment is joined to the others. Each
// added passage: the size of the first given one (else 600 wide, 330 high, the planning size the plan already uses), in
// the middle of the longest stretch of its run between the stems crossing it and the columns standing on it (50 mm
// clear of a column's face, the passage's width plus 100 mm each side from a crossing stem), marked "auto": true (made
// again each time; passages_auto: false leaves them out). A pair with no such stretch is told (not joined).
// The plan's size of a passage and its places are not a law's values (告示1347号 has no rule for 人通口).
void autoPassages(const Document& d, Sources& plan, const std::vector<gp_Pnt>& loop) {
  if (plan.inputs.contains("passages_auto") && plan.inputs["passages_auto"].is_null()) plan.inputs.erase("passages_auto");
  if (plan.inputs.contains("passages_auto")) {
    need(plan.inputs["passages_auto"].is_boolean(),"passages_autoはtrue/falseです");
    if (!plan.inputs["passages_auto"].get<bool>()) return;
  }
  if (loop.size()<3) return;
  double x0=1e300,y0=1e300,x1=-1e300,y1=-1e300;
  for (const auto& p : loop) { x0=std::min(x0,p.X()); y0=std::min(y0,p.Y()); x1=std::max(x1,p.X()); y1=std::max(y1,p.Y()); }
  const double c=50.0;
  const int W=static_cast<int>(std::ceil((x1-x0)/c)), H=static_cast<int>(std::ceil((y1-y0)/c));
  if (W<=0 || H<=0 || static_cast<long long>(W)*H>4000000) return;
  const auto widthOf=[&](const Sill& l){ return plan.innerDiffers() && plan.innerRuns.count(l.id) ? plan.innerWidthOf() : plan.stemWidth; };
  const auto toSegment=[](double x,double y,const gp_Pnt& a,const gp_Pnt& b){
    const double dx=b.X()-a.X(), dy=b.Y()-a.Y(), l2=dx*dx+dy*dy;
    const double t=l2>0?std::clamp(((x-a.X())*dx+(y-a.Y())*dy)/l2,0.0,1.0):0.0;
    return std::hypot(x-(a.X()+t*dx),y-(a.Y()+t*dy));
  };
  const auto inEarth=[&](double x,double y){
    for (const auto& f : plan.earthFloors) if (insideOutline(f.outline,x,y)) return true;
    // Lane refbuild6: nor a place dug down: an opening in the stem round it, at the slab's height outside, would come out beside
    // or over the floor let down there. How its underfloor is reached is told (deepWarnings).
    for (const auto& z : plan.deepZones) if (insideOutline(z.outline,x,y)) return true;
    return false;
  };
  // -1 blocked (a stem, outside, an earth floor), else the compartment's number
  std::vector<int> label(static_cast<std::size_t>(W)*H,-2);
  const auto at=[&](int i,int j)->int&{ return label[static_cast<std::size_t>(j)*W+i]; };
  for (int j=0;j<H;++j) for (int i=0;i<W;++i) {
    const double x=x0+(i+.5)*c, y=y0+(j+.5)*c;
    bool blocked=!insideOutline(loop,x,y) || inEarth(x,y);
    for (std::size_t k=0;k<plan.lines.size() && !blocked;++k) blocked=toSegment(x,y,plan.lines[k].a,plan.lines[k].b)<=widthOf(plan.lines[k])/2+1;
    at(i,j)=blocked?-1:-2;
  }
  int count=0; std::vector<double> area;
  for (int j=0;j<H;++j) for (int i=0;i<W;++i) {
    if (at(i,j)!=-2) continue;
    std::vector<std::pair<int,int>> stack{{i,j}}; at(i,j)=count; double cells=0;
    while (!stack.empty()) {
      const auto [a,b]=stack.back(); stack.pop_back(); ++cells;
      const int nb[4][2]={{a+1,b},{a-1,b},{a,b+1},{a,b-1}};
      for (const auto& n : nb) if (n[0]>=0 && n[0]<W && n[1]>=0 && n[1]<H && at(n[0],n[1])==-2) { at(n[0],n[1])=count; stack.push_back({n[0],n[1]}); }
    }
    area.push_back(cells*c*c); ++count;
  }
  const auto compartment=[&](double x,double y){
    const int i=static_cast<int>(std::floor((x-x0)/c)), j=static_cast<int>(std::floor((y-y0)/c));
    if (i<0 || i>=W || j<0 || j>=H) return -1;
    const int l=at(i,j); return l>=0 && area[static_cast<std::size_t>(l)]>=0.25e6 ? l : -1;  // a sliver under 0.25 m²: none
  };
  // Lane drawreview7: a court enclosed by the house is no underfloor: no opening out to it.
  for (int l=0;l<count;++l) {
    if (area[static_cast<std::size_t>(l)]<0.25e6) continue;
    std::vector<gp_Pnt2d> ground;
    for (int j=0;j<H;++j) for (int i=0;i<W;++i) if (at(i,j)==l) ground.emplace_back(x0+(i+.5)*c,y0+(j+.5)*c);
    if (doc::courtGround(d,plan.top,ground)) area[static_cast<std::size_t>(l)]=0;
  }
  int real=0; for (double a : area) real+=a>=0.25e6;
  if (real<=1) return;
  std::vector<int> parent(static_cast<std::size_t>(count)); for (int k=0;k<count;++k) parent[static_cast<std::size_t>(k)]=k;
  std::function<int(int)> root=[&](int k){ return parent[static_cast<std::size_t>(k)]==k?k:parent[static_cast<std::size_t>(k)]=root(parent[static_cast<std::size_t>(k)]); };
  const auto sides=[&](const Sill& line,double s,int& l,int& r){
    const gp_Vec u(line.a,line.b); const double len=u.Magnitude(); const gp_Dir along(u), normal=gp::DZ().Crossed(along);
    const gp_Pnt p=line.a.Translated(gp_Vec(along)*std::clamp(s,0.0,len));
    const double off=widthOf(line)/2+60;
    const gp_Pnt a=p.Translated(gp_Vec(normal)*off), b=p.Translated(-gp_Vec(normal)*off);
    l=compartment(a.X(),a.Y()); r=compartment(b.X(),b.Y());
  };
  // the given passages join theirs
  const auto usual=std::find_if(plan.passages.begin(),plan.passages.end(),[](const Passage& p){ return !p.step; });  // (not a step's: lane stepcrawl1)
  const double width=usual==plan.passages.end()?600.0:usual->width, height=usual==plan.passages.end()?330.0:usual->height;
  // Lane ownerans1 (the owner's answer 2026-12-16: 人通口「必要なら入れて」): an added passage is reinforced as the ones
  // given by hand are: the first given one's reinforcement, else the default below. 告示1347号 第一 has no value for a
  // 人通口 (第3項八号 asks bars of 9 mm or more only round a 換気口): the default is the usual practice's
  // (慣行の目安: 横筋 D13 を開口の上下に、両側へ 550 延ばす、斜め筋 D10 定着 400), the designer's to change.
  json reinforcement={{"bar","D13"},{"extend",550},{"diagonal","D10"},{"anchorage",400}};
  std::string reinforcementFrom="default";
  for (const auto& p : plan.inputs.value("passages",json::array()))
    if (!p.value("auto",false) && p.value("from",std::string())!="step" && p.contains("reinforcement") && p.at("reinforcement").is_object() && !p.at("reinforcement").empty()) {
      reinforcement=p.at("reinforcement"); reinforcementFrom="given"; break;
    }
  for (const auto& p : plan.passages)
    for (const auto& line : plan.lines) {
      const gp_Vec u(line.a,line.b); const double len=u.Magnitude(); if (len<1) continue;
      const double s=gp_Vec(line.a,gp_Pnt(p.x,p.y,line.a.Z())).Dot(u)/len;
      if (s<0 || s>len || toSegment(p.x,p.y,line.a,line.b)>widthOf(line)/2+1) continue;
      int l,r; sides(line,s,l,r);
      if (l>=0 && r>=0 && l!=r) parent[static_cast<std::size_t>(root(l))]=root(r);
    }
  // Lane stepcrawl1: by way of a place dug down, through the 人通口 in its walls that a person gets through (stepWays): the place is
  // a compartment more here, unless a stem goes across it.
  {
    std::vector<int> dugNode(plan.deepZones.size(),-1);
    for (std::size_t z=0;z<plan.deepZones.size();++z) {
      const auto& o=plan.deepZones[z].outline;
      const bool across=std::any_of(plan.lines.begin(),plan.lines.end(),[&](const Sill& l){
        for (int k=1;k<40;++k) {
          const double x=l.a.X()+(l.b.X()-l.a.X())*k/40, y=l.a.Y()+(l.b.Y()-l.a.Y())*k/40;
          if (!insideOutline(o,x,y)) continue;
          double off=1e300; for (std::size_t i=0;i<o.size();++i) off=std::min(off,toSegment(x,y,o[i],o[(i+1)%o.size()]));
          if (off>plan.stemWidth) return true;
        }
        return false; });
      if (!across) { dugNode[z]=static_cast<int>(parent.size()); parent.push_back(dugNode[z]); }
    }
    const auto nodeAt=[&](double x,double y){
      for (std::size_t z=0;z<plan.deepZones.size();++z) if (insideOutline(plan.deepZones[z].outline,x,y)) return dugNode[z];
      return compartment(x,y);
    };
    for (const auto& p : plan.passages) {
      if (!p.step) continue;
      if (doc::stepBoardsOver(d,plan.deepRooms(p.x,p.y),p.z1)) continue;
      const double off=std::max(plan.stemWidth,plan.innerWidthOf())/2+60;
      const int l=nodeAt(p.x-p.ay*off,p.y+p.ax*off), r=nodeAt(p.x+p.ay*off,p.y-p.ax*off);
      if (l>=0 && r>=0) parent[static_cast<std::size_t>(root(l))]=root(r);
    }
  }
  // the columns standing on the sills (their plan centres)
  // Lane bugfix1 (review 6): each with its half width across the run it stands on (its own section; a 105 角 was assumed)
  const std::vector<StemColumn> columns=stemColumns(d,plan);
  const std::vector<gp_Pnt> bolts=stemBolts(d,plan);
  struct Stretch { int l,r; const Sill* line; double s0,s1; double at=0; int rank=0; PassageFit fit; };
  std::vector<Stretch> stretches;
  // Lane examplefix2: `joint`: the bolts that are there for a sill's joint alone, left out (see below).
  const auto survey=[&](const Sill& line, const gp_Pnt* joint, std::vector<Stretch>& stretches) {
    // (Lane examplefix2: a run that is an outside wall for a part of its length only is looked at too: `sides` has a compartment on
    // both sides where it is an inner one. The run was left out by its middle: 例題G Y7, its joints moved.)
    if (plan.entranceRuns.count(line.id)) return;
    const gp_Vec u(line.a,line.b); const double len=u.Magnitude(); if (len<width) return;
    const gp_Dir along(u);
    std::map<double,double> stops;  // where a passage may not be (a column's place) and the column's half width along the run
    for (const auto& col : columns) {
      const gp_Pnt q(col.at.X(),col.at.Y(),line.a.Z());
      if (toSegment(q.X(),q.Y(),line.a,line.b)>widthOf(line)/2+1) continue;
      stops[gp_Vec(line.a,q).Dot(gp_Vec(along))]=std::abs(along.X())*col.halfX+std::abs(along.Y())*col.halfY;
    }
    int curL=-2,curR=-2; double start=0;
    const auto close=[&](double end){
      if (curL>=0 && curR>=0 && curL!=curR) {
        // the free parts of [start+100, end-100] between the columns
        // Lane houses6a: taken as intervals. A post standing within 100 of the run's end (a 戸の柱 beside the corner's column)
        // was sorted before that end and so not kept clear of: the passage was made under it, each time again.
        std::vector<std::pair<double,double>> free;
        double from=start+100;
        for (const auto& [t,half] : stops) {  // (place, clearance: the column's half + 50)
          if (t<=start-200 || t>=end+200) continue;
          free.push_back({from,std::min(end-100,t-half-50)});
          from=std::max(from,t+half+50);
        }
        free.push_back({from,end-100});
        for (const auto& [a,b] : free) {
          if (b-a<width) continue;
          // Lane sheetfix1 (A-5, A-6): the place in this stretch: the middle (as found2), or beside a post or a bolt, the one
          // that has no bolt in it (0), fits the guide's posts (図3-35 注4)), is nearest the middle.
          Stretch st{std::min(curL,curR),std::max(curL,curR),&line,a,b};
          const double low=a+width/2, high=b-width/2, middle=(a+b)/2;
          std::vector<double> places{middle,low,high}, inLine;
          for (const auto& p : bolts) {
            if (toSegment(p.X(),p.Y(),line.a,line.b)>widthOf(line)/2+1) continue;
            const double t=gp_Vec(line.a,gp_Pnt(p.X(),p.Y(),line.a.Z())).Dot(gp_Vec(along));
            if (joint && std::abs(gp_Pnt(p.X(),p.Y(),0).Distance(gp_Pnt(joint->X(),joint->Y(),0))-200)<=2 &&
                std::none_of(stops.begin(),stops.end(),[&](const auto& c){ return std::abs(std::abs(c.first-t)-200)<=2; })) continue;
            inLine.push_back(t);
            for (const double side : {-1.0,1.0}) places.push_back(t+side*(width/2+50));
          }
          bool first=true;
          for (const double c : places) {
            if (c<low-1e-6 || c>high+1e-6) continue;
            const PassageFit fit=passageFit(plan,columns,line,widthOf(line),c,width);
            // (a place with fewer bolts first, then one that fits the posts: 10 for each bolt)
            const int bolt=static_cast<int>(std::count_if(inLine.begin(),inLine.end(),[&](double t){ return std::abs(t-c)<width/2+50-1e-6; }));
            const int rank=10*bolt+(!fit.near || *fit.near>300+1e-6?2:!fit.span || *fit.span>1820+1e-6?1:0);
            if (first || rank<st.rank || (rank==st.rank && std::abs(c-middle)<std::abs(st.at-middle)-1e-6)) { st.at=c; st.rank=rank; st.fit=fit; first=false; }
          }
          stretches.push_back(st);
        }
      }
    };
    for (double s=0;s<=len;s+=25) {
      int l,r; sides(line,s,l,r);
      if (l!=curL || r!=curR) { close(s); curL=l; curR=r; start=s; }
    }
    close(len);
  };
  for (const auto& line : plan.lines) survey(line,nullptr,stretches);
  // Lane sheetfix1 (A-6): the stretches where the conditions hold first (so the compartments are joined there when they can be),
  // then the longest as before.
  std::stable_sort(stretches.begin(),stretches.end(),[](const Stretch& a,const Stretch& b){ return a.rank!=b.rank ? a.rank<b.rank : a.s1-a.s0>b.s1-b.s0; });
  // Lane examplefix2 (例題H Y9: the only bay with no braced post's bolts had the sill's joint in it): where a joint alone is in the
  // way, the place there would be with the joint elsewhere: written with the passage, and the frame made again keeps its sill's
  // joints out of it (ConstructionFrame.cpp sillRuns); the foundation made after that finds the place free.
  std::deque<Sill> joined;
  std::vector<std::pair<Stretch,gp_Pnt>> freed;
  if (std::any_of(stretches.begin(),stretches.end(),[](const Stretch& s){ return s.rank>=10; }))
    for (const auto& p : plan.lines) for (const auto& q : plan.lines) {
      if (&p==&q || plan.entranceRuns.count(p.id) || plan.entranceRuns.count(q.id) || p.b.Distance(q.a)>1) continue;
      const gp_Vec u(p.a,p.b), v(q.a,q.b);
      if (u.Magnitude()<1 || v.Magnitude()<1 || !u.IsParallel(v,1e-3) || u.Dot(v)<0) continue;
      Sill one=p;
      one.a=p.b.Translated(-u.Normalized()*std::min(1500.0,u.Magnitude())); one.b=q.a.Translated(v.Normalized()*std::min(1500.0,v.Magnitude()));
      joined.push_back(one);
      std::vector<Stretch> found; survey(joined.back(),&p.b,found);
      const double here=p.b.Distance(one.a);
      for (const auto& s : found) {  // the joint (100 kept from a piece's end) or a bolt 200 from it is in that place
        const double off=std::abs(s.at-here);
        if (s.rank<10 && (off<width/2+100 || std::abs(off-200)<width/2+50)) freed.push_back({s,p.b});
      }
    }
  json added=json::array();
  for (const auto& st : stretches) {
    if (root(st.l)==root(st.r)) continue;
    const std::pair<Stretch,gp_Pnt>* other=nullptr;
    if (st.rank>=10)
      for (const auto& f : freed) {
        const int l=root(f.first.l), r=root(f.first.r), a=root(st.l), b=root(st.r);
        if (((l==a && r==b) || (l==b && r==a)) && (!other || f.first.rank<other->first.rank)) other=&f;
      }
    parent[static_cast<std::size_t>(root(st.l))]=root(st.r);
    const gp_Dir along(gp_Vec(st.line->a,st.line->b));
    const gp_Pnt centre=st.line->a.Translated(gp_Vec(along)*st.at);
    Passage p{centre.X(),centre.Y(),width,height,!plan.mat};
    if (plan.innerDiffers() && plan.innerRuns.count(st.line->id)) p.height=std::min(p.height,plan.innerHeightOf()-50);
    plan.passages.push_back(p);
    json row={{"at",{std::round(p.x*10)/10,std::round(p.y*10)/10}},{"width",p.width},{"height",p.height},
              {"along",{std::round(along.X()*1e6)/1e6,std::round(along.Y()*1e6)/1e6}},{"auto",true},
              {"reinforcement",reinforcement},{"reinforcement_from",reinforcementFrom}};
    if (st.rank>0)  // lane sheetfix1 (A-6): why it is not where the guide's example puts one
      row["why_here"]=st.rank>=10?"床下の区画をつなぐ立上りに、アンカーボルト（土台の端・継手・耐力壁の柱のそばの決まった位置）を避けて置ける所がありません"
                     :st.rank==2?"床下の区画をつなぐ立上りに、柱から 300 mm 以内で置ける所がありません"
                                :"床下の区画をつなぐ立上りに、両側の柱の間隔が 1.82 m 以下の所がありません（柱を足すと置けます）";
    if (st.rank>=10) row["bolts_unavoidable"]=true;
    if (other) {
      const Sill& on=*other->first.line;
      const gp_Pnt free=on.a.Translated(gp_Vec(on.a,on.b).Normalized()*other->first.at);
      row["sill_joint"]={{"at",{std::round(other->second.X()),std::round(other->second.Y())}},{"passage",{std::round(free.X()*10)/10,std::round(free.Y()*10)/10}}};
      row["why_here"]=row.value("why_here",std::string())+"（土台の継手を別の柱のそばへ移すと、置ける所ができます）";
    }
    added.push_back(row);
  }
  std::set<int> apart; for (int k=0;k<count;++k) if (area[static_cast<std::size_t>(k)]>=0.25e6) apart.insert(root(k));
  plan.autoRows=added;  // lane bugfix1 (review 1): the plan's record, not its inputs
  plan.passageNotes={{"compartments",real},{"added",added},{"joined",apart.size()<=1},{"reinforcement",reinforcement},{"reinforcement_from",reinforcementFrom}};
  if (apart.size()>1 && !plan.deepZones.empty())  // lane refbuild6fix: no wider place to look for: the way in is a hatch
    plan.passageNotes["text"]="床下の区画 "+std::to_string(real)+" が、掘り下げた所で "+std::to_string(apart.size())+
                              " つに分かれます（掘り下げた所の周りの立上りには、人通口を足しません）。分かれた床下ごとに床下点検口を足します（段差の壁の人通口は、位置と寸法を決めれば開けられます）";
  else if (apart.size()>1)
    plan.passageNotes["text"]="床下の区画 "+std::to_string(real)+" のうち、人通口でつなげない区画があります（内部の立上りに柱を避けた幅 "+
                              std::to_string(std::lround(width))+" の場所がありません）。人通口の位置を指定します";
  else
    plan.passageNotes["text"]="床下の区画 "+std::to_string(real)+" を人通口でつなぎました（足した人通口 "+std::to_string(added.size())+
                              "。位置は内部の立上りの柱を避けた区間の中ほど。足した人通口の補強は"+
                              (reinforcementFrom=="given"?std::string("手で入れた人通口と同じ"):std::string("既定（横筋 D13 両側 550・斜め筋 D10 定着 400、慣行の目安。告示1347号に人通口の値は無し）"))+"）";
}
// Lane stepcrawl1 (docs/lanes/stepcrawl1.md): the 人通口 given through the wall of a step (from: "step"). Each has to lie in one
// straight stretch of a stem with the same two floors beside it, over the higher side's concrete and under the stem's top. One
// that does not is refused with the sizes that go in; one the plan had before (`kept`: the place was dug anew, the sills moved)
// stays among the inputs, not made, and is told. A size for a person to get through is not a law's: the person's own.
Recipe stepCutter(const Sources& plan, const Passage& p) {
  const double thick=std::max(plan.stemWidth,plan.innerWidthOf())+2;
  geom::SketchPlane plane;
  plane.origin=gp_Pnt(p.x-p.ax*p.width/2+p.ay*thick/2,p.y-p.ay*p.width/2-p.ax*thick/2,p.z0);
  plane.normal=gp::DZ(); plane.xDir=gp_Dir(p.ax,p.ay,0);
  Recipe r; r.base=RectangleProfile{plane,p.width,thick}; r.modifiers.push_back(ExtrudeOp{p.z1-p.z0}); return r;
}
void stepPassagesOf(Sources& plan, const std::vector<gp_Pnt>& loop, const std::function<bool(const StepGiven&)>& kept) {
  if (plan.stepGiven.empty()) return;
  std::set<ObjectId> inner;
  for (const auto& l : plan.lines) inner.insert(l.id);
  for (const auto& l : outerAndInner(plan,loop).first) inner.erase(l.id);
  const auto toSegment=[](double x,double y,const gp_Pnt& a,const gp_Pnt& b){
    const double dx=b.X()-a.X(), dy=b.Y()-a.Y(), l2=dx*dx+dy*dy;
    const double t=l2>0?std::clamp(((x-a.X())*dx+(y-a.Y())*dy)/l2,0.0,1.0):0.0;
    return std::hypot(x-(a.X()+t*dx),y-(a.Y()+t*dy));
  };
  const auto widthOf=[&](const Sill& l){ return plan.innerDiffers() && inner.count(l.id) ? plan.innerWidthOf() : plan.stemWidth; };
  const auto zoneAt=[&](double x,double y){
    for (std::size_t z=0;z<plan.deepZones.size();++z) if (insideOutline(plan.deepZones[z].outline,x,y)) return static_cast<int>(z);
    return -1;
  };
  const auto floorOf=[&](int zone){ return stemBase(plan)-(zone<0?0.0:plan.deepZones[static_cast<std::size_t>(zone)].depth)+(plan.mat?0.0:plan.dampProof); };
  const auto mm=[](double v){ return std::to_string(std::lround(std::floor(v+1e-6))); };
  int no=0;
  for (const auto& g : plan.stepGiven) {
    ++no;
    json row={{"no",no},{"at",{g.x,g.y}},{"width",g.width},{"height",g.height},{"sill",g.sill}};
    const std::string words="段差の人通口（"+mm(g.x)+", "+mm(g.y)+"。幅 "+mm(g.width)+"・高さ "+mm(g.height)+"・下端 高い側の底盤から "+mm(g.sill)+"）";
    std::string why;
    const auto say=[&](const std::string& w){ why+=(why.empty()?"":"。")+w; };
    const Sill* on=nullptr; double nearest=1e300;
    for (const auto& l : plan.lines) {
      if (l.a.Distance(l.b)<1 || plan.entranceRuns.count(l.id)) continue;
      const double off=toSegment(g.x,g.y,l.a,l.b);
      if (off<=plan.stemWidth/2+1e-6 && off<nearest) nearest=off, on=&l;
    }
    Passage p{g.x,g.y,g.width,g.height,false,true};
    if (loop.size()<3) say("基礎の外周を一続きに読めません");
    else if (!on) say("ここに立上りがありません（段差の壁の上に立上りが無い所は、底盤の上が開いたままです）。掘り下げた所の周りの、土台のある所を指定します");
    else {
      const gp_Dir along(gp_Vec(on->a,on->b));
      const double s=gp_Vec(on->a,gp_Pnt(g.x,g.y,on->a.Z())).Dot(gp_Vec(along)), thick=widthOf(*on);
      p.ax=along.X(), p.ay=along.Y(), p.x=on->a.X()+p.ax*s, p.y=on->a.Y()+p.ay*s;
      struct Beside { bool outside=false; int left=-1, right=-1; };
      const auto beside=[&](double t){
        const double x=p.x+p.ax*t, y=p.y+p.ay*t, o=std::max(thick,plan.stemWidth)/2+1;
        Beside b;
        b.outside=!insideOutline(loop,x-p.ay*o,y+p.ax*o) || !insideOutline(loop,x+p.ay*o,y-p.ax*o);
        b.left=zoneAt(x-p.ay*o,y+p.ax*o), b.right=zoneAt(x+p.ay*o,y-p.ax*o);
        return b;
      };
      const Beside here=beside(0);
      if (here.outside) say("外周の立上りには人通口を開けられません。掘り下げた所の、家の内側の立上りを指定します");
      else if (here.left<0 && here.right<0) say("ここに段差がありません（両側ともふだんの底盤の高さです）。掘り下げた所の周りの立上りを指定します");
      else {
        const auto free=[&](double t){
          const double x=p.x+p.ax*t, y=p.y+p.ay*t;
          bool stem=false;
          for (const auto& l : plan.lines) {
            const gp_Vec u(l.a,l.b); if (u.Magnitude()<1) continue;
            const double off=toSegment(x,y,l.a,l.b);
            if (std::abs(u.Normalized().X()*p.ay-u.Normalized().Y()*p.ax)<1e-6) stem=stem || (off<=2 && !plan.entranceRuns.count(l.id));
            else if (off<=widthOf(l)/2+1) return false;
          }
          const Beside b=beside(t);
          return stem && !b.outside && b.left==here.left && b.right==here.right;
        };
        const auto reach=[&](double way){ double t=0; while (t<50000 && free(way*(t+5))) t+=5; return t; };
        const double floor=std::max(floorOf(here.left),floorOf(here.right)), low=std::min(floorOf(here.left),floorOf(here.right));
        const double top=plan.innerDiffers() && inner.count(on->id)?stemBase(plan)+plan.innerHeightOf():plan.top, room=top-floor;
        if (!free(0)) say("立上りが交差する所には開けられません。位置をずらします");
        else {
          const double back=reach(-1), on2=reach(1), wide=back+on2;
          if (g.width>wide+1e-6) say("幅 "+mm(g.width)+" は入りません。ここで交差する立上りの間に入る幅は "+mm(wide)+" までです");
          else if (g.width/2>std::min(back,on2)+1e-6) {
            const double to=g.width/2>back?g.width/2-back:on2-g.width/2;
            say("交差する立上りか段差の角に掛かります。壁に沿って "+mm(std::ceil(std::abs(to)))+" ずらした ("+mm(p.x+p.ax*to)+", "+mm(p.y+p.ay*to)+") なら幅 "+mm(g.width)+" が入ります（この位置のままなら幅 "+mm(2*std::min(back,on2))+" まで）");
          }
          if (g.sill+g.height>room-1)
            say("上端が立上りの天端より下に納まりません。高い側の底盤の上端から天端まで "+mm(room)+" なので、高さは"+
                (g.sill>0 && room-g.sill>1?"、下端 "+mm(g.sill)+" のままなら "+mm(room-g.sill)+" 未満、下端を 0 にすれば":std::string("、下端 0 で"))+" "+mm(room)+" 未満です");
          for (const auto& q : plan.passages)
            if (std::abs((q.x-p.x)*p.ay-(q.y-p.y)*p.ax)<thick && std::abs((q.x-p.x)*p.ax+(q.y-p.y)*p.ay)<(q.width+p.width)/2) { say("ほかの人通口と重なります。位置をずらします"); break; }
        }
        p.z0=floor+g.sill, p.z1=p.z0+g.height;
        row["high_z"]=floor, row["low_z"]=low, row["stem_top_z"]=top, row["z0"]=p.z0, row["z1"]=p.z1;
        row["left_zone"]=here.left+1, row["right_zone"]=here.right+1;  // 0: the usual underfloor
      }
    }
    if (!why.empty()) {
      if (!kept(g)) throw std::runtime_error(words+"は開けられません。"+why+"。");
      for (const char* key : {"high_z","low_z","stem_top_z","z0","z1","left_zone","right_zone"}) row.erase(key);
      row["status"]="off", row["why"]=why;
    } else {
      row["status"]="made", row["at"]={p.x,p.y}, row["along"]={p.ax,p.ay};
      plan.passages.push_back(p);
    }
    plan.stepRows.push_back(std::move(row));
  }
}
// The inputs' step 人通口 taken along with a place dug down whose side moved: before the plan is read. The place is the same room's
// (without a room: the same one of as many); the point goes square on the side that faces the same way, when it is on it still.
// {at (new), from}: what moved.
json followSteps(const json& previous, json& inputs) {
  json out=json::array();
  if (!previous.is_object() || !previous.contains("inputs") || !inputs.contains("passages") || !inputs["passages"].is_array()) return out;
  const json was=previous["inputs"].value("deep_zones",json::array()), now=inputs.value("deep_zones",json::array());
  if (!was.is_array() || !now.is_array() || was==now) return out;
  using P=std::array<double,2>;
  const auto loopOf=[](const json& zone){
    std::vector<P> p;
    if (zone.is_object() && zone.contains("outline") && zone["outline"].is_array())
      for (const auto& c : zone["outline"]) if (c.is_array() && c.size()==2 && c[0].is_number() && c[1].is_number()) p.push_back({c[0].get<double>(),c[1].get<double>()});
    double a=0; for (std::size_t i=0;i<p.size();++i) { const auto& q=p[(i+1)%p.size()]; a+=p[i][0]*q[1]-q[0]*p[i][1]; }
    if (a<0) std::reverse(p.begin(),p.end());
    return p;
  };
  struct On { double ux=0, uy=0, off=1e300; P at{}; };  // the side's direction, the point's distance from it, square on it
  const auto sidesBy=[&](const std::vector<P>& p,double x,double y){
    std::vector<On> r;
    for (std::size_t i=0;i<p.size();++i) {
      const P a=p[i], b=p[(i+1)%p.size()]; const double len=std::hypot(b[0]-a[0],b[1]-a[1]); if (len<1) continue;
      const double ux=(b[0]-a[0])/len, uy=(b[1]-a[1])/len, t=(x-a[0])*ux+(y-a[1])*uy;
      if (t<=0 || t>=len) continue;
      r.push_back({ux,uy,std::abs((x-a[0])*uy-(y-a[1])*ux),{a[0]+ux*t,a[1]+uy*t}});
    }
    return r;
  };
  for (auto& p : inputs["passages"]) {
    if (!p.is_object() || p.value("from",std::string())!="step" || !p.contains("at") || !p["at"].is_array() || p["at"].size()!=2) continue;
    const double x=p["at"][0].get<double>(), y=p["at"][1].get<double>();
    std::optional<P> to; bool still=false;
    for (std::size_t k=0;k<was.size() && !still;++k) {
      const std::string room=was[k].value("room",std::string());
      const json* same=nullptr;
      for (std::size_t j=0;j<now.size();++j) if (room.empty()?now.size()==was.size() && j==k:now[j].is_object() && now[j].value("room",std::string())==room) same=&now[j];
      if (!same) continue;
      for (const On& s : sidesBy(loopOf(was[k]),x,y)) {
        if (s.off>80) continue;  // (on the stem over this side)
        const On* best=nullptr; const auto moved=sidesBy(loopOf(*same),x,y);
        for (const On& n : moved) if (n.ux*s.ux+n.uy*s.uy>0.9999 && (!best || n.off<best->off)) best=&n;
        if (!best) continue;
        if (best->off<=s.off+1) { still=true; break; }
        if (!to) to=best->at;
      }
    }
    if (still || !to) continue;
    p["at"]={(*to)[0],(*to)[1]};
    out.push_back({{"at",p["at"]},{"from",{x,y}}});
  }
  return out;
}
// Lane found2: each 人通口 (given and added) against 申請・審査マニュアル 図3-35 注1)〜6) (FoundationRebar.h): the posts either side
// of it on the stem it cuts (centre spacing), the clear distance from a post's face to its nearer end, its bars.
void passageChecks(const Document& d, Sources& plan) {
  plan.passageChecks=json::array();
  if (plan.passages.empty() || plan.lines.empty()) return;
  const auto widthOf=[&](const Sill& l){ return plan.innerDiffers() && plan.innerRuns.count(l.id) ? plan.innerWidthOf() : plan.stemWidth; };
  const std::vector<StemColumn> columns=stemColumns(d,plan);
  const auto toSegment=[](double x,double y,const gp_Pnt& a,const gp_Pnt& b){
    const double dx=b.X()-a.X(), dy=b.Y()-a.Y(), l2=dx*dx+dy*dy;
    const double t=l2>0?std::clamp(((x-a.X())*dx+(y-a.Y())*dy)/l2,0.0,1.0):0.0;
    return std::hypot(x-(a.X()+t*dx),y-(a.Y()+t*dy));
  };
  const auto reinforcementAt=[&](double x,double y)->json {
    for (const char* key : {"passages"}) for (const auto& p : plan.inputs.value(key,json::array()))
      if (p.is_object() && p.contains("at") && std::abs(p["at"][0].get<double>()-x)<1 && std::abs(p["at"][1].get<double>()-y)<1 && p.contains("reinforcement")) return p["reinforcement"];
    for (const auto& p : plan.autoRows)
      if (p.contains("at") && std::abs(p["at"][0].get<double>()-x)<1 && std::abs(p["at"][1].get<double>()-y)<1 && p.contains("reinforcement")) return p["reinforcement"];
    return json();
  };
  for (const auto& p : plan.passages) {
    std::optional<double> span, near;
    for (const auto& line : plan.lines) {
      const gp_Vec u(line.a,line.b); const double len=u.Magnitude(); if (len<1) continue;
      const gp_Dir along(u);
      const double s=gp_Vec(line.a,gp_Pnt(p.x,p.y,line.a.Z())).Dot(gp_Vec(along));
      if (s<0 || s>len || toSegment(p.x,p.y,line.a,line.b)>widthOf(line)/2+1) continue;
      const PassageFit fit=passageFit(plan,columns,line,widthOf(line),s,p.width);
      span=fit.span; near=fit.near;
      break;
    }
    json passage={{"width",p.width}};
    if (const json rf=reinforcementAt(p.x,p.y); rf.is_object()) passage["reinforcement"]=rf;
    json row=doc::foundationPassageCheck(passage,span,near);
    row.erase("basis");
    row["at"]={std::round(p.x*10)/10,std::round(p.y*10)/10};
    row["width"]=p.width;
    if (span) row["span_mm"]=std::round(*span);
    if (near) row["near_mm"]=std::round(*near);
    if (p.step) {  // lane stepcrawl1: the guide's example is a stem with the same ground on both sides: not laid on this one
      row["items"]=json::array(); row.erase("fix"); row["status"]="undecided";
      row["items"].push_back({{"item","段差の壁"},{"status","undecided"},{"text","図3-35 は段差の無い立上りの例なので、当てはめていません。段差の壁（土を受ける壁）の開口の補強は、構造計算で決めます"}});
      row["step"]=true;
    }
    for (const auto& a : plan.autoRows)
      if (a.contains("why_here") && row["at"]==a["at"] && row["status"]!="ok") row["why_here"]=a["why_here"];
    plan.passageChecks.push_back(row);
  }
}
// --- Lane refbuild6 (docs/lanes/refbuild6.md): the foundation dug down under a floor let down -----------------------
// The parts made for the usual foundation have the dug places taken out of them, and each place gets parts of its own
// (attribute foundation_deep: its number), so what reads the usual foundation goes on reading the usual one:
// - the slab (or the footings and the 防湿コンクリート), the 根入れ部 and the 地中梁, `depth` lower;
// - foundation_step: the wall between the two heights (the stems round the place gone down) with the concrete that
//   thickens the underside of the upper slab / footings on a slope towards the lower one.
// Every face is flat; nothing is drawn twice (checked below).
Recipe cutBy(Recipe what, std::vector<Recipe> tools, BooleanKind kind=BooleanKind::Subtract) {
  if (tools.empty()) return what;
  BooleanFeature f; f.kind=kind; f.operands.push_back(operand(std::move(what)));
  for (auto& t : tools) f.operands.push_back(operand(std::move(t)));
  return Recipe{f,{}};
}
Recipe column(const std::vector<gp_Pnt>& loop, double z0, double z1) {
  std::vector<gp_Pnt> points; for (auto p : loop) { p.SetZ(z0); points.push_back(p); }
  Recipe r; r.base=PolygonProfile{points}; r.modifiers.push_back(ExtrudeOp{z1-z0}); return r;
}
double planArea(const std::vector<gp_Pnt>& p) {
  double a=0; for (std::size_t i=0;i<p.size();++i) { const auto& q=p[(i+1)%p.size()]; a+=p[i].X()*q.Y()-q.X()*p[i].Y(); }
  return a/2;
}
// A side of a dug place: a stretch of its outline, outside wall or not (at the house's own outline).
struct DeepSide { gp_Pnt a, b; double ux=0, uy=0, len=0; bool outer=false; };
std::vector<DeepSide> deepSides(const Sources& plan, const std::vector<gp_Pnt>& outline, const std::vector<gp_Pnt>& loop) {
  std::vector<DeepSide> out;
  for (std::size_t i=0;i<outline.size();++i) {
    const gp_Pnt a=outline[i], b=outline[(i+1)%outline.size()];
    const double len=a.Distance(b); if (len<1) continue;
    const double ux=(b.X()-a.X())/len, uy=(b.Y()-a.Y())/len;
    std::vector<double> stops{0.0,len};
    for (const auto& p : loop) {  // the house's outline leaves this line here
      const double t=(p.X()-a.X())*ux+(p.Y()-a.Y())*uy, off=-(p.X()-a.X())*uy+(p.Y()-a.Y())*ux;
      if (std::abs(off)<=plan.stemWidth/2+2 && t>plan.stemWidth && t<len-plan.stemWidth) stops.push_back(t);
    }
    std::sort(stops.begin(),stops.end());
    const std::size_t first=out.size();
    for (std::size_t k=0;k+1<stops.size();++k) {
      if (stops[k+1]-stops[k]<1) continue;
      const double m=(stops[k]+stops[k+1])/2, o=plan.stemWidth/2+1;
      const bool outer=!insideOutline(loop, a.X()+ux*m+uy*o, a.Y()+uy*m-ux*o);  // counter-clockwise: the outside is on the right
      if (out.size()>first && out.back().outer==outer) { out.back().b=gp_Pnt(a.X()+ux*stops[k+1],a.Y()+uy*stops[k+1],0); out.back().len+=stops[k+1]-stops[k]; continue; }
      out.push_back({gp_Pnt(a.X()+ux*stops[k],a.Y()+uy*stops[k],0),gp_Pnt(a.X()+ux*stops[k+1],a.Y()+uy*stops[k+1],0),ux,uy,stops[k+1]-stops[k],outer});
    }
  }
  return out;
}
// The outline with each side moved outwards by its own distance (inwards: negative). Two sides on one line with different
// distances: a jog between them. Empty when a side would vanish or turn round.
std::vector<gp_Pnt> moved(const std::vector<DeepSide>& sides, const std::function<double(const DeepSide&)>& by) {
  std::vector<gp_Pnt> out;
  const std::size_t n=sides.size();
  for (std::size_t i=0;i<n;++i) {
    const DeepSide &p=sides[(i+n-1)%n], &q=sides[i];
    const double dp=by(p), dq=by(q);
    const gp_Pnt a(p.b.X()+p.uy*dp,p.b.Y()-p.ux*dp,0), b(q.a.X()+q.uy*dq,q.a.Y()-q.ux*dq,0);
    const double cross=p.ux*q.uy-p.uy*q.ux;
    if (std::abs(cross)<1e-6) { out.push_back(a); if (a.Distance(b)>1e-6) out.push_back(b); continue; }
    const double t=((b.X()-a.X())*q.uy-(b.Y()-a.Y())*q.ux)/cross;
    out.emplace_back(a.X()+p.ux*t,a.Y()+p.uy*t,0);
  }
  return out;
}
bool sameTurns(const std::vector<gp_Pnt>& a, const std::vector<gp_Pnt>& b) {
  if (a.size()!=b.size() || a.size()<3) return false;
  for (std::size_t i=0;i<a.size();++i) {
    const gp_Vec u(a[i],a[(i+1)%a.size()]), v(b[i],b[(i+1)%b.size()]);
    if (u.Magnitude()<1e-6 || v.Magnitude()<1e-6 || u.Normalized().Dot(v.Normalized())<0.999) return false;
  }
  return true;
}
// The outline from z0 up to z1, `out` wider on every side at the top: flat faces sewn into one body.
Recipe pit(const std::vector<gp_Pnt>& foot, double out, double z0, double z1) {
  if (out<1e-6) return column(foot,z0,z1);
  std::vector<DeepSide> sides;
  for (std::size_t i=0;i<foot.size();++i) {
    const gp_Pnt a=foot[i], b=foot[(i+1)%foot.size()]; const double len=a.Distance(b);
    sides.push_back({a,b,(b.X()-a.X())/len,(b.Y()-a.Y())/len,len,false});
  }
  auto head=moved(sides,[&](const DeepSide&){return out;});
  need(sameTurns(foot,head),"斜めの打ち増しの幅が、掘り下げる範囲の形に対して広すぎます。幅（slope）を小さくします");
  std::vector<gp_Pnt> low=foot; for (auto& p : low) p.SetZ(z0); for (auto& p : head) p.SetZ(z1);
  SewnFeature body;
  const auto face=[&](std::vector<gp_Pnt> p) { Recipe r; r.base=PolygonProfile{std::move(p)}; body.faces.push_back(operand(std::move(r))); };
  face(std::vector<gp_Pnt>(low.rbegin(),low.rend())); face(head);
  for (std::size_t i=0;i<low.size();++i) { const std::size_t j=(i+1)%low.size(); face({low[i],low[j],head[j],head[i]}); }
  return Recipe{body,{}};
}
// Built, or nothing when there is nothing left of it (no other failure is hidden).
std::optional<Object> partOrNothing(const Document& d, const ObjectId& root, const std::string& kind, const std::string& name, Recipe recipe) {
  Object probe; probe.recipe=recipe;
  const auto built=rebuild(probe,d.regenContext());
  if (!built.ok()) { need(built.message().find("Boolean result is empty")!=std::string::npos, "掘り下げた所の形を作れません: "+built.message()); return std::nullopt; }
  if (geom::volume(probe.shape)<1.0) return std::nullopt;
  return part(d,root,kind,name,std::move(recipe));
}
double volumeOf(const Document& d, const ObjectId& root, const Recipe& recipe) {
  const auto made=partOrNothing(d,root,"foundation_step","",recipe);
  return made ? geom::volume(made->shape) : 0.0;
}
struct DeepMade { json rows=json::array(), warnings=json::array(), from=json::object(); std::map<std::size_t,double> holes; };  // holes: of the step's wall, by the passage (mm3)
DeepMade digDown(const Document& d, const Sources& plan, const ObjectId& root, std::vector<Object>& parts) {
  DeepMade out;
  const auto loop=outline(d,plan);
  // Lane digdetail1: what the bars and the earth are counted from (FoundationDeepWork.cpp).
  out.from={{"outline",json::array()},{"lines",json::array()}};
  for (const auto& p : loop) out.from["outline"].push_back({p.X(),p.Y()});
  for (const auto& l : plan.lines) out.from["lines"].push_back({l.a.X(),l.a.Y(),l.b.X(),l.b.Y()});
  const auto [outerRuns, innerRuns]=outerAndInner(plan,loop);
  const double base=stemBase(plan), thick=plan.mat?plan.slabThickness:plan.footHeight, under=base-thick;
  struct Zone { const Sources::DeepZone* z; std::vector<DeepSide> sides; std::vector<gp_Pnt> outside, inside, wide; double low=0; std::size_t no=0; bool inner=false; };
  std::vector<Zone> zones;
  for (std::size_t i=0;i<plan.deepZones.size();++i) {
    const auto& z=plan.deepZones[i];
    for (const auto& p : z.outline) {
      double off=1e300;
      for (std::size_t k=0;k<loop.size();++k) {
        const gp_Pnt a=loop[k], b=loop[(k+1)%loop.size()]; const gp_Vec ab(a,b); const double l2=ab.SquareMagnitude(); if (l2<1e-9) continue;
        off=std::min(off,p.Distance(a.Translated(ab*std::clamp(gp_Vec(a,p).Dot(ab)/l2,0.0,1.0))));
      }
      need(insideOutline(loop,p.X(),p.Y()) || off<=plan.stemWidth/2+2,"掘り下げる範囲が、基礎の外周の外へ出ています");
    }
    Zone zone; zone.z=&z; zone.low=base-z.depth; zone.no=i+1; zone.sides=deepSides(plan,z.outline,loop);
    const auto stem=[&](const DeepSide& s){ return (s.outer?plan.stemWidth:plan.innerWidthOf())/2; };
    zone.outside=moved(zone.sides,stem);
    zone.inside=moved(zone.sides,[&](const DeepSide& s){return -stem(s);});
    const auto wideOf=[&](const DeepSide& s){
      if (!plan.mat) return plan.footWidth/2;
      return s.outer ? (plan.edgeDepth>0?std::max(plan.edgeWidth/2,stem(s)):stem(s)) : (plan.innerDepth>0?std::max(plan.innerWidth/2,stem(s)):stem(s));
    };
    zone.wide=moved(zone.sides,wideOf);
    zone.inner=std::any_of(zone.sides.begin(),zone.sides.end(),[](const DeepSide& s){return !s.outer;});
    need(planArea(zone.inside)>0.04e6 && sameTurns(zone.outside,moved(zone.sides,[&](const DeepSide& s){return stem(s)+1e-3;})),"掘り下げる範囲が小さすぎるか細すぎます");
    for (const auto& f : plan.earthFloors) {
      std::vector<gp_Pnt> other=f.outline;
      Object a,b; a.recipe=column(zone.inside,0,100); b.recipe=column(other,0,100);
      need(rebuild(a,d.regenContext()).ok() && rebuild(b,d.regenContext()).ok(),"土間の範囲を読めません");
      need(overlapVolume(a.shape,b.shape)<=1e4,"掘り下げる範囲が土間と重なっています");
    }
    zones.push_back(std::move(zone));
  }
  // The deepest first: where two meet at one stem, the deeper one has it.
  std::stable_sort(zones.begin(),zones.end(),[](const Zone& a,const Zone& b){return a.low<b.low;});
  for (std::size_t i=0;i<zones.size();++i) for (std::size_t j=0;j<i;++j) {
    Object a,b; a.recipe=column(zones[i].inside,0,100); b.recipe=column(zones[j].inside,0,100);
    need(rebuild(a,d.regenContext()).ok() && rebuild(b,d.regenContext()).ok(),"掘り下げる範囲を読めません");
    need(overlapVolume(a.shape,b.shape)<=1e4,"掘り下げる範囲どうしが重なっています");
  }
  const double floorOfAll=zones.front().low-thick-std::max(plan.mat?plan.edgeDepth:0.0,plan.mat?plan.innerDepth:0.0)-100;
  const auto columnsOf=[&](const std::vector<gp_Pnt> Zone::* which, std::size_t count, double z0, double z1) {
    std::vector<Recipe> r; for (std::size_t k=0;k<count;++k) r.push_back(column(zones[k].*which,z0,z1)); return r;
  };
  // The usual parts, the dug places out of them.
  double before=0, after=0;
  std::vector<Object> kept, made;
  std::vector<Recipe> upperBands;  // what stands under the usual slab: the slope's concrete goes round it
  for (auto& p : parts) {
    const std::string kind=p.attributes.at("kind");
    if (kind=="foundation_stem") { kept.push_back(std::move(p)); continue; }
    const bool wide=kind=="foundation_edge_footing" || kind=="foundation_ground_beam" || kind=="foundation_footing";
    if (wide) before+=geom::volume(p.shape);
    auto rest=partOrNothing(d,root,kind,p.name,cutBy(p.recipe,columnsOf(wide?&Zone::wide:&Zone::outside,zones.size(),floorOfAll,plan.top+100)));
    if (!rest) continue;
    if (wide) { after+=geom::volume(rest->shape); upperBands.push_back(rest->recipe); }
    kept.push_back(std::move(*rest));
  }
  const auto deepPart=[&](const Zone& zone, const std::string& kind, const std::string& name, Recipe recipe)->const Object* {
    auto o=partOrNothing(d,root,kind,name,std::move(recipe)); if (!o) return nullptr;
    o->attributes[doc::kFoundationDeep]=std::to_string(zone.no);
    o->attributes[doc::kFoundationDeepDepth]=json(zone.z->depth).dump();
    if (!zone.z->room.empty()) o->attributes["foundation_deep_room"]=zone.z->room;
    made.push_back(std::move(*o)); return &made.back();
  };
  // The runs under the slab at another height: the 根入れ部 (outer) and the 地中梁 (inner); the footings of a strip.
  const auto edgeBand=[&](double top, double height){ return unionOf(outerRuns,plan.edgeWidth,top-height,height,plan.lines); };
  const auto beamBand=[&](double top, double height){ return unionOf(innerRuns,plan.innerWidth,top-height,height,plan.lines); };
  const bool withEdge=plan.mat && plan.edgeDepth>0 && !outerRuns.empty(), withBeam=plan.mat && plan.innerDepth>0 && !innerRuns.empty();
  std::vector<Recipe> lowBands;
  for (std::size_t i=0;i<zones.size();++i) {
    const Zone& zone=zones[i];
    const double low=zone.low, foot=low-thick;
    const std::string tail="（下げた床の下・計画）";
    if (plan.mat) {
      deepPart(zone,"foundation_slab","べた基礎 耐圧盤"+tail,cutBy(column(zone.outside,foot,low),columnsOf(&Zone::outside,i,floorOfAll,plan.top+100)));
      std::optional<Recipe> edge;
      if (withEdge) {
        edge=cutBy(cutBy(edgeBand(foot,plan.edgeDepth),{column(zone.wide,foot-plan.edgeDepth,foot)},BooleanKind::Intersect),columnsOf(&Zone::wide,i,floorOfAll,plan.top+100));
        if (const auto* o=deepPart(zone,"foundation_edge_footing","べた基礎 外周の根入れ部"+tail,*edge)) { after+=geom::volume(o->shape); lowBands.push_back(o->recipe); }
      }
      if (withBeam) {
        std::vector<Recipe> tools=columnsOf(&Zone::wide,i,floorOfAll,plan.top+100);
        if (withEdge) tools.push_back(edgeBand(foot,plan.edgeDepth));
        const Recipe beam=cutBy(cutBy(beamBand(foot,plan.innerDepth),{column(zone.wide,foot-plan.innerDepth,foot)},BooleanKind::Intersect),std::move(tools));
        if (const auto* o=deepPart(zone,"foundation_ground_beam","べた基礎 内部の地中梁"+tail,beam)) { after+=geom::volume(o->shape); lowBands.push_back(o->recipe); }
      }
    } else {
      const Recipe footing=cutBy(cutBy(unionOf(plan,plan.footWidth,foot,thick),{column(zone.wide,foot,low)},BooleanKind::Intersect),columnsOf(&Zone::wide,i,floorOfAll,plan.top+100));
      if (const auto* o=deepPart(zone,"foundation_footing","基礎底盤"+tail,footing)) { after+=geom::volume(o->shape); lowBands.push_back(o->recipe); }
    }
  }
  // The walls between the heights and the slopes.
  std::vector<Recipe> steps;
  for (std::size_t i=0;i<zones.size();++i) {
    const Zone& zone=zones[i];
    const double low=zone.low, foot=low-thick, depth=zone.z->depth, slope=zone.z->slope;
    std::vector<Recipe> bodies{cutBy(column(zone.outside,low,base),{column(zone.inside,low-1,base+1)})};
    const bool through=std::any_of(plan.lines.begin(),plan.lines.end(),[&](const Sill& l){  // a stem across the place goes down too
      for (int k=1;k<40;++k) { const double t=k/40.0; if (insideOutline(zone.inside,l.a.X()+(l.b.X()-l.a.X())*t,l.a.Y()+(l.b.Y()-l.a.Y())*t)) return true; }
      return false; });
    if (through || !plan.mat)
      bodies.push_back(cutBy(stemsOf(plan,low,depth,depth),{column(plan.mat?zone.outside:zone.wide,low,base)},BooleanKind::Intersect));
    std::vector<Recipe> slopes;
    if (plan.mat) {
      if (slope>0 || withBeam) slopes.push_back(cutBy(pit(zone.wide,slope,foot,under),{column(loop,foot,under)},BooleanKind::Intersect));
      if (slope>0 && withEdge) slopes.push_back(cutBy(cutBy(pit(zone.wide,slope,foot-plan.edgeDepth,under-plan.edgeDepth),{edgeBand(under-plan.edgeDepth,depth)},BooleanKind::Intersect),{column(zone.wide,floorOfAll,plan.top)}));
      if (slope>0 && withBeam) slopes.push_back(cutBy(cutBy(pit(zone.wide,slope,foot-plan.innerDepth,under-plan.innerDepth),{beamBand(under-plan.innerDepth,depth)},BooleanKind::Intersect),{column(zone.wide,floorOfAll,plan.top)}));
    } else if (slope>0) {
      slopes.push_back(cutBy(cutBy(pit(zone.wide,slope,foot,under),{unionOf(plan,plan.footWidth,foot,depth)},BooleanKind::Intersect),{column(zone.wide,floorOfAll,plan.top)}));
    }
    std::vector<Recipe> tools=upperBands;
    tools.insert(tools.end(),lowBands.begin(),lowBands.end());
    if (plan.mat) for (const auto& other : zones) tools.push_back(column(other.outside,other.low-thick,base+1));
    for (auto& s : slopes) if (Recipe rest=cutBy(std::move(s),tools); partOrNothing(d,root,doc::kFoundationStep,"",rest)) bodies.push_back(std::move(rest));
    Recipe whole=std::move(bodies.front()); bodies.erase(bodies.begin());
    whole=cutBy(std::move(whole),std::move(bodies),BooleanKind::Union);
    // Not again what a deeper place's wall, or a shallower one's own slab and wall, has here.
    std::vector<Recipe> taken=steps;
    if (plan.mat) for (std::size_t k=0;k<i;++k) taken.push_back(column(zones[k].outside,zones[k].low-thick,base+1));
    whole=cutBy(std::move(whole),std::move(taken));
    // Lane stepcrawl1: the 人通口 that go down into this wall (between two places dug down). `steps` keeps it whole: nothing fills the hole.
    std::vector<Recipe> holes;
    if (std::any_of(plan.passages.begin(),plan.passages.end(),[&](const Passage& p){ return p.step && p.z0<base-1e-6; }))
      if (const auto solid=partOrNothing(d,root,doc::kFoundationStep,"",whole))
        for (std::size_t k=0;k<plan.passages.size();++k) {
          const Passage& p=plan.passages[k]; if (!p.step || p.z0>=base-1e-6) continue;
          Object hole; hole.recipe=stepCutter(plan,p); const auto built=rebuild(hole,d.regenContext()); need(built.ok(),built.message());
          if (const double v=overlapVolume(solid->shape,hole.shape); v>1e3) { out.holes[k]+=v; holes.push_back(hole.recipe); }
        }
    if (deepPart(zone,doc::kFoundationStep,"基礎の段差（下げた床の周り・計画）",cutBy(whole,std::move(holes)))) steps.push_back(whole);
  }
  if (!plan.mat && plan.dampProof>0)
    for (std::size_t i=0;i<zones.size();++i) {
      const Zone& zone=zones[i];
      std::vector<Recipe> tools=steps; tools.push_back(stemsOf(plan,zone.low,plan.dampProof,plan.dampProof));
      deepPart(zone,"foundation_damp_proof","防湿コンクリート（土間・下げた床の下・計画）",cutBy(column(zone.inside,zone.low,zone.low+plan.dampProof),std::move(tools)));
    }
  // Nothing twice.
  for (std::size_t i=0;i<made.size();++i) {
    for (const auto& k : kept) need(overlapVolume(made[i].shape,k.shape)<=1e3,"掘り下げた所の部品が、ふだんの所の部品と重なります（"+made[i].name+"・"+k.name+"）");
    for (std::size_t j=0;j<i;++j) need(overlapVolume(made[i].shape,made[j].shape)<=1e3,"掘り下げた所の部品どうしが重なります（"+made[i].name+"・"+made[j].name+"）");
  }
  // What it takes to dig: the concrete's own shape under the usual ground works' height, no room for work or banks.
  double bands=after-before;
  for (std::size_t i=0;i<zones.size();++i) {
    const Zone& zone=zones[i];
    const double floor=volumeOf(d,root,cutBy(column(zone.outside,0,1000),columnsOf(&Zone::outside,i,-10,1010)))/1000;
    double outside=0, sloped=0, step=0;
    double lowest=zone.low-thick;  // lane refbuild6fix: the lowest of what was made here (根入れ部, 地中梁, the slope's end)
    for (const auto& o : made) {
      if (o.attributes.at(doc::kFoundationDeep)==std::to_string(zone.no)) lowest=std::min(lowest,geom::exactBounds(o.shape).CornerMin().Z());
      if (o.attributes.at(doc::kFoundationDeep)!=std::to_string(zone.no) || o.attributes.at("kind")!=doc::kFoundationStep) continue;
      step=geom::volume(o.shape);
      outside=volumeOf(d,root,cutBy(o.recipe,{column(zone.outside,floorOfAll,plan.top)}));
      for (TopExp_Explorer e(o.shape,TopAbs_FACE);e.More();e.Next()) {
        const auto face=TopoDS::Face(e.Current()); BRepAdaptor_Surface s(face); if (s.GetType()!=GeomAbs_Plane) continue;
        const double nz=std::abs(s.Plane().Axis().Direction().Z());
        if (nz>1e-3 && nz<0.999) sloped+=geom::area(face);
      }
    }
    double bare=0;  // sides with no sill over them
    for (const auto& s : zone.sides) for (double t=50;t<s.len;t+=100) {
      const gp_Pnt p(s.a.X()+s.ux*t,s.a.Y()+s.uy*t,0);
      bool on=false;
      for (const auto& l : plan.lines) {
        const gp_Pnt a(l.a.X(),l.a.Y(),0), b(l.b.X(),l.b.Y(),0); const gp_Vec ab(a,b); const double l2=ab.SquareMagnitude(); if (l2<1) continue;
        on=on || p.Distance(a.Translated(ab*std::clamp(gp_Vec(a,p).Dot(ab)/l2,0.0,1.0)))<=plan.stemWidth/2;
      }
      if (!on) bare+=100;
    }
    json corners=json::array(); for (const auto& p : zone.z->outline) corners.push_back({p.X(),p.Y()});
    const auto r3=[](double v){return std::round(v*1000)/1000;};
    json row={{"no",zone.no},{"room",zone.z->room},{"outline",corners},{"depth",zone.z->depth},{"slope",zone.z->slope},
              {"top_z",zone.low+(plan.mat?0:plan.dampProof)},{"base_z",zone.low},{"bottom_z",r3(lowest)},
              {"plan_area_m2",r3(floor/1e6)},{"slope_area_m2",r3(sloped/1e6)},{"step_m3",r3(step/1e9)},
              {"excavation_m3",r3((floor*zone.z->depth+outside+(i==0?bands:0))/1e9)}};
    row["inner_side"]=zone.inner;
    if (bare>0) { row["no_sill_mm"]=bare;
      out.warnings.push_back("掘り下げた範囲の周りに、上に土台の無い所が約 "+std::to_string(std::lround(bare))+" mm あります（段差の壁だけ作りました）。架構の土台と合っているか確かめます。"); }
    out.rows.push_back(row);
  }
  std::sort(out.rows.begin(),out.rows.end(),[](const json& a,const json& b){return a["no"]<b["no"];});
  out.warnings.push_back("掘り下げた所は計画形状です。段差の壁が受ける土の圧力、配筋・定着・打ち継ぎ、止水、斜めの打ち増しの幅、掘る時に隣の地盤がゆるむことは確認していません（未評価）。");
  int onIt=0;
  for (const auto& p : plan.passages) for (const auto& zone : zones) {
    if (p.step) break;  // lane stepcrawl1: its height is the step's own
    const bool in=insideOutline(zone.outside,p.x,p.y); onIt+=in; if (in) break;
  }
  if (onIt) out.warnings.push_back("掘り下げた所の周りの立上りに人通口が "+std::to_string(onIt)+" か所あります。穴は外側の底盤の高さなので、下げた床の横か上に出ないか確かめます。");
  if (std::none_of(plan.passages.begin(),plan.passages.end(),[](const Passage& p){ return p.step; }))
    out.warnings.push_back("下げた床の下へ入る人通口は、自動では足しません（穴の高さが下げた床と合わない）。段差の壁の人通口（passages の from: \"step\"。位置と寸法は人が決める）か、床下点検口など、入り方を決めます（要確認）。");
  std::vector<Object> all=std::move(kept); for (auto& o : made) all.push_back(std::move(o));
  parts=std::move(all);
  return out;
}
std::vector<Object> padObjects(const Document& d,const Sources& plan,const ObjectId& root,json& sourceTops) {
  std::vector<Object> out;std::map<std::string,std::size_t> positions;
  for(const auto& site:plan.sites) {
    const double top=plan.siteTop(site);sourceTops[site.id]=top;
    const auto position=point(gp_Pnt(site.center.X(),site.center.Y(),top)).dump();
    if(positions.count(position)) {
      auto& part=out.at(positions.at(position));auto refs=json::parse(part.attributes.at("source_ids"));refs.push_back(site.id);
      part.attributes["source_ids"]=refs.dump();continue;
    }
    Object o;o.id=generateObjectId();o.parent=root;o.layer="基礎・土台";o.name="束石・独立基礎（計画）";
    o.attributes={{"kind","foundation_pad"},{"material_class","rc"},{"foundation_owner",root},{"source_ids",json::array({site.id}).dump()}};
    geom::SketchPlane plane;plane.origin={site.center.X()-plan.padWidth/2,site.center.Y()-plan.padDepth/2,top-plan.padHeight};
    o.recipe.base=RectangleProfile{plane,plan.padWidth,plan.padDepth};o.recipe.modifiers.push_back(ExtrudeOp{plan.padHeight});
    const auto status=rebuild(o,d.regenContext());need(status.ok(),status.message());
    for(const auto& other:out) need(overlapVolume(o.shape,other.shape)<=.001,"束石どうしが重なります。対象・寸法を分けて計画します");
    for(const auto& other:d.objects()) {
      if(d.isAncestor(root,other.id)) continue;
      if(other.isContainer() || attr(other,d,"display_only")=="true") continue;
      const auto shape=d.worldShape(other);if(shape.IsNull() || !TopExp_Explorer(shape,TopAbs_SOLID).More()) continue;
      need(overlapVolume(o.shape,shape)<=.001,"既存の形状と束石が重なります: "+other.name+"。支持先一覧で未検出の部材を選びます");
    }
    positions[position]=out.size();out.push_back(std::move(o));
  }
  return out;
}
// --- Piles (基礎ぐい), lane pile1 (docs/lanes/pile1.md) --------------------------
// The concrete a pile stands under: these kinds of a plan (the 土間, its fill and the 防湿コンクリート are not).
bool concreteKind(const std::string& kind) {
  return kind=="foundation_stem" || kind=="foundation_footing" || kind=="foundation_slab" || kind=="foundation_edge_footing" ||
         kind=="foundation_ground_beam" || kind=="foundation_pad" || kind==doc::kFoundationStep ||  // lane refbuild6
         kind=="foundation_post_footing" || kind=="foundation_terrace";  // lane porch2
}
using Concrete = std::vector<std::pair<std::string, TopoDS_Shape>>;  // kind, world shape
// What is over a plan point: the kinds a vertical line through it meets and the lowest point it meets (the head).
struct Over { double bottom=0; json kinds=json::array(); bool found=false; };
Over overPoint(const Concrete& concrete, double x, double y) {
  Over out; double bottom=1e300;
  for (const auto& [kind, shape] : concrete) {
    IntCurvesFace_ShapeIntersector cut; cut.Load(shape, 1e-6);
    cut.Perform(gp_Lin(gp_Pnt(x,y,0), gp::DZ()), -1e9, 1e9);
    if (!cut.IsDone() || cut.NbPnt()==0) continue;
    bool seen=false; for (const auto& k : out.kinds) seen=seen || k==kind;
    if (!seen) out.kinds.push_back(kind);
    for (int i=1;i<=cut.NbPnt();++i) bottom=std::min(bottom, cut.Pnt(i).Z());
  }
  if (bottom<1e299) { out.bottom=std::round(bottom*1e6)/1e6; out.found=true; }
  return out;
}
double lowestOf(const Concrete& concrete) {
  double lowest=1e300;
  for (const auto& [kind, shape] : concrete) { (void)kind; const auto b=geom::exactBounds(shape); if (!b.IsVoid()) lowest=std::min(lowest,b.CornerMin().Z()); }
  return lowest<1e299 ? std::round(lowest*1e6)/1e6 : 0.0;
}
// One pile as the inputs give it: its place and length (its own, or the spec's; 0 = 未入力).
struct PileAt { double x=0, y=0, length=0; };
std::vector<PileAt> pilesAt(const json& piles) {
  std::vector<PileAt> out;
  if (!piles.is_object()) return out;
  const json spec=piles.value("spec",json::object());
  const double common=spec.contains("length") ? spec["length"].get<double>() : 0.0;
  for (const auto& p : piles.value("at",json::array())) {
    const json& point=p.is_object() ? p.at("at") : p;
    out.push_back({point[0].get<double>(), point[1].get<double>(), p.is_object() && p.contains("length") ? p["length"].get<double>() : common});
  }
  return out;
}
Recipe cylinder(double x, double y, double z0, double radius, double height) {
  geom::SketchPlane plane; plane.origin=gp_Pnt(x,y,z0); plane.normal=gp::DZ(); plane.xDir=gp::DX();
  Recipe r; r.base=CircleProfile{plane, radius}; r.modifiers.push_back(ExtrudeOp{height}); return r;
}
// The piles' parts (kind foundation_pile): a pipe (hollow when its wall is given) from its top down its length, with a
// wing (a disc) at its tip when the wing's diameter and thickness are given. A pile without a diameter or a length gets
// no shape (it stays in the inputs: never a guessed size). `strict[i]`: a pile not under the concrete is refused (a
// pile just put or moved); otherwise it is kept, under the lowest concrete, and told (the foundation changed after).
std::vector<Object> pileObjects(const Document& d, const json& piles, const ObjectId& root, const Concrete& concrete,
                                const gp_Trsf& toLocal, const std::vector<bool>& strict, json& warnings) {
  std::vector<Object> out;
  if (!piles.is_object()) return out;
  const json spec=piles.value("spec",json::object());
  const auto num=[&](const char* key){ return spec.contains(key) ? spec[key].get<double>() : 0.0; };
  const double d0=num("pipe_d"), t=num("pipe_t"), wd=num("wing_d"), wt=num("wing_t"), embed=num("embed_mm");
  const auto list=pilesAt(piles);
  int off=0, shapeless=0;
  for (std::size_t i=0;i<list.size();++i) {
    const auto& p=list[i]; const std::string n="P"+std::to_string(i+1);
    const Over over=overPoint(concrete,p.x,p.y);
    if (!over.found) {
      need(!(i<strict.size() && strict[i]), "杭 "+n+" の位置（"+std::to_string(std::lround(p.x))+", "+std::to_string(std::lround(p.y))+
                                             "）の上に基礎のコンクリートがありません。基礎の下に置きます");
      ++off;
    }
    if (d0<=0 || p.length<=0) { ++shapeless; continue; }
    need(p.length>embed+1, "杭 "+n+" の長さが杭頭の埋込み長さより短くなっています");
    const double head=over.found ? over.bottom : lowestOf(concrete), top=head+embed, tip=top-p.length;
    Recipe pipe=cylinder(p.x,p.y,tip,d0/2,p.length);
    if (t>0) {
      BooleanFeature hollow; hollow.kind=BooleanKind::Subtract;
      hollow.operands.push_back(operand(std::move(pipe)));
      hollow.operands.push_back(operand(cylinder(p.x,p.y,tip-1,d0/2-t,p.length+2)));
      pipe=Recipe{hollow,{}};
    }
    if (wd>0 && wt>0) {
      need(wt<p.length, "羽根の厚さが杭の長さ以上です");
      BooleanFeature joined; joined.kind=BooleanKind::Union;
      joined.operands.push_back(operand(std::move(pipe)));
      joined.operands.push_back(operand(cylinder(p.x,p.y,tip,wd/2,wt)));
      pipe=Recipe{joined,{}};
    }
    Object o; o.id=generateObjectId(); o.parent=root; o.layer="基礎・土台"; o.name="杭 "+n+"（計画）";
    o.attributes={{"kind","foundation_pile"},{"material_class","steel"},{"foundation_owner",root},{"pile_no",n},
                  {"pile_length",json(p.length).dump()},{"pile_head_z",json(head).dump()},{"pile_top_z",json(top).dump()}};
    o.recipe=std::move(pipe); o.transform=toLocal;
    const auto built=rebuild(o,d.regenContext()); need(built.ok(),built.message());
    out.push_back(std::move(o));
  }
  if (off) warnings.push_back("基礎のコンクリートの下に無い杭が "+std::to_string(off)+" 本あります（基礎を作り直した後）。"
                              "一番低いコンクリートの下面に杭頭を置いています。杭の位置を直します（set_foundation_piles）。");
  if (shapeless) warnings.push_back("鋼管の径か杭の長さが未入力の杭 "+std::to_string(shapeless)+" 本は、位置だけを持ち形を作っていません（推測の寸法で描きません）。");
  return out;
}
Concrete concreteOf(const Document& d, const std::vector<Object>& parts) {
  Concrete out;
  for (const auto& part : parts) if (concreteKind(part.attributes.at("kind"))) out.push_back({part.attributes.at("kind"), part.shape});
  return out;
}
Concrete concreteOf(const Document& d, const Object& root) {
  Concrete out;
  for (const auto& id : d.subtree(root.id)) {
    const auto* o=d.find(id); if (!o || o->id==root.id) continue;
    const auto kind=o->attributes.find("kind");
    if (kind!=o->attributes.end() && concreteKind(kind->second)) out.push_back({kind->second, d.worldShape(*o)});
  }
  return out;
}
const std::vector<std::string> kPileWarnings={
  "杭は入力の位置と寸法で描いた計画の形です。支持力・支持層・杭頭の接合・打込み時の外力は照合していません（未評価）。値は入力と出典のまま、推測で埋めていません。"};
// The piles' line of a plan's report: count (as given), shaped, lengths.
json pileSummary(const json& inputs, const json& ids) {
  const json piles=inputs.value("piles",json());
  if (!piles.is_object()) return nullptr;
  double total=0; int unknown=0;
  const auto list=pilesAt(piles);
  for (const auto& p : list) { if (p.length>0) total+=p.length; else ++unknown; }
  json r={{"count",list.size()},{"shaped",ids.size()},{"ids",ids},{"total_length_mm",total},{"length_unknown",unknown}};
  const json spec=piles.value("spec",json::object());
  r["count_spec"]=spec.contains("count_spec") ? spec["count_spec"] : json();
  return r;
}
// Lane bugfix1 (review 1): a plan's inputs without the added passages a plan saved before kept among them ("auto": true;
// made again from the stems each time): the inputs as the person gave them.
json withoutAddedPassages(json inputs) {
  if (!inputs.is_object() || !inputs.contains("passages") || !inputs["passages"].is_array()) return inputs;
  json given=json::array(); bool dropped=false;
  for (const auto& p : inputs["passages"]) { if (p.is_object() && p.value("auto",false)) dropped=true; else given.push_back(p); }
  if (dropped && given.empty()) inputs.erase("passages"); else inputs["passages"]=given;
  return inputs;
}
// Lane sameid1: a plan made from sills picked one by one: the sills of the same frame that it does not take, and which frame.
// std::nullopt: not such a plan, or its sills are not all of one frame.
struct SillsBeside { ObjectId frame; std::vector<ObjectId> ids; };
std::optional<SillsBeside> sillsBeside(const Document& d, const json& in) {
  if (!in.contains("sources") || !in["sources"].is_array() || in["sources"].empty() || in.value("type",std::string("strip"))=="pads") return std::nullopt;
  std::set<ObjectId> picked; SillsBeside out;
  for (const auto& s : in["sources"]) {
    if (!s.is_string()) return std::nullopt;
    const auto frame=construction::frameRootOf(d,s.get<std::string>());
    if (frame.empty() || (!out.frame.empty() && out.frame!=frame)) return std::nullopt;
    out.frame=frame; picked.insert(s.get<std::string>());
  }
  for (const auto& id : d.subtree(out.frame)) {
    const auto* o=d.find(id);
    if (o && attr(*o,d,"kind")=="sill" && attr(*o,d,"display_only")!="true" && !picked.count(id)) out.ids.push_back(id);
  }
  return out;
}
// Of those the ones that were not there when the plan was made (its record sills_beside) and that no other plan takes; a plan
// of an earlier version kept none.
std::vector<ObjectId> sillsAdded(const Document& d, const ObjectId& own, const json& manifest) {
  std::vector<ObjectId> out;
  if (!manifest.contains("sills_beside") || !manifest["sills_beside"].is_array()) return out;
  std::set<ObjectId> known;
  for (const auto& id : manifest["sills_beside"]) if (id.is_string()) known.insert(id.get<std::string>());
  const auto now=sillsBeside(d,manifest.at("inputs"));
  if (!now) return out;
  for (const auto& id : now->ids) if (!known.count(id)) out.push_back(id);
  if (out.empty()) return out;
  std::set<ObjectId> taken;
  for (const auto& other : d.objects()) {
    const auto stored=other.attributes.find(kManifest);
    if (other.id==own || stored==other.attributes.end()) continue;
    const json plan=json::parse(stored->second,nullptr,false);
    if (!plan.is_object() || !plan.contains("inputs") || plan["inputs"].value("type",std::string("strip"))=="pads") continue;
    if (plan["inputs"].contains("frame") && plan["inputs"]["frame"]==now->frame) return {};  // the whole frame's: it says so itself
    if (plan["inputs"].contains("sources") && plan["inputs"]["sources"].is_array())
      for (const auto& id : plan["inputs"]["sources"]) if (id.is_string()) taken.insert(id.get<std::string>());
  }
  out.erase(std::remove_if(out.begin(),out.end(),[&](const ObjectId& id){return taken.count(id)>0;}),out.end());
  return out;
}
json report(const Document& d, const Object& root) {
  const auto manifest=json::parse(root.attributes.at(kManifest));
  json result={{"foundation",root.id},{"name",root.name},{"inputs",withoutAddedPassages(manifest.at("inputs"))},
               {"status","current"},{"reasons",json::array()},{"sources",json::array()},
               {"quantities",json::object()}, {"verified",false},
               {"unassessed",{"地盤・支持力・沈下","基礎断面の構造計算","配筋・かぶり・定着","耐力壁と柱の荷重伝達","凍結深度・地形","人通口・配管・換気"}}};
  if (const json added=doc::foundationPassageRows(manifest,true); !added.empty()) result["auto_passages"]=added;  // lane bugfix1
  if (manifest.contains("passage_checks")) result["passage_checks"]=doc::foundationPassageChecks(d,root);  // lane found2: 審査マニュアル 図3-35 (a guide, not a law)
  const bool mat=manifest.at("inputs").value("type",std::string("strip"))=="mat";
  if (mat) result["unassessed"]={"地盤・支持力・沈下","耐圧盤・立上りの構造計算","配筋・かぶり・定着","耐力壁と柱の荷重伝達",
                                  "地盤面からの根入れ深さ・凍結深度・地形","防湿・断熱・床下換気","人通口の補強・床下の点検経路","配管の貫通"};
  // Lane rebarloft: with rebar given, it is compared with the notice (FoundationRebar.cpp): what is left unassessed.
  if (manifest.at("inputs").contains("rebar"))
    for (auto& u : result["unassessed"])
      if (u=="配筋・かぶり・定着") u="配筋の構造計算・継手と定着の位置（配筋は告示1347号の数値と比べるだけ）";
  if (manifest.contains("deep_zones")) {  // lane refbuild6
    result["deep_zones"]=manifest["deep_zones"];
    result["deep_work"]=doc::deepWorkJson(d,root.id);  // lane digdetail1
    result["unassessed"].push_back("掘り下げた所の段差の壁が受ける土の圧力・配筋・定着・打ち継ぎ・止水");
  }
  if (manifest.contains("step_passages")) result["step_passages"]=doc::stepPassagesJson(d,root.id);  // lane stepcrawl1: also when no place is dug any more
  if (modified(root,d,manifest)) { result["status"]="modified"; result["reasons"].push_back("基礎の形状・配置・構成が手編集されています"); }
  try {
    Sources source(d,manifest.at("inputs"));
    if (source.signature!=manifest.at("source_signature")) {
      if (result["status"]=="current") result["status"]="needs_regeneration";
      result["reasons"].push_back("参照土台が変更されています。基礎を作り直します");
    }
    if (const auto added=sillsAdded(d,root.id,manifest); !added.empty()) {  // lane sameid1
      if (result["status"]=="current") result["status"]="needs_regeneration";
      result["added_sills"]=added;
      result["reasons"].push_back("選びに入っていない土台が "+std::to_string(added.size())+" 本増えました（下に基礎がありません）。土台を足して基礎を作り直します"
                                  "（足さない時は、同じ選びのまま作り直すと、この知らせは消えます）");
    }
    // Lane porch2: the porches' posts and floors the outdoor footings were made from.
    if (source.outdoorSignature!=manifest.value("outdoor_signature",std::string())) {
      if (result["status"]=="current") result["status"]="needs_regeneration";
      result["reasons"].push_back("ポーチ・スロープの柱・床が変わりました（独立柱の基礎・テラス基礎）。基礎を作り直します");
    }
    if (manifest.contains("outdoor")) result["outdoor"]=manifest["outdoor"];
    for (const auto& line : source.rows) {
      auto row=line; row.erase("stamp");
      double plannedTop=source.pads?manifest.at("source_tops").at(line["id"].get<std::string>()).get<double>():manifest.at("top_z").get<double>();
      if (manifest.contains("inner_runs") && manifest.contains("inner_top_z"))  // lane porch2: an interior run at its own height
        for (const auto& id : manifest["inner_runs"]) if (id==line["id"]) plannedTop=manifest["inner_top_z"].get<double>();
      const double gap=line[source.pads?"base_z":"sill_bottom_z"].get<double>()-plannedTop;
      row["planned_top_z"]=plannedTop;
      row["packing_gap_mm"]=gap;
      row["packing_gap_matches"] = result["status"]=="current" ? json(std::abs(gap-source.packing)<=1) : json();
      if (manifest.contains("inner_runs")) for (const auto& id : manifest["inner_runs"]) if (id==line["id"]) row["inner"]=true;  // lane porch2
      result["sources"].push_back(row);
    }
  } catch (const std::exception& e) { result["status"]="source_missing_or_unsupported"; result["reasons"].push_back(e.what()); }
  double total=0; bool complete=true; json pileIds=json::array();
  for (const auto& [id, stamp] : manifest.at("parts").items()) {
    (void)stamp;
    const auto* part=d.find(id); if (!part) { complete=false; continue; }
    const auto shape=d.worldShape(*part);
    const double volume=geom::volume(shape)/1e9;
    int solids=0; for (TopExp_Explorer s(shape,TopAbs_SOLID);s.More();s.Next()) ++solids;
    const std::string role=manifest.at("roles").at(id);
    if(role=="foundation_pile") { pileIds.push_back(id); continue; }  // lane pile1: steel, counted apart
    auto& q=result["quantities"][role];if(q.is_null()) q={{"volume_m3",0.0},{"solids",0},{"ids",json::array()}};
    q["volume_m3"]=q["volume_m3"].get<double>()+volume;q["solids"]=q["solids"].get<int>()+solids;q["ids"].push_back(id);
    if(q["ids"].size()==1) q["id"]=id;else q.erase("id");
    if(role!="foundation_earth_fill") total+=volume;  // lane doma: the fill is no concrete
  }
  result["known_parts_volume_m3"]=total;
  if (const json piles=pileSummary(manifest.at("inputs"),pileIds); !piles.is_null()) {
    result["piles"]=piles;
    result["unassessed"].push_back("杭の支持力・支持層・杭頭の接合・打込み時の外力（foundation_piles の照合の行）");
  }
  result["generated_parts_volume_m3"]=complete?json(total):json();
  result["top_z"]=manifest.at("top_z");
  result["notice"]=mat?"指定した土台の下の立上りと、その外周の内側の耐圧盤の計画です。地盤・構造・配筋・防湿・換気等は別途確認します。数量は生成部材のみです。":
                       "指定部材下の基礎計画です。対象外の支持先・べた基礎・地盤・構造・配筋等は別途確認します。数量は生成部材のみです。";
  return result;
}
}

namespace sbr::construction {
Result<std::string> checkFoundation(const doc::Document& document, const std::string& options) {
  try {
    const auto opt=json::parse(options); allowed(opt,{"foundation"});
    json plans=json::array();
    const std::string id=opt.value("foundation",std::string());
    if (!id.empty()) need(document.find(id) && document.find(id)->attributes.count(kManifest),"基礎計画がありません");
    for (const auto& root : document.objects())
      if (root.attributes.count(kManifest) && (id.empty() || id==root.id)) plans.push_back(report(document,root));
    return json{{"version","foundation-plan-1"},{"sequence",document.sequence()},{"plans",plans}}.dump();
  } catch (const Standard_Failure& e) { return Result<std::string>::failure(kernelMessage(e)); }
    catch (const std::exception& e) { return Result<std::string>::failure(e.what()); }
}

namespace {
// docs/lanes/smallfix4.md: one foundation plan's entry for foundationsOnFrame / foundationsNow.
json frameFoundationEntry(const doc::Document& d, const doc::Object& root, const std::string& by) {
  const auto manifest=json::parse(root.attributes.at(kManifest));
  const json& in=manifest.at("inputs");
  const std::string type=in.value("type",std::string("strip"));
  json r=report(d,root);
  json e={{"foundation",root.id},{"name",root.name},{"type",type},{"by",by},{"status",r.value("status",std::string())},
          {"regenerable",false},{"args",nullptr}};
  if (by=="frame" && type!="pads") {
    if (r.value("status",std::string())=="modified")
      e["why"]="基礎が手で直されています。作り直すと手の直しが消えるので、基礎の画面（布基礎計画）で確かめてから作り直します";
    else { e["regenerable"]=true; e["args"]={{"replace",root.id}}; }
  } else if (by=="sources") {
    e["why"]="土台を 1 本ずつ選んで作った基礎です。架構を作り直すと土台が別の物になる事があるので、基礎の画面で土台を選び直して作り直します";
    if (r.contains("added_sills")) {  // lane sameid1
      json sources=in.at("sources"); for (const auto& id : r["added_sills"]) sources.push_back(id);
      e["added_sills"]=r["added_sills"];
      e["why"]="選びに入っていない土台が "+std::to_string(r["added_sills"].size())+" 本増えました（下に基礎がありません）。土台を足して作り直します（add_args）";
      e["add_args"]={{"replace",root.id},{"inputs",{{"sources",sources}}}};
    }
  } else {
    e["why"]="床束・柱を選んで作った束石です。架構を作り直すと床束・柱が別の物になるので、基礎の画面で選び直して作り直します";
  }
  return e;
}
}  // namespace

std::vector<FoundationSillsAdded> foundationSillsAdded(const doc::Document& document) {
  std::vector<FoundationSillsAdded> out;
  for (const auto& root : document.objects()) {
    const auto stored=root.attributes.find(kManifest);
    if (stored==root.attributes.end() || stored->second.find("\"sills_beside\"")==std::string::npos) continue;
    try {
      const auto manifest=json::parse(stored->second);
      auto added=sillsAdded(document,root.id,manifest);
      if (added.empty()) continue;
      json sources=manifest.at("inputs").at("sources"); for (const auto& id : added) sources.push_back(id);
      out.push_back({root.id,root.name,std::move(added),json{{"replace",root.id},{"inputs",{{"sources",sources}}}}.dump()});
    } catch (const std::exception&) {}
  }
  return out;
}

std::string foundationsOnFrame(const doc::Document& document, const std::string& frame) {
  json out=json::array();
  if (frame.empty() || !document.find(frame)) return out.dump();
  const auto inside=document.subtree(frame);
  const std::set<doc::ObjectId> members(inside.begin(),inside.end());
  for (const auto& root : document.objects()) {
    if (!root.attributes.count(kManifest)) continue;
    try {
      const auto manifest=json::parse(root.attributes.at(kManifest));
      const json& in=manifest.at("inputs");
      std::string by;
      if (in.contains("frame") && in.at("frame").is_string() && in.at("frame").get<std::string>()==frame) by="frame";
      else if (in.contains("sources") && in.at("sources").is_array() && !in.at("sources").empty()) {
        bool all=true;
        for (const auto& id : in.at("sources")) all=all && id.is_string() && members.count(id.get<std::string>());
        if (all) by=in.value("type",std::string("strip"))=="pads"?"pads":"sources";
      }
      if (!by.empty()) out.push_back(frameFoundationEntry(document,root,by));
    } catch (const std::exception&) {}
  }
  return out.dump();
}

std::string foundationsNow(const doc::Document& document, const std::string& before) {
  json out=json::array();
  for (const auto& b : json::parse(before)) {
    const auto* root=document.find(b.value("foundation",std::string()));
    if (!root || !root->attributes.count(kManifest)) continue;
    try { out.push_back(frameFoundationEntry(document,*root,b.value("by",std::string()))); } catch (const std::exception&) {}
  }
  return out.dump();
}
}

namespace sbr::doc {
json foundationPassageChecks(const Document& d, const Object& root) {
  const auto stored=root.attributes.find(kManifest);
  if (stored==root.attributes.end()) return json();
  return json::parse(d.keptButDevices<std::string>("foundation_passage_checks|"+root.id,[&]()->std::string {
    const json manifest=json::parse(stored->second,nullptr,false);
    if (!manifest.is_object() || !manifest.contains("passage_checks") || !manifest.contains("inputs")) return "null";
    json rows=manifest["passage_checks"];
    std::vector<std::size_t> asked;  // (a step's says the guide is not for it: that stays)
    std::string why;
    try {
      Sources plan(d,manifest["inputs"]);
      if (manifest.contains("inner_runs")) plan.innerRuns=manifest["inner_runs"].get<std::set<ObjectId>>();
      plan.autoRows=manifest.value("auto_passages",json::array());
      plan.passages.clear();
      for (std::size_t i=0;i<rows.size();++i) {
        if (rows[i].value("step",false)) continue;
        Passage p; p.x=rows[i].at("at").at(0).get<double>(), p.y=rows[i].at("at").at(1).get<double>(), p.width=rows[i].value("width",600.0);
        plan.passages.push_back(p), asked.push_back(i);
      }
      passageChecks(d,plan);
      if (plan.passageChecks.size()==asked.size())
        for (std::size_t k=0;k<asked.size();++k) rows[asked[k]]=plan.passageChecks[k];
      else if (!asked.empty()) why="土台が読めない";
    } catch (const std::exception& e) {
      why=e.what();
    } catch (const Standard_Failure& e) {
      why=sbr::kernelMessage(e);
    }
    if (!why.empty())
      for (json& row : rows) {
        if (row.value("step",false)) continue;
        for (const char* key : {"fix","span_mm","near_mm","why_here"}) row.erase(key);
        row["status"]="undecided";
        row["items"]=json::array({{{"item","柱"},{"status","undecided"},{"text","今の柱と照らせません（"+why+"）。基礎を作り直すと判定します"}}});
      }
    return rows.dump(-1,' ',false,json::error_handler_t::replace);
  }));
}
bool foundationChangedByHand(const Document& document, const Object& root) {
  const auto kept=root.attributes.find(kManifest);
  if(kept==root.attributes.end()) return false;
  const json manifest=json::parse(kept->second,nullptr,false);
  return !manifest.is_object() || !manifest.contains("root_stamp") || !manifest.contains("parts") || modified(root,document,manifest);
}
Result<std::string> Modeler::generateFoundation(const std::string& text) {
  try {
    const auto args=json::parse(text);
    allowed(args,{"inputs","replace","on_modified","expected_revision","preview","name"});
    if (args.contains("expected_revision")) need(args["expected_revision"]==history_.revision(),"モデルが変わりました。再プレビューします");
    const std::string replace=args.value("replace",std::string());
    const Object* old=replace.empty()?nullptr:document_.find(replace);
    json previous=json::object();
    if (!replace.empty()) {
      need(old && old->isContainer() && old->attributes.count(kManifest),"置換する基礎計画がありません");
      previous=json::parse(old->attributes.at(kManifest));
      need(!modified(*old,document_,previous) || args.value("on_modified",std::string("ask"))=="replace",
           "requires_decision: 手編集された基礎です。保持するか、on_modified:replaceを明示します");
    }
    need(!args.contains("on_modified") || args["on_modified"]=="ask" || args["on_modified"]=="replace","on_modifiedはask/replaceです");
    json inputs=previous.empty()?json::object():previous.at("inputs");
    if (args.contains("inputs")) inputs.merge_patch(args["inputs"]);
    // Lane stepcrawl1: the 人通口 in the walls of the steps go along with the places dug down (not those given now).
    const json followed=args.contains("inputs") && args["inputs"].is_object() && args["inputs"].contains("passages")?json::array():followSteps(previous,inputs);
    Sources plan(document_,inputs);
    if(old) need(plan.type==previous.at("inputs").value("type",std::string("strip")),"基礎種別は置換で変更できません。新規計画を作ります");
    if(old) for(const auto& line:plan.lines)
      need(!document_.isAncestor(old->id,line.id),"置換対象の基礎内にある土台は参照できません。先に外へ移します");
    if(!plan.pads) {  // lane floorfound (D-13): every underfloor compartment reached through 人通口
      // (lane bugfix1: before the plans already there are compared: the added ones are part of what is compared)
      std::optional<std::vector<gp_Pnt>> loop;
      try { loop=outline(document_,plan); } catch(const std::exception&) {}
      stepPassagesOf(plan,loop?*loop:std::vector<gp_Pnt>(),[&](const StepGiven& g){  // lane stepcrawl1: had before, or moved along with its place
        const auto same=[&](const json& p,double x,double y){ return p.is_object() && p.value("from",std::string())=="step" && p.value("width",0.0)==g.width && p.value("height",0.0)==g.height &&
                                               p.value("sill",0.0)==g.sill && std::abs(p["at"][0].get<double>()-x)<1 && std::abs(p["at"][1].get<double>()-y)<1; };
        if(previous.empty()) return false;
        for(const auto& p:previous.at("inputs").value("passages",json::array())) {
          if(same(p,g.x,g.y)) return true;
          for(const auto& f:followed) if(std::abs(f["at"][0].get<double>()-g.x)<1 && std::abs(f["at"][1].get<double>()-g.y)<1 && same(p,f["from"][0],f["from"][1])) return true;
        }
        return false;
      });
      if(loop) autoPassages(document_,plan,*loop);
      passageChecks(document_,plan);  // lane found2
    }
    if (replace.empty()) for (const auto& candidate:document_.objects()) {
      const auto stored=candidate.attributes.find(kManifest); if(stored==candidate.attributes.end()) continue;
      const auto existing=json::parse(stored->second);
      if(existing.at("source_key")!=plan.key && existing.at("source_signature")!=plan.signature) continue;
      if(existing.at("source_signature")==plan.signature && withoutAddedPassages(existing.at("inputs"))==plan.inputs &&
         doc::foundationPassageRows(existing,true)==plan.autoRows && !modified(candidate,document_,existing)) {
        auto r=report(document_,candidate); r["unchanged"]=true; return r.dump();
      }
      const auto existingType=existing.at("inputs").value("type",std::string("strip"));
      if(existingType!=plan.type)
        throw std::runtime_error("requires_decision: 同じ土台に別の種別の基礎計画があります。使わない方を削除してから作ります: "+candidate.id);
      throw std::runtime_error("requires_decision: 同じ土台の基礎計画があります。replaceで作り直します: "+candidate.id);
    }
    if(old) for(const auto& site:plan.sites) need(!document_.isAncestor(old->id,site.id),"基礎内の床束・柱は置換前に外へ移します");
    Object root; root.id=old?old->id:generateObjectId();
    root.name=args.value("name",old?old->name:std::string(plan.pads?"束石・独立基礎計画":plan.mat?"べた基礎計画":"布基礎計画"));
    root.recipe.base=GroupNode{}; root.layer="基礎・土台"; root.attributes["kind"]="foundation_plan";
    json sourceTops=json::object();std::vector<Object> parts;
    if(plan.pads) parts=padObjects(document_,plan,root.id,sourceTops);
    else if(plan.mat) {
      const auto loop=outline(document_,plan);
      // lane porch2; lane drawreview6: a run that is outer for a part of it has the outer stems' width and height
      for(const auto& line:plan.lines) plan.innerRuns.insert(line.id);
      for(const auto& line:outerAndInner(plan,loop).first) plan.innerRuns.erase(line.id);
      parts.push_back(matStems(document_,plan,root.id,&loop));parts.push_back(slab(document_,plan,root.id,loop));
      if(auto edge=edges(document_,plan,root.id,loop)) parts.push_back(std::move(*edge));
      if(auto beams=groundBeams(document_,plan,root.id,loop)) parts.push_back(std::move(*beams));
    }
    else {
      if(plan.innerDiffers()) {  // lane porch2: the interior runs, when the outline can be read
        try { const auto loop=outline(document_,plan); for(const auto& line:plan.lines) plan.innerRuns.insert(line.id); for(const auto& line:outerAndInner(plan,loop).first) plan.innerRuns.erase(line.id); }
        catch(const std::exception&) {}
      }
      if(plan.passages.empty()) parts.push_back(network(document_,plan,root.id,false));
      else {  // lane rebarloft: 人通口 through a strip foundation's stems
        std::optional<std::vector<gp_Pnt>> loop;
        try { loop=outline(document_,plan); } catch(const std::exception&) {}
        parts.push_back(matStems(document_,plan,root.id,loop?&*loop:nullptr));
      }
      parts.push_back(network(document_,plan,root.id,true));
      if(plan.dampProof>0) {
        const auto loop=outline(document_,plan);
        parts.push_back(dampProofSlab(document_,plan,root.id,loop));
        if(plan.dampRaise>1.0) parts.push_back(dampProofFill(document_,plan,root.id,loop));
      }
    }
    DeepMade deep;
    if(!plan.deepZones.empty()) deep=digDown(document_,plan,root.id,parts);  // lane refbuild6
    if(!plan.stepRows.empty()) {  // lane stepcrawl1: the concrete each takes away, from the shapes
      std::optional<Object> whole;
      std::size_t row=0;
      for(std::size_t k=0;k<plan.passages.size();++k) {
        const Passage& p=plan.passages[k]; if(!p.step) continue;
        if(!whole) { whole.emplace(); whole->recipe=stemsOf(plan,stemBase(plan),plan.stemHeight,plan.innerHeightOf(),0,true); const auto built=rebuild(*whole,document_.regenContext()); need(built.ok(),built.message()); }
        Object hole; hole.recipe=stepCutter(plan,p); const auto built=rebuild(hole,document_.regenContext()); need(built.ok(),built.message());
        const double taken=overlapVolume(whole->shape,hole.shape)+(deep.holes.count(k)?deep.holes.at(k):0.0);
        while(row<plan.stepRows.size() && plan.stepRows[row]["status"]!="made") ++row;
        plan.stepRows[row]["concrete_mm3"]=std::round(taken); plan.stepRows[row]["wall_mm"]=std::round(taken/(p.width*p.height)*10)/10; ++row;
      }
      for(auto& r:plan.stepRows) for(const auto& f:followed)
        if(std::abs(f["at"][0].get<double>()-r["at"][0].get<double>())<1 && std::abs(f["at"][1].get<double>()-r["at"][1].get<double>())<1) r["moved_from"]=f["from"];
    }
    if(!plan.pads) for(auto& made:earthFloorParts(document_,plan,root.id)) parts.push_back(std::move(made));
    if(!plan.pads) for(auto& made:outdoorParts(document_,plan,root.id)) parts.push_back(std::move(made));  // lane porch2
    // Lane pile1: the piles under the concrete just made (given now in the arguments: each must be under it).
    json pileWarnings=json::array();
    if(plan.inputs.contains("piles")) {
      const bool given=args.contains("inputs") && args["inputs"].is_object() && args["inputs"].contains("piles");
      const auto count=pilesAt(plan.inputs["piles"]).size();
      for(auto& made:pileObjects(document_,plan.inputs["piles"],root.id,concreteOf(document_,parts),gp_Trsf(),
                                 std::vector<bool>(count,given),pileWarnings)) parts.push_back(std::move(made));
    }
    // Lane gridframe (docs/lanes/gridframe.md, 例題H の抜け 8): made again (replace), the parts keep what was put on the
    // old ones as inputs, not as shape: the insulation (基礎断熱, set_insulation) and the envelope inputs (its scope,
    // set_envelope_inputs). They were lost before (the stems came back bare, and stage 9 lost the foundation's row).
    // Matched by kind, in the order the parts are made (the stems are one part; earth floors keep their order).
    json carried=json::array();
    std::set<ObjectId> sameParts;
    if(old) {
      // (lane refbuild6fix: a part of a place dug down only with that room's own)
      const auto slot=[](const Object& o) {
        const auto value=[&](const char* key) { const auto it=o.attributes.find(key); return it==o.attributes.end()?std::string():it->second; };
        return value("kind")+(o.attributes.count(doc::kFoundationDeep)?"/deep/"+value("foundation_deep_room"):std::string());
      };
      std::map<std::string,std::vector<const Object*>> before;
      for(const auto& id:document_.subtree(old->id)) {
        const Object* o=document_.find(id); if(!o || o->id==old->id) continue;
        if(o->attributes.count("kind")) before[slot(*o)].push_back(o);
      }
      for(auto& [kind,list]:before) std::sort(list.begin(),list.end(),[&](const Object* a,const Object* b){return document_.indexOf(a->id)<document_.indexOf(b->id);});
      std::map<std::string,std::size_t> seen;
      for(auto& part:parts) {
        const std::string kind=part.attributes.at("kind"), own=slot(part); const std::size_t n=seen[own]++;
        const auto list=before.find(own); if(list==before.end() || n>=list->second.size()) continue;
        // Lane fuzz1: the same object, for what names it by its id (one of its kind; of several, which is which is not known).
        if(list->second.size()==1) { part.id=list->second[n]->id; sameParts.insert(part.id); }
        json keys=json::array();
        for(const char* key:kPersonKeys) {
          const auto value=list->second[n]->attributes.find(key);
          if(value==list->second[n]->attributes.end() || part.attributes.count(key)) continue;
          part.attributes[key]=value->second; keys.push_back(key);
        }
        if(!keys.empty()) carried.push_back({{"id",part.id},{"kind",kind},{"from",list->second[n]->id},{"attributes",keys}});
      }
    }
    json manifest={{"version",1},{"inputs",plan.inputs},{"source_key",plan.key},{"source_signature",plan.signature},
                   {"roles",json::object()},{"top_z",plan.top},{"parts",json::object()}};
    if(const auto beside=sillsBeside(document_,plan.inputs)) manifest["sills_beside"]=beside->ids;  // lane sameid1
    if(!plan.autoRows.empty()) manifest["auto_passages"]=plan.autoRows;  // lane bugfix1 (review 1)
    if(!plan.passageChecks.empty()) manifest["passage_checks"]=plan.passageChecks;  // lane found2
    if(!plan.stepRows.empty()) manifest["step_passages"]=plan.stepRows;  // lane stepcrawl1
    if(!plan.pads) manifest["defaults_version"]=2;  // lane bugfix1: made with passages_auto's default true
    // Lane porch2: the interior runs (their own size), the outdoor footings as made and what they were made from.
    if(!plan.innerRuns.empty() && plan.innerDiffers()) {
      manifest["inner_runs"]=plan.innerRuns;
      manifest["inner_top_z"]=stemBase(plan)+plan.innerHeightOf();
    }
    if(!plan.outdoorRows.empty()) { manifest["outdoor"]=plan.outdoorRows; manifest["outdoor_signature"]=plan.outdoorSignature; }
    // Lane refbuild6fix: made again as it is, the passages would not join the underfloor either (UnderfloorReach.cpp).
    if(plan.passageNotes.is_object() && !plan.passageNotes.value("joined",true)) manifest["underfloor_apart"]=true;
    if(!deep.rows.empty()) manifest["deep_zones"]=deep.rows, manifest["deep_from"]=deep.from;  // lane refbuild6: as made, for the drawings and the quantities
    if(!deep.rows.empty()) for(const auto& part:parts) manifest["deep_from"]["parts"][part.id]=doc::deepPartMade(part.shape);  // lane digdetail1: changed by hand since?
    // Lane houses6b (C-4): the 人通口 the raised slab closes, wholly or in part (its clear height is less than the plan's).
    // Lane houses6fix: those left lower than they were given (330 at most is asked for: the plan's own size) are no way under the
    // floor: kept with the plan (UnderfloorReach.cpp).
    int closed=0; json shutPassages=json::array();
    if(plan.dampProof>0 && plan.dampRaise>1.0) for(const auto& p:plan.passages){
      const Sill* run=nullptr; double nearest=1e300;
      for(const auto& line:plan.lines){
        const gp_Vec axis(line.a,line.b); const double length=axis.Magnitude();
        const double s=std::clamp(gp_Vec(line.a,gp_Pnt(p.x,p.y,line.a.Z())).Dot(axis)/length,0.0,length);
        const double distance=gp_Pnt(p.x,p.y,line.a.Z()).Distance(line.a.Translated(axis*(s/length)));
        if(distance<nearest){nearest=distance;run=&line;}
      }
      const double slabTop=plan.top-plan.stemHeight+plan.dampRaise+plan.dampProof;
      const double base=stemBase(plan), runTop=run&&plan.innerRuns.count(run->id)?base+plan.innerHeightOf():plan.top;
      const double bottom=p.fromTop?runTop-p.height:base, left=bottom+p.height-std::max(bottom,slabTop);
      if(bottom<slabTop-1.0) ++closed;
      if(left<std::min(p.height,330.0)-1.0) shutPassages.push_back({{"at",{p.x,p.y}},{"clear_mm",std::max(0.0,std::round(left))}});
    }
    if(!shutPassages.empty()) manifest["passages_shut"]=shutPassages;
    if(!plan.entranceRuns.empty()) {  // lane floorfound (D-12): for the drawings
      json rows=json::array();
      for(const auto& line:plan.lines) if(plan.entranceRuns.count(line.id))
        rows.push_back({{"from",point(line.a)},{"to",point(line.b)},{"stem_top_z",plan.entranceTop(line)}});
      manifest["entrances"]=rows;
    }
    if(plan.pads) {manifest["source_tops"]=sourceTops;for(const auto& value:sourceTops) if(std::abs(value.get<double>()-plan.top)>.000001) manifest["top_z"]=nullptr;}
    for(const auto& part:parts) {manifest["roles"][part.id]=part.attributes.at("kind");
      manifest["parts"][part.id]=construction::frameFingerprint(withoutPersonKeys(part));}  // as modified() compares them
    manifest["root_stamp"]=construction::frameFingerprint(root);
    root.attributes[kManifest]=manifest.dump();
    Command command; command.name="Generate Foundation Plan";
    if(old) {
      auto ids=document_.subtree(old->id);
      std::sort(ids.begin(),ids.end(),[&](const auto& a,const auto& b){return document_.indexOf(a)>document_.indexOf(b);});
      for(const auto& id:ids) if(id!=root.id && !sameParts.count(id)) command.deltas.push_back({id,*document_.find(id),std::nullopt,document_.indexOf(id)});
    }
    command.deltas.push_back({root.id,old?std::optional<Object>(*old):std::nullopt,root,old?document_.indexOf(root.id):std::nullopt});
    for(const auto& part:parts) {
      const bool same=sameParts.count(part.id)>0;
      command.deltas.push_back({part.id,same?std::optional<Object>(*document_.find(part.id)):std::nullopt,part,same?document_.indexOf(part.id):std::nullopt});
    }
    // Finish measurements and the result before the one model mutation.
    // A geometry/measurement failure must leave no partial foundation behind.
    json r={{"foundation",root.id},{"name",root.name},{"inputs",plan.inputs},{"status","current"},
            {"verified",false},{"top_z",manifest["top_z"]},{"generated_parts_volume_m3",0.0},{"quantities",json::object()}};
    json pileIds=json::array();
    for(const auto& part:parts) {
      if(part.attributes.at("kind")=="foundation_pile") { pileIds.push_back(part.id); continue; }  // lane pile1: not concrete
      const double volume=geom::volume(part.shape)/1e9;
      // the fill under an earth floor is no concrete: its own quantity, not in the concrete's total
      if(part.attributes.at("kind")!="foundation_earth_fill") r["generated_parts_volume_m3"]=r["generated_parts_volume_m3"].get<double>()+volume;
      auto& q=r["quantities"][part.attributes.at("kind")];if(q.is_null()) q={{"volume_m3",0.0},{"ids",json::array()}};
      q["volume_m3"]=q["volume_m3"].get<double>()+volume;q["ids"].push_back(part.id);
      if(q["ids"].size()==1) q["id"]=part.id;else q.erase("id");
    }
    r["warnings"]={"布基礎の計画形状です。地盤・構造・配筋・開口等は未照査。寸法の初期値は設計値ではありません。",
      "対象は指定した土台下のみ。床束下の束石・土台のない耐力壁下・べた基礎は別途計画します。"};
    if(plan.dampProof>0) {
      r["warnings"].push_back(std::string("防湿コンクリートは立上りの外周の内側を、")+(plan.dampRaise>1.0?"指定した上端の高さで":"底盤の上から")+
        "厚さ分だけ埋める計画形状です。下の砕石・防湿フィルムは確認していません。");
      // Lane houses6b (C-4): deep footings (a frost depth) take the slab on them under the ground: a pit under the floor.
      if(closed>0) r["warnings"].push_back("防湿コンクリートの上端が人通口の下端より高く、人通口が "+std::to_string(closed)+
        " か所、全部又は一部ふさがります（damp_proof_top_z か人通口の高さ・fromを見直します）"+
        (shutPassages.empty()?std::string():"。うち "+std::to_string(shutPassages.size())+" か所は残る高さが足りないので、床下の通り道に数えません"));
      if(const std::string low=doc::dampProofUnderGround(document_,plan.top-plan.stemHeight+plan.dampRaise+plan.dampProof);!low.empty()) r["warnings"].push_back(low);
    }
    if(!carried.empty()) {
      r["carried"]=carried;
      r["warnings"].push_back("作り直す前の基礎に入れてあった断熱（基礎断熱）・外皮の入力を、新しい部品に引き継ぎました（"+std::to_string(carried.size())+
        " 個）。立上りの位置や高さを変えた時は、断熱の範囲を確かめます。");
    }
    if(plan.pads) r["warnings"]={"束石・独立基礎の計画形状です。寸法・地盤・支持力・凍結・配筋・アンカー等は未照査です。",
      "選択部材の下面を参照します。地盤や荷重から基礎底・必要断面を決める機能ではありません。"};
    if(plan.mat) r["warnings"]={"べた基礎の計画形状です。耐圧盤・立上り・根入れ部の寸法、地盤・構造・配筋・防湿・換気は未照査。寸法の初期値は設計値ではありません。",
      "外周の根入れ部の深さは耐圧盤の下面からの寸法です。地盤面からの根入れ深さ・凍結深度は確認していません。",
      "耐圧盤は指定した土台の外周の内側だけ。土台のない耐力壁の下や、外周の外の玄関・ポーチは含みません。",
      "人通口は指定した位置の内部立上りだけに開けます。補強や床下の点検経路は確認していません。"};
    // Lane rebarloft: the rebar is compared with the notice in foundation_ground_table / stage 8; say so instead of 未照査.
    if(plan.inputs.contains("rebar")) r["warnings"].push_back("配筋は入力の値です。告示1347号 第一の数値との照合は基礎・地盤説明書（foundation_ground_table）と工程 8に出します。"
      "構造計算ではありません。");
    if(!plan.mat && !plan.passages.empty()) r["warnings"].push_back("人通口は立上りの天端から下へ切っています（from: bottom で下から）。補強は入力の値を描くだけで、告示に決まりは無く、審査マニュアル 図3-35 の例（手引き）と照合します（passage_checks）。");
    if(!plan.outdoor.empty()) r["warnings"].push_back("独立柱の基礎・テラス基礎は、ポーチ・スロープの柱と床の形から作った計画形状です（寸法の初期値は描くための値で、"
      "設計値ではありません）。地盤・支持力・配筋・柱脚金物との納まりは確認していません。家の基礎と重なる所は除いています。");  // lane porch2
    if(!plan.innerRuns.empty() && plan.innerDiffers()) r["warnings"].push_back("内部の立上りは幅 "+std::to_string(std::lround(plan.innerWidthOf()))+
      "・高さ "+std::to_string(std::lround(plan.innerHeightOf()))+" で作りました（外周 "+std::to_string(std::lround(plan.stemWidth))+"・"+
      std::to_string(std::lround(plan.stemHeight))+"）。内部の立上りの天端が外周より低い所は、土台の下の隙間をパッキン等で埋めます（照合していません）。");
    if(!deep.rows.empty()) {  // lane refbuild6
      r["deep_zones"]=deep.rows;
      for(const auto& w:deep.warnings) r["warnings"].push_back(w);
    }
    if(!plan.stepRows.empty()) {  // lane stepcrawl1
      r["step_passages"]=plan.stepRows;
      for(const auto& w:doc::stepRowNotes(plan.stepRows)) r["warnings"].push_back(w);
      r["warnings"].push_back(std::string(doc::kStepPassageUnjudged));
    }
    if(!plan.earthFloors.empty()) r["warnings"].push_back("土間コンクリートは、立上りの間を土間の上端から厚さ分だけ埋める計画形状です（仕上げの厚さは分けていません）。"
      "下の埋め戻し（砕石・土）・防湿・断熱・配筋・立上りとの打ち継ぎは確認していません。厚さの初期値は設計値ではありません。");
    if(const json piles=pileSummary(plan.inputs,pileIds); !piles.is_null()) {
      r["piles"]=piles;
      for(const auto& w:kPileWarnings) r["warnings"].push_back(w);
      for(const auto& w:pileWarnings) r["warnings"].push_back(w);
    }
    if(!plan.passageNotes.empty()) r["underfloor_passages"]=plan.passageNotes;  // lane floorfound (D-13)
    if(!plan.autoRows.empty()) r["auto_passages"]=plan.autoRows;  // lane bugfix1 (review 1)
    if(!plan.passageChecks.empty()) {  // lane found2
      r["passage_checks"]=plan.passageChecks;
      for(const auto& c : plan.passageChecks)
        if(c.value("status",std::string())=="ng")
          r["warnings"].push_back("人通口 ("+std::to_string(std::lround(c["at"][0].get<double>()))+", "+std::to_string(std::lround(c["at"][1].get<double>()))+
                                  ") が審査マニュアル 図3-35 に合いません（手引きで法令の規定ではない）。"+c.value("fix",std::string()));
    }
    // Lane bugfix1 (the owner's rule): a plan made before 人通口 were added by default (no defaults_version) and made
    // again keeps the new default, told with the input that gives the plan it had (never silently).
    if(old && !plan.pads && previous.value("defaults_version",1)<2 && !previous.at("inputs").contains("passages_auto") &&
       !(args.contains("inputs") && args["inputs"].is_object() && args["inputs"].contains("passages_auto")) && !plan.autoRows.empty()) {
      const std::string text="前の版から既定が変わった項目 1 件（人通口の自動（足さない → 床下の区画が全部つながるまで足す））を新しい既定で作り直しました。"
                             "前の並びに戻すには、基礎の入力に {\"passages_auto\":false} を入れて作り直します";
      r["defaults_changed"]={{"items",json::array({{{"key","passages_auto"},{"name","人通口の自動"},{"before",false},{"now",true}}})},
                             {"restore_inputs",{{"passages_auto",false}}},{"text",text}};
      r["warnings"].push_back(text+"。");
    }
    if(!plan.entranceRuns.empty()) {  // lane floorfound (D-12)
      json rows=json::array();
      for(const auto& line:plan.lines) if(plan.entranceRuns.count(line.id))
        rows.push_back({{"from",point(line.a)},{"to",point(line.b)},{"stem_top_z",plan.entranceTop(line)}});
      r["entrances"]=rows;
      r["warnings"].push_back("玄関の戸の下は、土台を切った所の立上りを土間の上端まで下げました（下がりの寸法・沓摺の納まり・防水・断熱は確認していません）。");
    }
    const auto result=r.dump();
    history_.execute(std::move(command));
    return result;
  } catch(const Standard_Failure& e) { return Result<std::string>::failure(kernelMessage(e)); }
    catch(const std::exception& e) { return Result<std::string>::failure(e.what()); }
}
}

// --- Lane pile1 (docs/lanes/pile1.md): the piles read back and changed ----------------------------------------------
namespace {
// One plan's foundation_piles entry, read now.
json pilesEntry(const Document& d, const Object& root) {
  const auto manifest=json::parse(root.attributes.at(kManifest));
  const json& inputs=manifest.at("inputs");
  const json piles=inputs.value("piles",json());
  const json spec=piles.is_object() ? piles.value("spec",json::object()) : json::object();
  json fields=json::array();
  for (const auto& f : construction::piles::specFields()) {
    json value=spec.contains(f.key) ? spec[f.key] : json("未入力");
    if (spec.contains(f.key) && std::string(f.type)=="enum")
      for (const auto& [code,label] : f.choices) if (spec[f.key]==code) value=label;
    fields.push_back({{"key",f.key},{"label",f.label},{"value",value},{"given",spec.contains(f.key)}});
  }
  // The parts made, by their number.
  std::map<std::string,const Object*> made;
  for (const auto& id : d.subtree(root.id)) {
    const auto* o=d.find(id); if (!o) continue;
    const auto kind=o->attributes.find("kind"), no=o->attributes.find("pile_no");
    if (kind!=o->attributes.end() && kind->second=="foundation_pile" && no!=o->attributes.end()) made[no->second]=o;
  }
  const Concrete concrete=concreteOf(d,root);
  const double embed=spec.contains("embed_mm") ? spec["embed_mm"].get<double>() : 0.0;
  json list=json::array(); double total=0; int unknown=0, stale=0;
  const auto at=pilesAt(piles);
  for (std::size_t i=0;i<at.size();++i) {
    const auto& p=at[i]; const std::string n="P"+std::to_string(i+1);
    const Over over=overPoint(concrete,p.x,p.y);
    const double head=over.found ? over.bottom : lowestOf(concrete);
    bool onStem=false; for (const auto& k : over.kinds) onStem=onStem || k=="foundation_stem";
    json row={{"n",n},{"at",{p.x,p.y}},{"length",p.length>0 ? json(p.length) : json()},{"head_z",head},{"top_z",head+embed},
              {"tip_z",p.length>0 ? json(head+embed-p.length) : json()},{"under",over.kinds},{"on_stem",onStem},
              {"off_foundation",!over.found},{"grid",doc::pileGridReference(d,p.x,p.y)}};
    if (p.length>0) total+=p.length; else ++unknown;
    if (const auto it=made.find(n); it!=made.end()) {
      row["id"]=it->second->id; row["shape"]=true;
      const auto stored=it->second->attributes.find("pile_head_z");
      if (stored!=it->second->attributes.end() && std::abs(json::parse(stored->second).get<double>()-head)>1) {
        row["needs_regeneration"]=true; ++stale;
      }
    } else {
      row["id"]=nullptr; row["shape"]=false;
      row["why"]=std::string("鋼管の径か杭の長さが未入力のため形を作っていません");
    }
    list.push_back(row);
  }
  json entry={{"foundation",root.id},{"name",root.name},{"type",inputs.value("type",std::string("strip"))},{"spec",spec},
              {"spec_fields",fields},{"piles",list},{"count",list.size()},
              {"count_spec",spec.contains("count_spec") ? spec["count_spec"] : json()},{"shaped",made.size()},
              {"total_length_mm",total},{"length_unknown",unknown}};
  if (stale) entry["reasons"]=json::array({"基礎の形が変わり、杭頭の高さが合わない杭が "+std::to_string(stale)+
                                          " 本あります。set_foundation_piles {foundation} で作り直します"});
  return entry;
}
std::vector<std::string> plansWithoutPiles(const Document& d, const ObjectId& except) {
  std::vector<std::string> out;
  for (const auto& o : d.objects()) {
    if (o.id==except || !o.attributes.count(kManifest)) continue;
    const auto manifest=json::parse(o.attributes.at(kManifest),nullptr,false);
    if (!manifest.is_object() || !manifest.contains("inputs")) continue;
    const json piles=manifest["inputs"].value("piles",json());
    if (!piles.is_object() || piles.value("at",json::array()).empty()) out.push_back(o.name);
  }
  return out;
}
std::size_t pileNumber(const json& v, std::size_t count) {
  std::size_t n=0;
  if (v.is_number_integer()) n=v.get<std::size_t>();
  else if (v.is_string() && v.get<std::string>().size()>1 && (v.get<std::string>()[0]=='P' || v.get<std::string>()[0]=='p')) {
    try { n=std::stoul(v.get<std::string>().substr(1)); } catch (...) { n=0; }
  }
  need(n>=1 && n<=count, "杭の番号が範囲外です: "+v.dump()+"（P1〜P"+std::to_string(count)+"）");
  return n-1;
}
// Lane pile3 (docs/lanes/pile3.md): the places a pile is usually put on a plan, offered on screen (薄い丸) and to the AI
// (foundation_piles {candidates:true}); never put by themselves (no spacing rule is held here). Read from the plan's
// own sources: where the sills' centre lines meet (角・交点), their free ends (端), the middles between those (中点),
// a pad's centre (束石・独立基礎の中心), and the grid's crossings (通り芯の交点); only where the plan's concrete is over
// the point, and not where a pile already is. A plan whose sills changed since (its sources unreadable): the grid only.
// Lane ifix (pile3 の聞く事 2・オーナーの答え): the places offered are the crossings on the stems (立上りの角・交点) and the
// pads' centres; the grid's crossings only when asked (grid: the screen's second check, foundation_piles
// {grid_candidates:true}). A stem's free end and the middles between crossings are no longer offered (the screen's own
// snapping still finds ends and middles).
json pileCandidates(const Document& d, const Object& root, const json& piles, bool grid) {
  const auto manifest=json::parse(root.attributes.at(kManifest));
  const Concrete concrete=concreteOf(d,root);
  json out=json::array();
  std::vector<std::pair<double,double>> taken;
  for (const auto& p : piles) taken.emplace_back(p["at"][0].get<double>(), p["at"][1].get<double>());
  const auto add=[&](double x, double y, const char* why) {
    if (out.size()>=400) return;
    x=std::round(x*1000)/1000; y=std::round(y*1000)/1000;
    for (const auto& c : out) if (std::hypot(c["at"][0].get<double>()-x, c["at"][1].get<double>()-y)<1.0) return;
    for (const auto& [px,py] : taken) if (std::hypot(px-x,py-y)<1.0) return;
    if (!overPoint(concrete,x,y).found) return;
    out.push_back({{"at",{x,y}},{"why",why},{"grid",doc::pileGridReference(d,x,y)}});
  };
  struct Run { double ax, ay, bx, by, length, width; std::vector<double> nodes; };
  std::vector<Run> runs;
  std::vector<std::pair<double,double>> centres;
  double stem=150;
  try {
    const Sources plan(d, manifest.at("inputs"));
    stem=plan.stemWidth>0 ? plan.stemWidth : stem;
    for (const auto& s : plan.sites) centres.emplace_back(s.center.X(), s.center.Y());
    for (const auto& l : plan.lines) {
      const double length=std::hypot(l.b.X()-l.a.X(), l.b.Y()-l.a.Y());
      if (length>1) runs.push_back({l.a.X(),l.a.Y(),l.b.X(),l.b.Y(),length,l.width,{}});
    }
  } catch (...) {}  // the sills changed or are gone: the grid's crossings only
  for (const auto& [x,y] : centres) add(x,y,"束石・独立基礎の中心");
  // Where two centre lines meet: both at an end, a corner; else a T or a cross. A sill's end is often cut at the other
  // sill's face (a butt joint) or runs past its centre line, so a meeting is taken within half the wider of the two
  // sills and the stem (+1 mm) beyond an end, and an end that near the meeting is "at the end". A run's end met by no
  // other run is a free end; two runs in one line meeting end to end are one run (neither).
  constexpr double tol=1.0;
  std::vector<std::array<bool,2>> joined(runs.size(),{false,false});
  struct Meet { double x, y; bool corner; };
  std::vector<Meet> meets;
  for (std::size_t i=0;i<runs.size();++i) for (std::size_t j=i+1;j<runs.size();++j) {
    Run& a=runs[i]; Run& b=runs[j];
    const double ux=(a.bx-a.ax)/a.length, uy=(a.by-a.ay)/a.length, vx=(b.bx-b.ax)/b.length, vy=(b.by-b.ay)/b.length;
    const double cross=ux*vy-uy*vx;
    if (std::abs(cross)<1e-9) {  // parallel: joined end to end in one line
      for (int ea=0;ea<2;++ea) for (int eb=0;eb<2;++eb) {
        const double pax=ea?a.bx:a.ax, pay=ea?a.by:a.ay, pbx=eb?b.bx:b.ax, pby=eb?b.by:b.ay;
        if (std::hypot(pax-pbx,pay-pby)<tol) { joined[i][ea]=true; joined[j][eb]=true; }
      }
      continue;
    }
    const double wx=b.ax-a.ax, wy=b.ay-a.ay;
    const double s=(wx*vy-wy*vx)/cross, t=(wx*uy-wy*ux)/cross;
    const double reach=std::max({a.width,b.width,stem})/2+tol;
    if (s<-reach || s>a.length+reach || t<-reach || t>b.length+reach) continue;
    const bool endA=s<reach || s>a.length-reach, endB=t<reach || t>b.length-reach;
    if (endA) joined[i][s>a.length/2]=true;
    if (endB) joined[j][t>b.length/2]=true;
    a.nodes.push_back(s); b.nodes.push_back(t);
    meets.push_back({a.ax+ux*s, a.ay+uy*s, endA && endB});
  }
  for (const auto& m : meets) if (m.corner) add(m.x,m.y,"立上りの角");
  for (const auto& m : meets) if (!m.corner) add(m.x,m.y,"立上りの交点");
  // The grid's crossings (the grids shown), in world: only when asked (lane ifix).
  if (grid) for (const Object& o : d.objects()) {
    const auto* node=std::get_if<GroupNode>(&o.recipe.base);
    if (!node || !node->grid || !d.isVisible(o.id)) continue;
    const gp_Trsf world=d.worldTransform(o);
    for (const auto& gx : node->grid->x) for (const auto& gy : node->grid->y) {
      const gp_Pnt p=gp_Pnt(gx.offset,gy.offset,0).Transformed(world);
      add(p.X(),p.Y(),"通り芯の交点");
    }
  }
  return out;
}

}  // namespace
namespace sbr::construction {
Result<std::string> foundationPiles(const doc::Document& document, const std::string& options) {
  try {
    const auto opt=json::parse(options); allowed(opt,{"foundation","candidates","grid_candidates"});
    const std::string id=opt.value("foundation",std::string());
    need(!opt.contains("candidates") || opt["candidates"].is_boolean(),"candidatesはtrue/falseです");
    const bool candidates=opt.value("candidates",false);  // lane pile3: with each plan's candidate places
    need(!opt.contains("grid_candidates") || opt["grid_candidates"].is_boolean(),"grid_candidatesはtrue/falseです");
    const bool gridCandidates=opt.value("grid_candidates",false);  // lane ifix: the grid's crossings too
    if (!id.empty()) need(document.find(id) && document.find(id)->attributes.count(kManifest),"基礎計画がありません");
    json plans=json::array();
    for (const auto& root : document.objects()) {
      if (!root.attributes.count(kManifest) || (!id.empty() && id!=root.id)) continue;
      const auto manifest=json::parse(root.attributes.at(kManifest));
      if (id.empty() && !manifest.at("inputs").contains("piles")) continue;
      json entry=pilesEntry(document,root);
      entry["checks"]=piles::checks(document,entry,plansWithoutPiles(document,root.id));
      if (candidates) entry["candidates"]=pileCandidates(document,root,entry["piles"],gridCandidates);
      plans.push_back(entry);
    }
    return json{{"version","foundation-piles-1"},{"sequence",document.sequence()},{"plans",plans},{"sources",piles::sources()},
                {"notice","杭の値は入力と出典のままです。支持力・支持層・杭頭の接合は照合していません（未評価）。構造の安全の判定ではありません。"}}.dump();
  } catch (const Standard_Failure& e) { return Result<std::string>::failure(kernelMessage(e)); }
    catch (const std::exception& e) { return Result<std::string>::failure(e.what()); }
}
}

namespace sbr::doc {
Result<std::string> Modeler::setFoundationPiles(const std::string& text) {
  try {
    const auto args=json::parse(text);
    allowed(args,{"foundation","spec","at","add","remove","move","expected_revision","preview"});
    if (args.contains("expected_revision")) need(args["expected_revision"]==history_.revision(),"モデルが変わりました。もう一度読んでから直します");
    const std::string id=args.value("foundation",std::string());
    const Object* old=document_.find(id);
    need(old && old->attributes.count(kManifest),"基礎計画がありません（foundation に基礎計画のIDを指定します）");
    json manifest=json::parse(old->attributes.at(kManifest));
    json inputs=manifest.at("inputs");
    json piles=inputs.value("piles",json{{"spec",json::object()},{"at",json::array()}});
    json spec=piles.value("spec",json::object()), at=piles.value("at",json::array());
    std::vector<bool> strict(at.size(),false);
    if (args.contains("spec")) { need(args["spec"].is_object(),"specはobjectです（null の項目は消す）"); spec.merge_patch(args["spec"]); }
    if (args.contains("at")) { need(args["at"].is_array(),"atは杭の位置の配列です（全部を置き換える）"); at=args["at"]; strict.assign(at.size(),true); }
    if (args.contains("move")) {
      need(args["move"].is_array(),"moveは[{n, to:[x,y]}]です");
      for (const auto& m : args["move"]) {
        allowed(m,{"n","to"}); need(m.contains("n") && m.contains("to"),"moveは{n, to:[x,y]}です");
        const std::size_t i=pileNumber(m["n"],at.size());
        if (at[i].is_object()) at[i]["at"]=m["to"]; else at[i]=m["to"];
        strict[i]=true;
      }
    }
    if (args.contains("remove")) {
      need(args["remove"].is_array(),"removeは杭の番号の配列です（P1 または 1）");
      std::set<std::size_t> gone; for (const auto& n : args["remove"]) gone.insert(pileNumber(n,at.size()));
      for (auto it=gone.rbegin();it!=gone.rend();++it) { at.erase(at.begin()+static_cast<std::ptrdiff_t>(*it)); strict.erase(strict.begin()+static_cast<std::ptrdiff_t>(*it)); }
    }
    if (args.contains("add")) {
      need(args["add"].is_array(),"addは杭の位置の配列です（[x,y] か {at:[x,y], length}）");
      for (const auto& p : args["add"]) { at.push_back(p); strict.push_back(true); }
    }
    const json normalized=construction::piles::normalize(json{{"spec",spec},{"at",at}});
    // The plan's root and its parts: the old piles out, the new in; the concrete as it is.
    Object root=*old;
    json pileWarnings=json::array();
    const auto made=pileObjects(document_,normalized,root.id,concreteOf(document_,root),document_.worldTransform(root).Inverted(),strict,pileWarnings);
    std::vector<ObjectId> gone;
    for (const auto& [part, role] : manifest.at("roles").items()) if (role=="foundation_pile") gone.push_back(part);
    for (const auto& part : gone) { manifest["roles"].erase(part); manifest["parts"].erase(part); }
    if (normalized["spec"].empty() && normalized["at"].empty()) manifest["inputs"].erase("piles");
    else manifest["inputs"]["piles"]=normalized;
    for (const auto& part : made) {
      manifest["roles"][part.id]="foundation_pile";
      manifest["parts"][part.id]=construction::frameFingerprint(part);
    }
    root.attributes[kManifest]=manifest.dump();
    Command command; command.name="Set Foundation Piles";
    std::sort(gone.begin(),gone.end(),[&](const auto& a,const auto& b){return document_.indexOf(a)>document_.indexOf(b);});
    for (const auto& part : gone) if (const auto* o=document_.find(part)) command.deltas.push_back({part,*o,std::nullopt,document_.indexOf(part)});
    command.deltas.push_back({root.id,*old,root,document_.indexOf(root.id)});
    for (const auto& part : made) command.deltas.push_back({part.id,std::nullopt,part,std::nullopt});
    history_.execute(std::move(command));
    json entry=pilesEntry(document_,*document_.find(root.id));
    entry["checks"]=construction::piles::checks(document_,entry,plansWithoutPiles(document_,root.id));
    json warnings=json::array(); for (const auto& w:kPileWarnings) warnings.push_back(w);
    for (const auto& w:pileWarnings) warnings.push_back(w);
    entry["warnings"]=warnings;
    return entry.dump();
  } catch (const Standard_Failure& e) { return Result<std::string>::failure(kernelMessage(e)); }
    catch (const std::exception& e) { return Result<std::string>::failure(e.what()); }
}
}
