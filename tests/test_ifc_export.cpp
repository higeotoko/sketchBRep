// IFC export (docs/90 G-13, docs/101). The file is read back here by a small reader of its
// own: every reference must lead somewhere, the attribute counts of each entity must be those
// of the IFC4 schema, ids must be valid and stay the same, and the solids written must have
// the volume of the model's solids (which also proves the faces look outwards and close).
#include <iterator>
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <gtest/gtest.h>
#include <map>
#include <nlohmann/json.hpp>
#include <set>

#include <Bnd_Box.hxx>
#include <gp_Ax3.hxx>
#include <gp_Trsf.hxx>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Fixtures.h"
#include "sbr/doc/IfcExport.h"
#include "sbr/doc/Mep.h"
#include "sbr/doc/Modeler.h"
#include "sbr/geom/Measure.h"

using json = nlohmann::json;
using sbr::api::CommandApi;

namespace {
struct Entity {
  std::string type;
  std::vector<std::string> args;  // top-level attributes, as written
};

// Splits "a,(b,c),'d,e'" at its top-level commas.
std::vector<std::string> split(const std::string& s) {
  std::vector<std::string> out;
  std::string current;
  int depth = 0;
  bool quoted = false;
  for (std::size_t i = 0; i < s.size(); ++i) {
    const char c = s[i];
    if (c == '\'') quoted = !quoted;
    if (!quoted && c == '(') ++depth;
    if (!quoted && c == ')') --depth;
    if (!quoted && depth == 0 && c == ',') {
      out.push_back(current);
      current.clear();
      continue;
    }
    current += c;
  }
  if (!current.empty() || !s.empty()) out.push_back(current);
  return out;
}

std::vector<int> refsIn(const std::string& s) {
  std::vector<int> out;
  bool quoted = false;
  for (std::size_t i = 0; i < s.size(); ++i) {
    if (s[i] == '\'') quoted = !quoted;
    if (quoted || s[i] != '#') continue;
    int v = 0;
    std::size_t j = i + 1;
    while (j < s.size() && std::isdigit(static_cast<unsigned char>(s[j]))) v = v * 10 + (s[j++] - '0');
    out.push_back(v);
  }
  return out;
}

std::string inner(const std::string& list) {  // "(a,b)" -> "a,b"
  return list.size() >= 2 && list.front() == '(' ? list.substr(1, list.size() - 2) : list;
}

struct Ifc {
  std::map<int, Entity> entities;
  std::string header;
  explicit Ifc(const std::string& text) {
    const auto data = text.find("DATA;");
    header = text.substr(0, data);
    std::size_t at = data;
    while ((at = text.find("\n#", at)) != std::string::npos) {
      const std::size_t eq = text.find('=', at), open = text.find('(', eq), end = text.find(";\n", open);
      const int id = std::stoi(text.substr(at + 2, eq - at - 2));
      entities[id] = {text.substr(eq + 1, open - eq - 1), split(text.substr(open + 1, end - open - 2))};
      at = end;
    }
  }
  std::vector<int> of(const std::string& type) const {
    std::vector<int> out;
    for (const auto& [id, e] : entities)
      if (e.type == type) out.push_back(id);
    return out;
  }
  const Entity& at(int id) const { return entities.at(id); }
  std::vector<double> point(int id) const {
    std::vector<double> out;
    for (const std::string& v : split(inner(at(id).args[0]))) out.push_back(std::stod(v));
    return out;
  }
  // The element whose Name is `name` (type given).
  int named(const std::string& type, const std::string& name) const {
    for (int id : of(type))
      if (at(id).args[2] == step(name)) return id;
    return 0;
  }
  // Lane wording: the app's own names are Japanese (壁 1): as the file writes them, outside ASCII as \X2\....\X0\.
  static std::string step(const std::string& utf8) {
    std::string out = "'", wide;
    auto flush = [&] {
      if (!wide.empty()) out += "\\X2\\" + wide + "\\X0\\";
      wide.clear();
    };
    for (std::size_t i = 0; i < utf8.size();) {
      const unsigned char c = static_cast<unsigned char>(utf8[i]);
      if (c < 0x80) {
        flush();
        out += static_cast<char>(c);
        ++i;
        continue;
      }
      const int n = c >= 0xF0 ? 4 : c >= 0xE0 ? 3 : 2;
      unsigned v = c & (n == 4 ? 0x07 : n == 3 ? 0x0F : 0x1F);
      for (int k = 1; k < n; ++k) v = (v << 6) | (static_cast<unsigned char>(utf8[i + k]) & 0x3F);
      i += n;
      char b[8];
      std::snprintf(b, sizeof b, "%04X", v);
      wide += b;
    }
    flush();
    return out + "'";
  }
  // One of the values an enumeration, a number or a reference is written as.
  double number(int id, std::size_t i) const { return std::stod(at(id).args[i]); }
  // From an entity's own coordinates to the world: its placements one after the other.
  gp_Trsf axes(int placement3d) const {
    const Entity& a = at(placement3d);
    auto direction = [&](const std::string& s, const gp_Dir& usual) {
      if (s == "$") return usual;
      const auto v = point(refsIn(s)[0]);
      return gp_Dir(v[0], v[1], v[2]);
    };
    const auto o = point(refsIn(a.args[0])[0]);
    gp_Trsf t;
    t.SetTransformation(gp_Ax3(gp_Pnt(o[0], o[1], o[2]), direction(a.args[1], gp::DZ()), direction(a.args[2], gp::DX())), gp_Ax3());
    return t;
  }
  gp_Trsf placed(int element) const {
    gp_Trsf t;
    for (std::string next = at(element).args[5]; next != "$";) {
      const Entity& p = at(refsIn(next)[0]);
      t = axes(refsIn(p.args[1])[0]) * t;
      next = p.args[0];
    }
    return t;
  }
  // The world box of the element's solids: faceted ones, and rectangles swept along their own z.
  Bnd_Box box(int element) const {
    Bnd_Box out;
    const gp_Trsf world = placed(element);
    for (int rep : refsIn(at(refsIn(at(element).args[6])[0]).args[2])) {
      if (at(rep).args[1] != "'Body'") continue;
      for (int item : refsIn(at(rep).args[3])) {
        if (at(item).type == "IFCFACETEDBREP") {
          for (int face : refsIn(at(refsIn(at(item).args[0])[0]).args[0]))
            for (int bound : refsIn(at(face).args[0]))
              for (int p : refsIn(at(refsIn(at(bound).args[0])[0]).args[0])) {
                const auto v = point(p);
                out.Add(gp_Pnt(v[0], v[1], v[2]).Transformed(world));
              }
        } else if (at(item).type == "IFCEXTRUDEDAREASOLID" && at(refsIn(at(item).args[0])[0]).type == "IFCRECTANGLEPROFILEDEF") {
          const int profile = refsIn(at(item).args[0])[0];
          const double w = number(profile, 3) / 2, d = number(profile, 4) / 2, h = number(item, 3);
          const gp_Trsf own = at(item).args[1] == "$" ? gp_Trsf() : axes(refsIn(at(item).args[1])[0]);
          for (int i = 0; i < 8; ++i) out.Add(gp_Pnt(i & 1 ? w : -w, i & 2 ? d : -d, i & 4 ? h : 0).Transformed(own).Transformed(world));
        }
      }
    }
    return out;
  }
  int byTag(const std::string& id) const {
    for (const auto& [n, e] : entities)
      if (e.args.size() > 7 && e.type.rfind("IFCREL", 0) != 0 && e.args[7] == "'" + id + "'") return n;
    return 0;
  }
  // The value of a property (or a quantity) of an element, as written; "" when it has none.
  std::string property(int element, const std::string& set, const std::string& name) const {
    for (int rel : of("IFCRELDEFINESBYPROPERTIES")) {
      const auto to = refsIn(at(rel).args[4]);
      if (std::find(to.begin(), to.end(), element) == to.end()) continue;
      const Entity& e = at(refsIn(at(rel).args[5])[0]);
      if (e.args[2] != "'" + set + "'") continue;
      for (int p : refsIn(e.args[e.type == "IFCPROPERTYSET" ? 4 : 5]))
        if (at(p).args[0] == "'" + name + "'") return at(p).args[e.type == "IFCPROPERTYSET" ? 2 : 3];
    }
    return {};
  }
  // What a relation gives an element: its type, its material.
  int related(const std::string& relation, int element) const {
    for (int rel : of(relation)) {
      const auto to = refsIn(at(rel).args[4]);
      if (std::find(to.begin(), to.end(), element) != to.end()) return refsIn(at(rel).args[5])[0];
    }
    return 0;
  }
  std::string storey(int element) const {
    for (int rel : of("IFCRELCONTAINEDINSPATIALSTRUCTURE")) {
      const auto in = refsIn(at(rel).args[4]);
      if (std::find(in.begin(), in.end(), element) != in.end()) return at(refsIn(at(rel).args[5])[0]).args[2];
    }
    return {};
  }
  // Volume enclosed by the element's faceted solids (mm3): outwards-looking closed shells give
  // a positive volume; holes in faces run the other way and take their part away.
  double volume(int element) const {
    double six = 0.0;
    for (int rep : refsIn(at(refsIn(at(element).args[6])[0]).args[2]))
      for (int item : refsIn(at(rep).args[3])) {
        if (at(item).type == "IFCEXTRUDEDAREASOLID") {  // a section swept along a line
          const int profile = refsIn(at(item).args[0])[0];
          const std::string& type = at(profile).type;
          const double area = type == "IFCRECTANGLEPROFILEDEF" ? number(profile, 3) * number(profile, 4)
                              : type == "IFCCIRCLEPROFILEDEF"  ? std::acos(-1.0) * number(profile, 3) * number(profile, 3)
                                                               : std::nan("");
          six += 6 * area * number(item, 3);
          continue;
        }
        if (at(item).type != "IFCFACETEDBREP") continue;
        for (int face : refsIn(at(refsIn(at(item).args[0])[0]).args[0]))
          for (int bound : refsIn(at(face).args[0])) {
            std::vector<std::vector<double>> p;
            for (int point : refsIn(at(refsIn(at(bound).args[0])[0]).args[0])) p.push_back(this->point(point));
            for (std::size_t i = 1; i + 1 < p.size(); ++i) {
              const auto &a = p[0], &b = p[i], &c = p[i + 1];
              six += a[0] * (b[1] * c[2] - b[2] * c[1]) - a[1] * (b[0] * c[2] - b[2] * c[0]) + a[2] * (b[0] * c[1] - b[1] * c[0]);
            }
          }
      }
    return six / 6;
  }
};

// IFC4: how many attributes each entity written here has.
const std::map<std::string, std::size_t> kAttributes = {
    {"IFCPROJECT", 9}, {"IFCSITE", 14}, {"IFCBUILDING", 12}, {"IFCBUILDINGSTOREY", 10}, {"IFCSPACE", 11},
    {"IFCWALL", 9}, {"IFCSLAB", 9}, {"IFCROOF", 9}, {"IFCSTAIR", 9}, {"IFCCOLUMN", 9}, {"IFCRAILING", 9}, {"IFCMATERIAL", 3}, {"IFCMATERIALLAYER", 7}, {"IFCMATERIALLAYERSET", 3}, {"IFCMATERIALLAYERSETUSAGE", 5}, {"IFCRELASSOCIATESMATERIAL", 6}, {"IFCBEAM", 9}, {"IFCMEMBER", 9},
    {"IFCBUILDINGELEMENTPROXY", 9}, {"IFCOPENINGELEMENT", 9}, {"IFCWINDOW", 13}, {"IFCDOOR", 13}, {"IFCGRID", 11},
    {"IFCGRIDAXIS", 3}, {"IFCRELAGGREGATES", 6}, {"IFCRELCONTAINEDINSPATIALSTRUCTURE", 6}, {"IFCRELVOIDSELEMENT", 6},
    {"IFCRELFILLSELEMENT", 6}, {"IFCRELDEFINESBYPROPERTIES", 6}, {"IFCPROPERTYSET", 5}, {"IFCPROPERTYSINGLEVALUE", 4},
    {"IFCELEMENTQUANTITY", 6}, {"IFCQUANTITYLENGTH", 5}, {"IFCQUANTITYAREA", 5}, {"IFCQUANTITYVOLUME", 5},
    {"IFCSIUNIT", 4}, {"IFCUNITASSIGNMENT", 1}, {"IFCGEOMETRICREPRESENTATIONCONTEXT", 6},
    {"IFCGEOMETRICREPRESENTATIONSUBCONTEXT", 10}, {"IFCAXIS2PLACEMENT3D", 3}, {"IFCLOCALPLACEMENT", 2},
    {"IFCCARTESIANPOINT", 1}, {"IFCDIRECTION", 1}, {"IFCSHAPEREPRESENTATION", 4}, {"IFCPRODUCTDEFINITIONSHAPE", 3},
    {"IFCFACETEDBREP", 1}, {"IFCCLOSEDSHELL", 1}, {"IFCFACE", 1}, {"IFCFACEOUTERBOUND", 2}, {"IFCFACEBOUND", 2},
    {"IFCPOLYLOOP", 1}, {"IFCCOVERING", 9}, {"IFCRELCOVERSSPACES", 6}, {"IFCRELCONNECTSELEMENTS", 7}, {"IFCPOLYLINE", 1}, {"IFCARBITRARYCLOSEDPROFILEDEF", 3}, {"IFCEXTRUDEDAREASOLID", 4},
    // docs/lanes/exchange1.md
    {"IFCPLATE", 9}, {"IFCFOOTING", 9}, {"IFCPILE", 10}, {"IFCMECHANICALFASTENER", 11}, {"IFCDISCRETEACCESSORY", 9}, {"IFCGEOGRAPHICELEMENT", 9},
    {"IFCWALLTYPE", 10}, {"IFCSLABTYPE", 10}, {"IFCROOFTYPE", 10}, {"IFCCOLUMNTYPE", 10}, {"IFCBEAMTYPE", 10}, {"IFCMEMBERTYPE", 10},
    {"IFCDOORTYPE", 13}, {"IFCWINDOWTYPE", 13}, {"IFCRELDEFINESBYTYPE", 6}, {"IFCRELSPACEBOUNDARY", 9},
    {"IFCRECTANGLEPROFILEDEF", 5}, {"IFCCIRCLEPROFILEDEF", 4}, {"IFCISHAPEPROFILEDEF", 10}, {"IFCPROFILEDEF", 2},
    {"IFCMATERIALPROFILE", 6}, {"IFCMATERIALPROFILESET", 4}, {"IFCMATERIALPROFILESETUSAGE", 3}, {"IFCMATERIALPROPERTIES", 4},
    {"IFCSTYLEDITEM", 3}, {"IFCSURFACESTYLE", 3}, {"IFCSURFACESTYLESHADING", 2}, {"IFCCOLOURRGB", 4},
    {"IFCDERIVEDUNIT", 3}, {"IFCDERIVEDUNITELEMENT", 2}, {"IFCPOSTALADDRESS", 10}, {"IFCGEOMETRICCURVESET", 1},
    {"IFCSANITARYTERMINAL", 9}, {"IFCSENSOR", 9}, {"IFCFAN", 9}, {"IFCFLOWMETER", 9}, {"IFCOUTLET", 9}, {"IFCBURNER", 9},
    {"IFCELECTRICAPPLIANCE", 9}, {"IFCDISTRIBUTIONELEMENT", 8}, {"IFCPIPESEGMENT", 9}, {"IFCCABLESEGMENT", 9},
    {"IFCDISTRIBUTIONSYSTEM", 7}, {"IFCRELASSIGNSTOGROUP", 7}, {"IFCRELSERVICESBUILDINGS", 6}};

void expectWellFormed(const Ifc& ifc) {
  std::set<std::string> ids;
  for (const auto& [id, e] : ifc.entities) {
    const auto known = kAttributes.find(e.type);
    ASSERT_NE(known, kAttributes.end()) << "an entity the schema table here does not know: " << e.type;
    EXPECT_EQ(e.args.size(), known->second) << "#" << id << " " << e.type;
    for (const std::string& a : e.args)
      for (int r : refsIn(a)) EXPECT_TRUE(ifc.entities.count(r)) << "#" << id << " refers to #" << r << ", which is not there";
    // Rooted entities: a GlobalId of 22 characters of the IFC alphabet, never twice.
    const bool rooted = e.type.rfind("IFCREL", 0) == 0 || (e.args.size() >= 9 && !e.args[0].empty() && e.args[0][0] == '\'') || e.type == "IFCPROPERTYSET" || e.type == "IFCELEMENTQUANTITY";
    if (rooted && e.type != "IFCGEOMETRICREPRESENTATIONSUBCONTEXT") {
      const std::string& g = e.args[0];
      ASSERT_EQ(g.size(), 24u) << "#" << id << " " << e.type << " " << g;
      EXPECT_TRUE(g[1] >= '0' && g[1] <= '3') << g;
      for (std::size_t i = 1; i <= 22; ++i)
        EXPECT_TRUE(std::isalnum(static_cast<unsigned char>(g[i])) || g[i] == '_' || g[i] == '$') << g;
      EXPECT_TRUE(ids.insert(g).second) << "GlobalId used twice: " << g;
    }
  }
}

struct IfcExport : testing::Test {
  sbr::doc::Modeler modeler;
  CommandApi api{modeler};
  json ok(const std::string& command, json args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump();
    return r.value("result", json());
  }
  double volume(const std::string& id) { return sbr::geom::volume(modeler.document().worldShape(*modeler.document().find(id))); }
  std::string name(const std::string& id) { return modeler.document().find(id)->name; }
};

TEST_F(IfcExport, AHouseIsWrittenWithItsStoreysPartsAndRelations) {
  ASSERT_TRUE(modeler.setLevels({{"", "1FL", 0}, {"", "2FL", 3000}}));
  const json walls = ok("create_wall", {{"points", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}, {0, 0}}},
                                        {"thickness", 200}, {"height", 3000}})["ids"];
  // A timber wall of a build-up, on its own: its type goes into the file.
  ok("create_wall", {{"points", {{0, -5000}, {4000, -5000}}}, {"type", "exterior_siding"}, {"height", 3000}});
  ok("place_openings", {{"host", walls[0]}, {"face_normal", {0, -1, 0}}, {"count", 2}, {"width", 1600}, {"height", 1200}, {"sill", 900}});
  ok("place_openings", {{"host", walls[1]}, {"face_normal", {1, 0, 0}}, {"count", 1}, {"width", 900}, {"height", 2100}, {"sill", 0}});
  json listed = ok("list_openings", {{"ids", {walls[0], walls[1]}}})["hosts"];
  ok("set_opening_fittings", {{"host", walls[0]}, {"openings", {listed[0]["openings"][0]["id"]}}, {"fitting", {{"type", "sliding_double"}}}});
  ok("set_opening_fittings", {{"host", walls[1]}, {"fitting", {{"type", "swing_single"}, {"hinge", "right"}, {"swing", "in"}}}});
  const std::string slab = ok("create_slab", {{"outline", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}}}, {"top", 3000}, {"thickness", 200}})["id"];
  const std::string roof = ok("create_roof", {{"outline", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}}}, {"kind", "hip"}, {"height", 3000}})["id"];
  const std::string stair = ok("create_stair", {{"path", {{1000, 1000}, {3000, 1000}, {3000, 2500}}}, {"rise", 3000}})["id"];
  const std::string column = ok("create_member", {{"start", {4000, 3000, 0}}, {"end", {4000, 3000, 2800}}, {"role", "column"},
                                                  {"section", {{"kind", "rectangle"}, {"width", 105}, {"depth", 105}}}})["id"];
  const std::string beam = ok("create_member", {{"start", {0, 3000, 2800}}, {"end", {8000, 3000, 2800}}, {"role", "beam"},
                                                {"section", {{"kind", "rectangle"}, {"width", 105}, {"depth", 240}}}})["id"];
  const std::string block = ok("create_box", {{"origin", {9000, 0, 0}}, {"width", 500}, {"depth", 500}, {"height", 500}})["id"];
  ok("create_line", {{"points", {{0, -2000, 0}, {8000, -2000, 0}}}});  // not a solid: left out
  const std::string roomId = ok("create_room", {{"at", {2000, 2000}}, {"name", "居間 LDK"}})["id"];
  // docs/117: a mark and a product on the door, finishes on the room.
  ok("set_opening_mark", {{"host", walls[1]}, {"mark", "SD-1"}, {"product", "P-900"}});
  ok("set_room_finish", {{"id", roomId}, {"use", "Living"}, {"floor", "Flooring t15"}, {"ceiling", "PB t9.5"}, {"ceiling_height", 2400}});
  ok("make_ceilings", {{"rooms", {roomId}}});  // docs/127: a ceiling of the room
  ok("make_canopy", {{"host", walls[1]}, {"opening", 1}});  // docs/155: a canopy over the door
  ok("create_grid", {{"x_spacings", {8000}}, {"y_spacings", {6000}}});

  sbr::doc::IfcSummary summary;
  const auto text = sbr::doc::ifcText(modeler, "house.ifc", &summary);
  ASSERT_TRUE(text) << text.error();
  EXPECT_EQ(text->rfind("ISO-10303-21;", 0), 0u);
  EXPECT_NE(text->find("FILE_SCHEMA(('IFC4'));"), std::string::npos);
  EXPECT_NE(text->find("END-ISO-10303-21;"), std::string::npos);
  const Ifc ifc(*text);
  expectWellFormed(ifc);

  EXPECT_EQ(summary.storeys, 2);
  EXPECT_EQ(summary.walls, 5);
  EXPECT_EQ(summary.openings, 3);
  EXPECT_EQ(summary.windows, 1);
  EXPECT_EQ(summary.doors, 1);
  EXPECT_EQ(summary.slabs, 1);
  EXPECT_EQ(summary.roofs, 1);
  EXPECT_EQ(summary.columns, 1);
  EXPECT_EQ(summary.beams, 1);
  EXPECT_EQ(summary.proxies, 1);
  EXPECT_EQ(summary.spaces, 1);
  EXPECT_EQ(summary.grids, 1);
  EXPECT_EQ(summary.coverings, 1);
  EXPECT_EQ(summary.canopies, 1);  // a slab of its own kind, not a proxy, connected to its wall
  EXPECT_EQ(ifc.of("IFCSLAB").size(), 2u);
  EXPECT_EQ(ifc.of("IFCRELCONNECTSELEMENTS").size(), 1u);
  EXPECT_NE(text->find("'CANOPY'"), std::string::npos);
  EXPECT_NE(text->find(".USERDEFINED.)"), std::string::npos);
  EXPECT_EQ(ifc.of("IFCWALL").size(), 5u);
  EXPECT_EQ(ifc.of("IFCOPENINGELEMENT").size(), 3u);
  EXPECT_EQ(ifc.of("IFCRELVOIDSELEMENT").size(), 3u);
  EXPECT_EQ(ifc.of("IFCRELFILLSELEMENT").size(), 2u);
  for (const int relation : ifc.of("IFCRELFILLSELEMENT")) {
    const int fitting = refsIn(ifc.at(relation).args[5]).front();
    ASSERT_NE(ifc.at(fitting).args[6], "$");
    EXPECT_GT(ifc.volume(fitting), 0.0);
  }
  EXPECT_EQ(ifc.of("IFCBUILDINGSTOREY").size(), 2u);
  EXPECT_EQ(ifc.of("IFCPROJECT").size(), 1u);

  // The solids written are the model's solids: the same volume (faces outwards, shells closed,
  // holes taken out), measured from each storey's floor.
  for (const json& w : walls) {
    const int e = ifc.named("IFCWALL", name(w));
    ASSERT_NE(e, 0);
    EXPECT_NEAR(ifc.volume(e), volume(w), 1e-6 * volume(w)) << name(w);
  }
  EXPECT_NEAR(ifc.volume(ifc.of("IFCSLAB")[0]), volume(slab), 1.0);
  EXPECT_NEAR(ifc.volume(ifc.of("IFCROOF")[0]), volume(roof), 1e-6 * volume(roof));
  EXPECT_NEAR(ifc.volume(ifc.of("IFCCOLUMN")[0]), 105.0 * 105 * 2800, 1.0);
  EXPECT_NEAR(ifc.volume(ifc.of("IFCBEAM")[0]), 105.0 * 240 * 8000, 1.0);
  EXPECT_NEAR(ifc.volume(ifc.of("IFCBUILDINGELEMENTPROXY")[0]), 500.0 * 500 * 500, 1.0);
  for (int opening : ifc.of("IFCOPENINGELEMENT")) EXPECT_GT(ifc.volume(opening), 1e6);
  EXPECT_EQ(ifc.at(ifc.of("IFCROOF")[0]).args[8], ".HIP_ROOF.");
  // The stair (docs/103): one turn with winders.
  EXPECT_EQ(summary.stairs, 1);
  ASSERT_EQ(ifc.of("IFCSTAIR").size(), 1u);
  EXPECT_EQ(ifc.at(ifc.of("IFCSTAIR")[0]).args[8], ".QUARTER_WINDING_STAIR.");
  EXPECT_NEAR(ifc.volume(ifc.of("IFCSTAIR")[0]), volume(stair), 1e-6 * volume(stair));
  // Lane exchange2: their volumes as quantities too, and the block's.
  const auto told = [&](const char* type) {
    double m3 = -1;
    for (const int r : ifc.of("IFCRELDEFINESBYPROPERTIES")) {
      const auto& a = ifc.at(r).args;
      const auto to = refsIn(a[4]);
      if (std::find(to.begin(), to.end(), ifc.of(type)[0]) == to.end()) continue;
      const Entity& set = ifc.at(refsIn(a[5])[0]);
      if (set.type != "IFCELEMENTQUANTITY") continue;
      for (const int q : refsIn(set.args[5]))
        if (ifc.at(q).type == "IFCQUANTITYVOLUME") m3 = std::stod(ifc.at(q).args[3]);
    }
    return m3;
  };
  EXPECT_NEAR(told("IFCROOF"), volume(roof) / 1e9, 1e-6);
  EXPECT_NEAR(told("IFCSTAIR"), volume(stair) / 1e9, 1e-6);
  EXPECT_NEAR(told("IFCBUILDINGELEMENTPROXY"), 0.125, 1e-6);

  // Each opening voids its own wall; the window and the door fill their openings.
  const int south = ifc.named("IFCWALL", name(walls[0])), east = ifc.named("IFCWALL", name(walls[1]));
  int inSouth = 0, inEast = 0;
  for (int rel : ifc.of("IFCRELVOIDSELEMENT")) {
    inSouth += refsIn(ifc.at(rel).args[4])[0] == south;
    inEast += refsIn(ifc.at(rel).args[4])[0] == east;
  }
  EXPECT_EQ(inSouth, 2);
  EXPECT_EQ(inEast, 1);
  const Entity& door = ifc.at(ifc.of("IFCDOOR")[0]);
  EXPECT_EQ(door.args[2], "'SD-1'");  // its mark as its name (docs/117)
  EXPECT_EQ(door.args[3], "'P-900'");  // its product number
  EXPECT_EQ(door.args[8], "2100.");  // OverallHeight
  EXPECT_EQ(door.args[9], "900.");   // OverallWidth
  // Its hinge is on the right seen from the side it opens to; IFC looks the way it opens, from the other side: left.
  EXPECT_EQ(door.args[11], ".SINGLE_SWING_LEFT.");
  const Entity& window = ifc.at(ifc.of("IFCWINDOW")[0]);
  EXPECT_EQ(window.args[2], "'AW1'");  // the worked-out mark
  EXPECT_EQ(window.args[3], "$");
  EXPECT_EQ(window.args[8], "1200.");
  EXPECT_EQ(window.args[9], "1600.");
  EXPECT_EQ(window.args[11], ".DOUBLE_PANEL_VERTICAL.");

  // Storeys: the walls and the column stand on 1FL; the slab (its top at 2FL) and the roof are on 2FL.
  std::map<int, std::set<int>> contained;
  for (int rel : ifc.of("IFCRELCONTAINEDINSPATIALSTRUCTURE"))
    for (int e : refsIn(ifc.at(rel).args[4])) contained[refsIn(ifc.at(rel).args[5])[0]].insert(e);
  const int first = ifc.named("IFCBUILDINGSTOREY", "1FL"), second = ifc.named("IFCBUILDINGSTOREY", "2FL");
  ASSERT_TRUE(first && second);
  EXPECT_EQ(ifc.at(second).args[9], "3000.");
  EXPECT_TRUE(contained[first].count(south));
  EXPECT_TRUE(contained[first].count(ifc.of("IFCCOLUMN")[0]));
  EXPECT_TRUE(contained[second].count(ifc.of("IFCSLAB")[0]));
  EXPECT_TRUE(contained[second].count(ifc.of("IFCROOF")[0]));
  // Every element is in exactly one storey.
  std::map<int, int> times;
  for (const auto& [storey, elements] : contained)
    for (int e : elements) ++times[e];
  for (const char* type : {"IFCWALL", "IFCSLAB", "IFCROOF", "IFCSTAIR", "IFCCOLUMN", "IFCBEAM", "IFCBUILDINGELEMENTPROXY", "IFCWINDOW", "IFCDOOR", "IFCGRID"})
    for (int e : ifc.of(type)) EXPECT_EQ(times[e], 1) << type;

  // The room: a space of 1FL with its areas (m2) and a Japanese name written the STEP way.
  const Entity& space = ifc.at(ifc.of("IFCSPACE")[0]);
  EXPECT_EQ(space.args[2], "'\\X2\\5C459593\\X0\\ LDK'");  // 居間 LDK
  EXPECT_EQ(space.args[4], "'Living'");  // its use (docs/117)
  {
    bool floor = false, ceiling = false, height = false, set = false;
    for (int p : ifc.of("IFCPROPERTYSINGLEVALUE")) {
      floor |= ifc.at(p).args[0] == "'FloorCovering'" && ifc.at(p).args[2] == "IFCLABEL('Flooring t15')";
      ceiling |= ifc.at(p).args[0] == "'CeilingCovering'" && ifc.at(p).args[2] == "IFCLABEL('PB t9.5')";
    }
    for (int q : ifc.of("IFCQUANTITYLENGTH"))
      height |= ifc.at(q).args[0] == "'FinishCeilingHeight'" && std::abs(std::stod(ifc.at(q).args[3]) - 2400) < 1e-6;
    for (int s : ifc.of("IFCPROPERTYSET")) set |= ifc.at(s).args[2] == "'Pset_SpaceCoveringRequirements'";
    EXPECT_TRUE(floor && ceiling && height && set);
  }
  const json room = ok("list_rooms")["rooms"][0];
  bool gross = false, net = false;
  for (int q : ifc.of("IFCQUANTITYAREA")) {
    const Entity& e = ifc.at(q);
    if (e.args[0] == "'GrossFloorArea'") gross = std::abs(std::stod(e.args[3]) - room["area_centre"].get<double>()) < 1e-5;
    if (e.args[0] == "'NetFloorArea'") net = std::abs(std::stod(e.args[3]) - room["area_inner"].get<double>()) < 1e-5;
  }
  EXPECT_TRUE(gross);
  EXPECT_TRUE(net);
  // docs/127: the ceiling board is the room's ceiling (a covering of the space), on 1FL, 10 thick.
  ASSERT_EQ(ifc.of("IFCCOVERING").size(), 1u);
  const int covering = ifc.of("IFCCOVERING")[0];
  EXPECT_EQ(ifc.at(covering).args[8], ".CEILING.");
  // Lane houses2: open where the stair goes up through it (its rectangle in plan).
  const Bnd_Box up = sbr::geom::exactBounds(modeler.document().worldShape(*modeler.document().find(stair)));
  const double open = (up.CornerMax().X() - up.CornerMin().X()) * (up.CornerMax().Y() - up.CornerMin().Y());
  EXPECT_GT(open, 4e6);
  // Lane housefix1 (houses2.md §6 11): not in the corner this stair turns round (900 wide: x to 2550, y from 1450), nor over its
  // first treads, a head's height (2,000) under the ceiling (at most three).
  const double shut = ifc.volume(covering) / 10 - (room["area_inner"].get<double>() * 1e6 - open), corner = 1550.0 * 1050.0;
  EXPECT_GE(shut, corner - 1000);
  EXPECT_LE(shut, corner + 900.0 * 900.0);
  ASSERT_EQ(ifc.of("IFCRELCOVERSSPACES").size(), 1u);
  const Entity& covers = ifc.at(ifc.of("IFCRELCOVERSSPACES")[0]);
  EXPECT_EQ(refsIn(covers.args[4])[0], ifc.of("IFCSPACE")[0]);
  EXPECT_EQ(refsIn(covers.args[5]), std::vector<int>{covering});
  EXPECT_TRUE(contained[first].count(covering));
  EXPECT_EQ(times[covering], 1);
  const int spaceRep = refsIn(ifc.at(refsIn(space.args[6])[0]).args[2])[0];
  const Entity& solid = ifc.at(refsIn(ifc.at(spaceRep).args[3])[0]);
  EXPECT_EQ(solid.type, "IFCEXTRUDEDAREASOLID");
  EXPECT_EQ(solid.args[3], "3000.");  // up to 2FL

  // The wall type and its quantities.
  bool reference = false, external = false;
  for (int p : ifc.of("IFCPROPERTYSINGLEVALUE")) {
    reference |= ifc.at(p).args[0] == "'Reference'";
    external |= ifc.at(p).args[0] == "'IsExternal'" && ifc.at(p).args[2] == "IFCBOOLEAN(.T.)";
  }
  EXPECT_TRUE(reference && external);

  // The grid: X1, X2 (lines along Y at x = 0 and 8000) and Y1, Y2.
  const Entity& grid = ifc.at(ifc.of("IFCGRID")[0]);
  const std::vector<int> us = refsIn(grid.args[7]), vs = refsIn(grid.args[8]);
  ASSERT_EQ(us.size(), 2u);
  ASSERT_EQ(vs.size(), 2u);
  EXPECT_EQ(ifc.at(us[1]).args[0], "'X2'");
  for (int p : refsIn(ifc.at(refsIn(ifc.at(us[1]).args[1])[0]).args[0])) EXPECT_NEAR(ifc.point(p)[0], 8000, 1e-6);
  for (int p : refsIn(ifc.at(refsIn(ifc.at(vs[1]).args[1])[0]).args[0])) EXPECT_NEAR(ifc.point(p)[1], 6000, 1e-6);

  // Written again, every element has the id it had (other software recognises it).
  const auto again = sbr::doc::ifcText(modeler, "house.ifc");
  ASSERT_TRUE(again);
  const Ifc second2(*again);
  auto ids = [](const Ifc& file) {
    std::set<std::string> out;
    for (const auto& [id, e] : file.entities)
      if (e.args.size() >= 9 && e.type != "IFCGEOMETRICREPRESENTATIONSUBCONTEXT") out.insert(e.type + e.args[0]);
    return out;
  };
  EXPECT_EQ(ids(ifc), ids(second2));
  EXPECT_EQ(summary.skipped, 1);  // the line
}

TEST_F(IfcExport, CurvedSolidsRoomsLeftOpenAndEmptyModels) {
  EXPECT_FALSE(sbr::doc::ifcText(modeler, "empty.ifc"));  // nothing to export
  // No levels: one storey, said in the notes. A cylinder goes as triangles.
  const std::string circle = ok("create_circle", {{"center", {0, 0, 0}}, {"radius", 500}})["id"];
  ok("extrude", {{"id", circle}, {"distance", 2000}});
  const json walls = ok("create_wall", {{"points", {{3000, 0}, {6000, 0}, {6000, 3000}, {3000, 3000}, {3000, 0}}}, {"thickness", 150}, {"height", 2400}})["ids"];
  ok("create_room", {{"at", {4500, 1500}}, {"name", "A"}});
  ok("delete", {{"ids", {walls[2]}}});  // the room is open now
  sbr::doc::IfcSummary summary;
  const auto text = sbr::doc::ifcText(modeler, "it's.ifc", &summary);
  ASSERT_TRUE(text) << text.error();
  const Ifc ifc(*text);
  expectWellFormed(ifc);
  EXPECT_EQ(summary.storeys, 1);
  EXPECT_EQ(summary.spaces, 0);  // not exported, and said
  EXPECT_EQ(summary.proxies, 1);
  bool saidRoom = false, saidLevels = false, saidTriangles = false;
  for (const std::string& n : summary.notes) {
    saidRoom |= n.find("Room 'A'") != std::string::npos;
    saidLevels |= n.find("No levels") != std::string::npos;
    saidTriangles |= n.find("triangles") != std::string::npos;
  }
  EXPECT_TRUE(saidRoom && saidLevels && saidTriangles);
  // The cylinder as triangles: its volume within the chord error of the mesh.
  const double exact = 3.14159265358979 * 500 * 500 * 2000;
  EXPECT_NEAR(ifc.volume(ifc.of("IFCBUILDINGELEMENTPROXY")[0]), exact, 0.02 * exact);
  EXPECT_NE(ifc.header.find("'it''s.ifc'"), std::string::npos);  // apostrophes doubled

  // To a file, through the command.
  const std::string path = (std::filesystem::temp_directory_path() / "sbr_ifc_export_test.ifc").string();
  const json done = ok("export_ifc", {{"replace", true}, {"path", path}});
  EXPECT_EQ(done["walls"], 3);
  std::ifstream file(path, std::ios::binary);
  const std::string written((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
  EXPECT_EQ(written.rfind("ISO-10303-21;", 0), 0u);
  file.close();
  std::filesystem::remove(path);
}
}  // namespace

// docs/167: a balcony is its floor (a slab BALCONY), its rail (a railing) and its posts
// (columns), connected to its wall and to each other; moved by hand, one slab and a note.
TEST_F(IfcExport, ABalconyIsASlabARailingAndPosts) {
  ASSERT_TRUE(modeler.setLevels({{"", "1FL", 0}, {"", "2FL", 2800}}));
  const json walls = ok("create_wall", {{"points", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}, {0, 0}}},
                                        {"thickness", 200}, {"height", 2700}, {"base", 2800}})["ids"];
  const std::string balcony = ok("create_balcony", {{"host", walls[0]}, {"at", {4000, -800}}, {"top", 2800}, {"posts", 2}})["id"];
  sbr::doc::IfcSummary summary;
  auto text = sbr::doc::ifcText(modeler, "balcony.ifc", &summary);
  ASSERT_TRUE(text) << text.error();
  Ifc ifc(*text);
  expectWellFormed(ifc);
  EXPECT_EQ(summary.balconies, 1);
  EXPECT_EQ(summary.railings, 1);
  EXPECT_EQ(summary.columns, 2);
  EXPECT_EQ(summary.proxies, 0);
  ASSERT_EQ(ifc.of("IFCSLAB").size(), 1u);
  ASSERT_EQ(ifc.of("IFCRAILING").size(), 1u);
  ASSERT_EQ(ifc.of("IFCCOLUMN").size(), 2u);
  // The floor 2730 x 910 x 150; the parapet 100 thick on three sides, 1100 high; the posts 105
  // square from 1FL (0) up to the floor's underside (2650). Together: the balcony's own volume.
  const double floor = 2730.0 * 910 * 150, rail = (2730.0 * 100 + 2 * 100.0 * 810) * 1100, post = 105.0 * 105 * 2650;
  EXPECT_NEAR(ifc.volume(ifc.of("IFCSLAB")[0]), floor, 10.0);
  EXPECT_NEAR(ifc.volume(ifc.of("IFCRAILING")[0]), rail, 10.0);
  for (const int c : ifc.of("IFCCOLUMN")) EXPECT_NEAR(ifc.volume(c), post, 10.0);
  EXPECT_NEAR(volume(balcony), floor + rail + 2 * post, 10.0);
  // The wall to the floor, the floor to the rail and to each post.
  EXPECT_EQ(ifc.of("IFCRELCONNECTSELEMENTS").size(), 4u);
  EXPECT_NE(text->find("'BALCONY'"), std::string::npos);
  EXPECT_NE(text->find(".GUARDRAIL."), std::string::npos);
  // Moved by hand: no longer as made: one slab, said in the notes.
  ok("move", {{"ids", {balcony}}, {"vector", {0, 0, 100}}});
  summary = {};
  text = sbr::doc::ifcText(modeler, "balcony.ifc", &summary);
  ASSERT_TRUE(text) << text.error();
  Ifc moved(*text);
  expectWellFormed(moved);
  EXPECT_EQ(summary.balconies, 1);
  EXPECT_EQ(summary.railings, 0);
  EXPECT_EQ(moved.of("IFCSLAB").size(), 1u);
  bool said = false;
  for (const auto& n : summary.notes) said |= n.find("moved or reshaped by hand") != std::string::npos;
  EXPECT_TRUE(said);
}

// docs/170: the layers of walls of a build-up and of floors / roofs of a registered type with
// layers go into IFC as material layer sets; one material per layer name.
TEST_F(IfcExport, LayersAreMaterialLayerSets) {
  ASSERT_TRUE(modeler.setLevels({{"", "1FL", 0}}));
  ok("create_wall", {{"points", {{0, 0}, {6000, 0}, {6000, 4000}, {0, 4000}, {0, 0}}}, {"type", "exterior_siding"}, {"height", 2800}});
  const json partition = ok("create_wall", {{"points", {{3000, 65}, {3000, 3935}}}, {"type", "interior_board"}, {"height", 2800}})["ids"][0];
  ok("create_wall", {{"points", {{0, -3000}, {4000, -3000}}}, {"thickness", 150}, {"height", 2800}});  // no layers
  ok("define_type", {{"name", "F1"}, {"part", "floor"}, {"layers", {{{"name", "flooring"}, {"thickness", 15}}, {{"name", "ply"}, {"thickness", 24}}, {{"name", "joist"}, {"thickness", 105}}}}});
  ok("batch", {{"commands", {{{"command", "create_slab"}, {"args", {{"outline", {{0, 0}, {6000, 0}, {6000, 4000}, {0, 4000}}}, {"top", 0}, {"thickness", 144}}}},
                             {{"command", "set_type_name"}, {"args", {{"ids", {"$1.id"}}, {"name", "F1"}}}}}}});
  sbr::doc::IfcSummary summary;
  const auto text = sbr::doc::ifcText(modeler, "layers.ifc", &summary);
  ASSERT_TRUE(text) << text.error();
  const Ifc ifc(*text);
  expectWellFormed(ifc);
  // 4 sided walls, the partition and the floor; not the plain wall.
  EXPECT_EQ(summary.layerSets, 6);
  EXPECT_EQ(ifc.of("IFCMATERIALLAYERSETUSAGE").size(), 6u);
  // A build-up is one layer set, of its type: the four sided walls share one; each wall keeps its own usage.
  EXPECT_EQ(ifc.of("IFCMATERIALLAYERSET").size(), 3u);
  EXPECT_EQ(ifc.of("IFCWALLTYPE").size(), 2u);
  EXPECT_EQ(ifc.of("IFCSLABTYPE").size(), 1u);
  EXPECT_EQ(ifc.of("IFCRELASSOCIATESMATERIAL").size(), 6u + 3);
  // Sided: 5 layers; board: 3; floor: 3 - and the board (石膏ボード) and the stud (柱) shared
  // between the two build-ups: one material each.
  EXPECT_EQ(ifc.of("IFCMATERIALLAYER").size(), 5u + 3 + 3);
  std::set<std::string> names;
  for (const int m : ifc.of("IFCMATERIAL")) names.insert(ifc.at(m).args[0]);
  EXPECT_EQ(names.size(), ifc.of("IFCMATERIAL").size());  // no name twice
  EXPECT_EQ(ifc.of("IFCMATERIAL").size(), 5u + 3);         // the board's two layers are the sided wall's board and stud
  // The floor's layers in order, top down, adding up to its thickness.
  bool floorSet = false;
  for (const int s : ifc.of("IFCMATERIALLAYERSET")) {
    if (ifc.at(s).args[1] != "'F1'") continue;
    floorSet = true;
    double sum = 0.0;
    for (const int l : refsIn(ifc.at(s).args[0])) sum += std::stod(ifc.at(l).args[1]);
    EXPECT_NEAR(sum, 144.0, 1e-9);
  }
  EXPECT_TRUE(floorSet);
  EXPECT_NE(text->find(".AXIS3.,.NEGATIVE."), std::string::npos);
  EXPECT_NE(text->find(".AXIS2."), std::string::npos);

  int partitionEntity = 0;
  for (int wall : ifc.of("IFCWALL"))
    if (ifc.at(wall).args[7] == "'" + partition.get<std::string>() + "'") partitionEntity = wall;
  ASSERT_NE(partitionEntity, 0);
  const auto& wall = ifc.at(partitionEntity).args;
  const int placement = refsIn(wall[5]).front();
  const int frame = refsIn(ifc.at(placement).args[1]).front();
  EXPECT_EQ(ifc.point(refsIn(ifc.at(frame).args[0]).front()), (std::vector<double>{3000, 65, 0}));
  EXPECT_EQ(ifc.point(refsIn(ifc.at(frame).args[2]).front()), (std::vector<double>{0, 1, 0}));
  const auto reps = refsIn(ifc.at(refsIn(wall[6]).front()).args[2]);
  ASSERT_EQ(reps.size(), 2u);
  const auto& axis = ifc.at(reps[1]).args;
  EXPECT_EQ(axis[1], "'Axis'");
  EXPECT_EQ(axis[2], "'Curve2D'");
  const int axisLine = refsIn(axis[3]).front();
  const auto points = refsIn(ifc.at(axisLine).args[0]);
  ASSERT_EQ(points.size(), 2u);
  EXPECT_EQ(ifc.point(points[0]), (std::vector<double>{0, 0}));
  EXPECT_EQ(ifc.point(points[1]), (std::vector<double>{3870, 0}));
  EXPECT_NEAR(ifc.volume(partitionEntity), volume(partition.get<std::string>()), 1.0);
}

// docs/lanes/exchange1.md: a column, a beam or a rafter carries its section, its line and its timber; a whole one is its
// section swept along that line, a cut one keeps the solid as it is, on the same axes.
TEST_F(IfcExport, MembersCarryTheirSectionAxisAndTimber) {
  ASSERT_TRUE(modeler.setLevels({{"", "GL", 0}, {"", "土台天端", 570}, {"", "1FL", 600}, {"", "2FL", 3500}}));
  ok("set_structural_materials", {{"items", {{{"role", "column"}, {"material", "ひのき"}, {"grade", "E90"}, {"moisture", "D20"}, {"source", "s"}}}}});
  auto member = [&](const char* role, json start, json end, double width, double depth, json more = json::object()) {
    json args = {{"start", start}, {"end", end}, {"role", role}, {"section", {{"kind", "rectangle"}, {"width", width}, {"depth", depth}}}};
    args.update(more);
    return ok("create_member", args)["id"].get<std::string>();
  };
  const std::string column = member("column", {1000, 2000, 570}, {1000, 2000, 3300}, 105, 120);
  std::string second = member("column", {3000, 2000, 570}, {3000, 2000, 3300}, 105, 120);
  const std::string beam = member("floor_beam", {0, 2000, 3460}, {3640, 2000, 3460}, 105, 240, {{"anchor", {{"across", "center"}, {"up", "top"}}}});
  const std::string rafter = member("rafter", {0, 0, 6000}, {3000, 1500, 7000}, 45, 90);
  const std::string sill = member("sill", {0, 0, 570}, {3640, 0, 570}, 105, 105, {{"anchor", {{"across", "right"}, {"up", "top"}}}});
  // A notch in one column: no longer its section swept.
  const std::string cutter = ok("create_box", {{"origin", {2900, 1900, 1500}}, {"width", 100}, {"depth", 200}, {"height", 300}})["id"];
  second = ok("boolean", {{"operation", "subtract"}, {"ids", {second, cutter}}})["id"];
  ASSERT_TRUE(modeler.setAttribute({second}, "kind", "column"));  // the solid cut is a new object: told what it is again

  sbr::doc::IfcSummary summary;
  const auto text = sbr::doc::ifcText(modeler, "members.ifc", &summary);
  ASSERT_TRUE(text) << text.error();
  const Ifc ifc(*text);
  expectWellFormed(ifc);
  EXPECT_EQ(summary.sections, 5);
  for (const std::string& id : {column, second, beam, rafter, sill}) {
    const int e = ifc.byTag(id);
    ASSERT_NE(e, 0) << name(id);
    // The same solid at the same place, whatever axes it is written on.
    EXPECT_NEAR(ifc.volume(e), volume(id), 1e-5 * volume(id)) << name(id);
    const Bnd_Box model = sbr::geom::exactBounds(modeler.document().worldShape(*modeler.document().find(id)));
    EXPECT_LT(model.CornerMin().Distance(ifc.box(e).CornerMin()), 0.01) << name(id);
    EXPECT_LT(model.CornerMax().Distance(ifc.box(e).CornerMax()), 0.01) << name(id);
    // Its body and its line, a type of its section, its material a profile of that section.
    const auto reps = refsIn(ifc.at(refsIn(ifc.at(e).args[6])[0]).args[2]);
    ASSERT_EQ(reps.size(), 2u);
    EXPECT_EQ(ifc.at(reps[0]).args[2], id == second ? "'Brep'" : "'SweptSolid'") << name(id);
    EXPECT_EQ(ifc.at(reps[1]).args[2], "'Curve3D'");
    EXPECT_NE(ifc.related("IFCRELDEFINESBYTYPE", e), 0);
    EXPECT_EQ(ifc.at(ifc.related("IFCRELASSOCIATESMATERIAL", e)).type, "IFCMATERIALPROFILESETUSAGE");
  }
  // The two columns are of one type, their section 105 x 120.
  const int c = ifc.byTag(column);
  EXPECT_EQ(ifc.related("IFCRELDEFINESBYTYPE", c), ifc.related("IFCRELDEFINESBYTYPE", ifc.byTag(second)));
  const int usage = ifc.related("IFCRELASSOCIATESMATERIAL", c);
  EXPECT_EQ(ifc.at(usage).args[1], "5");  // the line runs through the section's middle
  const int one = refsIn(ifc.at(refsIn(ifc.at(usage).args[0])[0]).args[2])[0];
  const int profile = refsIn(ifc.at(one).args[3])[0], timber = refsIn(ifc.at(one).args[2])[0];
  EXPECT_EQ(ifc.at(profile).args[3], "105.");
  EXPECT_EQ(ifc.at(profile).args[4], "120.");
  EXPECT_EQ(ifc.at(timber).args[0], Ifc::step("ひのき E90 D20"));
  EXPECT_EQ(ifc.at(timber).args[2], "'wood'");
  bool species = false, grade = false;
  for (int p : ifc.of("IFCMATERIALPROPERTIES"))
    for (int v : refsIn(ifc.at(p).args[2])) {
      species |= ifc.at(v).args[0] == "'Species'" && ifc.at(v).args[2] == "IFCLABEL(" + Ifc::step("ひのき") + ")";
      grade |= ifc.at(v).args[0] == "'StrengthGrade'" && ifc.at(v).args[2] == "IFCLABEL('E90')";
    }
  EXPECT_TRUE(species && grade);
  EXPECT_EQ(ifc.property(c, "Qto_ColumnBaseQuantities", "Length"), "2730.");
  EXPECT_EQ(ifc.property(c, "Qto_ColumnBaseQuantities", "CrossSectionArea"), "0.0126");
  EXPECT_EQ(ifc.property(c, "Pset_ColumnCommon", "LoadBearing"), "IFCBOOLEAN(.T.)");
  // Storeys: a column on the sill's top is of 1FL, the sill and the 2nd floor's beam of the floors they carry; nothing
  // is in 土台天端, which is no floor.
  EXPECT_EQ(ifc.storey(c), "'1FL'");
  EXPECT_EQ(ifc.storey(ifc.byTag(sill)), "'1FL'");
  EXPECT_EQ(ifc.storey(ifc.byTag(beam)), "'2FL'");
  EXPECT_EQ(ifc.of("IFCBUILDINGSTOREY").size(), 4u);
  // Moved to another place, the ids stay; and the species not given is said, not made up.
  bool said = false;
  for (const auto& n : summary.notes) said |= n.find("species is not given") != std::string::npos;
  EXPECT_FALSE(said);  // these members have no class of material: nothing is claimed of them
}

// A door's hinge and way of opening on IFC's axes: y is the way it opens, left and right are told looking along y. The
// hinge as the model draws it (its swing symbol) must be at the side IFC says.
TEST_F(IfcExport, DoorsOpenTheWayTheModelDrawsThem) {
  const std::string wall = ok("create_wall", {{"points", {{0, 0}, {8000, 0}}}, {"thickness", 150}, {"height", 2600}})["ids"][0];
  ok("place_openings", {{"host", wall}, {"face_normal", {0, -1, 0}}, {"count", 1}, {"width", 800}, {"height", 2000}, {"sill", 0}});
  auto door = [&](json fitting) {
    ok("set_opening_fittings", {{"host", wall}, {"fitting", fitting}});
    const auto text = sbr::doc::ifcText(modeler, "door.ifc");
    EXPECT_TRUE(text);
    Ifc ifc(*text);
    expectWellFormed(ifc);
    const int e = ifc.of("IFCDOOR").at(0);
    const gp_Trsf t = ifc.placed(e);
    struct { std::string operation; gp_Vec opens; gp_Pnt left; } out;
    out.operation = ifc.at(e).args[11];
    out.opens = gp_Vec(0, 1, 0).Transformed(t);
    out.left = gp_Pnt(0, 0, 0).Transformed(t);  // the lower left corner, seen along y
    const Bnd_Box box = ifc.box(e);
    EXPECT_GT(box.CornerMin().X(), 3599);  // the opening is 800 in the middle of 8000
    EXPECT_LT(box.CornerMax().X(), 4401);
    EXPECT_GT(box.CornerMin().Y(), -150);  // the handles stand out of the wall
    EXPECT_LT(box.CornerMax().Y(), 150);
    return out;
  };
  // Cut from the side y = -75, its normal -y. Inwards: it opens to +y; seen from there (looking to -y) right is x = 3600.
  auto d = door({{"type", "swing_single"}, {"hinge", "right"}, {"swing", "in"}});
  EXPECT_NEAR(d.opens.Y(), 1, 1e-9);
  EXPECT_NEAR(d.left.X(), 3600, 1e-6);
  EXPECT_EQ(d.operation, ".SINGLE_SWING_LEFT.");  // hinged at x = 3600, the left looking to +y
  // Outwards: it opens to -y; seen from there (looking to +y) right is x = 4400.
  d = door({{"type", "swing_single"}, {"hinge", "right"}, {"swing", "out"}});
  EXPECT_NEAR(d.opens.Y(), -1, 1e-9);
  EXPECT_NEAR(d.left.X(), 4400, 1e-6);
  EXPECT_EQ(d.operation, ".SINGLE_SWING_LEFT.");
  EXPECT_EQ(door({{"type", "swing_single"}, {"hinge", "left"}, {"swing", "in"}}).operation, ".SINGLE_SWING_RIGHT.");
  // A sliding door told from the cut side (looking to +y): right is x = 4400, as IFC says it.
  d = door({{"type", "sliding_single"}, {"slide", "right"}});
  EXPECT_NEAR(d.left.X(), 3600, 1e-6);
  EXPECT_EQ(d.operation, ".SLIDING_TO_RIGHT.");
  EXPECT_EQ(door({{"type", "folding"}, {"fold", "right"}, {"swing", "in"}}).operation, ".FOLDING_TO_RIGHT.");
  EXPECT_EQ(door({{"type", "folding"}, {"fold", "right"}, {"swing", "out"}}).operation, ".FOLDING_TO_LEFT.");
  EXPECT_EQ(door({{"type", "swing_unequal"}}).operation, ".DOUBLE_DOOR_SINGLE_SWING.");
}

// What a wall, its windows and the rooms know goes along: insulation, U values, glass, the boundaries of the rooms.
TEST_F(IfcExport, PerformanceTypesAndRoomBoundaries) {
  ASSERT_TRUE(modeler.setLevels({{"", "1FL", 0}, {"", "2FL", 2800}}));
  const json outer = ok("create_wall", {{"points", {{0, 0}, {6000, 0}, {6000, 4000}, {0, 4000}, {0, 0}}}, {"type", "exterior_siding"}, {"height", 2800}})["ids"];
  const std::string inner = ok("create_wall", {{"points", {{3000, 0}, {3000, 4000}}}, {"type", "interior_board"}, {"height", 2800}})["ids"][0];
  auto facing = [&](const std::string& id, double nx, double ny) {
    ok("place_openings", {{"host", id}, {"face_normal", {nx, ny, 0}}, {"count", 1}, {"width", 700}, {"height", 1000}, {"sill", 900}});
  };
  const auto at = [&](double x, double y) {  // the outer wall whose middle is there (drawn round, their order is the app's)
    for (const auto& id : outer) {
      const Bnd_Box b = sbr::geom::exactBounds(modeler.document().worldShape(*modeler.document().find(id)));
      if (std::hypot((b.CornerMin().X() + b.CornerMax().X()) / 2 - x, (b.CornerMin().Y() + b.CornerMax().Y()) / 2 - y) < 100) return id.get<std::string>();
    }
    return std::string();
  };
  const std::string east = at(6000, 2000), southWall = at(3000, 0);
  facing(east, 1, 0);  // to the east: the room on that side alone looks out of it
  ok("place_openings", {{"host", inner}, {"face_normal", {1, 0, 0}}, {"count", 1}, {"width", 700}, {"height", 2000}, {"sill", 0}});  // no fitting
  ok("set_opening_fittings", {{"host", east}, {"fitting", {{"type", "sliding_double"}}}});
  ok("set_opening_performance", {{"host", east}, {"u_value", 2.33}, {"glass", "Low-E"}, {"glass_solar_gain", 0.4}, {"source", "catalogue"}});
  ok("set_insulation", {{"ids", {southWall}}, {"material", "グラスウール"}, {"thickness_mm", 105}, {"conductivity", 0.038}, {"placement", "fill"}, {"source", "s"}});
  ok("create_room", {{"at", {1500, 2000}}, {"name", "W"}});
  ok("create_room", {{"at", {4500, 2000}}, {"name", "E"}});
  sbr::doc::IfcSummary summary;
  const auto text = sbr::doc::ifcText(modeler, "rooms.ifc", &summary);
  ASSERT_TRUE(text) << text.error();
  const Ifc ifc(*text);
  expectWellFormed(ifc);
  const int window = ifc.of("IFCWINDOW").at(0), south = ifc.byTag(southWall);
  EXPECT_EQ(ifc.property(window, "Pset_WindowCommon", "ThermalTransmittance"), "IFCTHERMALTRANSMITTANCEMEASURE(2.33)");
  EXPECT_EQ(ifc.property(window, "Pset_WindowCommon", "IsExternal"), "IFCBOOLEAN(.T.)");
  EXPECT_EQ(ifc.property(window, "Pset_DoorWindowGlazingType", "SolarHeatGainTransmittance"), "IFCNORMALISEDRATIOMEASURE(0.4)");
  EXPECT_EQ(ifc.at(ifc.related("IFCRELDEFINESBYTYPE", window)).type, "IFCWINDOWTYPE");
  EXPECT_EQ(ifc.property(south, "SketchBRep_Insulation", "Thickness"), "IFCPOSITIVELENGTHMEASURE(105.)");
  EXPECT_EQ(ifc.property(south, "SketchBRep_Insulation", "ThermalConductivity"), "IFCTHERMALCONDUCTIVITYMEASURE(0.038)");
  EXPECT_EQ(ifc.property(south, "Pset_WallCommon", "LoadBearing"), "");  // no bearing wall put in: nothing is said
  // Boundaries: each room its four walls; the window of the east room only; the plain opening (virtual) of both.
  std::map<std::string, std::map<int, std::string>> around;
  for (int b : ifc.of("IFCRELSPACEBOUNDARY")) {
    const Entity& e = ifc.at(b);
    around[ifc.at(refsIn(e.args[4])[0]).args[2]][refsIn(e.args[5])[0]] = e.args[7] + e.args[8];
  }
  ASSERT_EQ(around.size(), 2u);
  EXPECT_EQ(around["'W'"].count(window), 0u);
  EXPECT_EQ(around["'E'"][window], ".PHYSICAL..EXTERNAL.");
  EXPECT_EQ(around["'E'"][ifc.byTag(inner)], ".PHYSICAL..INTERNAL.");
  int plain = 0;
  for (int o : ifc.of("IFCOPENINGELEMENT"))
    for (auto& [room, of] : around) plain += of.count(o) && of[o] == ".VIRTUAL..INTERNAL.";
  EXPECT_EQ(plain, 2);
  EXPECT_EQ(around["'W'"].size(), 4u + 1);
  EXPECT_EQ(around["'E'"].size(), 4u + 2);
  // Glass is seen through.
  bool clear = false;
  for (int s : ifc.of("IFCSURFACESTYLESHADING")) clear |= ifc.at(s).args[1] == "0.55";
  EXPECT_TRUE(clear);
}

// The site, the way north, the services: where they are, told as what they are; no solids are made up for them.
TEST_F(IfcExport, SiteAndServices) {
  ASSERT_TRUE(modeler.setLevels({{"", "GL", 0}, {"", "1FL", 600}}));
  ok("create_wall", {{"points", {{0, 0}, {6000, 0}, {6000, 4000}, {0, 4000}, {0, 0}}}, {"thickness", 150}, {"height", 2600}, {"base", 600}});
  const std::string edge = ok("create_line", {{"points", {{-2000, -3000, 0}, {8000, -3000, 0}, {8000, 6000, 0}, {-2000, 6000, 0}, {-2000, -3000, 0}}}})["id"];
  ok("set_site_boundary", {{"outline", edge}, {"source", "s"}});
  ok("set_site_north", {{"angle", 30}, {"source", "s"}});
  ok("set_vicinity_map", {{"lat", 35.5}, {"lon", 139.75}});
  ok("set_project_outline", {{"items", {{"address", "A 1-2"}, {"project_name", "House"}, {"client", "Someone"}}}});
  ASSERT_TRUE(modeler.placeDevice("smoke_detector", gp_Pnt(1000, 1000, 3000), std::nullopt, "", "ceiling"));
  ASSERT_TRUE(modeler.placeDevice("water_meter", gp_Pnt(-1000, -1000, 0), std::nullopt, "", ""));
  ASSERT_TRUE(sbr::doc::addPipeRun(modeler, {"water", {{-1000, -1000, -300}, {2000, -1000, -300}, {2000, 1000, -300}}, "20A"}));
  const std::string product = sbr::doc::fixtureProductsOf("toilet").empty() ? std::string() : sbr::doc::fixtureProductsOf("toilet").front()->id;
  ASSERT_FALSE(product.empty());
  const auto toilet = sbr::doc::placeFixture(modeler, product, gp_Pnt(3000, 2000, 600), gp_Dir(1, 0, 0));
  ASSERT_TRUE(toilet) << toilet.error();
  sbr::doc::IfcSummary summary;
  const auto text = sbr::doc::ifcText(modeler, "site.ifc", &summary);
  ASSERT_TRUE(text) << text.error();
  const Ifc ifc(*text);
  expectWellFormed(ifc);
  EXPECT_EQ(summary.fixtures, 1);
  EXPECT_EQ(summary.devices, 2);
  EXPECT_EQ(summary.pipes, 1);
  EXPECT_EQ(summary.skipped, 0);
  const int site = ifc.of("IFCSITE")[0];
  EXPECT_EQ(ifc.at(site).args[9], "(35,30,0,0)");
  EXPECT_EQ(ifc.at(site).args[10], "(139,45,0,0)");
  EXPECT_EQ(ifc.property(site, "Qto_SiteBaseQuantities", "GrossArea"), "90.");
  EXPECT_EQ(text->find("Someone"), std::string::npos);  // no person's name goes into the file
  EXPECT_EQ(ifc.at(ifc.of("IFCPROJECT")[0]).args[2], "'House'");
  const auto north = ifc.point(refsIn(ifc.at(ifc.of("IFCGEOMETRICREPRESENTATIONCONTEXT")[0]).args[5])[0]);
  EXPECT_NEAR(north[0], 0.5, 1e-5);  // 30 degrees clockwise from +y
  EXPECT_NEAR(north[1], std::sqrt(3.0) / 2, 1e-5);
  EXPECT_EQ(ifc.at(ifc.of("IFCSENSOR").at(0)).args[8], ".SMOKESENSOR.");
  EXPECT_EQ(ifc.storey(ifc.of("IFCSENSOR")[0]), "'1FL'");
  EXPECT_EQ(ifc.storey(ifc.of("IFCFLOWMETER").at(0)), "'GL'");
  // The toilet's front is its -y: it looks to +x in the world; its outline is around its place.
  const int pan = ifc.of("IFCSANITARYTERMINAL").at(0);
  EXPECT_EQ(ifc.at(pan).args[8], ".TOILETPAN.");
  EXPECT_NEAR(gp_Vec(0, -1, 0).Transformed(ifc.placed(pan)).X(), 1, 1e-9);
  EXPECT_LT(gp_Pnt(0, 0, 0).Transformed(ifc.placed(pan)).Distance(gp_Pnt(3000, 2000, 600)), 1e-6);
  // The pipe is of the cold water's system.
  EXPECT_EQ(ifc.at(ifc.of("IFCDISTRIBUTIONSYSTEM").at(0)).args[6], ".DOMESTICCOLDWATER.");
  EXPECT_EQ(refsIn(ifc.at(ifc.of("IFCRELASSIGNSTOGROUP").at(0)).args[4])[0], ifc.of("IFCPIPESEGMENT").at(0));
  EXPECT_EQ(ifc.property(ifc.of("IFCPIPESEGMENT")[0], "Qto_PipeSegmentBaseQuantities", "Length"), "5000.");
}
