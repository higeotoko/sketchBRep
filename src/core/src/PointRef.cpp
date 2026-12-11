// Lane pointref (docs/lanes/pointref.md): see PointRef.h.
#include "PointRef.h"

#include <cmath>
#include <set>
#include <stdexcept>

#include <BRepAdaptor_Curve.hxx>
#include <BRepBuilderAPI_MakeVertex.hxx>
#include <BRepExtrema_DistShapeShape.hxx>
#include <BRepGProp.hxx>
#include <BRep_Tool.hxx>
#include <GCPnts_AbscissaPoint.hxx>
#include <GProp_GProps.hxx>
#include <TopExp.hxx>
#include <TopTools_IndexedMapOfShape.hxx>
#include <TopoDS.hxx>
#include <TopoDS_Vertex.hxx>

#include "sbr/geom/FaceRef.h"

namespace sbr::api::pointref {
namespace {

using json = nlohmann::json;

[[noreturn]] void fail(const char* key, const std::string& what) {
  throw std::runtime_error(std::string("'") + key + "': " + what);
}

const char* kForms =
    "a point is [x, y, z] or a reference: {\"id\", \"corner\": \"min\" | \"max\" | \"center\" or [x, y, z] of those}, "
    "{\"id\", \"vertex\": n}, {\"id\", \"face\": n or {\"normal\"...}}, {\"id\", \"edge\": n or {\"near\"...}, \"at\": "
    "\"start\" | \"mid\" | \"end\" or \"t\": 0..1}, {\"grid\": \"X1/Y2\"} or {\"from\": point, \"to\": point, \"t\"}; "
    "each may add \"level\", \"z\" and \"offset\": [dx, dy, dz]";

double num(const json& v, const char* key, const char* what) {
  if (!v.is_number()) fail(key, std::string("'") + what + "' must be a number");
  return v.get<double>();
}

gp_XYZ triple(const json& v, const char* key, const char* what) {
  if (!v.is_array() || v.size() != 3 || !v[0].is_number() || !v[1].is_number() || !v[2].is_number())
    fail(key, std::string("'") + what + "' must be [x, y, z]");
  return gp_XYZ(v[0].get<double>(), v[1].get<double>(), v[2].get<double>());
}

std::string idOf(const json& r, const char* key) {
  const json& v = r.at("id");
  if (!v.is_string() || v.get<std::string>().empty()) fail(key, "'id' must be an object id (string)");
  return v.get<std::string>();
}

// "min" / "max" / "center" of [lo, hi].
double pick(const json& w, double lo, double hi, const char* key) {
  const std::string s = w.is_string() ? w.get<std::string>() : std::string();
  if (s == "min") return lo;
  if (s == "max") return hi;
  if (s == "center" || s == "centre" || s == "mid") return 0.5 * (lo + hi);
  fail(key, "'corner' takes \"min\", \"max\" or \"center\" (or [x, y, z] of those, e.g. [\"center\", \"center\", \"max\"] "
            "for the middle of the top)");
}

// Arc-length share t (0 start, 1 end, as the edge's curve runs) on the edge.
gp_Pnt along(const TopoDS_Edge& e, double t) {
  BRepAdaptor_Curve c(e);
  const double f = c.FirstParameter(), l = c.LastParameter();
  if (t <= 0.0) return c.Value(f);
  if (t >= 1.0) return c.Value(l);
  if (c.GetType() == GeomAbs_Line) return c.Value(f + t * (l - f));
  const double length = GCPnts_AbscissaPoint::Length(c, f, l);
  GCPnts_AbscissaPoint at(c, t * length, f);
  return c.Value(at.IsDone() ? at.Parameter() : f + t * (l - f));
}

double edgeShare(const json& r, const char* key) {
  if (r.contains("t")) {
    if (r.contains("at")) fail(key, "give 'at' or 't', not both");
    const double t = num(r.at("t"), key, "t");
    if (t < 0.0 || t > 1.0) fail(key, "'t' is a share of the edge's length, 0 (start) to 1 (end)");
    return t;
  }
  const std::string at = r.contains("at") && r.at("at").is_string() ? r.at("at").get<std::string>() : "mid";
  if (r.contains("at") && !r.at("at").is_string()) fail(key, "'at' on an edge is \"start\", \"mid\" or \"end\"");
  if (at == "start") return 0.0;
  if (at == "end") return 1.0;
  if (at == "mid" || at == "middle" || at == "center" || at == "centre") return 0.5;
  fail(key, "'at' on an edge is \"start\", \"mid\" or \"end\" (or give 't': 0..1)");
}

gp_Pnt faceCentre(const TopoDS_Face& face) {
  if (const auto ref = geom::FaceRef::fromFace(face)) return ref->centroid;  // as get_object lists it
  GProp_GProps props;
  BRepGProp::SurfaceProperties(face, props);
  return props.CentreOfMass();
}

double round3(double v) { return std::round(v * 1000.0) / 1000.0; }
json pt(const gp_Pnt& p) { return json::array({round3(p.X()), round3(p.Y()), round3(p.Z())}); }

// What a measured thing is: its shape and, for a straight edge / planar face, its line / plane direction.
struct Target {
  TopoDS_Shape shape;
  std::optional<gp_Dir> dir;
  bool plane = false;  // dir is a plane's normal (else a line's direction)
  std::string what;
};

Target target(const json& v, const Hooks& h, const char* key) {
  Target t;
  if (v.is_string()) {
    t.shape = h.shape(v.get<std::string>());
    t.what = "object " + v.get<std::string>();
    return t;
  }
  if (v.is_object() && v.contains("id") && !v.contains("at") && !v.contains("t") && !v.contains("corner") &&
      !v.contains("vertex") && !v.contains("offset") && !v.contains("z") && !v.contains("level")) {
    const std::string id = idOf(v, key);
    if (v.contains("face") && v.contains("edge")) fail(key, "give 'face' or 'edge', not both");
    if (v.contains("face")) {
      const TopoDS_Face f = h.face(id, v.at("face"));
      t.shape = f;
      if (const auto ref = geom::FaceRef::fromFace(f)) {
        t.dir = ref->normal;
        t.plane = true;
      }
      t.what = "face of " + id;
      return t;
    }
    if (v.contains("edge")) {
      const TopoDS_Edge e = h.edge(id, v.at("edge"));
      t.shape = e;
      BRepAdaptor_Curve c(e);
      if (c.GetType() == GeomAbs_Line) t.dir = c.Line().Direction();
      t.what = "edge of " + id;
      return t;
    }
    t.shape = h.shape(id);
    t.what = "object " + id;
    return t;
  }
  t.shape = BRepBuilderAPI_MakeVertex(pointOrArray(v, h, key)).Vertex();
  t.what = "point";
  return t;
}

}  // namespace

gp_Pnt pointOrArray(const json& v, const Hooks& h, const char* key) {
  if (v.is_object()) return point(v, h, key);
  return gp_Pnt(triple(v, key, key));
}

gp_Pnt point(const json& r, const Hooks& h, const char* key) {
  if (!r.is_object()) fail(key, kForms);
  gp_Pnt p;
  if (r.contains("grid")) {
    if (r.contains("id") || r.contains("from")) fail(key, "give 'grid', 'id' or 'from'/'to', one of them");
    if (!r.at("grid").is_string()) fail(key, "'grid' is a crossing like \"X1/Y2\"");
    p = h.grid(r.at("grid").get<std::string>());
  } else if (r.contains("id")) {
    const std::string id = idOf(r, key);
    const int forms = int(r.contains("corner")) + int(r.contains("vertex")) + int(r.contains("face")) + int(r.contains("edge"));
    if (forms != 1) fail(key, "with 'id' give one of 'corner', 'vertex', 'face' or 'edge' (" + std::string(kForms) + ")");
    if (r.contains("corner")) {
      const auto [lo, hi] = h.bounds(id);
      const json& c = r.at("corner");
      if (c.is_array()) {
        if (c.size() != 3) fail(key, "'corner' as a list is [x, y, z] of \"min\" / \"center\" / \"max\"");
        p = gp_Pnt(pick(c[0], lo.X(), hi.X(), key), pick(c[1], lo.Y(), hi.Y(), key), pick(c[2], lo.Z(), hi.Z(), key));
      } else {
        p = gp_Pnt(pick(c, lo.X(), hi.X(), key), pick(c, lo.Y(), hi.Y(), key), pick(c, lo.Z(), hi.Z(), key));
      }
    } else if (r.contains("vertex")) {
      if (!r.at("vertex").is_number_integer()) fail(key, "'vertex' is a corner number from get_object.corners");
      TopTools_IndexedMapOfShape vertices;
      TopExp::MapShapes(h.shape(id), TopAbs_VERTEX, vertices);
      const int i = r.at("vertex").get<int>();
      if (i < 1 || i > vertices.Extent())
        fail(key, "object " + id + " has no corner " + std::to_string(i) + " (it has " + std::to_string(vertices.Extent()) +
                      "; see get_object.corners)");
      p = BRep_Tool::Pnt(TopoDS::Vertex(vertices(i)));
    } else if (r.contains("face")) {
      if (r.contains("at") && r.at("at") != "center" && r.at("at") != "centre") fail(key, "'at' on a face is \"center\"");
      p = faceCentre(h.face(id, r.at("face")));
    } else {
      p = along(h.edge(id, r.at("edge")), edgeShare(r, key));
    }
  } else if (r.contains("from") || r.contains("to")) {
    if (!r.contains("from") || !r.contains("to")) fail(key, "a point between two points needs both 'from' and 'to'");
    const gp_Pnt a = pointOrArray(r.at("from"), h, key), b = pointOrArray(r.at("to"), h, key);
    const double t = r.contains("t") ? num(r.at("t"), key, "t") : 0.5;
    p = a.Translated(gp_Vec(a, b) * t);
  } else {
    fail(key, kForms);
  }
  if (r.contains("level")) {
    if (!r.at("level").is_string()) fail(key, "'level' is a level's name or id (get_levels), e.g. \"2FL\"");
    double z = h.level(r.at("level").get<std::string>());
    if (r.contains("z")) z += num(r.at("z"), key, "z");  // above the level
    p.SetZ(z);
  } else if (r.contains("z")) {
    p.SetZ(num(r.at("z"), key, "z"));
  }
  if (r.contains("offset")) p.Translate(gp_Vec(triple(r.at("offset"), key, "offset")));
  return p;
}

gp_Vec vector(const json& r, const Hooks& h, const char* key) {
  if (!r.is_object()) return gp_Vec(triple(r, key, key));
  gp_Vec v;
  if (r.contains("from") || r.contains("to")) {
    if (!r.contains("from") || !r.contains("to")) fail(key, "a vector by points needs both 'from' and 'to'");
    v = gp_Vec(pointOrArray(r.at("from"), h, key), pointOrArray(r.at("to"), h, key));
  } else if (r.contains("id") && r.contains("edge") && !r.contains("face")) {
    const TopoDS_Edge e = h.edge(idOf(r, key), r.at("edge"));
    v = gp_Vec(along(e, 0.0), along(e, 1.0));
    if (v.Magnitude() < 1e-9) fail(key, "the edge is closed (a circle): it has no direction from start to end");
  } else if (r.contains("id") && r.contains("face") && !r.contains("edge")) {
    const auto ref = geom::FaceRef::fromFace(h.face(idOf(r, key), r.at("face")));
    if (!ref) fail(key, "the face is not flat: it has no single normal");
    v = gp_Vec(ref->normal);
  } else {
    fail(key, "a vector / direction is [x, y, z], {\"from\": point, \"to\": point}, {\"id\", \"edge\"} (start to end) or "
              "{\"id\", \"face\"} (a flat face's outward normal); \"length\" and \"reverse\" may be added");
  }
  if (r.contains("reverse") && r.at("reverse") == true) v.Reverse();
  if (r.contains("length")) {
    if (v.Magnitude() < 1e-9) fail(key, "a zero vector cannot be given a length");
    v.Normalize();
    v *= num(r.at("length"), key, "length");
  }
  return v;
}

void describeElements(const TopoDS_Shape& world, json& out, int limit) {
  TopTools_IndexedMapOfShape edges, vertices;
  TopExp::MapShapes(world, TopAbs_EDGE, edges);
  TopExp::MapShapes(world, TopAbs_VERTEX, vertices);
  json e = json::array();
  for (int i = 1; i <= edges.Extent() && i <= limit; ++i) {
    const TopoDS_Edge edge = TopoDS::Edge(edges(i));
    if (BRep_Tool::Degenerated(edge)) {
      e.push_back({{"index", i}, {"degenerated", true}});
      continue;
    }
    BRepAdaptor_Curve c(edge);
    const double length = GCPnts_AbscissaPoint::Length(c, c.FirstParameter(), c.LastParameter());
    json item = {{"index", i}, {"start", pt(along(edge, 0.0))}, {"end", pt(along(edge, 1.0))},
                 {"mid", pt(along(edge, 0.5))}, {"length", round3(length)}};
    if (c.GetType() != GeomAbs_Line) item["straight"] = false;
    e.push_back(std::move(item));
  }
  out["edges"] = std::move(e);
  if (edges.Extent() > limit) out["edges_more"] = edges.Extent() - limit;
  json v = json::array();
  for (int i = 1; i <= vertices.Extent() && i <= limit; ++i)
    v.push_back({{"index", i}, {"point", pt(BRep_Tool::Pnt(TopoDS::Vertex(vertices(i))))}});
  out["corners"] = std::move(v);
  if (vertices.Extent() > limit) out["corners_more"] = vertices.Extent() - limit;
}

json measure(const json& a, const json& b, const Hooks& h) {
  const Target ta = target(a, h, "a"), tb = target(b, h, "b");
  if (ta.shape.IsNull()) fail("a", "has no shape to measure");
  if (tb.shape.IsNull()) fail("b", "has no shape to measure");
  BRepExtrema_DistShapeShape dist(ta.shape, tb.shape);
  if (!dist.IsDone() || dist.NbSolution() < 1) throw std::runtime_error("the distance could not be measured");
  const gp_Pnt pa = dist.PointOnShape1(1), pb = dist.PointOnShape2(1);
  const gp_Vec d(pa, pb);
  json out = {{"distance", round3(dist.Value())},
              {"a", {{"what", ta.what}, {"point", pt(pa)}}},
              {"b", {{"what", tb.what}, {"point", pt(pb)}}},
              {"delta", json::array({round3(d.X()), round3(d.Y()), round3(d.Z())})}};
  if (dist.Value() < 1e-6) out["touching"] = true;  // touching or overlapping
  if (ta.dir && tb.dir) {
    // The acute angle between two lines, two planes or a line and a plane (0 = parallel).
    double between = ta.dir->Angle(*tb.dir);                       // 0..pi
    if (between > M_PI / 2) between = M_PI - between;               // acute
    if (ta.plane != tb.plane) between = M_PI / 2 - between;         // a line against a plane's normal
    const double deg = between * 180.0 / M_PI;
    out["angle"] = std::round(deg * 1e4) / 1e4;
    out["parallel"] = deg < 1e-4;
    out["perpendicular"] = std::abs(deg - 90.0) < 1e-4;
  }
  return out;
}

double turnAngle(const gp_Vec& from, const gp_Vec& to, const gp_Vec& axis) {
  if (axis.Magnitude() < 1e-12) throw std::runtime_error("'axis_direction' must not be zero");
  const gp_Vec n = axis.Normalized();
  const gp_Vec f = from - n * from.Dot(n), t = to - n * to.Dot(n);
  if (f.Magnitude() < 1e-9) throw std::runtime_error("'from_direction' lies along the axis: it cannot be turned about it");
  if (t.Magnitude() < 1e-9) throw std::runtime_error("'to_direction' lies along the axis: it cannot be turned about it");
  return f.AngleWithRef(t, n);
}

json pointSchema() {
  return json{{"type", "object"},
              {"description",
               "A point named by the model instead of coordinates: {id, corner: min|max|center or [x,y,z] of those} "
               "(bounds), {id, vertex: n} (get_object.corners), {id, face: n|{normal, near}} (its centre), {id, edge: "
               "n|{near}, at: start|mid|end or t: 0..1} (get_object.edges), {grid: \"X1/Y2\"}, {from: point, to: point, "
               "t: 0.5}; plus level: \"2FL\" (z = that level, z then adds), z (absolute), offset: [dx, dy, dz]."}};
}

namespace {
const std::set<std::string> kPointKeys = {"point", "start", "end", "center", "origin", "position", "axis_origin",
                                          "at", "target", "near", "from", "to"};
const std::set<std::string> kPointListKeys = {"points", "outline", "path"};
const std::set<std::string> kVectorKeys = {"vector", "delta", "by", "direction", "axis_direction", "x_axis", "y_axis",
                                           "x_direction", "face_normal", "from_direction", "to_direction",
                                           "offset", "normal", "up", "look"};

json vectorSchema() {
  return json{{"type", "object"},
              {"description",
               "A vector / direction named by the model: {from: point, to: point} (to - from; points may be "
               "references), {id, edge} (start to end), {id, face} (a flat face's normal); length: scales it, "
               "reverse: true turns it round."}};
}

bool arrayLike(const json& s) { return s.is_object() && s.value("type", json()) == "array"; }

void widen(json& schema) {
  if (!schema.is_object()) return;
  if (schema.contains("properties") && schema["properties"].is_object()) {
    for (auto& [key, prop] : schema["properties"].items()) {
      if (arrayLike(prop) && kPointKeys.count(key)) {
        prop = json{{"anyOf", json::array({prop, pointSchema()})}};
      } else if (arrayLike(prop) && kVectorKeys.count(key)) {
        prop = json{{"anyOf", json::array({prop, vectorSchema()})}};
      } else if (arrayLike(prop) && kPointListKeys.count(key) && prop.contains("items") && arrayLike(prop["items"])) {
        prop["items"] = json{{"anyOf", json::array({prop["items"], pointSchema()})}};
      } else {
        widen(prop);
      }
    }
  }
  if (schema.contains("items")) widen(schema["items"]);
}
}  // namespace

void widenSchema(json& inputSchema) { widen(inputSchema); }

bool isVectorKey(const char* key) { return key && kVectorKeys.count(key) > 0; }

}  // namespace sbr::api::pointref
