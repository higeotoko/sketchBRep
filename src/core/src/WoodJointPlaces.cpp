// See WoodJointPlaces.h.
#include "sbr/doc/WoodJointPlaces.h"

#include <algorithm>
#include <cmath>
#include <set>

#include <BRep_Tool.hxx>
#include <Bnd_Box.hxx>
#include <TopAbs_ShapeEnum.hxx>
#include <TopExp.hxx>
#include <TopExp_Explorer.hxx>
#include <TopoDS.hxx>
#include <TopoDS_Vertex.hxx>
#include <gp_Trsf.hxx>
#include <gp_Vec.hxx>

#include "PrecutTables.h"
#include "sbr/FrameJoints.h"
#include "sbr/doc/ColumnCheck.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/StandardSpecs.h"

namespace sbr::doc {
namespace {
using json = nlohmann::json;
constexpr char kKey[] = "wood_joints", kPlaces[] = "places";
constexpr double kReach = 700;  // a post farther than this from a joint is not the one it is cut past
std::string attr(const Object& o, const char* key) {
  const auto it = o.attributes.find(key);
  return it == o.attributes.end() ? std::string() : it->second;
}
std::string mm(double v) { return std::to_string(std::lround(v)); }
json keptAll(const Document& document) {
  const std::string& kept = document.settings().projectOutline;
  if (kept.find(kKey) == std::string::npos) return json::object();
  const json all = json::parse(kept, nullptr, false);
  return all.is_object() && all.contains(kKey) && all.at(kKey).is_object() ? all.at(kKey) : json::object();
}
std::map<std::string, WoodJointOwn> ownOf(const Document& document) {
  std::map<std::string, WoodJointOwn> out;
  const json all = keptAll(document);
  if (!all.contains(kPlaces) || !all.at(kPlaces).is_object()) return out;
  for (const auto& [key, j] : all.at(kPlaces).items()) {
    if (!j.is_object()) continue;
    WoodJointOwn own;
    if (j.contains("values") && j.at("values").is_object())
      for (const auto& [field, v] : j.at("values").items())
        if (v.is_string() && woodJointField(field)) own.values[field] = v.get<std::string>();
    if (j.contains("source") && j.at("source").is_string()) own.source = j.at("source").get<std::string>();
    if (j.contains("marks") && j.at("marks").is_object())
      for (const auto& [field, m] : j.at("marks").items())
        if (m.is_object() && own.values.count(field) && m.contains("value") && m.at("value") == own.values.at(field)) own.marks[field] = m;
    if (!own.values.empty()) out[key] = std::move(own);
  }
  return out;
}
json textOf(const std::map<std::string, WoodJointOwn>& all) {
  json out = json::object();
  for (const auto& [key, own] : all) {
    if (own.values.empty()) continue;
    json j = {{"values", own.values}};
    if (!own.source.empty()) j["source"] = own.source;
    if (!own.marks.empty()) j["marks"] = own.marks;
    out[key] = std::move(j);
  }
  return out;
}
bool isKind(const std::string& field) { return field.size() > 5 && field.compare(field.size() - 5, 5, "_kind") == 0; }
bool isUpper(const std::string& field) { return field.size() > 6 && field.compare(field.size() - 6, 6, "_upper") == 0; }
// A straight timber as it lies, its frame turned any way: its run on the plan and what it covers along it, across it and in height.
struct Run {
  double ux = 1, uy = 0;
  double s0 = 1e300, s1 = -1e300, t0 = 1e300, t1 = -1e300, z0 = 1e300, z1 = -1e300;
  double along(double x, double y) const { return x * ux + y * uy; }
  double across(double x, double y) const { return -x * uy + y * ux; }
};
Run runOf(const Document& document, const Object& o, const Run* as = nullptr) {
  Run r;
  const gp_Trsf world = document.worldTransform(o);
  if (as) {
    r.ux = as->ux, r.uy = as->uy;
  } else {
    double longest = 0;
    for (TopExp_Explorer e(o.shape, TopAbs_EDGE); e.More(); e.Next()) {
      TopoDS_Vertex a, b;
      TopExp::Vertices(TopoDS::Edge(e.Current()), a, b);
      if (a.IsNull() || b.IsNull()) continue;
      const gp_Vec v = gp_Vec(BRep_Tool::Pnt(a), BRep_Tool::Pnt(b)).Transformed(world);
      if (const double l = std::hypot(v.X(), v.Y()); l > longest + 1e-6) longest = l, r.ux = v.X() / l, r.uy = v.Y() / l;
    }
    if (r.ux < -1e-9 || (std::abs(r.ux) <= 1e-9 && r.uy < 0)) r.ux = -r.ux, r.uy = -r.uy;
  }
  for (TopExp_Explorer e(o.shape, TopAbs_VERTEX); e.More(); e.Next()) {
    const gp_Pnt p = BRep_Tool::Pnt(TopoDS::Vertex(e.Current())).Transformed(world);
    const double s = r.along(p.X(), p.Y()), t = r.across(p.X(), p.Y());
    r.s0 = std::min(r.s0, s), r.s1 = std::max(r.s1, s), r.t0 = std::min(r.t0, t), r.t1 = std::max(r.t1, t), r.z0 = std::min(r.z0, p.Z()), r.z1 = std::max(r.z1, p.Z());
  }
  return r;
}
struct Post {
  const Object* object;
  double x, y, z0, z1;  // its middle on the plan
};
std::vector<WoodJointPlace> read(const Document& document) {
  std::vector<WoodJointPlace> out;
  const auto marks = jointMarksInMembers(document);
  if (marks.empty()) return out;
  static const std::set<std::string> kBeams{"floor_girder", "rim_beam", "floor_beam", "eave_beam", "roof_beam", "ridge", "purlin"};
  std::vector<Post> posts;
  std::set<std::string> frames;  // their groups' names
  std::map<std::string, int> named;  // a joint's frame_key -> how many have it (a copied frame's are the same)
  for (const Object& o : document.objects()) {
    const std::string kind = attr(o, "kind");
    if (const doc::Object* g = kind == "joint" ? document.find(o.parent) : nullptr) {
      while (g && !g->parent.empty() && document.find(g->parent)) g = document.find(g->parent);
      frames.insert(g->name);
    }
    if (kind == "joint") ++named[attr(o, "frame_key")];
    if ((kind != "column" && kind != "through_column" && kind != "roof_post") || o.shape.IsNull() || attr(o, "display_only") == "true") continue;
    const Bnd_Box b = document.worldBounds(o);
    if (b.IsVoid()) continue;
    const gp_Pnt lo = b.CornerMin(), hi = b.CornerMax();
    posts.push_back({&o, (lo.X() + hi.X()) / 2, (lo.Y() + hi.Y()) / 2, lo.Z(), hi.Z()});
  }
  const WoodJoints building = woodJointsOf(document);
  const auto owns = ownOf(document);
  const bool chosen = !document.settings().frameJoints.empty() && document.settings().frameJoints != "{}";
  const json rows = chosen ? construction::jointSpecs(document) : json(), input = chosen ? construction::frameJointsInput(document) : json();
  const std::string specs = structuralSpecsOf(document).joints;
  std::map<std::string, std::string> names;
  for (const auto& [id, joints] : marks) {
    const Object* o = document.find(id);
    if (!o) continue;
    const std::string role = attr(*o, "kind");
    if (role != "sill" && !kBeams.count(role)) continue;
    const Run run = runOf(document, *o);
    if (run.s1 < run.s0) continue;
    if (!names.count(role)) names[role] = construction::timberRoleName(document, role);
    for (const JointMark& mark : joints) {
      WoodJointPlace p;
      p.joint = mark.id, p.member = id, p.role = role, p.roleName = names.at(role), p.at = mark.at;
      p.group = role == "sill" ? "sill_splice" : "beam_splice";
      p.visible = document.isVisible(id);
      p.w = std::round((run.t1 - run.t0) * 10) / 10, p.d = std::round((run.z1 - run.z0) * 10) / 10;
      std::string level;
      double nearest = 1e300;
      for (const FloorLevel& l : document.settings().levels)
        if (const double off = std::abs(l.elevation - run.z1); off < nearest) nearest = off, level = l.name;
      if (frames.size() == 1 && level.rfind(*frames.begin() + " ", 0) == 0) level = level.substr(frames.begin()->size() + 1);  // 「木造架構 1 2FL」, the only frame
      p.where = p.roleName + " " + (role == "sill" || level.empty() ? std::string() : level + " ") + gridPlace(document, mark.at.X(), mark.at.Y());
      // The post by it: under a beam, on a sill.
      double least = kReach;
      const Post* by = nullptr;
      for (const Post& c : posts) {
        const double along = std::abs(run.along(c.x, c.y) - run.along(mark.at.X(), mark.at.Y())), across = run.across(c.x, c.y) - (run.t0 + run.t1) / 2;
        const bool meets = role == "sill" ? std::abs(c.z0 - run.z1) < 40 : c.z0 < run.z0 - 100 && c.z1 > run.z0 - 40;
        if (meets && std::abs(across) < 60 && along < least) least = along, by = &c;
      }
      if (by) {
        const Run own = runOf(document, *by->object, &run);
        p.postName = attr(*by->object, "kind") == "roof_post" ? "小屋束" : "柱";
        p.offset = least, p.post = std::round((own.s1 - own.s0) * 10) / 10;
      }
      // Its own values: a copy's by its own id once it was given any, else those it was copied with.
      const std::string name = attr(*document.find(mark.id), "frame_key"), byId = "id:" + mark.id;
      p.key = owns.count(byId) || name.empty() || named[name] > 1 ? byId : name;
      if (const auto it = owns.find(owns.count(byId) ? byId : name); it != owns.end()) p.own = it->second;

      const auto choice = chosen ? construction::jointChoice(rows, input, construction::memberJointKey(*o), role, "splice") : std::nullopt;
      std::string whole;  // the member's own choice
      if (choice && choice->entry.value("use", std::string()) == "splice") {
        p.fastening = choice->entry.value("name", std::string());
        p.product = choice->input.value("product", std::string());
        if (choice->where == "member") whole = p.fastening;
      }
      const std::string kindField = p.group + "_kind", given = building.words(kindField);
      const auto ownKind = p.own.values.find(kindField);
      const auto told = [&](const std::string& other, const std::string& what) {
        if (woodJointFormsDiffer(p.kind.words, other)) p.kind.conflict += (p.kind.conflict.empty() ? "" : "、") + what + "は「" + other + "」";
      };
      if (ownKind != p.own.values.end()) p.kind.words = ownKind->second, p.kind.from = "place", told(whole, "部材に選んだ継手");
      else if (!whole.empty()) p.kind.words = whole, p.kind.from = "member";
      else if (!given.empty()) p.kind.words = given, p.kind.from = "given", told(p.fastening, "部材に選んだ継手"), told(specs, "構造の仕様");
      else if (!p.fastening.empty()) p.kind.words = p.fastening, p.kind.from = "members", told(specs, "構造の仕様");
      else if (woodJointFormTold(specs)) p.kind.words = specs, p.kind.from = "specs";
      // The building's sizes are of the building's kind: another kind's are not taken for this one.
      const bool same = given.empty() || p.kind.words.empty() || !woodJointFormsDiffer(p.kind.words, given);
      for (const WoodJointField& f : woodJointFields()) {
        if (f.group != p.group) continue;
        if (const auto it = p.own.values.find(f.key); it != p.own.values.end()) {
          // Lane codereview19: given while the joint was of another kind (the building's, changed since): not a size of this one.
          if (isKind(f.key) || p.kind.words.empty() || woodJointFieldOf(f, p.kind.words)) p.joints.values[f.key] = it->second;
          else p.own.marks.erase(f.key), p.kind.conflict += (p.kind.conflict.empty() ? "" : "、") + std::string("この所の値は「") + f.label + " " + it->second + "」";
        } else if (isKind(f.key) ? p.kind.from == "given" : same && woodJointFieldOf(f, p.kind.words))
          if (const std::string v = building.words(f.key); !v.empty()) p.joints.values[f.key] = v;
        if (!isKind(f.key) && !isUpper(f.key) && !p.kind.words.empty() && woodJointFieldOf(f, p.kind.words) && !p.joints.values.count(f.key)) p.open.push_back(f.label);
      }
      out.push_back(std::move(p));
    }
  }
  std::stable_sort(out.begin(), out.end(), [](const WoodJointPlace& a, const WoodJointPlace& b) {
    if (a.group != b.group) return a.group > b.group;  // the sills first
    if (std::abs(a.at.Z() - b.at.Z()) > 300) return a.at.Z() < b.at.Z();
    if (a.role != b.role) return a.role < b.role;
    return std::abs(a.at.X() - b.at.X()) > 1 ? a.at.X() < b.at.X() : a.at.Y() < b.at.Y();
  });
  return out;
}
}  // namespace

std::string WoodJointPlace::sizes() const {
  std::string out;
  for (const WoodJointField& f : woodJointFields())
    if (const std::string v = joints.words(f.key); f.group == group && !isKind(f.key) && !v.empty()) out += (out.empty() ? "" : "・") + (f.brief.empty() ? v : f.brief + " " + v);
  return out;
}
std::string WoodJointPlace::words() const {
  const std::string rest = sizes();
  const std::string name = kind.words.empty() || kind.from == "specs" ? std::string() : kind.words + (kind.from == "members" || kind.from == "member" ? "（部材に選んだ継手）" : "");
  return name + (name.empty() || rest.empty() ? "" : "・") + rest;
}

std::vector<WoodJointPlace> woodJointPlaces(const Document& document) {
  return document.kept<std::vector<WoodJointPlace>>("wood_joint_places", [&document] { return read(document); });
}

std::vector<WoodJointAlike> woodJointsAlike(const std::vector<WoodJointPlace>& places, const std::string& group) {
  std::vector<WoodJointAlike> out;
  std::vector<std::string> keys;
  for (std::size_t k = 0; k < places.size(); ++k) {
    const WoodJointPlace& p = places[k];
    if (p.group != group) continue;
    const std::string key = p.kind.words + "|" + p.kind.from + "|" + p.kind.conflict + "|" + p.sizes() + "|" + p.fastening + "|" + p.product;
    auto it = std::find(keys.begin(), keys.end(), key);
    if (it == keys.end()) keys.push_back(key), out.push_back({}), it = keys.end() - 1;
    out[static_cast<std::size_t>(it - keys.begin())].at.push_back(k);
  }
  std::stable_sort(out.begin(), out.end(), [](const WoodJointAlike& a, const WoodJointAlike& b) { return a.at.size() > b.at.size(); });
  return out;
}

std::string woodJointPlacesWords(const std::vector<WoodJointPlace>& places, const std::vector<std::size_t>& at, std::size_t most) {
  std::string out;
  for (std::size_t k = 0; k < at.size() && k < most; ++k) out += (k > 0 ? "、" : "") + places[at[k]].where;
  if (at.size() > most) out += " ほか " + std::to_string(at.size() - most) + " か所";
  return out;
}

std::string woodJointPlacesStandards(const std::vector<WoodJointPlace>& places, const std::string& group, const std::vector<std::size_t>& at) {
  std::vector<std::pair<std::string, int>> items;
  const auto read = [&](const WoodJointPlace& p) {
    if (p.group != group) return;
    for (const auto& [field, m] : p.own.marks) {
      const WoodJointField* f = woodJointField(field);
      const std::string s = f->label + " " + m.value("value", std::string()) + "（" + m.value("at", std::string()) + "）＝" + m.value("source", std::string());
      const auto it = std::find_if(items.begin(), items.end(), [&](const auto& i) { return i.first == s; });
      if (it == items.end()) items.push_back({s, 1});
      else ++it->second;
    }
  };
  if (at.empty()) for (const WoodJointPlace& p : places) read(p);
  else for (const std::size_t k : at) read(places[k]);
  std::string out;
  for (const auto& [s, n] : items) out += (out.empty() ? std::string(woodJointGroupLabel(group)) + "：" : "、") + s + "（" + std::to_string(n) + " か所）";
  return out;
}

std::vector<std::string> woodJointPlacesGone(const Document& document) {
  std::set<std::string> here;
  for (const Object& o : document.objects())
    if (attr(o, "kind") == "joint") here.insert("id:" + o.id), here.insert(attr(o, "frame_key"));
  std::vector<std::string> out;
  for (const auto& [key, own] : ownOf(document))
    if (!here.count(key)) out.push_back(key);
  return out;
}

Status setWoodJointPlaces(Modeler& modeler, const WoodJointPlacesEdit& edit) {
  const Document& document = modeler.document();
  const std::vector<WoodJointPlace> places = woodJointPlaces(document);
  auto owns = ownOf(document);
  const auto before = owns;
  if (edit.dropGone)
    for (const std::string& key : woodJointPlacesGone(document)) owns.erase(key);
  if (edit.ids.empty() && !edit.dropGone) return Status::failure("継手の印（▽）か、継手のある土台・梁を選びます");
  if (!edit.ids.empty() && !edit.building && edit.values.empty() && edit.rows.empty() && !edit.source) return Status::failure("変える値がありません");
  std::set<std::size_t> picked;
  for (const std::string& id : edit.ids) {
    const Object* o = document.find(id);
    if (!o) return Status::failure("部材がありません: " + id);
    bool any = false;
    const std::string key = attr(*o, "frame_key");
    for (std::size_t k = 0; k < places.size(); ++k) {
      bool here = places[k].joint == id || places[k].member == id;
      // A sill's piece on the other side of the joint.
      if (!here && attr(*o, "kind") == "sill" && places[k].group == "sill_splice") {
        const std::string mark = attr(*document.find(places[k].joint), "frame_key"), run = mark.substr(0, mark.find("/joint/"));
        if (!run.empty() && key.rfind(run + "/", 0) == 0) {
          Bnd_Box b = document.worldBounds(*o);
          b.Enlarge(30.0);
          here = !b.IsOut(places[k].at);
        }
      }
      if (here) picked.insert(k), any = true;
    }
    if (!any) return Status::failure("「" + o->name + "」に、寸法を入れられる継手はありません（土台・大引・胴差・梁・桁・母屋・棟木の継手の印か、その部材を選びます）");
  }
  std::map<std::string, const StandardRow*> rows;
  for (const auto& [field, id] : edit.rows) {
    if (edit.values.count(field)) return Status::failure("「" + field + "」に、値と標準の行の両方があります");
    const auto& table = standardSpecs().rows;
    const auto it = std::find_if(table.begin(), table.end(), [&, one = id](const StandardRow& r) { return r.id == one; });
    if (it == table.end() || it->into != std::string(kKey) + "." + field) return Status::failure("「" + field + "」に入る標準の行「" + id + "」はありません");
    if (it->standing == "law_minimum") return Status::failure("法令の最低の値は、標準として入れられません");
    if (const std::string why = standardRowProblem(*it, standardFacts(document)); !why.empty()) return Status::failure("標準の行「" + id + "」は今は使えません：" + why);
    rows[field] = &*it;
  }
  for (const std::size_t k : picked) {
    const WoodJointPlace& p = places[k];
    // Another object has the same key (a copied frame): each keeps its own from here on.
    if (p.key.rfind("id:", 0) == 0)
      if (const std::string name = attr(*document.find(p.joint), "frame_key"); owns.count(name) && !name.empty()) {
        for (const WoodJointPlace& other : places)
          if (attr(*document.find(other.joint), "frame_key") == name && !owns.count("id:" + other.joint)) owns["id:" + other.joint] = owns.at(name);
        owns.erase(name);
      }
    WoodJointOwn own = owns.count(p.key) ? owns.at(p.key) : WoodJointOwn{};
    if (edit.building) own = {};
    const auto put = [&](const std::string& key, const std::string& given, const StandardRow* row) -> Status {
      const WoodJointField* f = woodJointField(key);
      if (!f) return Status::failure("継手・仕口に「" + key + "」という項目はありません");
      if (f->group != p.group) return Status::failure("「" + std::string(woodJointGroupLabel(f->group)) + "：" + f->label + "」は、「" + p.where + "」（" + woodJointGroupLabel(p.group) + "）に入りません。場所ごとに変えられるのは継手だけです");
      auto v = woodJointValue(*f, given);
      if (!v) return Status::failure(v.error());
      own.marks.erase(key);
      if (v->empty()) own.values.erase(key);
      else own.values[key] = *v;
      if (row) own.marks[key] = {{"value", *v}, {"row", row->id}, {"source", row->source + " " + row->version}, {"at", row->at}, {"url", row->url}};
      return Status::success();
    };
    for (const auto& [key, v] : edit.values)
      if (const Status s = put(key, v, nullptr); !s) return s;
    for (const auto& [key, row] : rows)
      if (const Status s = put(key, row->value, row); !s) return s;
    if (edit.source && !edit.building) {
      std::string words = *edit.source;
      if (words.find_first_of("\r\n") != std::string::npos || woodJointLetters(words) > 100) return Status::failure("根拠は 1 行、100 字までです");
      own.source = words;
    }
    // What the kind here has: a size of another kind is not kept (its own, of before) nor taken (given now).
    const std::string kindField = p.group + "_kind";
    const auto ownKind = own.values.find(kindField);
    std::string kind = ownKind != own.values.end() ? ownKind->second : std::string();
    if (kind.empty() && p.kind.from != "place") kind = p.kind.words;
    if (kind.empty()) kind = woodJointKind(document, p.group).words;
    for (auto it = own.values.begin(); it != own.values.end();) {
      const WoodJointField* f = woodJointField(it->first);
      if (isKind(it->first) || kind.empty() || woodJointFieldOf(*f, kind)) {
        ++it;
        continue;
      }
      if ((edit.values.count(it->first) && !edit.values.at(it->first).empty()) || rows.count(it->first)) return Status::failure("「" + p.where + "」の継手（" + kind + "）に「" + f->label + "」はありません");
      own.marks.erase(it->first), it = own.values.erase(it);
    }
    if (own.source.empty())
      for (const auto& [key, v] : own.values)
        if (!own.marks.count(key))
          return Status::failure("「" + p.where + "」の値には、根拠（だれが決めたか、プレカット工場の加工図・仕様書の名前と版など）も入れます");
    if (own.values.empty()) owns.erase(p.key);
    else owns[p.key] = std::move(own);
  }
  if (owns == before) return Status::success();
  json all = keptAll(document);
  json kept = textOf(owns);
  if (kept.empty()) all.erase(kPlaces);
  else all[kPlaces] = std::move(kept);
  return modeler.setProjectOutlineData(kKey, all.dump(), "", "", "Timber Joints of Places");
}

json woodJointPlacesJson(const Document& document, const std::vector<std::string>& ids) {
  const std::set<std::string> only(ids.begin(), ids.end());
  json out = json::array();
  for (const WoodJointPlace& p : woodJointPlaces(document)) {
    if (!only.empty() && !only.count(p.joint) && !only.count(p.member)) continue;
    json j = {{"joint", p.joint}, {"member", p.member}, {"role", p.role}, {"where", p.where}, {"group", p.group}, {"section_mm", {p.w, p.d}}, {"values", p.joints.values}, {"own", p.own.values}};
    if (p.post > 0) j["post_mm"] = p.post, j["from_post_mm"] = std::round(p.offset);
    if (!p.kind.words.empty()) j["kind"] = {{"words", p.kind.words}, {"from", p.kind.from}};
    if (!p.kind.conflict.empty()) j["kind"]["conflict"] = p.kind.conflict;
    if (!p.own.source.empty()) j["source"] = p.own.source;
    if (!p.own.marks.empty()) j["standards"] = p.own.marks;
    if (!p.fastening.empty()) j["fastening"] = p.fastening;
    if (!p.open.empty()) j["open"] = p.open;
    out.push_back(std::move(j));
  }
  return {{"places", std::move(out)}, {"gone", woodJointPlacesGone(document)}};
}
}  // namespace sbr::doc
