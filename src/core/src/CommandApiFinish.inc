// Lane finishspec1 (docs/lanes/finishspec1.md): the 仕上材の一覧, the 特記仕様書's sentences and the beams' holes for the commands (included by
// CommandApi.cpp, in its unnamed namespace). The commands are CommandApiFinishTable.inc.

json finishMaterialsJson(const doc::Document& document) {
  const doc::FinishList list = doc::finishList(document);
  json rows = json::array(), unused = json::array();
  for (const doc::FinishRow& r : list.rows) {
    json uses = json::array(), missing = json::array(), one{{"material", r.material}, {"use", r.use}, {"thickness", r.thickness}, {"classes", r.classes}};
    for (const doc::FinishUse& u : r.uses) uses.push_back({{"use", u.key}, {"part", u.part}, {"symbols", u.codes}, {"places", u.places}});
    one["uses"] = std::move(uses);
    for (const doc::FinishField& f : doc::finishFields()) {
      one[f.key] = r.product.*(f.of);
      if (r.open(f)) missing.push_back(f.key);  // lane workset3: only what this kind of material has
    }
    one["missing"] = std::move(missing);
    one["named_size"] = r.named;
    rows.push_back(std::move(one));
  }
  for (const doc::FinishEntry& e : list.unused) {
    json one{{"material", e.material}, {"use", e.use}};
    for (const doc::FinishField& f : doc::finishFields()) one[f.key] = e.product.*(f.of);
    unused.push_back(std::move(one));
  }
  return {{"materials", std::move(rows)}, {"unused", std::move(unused)}};
}

json setFinishMaterialsCommand(doc::Modeler& m, const json& a) {
  const doc::FinishList house = doc::finishList(m.document());
  const std::vector<doc::FinishEntry> before = doc::finishEntriesOf(m.document());
  std::vector<doc::FinishEntry> now = before;
  const auto find = [&](const std::string& material, const std::string& use) {
    return std::find_if(now.begin(), now.end(), [&](const doc::FinishEntry& e) { return e.material == material && e.use == use; });
  };
  if (!a.contains("materials") || !a.at("materials").is_array() || a.at("materials").empty()) throw ApiError("'materials': a list of {material or symbol, maker, product, color, size, coat, note}");
  for (const json& j : a.at("materials")) {
    if (!j.is_object()) throw ApiError("'materials': each is an object");
    static const std::set<std::string> known = {"material", "symbol", "only", "from", "together", "remove"};
    for (const auto& [key, value] : j.items()) {
      const std::string name = key;
      if (!known.count(name) && std::none_of(doc::finishFields().begin(), doc::finishFields().end(), [&](const auto& f) { return name == f.key; }))
        throw ApiError("'materials': no field '" + name + "' (maker, product, color, size, coat, note)");
      if (name == "together" || name == "remove" ? !value.is_boolean() : !value.is_string()) throw ApiError("'materials': '" + name + "' has the wrong type");
    }
    const std::string symbol = j.value("symbol", std::string()), only = j.value("only", std::string());
    std::string material = j.value("material", std::string()), use;
    // A symbol is the sheets' own (FF1, WF2, C1, W1, R1), and has one finish.
    const auto useOf = [&](const std::string& code) -> const doc::FinishUse* {
      for (const doc::FinishRow& r : house.rows)
        for (const doc::FinishUse& u : r.uses)
          if ((material.empty() || r.material == material) && (u.key == code || std::find(u.codes.begin(), u.codes.end(), code) != u.codes.end())) {
            material = r.material;
            return &u;
          }
      return nullptr;
    };
    if (material.empty() == symbol.empty()) throw ApiError("'materials': each needs 'material' or 'symbol', one of them");
    if (!symbol.empty() && !useOf(symbol)) throw ApiError("No finish has the symbol " + symbol + " (finish_materials)");
    if (!only.empty()) {
      const doc::FinishUse* u = useOf(only);
      if (u) use = u->key;
      else if (find(material, only) != now.end()) use = only;  // one that has lost its place
      else throw ApiError("'only': " + material + " is not used at " + only + " (a symbol or a use of finish_materials)");
    }
    if (j.value("remove", false) || j.value("together", false)) {
      const auto it = find(material, use);
      if (it == now.end()) throw ApiError("Nothing is given for " + material + (use.empty() ? "" : " at " + only));
      if (j.value("together", false) && use.empty()) throw ApiError("'together' goes with 'only': the use to join the rest again");
      now.erase(it);
      continue;
    }
    const bool here = std::any_of(house.rows.begin(), house.rows.end(), [&](const doc::FinishRow& r) { return r.material == material; });
    auto it = find(material, use);
    if (!here && it == now.end()) throw ApiError("The house has no finish 「" + material + "」: the words are the room's or the layer's own (finish_materials)");
    if (it == now.end()) {
      doc::FinishEntry e{material, use, {}};
      if (const std::string from = j.value("from", std::string()); !from.empty()) {  // a finish renamed in the model
        const auto old = find(from, use);
        if (old == now.end()) throw ApiError("'from': nothing is given for " + from);
        e.product = old->product;
        now.erase(old);
      } else if (!use.empty()) {  // parted from the rest: it starts as the rest is
        if (const auto whole = find(material, ""); whole != now.end()) e.product = whole->product;
      }
      it = now.insert(now.end(), std::move(e));
    } else if (j.contains("from")) {
      throw ApiError("'from': " + material + " has its own already");
    }
    for (const doc::FinishField& f : doc::finishFields())
      if (j.contains(f.key)) it->product.*(f.of) = j.at(f.key).get<std::string>();
  }
  if (!(now == before)) must(doc::setFinishEntries(m, now));
  return finishMaterialsJson(m.document());
}

json specClausesJson(const doc::SpecChoices& chosen) {
  json out = json::array();
  for (const doc::SpecClause& c : doc::specClauses()) {
    json sentences = json::array();
    for (const doc::SpecSentence& s : c.sentences) {
      const auto it = chosen.find(s.key);
      json blanks = json::array();
      for (const doc::SpecBlank& b : s.blanks) {
        std::string value;
        if (it != chosen.end())
          if (const auto v = it->second.find(b.key); v != it->second.end()) value = v->second;
        blanks.push_back({{"key", b.key}, {"label", b.label}, {"answer", b.example}, {"value", value}});
      }
      sentences.push_back({{"key", s.key}, {"text", s.text}, {"blanks", std::move(blanks)}, {"chosen", it != chosen.end()}});
    }
    out.push_back({{"key", c.key}, {"work", c.work}, {"item", c.item}, {"sentences", std::move(sentences)}});
  }
  return out;
}

// set_spec_inputs 'clauses': {sentence: true | false | {blank: words}}; what is not named stays.
void changeSpecClauses(doc::SpecChoices& chosen, const json& given) {
  if (!given.is_object()) throw ApiError("'clauses': {sentence key: true, false or {blank: words}}");
  for (const auto& [key, value] : given.items()) {
    if (!doc::specSentence(key)) throw ApiError("'clauses': no sentence '" + key + "' (spec_inputs 'clauses')");
    if (value.is_boolean()) {
      if (value.get<bool>()) chosen[key];
      else chosen.erase(key);
      continue;
    }
    if (!value.is_object()) throw ApiError("'clauses." + key + "': true, false or {blank: words}");
    auto& blanks = chosen[key];
    for (const auto& [blank, words] : value.items()) {
      if (!words.is_string()) throw ApiError("'clauses." + key + "." + blank + "' must be a string");
      if (words.get<std::string>().empty()) blanks.erase(blank);
      else blanks[blank] = words.get<std::string>();
    }
  }
}

// Lane stdspec3: the timber joints, each open field with the standard's rows it can take.
json woodJointsRead(const doc::Document& document) {
  json all = doc::woodJointsJson(document);
  for (json& group : all.at("groups"))
    for (json& field : group.at("fields")) {
      if (!field.at("value").get<std::string>().empty()) continue;
      json rows = json::array();
      for (const doc::StandardChoice& c : doc::standardChoices(document, "wood_joints." + field.at("key").get<std::string>())) {
        if (!c.problem.empty()) continue;
        rows.push_back({{"row", c.row.id}, {"value", c.row.value}, {"unit", c.row.unit}, {"source", c.row.origin()}, {"url", c.row.url}, {"standing", c.row.standing}});
        if (!c.row.confirm.empty()) rows.back()["confirm"] = c.row.confirm;
        if (!c.row.note.empty()) rows.back()["note"] = c.row.note;
      }
      if (!rows.empty()) field["standards"] = std::move(rows);
    }
  return all;
}
json beamHolesJson(const doc::Document& document) {
  const doc::BeamHoles now = doc::beamHolesOf(document);
  json fields = json::array(), out = json::object();
  for (const doc::BeamHoleField& f : doc::beamHoleFields()) {
    out[f.key] = now.*(f.of);
    fields.push_back({{"key", f.key}, {"label", f.words}, {"asks", f.asks}});
  }
  out["fields"] = std::move(fields);
  return out;
}
