// Lane mcpaudit1 (docs/lanes/mcpaudit1.md): what only the screen could do: the saved section planes, an image to draw over,
// taking a component apart, a definition's name, the clipboard (also from one file to the next), a curve's points
// (included by CommandApi.cpp, in its unnamed namespace). Each calls the Modeler function the screen calls.

// A saved section plane by 'index' (from 0, as get_section lists them) or 'name'.
std::size_t savedSection(const doc::Modeler& m, const json& a) {
  const auto& planes = m.document().settings().sections;
  if (a.contains("index")) {
    if (!a.at("index").is_number_integer()) throw ApiError("'index' must be a whole number (from 0)");
    const long long i = a.at("index").get<long long>();
    if (i < 0 || i >= static_cast<long long>(planes.size())) throw ApiError("その断面はありません（get_section の sections の番号か名前）");
    return static_cast<std::size_t>(i);
  }
  if (!a.contains("name")) throw ApiError("give the section's 'index' or 'name' (get_section lists them)");
  const std::string name = text(a, "name");
  std::vector<std::size_t> found;
  for (std::size_t i = 0; i < planes.size(); ++i)
    if (planes[i].name == name) found.push_back(i);
  if (found.empty()) throw ApiError("その断面はありません（get_section の sections の番号か名前）");
  if (found.size() > 1) throw ApiError("同じ名前の断面が " + std::to_string(found.size()) + " つあります。'index' で指します");
  return found.front();
}

json savedSectionJson(const doc::SectionPlane& p, std::size_t index) {
  return json{{"index", index}, {"name", p.name}, {"origin", p.origin}, {"normal", p.normal},
              {"active", p.active}, {"visible", p.visible}, {"drawing", p.drawing}};
}

json sectionDisplayJson(const doc::Modeler& m) {
  const doc::SectionDisplay& d = m.document().settings().sectionDisplay;
  return json{{"planes", d.planes}, {"cuts", d.cuts}, {"fill", d.fill}};
}

std::string trimmedName(const json& a, const char* key) {
  const std::string s = text(a, key);
  const std::size_t from = s.find_first_not_of(" \t\r\n");
  if (from == std::string::npos) throw ApiError("Name must not be empty");
  return s.substr(from, s.find_last_not_of(" \t\r\n") - from + 1);
}

json changeSection(doc::Modeler& m, const json& a) {
  const std::size_t index = savedSection(m, a);
  const doc::SectionPlane before = m.document().settings().sections[index];
  doc::SectionPlane p = before;
  bool given = a.contains("active");
  for (const char* key : {"new_name", "origin", "normal", "distance", "flip", "visible"}) given = given || a.contains(key);
  if (!given) throw ApiError("nothing to change: give new_name, origin, normal, distance, flip, visible or active");
  if (a.contains("new_name")) p.name = trimmedName(a, "new_name");
  if (a.contains("origin")) {
    const gp_Pnt o = point(a, "origin");
    p.origin = {o.X(), o.Y(), o.Z()};
  }
  if (a.contains("normal")) {
    const gp_Dir n = direction(a, "normal", gp::DZ());
    p.normal = {n.X(), n.Y(), n.Z()};
  }
  if (a.contains("distance")) {
    const double distance = number(a, "distance");
    const gp_Dir n(p.normal[0], p.normal[1], p.normal[2]);
    p.origin[0] += n.X() * distance;
    p.origin[1] += n.Y() * distance;
    p.origin[2] += n.Z() * distance;
  }
  if (a.contains("flip") && a.at("flip").get<bool>())
    for (double& n : p.normal) n = -n;
  if (a.contains("visible")) p.visible = a.at("visible").get<bool>();
  const bool cutHere = a.contains("active") && a.at("active").get<bool>();
  if (a.contains("active") && !cutHere) p.active = false;
  const HistoryGroup group(m, "Edit Section");
  if (!(p == before)) m.updateSection(index, p);
  if (cutHere) m.activateSection(index);
  group.keep();
  return json{{"section", savedSectionJson(m.document().settings().sections[index], index)}, {"display", sectionDisplayJson(m)}};
}

json removeSections(doc::Modeler& m, const json& a) {
  const std::size_t before = m.document().settings().sections.size();
  if (a.value("all", false)) {
    if (a.contains("index") || a.contains("name")) throw ApiError("give 'all' or one section ('index' / 'name'), not both");
    if (before > 0) m.clearSections();
  } else {
    m.removeSection(savedSection(m, a));
  }
  const std::size_t left = m.document().settings().sections.size();
  return json{{"removed", before - left}, {"left", left}};
}

json setSectionDisplay(doc::Modeler& m, const json& a) {
  if (!a.contains("planes") && !a.contains("cuts") && !a.contains("fill")) throw ApiError("give planes, cuts or fill (true / false)");
  const HistoryGroup group(m, "Section Display");
  if (a.contains("planes")) m.setSectionPlanesVisible(a.at("planes").get<bool>());
  if (a.contains("cuts")) m.setSectionVisible(a.at("cuts").get<bool>());
  if (a.contains("fill")) m.setSectionFillVisible(a.at("fill").get<bool>());
  group.keep();
  return json{{"display", sectionDisplayJson(m)}};
}

// A file's bytes; the path is UTF-8 (a Japanese folder on Windows too).
std::string fileBytes(const std::string& path) {
  std::ifstream in(std::filesystem::u8path(path), std::ios::binary);
  if (!in) throw ApiError("cannot read " + path);
  return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
}

// Width and height in pixels from the head of a PNG, JPEG, BMP or GIF file (the kinds the screen's import offers); {0, 0}: none.
std::pair<int, int> imagePixels(const std::string& b) {
  const auto at = [&](std::size_t i) { return i < b.size() ? static_cast<unsigned>(static_cast<unsigned char>(b[i])) : 0u; };
  const auto big16 = [&](std::size_t i) { return static_cast<int>(at(i) << 8 | at(i + 1)); };
  const auto big32 = [&](std::size_t i) { return static_cast<int>((at(i) & 0x7Fu) << 24 | at(i + 1) << 16 | at(i + 2) << 8 | at(i + 3)); };
  const auto small16 = [&](std::size_t i) { return static_cast<int>(at(i) | at(i + 1) << 8); };
  const auto small32 = [&](std::size_t i) { return static_cast<std::int32_t>(at(i) | at(i + 1) << 8 | at(i + 2) << 16 | at(i + 3) << 24); };
  if (b.size() >= 24 && b.compare(0, 4, "\x89PNG") == 0 && b.compare(12, 4, "IHDR") == 0) return {big32(16), big32(20)};
  if (b.size() >= 10 && b.compare(0, 4, "GIF8") == 0) return {small16(6), small16(8)};
  if (b.size() >= 26 && b.compare(0, 2, "BM") == 0) {
    if (small32(14) == 12) return {small16(18), small16(20)};
    const std::int64_t height = small32(22);  // negative: stored from the top
    return {small32(18), static_cast<int>(std::min<std::int64_t>(height < 0 ? -height : height, 0x7FFFFFFF))};
  }
  if (at(0) == 0xFF && at(1) == 0xD8) {
    std::size_t i = 2;
    while (i + 9 < b.size()) {
      if (at(i) != 0xFF) return {0, 0};
      const unsigned marker = at(i + 1);
      if (marker == 0xFF) {  // fill byte
        ++i;
        continue;
      }
      if (marker == 0x01 || (marker >= 0xD0 && marker <= 0xD8)) {  // no length follows
        i += 2;
        continue;
      }
      if (marker >= 0xC0 && marker <= 0xCF && marker != 0xC4 && marker != 0xC8 && marker != 0xCC) return {big16(i + 7), big16(i + 5)};
      const int length = big16(i + 2);
      if (marker == 0xD9 || marker == 0xDA || length < 2) return {0, 0};
      i += 2 + static_cast<std::size_t>(length);
    }
  }
  return {0, 0};
}

json addUnderlay(doc::Modeler& m, const json& a) {
  const std::string path = text(a, "path");
  const std::string bytes = fileBytes(path);
  const auto [width, height] = imagePixels(bytes);
  if (width <= 0 || height <= 0) throw ApiError("Not an image (PNG, JPEG, BMP or GIF): " + path);
  geom::SketchPlane plane = geom::SketchPlane::ground();
  if (a.contains("origin")) plane.origin = point(a, "origin");
  const double wide = numberOr(a, "width", 10000.0);  // the screen's first width
  const ObjectId id = must(m.addImageUnderlay(bytes, std::filesystem::u8path(path).filename().u8string(), width, height, plane, wide));
  return json{{"id", id}, {"width", wide}, {"height", wide * height / width}, {"pixels", {width, height}}};
}

json explodeOne(doc::Modeler& m, const json& a) {
  const std::string id = text(a, "id");
  const doc::ObjectKind kind = object(m, id).kind();
  if (kind == doc::ObjectKind::Instance) return idsResult(must(m.explode(id)));
  if (kind != doc::ObjectKind::Group) throw ApiError("'" + id + "' is neither a component placement nor a group: nothing to take apart");
  const std::vector<ObjectId> parts = m.document().children(id);
  must(m.ungroup(id));
  return idsResult(parts);
}

json renameDefinition(doc::Modeler& m, const json& a) {
  if (a.contains("definition") == a.contains("id")) throw ApiError("give 'definition' (its id) or 'id' (one of its placements)");
  std::string definition;
  if (a.contains("definition")) {
    definition = text(a, "definition");
  } else {
    const auto* placed = std::get_if<doc::ComponentInstance>(&object(m, text(a, "id")).recipe.base);
    if (!placed) throw ApiError("'" + text(a, "id") + "' is not a component placement");
    definition = placed->definitionId;
  }
  const std::string name = trimmedName(a, "name");
  must(m.renameDefinition(definition, name));
  return json{{"definition", definition}, {"name", name}, {"placements", m.document().instanceCount(definition)}};
}

json copyToHeld(doc::Modeler& m, const json& a) {
  doc::Modeler::Clipboard copied = must(m.copyToClipboard(selectionTargets(m, a)));
  int roots = 0;
  for (const doc::Object& o : copied.objects) roots += o.parent.empty() ? 1 : 0;
  const json anchor = toJson(copied.anchor);
  m.heldClipboard() = std::move(copied);
  return json{{"copied", roots}, {"anchor", anchor}};
}

json pasteHeld(doc::Modeler& m, const json& a) {
  const doc::Modeler::Clipboard& held = m.heldClipboard();
  if (held.empty()) throw ApiError("貼り付ける物がありません。先に copy_to_clipboard でコピーします");
  gp_Trsf shift;
  if (a.contains("at")) {
    if (a.contains("delta") || a.contains("from") || a.contains("to")) throw ApiError("give 'at', or 'delta' (or 'from' and 'to'), not both");
    shift.SetTranslation(gp_Vec(held.anchor, point(a, "at")));
  } else if (a.contains("delta") || a.contains("from") || a.contains("to")) {
    shift.SetTranslation(vectorArg(a, "delta"));
  }
  const std::vector<ObjectId> made = must(m.paste(held, shift));
  json out = idsResult(made);
  // Copied in another file: materials and pictures are kept per file, and do not come along (as on the screen).
  std::set<std::string> materials, images;
  for (const ObjectId& root : made)
    for (const ObjectId& id : m.document().subtree(root)) {
      const doc::Object* o = m.document().find(id);
      if (!o) continue;
      if (!o->material.empty() && !m.document().findMaterial(o->material)) materials.insert(o->material);
      for (const doc::FaceMaterial& f : o->faceMaterials)
        if (!f.material.empty() && !m.document().findMaterial(f.material)) materials.insert(f.material);
      if (const auto* u = std::get_if<doc::ImageUnderlay>(&o->recipe.base); u && !m.document().findImage(u->image)) images.insert(id);
    }
  if (!materials.empty()) out["materials_not_in_this_file"] = materials;
  if (!images.empty()) out["images_not_in_this_file"] = images;
  return out;
}

json setCurvePointsOf(doc::Modeler& m, const json& a) {
  const std::string id = text(a, "id");
  const doc::Object& o = object(m, id);
  const auto* curve = std::get_if<doc::InterpolatedCurve>(&o.recipe.base);
  if (!curve) throw ApiError("Not a NURBS curve");
  const gp_Trsf toLocal = m.document().worldTransform(o).Inverted();
  std::vector<gp_Pnt> through = curve->points;
  if (a.contains("points") == a.contains("index")) throw ApiError("give 'points' (all of them), or 'index' and 'point' (one)");
  if (a.contains("points")) {
    through = points(a, "points");
    for (gp_Pnt& p : through) p.Transform(toLocal);
  } else {
    if (!a.at("index").is_number_integer()) throw ApiError("'index' must be a whole number (from 0)");
    const long long i = a.at("index").get<long long>();
    if (i < 0 || i >= static_cast<long long>(through.size()))
      throw ApiError("the curve has " + std::to_string(through.size()) + " points ('index' from 0)");
    through[static_cast<std::size_t>(i)] = point(a, "point").Transformed(toLocal);
  }
  must(m.setCurvePoints(id, through));
  return json{{"id", id}, {"points", through.size()}};
}

json setVisibleOf(doc::Modeler& m, const json& a) {
  const std::vector<ObjectId> all = ids(a, "ids");
  const bool visible = arg(a, "visible").get<bool>();
  const HistoryGroup group(m, visible ? "Show" : "Hide");
  for (const ObjectId& id : all) must(m.setVisible(id, visible));
  group.keep();
  return idsResult(all);
}

// Lane worksafe1: before another document takes this one's place (open, new_document: the only two that do).
void refuseUnsaved(doc::Modeler& m, const json& a) {
  // (the changes of the batch it is in, not yet a step of their own: lane codereview4)
  if ((!m.history().isClean() || m.history().groupChanged()) && !a.value("discard", false))
    throw ApiError("保存していない変更があります。先に save で保存するか、捨ててよい時だけ discard: true にします");
}

json newDocument(doc::Modeler& m, const json& a) {
  refuseUnsaved(m, a);
  m.newDocument();
  return json{{"objects", m.document().objects().size()}};
}
