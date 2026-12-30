// Lane light1 (docs/lanes/light1.md): the lights, switches, outlets and air conditioners for the commands (included by
// CommandApi.cpp, in its unnamed namespace): what place_device, change_device and list_devices do for their kinds
// (Lighting.h). The commands of their own are CommandApiLightingTable.inc.

doc::LightDeviceInput lightInput(const json& a) {
  doc::LightDeviceInput in;
  if (a.contains("count")) in.count = a.at("count").get<int>();
  if (a.contains("earth")) in.earth = a.at("earth").get<bool>();
  if (a.contains("weatherproof")) in.weatherproof = a.at("weatherproof").get<bool>();
  if (a.contains("product")) in.product = text(a, "product");
  if (a.contains("note")) in.note = text(a, "note");
  if (a.contains("circuit")) in.circuit = text(a, "circuit");  // lane refcompare5
  if (a.contains("use")) in.use = text(a, "use");
  if (a.contains("front")) {
    const auto f = numbersOr(a, "front");
    if (f.size() != 2 || std::hypot(f[0], f[1]) < 1e-9) throw ApiError("'front' is [dx, dy], not zero");
    in.front = gp_Dir(f[0], f[1], 0);
  }
  for (const char* k : {"airflow", "mount", "fuel", "heat", "sealed", "hood", "flow_m3h", "flow_source", "outside_guard"})
    if (a.contains(k)) throw ApiError(std::string("'") + k + "' is not for a light, a switch, an outlet or an air conditioner");
  return in;
}

std::optional<double> lightHeight(const json& a) {
  return a.contains("height") && !a.at("height").is_null() ? std::optional<double>(a.at("height").get<double>()) : std::nullopt;
}

// The place on its storey's floor plane a position points at.
gp_Pnt lightPick(const doc::LightModel& model, const gp_Pnt& p) {
  const int s = std::max(0, model.storeyAt(p.Z() + 50.0));
  return gp_Pnt(p.X(), p.Y(), model.storeys[static_cast<std::size_t>(s)].second);
}

json placeLightOne(doc::Modeler& m, const json& a, const doc::LightModel& model) {
  doc::LightDeviceInput in = lightInput(a);
  in.kind = text(a, "kind");
  const gp_Pnt at = point(a, "position");
  json out;
  // As it is given with its front (or snap false); else to the wall or the ceiling that suits it.
  if (in.front || !a.value("snap", true)) {
    if (a.contains("height")) throw ApiError("'height' goes with the snap; with 'front' or snap false, z is the height");
    in.position = at;
  } else {
    const doc::LightFit fit = must(doc::fitLightDevice(model, in.kind, lightPick(model, at), lightHeight(a)));
    in.position = fit.position;
    in.front = fit.front;
    in.guide = !a.contains("height") && (doc::lightDeviceKind(in.kind)->place == "wall" || fit.height > 1.0 && doc::lightDeviceKind(in.kind)->place == "site");  // (lane exterior3)
    out["placed_as"] = fit.said;
    out["height"] = fit.height;
  }
  out["id"] = must(doc::placeLightDevice(m, in));
  return out;
}

json changeLightOne(doc::Modeler& m, const json& a) {
  const std::string id = text(a, "id");
  doc::LightDeviceInput in = lightInput(a);
  const auto devices = doc::lightDevicesIn(m.document());
  const auto it = std::find_if(devices.begin(), devices.end(), [&](const auto& d) { return d.id == id; });
  if (it == devices.end()) throw ApiError("Not a device: " + id);
  const doc::LightModel model = doc::lightModel(m.document());
  const doc::LightDeviceKind* kind = doc::lightDeviceKind(it->kind);
  const auto height = lightHeight(a);
  if (a.contains("position")) {
    const gp_Pnt at = point(a, "position");
    if (in.front || !a.value("snap", true)) {
      in.position = at;
    } else {
      const doc::LightFit fit = must(doc::fitLightDevice(model, it->kind, lightPick(model, at),
                                                         height ? height : kind->place == "wall" ? std::optional<double>(model.heightOf(*it)) : std::nullopt));
      in.position = fit.position;
      in.front = fit.front;
    }
  } else if (height) {
    if (kind->place == "ground") throw ApiError("室外機の高さは position の z で変えます");
    if (kind->place == "floor") throw ApiError("床のコンセントは床の面に付くので、高さはありません");  // lane fitout1
    in.position = gp_Pnt(it->position.X(), it->position.Y(), it->position.Z() + *height - model.heightOf(*it));
  }
  if (height || in.count) in.guide = false;  // the person's now
  if (a.contains("confirmed")) in.proposed = !a.at("confirmed").get<bool>();  // lane refcompare4
  must(doc::changeLightDevice(m, id, in));
  return json{{"id", id}};
}

// What list_devices adds for these kinds.
void addLightJson(json& j, const doc::LightDevice& d, const doc::LightModel& model, const std::map<doc::ObjectId, std::string>& letters) {
  j["height"] = model.heightOf(d);
  j["count"] = d.count;
  j["earth"] = d.earth;
  j["weatherproof"] = d.weatherproof;
  j["product"] = d.product;
  j["front"] = d.front ? json::array({d.front->X(), d.front->Y()}) : json(nullptr);
  j["guide"] = d.guide;
  j["proposed"] = d.proposed;
  j["circuit"] = d.circuit;  // lane refcompare5
  j["use"] = d.use;
  j["switches"] = d.switches;
  const auto it = letters.find(d.id);
  j["letters"] = it == letters.end() ? std::string() : it->second;
}

doc::ObjectId lightRoomId(const doc::Modeler& m, const std::string& given) {
  std::vector<doc::ObjectId> named;
  for (const doc::RoomInfo& r : doc::Modeler::roomsIn(m.document())) {
    if (r.id == given) return r.id;
    if (r.name == given) named.push_back(r.id);
  }
  if (named.size() == 1) return named.front();
  for (const doc::LightRoom& r : doc::lightModel(m.document()).rooms)  // "2FL トイレ": the one of that storey
    if (r.level + " " + r.name == given) return r.id;
  throw ApiError(named.empty() ? "室がありません: " + given : "「" + given + "」は " + std::to_string(named.size()) + " 室あります。階を付けるか（「2FL " + given + "」）、id で選びます（list_rooms）");
}

// Lane refcompare5 (docs/lanes/refcompare5.md, Switchboard.h): the 分電盤's circuits.
json circuitsJson(const doc::Modeler& m) {
  const doc::SwitchboardInfo info = doc::switchboardOf(m.document());
  json rows = json::array(), without = json::array();
  for (const doc::CircuitRow& r : info.rows) {
    json ids = json::array();
    for (const doc::LightDevice& d : r.devices) ids.push_back(d.id);
    rows.push_back({{"name", r.circuit.name}, {"use", r.circuit.use}, {"voltage", r.circuit.voltage}, {"breaker", r.circuit.breaker}, {"note", r.circuit.note},
                    {"proposed", r.circuit.proposed}, {"what", r.what}, {"rooms", r.rooms}, {"devices", ids}});
  }
  for (const doc::LightDevice& d : info.without) without.push_back({{"id", d.id}, {"kind", d.kind}, {"use", d.use}});
  return json{{"main", info.given.main}, {"spare", info.given.spare}, {"circuits", rows}, {"without_circuit", without}};
}

json circuitChangesJson(const std::vector<doc::CircuitChange>& changes) {
  json rows = json::array();
  for (const doc::CircuitChange& c : changes) rows.push_back({{"name", c.name}, {"use", c.use.value_or("")}, {"devices", c.add}});
  return rows;
}

std::vector<doc::ObjectId> idList(const json& a, const char* key) {
  std::vector<doc::ObjectId> out;
  if (a.contains(key))
    for (const json& id : a.at(key)) out.push_back(id.get<std::string>());
  return out;
}

json roomProposalJson(const doc::RoomDeviceProposal& p) {
  json rows = json::array();
  for (const doc::RoomDeviceRow& r : p.rows)
    rows.push_back({{"key", r.key}, {"on", r.on}, {"kind", r.kind}, {"label", doc::lightDeviceKind(r.kind)->label}, {"purpose", r.purpose},
                    {"position", toJson(r.position)}, {"front", r.front ? json::array({r.front->X(), r.front->Y()}) : json(nullptr)},
                    {"height", r.height}, {"count", r.count}, {"earth", r.earth}, {"weatherproof", r.weatherproof},
                    {"basis", r.basis}, {"switches", r.switches}});
  return json{{"room", {{"id", p.room}, {"name", p.name}, {"kind", p.kind}, {"area_m2", p.areaM2}}}, {"rows", rows}, {"notes", p.notes}};
}

json applyRoomDevicesOne(doc::Modeler& m, const json& a) {
  doc::RoomDeviceProposal p = must(doc::proposeRoomDevices(m.document(), lightRoomId(m, text(a, "room"))));
  std::set<std::string> edited;
  if (a.contains("rows")) {
    const json& rows = a.at("rows");
    if (!rows.is_array()) throw ApiError("'rows' is a list of {key, on, height, count, position}");
    std::optional<doc::LightModel> model;
    for (const json& change : rows) {
      const std::string key = change.at("key").is_number() ? std::to_string(change.at("key").get<int>()) : text(change, "key");
      const auto row = std::find_if(p.rows.begin(), p.rows.end(), [&](const auto& r) { return r.key == key; });
      if (row == p.rows.end()) throw ApiError("案に「" + key + "」の行はありません（room_device_proposal の key）");
      if (change.contains("on")) row->on = change.at("on").get<bool>();
      if (change.contains("position")) {
        if (!model) model = doc::lightModel(m.document());
        const doc::LightFit fit = must(doc::fitLightDevice(*model, row->kind, lightPick(*model, point(change, "position")),
                                                           doc::lightDeviceKind(row->kind)->place == "wall" ? std::optional<double>(row->height) : std::nullopt));
        row->position = fit.position, row->front = fit.front;
      }
      if (const auto h = lightHeight(change); h && std::abs(*h - row->height) > 0.5) doc::setRowHeight(*row, *h), edited.insert(key);
      if (change.contains("count") && change.at("count").get<int>() != row->count) row->count = change.at("count").get<int>(), edited.insert(key);
    }
  }
  const bool confirmed = a.value("confirmed", false);
  const auto ids = must(doc::applyRoomDevices(m, p, edited, !confirmed));
  return json{{"room", p.name}, {"ids", ids}, {"count", ids.size()}, {"proposed", !confirmed}, {"notes", p.notes}};
}

json setLightSwitchesOne(doc::Modeler& m, const json& a) {
  const auto list = [&](const char* key) {
    std::vector<doc::ObjectId> out;
    if (a.contains(key))
      for (const json& id : a.at(key)) out.push_back(id.get<std::string>());
    return out;
  };
  const auto lights = list("lights");
  must(doc::setLightSwitches(m, lights, list("switches")));
  const auto letters = doc::lightCircuitLetters(m.document());
  const auto it = lights.empty() ? letters.end() : letters.find(lights.front());
  return json{{"lights", lights.size()}, {"letter", it == letters.end() ? std::string() : it->second}};
}
