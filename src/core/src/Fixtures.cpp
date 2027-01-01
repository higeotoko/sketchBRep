// docs/lanes/fixtures.md. See Fixtures.h.
#include "sbr/InputGuard.h"  // lane importfuzz1
#include "sbr/doc/Fixtures.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <map>
#include <sstream>
#include <tuple>

#include <gp_Trsf.hxx>
#include <gp_Vec.hxx>
#include <nlohmann/json.hpp>

#include "sbr/doc/Document.h"
#include "sbr/doc/Mep.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

namespace sbr::doc {
namespace {

using json = nlohmann::ordered_json;
namespace fs = std::filesystem;
constexpr double kPi = 3.14159265358979323846;

std::string str(const json& j, const char* key) {
  return j.is_object() && j.contains(key) && j.at(key).is_string() ? j.at(key).get<std::string>() : std::string();
}
double num(const json& j, const char* key, double none = 0) {
  return j.is_object() && j.contains(key) && j.at(key).is_number() ? j.at(key).get<double>() : none;
}
std::pair<double, double> pairOf(const json& j, const char* key) {
  if (!j.is_object() || !j.contains(key) || !j.at(key).is_array() || j.at(key).size() != 2) return {0, 0};
  const json& a = j.at(key);
  return {a[0].is_number() ? a[0].get<double>() : 0, a[1].is_number() ? a[1].get<double>() : 0};
}
std::string mm(double v) { return std::to_string(std::llround(v)); }

FixtureFamily parseFamily(const json& j) {
  FixtureFamily f;
  f.id = str(j, "family");
  f.kind = str(j, "kind");
  f.maker = str(j, "maker");
  f.series = str(j, "series");
  const json source = j.value("source", json::object());
  f.catalog = str(source, "catalog");
  f.issued = str(source, "issued");
  f.pages = str(source, "pages");
  f.readOn = str(source, "read_on");
  // Named copies: a temporary json's members must not be looped over (the temporary is gone first; Linux CI crashed).
  const json notes = j.value("notes", json::array());
  for (const auto& n : notes)
    if (n.is_string()) f.notes.push_back(n.get<std::string>());
  const json common = j.value("common", json::object());
  for (const auto& [key, value] : common.items()) {
    if (value.is_string()) f.common.emplace_back(key, value.get<std::string>());
    else if (value.is_number()) f.common.emplace_back(key, mm(value.get<double>()));
    else if (value.is_array()) {
      std::string words;
      for (const auto& v : value)
        if (v.is_string()) words += (words.empty() ? "" : "・") + v.get<std::string>();
      f.common.emplace_back(key, words);
    }
  }
  const json products = j.value("products", json::array());
  for (const auto& p : products) {
    FixtureProduct d;
    d.id = str(p, "id");
    d.label = str(p, "label");
    d.family = f.id;
    d.kind = f.kind;
    d.series = str(p, "series").empty() ? f.series : str(p, "series");
    d.size = str(p, "size");
    d.model = str(p, "model");
    d.layout = str(p, "layout");
    d.material = str(p, "material");
    d.page = str(p, "page");
    d.width = num(p, "width");
    d.depth = num(p, "depth");
    d.height = num(p, "height");
    std::tie(d.innerW, d.innerD) = pairOf(p, "inner");
    std::tie(d.installW, d.installD) = pairOf(p, "install_min");
    std::tie(d.gridW, d.gridD) = pairOf(p, "grid_cc");
    d.tubWidth = num(p, "tub_width", -1);
    d.onGrid = p.value("on_910_grid", true);
    const json types = p.value("types", json::array());
    for (const auto& t : types)
      if (t.is_string()) d.types.push_back(t.get<std::string>());
    d.tank = p.value("tank", false);
    std::tie(d.spaceW, d.spaceD) = pairOf(p, "space_min");
    if (d.id.empty() || d.width <= 0 || d.depth <= 0) continue;
    f.products.push_back(std::move(d));
  }
  return f;
}

// Like the sash catalog (docs/lanes/sash.md): SBR_FIXTURE_DIR, the program's folder's fixtures\, the source tree's.
std::vector<fs::path> fixtureFolders() {
  std::vector<fs::path> out;
  if (const char* env = std::getenv("SBR_FIXTURE_DIR"); env && *env) out.push_back(fs::u8path(env));
#ifdef _WIN32
  std::wstring exe(32768, L'\0');
  const DWORD n = GetModuleFileNameW(nullptr, exe.data(), static_cast<DWORD>(exe.size()));
  if (n > 0 && n < exe.size()) {
    exe.resize(n);
    out.push_back(fs::path(exe).parent_path() / "fixtures");
  }
#else
  std::error_code ec;
  const fs::path exe = fs::read_symlink("/proc/self/exe", ec);
  if (!ec) out.push_back(exe.parent_path() / "fixtures");
#endif
#ifdef SBR_FIXTURE_SOURCE_DIR
  out.push_back(fs::u8path(SBR_FIXTURE_SOURCE_DIR));
#endif
  return out;
}
struct Loaded {
  std::vector<FixtureFamily> families;
  std::vector<std::string> unread;
  std::string folder;
};
const Loaded& loaded() {
  static const Loaded all = [] {
    Loaded out;
    for (const fs::path& folder : fixtureFolders()) {
      std::error_code ec;
      if (!fs::is_directory(folder, ec)) continue;
      std::vector<fs::path> files;
      for (const auto& e : fs::directory_iterator(folder, ec))
        if (e.is_regular_file() && e.path().extension() == ".json") files.push_back(e.path());
      if (files.empty()) continue;
      std::sort(files.begin(), files.end());
      for (const fs::path& f : files) {
        // Lane importfuzz1: one that cannot be read is said (fixtureCatalogUnread), and does not take the others with it.
        bool read = false;
        try {
          const auto text = wholeJson(f.u8string());
          const json j = text ? json::parse(*text, nullptr, false) : json();
          read = !j.is_discarded() && text;
          if (j.is_object() && j.contains("family") && j.contains("kind")) out.families.push_back(parseFamily(j));
        } catch (const std::exception&) {
          read = false;
        }
        if (!read) out.unread.push_back(f.filename().u8string());
      }
      // The screens' order: the kinds' order, then the files'.
      std::stable_sort(out.families.begin(), out.families.end(), [](const FixtureFamily& a, const FixtureFamily& b) {
        const auto rank = [](const std::string& kind) {
          const auto& kinds = fixtureKinds();
          for (std::size_t i = 0; i < kinds.size(); ++i)
            if (kinds[i].first == kind) return i;
          return kinds.size();
        };
        return rank(a.kind) < rank(b.kind);
      });
      out.folder = folder.u8string();
      break;
    }
    return out;
  }();
  return all;
}

std::string attr(const Object& o, const char* key) {
  const auto it = o.attributes.find(key);
  return it == o.attributes.end() ? std::string() : it->second;
}
std::string dirText(double x, double y) {
  char buf[64];
  std::snprintf(buf, sizeof buf, "%.6f %.6f", x, y);
  return buf;
}

// --- rooms -----------------------------------------------------------------------------

struct Room {
  RoomInfo info;
  double z0 = 0, z1 = 0;
  const std::vector<gp_Pnt>& outline() const {
    return info.innerKnown && info.inner.size() >= 3 ? info.inner : info.centre;
  }
};
std::vector<Room> closedRooms(const Document& document) {
  std::map<std::string, std::string> levelNames;
  for (const FloorLevel& l : document.settings().levels) levelNames[l.id] = l.name;
  std::vector<double> floors;
  for (const FloorLevel& l : document.settings().levels) floors.push_back(l.elevation);
  std::sort(floors.begin(), floors.end());
  std::vector<Room> rooms;
  for (RoomInfo& r : Modeler::roomsIn(document)) {
    if (!r.closed || r.centre.size() < 3) continue;
    Room room;
    room.z0 = r.at.Z() - 50.0;
    room.z1 = r.at.Z() + 3000.0;
    for (double f : floors)
      if (f > r.at.Z() + 1.0) {
        room.z1 = f;
        break;
      }
    if (const auto name = levelNames.find(r.level); name != levelNames.end()) r.level = name->second;  // 1FL, not its id
    room.info = std::move(r);
    rooms.push_back(std::move(room));
  }
  return rooms;
}
bool inside(const std::vector<gp_Pnt>& outline, double x, double y) {
  bool in = false;
  for (std::size_t i = 0, j = outline.size() - 1; i < outline.size(); j = i++) {
    const gp_Pnt& a = outline[i];
    const gp_Pnt& b = outline[j];
    if ((a.Y() > y) != (b.Y() > y) && x < (b.X() - a.X()) * (y - a.Y()) / (b.Y() - a.Y()) + a.X()) in = !in;
  }
  return in;
}
const Room* roomAt(const std::vector<Room>& rooms, const gp_Pnt& p) {
  for (const Room& r : rooms)
    if (p.Z() >= r.z0 && p.Z() < r.z1 && inside(r.info.centre, p.X(), p.Y())) return &r;
  return nullptr;
}
double signedArea(const std::vector<gp_Pnt>& outline) {
  double a = 0;
  for (std::size_t i = 0, j = outline.size() - 1; i < outline.size(); j = i++)
    a += outline[j].X() * outline[i].Y() - outline[i].X() * outline[j].Y();
  return a / 2;
}
// Where the line from `at` along `d` (horizontal) crosses the outline: the nearest crossing ahead (t > 0) and behind
// (t < 0). Nothing (the point is not inside) when either side has none.
std::optional<std::pair<double, double>> chord(const std::vector<gp_Pnt>& outline, const gp_Pnt& at, const gp_Dir& d) {
  double ahead = 1e18, behind = -1e18;
  for (std::size_t i = 0, j = outline.size() - 1; i < outline.size(); j = i++) {
    const double ax = outline[j].X(), ay = outline[j].Y(), bx = outline[i].X(), by = outline[i].Y();
    const double ex = bx - ax, ey = by - ay;
    const double den = d.X() * ey - d.Y() * ex;
    if (std::abs(den) < 1e-12) continue;
    const double wx = ax - at.X(), wy = ay - at.Y();
    const double t = (wx * ey - wy * ex) / den;  // along d
    const double u = (wx * d.Y() - wy * d.X()) / den;  // along the edge
    if (u < -1e-9 || u > 1 + 1e-9) continue;
    if (t > 1e-9) ahead = std::min(ahead, t);
    else if (t < -1e-9) behind = std::max(behind, t);
  }
  if (ahead > 1e17 || behind < -1e17) return std::nullopt;
  return std::make_pair(behind, ahead);
}

gp_Dir across(const gp_Dir& front) { return gp_Dir(-front.Y(), front.X(), 0); }  // to the left as one faces it

}  // namespace

// --- the catalog -------------------------------------------------------------------------

const std::vector<std::pair<std::string, std::string>>& fixtureKinds() {
  static const std::vector<std::pair<std::string, std::string>> kinds = {
      {"unit_bath", "ユニットバス"}, {"toilet", "便器"}, {"washbasin", "洗面化粧台"}, {"kitchen", "キッチン"},
      {"laundry_pan", "洗濯機パン"}};
  return kinds;
}
std::string fixtureKindLabel(const std::string& kind) {
  for (const auto& [key, label] : fixtureKinds())
    if (key == kind) return label;
  return kind;
}
const std::vector<FixtureFamily>& fixtureCatalog() { return loaded().families; }
std::string fixtureCatalogFolder() { return loaded().folder; }
const std::vector<std::string>& fixtureCatalogUnread() { return loaded().unread; }

const FixtureProduct* fixtureProduct(const std::string& id, const FixtureFamily** family) {
  for (const FixtureFamily& f : fixtureCatalog())
    for (const FixtureProduct& p : f.products)
      if (p.id == id) {
        if (family) *family = &f;
        return &p;
      }
  return nullptr;
}
std::vector<const FixtureProduct*> fixtureProductsOf(const std::string& kind) {
  std::vector<const FixtureProduct*> out;
  for (const FixtureFamily& f : fixtureCatalog())
    for (const FixtureProduct& p : f.products)
      if (p.kind == kind) out.push_back(&p);
  return out;
}
std::string fixtureSourceText(const FixtureFamily& f) {
  std::string out = f.maker + " " + f.series + "：" + f.catalog;
  if (!f.issued.empty()) out += "（" + f.issued + "）";
  if (!f.pages.empty()) out += " " + f.pages;
  if (!f.readOn.empty()) out += "、" + f.readOn + " 読み";
  return out;
}

// --- placed fixtures ---------------------------------------------------------------------

bool isFixture(const Object& o) { return attr(o, "kind") == "fixture" && std::holds_alternative<TextNote>(o.recipe.base); }

// Lane sheeteyes2: a kitchen's sink across its width, from its middle (the plan symbol's and the services drawing's, one rule).
std::pair<double, double> kitchenSinkAcross(const FixtureProduct& p) {
  const double margin = 150, width = std::min(800.0, p.width * 0.3);
  return {p.width / 2 - margin - width, p.width / 2 - margin};
}

std::vector<gp_Pnt> FixtureInfo::outline() const {
  if (!product) return {};
  const gp_Vec f(front), s(across(front));
  const double w = product->width / 2, d = product->depth / 2;
  return {position.Translated(s * w - f * d), position.Translated(-s * w - f * d), position.Translated(-s * w + f * d),
          position.Translated(s * w + f * d)};
}

gp_Pnt FixtureInfo::plumbingPoint() const {
  if (!product || product->kind != "kitchen") return position;
  const auto [x0, x1] = kitchenSinkAcross(*product);
  const double d = product->depth / 2, y0 = -d + 80, y1 = std::min(d - 80, -d + 80 + 450);
  return position.Translated(gp_Vec(across(front)) * ((mirrored ? -1.0 : 1.0) * (x0 + x1) / 2) + gp_Vec(front) * ((y0 + y1) / 2));
}

FixtureInfo fixtureOf(const Object& o, const gp_Trsf& w) {
  FixtureInfo f;
  f.id = o.id;
  f.productId = attr(o, "fixture_product");
  f.kind = attr(o, "fixture");
  f.product = fixtureProduct(f.productId);
  f.position = std::get<TextNote>(o.recipe.base).position.Transformed(w);
  double x = 0, y = -1;
  if (std::sscanf(attr(o, "fixture_front").c_str(), "%lf %lf", &x, &y) == 2 && std::hypot(x, y) > 1e-9) {
    const gp_Dir d = gp_Dir(x, y, 0).Transformed(w);
    if (std::hypot(d.X(), d.Y()) > 1e-9) f.front = gp_Dir(d.X(), d.Y(), 0);
  }
  f.mirrored = attr(o, "fixture_mirror") == "1";
  return f;
}

std::vector<FixtureInfo> fixturesIn(const Document& document) {
  std::vector<FixtureInfo> out;
  for (const Object& o : document.objects())
    if (isFixture(o)) out.push_back(fixtureOf(o, document.worldTransform(o)));
  return out;
}

FixtureFit fitFixture(const Document& document, const FixtureProduct& product, const gp_Pnt& pick) {
  FixtureFit out;
  out.position = pick;
  const auto rooms = closedRooms(document);
  const Room* room = roomAt(rooms, pick);
  if (!room) {
    out.said = "室の外なので、クリックした所に南向き（図の下向き）で置きます。プロパティで向きを変えられます";
    return out;
  }
  out.inRoom = true;
  out.room = room->info.name;
  const std::vector<gp_Pnt>& outline = room->outline();
  const std::string face = room->info.innerKnown ? "内法" : "壁芯（内法が出せない室）";
  // The edges, longest first gives the room's way.
  std::size_t longest = 0;
  double longestLength = -1;
  for (std::size_t i = 0, j = outline.size() - 1; i < outline.size(); j = i++) {
    const double l = std::hypot(outline[i].X() - outline[j].X(), outline[i].Y() - outline[j].Y());
    if (l > longestLength) longestLength = l, longest = i;
  }
  if (product.kind == "unit_bath") {
    const std::size_t prev = longest == 0 ? outline.size() - 1 : longest - 1;
    gp_Dir a(outline[longest].X() - outline[prev].X(), outline[longest].Y() - outline[prev].Y(), 0);
    gp_Dir b = across(a);
    const auto ca = chord(outline, pick, a), cb = chord(outline, pick, b);
    if (!ca || !cb) {
      out.said = "室の形が読めないので、クリックした所に置きます";
      return out;
    }
    // Along each way the room's span through the click: [behind, ahead] of it.
    std::pair<double, double> sa = *ca, sb = *cb;
    double la = sa.second - sa.first, lb = sb.second - sb.first;
    // The long side along the room's longer way; in a square room, the way the click is off the middle.
    const double offA = (sa.first + sa.second) / 2, offB = (sb.first + sb.second) / 2;  // the middle from the click
    if (lb > la + 1.0 || (std::abs(lb - la) <= 1.0 && std::abs(offB) > std::abs(offA)))
      std::swap(a, b), std::swap(la, lb), std::swap(sa, sb);
    // Each way: in the middle when the room is about the bath's size; in a larger room (a washroom with the bath in it)
    // to the end nearer the click, with the clearance its 据付必要寸法 leaves.
    const auto place = [](const std::pair<double, double>& span, double need, bool& snug) {
      snug = span.second - span.first >= need + 300.0;
      if (!snug) return (span.first + span.second) / 2;
      return span.second < -span.first ? span.second - need / 2 : span.first + need / 2;
    };
    bool snugA = false, snugB = false;
    const double ta = place(sa, product.installD, snugA), tb = place(sb, product.installW, snugB);
    const gp_Pnt centre = pick.Translated(gp_Vec(a) * ta + gp_Vec(b) * tb);
    // The tub at the end nearer the click: the front (the washing place) the other way.
    out.front = sa.second < -sa.first ? a.Reversed() : a;
    out.position = gp_Pnt(centre.X(), centre.Y(), pick.Z());
    out.said = room->info.name + (snugA || snugB ? " の、クリックした側の壁に寄せて" : " の真ん中に") +
               "、長い辺を室の長い向きにして置きます（浴槽はクリックした側）。室の" + face + " " + mm(lb) + "×" + mm(la) +
               "、据付必要寸法 " + mm(product.installW) + "×" + mm(product.installD);
    return out;
  }
  // Any other: its back to the nearest wall.
  const bool ccw = signedArea(outline) > 0;
  double best = 1e18;
  gp_Pnt foot;
  gp_Dir edge(1, 0, 0), inward(0, 1, 0);
  double t0 = 0, t1 = 0, tPick = 0;
  for (std::size_t i = 0, j = outline.size() - 1; i < outline.size(); j = i++) {
    const gp_Pnt& p = outline[j];
    const gp_Pnt& q = outline[i];
    const double ex = q.X() - p.X(), ey = q.Y() - p.Y(), len = std::hypot(ex, ey);
    if (len < 1.0) continue;
    const double t = std::clamp(((pick.X() - p.X()) * ex + (pick.Y() - p.Y()) * ey) / (len * len), 0.0, 1.0);
    const double fx = p.X() + ex * t, fy = p.Y() + ey * t;
    const double dist = std::hypot(pick.X() - fx, pick.Y() - fy);
    if (dist < best) {
      best = dist;
      edge = gp_Dir(ex, ey, 0);
      inward = ccw ? gp_Dir(-ey, ex, 0) : gp_Dir(ey, -ex, 0);
      foot = gp_Pnt(p.X(), p.Y(), pick.Z());
      t0 = 0;
      t1 = len;
      tPick = t * len;
    }
  }
  const double half = product.width / 2;
  const double t = t1 - t0 >= product.width ? std::clamp(tPick, t0 + half, t1 - half) : (t0 + t1) / 2;
  out.front = inward;
  out.position = foot.Translated(gp_Vec(edge) * t + gp_Vec(inward) * (product.depth / 2));
  out.said = room->info.name + " の壁（" + face + "）に背を付けて、室の中へ向けて置きます";
  return out;
}

Result<ObjectId> placeFixture(Modeler& modeler, const std::string& productId, const gp_Pnt& position, const gp_Dir& front,
                              bool mirrored) {
  const FixtureFamily* family = nullptr;
  const FixtureProduct* product = fixtureProduct(productId, &family);
  if (!product) {
    if (fixtureCatalog().empty())
      return Result<ObjectId>::failure("衛生器具のカタログがありません（SketchBRep.exe と同じフォルダの fixtures フォルダに置きます）");
    return Result<ObjectId>::failure("カタログに無い製品です：" + productId + "（fixture_catalog で選べる製品を見ます）");
  }
  if (std::hypot(front.X(), front.Y()) < 1e-6) return Result<ObjectId>::failure("向き（front）は水平の向きです");
  const gp_Dir f(front.X(), front.Y(), 0);
  CommandStack& history = modeler.history();
  history.beginGroup("Place fixture");
  const auto fail = [&](const std::string& why) {
    history.abortGroup();
    return Result<ObjectId>::failure(why);
  };
  const auto id = modeler.createText(position, std::nullopt, product->label);
  if (!id) return fail(id.error());
  const std::vector<ObjectId> ids{id.value()};
  for (const auto& [key, value] : std::vector<std::pair<std::string, std::string>>{
           {"kind", "fixture"}, {"fixture", product->kind}, {"fixture_product", product->id},
           {"fixture_front", dirText(f.X(), f.Y())}, {"fixture_mirror", mirrored ? "1" : ""}})
    if (!value.empty())
      if (const Status s = modeler.setAttribute(ids, key, value); !s) return fail(s.message());
  if (const Status s = modeler.rename(id.value(), fixtureKindLabel(product->kind) + " " + product->label); !s)
    return fail(s.message());
  history.endGroup();
  return id;
}

Status changeFixture(Modeler& modeler, const ObjectId& id, const FixtureChange& given, std::string* said) {
  const Object* object = modeler.document().find(id);
  if (!object || !isFixture(*object)) return Status::failure("衛生器具ではありません：" + id);
  const std::string kind = attr(*object, "fixture");
  FixtureChange change = given;
  const FixtureProduct* product = nullptr;
  if (change.product) {
    product = fixtureProduct(*change.product);
    if (!product) return Status::failure("カタログに無い製品です：" + *change.product);
    if (product->kind != kind)
      return Status::failure("同じ種類（" + fixtureKindLabel(kind) + "）の製品から選びます。種類を変える時は消して置き直します");
  }
  std::optional<FixtureInfo> now;
  for (const FixtureInfo& f : fixturesIn(modeler.document()))
    if (f.id == id) now = f;
  if (!now) return Status::failure("衛生器具ではありません：" + id);
  const FixtureProduct* after = product ? product : now->product;
  if (change.refit) {
    if (!after) return Status::failure("カタログに無い製品なので置き直せません。製品を選びます");
    const FixtureFit fit = fitFixture(modeler.document(), *after, change.position ? *change.position : now->position);
    change.position = fit.position;
    change.front = fit.front;
    if (said) *said = fit.said;
  } else if (product && now->product && !change.position) {
    // Keep the back: the centre moves along the front by half the change of depth.
    const gp_Dir front = change.front ? gp_Dir(change.front->X(), change.front->Y(), 0) : now->front;
    change.position = now->position.Translated(gp_Vec(front) * ((product->depth - now->product->depth) / 2));
  }
  for (const auto& words : {change.partNumber, change.accessories})
    if (words && (words->size() > 300 || words->find_first_of("\r\n") != std::string::npos))
      return Status::failure("品番・付属品は 1 行、300 バイトまで（漢字で約 100 字）です");
  if (change.front && std::hypot(change.front->X(), change.front->Y()) < 1e-6)
    return Status::failure("向き（front）は水平の向きです");
  CommandStack& history = modeler.history();
  history.beginGroup("Edit fixture");
  const auto fail = [&](const Status& s) {
    history.abortGroup();
    return s;
  };
  const std::vector<ObjectId> ids{id};
  if (product && product->id != attr(*object, "fixture_product")) {
    if (Status s = modeler.setAttribute(ids, "fixture_product", product->id); !s) return fail(s);
    if (Status s = modeler.setAnnotationText(id, product->label); !s) return fail(s);
    if (Status s = modeler.rename(id, fixtureKindLabel(kind) + " " + product->label); !s) return fail(s);
  }
  if (change.position) {
    const gp_Vec delta(now->position, *change.position);
    if (delta.Magnitude() > 1e-9)
      if (Status s = modeler.move(ids, delta); !s) return fail(s);
  }
  if (change.front) {
    const Object* current = modeler.document().find(id);
    const gp_Trsf toLocal = modeler.document().worldTransform(*current).Inverted();
    const gp_Dir local = gp_Dir(change.front->X(), change.front->Y(), 0).Transformed(toLocal);
    if (Status s = modeler.setAttribute(ids, "fixture_front", dirText(local.X(), local.Y())); !s) return fail(s);
  }
  if (change.mirrored)
    if (Status s = modeler.setAttribute(ids, "fixture_mirror", *change.mirrored ? "1" : ""); !s) return fail(s);
  if (change.partNumber || change.accessories) {  // lane refcompare5
    const Object* current = modeler.document().find(id);
    const std::string part = change.partNumber ? *change.partNumber : attr(*current, "fixture_part_number");
    const std::string with = change.accessories ? *change.accessories : attr(*current, "fixture_accessories");
    const std::string of = part.empty() && with.empty() ? std::string() : attr(*current, "fixture_product");
    if (Status s = modeler.setAttribute(ids, "fixture_part_number", part); !s) return fail(s);
    if (Status s = modeler.setAttribute(ids, "fixture_accessories", with); !s) return fail(s);
    if (Status s = modeler.setAttribute(ids, "fixture_part_for", of); !s) return fail(s);
  }
  history.endGroup();
  return Status::success();
}

// --- lane refcompare5: the tap, the drain and the product as ordered ------------------------

namespace {
FixtureOutlet outletOf(const std::string& kept) {  // "side back height", "-" for one not given; side in the fixture's own hand
  FixtureOutlet out;
  std::istringstream in(kept);
  std::string word;
  for (std::optional<double>* v : {&out.side, &out.back, &out.height})
    if (in >> word && word != "-") *v = std::atof(word.c_str());
  return out;
}
std::string outletKept(const FixtureOutlet& o) {
  if (o.empty()) return {};
  std::string out;
  for (const std::optional<double>& v : {o.side, o.back, o.height}) {
    char text[32] = "-";
    if (v) std::snprintf(text, sizeof text, "%.10g", *v);
    out += (out.empty() ? "" : " ") + std::string(text);
  }
  return out;
}
std::string plainMm(double v) {
  char text[32];
  std::snprintf(text, sizeof text, "%.10g", v);
  return text;
}
}  // namespace

FixtureDetails fixtureDetails(const Document& document, const FixtureInfo& f) {
  const Object* o = document.find(f.id);
  return o ? fixtureDetails(*o, f) : FixtureDetails{};
}

FixtureDetails fixtureDetails(const Object& object, const FixtureInfo& f) {
  FixtureDetails out;
  const Object* o = &object;
  out.tap = outletOf(attr(*o, "fixture_tap"));
  out.drain = outletOf(attr(*o, "fixture_drain"));
  if (f.kind == "unit_bath") out.reheat = outletOf(attr(*o, "fixture_reheat"));  // lane detailrest3
  for (FixtureOutlet* p : {&out.tap, &out.drain, &out.reheat})
    if (f.mirrored && p->side && *p->side != 0) p->side = -*p->side;
  const auto at = [&](const FixtureOutlet& p) -> std::optional<gp_Pnt> {
    if (!p.side || !p.back || !f.product) return std::nullopt;
    return f.position.Translated(gp_Vec(across(f.front)) * *p.side + gp_Vec(f.front) * (*p.back - f.product->depth / 2) +
                                 gp_Vec(0, 0, p.height.value_or(0.0)));
  };
  out.tapAt = at(out.tap);
  out.drainAt = at(out.drain);
  out.reheatAt = at(out.reheat);
  out.positionSource = attr(*o, "fixture_position_source");
  out.partNumber = attr(*o, "fixture_part_number");
  out.accessories = attr(*o, "fixture_accessories");
  const std::string outletsFor = attr(*o, "fixture_outlets_for"), partFor = attr(*o, "fixture_part_for");
  out.positionsForOther = !outletsFor.empty() && outletsFor != f.productId;
  out.partForOther = !partFor.empty() && partFor != f.productId;
  return out;
}

Status setFixtureOutlets(Modeler& modeler, const ObjectId& id, const std::string& change) {
  const json a = json::parse(change, nullptr, false);
  if (!a.is_object()) return Status::failure("水栓・排水の位置は JSON の object で渡します");
  std::optional<FixtureInfo> now;
  for (const FixtureInfo& f : fixturesIn(modeler.document()))
    if (f.id == id) now = f;
  if (!now) return Status::failure("衛生器具ではありません：" + id);
  FixtureDetails d = fixtureDetails(modeler.document(), *now);
  const auto none = [](const json& v) { return v.is_null() || (v.is_string() && v.get<std::string>().empty()); };
  for (const auto& [key, outlet, label] : {std::tuple<const char*, FixtureOutlet*, const char*>{"tap", &d.tap, "水栓"}, {"drain", &d.drain, "排水"}, {"reheat_outlet", &d.reheat, "追焚きの口"}}) {
    if (!a.contains(key)) continue;
    if (outlet == &d.reheat && now->kind != "unit_bath" && !none(a.at(key))) return Status::failure("追焚きの口の位置は、浴室（ユニットバス）だけに入れます");
    const json& given = a.at(key);
    if (none(given)) {
      *outlet = {};
      continue;
    }
    if (!given.is_object()) return Status::failure(std::string(label) + "の位置は {side_mm, back_mm" + (outlet != &d.drain ? ", height_mm" : "") + "} です");
    for (const auto& [name, value] : given.items()) {
      std::optional<double>* to = name == "side_mm" ? &outlet->side : name == "back_mm" ? &outlet->back
                                  : name == "height_mm" && outlet != &d.drain ? &outlet->height : nullptr;
      if (!to) return Status::failure(std::string(label) + "の位置に " + name + " はありません");
      if (none(value)) {
        to->reset();
        continue;
      }
      if (!value.is_number()) return Status::failure(std::string(label) + "の位置は mm の数字です（空で未入力）");
      const double v = value.get<double>();
      const double low = name == "back_mm" ? -500.0 : -5000.0;
      if (!std::isfinite(v) || v < low || v > 5000.0)
        return Status::failure(std::string(label) + "の位置は " + plainMm(low) + "〜5000 mm です");
      *to = v;
    }
  }
  if (a.contains("position_source")) {
    const json& s = a.at("position_source");
    if (!none(s) && !s.is_string()) return Status::failure("位置の資料は文字です");
    d.positionSource = none(s) ? std::string() : s.get<std::string>();
    if (d.positionSource.size() > 300 || d.positionSource.find_first_of("\r\n") != std::string::npos)
      return Status::failure("位置の資料は 1 行、300 バイトまで（漢字で約 100 字）です");
  }
  for (FixtureOutlet* p : {&d.tap, &d.drain, &d.reheat})
    if (now->mirrored && p->side && *p->side != 0) p->side = -*p->side;
  const std::string tap = outletKept(d.tap), drain = outletKept(d.drain), reheat = outletKept(d.reheat);
  // (Lane detailrest2: the pipes joined to it go with its tap and drain, in the same step: Modeler::followPipes.)
  CommandStack& history = modeler.history();
  history.beginGroup("Fixture Outlets");
  for (const auto& [key, value] : {std::pair<const char*, std::string>{"fixture_tap", tap}, {"fixture_drain", drain}, {"fixture_reheat", reheat},
                                   {"fixture_position_source", d.positionSource},
                                   {"fixture_outlets_for", tap.empty() && drain.empty() && reheat.empty() ? std::string() : now->productId}})
    if (const Status s = modeler.setAttribute({id}, key, value); !s) {
      history.abortGroup();
      return s;
    }
  history.endGroup();
  return Status::success();
}

std::string fixtureOutletText(const FixtureOutlet& o, bool height) {
  if (o.empty()) return "未入力";
  std::string out = !o.side ? "左右 未入力" : *o.side == 0 ? "芯" : (*o.side > 0 ? "右 " : "左 ") + plainMm(std::abs(*o.side));
  out += "・背から " + (o.back ? plainMm(*o.back) : std::string("未入力"));
  if (height) out += "・高さ " + (o.height ? plainMm(*o.height) : std::string("未入力"));
  return out;
}

// --- the checks --------------------------------------------------------------------------

std::vector<FixtureCheck> fixtureChecks(const Document& document) {
  std::vector<FixtureCheck> out;
  const auto fixtures = fixturesIn(document);
  if (fixtures.empty()) return out;
  const auto rooms = closedRooms(document);
  for (const FixtureInfo& f : fixtures) {
    FixtureCheck c;
    c.fixture = f.id;
    const FixtureProduct* p = f.product;
    const Room* room = roomAt(rooms, f.position);
    if (room) {
      c.room = room->info.id;
      c.roomName = room->info.name;
      c.roomLevel = room->info.level;
    }
    if (!p) {
      c.state = "要確認";
      c.text = "カタログに無い製品（" + f.productId + "）：カタログを入れ替えた時に消えた物です。プロパティで製品を選び直します";
      out.push_back(std::move(c));
      continue;
    }
    const bool bath = p->kind == "unit_bath";
    const bool toilet = p->kind == "toilet";
    if (!bath && !toilet) {
      out.push_back(std::move(c));
      continue;
    }
    if (!room) {
      c.state = "要確認";
      c.text = "閉じた室の中にありません。室（room）の中に置くと、室の内法と照らします";
      out.push_back(std::move(c));
      continue;
    }
    if (!room->info.innerKnown || room->info.inner.size() < 3) {
      c.state = "未評価";
      c.text = room->info.name + "：壁の面から室の内法が出せないので照らしていません（室の壁を確かめます）";
      out.push_back(std::move(c));
      continue;
    }
    const auto& inner = room->info.inner;
    const gp_Dir s = across(f.front);
    const auto cs = chord(inner, f.position, s), cf = chord(inner, f.position, f.front);
    if (!cs || !cf) {
      c.state = "要確認";
      c.text = room->info.name + "：器具の中心が室の内法の外にあります";
      out.push_back(std::move(c));
      continue;
    }
    c.roomW = cs->second - cs->first;
    c.roomD = cf->second - cf->first;
    // Rectangular and square to the fixture: the outline's area is its extent's along the fixture's ways.
    double minS = 1e18, maxS = -1e18, minF = 1e18, maxF = -1e18;
    for (const gp_Pnt& q : inner) {
      const gp_Vec v(f.position, gp_Pnt(q.X(), q.Y(), f.position.Z()));
      minS = std::min(minS, v.Dot(gp_Vec(s))), maxS = std::max(maxS, v.Dot(gp_Vec(s)));
      minF = std::min(minF, v.Dot(gp_Vec(f.front))), maxF = std::max(maxF, v.Dot(gp_Vec(f.front)));
    }
    c.rectangular = std::abs(std::abs(signedArea(inner)) - (maxS - minS) * (maxF - minF)) < 0.01 * std::abs(signedArea(inner));
    const std::string where = room->info.name + "（内法 " + mm(c.roomW) + "×" + mm(c.roomD) + "、器具の中心を通る壁の面〜面）";
    const std::string shape = c.rectangular ? std::string() : "。室が長方形でない（または器具が斜め）ので、器具の中心を通る線で測った目安です";
    if (bath) {
      const double needW = p->installW, needD = p->installD;
      std::string short_;
      if (c.roomW + 0.5 < needW) short_ += "短辺 " + mm(needW - c.roomW) + " mm";
      if (c.roomD + 0.5 < needD) short_ += std::string(short_.empty() ? "" : "・") + "長辺 " + mm(needD - c.roomD) + " mm";
      c.state = short_.empty() ? "参考値内" : "要確認";
      c.text = where + " と " + p->label + " の据付必要寸法 " + mm(needW) + "×" + mm(needD) + " を照らしました：" +
               (short_.empty() ? "入ります（あき 短辺 " + mm(c.roomW - needW) + "・長辺 " + mm(c.roomD - needD) + " mm）"
                               : "足りません（" + short_ + " 不足）。室を広げるか、小さいサイズにします") +
               shape;
    } else {
      std::string short_;
      if (c.roomW + 0.5 < p->spaceW) short_ += "幅 " + mm(p->spaceW - c.roomW) + " mm";
      if (c.roomD + 0.5 < p->spaceD) short_ += std::string(short_.empty() ? "" : "・") + "奥行 " + mm(p->spaceD - c.roomD) + " mm";
      c.state = short_.empty() ? "参考値内" : "目安より狭い";
      c.text = where + " と " + p->label + " の取付最小スペース " + mm(p->spaceW) + "×" + mm(p->spaceD) +
               "（メーカーの目安、法令の値ではない）を照らしました：" + (short_.empty() ? "入ります" : "狭い（" + short_ + "）") + shape;
    }
    out.push_back(std::move(c));
  }
  return out;
}

std::string doorBehindFixture(const Document& document, const ObjectId& fixture, double clearMm, double touchMm) {
  for (const FixtureInfo& f : fixturesIn(document)) {
    if (f.id != fixture) continue;
    if (!f.product || f.kind == "unit_bath") return {};
    const std::vector<gp_Pnt> outline = f.outline();
    if (outline.empty()) return {};
    for (const OpeningRow& row : openingSchedule(document).rows) {
      if (row.kind == "window" || std::abs(row.storeyZ() - f.position.Z()) > 300.0 || std::abs(row.normal.Z()) > 0.5) continue;
      const gp_Vec out(row.normal), along(-row.normal.Y(), row.normal.X(), 0.0);
      double s0 = 1e18, s1 = -1e18, n0 = 1e18, n1 = -1e18;
      for (const gp_Pnt& p : outline) {
        const gp_Vec v(p.X() - row.center.X(), p.Y() - row.center.Y(), 0.0);
        s0 = std::min(s0, v.Dot(along)), s1 = std::max(s1, v.Dot(along));
        n0 = std::min(n0, v.Dot(out)), n1 = std::max(n1, v.Dot(out));
      }
      // The opening's centre is on the face it was cut from: the wall is behind it, `depth` thick.
      if (std::min(s1, row.width / 2) - std::max(s0, -row.width / 2) > touchMm &&
          std::min(n1, clearMm) - std::max(n0, -row.depth - clearMm) > 50.0)
        return (row.kind == "door" ? "戸 " : "開口 ") + row.mark;
    }
    return {};
  }
  return {};
}

std::vector<PermitCheck> fixturePlanChecks(const Document& document) {
  std::vector<PermitCheck> out;
  const auto fixtures = fixturesIn(document);
  if (fixtures.empty()) return out;
  std::map<std::string, int> counts;
  std::vector<ObjectId> all;
  int stale = 0;
  for (const FixtureInfo& f : fixtures) {
    ++counts[f.kind];
    all.push_back(f.id);
    stale += f.product == nullptr;
  }
  std::string list;
  for (const auto& [kind, label] : fixtureKinds())
    if (counts[kind] > 0) list += (list.empty() ? "" : "、") + label + " " + std::to_string(counts[kind]);
  out.push_back({"衛生器具", stale ? "要確認" : "入力済み",
                 "置いた器具：" + list + "。平面図に器具の記号（外形と浴槽・便器・洗面器・シンクの線、洗濯機パンの排水口）を実寸で描きます。こんろは機器の「こんろ等」で置きます。" +
                     (stale ? "\nカタログに無い製品 " + std::to_string(stale) + " 個：プロパティで製品を選び直します。" : std::string()),
                 all, stale > 0});
  const auto checks = fixtureChecks(document);
  for (const char* kind : {"unit_bath", "toilet"}) {
    std::string details, state;
    std::vector<ObjectId> targets;
    bool attention = false;
    int n = 0;
    for (const FixtureCheck& c : checks) {
      const auto f = std::find_if(fixtures.begin(), fixtures.end(), [&](const FixtureInfo& x) { return x.id == c.fixture; });
      if (f == fixtures.end() || f->kind != kind || c.state.empty()) continue;
      ++n;
      details += (details.empty() ? "" : "\n") + std::string("・") + c.state + "：" + c.text;
      targets.push_back(c.fixture);
      if (!c.room.empty()) targets.push_back(c.room);
      const bool bad = c.state == "要確認" || (std::string(kind) == "unit_bath" && c.state == "未評価");
      attention = attention || bad;
      const auto rank = [](const std::string& st) {
        return st == "要確認" ? 3 : st == "目安より狭い" ? 2 : st == "未評価" ? 1 : 0;
      };
      if (state.empty() || rank(c.state) > rank(state)) state = c.state;
    }
    if (n == 0) continue;
    if (std::string(kind) == "unit_bath") {
      details += "\n据付必要寸法は UB の外に要る内法（躯体の内面どうし）の最小で、ドア部と給水給湯の接続部を含みません（LIXIL リデア"
                 "カタログ p170）。室の内法は壁の面どうしで測っています。UB の裏で壁の仕上げを張らない時は、躯体の面までの方が広くなります。";
      out.push_back({"ユニットバスの据付寸法", state, details, targets, attention});
    } else {
      details += "\n取付最小スペースはメーカーの目安（衣服の着脱などに要る最低の寸法）で、法令の値ではありません。手すり・紙巻器を付けるならもっと広くします。";
      out.push_back({"便所の広さ（目安）", state, details, targets, attention});
    }
  }
  return out;
}

namespace {
// What 令第28条 asks of each closed room with a toilet in it: its windows to the outside air, else what stands for them.
struct ToiletRoom {
  std::string name, windows, others;
  int fans = 0;
};
struct ToiletRooms {
  std::vector<ToiletRoom> rooms;
  std::vector<ObjectId> targets;
  int outside = 0;  // toilets in no closed room
};
ToiletRooms toiletRooms(const Document& document) {
  ToiletRooms out;
  const auto fixtures = fixturesIn(document);
  std::vector<const FixtureInfo*> toilets;
  for (const FixtureInfo& f : fixtures)
    if (f.kind == "toilet") toilets.push_back(&f);
  if (toilets.empty()) return out;
  const auto rooms = closedRooms(document);
  const auto inputs = roomOpeningInputs(document);
  const auto devices = Modeler::devicesIn(document);
  std::vector<std::string> done;
  for (const FixtureInfo* t : toilets) {
    out.targets.push_back(t->id);
    const Room* room = roomAt(rooms, t->position);
    if (!room) {
      ++out.outside;
      continue;
    }
    if (std::find(done.begin(), done.end(), room->info.id) != done.end()) continue;
    done.push_back(room->info.id);
    out.targets.push_back(room->info.id);
    ToiletRoom made;
    made.name = room->info.name + (room->info.level.empty() ? std::string() : "（" + room->info.level + "）");
    for (const RoomOpeningInput& in : inputs.rooms) {
      if (in.room.id != room->info.id) continue;
      for (std::size_t i : in.openingIndices) {
        const OpeningRow& o = inputs.openings[i];
        if (o.kind == "window") made.windows += (made.windows.empty() ? "" : "・") + o.mark + "（" + o.hostName + "）";
        else made.others += (made.others.empty() ? "" : "・") + o.mark;
      }
    }
    for (const auto& d : devices)
      if (d.kind == "exhaust_fan" && d.position.Z() >= room->z0 && d.position.Z() < room->z1 &&
          inside(room->info.centre, d.position.X(), d.position.Y()))
        ++made.fans;
    out.rooms.push_back(std::move(made));
  }
  return out;
}
}  // namespace

std::vector<std::string> toiletRoomNotes(const Document& document) {
  std::vector<std::string> out;
  std::string lit;
  for (const ToiletRoom& r : toiletRooms(document).rooms) {
    if (!r.windows.empty()) {
      lit += (lit.empty() ? "" : "・") + r.name;
      continue;
    }
    out.push_back("要確認：" + r.name + "に、直接外気に接する窓がありません（施行令 第 28 条）。" +
                  (r.fans > 0 ? "換気扇 " + std::to_string(r.fans) + " か所。水洗便所で、採光と換気に代わる設備（照明・換気扇）とする扱いを申請先に確かめます。"
                              : "換気扇もありません。窓を設けるか、水洗便所として採光と換気に代わる設備（照明・換気扇）を設けます。"));
  }
  if (!lit.empty()) out.insert(out.begin(), "便所の採光・換気（施行令 第 28 条）：" + lit + " は直接外気に接する窓あり。");
  return out;
}

std::vector<PermitCheck> toiletRoomChecks(const Document& document) {
  std::vector<PermitCheck> out;
  const ToiletRooms found = toiletRooms(document);
  if (found.targets.empty()) return out;
  std::string details, state = "参考値内";
  const std::vector<ObjectId>& targets = found.targets;
  bool attention = false;
  const int outside = found.outside;
  for (const ToiletRoom& room : found.rooms) {
    const auto& [name, windows, others, fans] = room;
    std::string line;
    if (!windows.empty()) {
      line = name + "：外気に面する窓 " + windows + " があります（直接外気に接する窓）。";
    } else {
      state = "要確認";
      attention = true;
      line = name + "：外気に面する窓がありません" + (others.empty() ? std::string() : "（窓でない外壁の開口 " + others + "）") + "。";
      if (fans > 0)
        line += "便器は水洗（LIXIL の便器）で、換気扇 " + std::to_string(fans) +
                " か所があります。ただし書き（水洗便所で、これに代わる設備をした場合）に当たるかを確かめます：採光に代わる照明、換気に代わる換気設備（令第129条の2の5 第2項の機械換気設備）。当たるかどうかは申請先の判断です。";
      else
        line += "換気扇も置かれていません。窓を設けるか、水洗便所で窓に代わる設備（照明と換気扇）を設けます（機器ツールの換気扇、AI では place_device）。";
    }
    details += (details.empty() ? "" : "\n") + std::string("・") + line;
  }
  if (outside > 0) {
    state = "要確認";
    attention = true;
    details += (details.empty() ? "" : "\n") + std::string("・閉じた室の中にない便器 ") + std::to_string(outside) +
               " 個：便器を便所の室の中に置くと照らします。";
  }
  details += "\n建築基準法施行令第28条（便所の採光及び換気）「便所には、採光及び換気のため直接外気に接する窓を設けなければならない。"
             "ただし、水洗便所で、これに代わる設備をした場合においては、この限りでない。」（e-Gov 法令検索、2026-12-05 確認）。"
             "窓の面積の割合は令第28条にありません（窓があるかを見ます）。";
  out.push_back({"便所の採光・換気（令第28条）", state, details, targets, attention});
  return out;
}

// --- JSON ----------------------------------------------------------------------------------

namespace {
json productJson(const FixtureProduct& p) {
  json j = {{"id", p.id}, {"kind", p.kind}, {"label", p.label}, {"series", p.series},
            {"width", p.width}, {"depth", p.depth}, {"height", p.height}};
  if (!p.size.empty()) j["size"] = p.size;
  if (!p.model.empty()) j["model"] = p.model;
  if (!p.layout.empty()) j["layout"] = p.layout;
  if (!p.material.empty()) j["material"] = p.material;
  if (!p.page.empty()) j["page"] = p.page;
  if (p.kind == "unit_bath") {
    j["inner"] = json::array({p.innerW, p.innerD});
    j["install_min"] = json::array({p.installW, p.installD});
    j["grid_cc"] = json::array({p.gridW, p.gridD});
    j["on_910_grid"] = p.onGrid;
    j["types"] = p.types;
    if (p.tubWidth > 0) j["tub_width"] = p.tubWidth;
  }
  if (p.kind == "toilet") {
    j["tank"] = p.tank;
    j["space_min"] = json::array({p.spaceW, p.spaceD});
  }
  return j;
}
json familyJson(const FixtureFamily& f, bool products) {
  json j = {{"family", f.id}, {"kind", f.kind}, {"kind_label", fixtureKindLabel(f.kind)}, {"maker", f.maker},
            {"series", f.series}, {"source", fixtureSourceText(f)}, {"notes", f.notes}};
  json common = json::object();
  for (const auto& [k, v] : f.common) common[k] = v;
  if (!common.empty()) j["common"] = common;
  if (products) {
    json list = json::array();
    for (const FixtureProduct& p : f.products) list.push_back(productJson(p));
    j["products"] = list;
  } else {
    json ids = json::array();
    for (const FixtureProduct& p : f.products) ids.push_back(p.id + "：" + p.label);
    j["products"] = ids;
  }
  return j;
}
json fixtureOne(const Document& document, const FixtureInfo& f, const std::vector<FixtureCheck>& checks) {
  json j = {{"id", f.id}, {"kind", f.kind}, {"kind_label", fixtureKindLabel(f.kind)}, {"product", f.productId},
            {"position", json::array({f.position.X(), f.position.Y(), f.position.Z()})},
            {"front", json::array({f.front.X(), f.front.Y()})}, {"mirrored", f.mirrored}};
  if (f.product) {
    j["label"] = f.product->label;
    j["size"] = json::array({f.product->width, f.product->depth, f.product->height});
    json outline = json::array();
    for (const gp_Pnt& p : f.outline()) outline.push_back(json::array({p.X(), p.Y()}));
    j["outline"] = outline;
  } else {
    j["stale"] = true;
  }
  const FixtureDetails d = fixtureDetails(document, f);  // lane refcompare5
  j["part_number"] = d.partNumber;
  j["accessories"] = d.accessories;
  if (d.partForOther) j["part_number_for_other_product"] = true;
  for (const FixtureCheck& c : checks)
    if (c.fixture == f.id) {
      j["room"] = c.room.empty() ? json(nullptr) : json{{"id", c.room}, {"name", c.roomName}, {"level", c.roomLevel}};
      if (!c.state.empty()) {
        j["check"] = {{"state", c.state}, {"text", c.text}};
        if (c.roomW > 0) j["check"]["room_inner"] = json::array({c.roomW, c.roomD});
      }
    }
  return j;
}
}  // namespace

std::string fixtureCatalogJson(const std::string& kind, const std::string& product) {
  json out = json::object();
  out["folder"] = fixtureCatalogFolder();
  if (!fixtureCatalogUnread().empty()) out["unread_files"] = fixtureCatalogUnread();
  if (fixtureCatalog().empty()) {
    out["problem"] = "衛生器具のカタログがありません（SketchBRep.exe と同じフォルダの fixtures フォルダ、又は SBR_FIXTURE_DIR）";
    return out.dump();
  }
  if (!product.empty()) {
    const FixtureFamily* family = nullptr;
    const FixtureProduct* p = fixtureProduct(product, &family);
    if (!p) throw std::runtime_error("カタログに無い製品です：" + product);
    out["product"] = productJson(*p);
    out["family"] = familyJson(*family, false);
    return out.dump();
  }
  json kinds = json::array();
  for (const auto& [key, label] : fixtureKinds()) kinds.push_back({{"kind", key}, {"label", label}});
  out["kinds"] = kinds;
  json families = json::array();
  for (const FixtureFamily& f : fixtureCatalog())
    if (kind.empty() || f.kind == kind) families.push_back(familyJson(f, !kind.empty()));
  if (!kind.empty() && families.empty()) throw std::runtime_error("種類は unit_bath・toilet・washbasin・kitchen・laundry_pan です");
  out["families"] = families;
  return out.dump();
}

std::string fixturesJson(const Document& document) {
  const auto checks = fixtureChecks(document);
  json list = json::array();
  for (const FixtureInfo& f : fixturesIn(document)) list.push_back(fixtureOne(document, f, checks));
  return json{{"fixtures", list}}.dump();
}

std::string fixtureJson(const Document& document, const ObjectId& id) {
  const auto checks = fixtureChecks(document);
  for (const FixtureInfo& f : fixturesIn(document))
    if (f.id == id) return fixtureOne(document, f, checks).dump();
  return "null";
}

}  // namespace sbr::doc

// --- the plan symbol ---------------------------------------------------------------------------

namespace sbr::draw {

std::vector<Item> fixtureSymbol(const doc::FixtureProduct& p, const gp_Pnt2d& at, const gp_Vec2d& front, bool mirrored) {
  std::vector<Item> out;
  const gp_Vec2d f = front.Magnitude() > 1e-12 ? front.Normalized() : gp_Vec2d(0, -1);
  const gp_Vec2d s = gp_Vec2d(-f.Y(), f.X()) * (mirrored ? -1.0 : 1.0);
  // x across (to the left as one faces it; mirrored: to the right), y along the front from the centre.
  const auto P = [&](double x, double y) { return at.Translated(s * x + f * y); };
  const auto poly = [&](std::vector<gp_Pnt2d> points, bool closed) {
    Item i;
    i.kind = Item::Kind::Polyline;
    i.pen = Pen::Visible;
    i.closed = closed;
    i.points = std::move(points);
    out.push_back(std::move(i));
  };
  const auto rect = [&](double x0, double y0, double x1, double y1) {
    poly({P(x0, y0), P(x1, y0), P(x1, y1), P(x0, y1)}, true);
  };
  // A rectangle with rounded corners (radius r), as a polyline.
  const auto rounded = [&](double x0, double y0, double x1, double y1, double r) {
    r = std::min({r, (x1 - x0) / 2, (y1 - y0) / 2});
    std::vector<gp_Pnt2d> pts;
    const double cx[4] = {x1 - r, x0 + r, x0 + r, x1 - r}, cy[4] = {y1 - r, y1 - r, y0 + r, y0 + r};
    for (int k = 0; k < 4; ++k)
      for (int n = 0; n <= 4; ++n) {
        const double a = (k * 90.0 + n * 22.5) * 3.14159265358979323846 / 180.0;
        pts.push_back(P(cx[k] + r * std::cos(a), cy[k] + r * std::sin(a)));
      }
    poly(std::move(pts), true);
  };
  const auto ellipse = [&](double cx, double cy, double rx, double ry) {
    std::vector<gp_Pnt2d> pts;
    for (int n = 0; n < 32; ++n) {
      const double a = n * 2 * 3.14159265358979323846 / 32;
      pts.push_back(P(cx + rx * std::cos(a), cy + ry * std::sin(a)));
    }
    poly(std::move(pts), true);
  };
  const auto circle = [&](double cx, double cy, double r) {
    Item i;
    i.kind = Item::Kind::Arc;
    i.pen = Pen::Visible;
    i.centre = P(cx, cy);
    i.radius = r;
    i.start = 0;
    i.sweep = 2 * 3.14159265358979323846;
    out.push_back(i);
  };
  const double W = p.width / 2, D = p.depth / 2;
  if (p.kind == "unit_bath") {
    // The pan's outline; the tub (rounded) at the back end across the inner width, its inside; the rest the washing place.
    rect(-W, -D, W, D);
    const double wall = (p.width - (p.innerW > 0 ? p.innerW : p.width - 46)) / 2;
    const double innerD = p.innerD > 0 ? p.innerD : p.depth - 46;
    const double tub = p.tubWidth > 0 ? p.tubWidth : std::round(innerD * 0.42);
    const double y0 = -D + wall, y1 = y0 + tub;
    rounded(-W + wall, y0, W - wall, y1, 90);
    rounded(-W + wall + 70, y0 + 70, W - wall - 70, y1 - 70, 160);
  } else if (p.kind == "toilet") {
    if (p.tank) {
      const double tank = std::round(p.depth * 0.26);
      rounded(-W, -D, W, -D + tank, 40);
      const double ry = (p.depth - tank) / 2;
      ellipse(0, -D + tank + ry, W * 0.92, ry);
      ellipse(0, -D + tank + ry + 20, W * 0.6, ry * 0.62);
    } else {
      const double back = std::round(p.depth * 0.22);
      rounded(-W * 0.8, -D, W * 0.8, -D + back, 60);
      const double ry = (p.depth - back * 0.6) / 2;
      ellipse(0, D - ry, W, ry);
      ellipse(0, D - ry + 15, W * 0.62, ry * 0.62);
    }
  } else if (p.kind == "washbasin") {
    rect(-W, -D, W, D);
    ellipse(0, D * 0.1, std::min(W * 0.62, 260.0), std::min(D * 0.55, 180.0));
  } else if (p.kind == "kitchen") {
    rect(-W, -D, W, D);
    // The sink at one end (the catalog's base plan has the cooktop at the other; its place is a symbol's). The cooktop
    // itself is the device こんろ等 (docs/337: its kind and heat output go on the plan, 令第20条の3), not drawn twice here.
    const auto [sink0, sink1] = doc::kitchenSinkAcross(p);
    const double y0 = -D + 80, y1 = std::min(D - 80, -D + 80 + 450);
    rounded(sink0, y0, sink1, y1, 40);
    if (p.layout == "peninsula_i") poly({P(-W, y1 + 140), P(W, y1 + 140)}, false);
  } else if (p.kind == "laundry_pan") {
    rounded(-W, -D, W, D, 40);
    rounded(-W + 45, -D + 45, W - 45, D - 45, 30);
    circle(0, 0, 45);  // the drain (no word: the sheet check found 「洗濯」 crossed by the frame plans' lines)
  } else {
    rect(-W, -D, W, D);
  }
  return out;
}

}  // namespace sbr::draw
