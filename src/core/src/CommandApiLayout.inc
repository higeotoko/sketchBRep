// Lane layout1 (docs/lanes/layout1.md): layout_storey, a storey's walls, openings and rooms from its rooms' outlines in
// one step (included by CommandApi.cpp, in its unnamed namespace). The walls are worked out by sbr/LayoutStorey.h; every
// piece is then made by the commands a person's edit goes through (create_wall, place_openings, create_room,
// set_room_finish, ...), all as ONE undo step, refused and taken back whole when any of them is refused.

layout::P2 layoutPoint(const GridLookup& grid, const json& p, double base) {
  const gp_Pnt q = grid.point(p, base);
  return {q.X(), q.Y()};
}

// One coordinate: a number (mm) or a grid line's name (X lines give x, Y lines y).
double layoutCoordinate(const GridLookup& grid, const json& v, int axis) {
  return grid.coordinate(v, axis);  // lane guidefix1: a line of the other way is told, not read as 0
}

// Lane guidefix1 (docs/lanes/guide2.md 不具合 10): rectangles that touch, as one right-angled outline (an L-shaped room given
// as the screen's rows): the cells of their lines filled, their boundary followed once round.
std::vector<layout::P2> layoutUnion(const std::vector<std::array<double, 4>>& rects, const std::string& name) {
  std::vector<double> xs, ys;
  for (const auto& r : rects) xs.insert(xs.end(), {r[0], r[2]}), ys.insert(ys.end(), {r[1], r[3]});
  for (auto* v : {&xs, &ys}) {
    std::sort(v->begin(), v->end());
    v->erase(std::unique(v->begin(), v->end(), [](double a, double b) { return std::abs(a - b) < 1e-3; }), v->end());
  }
  const int nx = static_cast<int>(xs.size()) - 1, ny = static_cast<int>(ys.size()) - 1;
  const auto filled = [&](int i, int j) {
    if (i < 0 || j < 0 || i >= nx || j >= ny) return false;
    const double x = (xs[static_cast<std::size_t>(i)] + xs[static_cast<std::size_t>(i) + 1]) / 2, y = (ys[static_cast<std::size_t>(j)] + ys[static_cast<std::size_t>(j) + 1]) / 2;
    return std::any_of(rects.begin(), rects.end(), [&](const auto& r) { return x > r[0] && x < r[2] && y > r[1] && y < r[3]; });
  };
  using Node = std::pair<int, int>;
  std::map<Node, Node> next;  // the boundary, the room on its left
  bool pinched = false;
  const auto edge = [&](Node a, Node b) { pinched |= !next.emplace(a, b).second; };
  for (int i = 0; i < nx; ++i)
    for (int j = 0; j < ny; ++j) {
      if (!filled(i, j)) continue;
      if (!filled(i, j - 1)) edge({i, j}, {i + 1, j});
      if (!filled(i + 1, j)) edge({i + 1, j}, {i + 1, j + 1});
      if (!filled(i, j + 1)) edge({i + 1, j + 1}, {i, j + 1});
      if (!filled(i - 1, j)) edge({i, j + 1}, {i, j});
    }
  std::vector<Node> loop;
  if (!next.empty() && !pinched)
    for (Node at = next.begin()->first; loop.size() <= next.size();) {
      loop.push_back(at);
      at = next.at(at);
      if (at == loop.front()) break;
    }
  if (loop.empty() || loop.size() != next.size())
    throw ApiError("室「" + name + "」の四角どうしが 1 つにつながっていません（辺で接するように書きます。中の抜けた形は作れません）");
  std::vector<layout::P2> out;
  for (std::size_t k = 0; k < loop.size(); ++k) {
    const Node &p = loop[(k + loop.size() - 1) % loop.size()], &q = loop[k], &r = loop[(k + 1) % loop.size()];
    if ((p.first == q.first && q.first == r.first) || (p.second == q.second && q.second == r.second)) continue;  // no corner here
    out.push_back({xs[static_cast<std::size_t>(q.first)], ys[static_cast<std::size_t>(q.second)]});
  }
  return out;
}

std::vector<layout::P2> layoutOutline(const GridLookup& grid, const json& room, double base) {
  std::vector<layout::P2> out;
  if (room.contains("rects")) {
    if (!room.at("rects").is_array() || room.at("rects").empty()) throw ApiError("'rects' is a list of rectangles, each as 'rect'");
    std::vector<std::array<double, 4>> rects;
    for (const json& r : room.at("rects")) {
      const auto one = layoutOutline(grid, json{{"rect", r}}, base);
      rects.push_back({one[0][0], one[0][1], one[2][0], one[2][1]});
    }
    return layoutUnion(rects, room.value("name", std::string()));
  }
  if (room.contains("rect")) {
    const json& r = room.at("rect");
    double x0, y0, x1, y1;
    if (r.is_array() && r.size() == 4) {
      x0 = layoutCoordinate(grid, r[0], 0), y0 = layoutCoordinate(grid, r[1], 1);
      x1 = layoutCoordinate(grid, r[2], 0), y1 = layoutCoordinate(grid, r[3], 1);
    } else if (r.is_object() && r.contains("x") && r.contains("y") && r.at("x").size() == 2 && r.at("y").size() == 2) {
      x0 = layoutCoordinate(grid, r.at("x")[0], 0), x1 = layoutCoordinate(grid, r.at("x")[1], 0);
      y0 = layoutCoordinate(grid, r.at("y")[0], 1), y1 = layoutCoordinate(grid, r.at("y")[1], 1);
    } else {
      throw ApiError("'rect' is [x0, y0, x1, y1] (mm or line names) or {x: [X1, X5], y: [Y1, Y5]}");
    }
    if (x0 > x1) std::swap(x0, x1);
    if (y0 > y1) std::swap(y0, y1);
    return {{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}};
  }
  if (!room.contains("points") || !room.at("points").is_array())
    throw ApiError("room '" + room.value("name", std::string()) + "' needs 'rect' or 'points'");
  for (const json& p : room.at("points")) out.push_back(layoutPoint(grid, p, base));
  return out;
}

struct LayoutWallType {
  std::string exterior = "exterior_siding", interior = "interior_board";
  double core = 105.0;
  std::string from = "default";  // default | model
};

// The wall types the project's walls already have (the most used outer one and inner one), else the wall tool's own.
LayoutWallType layoutWallTypes(const doc::Modeler& m) {
  std::map<std::string, int> outer, inner;
  std::map<std::string, double> cores;
  for (const doc::Object& o : m.document().objects()) {
    const auto t = o.attributes.find("wall_type");
    if (t == o.attributes.end() || t->second.empty()) continue;
    const auto type = construction::wallType(t->second);
    if (!type) continue;
    ++(type->exterior ? outer : inner)[t->second];
    if (const auto l = o.attributes.find("wall_layers"); l != o.attributes.end()) {
      const json layers = json::parse(l->second, nullptr, false);
      if (layers.is_array())
        for (const json& layer : layers)
          if (layer.value("role", std::string()) == "core") cores[t->second] = layer.value("thickness", 105.0);
    }
  }
  LayoutWallType out;
  const auto most = [](const std::map<std::string, int>& counts) {
    std::string best;
    int n = 0;
    for (const auto& [id, c] : counts)
      if (c > n) best = id, n = c;
    return best;
  };
  if (const std::string e = most(outer); !e.empty()) out.exterior = e, out.from = "model";
  if (const std::string i = most(inner); !i.empty()) out.interior = i, out.from = "model";
  if (cores.count(out.exterior)) out.core = cores[out.exterior];
  return out;
}

json layoutStorey(doc::Modeler& m, const json& a) {
  const GridLookup grid(m.document());
  // The storey: a level (name or id) or 'base'; its walls up to the next level, or 'height'.
  double base = numberOr(a, "base", 0.0);
  std::string levelName;
  if (a.contains("level")) {
    const std::string want = text(a, "level");
    const auto& levels = m.levels();
    const auto it = std::find_if(levels.begin(), levels.end(), [&](const doc::FloorLevel& l) { return l.name == want || l.id == want; });
    if (it == levels.end()) throw ApiError("no level '" + want + "' (get_levels)");
    base = it->elevation, levelName = it->name;
  }
  double height = 0.0;
  if (a.contains("height")) {
    height = number(a, "height");
  } else {
    double next = 1e300;
    for (const doc::FloorLevel& l : m.levels())
      if (l.elevation > base + 1.0) next = std::min(next, l.elevation);
    if (next == 1e300) throw ApiError("give 'height' (the walls' height, mm): there is no level above this storey to stop at");
    height = next - base;
  }
  if (!(height > 100.0)) throw ApiError("'height' must be more than 100 mm");
  const json& roomsIn = arg(a, "rooms");
  if (!roomsIn.is_array() || roomsIn.empty()) throw ApiError("'rooms' must be a non-empty array");
  std::vector<layout::Region> regions;
  for (const json& r : roomsIn) {
    if (!r.is_object()) throw ApiError("each room is an object {name, rect | points, ...}");
    if (r.contains("at") && !r.contains("rect") && !r.contains("rects") && !r.contains("points")) {
      // Lane wallsfirst3 (F6): a room walled round already, by a point in it: its outline is its walls' lines.
      const gp_Pnt at = grid.point(r.at("at"), base);
      const doc::RoomInfo there = m.roomAt(at);
      if (!there.closed)
        throw ApiError("室「" + r.value("name", std::string()) + "」の点 [" + std::to_string(std::llround(at.X())) + ", " + std::to_string(std::llround(at.Y())) +
                       "] は、壁で囲まれていません。囲まれた所は list_rooms の without_room、まだ壁が無い室は rect か points で書きます");
      layout::Region region{r.value("name", std::string()), {}};
      for (const gp_Pnt& p : there.centre) region.outline.push_back({p.X(), p.Y()});
      regions.push_back(std::move(region));
    } else {
      regions.push_back({r.value("name", std::string()), layoutOutline(grid, r, base)});
    }
    if (regions.back().name.empty() && r.value("room", true)) throw ApiError("a room needs a 'name' (or room: false for a space without one)");
  }
  const layout::StoreyLayout plan(regions);
  if (!plan.error().empty()) throw ApiError(plan.error());
  const auto roomIndex = [&](const std::string& name) {
    for (std::size_t i = 0; i < regions.size(); ++i)
      if (regions[i].name == name) return static_cast<int>(i);
    throw ApiError("no room named '" + name + "' in 'rooms'");
  };
  const LayoutWallType types = [&] {
    LayoutWallType t = layoutWallTypes(m);
    if (a.contains("exterior_type")) t.exterior = text(a, "exterior_type"), t.from = "given";
    if (a.contains("interior_type")) t.interior = text(a, "interior_type"), t.from = "given";
    if (a.contains("core")) t.core = number(a, "core");
    return t;
  }();
  for (const std::string& id : {types.exterior, types.interior})
    if (!construction::wallType(id, types.core)) throw ApiError("no wall type '" + id + "' (create_wall's types)");

  // The walls standing on this storey already: those the plan's walls run in are kept (not drawn again); the others
  // are not in the plan, and stay unless the person says (others / remove).
  const double probe = base + std::min(1000.0, height / 2);
  std::set<std::string> covering;
  const auto standing = [&](const layout::P2& p, const layout::P2& q) {
    const gp_Pnt mid((p[0] + q[0]) / 2, (p[1] + q[1]) / 2, probe);
    for (const auto& w : doc::Modeler::wallsAtPoint(m.document(), mid))
      if (w.inside) {
        covering.insert(w.wall);
        return true;
      }
    return false;
  };
  std::vector<layout::P2> splits;
  if (a.contains("split_at"))
    for (const json& p : a.at("split_at")) splits.push_back(layoutPoint(grid, p, base));
  std::vector<layout::PlannedWall> walls = plan.walls(standing, splits);
  std::map<std::string, std::vector<gp_Pnt>> splitStanding;  // lane wallsfirst3 (F5): walls drawn before, parted where asked
  for (const layout::P2& s : splits)
    for (const auto& w : doc::Modeler::wallsAtPoint(m.document(), gp_Pnt(s[0], s[1], probe)))
      if (const doc::Object* o = m.document().find(w.wall); w.inside && o)
        if (const auto line = doc::Modeler::wallReferenceLine(m.document(), *o)) {
          const gp_Vec along(line->first, line->second), to(line->first, gp_Pnt(s[0], s[1], line->first.Z()));
          const double length = along.Magnitude(), t = to.Dot(along) / std::max(length, 1.0);
          const double across = std::sqrt(std::max(0.0, to.SquareMagnitude() - t * t));
          if (across < 1.0 && t > 150.0 && t < length - 150.0) splitStanding[w.wall].push_back(gp_Pnt(s[0], s[1], 0));
        }
  struct Extra {
    std::vector<layout::P2> points;
    std::string type;
  };
  std::vector<Extra> extras;
  if (a.contains("walls")) {
    for (const json& w : a.at("walls")) {
      Extra e;
      for (const json& p : arg(w, "points")) e.points.push_back(layoutPoint(grid, p, base));
      if (e.points.size() < 2) throw ApiError("each of 'walls' needs two points or more");
      e.type = w.value("type", types.interior);
      bool all = true;
      for (std::size_t i = 0; i + 1 < e.points.size(); ++i) all = standing(e.points[i], e.points[i + 1]) && all;
      if (!all) extras.push_back(std::move(e));
    }
  }
  json notInPlan = json::array();
  for (const doc::Object& o : m.document().objects()) {
    const auto k = o.attributes.find("kind");
    if (k == o.attributes.end() || k->second != "wall" || covering.count(o.id)) continue;
    const Bnd_Box box = geom::exactBounds(m.document().worldShape(o));
    if (box.IsVoid() || std::abs(box.CornerMin().Z() - base) > 50.0) continue;
    notInPlan.push_back({{"id", o.id}, {"name", doc::shownName(o.name)}});
  }
  std::set<std::string> remove;
  if (a.contains("remove"))
    for (const json& id : a.at("remove")) remove.insert(id.get<std::string>());
  const std::string others = textOr(a, "others", "");
  if (!others.empty() && others != "keep" && others != "remove") throw ApiError("'others': keep or remove");
  if (others == "remove")
    for (const json& w : notInPlan) remove.insert(w.at("id").get<std::string>());

  // Openings: on a room's side (outside, or to another room), at a point along it (default its middle).
  json openings = json::array();
  json issues = json::array();
  // Lane houses4: the openings that do not go in, all of them in one refusal (only the first was said, and each cost a try).
  std::vector<std::string> doNotFit;
  const auto refuseAll = [&doNotFit] {
    std::string all;
    for (const std::string& one : doNotFit) all += "\n・" + one;
    throw ApiError("壁に入らない開口が " + std::to_string(doNotFit.size()) + " つあります（全部取り消しました。何も変わっていません）：" + all);
  };
  const auto whole = [](double v) { return std::to_string(std::lround(v)); };
  for (std::size_t r = 0; r < regions.size(); ++r) {
    const json& room = roomsIn[r];
    if (!room.contains("openings")) continue;
    for (const json& o : room.at("openings")) {
      const std::string side = o.value("side", std::string());
      if (!side.empty() && side != "south" && side != "north" && side != "east" && side != "west")
        throw ApiError("an opening's 'side' is south, north, east or west");
      const int other = o.contains("to") ? roomIndex(text(o, "to")) : -1;
      if (side.empty() && other < 0) throw ApiError("room '" + regions[r].name + "': an opening needs 'side' or 'to' (the room it opens to)");
      const std::vector<layout::Run> runs = plan.runs(static_cast<int>(r), side, other);
      if (runs.empty())
        throw ApiError("room '" + regions[r].name + "' has no " + (other >= 0 ? "wall to '" + regions[static_cast<std::size_t>(other)].name + "'" : "outer wall") +
                       (side.empty() ? std::string() : " on its " + side + " side") + " for an opening");
      const bool exterior = other < 0;
      const std::string kind = o.value("kind", std::string(exterior ? "window" : "door"));
      if (kind != "window" && kind != "door") throw ApiError("an opening's 'kind' is window or door");
      const bool door = kind == "door";
      const bool sash = o.contains("sash");
      const double width = o.contains("width") ? number(o, "width") : sash ? 0.0 : door ? 780.0 : 1650.0;
      const double tall = o.contains("height") ? number(o, "height") : sash ? 0.0 : door ? 2000.0 : 1100.0;
      const double sill = numberOr(o, "sill", door ? 0.0 : 900.0);
      // Which run, and where along it.
      const layout::Run* run = nullptr;
      double along = 0.0;
      const auto axisOf = [](const layout::Run& u) { return std::abs(u.a[1] - u.b[1]) < 1e-6 ? 0 : 1; };
      if (o.contains("at")) {
        // lane guidefix1 (不具合 10): a number, or the grid line it stands on ("X3" on a south / north side, "Y2" on the others)
        std::string why;
        std::vector<std::string> fits;  // lane houses2: the sides of the room the same place falls on (an L-shaped hall round it)
        for (const layout::Run& u : runs) {
          double want = 0.0;
          try {
            want = grid.coordinate(o.at("at"), axisOf(u));
          } catch (const ApiError& e) {
            why = e.what();
            continue;
          }
          if (want >= u.a[axisOf(u)] - 1e-6 && want <= u.b[axisOf(u)] + 1e-6) {
            run = &u, along = want;
            if (std::find(fits.begin(), fits.end(), u.side) == fits.end()) fits.push_back(u.side);
          }
        }
        const std::string word = o.at("at").is_string() ? o.at("at").get<std::string>() : o.at("at").dump();
        if (fits.size() > 1) {
          std::string names;
          for (const std::string& k : fits) names += (names.empty() ? "" : "・") + k;
          throw ApiError("室「" + regions[r].name + "」の開口" +
                         (o.contains("name") && o.at("name").is_string() ? "「" + o.at("name").get<std::string>() + "」" : std::string()) +
                         "の位置 " + word + " は、2 つ以上の辺の壁に当てはまります（" + names + "）。'side' でどの辺かを書きます");
        }
        if (!run)
          throw ApiError("室「" + regions[r].name + "」の開口の位置 " + word + " は、その辺の壁の上にありません" + (why.empty() ? std::string() : "（" + why + "）"));
      } else {
        for (const layout::Run& u : runs)
          if (!run || u.length() > run->length() + 1e-6) run = &u;
        const int ax = axisOf(*run);
        along = o.contains("offset") ? run->a[ax] + number(o, "offset") : (run->a[ax] + run->b[ax]) / 2;
      }
      const int ax = axisOf(*run);
      if (width > 0 && (along - width / 2 < run->a[ax] - 1e-6 || along + width / 2 > run->b[ax] + 1e-6))
      {
        doNotFit.push_back("室「" + regions[r].name + "」の" + (o.contains("name") && o.at("name").is_string() ? "「" + o.at("name").get<std::string>() + "」" : std::string("開口")) +
                           (other >= 0 ? "（「" + regions[static_cast<std::size_t>(other)].name + "」への" + (door ? "戸" : "窓") + "）" : "（" + run->side + "）") + "：幅 " + whole(width) + " mm を " +
                           (ax == 0 ? "X " : "Y ") + whole(along) + " に置くと、壁の線の端を越えます（壁は " + whole(run->a[ax]) + "〜" + whole(run->b[ax]) + "、長さ " + whole(run->length()) + " mm）");
        continue;
      }
      const double x = ax == 0 ? along : run->a[0], y = ax == 0 ? run->a[1] : along;
      for (const layout::P2& s : splits) {
        const double across = ax == 0 ? std::abs(s[1] - y) : std::abs(s[0] - x), at = s[ax];
        if (across < 1.0 && std::abs(at - along) < std::max(width, 1.0) / 2)
          throw ApiError("room '" + regions[r].name + "': an opening at " + std::to_string(static_cast<long long>(along)) +
                         " is across split_at " + std::to_string(static_cast<long long>(at)) + " (two walls there): move one of them");
      }
      // The same opening asked for from both rooms: once.
      bool twice = false;
      for (const json& done : openings)
        if (std::abs(done.at("at")[0].get<double>() - x) < 1 && std::abs(done.at("at")[1].get<double>() - y) < 1) {
          // Lane guidefix1 (不具合 10): two of one room's own in one place were made one without a word.
          if (done.at("room") == regions[r].name)
            throw ApiError("室「" + regions[r].name + "」の同じ所に開口が 2 つあります。どちらにも位置（at、画面の表では「南 窓 1650 @X3」）を書きます");
          twice = true;
        }
      if (twice) continue;
      json place = {{"at", {x, y, probe}}, {"sill", sill}};
      if (width > 0) place["width"] = width;
      if (tall > 0) place["height"] = tall;
      if (sash) place["sash"] = o.at("sash");
      else if (o.value("no_fitting", false)) place["fitting"] = json{{"type", "none"}};  // lane guidefix1 (不具合 24): said once is enough
      else place["fitting"] = o.value("fitting", json{{"type", door ? "swing_single" : "sliding_double"}});
      json row = {{"room", regions[r].name}, {"side", run->side}, {"at", {x, y}}, {"kind", kind}, {"place", place}};
      if (other >= 0) row["to"] = regions[static_cast<std::size_t>(other)].name;
      if (o.value("no_fitting", false)) row["no_fitting"] = true;
      if (o.contains("name")) row["name"] = o.at("name");
      openings.push_back(std::move(row));
    }
  }

  if (!doNotFit.empty() && a.value("preview", false)) refuseAll();

  // Rooms: made where there is none yet (one there already is kept and its id used).
  json rooms = json::array();
  const std::vector<doc::RoomInfo> roomsThere = m.rooms();
  const auto inOutline = [](double x, double y, const std::vector<layout::P2>& poly) {
    bool in = false;
    for (std::size_t i = 0, j = poly.size() - 1; i < poly.size(); j = i++)
      if ((poly[i][1] > y) != (poly[j][1] > y) &&
          x < (poly[j][0] - poly[i][0]) * (y - poly[i][1]) / (poly[j][1] - poly[i][1]) + poly[i][0])
        in = !in;
    return in;
  };
  for (std::size_t r = 0; r < regions.size(); ++r) {
    const json& room = roomsIn[r];
    const layout::P2 at = room.contains("at") ? layoutPoint(grid, room.at("at"), base) : plan.inside(static_cast<int>(r));
    json row = {{"name", regions[r].name}, {"at", {at[0], at[1]}}, {"area_m2", std::round(plan.area(static_cast<int>(r)) / 1e4) / 100}};
    if (!room.value("room", true)) {
      row["room"] = false;
    } else {
      for (const doc::RoomInfo& there : roomsThere)
        if (!there.id.empty() && std::abs(there.at.Z() - base) < 50.0 && inOutline(there.at.X(), there.at.Y(), plan.regions()[r].outline)) {
          row["kept"] = there.id;
          if (there.name != regions[r].name) row["renamed_from"] = there.name;  // lane wallsfirst2: the plan's name was passed over without a word
          break;
        }
    }
    rooms.push_back(std::move(row));
  }

  json wallsOut = json::array();
  for (const layout::PlannedWall& w : walls) {
    json pts = json::array();
    for (const auto& p : w.points) pts.push_back({p[0], p[1]});
    wallsOut.push_back({{"exterior", w.exterior}, {"points", pts}, {"type", w.exterior ? types.exterior : types.interior},
                        {"length", std::round(w.length)}});
  }
  for (const Extra& e : extras) {
    json pts = json::array();
    for (const auto& p : e.points) pts.push_back({p[0], p[1]});
    wallsOut.push_back({{"exterior", false}, {"points", pts}, {"type", e.type}, {"extra", true}});
  }
  json kept = json::array();
  for (const std::string& id : covering) kept.push_back(id);
  json storey = {{"base", base}, {"height", height}};
  if (!levelName.empty()) storey["level"] = levelName;
  json result = {{"storey", storey},
                 {"wall_types", {{"exterior", types.exterior}, {"interior", types.interior}, {"core", types.core}, {"from", types.from}}},
                 {"walls", wallsOut},
                 {"kept_walls", kept},
                 {"not_in_plan", notInPlan},
                 {"openings", openings},
                 {"rooms", rooms}};
  // Walls of this storey the plan does not have: asked about, never taken away unasked.
  json undecided = json::array();
  for (const json& w : notInPlan)
    if (!remove.count(w.at("id").get<std::string>()) && others != "keep") undecided.push_back(w);
  if (!undecided.empty())
    result["question"] = "この階には、間取りに無い壁が " + std::to_string(undecided.size()) +
                         " 枚あります（手で描いた壁かもしれません）。残すなら others: \"keep\"、消すなら others: \"remove\"（または remove に id）";
  if (a.value("preview", false)) {
    result["preview"] = true;
    for (const auto& [wall, at] : splitStanding)
      for (const gp_Pnt& p : at) result["split_walls"].push_back({{"wall", wall}, {"at", {p.X(), p.Y()}}});
    return result;
  }
  if (!undecided.empty())
    throw ApiError("not applied: " + result.at("question").get<std::string>() + "（preview: true で並びを見られます）");

  // Applying: every piece through its own command, one undo step.
  CommandApi sub(m);
  const int outer = m.history().groupDepth();
  m.history().beginGroup("間取りから壁・開口・室");
  // `of` (lane houses2): the opening the step is for, named in the refusal (with many openings, which one is it?).
  // Lane wallsfirst3 (F5): 'split_at' on a wall that stands already (kept): it was passed over without a word.
  const auto step = [&](const json& command, const std::string& of = std::string()) {
    const json r = json::parse(sub.execute(command.dump()));
    if (!r.value("ok", false)) {
      m.history().abortTo(outer);
      throw ApiError(command.value("command", std::string()) + (of.empty() ? "" : "「" + of + "」") + ": " + r.value("error", std::string()) + "（全部取り消しました）");
    }
    return r.value("result", json::object());
  };
  try {
    for (const auto& [wall, at] : splitStanding) {
      if (remove.count(wall)) continue;
      json points = json::array();
      for (const gp_Pnt& p : at) points.push_back({p.X(), p.Y()});
      const json made = step({{"command", "split_wall"}, {"args", {{"wall", wall}, {"at", points}}}});
      result["split_walls"].push_back({{"wall", wall}, {"walls", made.at("walls")}});
    }
    if (!remove.empty()) {
      json ids = json::array();
      for (const std::string& id : remove) ids.push_back(id);
      step({{"command", "delete"}, {"args", {{"ids", ids}}}});
      result["removed"] = ids;
    }
    for (json& w : result["walls"]) {
      const json made = step({{"command", "create_wall"},
                              {"args", {{"points", w.at("points")}, {"type", w.at("type")}, {"core", types.core}, {"base", base}, {"height", height}}}});
      w["ids"] = made.value("ids", json::array());
    }
    for (json& o : result["openings"]) {
      // An opening there already (made before, the same place along the same wall): kept, not cut again.
      const gp_Pnt at(o.at("at")[0].get<double>(), o.at("at")[1].get<double>(), probe);
      std::string keptHost, keptId;
      for (const auto& w : doc::Modeler::wallsAtPoint(m.document(), at)) {
        if (!w.inside) continue;
        if (const auto list = m.openings(w.wall))
          for (const auto& had : *list)
            if (std::hypot(had.center.X() - at.X(), had.center.Y() - at.Y()) < std::max(1.0, had.width / 2)) keptHost = w.wall, keptId = had.id;
      }
      if (!keptHost.empty()) {
        o["host"] = keptHost, o["kept"] = keptId;
        continue;
      }
      const json placed = json::parse(sub.execute(json{{"command", "place_openings"}, {"args", o.at("place")}}.dump()));
      if (!placed.value("ok", false)) {  // lane houses4: the others are tried too, then all said together
        const bool toRoom = o.contains("to");
        const std::string own = o.value("name", std::string()), width = o.at("place").contains("width") ? "幅 " + whole(o.at("place").at("width").get<double>()) + "、" : std::string();
        doNotFit.push_back("室「" + o.value("room", std::string()) + "」の" + (own.empty() ? std::string("開口") : "「" + own + "」") + "（" +
                           (toRoom ? "「" + o.at("to").get<std::string>() + "」へ" : o.value("side", std::string())) + "、" + width + "[" + whole(o.at("at")[0].get<double>()) + ", " +
                           whole(o.at("at")[1].get<double>()) + "]）：" + placed.value("error", std::string()));
        continue;
      }
      const json made = placed.value("result", json::object());
      const std::string host = made.value("host", made.value("id", std::string()));
      o["host"] = host;
      if (const auto list = m.openings(host); list && !list->empty()) o["number"] = list->size();
      if (o.value("no_fitting", false))
        step({{"command", "set_opening_no_fitting"}, {"args", {{"host", host}, {"openings", json::array({o.at("number")})}, {"no_fitting", true}}}});
      if (made.contains("members_in_opening")) issues.push_back({{"opening", o.at("at")}, {"members_in_opening", made.at("members_in_opening")}});
      o.erase("place");
    }
    if (!doNotFit.empty()) {
      m.history().abortTo(outer);
      refuseAll();
    }
    for (std::size_t r = 0; r < regions.size(); ++r) {
      json& row = result["rooms"][r];
      const json& room = roomsIn[r];
      if (row.contains("room")) continue;
      std::string id = row.value("kept", std::string());
      if (id.empty()) {
        id = step({{"command", "create_room"}, {"args", {{"at", row.at("at")}, {"base", base}, {"name", regions[r].name}}}}).value("id", std::string());
      }
      row["id"] = id;
      if (row.contains("renamed_from")) step({{"command", "rename"}, {"args", {{"id", id}, {"name", regions[r].name}}}});
      json finish = room.value("finish", json::object());
      if (room.contains("use")) finish["use"] = room.at("use");
      if (!finish.empty()) {
        finish["id"] = id;
        step({{"command", "set_room_finish"}, {"args", finish}});
      }
      if (room.contains("daylight")) {
        json d = room.at("daylight");
        d["id"] = id;
        step({{"command", "set_room_daylight"}, {"args", d}});
      }
      if (room.contains("ventilation")) {
        json v = room.at("ventilation");
        v["id"] = id;
        step({{"command", "set_room_ventilation"}, {"args", v}});
      }
      const doc::RoomInfo info = m.roomAt(gp_Pnt(row.at("at")[0].get<double>(), row.at("at")[1].get<double>(), base));
      if (!info.problem.empty()) issues.push_back({{"room", regions[r].name}, {"problem", info.problem}});
    }
  } catch (...) {
    m.history().abortTo(outer);
    throw;
  }
  m.history().endGroup();
  for (json& o : result["openings"]) o.erase("place");
  result["issues"] = issues;
  return result;
}
