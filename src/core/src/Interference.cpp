// Lane smalltools (docs/lanes/smalltools.md): see sbr/Interference.h.
#include "sbr/Interference.h"

#include <BRepAlgoAPI_Common.hxx>
#include <BRepBndLib.hxx>
#include <BRepGProp.hxx>
#include <Bnd_Box.hxx>
#include <Bnd_OBB.hxx>
#include <GProp_GProps.hxx>
#include <Message_ProgressIndicator.hxx>
#include <Message_ProgressScope.hxx>
#include <Standard_Handle.hxx>
#include <TopExp_Explorer.hxx>
#include <TopTools_ListOfShape.hxx>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <map>
#include <optional>
#include <set>
#include <stdexcept>

#include "sbr/ConvexOverlap.h"
#include "sbr/Types.h"
#include "sbr/doc/Document.h"

namespace sbr::interference {
namespace {
using json = nlohmann::json;
using doc::Document;
using doc::Object;

std::string attr(const Object& o, const std::string& key) {
  const auto it = o.attributes.find(key);
  return it == o.attributes.end() ? std::string() : it->second;
}
bool isFrame(const Object& o) { return attr(o, "material_class") == "timber" && attr(o, "display_only") != "true"; }

bool matches(const Object& o, const std::string& matcher) {
  const std::string kind = attr(o, "kind");
  const std::string cls = attr(o, "material_class");
  if (matcher == "frame") return isFrame(o);
  if (matcher == "hardware") return cls == "steel";
  if (matcher == "foundation") return kind.rfind("foundation_", 0) == 0 || cls == "rc" || cls == "fill";
  if (matcher.rfind("kind:", 0) == 0) return kind == matcher.substr(5);
  if (matcher.rfind("role:", 0) == 0) return isFrame(o) && kind == matcher.substr(5);
  return false;
}
bool matchesAny(const Object& o, const std::vector<std::string>& matchers) {
  return std::any_of(matchers.begin(), matchers.end(), [&](const std::string& m) { return matches(o, m); });
}

// Lane fuzz1: ends one Boolean at the check's time limit (two shapes of hundreds of faces took minutes alone).
class Deadline : public Message_ProgressIndicator {
 public:
  explicit Deadline(double seconds)
      : end_(std::chrono::steady_clock::now() + std::chrono::milliseconds(static_cast<long long>(std::min(seconds, 1e6) * 1000))) {}
  Standard_Boolean UserBreak() override { return over() ? Standard_True : Standard_False; }
  bool over() const { return std::chrono::steady_clock::now() >= end_; }

 protected:
  void Show(const Message_ProgressScope&, const Standard_Boolean) override {}

 private:
  std::chrono::steady_clock::time_point end_;
};

struct Item {
  const Object* object = nullptr;
  TopoDS_Shape shape;
  Bnd_Box bounds;
  bool inScope = true;
  std::optional<Bnd_OBB> oriented;
  std::optional<std::optional<construction::ConvexSolid>> convex;
};

const Bnd_OBB& orientedOf(Item& item) {
  if (!item.oriented) {
    Bnd_OBB box;
    try {
      BRepBndLib::AddOBB(item.shape, box, false, true, false);
    } catch (...) {
      box = Bnd_OBB();
    }
    if (!box.IsVoid()) {
      const double e = tolerance::kLinear / 2;
      box = Bnd_OBB(gp_Pnt(box.Center()), gp_Dir(box.XDirection()), gp_Dir(box.YDirection()), gp_Dir(box.ZDirection()),
                    std::max(0.0, box.XHSize() - e), std::max(0.0, box.YHSize() - e), std::max(0.0, box.ZHSize() - e));
    }
    item.oriented = box;
  }
  return *item.oriented;
}
const std::optional<construction::ConvexSolid>& convexOf(Item& item) {
  if (!item.convex) {
    try {
      item.convex = construction::convexSolid(item.shape);
    } catch (...) {
      item.convex = std::optional<construction::ConvexSolid>();
    }
  }
  return *item.convex;
}

json point(double x, double y, double z) {
  const auto r = [](double v) { return std::round(v * 10) / 10; };
  return json::array({r(x), r(y), r(z)});
}

std::string kindOf(const Object& o) {
  const std::string kind = attr(o, "kind");
  return kind.empty() ? std::string(doc::toString(o.kind())) : kind;
}

}  // namespace

const std::vector<Allowance>& interferenceAllowances() {
  // Each row: pairs drawn overlapping on purpose. Kept small; a pair not here that overlaps is a clash to look at.
  static const std::vector<Allowance> table = {
      {"AL-01", {"hardware"}, {"frame", "hardware"},
       "金物（アンカーボルト・羽子板ボルト・筋かいプレートなど）は、木材に留めて食い込む形で描く。同じ仕口の金物どうしも重ねて描く"},
      {"AL-02", {"hardware"}, {"foundation"}, "アンカーボルト・ホールダウン金物は基礎に埋め込んで描く"},
      {"AL-03", {"hardware"}, {"kind:wall", "kind:slab", "kind:roof"},
       "金物は壁・床・屋根の層の中にある部材に付くので、その層と重なる"},
      {"AL-04", {"frame"}, {"kind:wall"},
       "壁の形は軸組（柱・間柱・筋かい・土台・胴差・桁・まぐさ・窓台）を包んで描く（壁の中の部材、壁の上下の横架材）"},
      {"AL-05", {"frame"}, {"kind:slab"}, "床の形は床組（床梁・根太・床板・胴差）と、床を通る柱の所を含んで描く"},
      {"AL-06", {"frame"}, {"kind:roof"}, "屋根の形は小屋組（垂木・母屋・棟木・軒桁・小屋束）と重ねて描く"},
      {"AL-07", {"role:sill", "role:floor_post"}, {"foundation"},
       "土台・床束は基礎の上に載せて描く（据わりの所が基礎の形と重なる）"},
      {"AL-08", {"foundation"}, {"foundation"},
       "基礎の部分（立上り・底盤・防湿・埋め戻し・土間）は 1 つの基礎を層に分けて描いた物"},
      {"AL-09", {"kind:entrance_step"}, {"kind:entrance_step"},
       "上がり框の材どうしは、隅で重ねて描く（1 つの框の留め・相欠き）"},
  };
  return table;
}

Options optionsFromJson(const json& a) {
  Options o;
  if (a.contains("ids")) {
    const json& v = a.at("ids");
    if (v.is_string()) {
      o.ids.push_back(v.get<std::string>());
    } else if (v.is_array()) {
      for (const json& id : v) {
        if (!id.is_string()) throw std::runtime_error("'ids' must be a list of object ids");
        o.ids.push_back(id.get<std::string>());
      }
    } else {
      throw std::runtime_error("'ids' must be a list of object ids");
    }
  }
  if (a.contains("against")) {
    const std::string against = a.at("against").is_string() ? a.at("against").get<std::string>() : std::string();
    if (against != "selection" && against != "model") throw std::runtime_error("'against' must be selection or model");
    o.againstModel = against == "model";
  }
  if (a.contains("include_hidden")) {
    if (!a.at("include_hidden").is_boolean()) throw std::runtime_error("'include_hidden' must be true or false");
    o.includeHidden = a.at("include_hidden").get<bool>();
  }
  if (a.contains("min_volume")) {
    if (!a.at("min_volume").is_number() || a.at("min_volume").get<double>() < 0)
      throw std::runtime_error("'min_volume' must be a number of 0 or more (mm3)");
    o.minVolume = a.at("min_volume").get<double>();
  }
  if (a.contains("limit")) {
    if (!a.at("limit").is_number_integer() || a.at("limit").get<int>() < 1)
      throw std::runtime_error("'limit' must be a whole number of 1 or more");
    o.limit = a.at("limit").get<int>();
  }
  if (a.contains("time_limit_s")) {
    if (!a.at("time_limit_s").is_number() || !(a.at("time_limit_s").get<double>() > 0))
      throw std::runtime_error("'time_limit_s' must be a number over 0 (seconds)");
    o.timeLimitS = a.at("time_limit_s").get<double>();
  }
  return o;
}

json checkInterference(const Document& d, const Options& options) {
  // The scope: every object under the ids given.
  std::set<doc::ObjectId> scope;
  for (const doc::ObjectId& id : options.ids) {
    if (!d.find(id)) throw std::runtime_error("no object with id '" + id + "'");
    for (const doc::ObjectId& s : d.subtree(id)) scope.insert(s);
    scope.insert(id);
  }
  std::vector<Item> items;
  items.reserve(d.objects().size());
  long long hidden = 0, displayOnly = 0, notSolid = 0;
  for (const Object& o : d.objects()) {
    const auto kind = o.kind();
    if (o.isContainer() || kind == doc::ObjectKind::Annotation || kind == doc::ObjectKind::Guide ||
        kind == doc::ObjectKind::Image || kind == doc::ObjectKind::Curve || kind == doc::ObjectKind::Face ||
        kind == doc::ObjectKind::Empty)
      continue;
    if (!options.includeHidden && !d.isVisible(o.id)) {
      ++hidden;
      continue;
    }
    if (attr(o, "display_only") == "true") {
      ++displayOnly;
      continue;
    }
    TopoDS_Shape shape = d.worldShape(o);
    if (shape.IsNull() || !TopExp_Explorer(shape, TopAbs_SOLID).More()) {
      ++notSolid;
      continue;
    }
    Item item;
    item.object = &o;
    item.shape = shape;
    item.bounds = d.worldBounds(o);
    if (item.bounds.IsVoid()) continue;
    item.inScope = scope.empty() || scope.count(o.id) > 0;
    items.push_back(std::move(item));
  }
  const long long inScope = std::count_if(items.begin(), items.end(), [](const Item& i) { return i.inScope; });
  const bool among = !scope.empty() && !options.againstModel && inScope >= 2;
  // Pairs whose boxes overlap: a sweep along X (as COM-01).
  struct Span {
    std::size_t index;
    double x0, y0, z0, x1, y1, z1;
  };
  std::vector<Span> spans;
  for (std::size_t k = 0; k < items.size(); ++k) {
    Span s{k};
    items[k].bounds.Get(s.x0, s.y0, s.z0, s.x1, s.y1, s.z1);
    spans.push_back(s);
  }
  std::sort(spans.begin(), spans.end(), [](const Span& a, const Span& b) { return a.x0 < b.x0; });

  const auto& allowances = interferenceAllowances();
  std::map<std::string, long long> allowedBy;
  long long boxOverlap = 0, apart = 0, computed = 0, com01 = 0, allowed = 0, small = 0, notReached = 0;
  double spentSeconds = 0;
  json clashes = json::array(), notEvaluated = json::array();
  struct Found {
    double volume;
    json row;
  };
  std::vector<Found> found;
  for (std::size_t p = 0; p < spans.size(); ++p) {
    const Span& sa = spans[p];
    for (std::size_t q = p + 1; q < spans.size() && spans[q].x0 < sa.x1 - tolerance::kLinear; ++q) {
      const Span& sb = spans[q];
      Item& a = items[sa.index];
      Item& b = items[sb.index];
      if (among ? !(a.inScope && b.inScope) : !(a.inScope || b.inScope)) continue;
      const double x = std::max(sa.x0, sb.x0), y = std::max(sa.y0, sb.y0), z = std::max(sa.z0, sb.z0),
                   X = std::min(sa.x1, sb.x1), Y = std::min(sa.y1, sb.y1), Z = std::min(sa.z1, sb.z1);
      if (X - x <= tolerance::kLinear || Y - y <= tolerance::kLinear || Z - z <= tolerance::kLinear) continue;
      ++boxOverlap;
      const Object& oa = *a.object;
      const Object& ob = *b.object;
      if (isFrame(oa) && isFrame(ob)) {
        ++com01;
        continue;
      }
      const Allowance* rule = nullptr;
      for (const Allowance& r : allowances) {
        if ((matchesAny(oa, r.a) && matchesAny(ob, r.b)) || (matchesAny(ob, r.a) && matchesAny(oa, r.b))) {
          rule = &r;
          break;
        }
      }
      if (rule) {
        ++allowed;
        ++allowedBy[rule->id];
        continue;
      }
      {
        const Bnd_OBB& ba = orientedOf(a);
        const Bnd_OBB& bb = orientedOf(b);
        if (!ba.IsVoid() && !bb.IsVoid() && ba.IsOut(bb)) {
          ++apart;
          continue;
        }
      }
      if (spentSeconds >= options.timeLimitS) {  // lane fuzz1: house upon house took over 15 minutes
        ++notReached;
        continue;
      }
      struct Timed {
        double& total;
        std::chrono::steady_clock::time_point from;
        ~Timed() { total += std::chrono::duration<double>(std::chrono::steady_clock::now() - from).count(); }
      } timed{spentSeconds, std::chrono::steady_clock::now()};
      ++computed;
      double volume = 0;
      Bnd_Box overlap;
      std::string method;
      gp_Pnt center;
      const auto& ca = convexOf(a);
      const auto& cb = ca ? convexOf(b) : ca;
      if (ca && cb) {
        const auto shared = construction::convexOverlap(*ca, *cb);
        volume = shared.volume;
        for (const gp_Pnt& pt : shared.points) overlap.Add(pt);
        method = "convex";
      } else {
        try {
          TopTools_ListOfShape arguments, tools;
          arguments.Append(a.shape);
          tools.Append(b.shape);
          BRepAlgoAPI_Common common;
          common.SetArguments(arguments);
          common.SetTools(tools);
          common.SetNonDestructive(true);
          // (Never less than a second: the first pair is always looked at.)
          const Handle(Deadline) deadline = new Deadline(std::max(1.0, options.timeLimitS - spentSeconds));
          common.Build(deadline->Start());
          if (deadline->over() && (!common.IsDone() || common.HasErrors() || common.Shape().IsNull())) {
            --computed;
            ++notReached;
            continue;
          }
          if (!common.IsDone() || common.HasErrors()) {
            notEvaluated.push_back({{"a", oa.id}, {"b", ob.id}, {"reason", "boolean_failed"},
                                    {"message", "この 2 つの重なりの形状演算ができませんでした（未評価）"}});
            continue;
          }
          GProp_GProps props;
          BRepGProp::VolumeProperties(common.Shape(), props);
          volume = std::abs(props.Mass());
          if (volume > 0) center = props.CentreOfMass();
          BRepBndLib::Add(common.Shape(), overlap);
          method = "boolean";
        } catch (...) {
          notEvaluated.push_back({{"a", oa.id}, {"b", ob.id}, {"reason", "boolean_failed"},
                                  {"message", "この 2 つの重なりの形状演算ができませんでした（未評価）"}});
          continue;
        }
      }
      if (volume < options.minVolume || overlap.IsVoid()) {
        if (volume > 0) ++small;
        continue;
      }
      double x0, y0, z0, x1, y1, z1;
      overlap.Get(x0, y0, z0, x1, y1, z1);
      if (method == "convex") center = gp_Pnt((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2);
      json row{{"a", oa.id},
               {"b", ob.id},
               {"a_name", oa.name},
               {"b_name", ob.name},
               {"a_kind", kindOf(oa)},
               {"b_kind", kindOf(ob)},
               {"volume_mm3", std::round(volume)},
               {"center", point(center.X(), center.Y(), center.Z())},
               {"bounds", {{"min", point(x0, y0, z0)}, {"max", point(x1, y1, z1)}}},
               {"method", method}};
      found.push_back({volume, std::move(row)});
    }
  }
  // Lane fuzz1: by the volume as told, then by the ids: many are alike to the last digits, and came in another order (or not
  // within the limit) when the same file was opened again.
  std::stable_sort(found.begin(), found.end(), [](const Found& l, const Found& r) {
    const double lv = std::round(l.volume), rv = std::round(r.volume);
    if (lv != rv) return lv > rv;
    return std::pair(l.row["a"].get_ref<const std::string&>(), l.row["b"].get_ref<const std::string&>()) <
           std::pair(r.row["a"].get_ref<const std::string&>(), r.row["b"].get_ref<const std::string&>());
  });
  for (std::size_t k = 0; k < found.size() && static_cast<int>(k) < options.limit; ++k) clashes.push_back(found[k].row);
  json allowedRows = json::array();
  for (const Allowance& r : allowances)
    allowedRows.push_back({{"id", r.id}, {"a", r.a}, {"b", r.b}, {"reason", r.reason}, {"pairs", allowedBy[r.id]}});
  return json{
      {"clashes", clashes},
      {"count", found.size()},
      {"listed", clashes.size()},
      {"scope", scope.empty() ? "model" : among ? "selection" : "selection_against_model"},
      {"checked_objects", items.size()},
      {"objects_in_scope", inScope},
      {"pairs",
       {{"box_overlap", boxOverlap},
        {"apart", apart},
        {"computed", computed},
        {"covered_by_com01", com01},
        {"allowed", allowed},
        {"below_min_volume", small}}},
      {"allowed", allowedRows},
      {"not_solid", notSolid},
      {"skipped", {{"hidden", hidden}, {"display_only", displayOnly}}},
      {"not_evaluated", notEvaluated},
      {"time_limit",
       {{"seconds", options.timeLimitS},
        {"pairs_not_checked", notReached},
        {"message", notReached == 0 ? std::string()
                                    : "時間の上限に届き、" + std::to_string(notReached) +
                                          " 組は見ていません（未評価）。ids で見る物をしぼるか、time_limit_s を延ばします"}}},
      {"min_volume_mm3", options.minVolume},
      {"sequence", d.sequence()},
      {"note",
       "形の重なりだけを見ます（耐力・納まりの合否ではありません）。木造の架構の部材どうしは check_structure の COM-01 が見ます。"
       "表（allowed）の組は、わざと重ねて描く組なので計算しません"}};
}

}  // namespace sbr::interference
