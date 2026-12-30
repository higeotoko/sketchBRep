// Lane exterior3 (docs/lanes/exterior3.md): 表札・ポスト・散水栓 for the commands (included by CommandApi.cpp, in its unnamed namespace):
// what place_device, change_device and list_devices do for ExteriorDevices.h's own kinds. (門灯・庭園灯・外のコンセント are lights' kinds.)

doc::SiteDeviceInput siteDeviceInput(const json& a) {
  doc::SiteDeviceInput in;
  if (a.contains("product")) in.product = text(a, "product");
  if (a.contains("note")) in.note = text(a, "note");
  if (a.contains("front")) {
    const auto f = numbersOr(a, "front");
    if (f.size() != 2 || std::hypot(f[0], f[1]) < 1e-9) throw ApiError("'front' is [dx, dy], not zero");
    in.front = gp_Dir(f[0], f[1], 0);
  }
  for (const char* k : {"airflow", "mount", "fuel", "heat", "sealed", "hood", "flow_m3h", "flow_source", "outside_guard", "duct", "circuit", "count", "earth", "weatherproof", "use"})
    if (a.contains(k)) throw ApiError(std::string("'") + k + "' is not for a nameplate, a mailbox or a tap in the ground");
  return in;
}

json placeSiteDeviceOne(doc::Modeler& m, const json& a) {
  doc::SiteDeviceInput in = siteDeviceInput(a);
  in.kind = text(a, "kind");
  const gp_Pnt at = point(a, "position");
  json out;
  if (in.front || !a.value("snap", true)) {
    if (a.contains("height")) throw ApiError("'height' goes with the snap; with 'front' or snap false, z is the height");
    in.position = at;
  } else {
    const doc::LightModel model = doc::lightModel(m.document());
    if (const doc::LightRoom* room = model.roomAt(gp_Pnt(at.X(), at.Y(), std::max(at.Z(), model.groundZ) + 60.0)); room && in.kind == "ground_tap")
      throw ApiError("散水栓は室の外に置きます（" + room->name + " の中です）");
    const doc::LightFit fit = must(doc::fitSiteDevice(model.stands, model.groundZ, in.kind, at, lightHeight(a)));
    in.position = fit.position;
    in.front = fit.front;
    in.guide = !a.contains("height") && fit.height > 1.0;
    out["placed_as"] = fit.said;
    out["height"] = fit.height;
  }
  out["id"] = must(doc::placeSiteDevice(m, in));
  return out;
}

json changeSiteDeviceOne(doc::Modeler& m, const json& a, const doc::Modeler::DeviceInfo& now) {
  doc::SiteDeviceInput in = siteDeviceInput(a);
  const doc::LightModel model = doc::lightModel(m.document());
  const auto height = lightHeight(a);
  if (a.contains("position")) {
    const gp_Pnt at = point(a, "position");
    if (in.front || !a.value("snap", true)) {
      in.position = at;
    } else {
      const doc::LightFit fit = must(doc::fitSiteDevice(model.stands, model.groundZ, now.kind, at, height.value_or(std::max(0.0, now.position.Z() - model.groundZ))));
      in.position = fit.position, in.front = fit.front;
    }
  } else if (height) {
    in.position = gp_Pnt(now.position.X(), now.position.Y(), model.groundZ + *height);
  }
  if (height) in.guide = false;
  must(doc::changeSiteDevice(m, now.id, in));
  return json{{"id", now.id}};
}

// What list_devices adds for these kinds.
void addSiteDeviceJson(const doc::Document& document, const doc::Modeler::DeviceInfo& d, json& j) {
  if (!doc::isSiteDeviceKind(d.kind)) return;
  const doc::Object* o = document.find(d.id);
  const auto it = o->attributes.find("device_product");
  j["product"] = it == o->attributes.end() ? std::string() : it->second;
  j["guide"] = o->attributes.count("device_guide") > 0 && o->attributes.at("device_guide") == "1";
}
