#include "CheckMemo.h"  // lane bwspeed
#include "SideBySide.h"  // lane calcspeed1
#include <IntCurvesFace_ShapeIntersector.hxx>
#include <gp_Lin.hxx>
#include <BRepBuilderAPI_Copy.hxx>
#include "sbr/ConstructionFoundation.h"
#include "sbr/ConstructionFrame.h"
#include "sbr/FrameLine.h"  // lane outerface1
#include "sbr/Codec.h"
#include "sbr/KernelError.h"
#include "sbr/geom/Measure.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/FoundationRebar.h"
#include <BRepBuilderAPI_MakeFace.hxx>
#include <BRepBuilderAPI_MakePolygon.hxx>
#include <BRepAdaptor_Surface.hxx>
#include <BRepAlgoAPI_Common.hxx>
#include <functional>
#include <optional>
#include <BRepBuilderAPI_Transform.hxx>
#include <BRep_Builder.hxx>
#include <TopExp_Explorer.hxx>
#include <TopoDS.hxx>
#include <TopoDS_Compound.hxx>
#include <TopTools_ListOfShape.hxx>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <functional>
#include <map>
#include <set>
#include <nlohmann/json.hpp>

namespace sbr::construction {
namespace {
using namespace doc;
using json=nlohmann::json;
std::string attribute(const Object& o,const Document& d,const char* key) {
  const auto it=o.attributes.find(key);if(it!=o.attributes.end()) return it->second;
  const auto* ref=std::get_if<ComponentInstance>(&o.recipe.base);
  const auto* def=ref?d.findDefinition(ref->definitionId):nullptr;
  if(def && def->objects.size()==1) {
    const auto value=def->objects[0].attributes.find(key);
    if(value!=def->objects[0].attributes.end()) return value->second;
  }
  return {};
}
bool concrete(const std::string& role) {
  return role=="foundation_stem" || role=="foundation_footing" || role=="foundation_pad" || role=="foundation_slab" || role=="foundation_edge_footing" || role=="foundation_ground_beam" ||
         role=="foundation_damp_proof" ||  // docs/lanes/smallfix3.md: a steel post stands on the 防湿コンクリート
         role=="foundation_post_footing" || role=="foundation_terrace";  // lane porch2
}
bool subjectRole(const std::string& role) {
  return role=="sill" || role=="column" || role=="through_column" || role=="floor_post";
}
struct Member {
  const Object* object;
  std::string role,reason;
  bool rc=false;
  double low=0,high=0,area=0;
  // docs/lanes/permit-gaps.md: a 鋼製束 (a mark at mid height) with its product: the 大引 above it and the height range.
  bool steel=false;std::string product;double adjustMin=0,adjustMax=0,girderLow=0;
  Bnd_Box bounds;
  TopoDS_Shape bottom,top;
  // Lane rebarloft (docs/lanes/rebarloft.md): a stem's 人通口 cut from its top down, as rectangles at its top: a sill over
  // one spans it (counted as carried, said in the candidate's over_passage_mm2), and the notch's bottom is no second top.
  TopoDS_Shape passageTop;
};
TopoDS_Shape horizontalFaces(const TopoDS_Shape& shape,double z) {
  BRep_Builder builder;TopoDS_Compound out;builder.MakeCompound(out);
  for(TopExp_Explorer e(shape,TopAbs_FACE);e.More();e.Next()) {
    const auto face=TopoDS::Face(e.Current());BRepAdaptor_Surface surface(face);
    if(surface.GetType()!=GeomAbs_Plane || !surface.Plane().Axis().Direction().IsParallel(gp::DZ(),1e-6)) continue;
    const auto box=geom::exactBounds(face);
    if(!box.IsVoid() && std::abs(box.CornerMin().Z()-z)<1e-4 && std::abs(box.CornerMax().Z()-z)<1e-4)
      builder.Add(out,face);
  }
  return out;
}
Member member(const Object& o,const Document& d,const std::vector<Bnd_Box>& girders) {
  Member out;out.object=&o;out.role=attribute(o,d,"kind");out.rc=concrete(out.role);
  if(out.role=="floor_post" && Modeler::isSteelFloorPost(d,o)) {
    // docs/lanes/permit-gaps.md: a steel floor post: its product's height range against the 大引 above and the concrete
    // below (the check looks for the concrete under its point; the post's own base plate is the product's).
    const auto product=Modeler::floorPostProductFor(d,o);
    if(!product) {
      out.reason="鋼製束の製品が未選定です（構造・材料の入力 › 鋼製束 で選ぶか、床束を選んでプロパティで選びます）";return out;
    }
    const auto shape=d.worldShape(o);if(shape.IsNull()) {out.reason="鋼製束の目印の形がありません";return out;}
    const auto box=geom::exactBounds(shape);if(box.IsVoid()) {out.reason="鋼製束の目印の形がありません";return out;}
    const double x=(box.CornerMin().X()+box.CornerMax().X())/2,y=(box.CornerMin().Y()+box.CornerMax().Y())/2;
    const double z=(box.CornerMin().Z()+box.CornerMax().Z())/2;
    double girder=1e300;
    for(const auto& g:girders)
      if(g.CornerMin().X()<=x+1e-3 && g.CornerMax().X()>=x-1e-3 && g.CornerMin().Y()<=y+1e-3 && g.CornerMax().Y()>=y-1e-3 &&
         g.CornerMin().Z()>z) girder=std::min(girder,g.CornerMin().Z());
    if(girder>1e299) {out.reason="鋼製束の上に大引が見つかりません";return out;}
    out.steel=true;out.product=product->name;out.adjustMin=product->adjustMin;out.adjustMax=product->adjustMax;out.girderLow=girder;
    out.low=out.high=z;
    BRepBuilderAPI_MakePolygon square(gp_Pnt(x-5,y-5,z),gp_Pnt(x+5,y-5,z),gp_Pnt(x+5,y+5,z),gp_Pnt(x-5,y+5,z),true);
    out.bottom=out.top=BRepBuilderAPI_MakeFace(square.Wire(),true).Face();
    out.area=geom::area(out.bottom);
    out.bounds.Add(gp_Pnt(x-5,y-5,z));out.bounds.Add(gp_Pnt(x+5,y+5,z));
    return out;
  }
  if(attribute(o,d,"display_only")=="true" || !attribute(o,d,"hardware").empty() || attribute(o,d,"catalog")=="STEEL-POST-UNSELECTED") {
    out.reason="目印・製品未選定の床束は実部材として評価しません";return out;
  }
  if(out.rc) {
    if(attribute(o,d,"material_class")!="rc") {out.reason="基礎の材料属性がrcではありません";return out;}
  } else {
    const auto expanded=frameMemberObject(d,o);const auto& own=expanded?*expanded:o;
    const auto* linear=std::get_if<LinearMember>(&own.recipe.base);
    if(!linear || !own.recipe.modifiers.empty() || linear->section.kind!=geom::Section::Kind::Rectangle) {
      out.reason="加工・任意形状・非矩形の部材は未対応です";return out;
    }
    const auto axis=gp_Vec(linear->start,linear->end).Transformed(d.parentTransform(o)*own.transform);
    if(axis.Magnitude()<1e-6 || (out.role=="sill"?std::abs(axis.Z())>1e-5:!gp_Dir(axis).IsParallel(gp::DZ(),1e-6))) {
      out.reason="水平な土台・鉛直な柱と床束のみが対象です";return out;
    }
  }
  const auto shape=d.worldShape(o);if(shape.IsNull()) {out.reason="実形状がありません";return out;}
  out.bounds=geom::exactBounds(shape);if(out.bounds.IsVoid()) {out.reason="実形状がありません";return out;}
  if(o.attributes.count("member_anchor_side")) out.bounds=out.bounds.Transformed(toLine(d,o));  // lane outerface1: the spans and loads by its line
  out.low=out.bounds.CornerMin().Z();out.high=out.bounds.CornerMax().Z();
  std::vector<double> notches;  // lane rebarloft: the bottoms of the 人通口 cut from the top
  if(out.role=="foundation_stem") {
    const auto* root=d.find(attribute(o,d,"foundation_owner"));
    const auto stored=root?root->attributes.find("foundation_plan"):o.attributes.end();
    if(root && stored!=root->attributes.end()) {
      const auto manifest=nlohmann::json::parse(stored->second,nullptr,false);
      const auto in=manifest.is_object()?manifest.value("inputs",nlohmann::json::object()):nlohmann::json::object();
      const bool mat=in.value("type",std::string("strip"))=="mat";
      const double width=in.value("stem_width",150.0)+2;
      BRep_Builder builder;TopoDS_Compound tops;builder.MakeCompound(tops);bool any=false;
      for(const auto& p:doc::foundationPassageRows(manifest)) {  // lane bugfix1: the added ones too
        if(p.value("from",std::string(mat?"bottom":"top"))!="top" || !p.contains("along") || !p.contains("at")) continue;
        notches.push_back(out.high-p.value("height",330.0));
        const gp_Vec along(p["along"][0].get<double>(),p["along"][1].get<double>(),0),across(-along.Y(),along.X(),0);
        const gp_Pnt c(p["at"][0].get<double>(),p["at"][1].get<double>(),out.high);
        const double w=p.value("width",600.0)/2;
        BRepBuilderAPI_MakePolygon polygon(c.Translated(-along*w-across*(width/2)),c.Translated(along*w-across*(width/2)),
                                           c.Translated(along*w+across*(width/2)),c.Translated(-along*w+across*(width/2)),true);
        if(polygon.IsDone()) {builder.Add(tops,BRepBuilderAPI_MakeFace(polygon.Wire(),true).Face());any=true;}
      }
      if(any) out.passageTop=tops;
      // lane floorfound (D-12): a 玄関's lowered stem (no sill over it) is a top of its own, not a step under a sill
      for(const auto& e:manifest.is_object()?manifest.value("entrances",nlohmann::json::array()):nlohmann::json::array())
        if(e.contains("stem_top_z") && e["stem_top_z"].is_number()) notches.push_back(e["stem_top_z"].get<double>());
    }
  }
  if(out.rc) for(TopExp_Explorer e(shape,TopAbs_FACE);e.More();e.Next()) {
    const auto face=TopoDS::Face(e.Current());BRepAdaptor_Surface surface(face);
    if(surface.GetType()!=GeomAbs_Plane) continue;
    auto normal=surface.Plane().Axis().Direction();if(face.Orientation()==TopAbs_REVERSED) normal.Reverse();
    const double z=surface.Plane().Location().Z();
    if(std::any_of(notches.begin(),notches.end(),[&](double n){return std::abs(z-n)<1e-4;})) continue;
    if(normal.IsEqual(gp::DZ(),1e-6) && std::abs(z-out.high)>1e-4) {
      out.reason="段差・複数天端の基礎は未対応です";return out;
    }
  }
  out.bottom=horizontalFaces(shape,out.low);out.top=horizontalFaces(shape,out.high);
  out.area=geom::area(out.bottom);
  if(out.area<=1e-4 || geom::area(out.top)<=1e-4) out.reason="水平な下面・上面を評価できません";
  return out;
}
bool xyOverlap(const Bnd_Box& a,const Bnd_Box& b) {
  return a.CornerMin().X()<b.CornerMax().X()-1e-5 && a.CornerMax().X()>b.CornerMin().X()+1e-5 &&
         a.CornerMin().Y()<b.CornerMax().Y()-1e-5 && a.CornerMax().Y()>b.CornerMin().Y()+1e-5;
}
json reference(const Member& m) {
  return {{"id",m.object->id},{"name",m.object->name},{"role",m.role}};
}
}

static Result<std::string> foundationSupportsMade(const doc::Document& d,const std::string& options) {
  const checkmemo::Pass pass;  // lane bwspeed
  try {
    const auto opt=json::parse(options);
    if(!opt.is_object()) throw std::runtime_error("objectが必要です");
    for(const auto& [key,value]:opt.items())
      if(!std::set<std::string>{"within","ids","tolerance_mm","search_depth_mm","packing_mm","pair_budget"}.count(key))
        throw std::runtime_error("不明な項目: "+key);
    const double tolerance=opt.value("tolerance_mm",1.0),depth=opt.value("search_depth_mm",1000.0),packing=opt.value("packing_mm",20.0);
    const int budget=opt.value("pair_budget",20000);
    if(!std::isfinite(tolerance) || tolerance<0 || tolerance>10 || !std::isfinite(depth) || depth<1 || depth>10000 ||
       !std::isfinite(packing) || packing<0 || packing>1000 || budget<1 || budget>100000)
      throw std::runtime_error("許容差・探索深さ・パッキン・計算上限が範囲外です");
    const std::string within=opt.value("within",std::string());
    if(!within.empty() && (!d.find(within) || !d.find(within)->isContainer())) throw std::runtime_error("対象グループがありません");
    std::set<std::string> ids;
    if(opt.contains("ids")) {
      if(!opt["ids"].is_array()) throw std::runtime_error("idsは部材IDの配列です");
      for(const auto& id:opt["ids"]) {
        const std::string value=id.get<std::string>();
        if(!d.find(value) || !subjectRole(attribute(*d.find(value),d,"kind"))) throw std::runtime_error("対象の柱・土台・床束がありません: "+value);
        ids.insert(value);
      }
    }
    std::vector<Member> members;std::vector<std::size_t> subjects;
    // docs/lanes/permit-gaps.md: the 大引 (floor girders) a steel floor post holds up.
    std::vector<Bnd_Box> girders;
    for(const auto& o:d.objects()) {
      if(attribute(o,d,"kind")!="floor_girder") continue;
      const auto shape=d.worldShape(o);if(shape.IsNull()) continue;
      const auto box=geom::exactBounds(shape);if(!box.IsVoid()) girders.push_back(box);
    }
    // Lane supports2: the beams an upper storey's column may stand on, and the ones that hold those up.
    struct Beam {const Object* object;std::string role;Bnd_Box box;bool alongX;std::string overhang={};};  // lane wallsfirst3: the frame's mark, cantilever | carried
    std::vector<Beam> beams;
    json stamps=json::array(),plans=json::object();
    for(const auto& o:d.objects()) {
      const auto role=attribute(o,d,"kind");
      if(role!="rim_beam" && role!="floor_beam" && role!="eave_beam" && role!="roof_beam" && role!="beam" && role!="girder") continue;
      if(attribute(o,d,"display_only")=="true") continue;
      const auto shape=d.worldShape(o);if(shape.IsNull()) continue;
      auto box=geom::exactBounds(shape);if(box.IsVoid()) continue;
      // docs/lanes/codereview18.md: by its line, as the columns on it and under it are: one round the outline set to the columns' faces
      // had its supports 7.5 mm nearer here than in check_beams, and was no longer in line with the piece that goes on inside.
      if(o.attributes.count("member_anchor_side")) box=box.Transformed(toLine(d,o));
      const double dx=box.CornerMax().X()-box.CornerMin().X(),dy=box.CornerMax().Y()-box.CornerMin().Y(),dz=box.CornerMax().Z()-box.CornerMin().Z();
      if(dz>std::max(dx,dy)) continue;  // not a lying member
      beams.push_back({&o,role,box,dx>=dy,attribute(o,d,"overhang")});
      Object world=o;world.transform=d.worldTransform(o);
      stamps.push_back({o.id,frameFingerprint(world),"beam"});
    }
    const auto planReport=checkFoundation(d);
    if(!planReport) return Result<std::string>::failure(planReport.error());
    const auto planData=json::parse(*planReport);
    for(const auto& p:planData["plans"]) plans[p["foundation"].get<std::string>()]=p;
    double sillTop=-1e300;
    for(const auto& o:d.objects()) {
      const auto role=attribute(o,d,"kind");if(!subjectRole(role) && !concrete(role)) continue;
      if(members.size()>=4000) throw std::runtime_error("対象部材が多すぎます（上限4000）。モデルを分けて確認します");
      members.push_back(member(o,d,girders));const auto& own=members.back();
      // Also stamp unsupported/hidden members: changing these invalidates a displayed report.
      Object world=o;world.transform=d.worldTransform(o);
      std::string definitionStamp;
      if(const auto* instance=std::get_if<ComponentInstance>(&o.recipe.base))
        if(const auto* definition=d.findDefinition(instance->definitionId)) definitionStamp=frameDefinitionFingerprint(*definition);
      stamps.push_back({o.id,frameFingerprint(world),definitionStamp,own.reason});
      if(own.reason.empty() && role=="sill") sillTop=std::max(sillTop,own.high);
      if(subjectRole(role) && (within.empty() || o.id==within || d.isAncestor(within,o.id)) &&
         (!opt.contains("ids") || ids.count(o.id))) subjects.push_back(members.size()-1);
    }
    json unassessed=json::array();
    for(const auto& own:members) if(own.rc && !own.reason.empty()) {
      auto row=reference(own);row["reason"]=own.reason;unassessed.push_back(row);
    }
    int tested=0;bool exhausted=false;
    std::map<std::size_t,json> cache;
    // Whether, and how far over `target`'s top, `own`'s base may stand on it.
    const auto gapOver=[&](std::size_t index,std::size_t i) -> std::optional<double> {
      const auto& own=members[index];const auto& target=members[i];
      if(i==index || !target.reason.empty()) return {};
      if(!(target.rc || (own.role!="sill" && target.role=="sill"))) return {};
      if(own.steel && !target.rc) return {};  // a steel floor post stands on the concrete
      // An object wholly above the base cannot support that base. In
      // particular a short floor post below a sill must use the concrete
      // underneath it, not the sill which the post itself carries.
      if(target.low>own.low+tolerance) return {};
      const double gap=own.low-target.high;
      // Lane houses3 (家 D-6): a steel floor post as far down as its product reaches and past it (a deep mat: 1,275 mm under
      // the post's mark, in the product's 1,050-1,400, was "no support"), so one out of its range is told so.
      const double down=own.steel && !opt.contains("search_depth_mm") ? std::max(depth,own.adjustMax+1000.0) : depth;
      if(gap < -depth || gap>down || !xyOverlap(own.bounds,target.bounds)) return {};
      return gap;
    };
    // `beside`: asked in a thread beside others that may hold the same faces: worked out on copies of its own.
    const auto areasOf=[](const Member& own,const Member& target,double gap,bool beside) {
      const auto alone=[&](const TopoDS_Shape& shape) {return beside && !shape.IsNull() ? BRepBuilderAPI_Copy(shape,true,false).Shape() : shape;};
      // Lane bwspeed: the areas kept by the faces' content and placement and the gap (CheckMemo.h).
      std::string key;
      if(checkmemo::enabled()) {
        const auto a=checkmemo::shapeKey(own.bottom),b=checkmemo::shapeKey(target.top);
        if(!a.empty() && !b.empty()) key=a+"|"+b+"|"+checkmemo::shapeKey(target.passageTop)+"|"+checkmemo::bits({gap});
      }
      return checkmemo::remember("support_top",key,std::function<checkmemo::Shared()>([&] {
        checkmemo::Shared out;
        gp_Trsf shift;shift.SetTranslation(gp_Vec(0,0,gap));
        const TopoDS_Shape base=alone(own.bottom),top=alone(target.top);
        const auto aligned=BRepBuilderAPI_Transform(top,shift,true).Shape();
        TopTools_ListOfShape arguments,tools;arguments.Append(base);tools.Append(aligned);
        BRepAlgoAPI_Common common;common.SetArguments(arguments);common.SetTools(tools);
        // These faces share topology with the document. Boolean defaults can add
        // pcurves to input edges; inspection must leave native B-reps unchanged.
        common.SetNonDestructive(true);common.Build();
        if(!common.IsDone()) {out.failed=true;return out;}
        double overlap=geom::area(common.Shape());
        // Lane rebarloft: the part of the base over a 人通口 of this stem (the sill spans it).
        double bridged=0;
        if(!target.passageTop.IsNull()) {
          const auto opening=BRepBuilderAPI_Transform(alone(target.passageTop),shift,true).Shape();
          TopTools_ListOfShape a2,t2;a2.Append(base);t2.Append(opening);
          BRepAlgoAPI_Common over;over.SetArguments(a2);over.SetTools(t2);over.SetNonDestructive(true);over.Build();
          if(over.IsDone()) bridged=geom::area(over.Shape());
          overlap+=bridged;
        }
        out.volume=overlap;out.extra=bridged;
        return out;
      }));
    };
    const auto inspect=[&](std::size_t index) {
      const auto& own=members[index];json row=reference(own);
      row["verified"]=false;row["candidates"]=json::array();row["bottom_z"]=nullptr;
      row["status"]="not_evaluated";row["reason"]=own.reason;
      if(!own.reason.empty()) return row;
      row["bottom_z"]=own.low;row["base_area_mm2"]=own.area;
      if((own.role=="column" || own.role=="through_column") && sillTop>-1e299 && own.low>sillTop+depth) {
        // An upper storey's column: its way down (beam, column, sill, foundation) is traced below (lane supports2).
        row["upper"]=true;row["reason"]="上の階の柱です。下の梁・柱から基礎までの道をたどります";return row;
      }
      double nearest=1e300;json candidates=json::array();
      for(std::size_t i=0;i<members.size();++i) {
        const auto& target=members[i];const auto over=gapOver(index,i);if(!over) continue;
        const double gap=*over;
        if(tested>=budget) {exhausted=true;row["reason"]="形状比較の上限に達しました。対象を絞って再確認します";return row;}
        ++tested;
        const auto areas=areasOf(own,target,gap,false);
        if(areas.failed) {row["reason"]="下面と支持面の交差を計算できません";return row;}
        double overlap=areas.volume;
        const double bridged=areas.extra;
        if(overlap<=1e-4) continue;
        nearest=std::min(nearest,gap);
        auto c=reference(target);c["gap_mm"]=gap;c["overlap_mm2"]=overlap;c["coverage_ratio"]=std::min(1.0,overlap/own.area);
        if(bridged>1e-4) c["over_passage_mm2"]=bridged;  // lane rebarloft
        double expected=own.role=="sill"?packing:0;
        const auto owner=attribute(*target.object,d,"foundation_owner");
        c["foundation"]=owner.empty()?json():json(owner);c["plan_status"]=nullptr;
        if(!owner.empty()) {
          c["plan_status"]=plans.contains(owner)?plans[owner]["status"]:json("missing");
          if(own.role=="sill" && plans.contains(owner)) expected=plans[owner]["inputs"]["packing_mm"].get<double>();
        }
        c["expected_gap_mm"]=expected;c["gap_matches"]=std::abs(gap-expected)<=tolerance;
        if(own.steel) {  // docs/lanes/permit-gaps.md: the height from the concrete to the 大引 within the product's range
          const double height=own.girderLow-target.high;
          c["post_height_mm"]=height;c["expected_gap_mm"]=json();
          c["gap_matches"]=height>=own.adjustMin-tolerance && height<=own.adjustMax+tolerance;
        }
        candidates.push_back(c);
      }
      json closest=json::array();
      for(const auto& c:candidates) if(c["gap_mm"].get<double>()<=nearest+tolerance) closest.push_back(c);
      candidates=std::move(closest);
      row["candidates"]=candidates;row["reason"]="";
      if(own.steel) {
        row["product"]=own.product;row["adjust_mm"]={own.adjustMin,own.adjustMax};
        if(!candidates.empty() && candidates[0].contains("post_height_mm")) row["post_height_mm"]=candidates[0]["post_height_mm"];
      }
      int full=0,matching=0;
      for(const auto& c:candidates) if(c["coverage_ratio"].get<double>()>=1-1e-6) {++full;if(c["gap_matches"]==true) ++matching;}
      row["status"]=candidates.empty()?"missing":full==0?"partial":full>1?"ambiguous":matching==1?"detected":nearest < -tolerance?"interference":"gap";
      if(own.steel && row["status"]=="gap") row["status"]="out_of_range";  // the height is outside the product's range
      // docs/348: a column whose foot two sills cover between them, end to end (it stands on their joint): not "partial"
      // (no part of it hangs free), but not one support either. Pads stay as they were (two half pads stay partial).
      if(full==0 && (own.role=="column" || own.role=="through_column") && candidates.size()>=2) {
        double sum=0;bool sills=true,gaps=true;
        for(const auto& c:candidates) {
          sum+=c["coverage_ratio"].get<double>();
          sills=sills && c.value("role",std::string())=="sill";
          gaps=gaps && c["gap_matches"]==true;
        }
        if(sills && gaps && sum>=1-1e-3) row["status"]="on_joint";
      }
      return row;
    };
    // Lane calcspeed1: the areas asked for below, worked out beforehand a few pairs at a time into the memo (the same questions, by
    // shapes and numbers alone: no thread reads the document).
    if(checkmemo::enabled()) {
      std::vector<std::pair<std::size_t,std::size_t>> pairs;
      for(std::size_t index=0;index<members.size();++index) {
        const auto& own=members[index];
        if(!own.reason.empty() || !subjectRole(own.role)) continue;
        if((own.role=="column" || own.role=="through_column") && sillTop>-1e299 && own.low>sillTop+depth) continue;  // (an upper storey's)
        if(own.role!="sill" && std::find(subjects.begin(),subjects.end(),index)==subjects.end()) continue;
        for(std::size_t i=0;i<members.size() && pairs.size()<static_cast<std::size_t>(budget);++i)
          if(gapOver(index,i)) pairs.emplace_back(index,i);
      }
      sideBySide(pairs.size(),[&](std::size_t k) {
        const auto& own=members[pairs[k].first];const auto& target=members[pairs[k].second];
        areasOf(own,target,own.low-target.high,true);
      });
    }
    // Compute sills first so a column can refer to their independent concrete support diagnostics.
    for(std::size_t i=0;i<members.size();++i) if(members[i].role=="sill") cache[i]=inspect(i);
    // Lane supports2 (docs/lanes/supports2.md): an upper storey's column: what its foot stands on, down to the
    // foundation. Its foot on a beam (胴差・床梁・桁・小屋梁): a column right under that point (its top under the beam, or a
    // through column passing the beam) carries on down to the sill and the foundation, as the ground columns are
    // looked at ("detected"). No column there: the beam carries it between its supports, the nearest on each side
    // that reaches the foundation, a column or a beam crossing it that is itself held on both sides ("on_beam":
    // a way down by the shapes, the beam's size not looked at). Otherwise what is missing is said ("missing").
    const double touch=std::max(tolerance,1.0);
    struct Reach {
      bool ok=false,viaBeam=false;
      bool cantilever=false;            // lane wallsfirst3: somewhere on the way by the end of a 跳ね出し梁 past its supports
      std::string text;                 // the way down, or what is missing
      std::vector<std::string> beams;   // the beams that carry it between supports
      // Lane beamcheck: the span that carries it (null when it goes straight down): {beams, role, axis: x | y, line_mm,
      // from_mm, to_mm, at_mm, top_mm, bottom_mm, left, right}: the supports at from / to, each null (a column that
      // goes straight down) or the span it lands on in turn (its at_mm: where it lands).
      json span;
    };
    const auto place=[](const Bnd_Box& b) {
      char text[64];
      std::snprintf(text,sizeof text,"（%.0f, %.0f）",(b.CornerMin().X()+b.CornerMax().X())/2,(b.CornerMin().Y()+b.CornerMax().Y())/2);
      return std::string(text);
    };
    const auto beamName=[](const std::string& role) {
      return role=="rim_beam"?std::string("胴差"):role=="floor_beam"?std::string("床梁"):role=="eave_beam"?std::string("桁")
            :role=="roof_beam"?std::string("小屋梁"):std::string("梁");
    };
    const auto inPlan=[](const Bnd_Box& b,double x,double y,double slack) {
      return x>=b.CornerMin().X()-slack && x<=b.CornerMax().X()+slack && y>=b.CornerMin().Y()-slack && y<=b.CornerMax().Y()+slack;
    };
    std::function<Reach(std::size_t,int)> columnReach;
    std::function<Reach(std::size_t,double,double,std::size_t,std::set<std::size_t>&,int)> beamReach;
    columnReach=[&](std::size_t index,int level) {
      Reach out;const auto& own=members[index];
      const std::string name="柱"+(own.bounds.IsVoid()?std::string():place(own.bounds));
      if(level>8) {out.text="たどる段数が多すぎます（"+name+"）";return out;}
      if(!own.reason.empty()) {out.text=name+"を照らせません（"+own.reason+"）";return out;}
      if(own.low<=sillTop+depth) {  // a ground column: as looked at above
        if(!cache.count(index)) cache[index]=inspect(index);
        const std::string status=cache[index]["status"];
        out.ok=status=="detected";
        out.text=out.ok?"1階の"+name+"（土台・基礎の上）"
                       :"1階の"+name+"が基礎まで届いていません（"+(status=="missing"?std::string("支えが見つからない"):status=="partial"?std::string("一部だけ支えに乗る")
                          :status=="on_joint"?std::string("土台の継ぎ目に乗る"):status=="gap"?std::string("土台との高さ・隙間が合わない")
                          :status=="interference"?std::string("土台に食い込む"):status=="not_evaluated"?std::string("未評価")+(cache[index].value("reason",std::string()).empty()?std::string():"："+cache[index].value("reason",std::string())):status)+"）";
        return out;
      }
      const double x=(own.bounds.CornerMin().X()+own.bounds.CornerMax().X())/2,y=(own.bounds.CornerMin().Y()+own.bounds.CornerMax().Y())/2;
      // Lane posts (D-5): every beam its foot touches is tried, the first that reaches the foundation taken (a foot on a 胴差
      // over the end of a 床梁 framing into it: the 床梁 alone is held on one side only). None: the first one's answer.
      std::optional<Reach> first;
      for(std::size_t b=0;b<beams.size();++b)
        if(inPlan(beams[b].box,x,y,1) && std::abs(own.low-beams[b].box.CornerMax().Z())<=touch) {
          std::set<std::size_t> stack;
          Reach r=beamReach(b,x,y,index,stack,level+1);
          if(r.ok) return r;
          if(!first) first=r;
        }
      if(first) return *first;
      for(std::size_t k=0;k<members.size();++k) {  // standing on another column (no beam between)
        const auto& lower=members[k];
        if(k==index || (lower.role!="column" && lower.role!="through_column") || lower.bounds.IsVoid()) continue;
        if(inPlan(lower.bounds,x,y,1) && std::abs(own.low-lower.bounds.CornerMax().Z())<=touch) {
          Reach r=columnReach(k,level+1);r.text="下の柱へ → "+r.text;return r;
        }
      }
      char text[160];
      std::snprintf(text,sizeof text,"柱脚（高さ %.0f）の下に、接する梁・柱が見つかりません",own.low);
      out.text=text;return out;
    };
    beamReach=[&](std::size_t index,double x,double y,std::size_t except,std::set<std::size_t>& stack,int level) {
      Reach out;Beam beam=beams[index];
      const std::string name=beamName(beam.role);
      if(level>8 || stack.count(index)) {out.text=name+"の支えをたどれません（梁どうしが輪になっているか、段数が多すぎます）";return out;}
      // The pieces of one line (a run cut where it is joined, or at a through column left out): the beams on the same
      // line and level that touch end to end are followed as one, so a column over their joint has both sides.
      std::vector<std::size_t> chain{index};
      const auto along=[&](const Bnd_Box& b,bool upper) {return beam.alongX?(upper?b.CornerMax().X():b.CornerMin().X()):(upper?b.CornerMax().Y():b.CornerMin().Y());};
      const auto across=[&](const Bnd_Box& b) {return beam.alongX?(b.CornerMin().Y()+b.CornerMax().Y())/2:(b.CornerMin().X()+b.CornerMax().X())/2;};
      std::vector<double> joints;
      for(bool grown=true;grown;) {
        grown=false;
        for(std::size_t k=0;k<beams.size();++k) {
          const auto& other=beams[k];
          if(other.alongX!=beam.alongX || stack.count(k) || std::find(chain.begin(),chain.end(),k)!=chain.end()) continue;
          if(std::abs(across(other.box)-across(beam.box))>1 || other.box.CornerMax().Z()<=beam.box.CornerMin().Z()+touch ||
             other.box.CornerMin().Z()>=beam.box.CornerMax().Z()-touch) continue;
          if(along(other.box,false)>along(beam.box,true)+1 || along(other.box,true)<along(beam.box,false)-1) continue;
          joints.push_back(along(other.box,false)>along(beam.box,false)?along(other.box,false):along(other.box,true));
          beam.box.Add(other.box);chain.push_back(k);grown=true;
        }
      }
      for(const auto k:chain) stack.insert(k);
      const auto leave=[&] {for(const auto k:chain) stack.erase(k);};
      const double at=beam.alongX?x:y,low=beam.box.CornerMin().Z(),high=beam.box.CornerMax().Z();
      const bool onJoint=std::any_of(joints.begin(),joints.end(),[&](double j){return std::abs(j-at)<=60;});
      struct Support {double t;bool column;std::size_t index;double x,y;bool under=false,takes=false,beside=false;};
      std::vector<Support> supports;
      for(std::size_t k=0;k<members.size();++k) {
        const auto& c=members[k];
        if(k==except || (c.role!="column" && c.role!="through_column") || c.bounds.IsVoid()) continue;
        const double cx=(c.bounds.CornerMin().X()+c.bounds.CornerMax().X())/2,cy=(c.bounds.CornerMin().Y()+c.bounds.CornerMax().Y())/2;
        if(!inPlan(beam.box,cx,cy,1)) continue;
        const double top=c.bounds.CornerMax().Z(),bottom=c.bounds.CornerMin().Z();
        const bool under=std::abs(top-low)<=touch,passing=bottom<low-touch && top>low+touch;
        // Lane blankwalk6: its head at the foot of a deeper beam of the same top that meets this one there (a column is let down to the
        // lowest beam over it): this one is held through that joint, as check_beams reads it, and it is told.
        bool beside=false;
        if(!under && !passing && top<low-touch) {
          const double reachOut=(beam.alongX?beam.box.CornerMax().Y()-beam.box.CornerMin().Y():beam.box.CornerMax().X()-beam.box.CornerMin().X())/2+20;
          beside=std::any_of(beams.begin(),beams.end(),[&](const Beam& g) {
            return std::abs(g.box.CornerMin().Z()-top)<=10 && std::abs(g.box.CornerMax().Z()-high)<=10 && inPlan(g.box,cx,cy,reachOut);});
        }
        if(under || passing || beside) supports.push_back({beam.alongX?cx:cy,true,k,cx,cy,false,false,beside});
      }
      for(std::size_t k=0;k<beams.size();++k) {
        const auto& other=beams[k];
        if(stack.count(k) || other.alongX==beam.alongX) continue;  // a beam running the same way does not hold it
        const double x0=std::max(beam.box.CornerMin().X(),other.box.CornerMin().X()),x1=std::min(beam.box.CornerMax().X(),other.box.CornerMax().X());
        const double y0=std::max(beam.box.CornerMin().Y(),other.box.CornerMin().Y()),y1=std::min(beam.box.CornerMax().Y(),other.box.CornerMax().Y());
        if(x1<x0-1 || y1<y0-1) continue;
        const double otherLow=other.box.CornerMin().Z(),otherHigh=other.box.CornerMax().Z();
        const bool framing=otherHigh>low+touch && otherLow<high-touch,under=std::abs(otherHigh-low)<=touch;
        if(!framing && !under) continue;
        bool takes=false;  // lane frameends1: it runs through where every piece of this line ends at it: they hang on its sides
        // Lane beamcheck: at a crossing on one level, the beam that ends there frames into the one that runs on: a
        // beam that stops at this one's side (this one running on past it) is carried by this one, not a support of
        // it. Both running on (crossed), or this one ending there: a support, as before.
        if(framing && !under) {
          const double a0=along(beam.box,false),a1=along(beam.box,true);
          const double o0=beam.alongX?other.box.CornerMin().X():other.box.CornerMin().Y(),o1=beam.alongX?other.box.CornerMax().X():other.box.CornerMax().Y();
          const double b0=beam.alongX?other.box.CornerMin().Y():other.box.CornerMin().X(),b1=beam.alongX?other.box.CornerMax().Y():other.box.CornerMax().X();
          const double w0=beam.alongX?beam.box.CornerMin().Y():beam.box.CornerMin().X(),w1=beam.alongX?beam.box.CornerMax().Y():beam.box.CornerMax().X();
          const bool runsOn=a0<o0-1 && a1>o1+1,otherRunsOn=b0<w0-1 && b1>w1+1;
          takes=otherRunsOn && std::none_of(chain.begin(),chain.end(),[&](std::size_t c){return along(beams[c].box,false)<o0-1 && along(beams[c].box,true)>o1+1;});
          // Lane wallsfirst3: but the beam across the tips of the 跳ね出し梁 (carried) lies on them, though they stop at it.
          if(runsOn && !otherRunsOn && !(beam.overhang=="carried" && other.overhang=="cantilever")) continue;
          if(beam.overhang=="cantilever" && other.overhang=="carried") continue;
        }
        // Where the other beam's line crosses this one's.
        const double ox=(other.box.CornerMin().X()+other.box.CornerMax().X())/2,oy=(other.box.CornerMin().Y()+other.box.CornerMax().Y())/2;
        const double sx=beam.alongX?ox:(beam.box.CornerMin().X()+beam.box.CornerMax().X())/2,sy=beam.alongX?(beam.box.CornerMin().Y()+beam.box.CornerMax().Y())/2:oy;
        supports.push_back({beam.alongX?ox:oy,false,k,sx,sy,under,takes});
      }
      std::sort(supports.begin(),supports.end(),[](const Support& a,const Support& b){return a.t<b.t;});
      const auto reach=[&](const Support& s) {
        Reach r=s.column?columnReach(s.index,level+1):beamReach(s.index,s.x,s.y,except,stack,level+1);
        if(s.beside) r.text+="（柱の頭は、そこで横に付く成の大きい梁の下端。仕口は要確認）";
        return r;
      };
      // Right under the point: a column there carries straight on down.
      for(const auto& s:supports)
        if(s.column && std::abs(s.t-at)<=60) {
          Reach r=reach(s);r.text=name+" → "+r.text;leave();return r;
        }
      // Lane beamcheck: a beam right under the point (a 受け梁 under this one) takes it on down, when it is held itself.
      for(const auto& s:supports)
        if(!s.column && s.under && std::abs(s.t-at)<=60) {
          Reach r=reach(s);
          if(r.ok) {r.text=name+" → 真下の"+r.text;leave();return r;}
        }
      // Lane frameends1: a beam of the same level under the point that runs through between two pieces of this line (the one over an
      // opening, the 床梁 hung on its sides): the column stands on that beam. The pieces do not reach on past it, and were taken
      // as one beam of both their lengths when they came first in the file (例題H: 7,280 for 4,550 and 2,730).
      for(const auto& s:supports)
        if(!s.column && s.takes && std::abs(s.t-at)<=60) {
          Reach r=reach(s);
          if(r.ok) {r.text=name+" → 掛かる先の"+r.text;leave();return r;}
        }
      // Between supports: the nearest on each side that reaches the foundation.
      Reach left,right;double leftAt=0,rightAt=0;std::string leftWhy,rightWhy;
      for(auto it=supports.rbegin();it!=supports.rend() && !left.ok;++it)
        if(it->t<at-60) {Reach r=reach(*it);if(r.ok) {left=r;leftAt=it->t;} else if(leftWhy.empty()) leftWhy=r.text;}
      for(auto it=supports.begin();it!=supports.end() && !right.ok;++it)
        if(it->t>at+60) {Reach r=reach(*it);if(r.ok) {right=r;rightAt=it->t;} else if(rightWhy.empty()) rightWhy=r.text;}
      leave();
      if(left.ok && right.ok) {
        char span[96];
        std::snprintf(span,sizeof span,"（支えの間 %.0f mm の上）",rightAt-leftAt);
        out.ok=true;out.viaBeam=true;out.cantilever=left.cantilever || right.cantilever;
        out.text=name+span+(onJoint?"で受ける（2本の"+name+"の継ぎ目の上。継手の位置は仕様書で確かめる）":std::string("で受ける"))+"。両側の支え："+left.text+"、"+right.text;
        for(const auto k:chain) if(along(beams[k].box,false)<rightAt-1 && along(beams[k].box,true)>leftAt+1) out.beams.push_back(beams[k].object->id);
        for(const auto* side:{&left,&right}) out.beams.insert(out.beams.end(),side->beams.begin(),side->beams.end());
        json pieces=json::array();
        for(const auto k:chain) if(along(beams[k].box,false)<rightAt-1 && along(beams[k].box,true)>leftAt+1) pieces.push_back(beams[k].object->id);
        out.span={{"beams",pieces},{"role",beam.role},{"axis",beam.alongX?"x":"y"},{"line_mm",across(beam.box)},{"from_mm",leftAt},
                  {"to_mm",rightAt},{"at_mm",at},{"top_mm",high},{"bottom_mm",low},{"left",left.span},{"right",right.span}};
        return out;
      }
      // Lane wallsfirst3: past the last support of a 跳ね出し梁 (the frame's own mark): held at two places on the one side (the
      // column it turns on and what keeps its inner end down), it carries the point as a cantilever. The way down is there;
      // its size, and the uplift at the inner end, are not looked at (told, and the row stays open).
      if(left.ok!=right.ok && std::any_of(chain.begin(),chain.end(),[&](std::size_t k){return beams[k].overhang=="cantilever";})) {
        std::set<std::size_t> again{chain.begin(),chain.end()};
        again.insert(stack.begin(),stack.end());
        std::vector<Reach> held;double first=0;
        const auto take=[&](const Support& s) {
          if(held.size()>=2 || (left.ok?s.t>=at-60:s.t<=at+60) || (!held.empty() && std::abs(s.t-first)<=60)) return;
          Reach r=s.column?columnReach(s.index,level+1):beamReach(s.index,s.x,s.y,except,again,level+1);
          if(!r.ok) return;
          if(held.empty()) first=s.t;
          held.push_back(r);
        };
        if(left.ok) for(auto it=supports.rbegin();it!=supports.rend();++it) take(*it);
        else for(const auto& s:supports) take(s);
        if(held.size()==2) {
          char reachText[96];
          std::snprintf(reachText,sizeof reachText,"（支えの外へ %.0f mm の跳ね出し）",std::abs(at-first));
          out.ok=out.viaBeam=out.cantilever=true;
          out.text=name+reachText+"で受ける。支え："+held[0].text+"、家の中の側："+held[1].text;
          out.beams.push_back(beam.object->id);
          return out;
        }
      }
      if(left.ok || right.ok)
        out.text=name+"の片側にしか、基礎まで届く支えが見つかりません（届く側："+(left.ok?left.text:right.text)+
                 (!(left.ok?rightWhy:leftWhy).empty()?"。もう片側："+(left.ok?rightWhy:leftWhy):std::string())+"）";
      else
        out.text=name+"を支える柱・梁で、基礎まで届く物が見つかりません"+(!leftWhy.empty()||!rightWhy.empty()?"（"+(leftWhy.empty()?rightWhy:leftWhy)+"）":std::string());
      out.beams.push_back(beam.object->id);
      return out;
    };
    json rows=json::array(),counts=json::object();
    for(const auto index:subjects) {
      auto row=cache.count(index)?cache[index]:inspect(index);
      row["path_status"]="not_evaluated";row["via"]=json::array();
      if(row.value("upper",false)) {  // lane supports2: the way down from an upper storey's column
        const Reach r=columnReach(index,0);
        row["status"]=!r.ok?"missing":r.viaBeam?"on_beam":"detected";
        row["reason"]=r.ok?std::string():r.text;
        row["path"]=r.text;row["carried_by"]=r.beams;row["beam_span"]=r.span;
        if(r.ok && r.cantilever) {  // lane wallsfirst3
          row["cantilever"]=true;
          row["cantilever_open"]="跳ね出し梁の断面・たわみと、家の中の側の端の浮き上がり（引き抜き）は、ここでは見ていません（未評価）。断面は check_beams（画面は「横架材の検討」）、浮き上がりと仕口は設計者が確かめます";
        }
        row["path_status"]=r.ok?"geometry_detected":"needs_review";
        const std::string status=row["status"];counts[status]=counts.value(status,0)+1;rows.push_back(row);
        continue;
      }
      if(row["status"]!="not_evaluated") {
        row["path_status"]="needs_review";
        if(row["status"]=="detected") {
          bool fresh=true;
          for(const auto& c:row["candidates"]) if(c["coverage_ratio"].get<double>()>=1-1e-6) {
            if(c["role"]=="sill") {
              const auto it=std::find_if(members.begin(),members.end(),[&](const auto& m){return m.object->id==c["id"];});
              const auto s=cache.at(static_cast<std::size_t>(std::distance(members.begin(),it)));
              row["via"].push_back(s);if(s["status"]!="detected") fresh=false;
              for(const auto& f:s["candidates"]) if(!f["plan_status"].is_null() && f["plan_status"]!="current") fresh=false;
            } else if(!c["plan_status"].is_null() && c["plan_status"]!="current") fresh=false;
          }
          row["path_status"]=fresh?"geometry_detected":"needs_review";
        }
      }
      const std::string status=row["status"];counts[status]=counts.value(status,0)+1;rows.push_back(row);
    }
    return json{{"version","foundation-supports-1"},{"sequence",d.sequence()},
      {"source_signature",codec::sha256Hex(stamps.dump()+plans.dump()+opt.dump()+d.settings().floorPostProducts)},
      {"tolerance_mm",tolerance},{"search_depth_mm",depth},{"pair_budget",budget},{"tested_pairs",tested},
      {"incomplete",exhausted},{"rows",rows},{"counts",counts},{"unassessed_supports",unassessed},{"verified",false},
      {"notice","実形状の下面と支持面の重なり・高さの診断です。接合・アンカー・パッキン実体・支持耐力・地盤は未照査です。部分支持を合算して全面支持とは扱いません。"}}.dump();
  } catch(const Standard_Failure& e) {return Result<std::string>::failure(kernelMessage(e));}
    catch(const std::exception& e) {return Result<std::string>::failure(e.what());}
}
std::pair<double, double> floorPostHeights(const doc::Document& d) {
  std::vector<Bnd_Box> girders;
  std::vector<std::pair<Bnd_Box, TopoDS_Shape>> floors;  // (a mat with its stems is one solid: its box tells the stems' top)
  for (const auto& o : d.objects()) {
    const std::string kind = attribute(o, d, "kind");
    if (kind != "floor_girder" && !concrete(kind)) continue;
    const auto shape = d.worldShape(o);
    if (shape.IsNull()) continue;
    const auto box = geom::exactBounds(shape);
    if (box.IsVoid()) continue;
    if (kind == "floor_girder") girders.push_back(box);
    else floors.emplace_back(box, shape);
  }
  double least = 1e300, greatest = -1e300;
  for (const auto& o : d.objects()) {
    if (!Modeler::isSteelFloorPost(d, o)) continue;
    const auto shape = d.worldShape(o);
    if (shape.IsNull()) continue;
    const auto box = geom::exactBounds(shape);
    if (box.IsVoid()) continue;
    const double x = (box.CornerMin().X() + box.CornerMax().X()) / 2, y = (box.CornerMin().Y() + box.CornerMax().Y()) / 2;
    const auto over = [&](const Bnd_Box& b) {
      return b.CornerMin().X() <= x + 1e-3 && b.CornerMax().X() >= x - 1e-3 && b.CornerMin().Y() <= y + 1e-3 && b.CornerMax().Y() >= y - 1e-3;
    };
    double girder = 1e300, ground = -1e300;
    for (const auto& g : girders)
      if (over(g) && g.CornerMin().Z() > box.CornerMin().Z()) girder = std::min(girder, g.CornerMin().Z());
    if (girder > 1e299) continue;
    for (const auto& [bounds, solid] : floors) {
      if (!over(bounds) || bounds.CornerMin().Z() > girder - 1) continue;
      IntCurvesFace_ShapeIntersector down;
      down.Load(solid, 1e-6);
      down.Perform(gp_Lin(gp_Pnt(x, y, girder), gp::DZ().Reversed()), 1.0, 1e5);
      if (!down.IsDone()) continue;
      for (int i = 1; i <= down.NbPnt(); ++i) ground = std::max(ground, down.Pnt(i).Z());
    }
    if (ground < -1e299) continue;
    least = std::min(least, girder - ground);
    greatest = std::max(greatest, girder - ground);
  }
  return greatest < 0 ? std::pair<double, double>{0, 0} : std::pair<double, double>{least, greatest};
}

// Lane permitspeed (docs/lanes/permitspeed.md): stage 8 of the permit workflow asks for it twice (the foundation's rows and
// the beams under the upper columns), about 1 s each on 例題H: kept with the document while it is the same (Document::kept).
Result<std::string> foundationSupports(const doc::Document& d, const std::string& options) {
  auto made = d.keptButDevices<Result<std::string>>("foundation_supports:" + options, [&] { return foundationSupportsMade(d, options); });
  if (!made) return made;
  // Lane blankwalk2: the sequence it says is the document's now (devices may have been put since it was worked out).
  std::string text = made.value();
  static const std::string key = "\"sequence\":";
  if (const std::size_t at = text.find(key); at != std::string::npos) {
    const std::size_t from = at + key.size(), to = text.find_first_not_of("0123456789", from);
    text.replace(from, (to == std::string::npos ? text.size() : to) - from, std::to_string(d.sequence()));
  }
  return text;
}
}
