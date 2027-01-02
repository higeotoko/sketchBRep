
      // Lane finishspec1 (docs/lanes/finishspec1.md): included in CommandApi.cpp's command table.
      {"finish_materials",
       "The construction set's 仕上材の一覧: every finish material the house has (the rooms' floors, walls, ceilings, 巾木, 廻り縁, the outer "
       "walls, the roof, the outside's parts), by the model's own words, each once: 'materials' [{material, use (\"\": wherever it is used; "
       "else the one use it is parted for), uses [{use, part, symbols [\"WF1\"], places}], thickness (mm, the model's layer or the words' own), named_size (the "
       "words' own: H60, 300角), classes (given "
       "by set_interior_materials), maker, product (品番), color, size, coat (塗装・艶), note, missing [keys]}], 'unused': given for a material "
       "the house has no more (a finish renamed; set_finish_materials 'from' moves it). What is missing is 未入力 on the sheet; "
       "a field the kind of material has not (a wallpaper's size, a tatami's or a tile's coat) is not in 'missing' and is ― there. Read only.",
       SCHEMA({"type": "object", "properties": {}}),
       [](doc::Modeler& m, const json&) { return finishMaterialsJson(m.document()); }},
      {"set_finish_materials",
       "Give the products of the finish materials, many in one call and ONE undo step: 'materials' [{'material' (the words of "
       "finish_materials) or 'symbol' (WF1, FF2, C1, W1, R1: the material it has), 'maker', 'product' (品番), 'color', 'size', 'coat' (塗装・艶), "
       "'note'}]. Fields not given stay; \"\" clears one. Given once, it is for that material wherever it is used, on every sheet. 'only': a symbol or "
       "a use: this use alone has a product of its own (it starts as the rest is; 'together': true joins it again). 'from': the material's old "
       "name, when the finish was renamed. 'remove': true takes it away. The material itself is changed at the room or the layer "
       "(set_room_finish, define_type), its ホルムアルデヒド and fire class by set_interior_materials. Only what the person said: never make up a "
       "maker, a product number or a colour. Returns what finish_materials returns.",
       SCHEMA({"type": "object", "properties": {"materials": {"type": "array", "minItems": 1, "items": {"type": "object", "properties": {
               "material": {"type": "string"}, "symbol": {"type": "string"}, "only": {"type": "string"}, "from": {"type": "string"},
               "maker": {"type": "string"}, "product": {"type": "string"}, "color": {"type": "string"}, "size": {"type": "string"},
               "coat": {"type": "string"}, "note": {"type": "string"}, "together": {"type": "boolean"}, "remove": {"type": "boolean"}}}}},
               "required": ["materials"]}),
       [](doc::Modeler& m, const json& a) { return setFinishMaterialsCommand(m, a); }},
      {"beam_holes",
       "The rule for holes through the beams (pipes, ducts, wires) on the construction set's 構造詳細図（仕様）, as the person gave it: size, height, "
       "ends, spacing, forbidden, strengthening, source (\"\" when not given), and 'fields' [{key, label, asks}]. The app has no figures of its "
       "own and checks nothing against them. Read only.",
       SCHEMA({"type": "object", "properties": {}}),
       [](doc::Modeler& m, const json&) { return beamHolesJson(m.document()); }},
      {"wood_joints",  // docs/lanes/stdspec3.md
       "How the timber joints are cut (継手・仕口), for the building: 'groups' post (柱・束のほぞ), sill_splice, beam_splice, beam_end (on a beam), "
       "through (on a through column), each {label, source (what the person's own values are by), kind {words, from: given / members "
       "(set_frame_joints) / specs (structural_specs.joints), conflict?}, fields [{key, label, value, unit, range, often, hint, asked (still open "
       "for this kind), standards: the rows of standard_specs one not given can take, put in with apply_standard_specs, never picked for the "
       "person}]}. On the joints' figures and the 構造詳細図（仕様）; without them the figures are drawn by an example and say so. Which member takes "
       "which splice and its fastening is set_frame_joints. Read only.",
       SCHEMA({"type": "object", "properties": {}}),
       [](doc::Modeler& m, const json&) { return woodJointsRead(m.document()); }},
      {"set_wood_joints",
       "Give how the joints are cut, by the keys wood_joints names: 'values' {key: figure in mm or words, null or \"\" takes it away}, 'sources' "
       "{group: who decided or which paper (the precut shop's drawing, its edition)}. Keys not given stay. A group with a value of the person's own "
       "needs its source; one put in from a standard's row has that row's. Only what the person says: never a usual figure, never a guess. The "
       "strength is not checked. One undo step. Returns what wood_joints returns.",
       SCHEMA({"type": "object", "properties": {"values": {"type": "object"}, "sources": {"type": "object"}}}),
       [](doc::Modeler& m, const json& a) {
         const doc::WoodJoints before = doc::woodJointsOf(m.document());
         doc::WoodJoints now = before;
         for (const auto& [name, into] : {std::pair{"values", &now.values}, std::pair{"sources", &now.sources}}) {
           if (!a.contains(name)) continue;
           if (!a.at(name).is_object()) throw std::runtime_error(std::string("'") + name + "' は {項目: 値} です");
           const json& given = a.at(name);
           for (const auto& [key, v] : given.items()) {
             if (!v.is_null() && !v.is_string() && !v.is_number()) throw std::runtime_error("「" + key + "」は数か言葉です");
             if (v.is_null()) (*into)[key].clear();
             else (*into)[key] = v.is_string() ? v.get<std::string>() : v.dump();
           }
         }
         if (!(now == before)) must(doc::setWoodJoints(m, now));
         return woodJointsRead(m.document());
       }},
      {"wood_joint_places",  // docs/lanes/jointsize1.md
       "The splices of the sills and beams one by one: 'places' [{joint (the mark's id), member, role, where, group (sill_splice / beam_splice), "
       "section_mm [width, depth] of that member, post_mm and from_post_mm (the post by it), kind {words, from: place / member / given / members / "
       "specs, conflict?}, values (how it is cut here: the building's of wood_joints with its own over them), own (what is another here), source, "
       "standards (its values from a standard's row), fastening (set_frame_joints), open (sizes its kind has and nobody gave)}], 'gone' (keys with "
       "values whose joint is not in the model now). ids: only these marks or members. Read only.",
       SCHEMA({"type": "object", "properties": {"ids": {"type": "array", "items": {"type": "string"}}}}),
       [](doc::Modeler& m, const json& a) { return doc::woodJointPlacesJson(m.document(), a.value("ids", std::vector<std::string>())); }},
      {"set_wood_joint_places",
       "Change how single splices are cut; the others stay as the building's (set_wood_joints). ids: joint marks, or members (every splice in "
       "them); 'values' {key of wood_joints' sill_splice or beam_splice: figure in mm or words, null or \"\" = the building's again}, 'standards' {key: "
       "a row's id from wood_joints' standards}: it brings its own source; 'source': who decided or which paper, needed for the person's own values; "
       "building: true takes all of theirs away; drop_gone: true takes away the values of joints that are gone. Only what the person says: never a "
       "usual figure. The strength is not checked. One undo step, all or none. Returns what wood_joint_places returns for these ids.",
       SCHEMA({"type": "object", "properties": {"ids": {"type": "array", "items": {"type": "string"}}, "values": {"type": "object"}, "standards": {"type": "object"},
               "source": {"type": "string"}, "building": {"type": "boolean"}, "drop_gone": {"type": "boolean"}}}),
       [](doc::Modeler& m, const json& a) {
         doc::WoodJointPlacesEdit edit;
         edit.ids = a.value("ids", std::vector<std::string>());
         const json none = json::object();
         for (const auto& [key, v] : (a.contains("values") ? a.at("values") : none).items()) {
           if (!v.is_null() && !v.is_string() && !v.is_number()) throw std::runtime_error("「" + key + "」は数か言葉です");
           edit.values[key] = v.is_null() ? std::string() : v.is_string() ? v.get<std::string>() : v.dump();
         }
         for (const auto& [key, v] : (a.contains("standards") ? a.at("standards") : none).items()) {
           if (!v.is_string()) throw std::runtime_error("「" + key + "」は標準の行の id です");
           edit.rows[key] = v.get<std::string>();
         }
         if (a.contains("source")) edit.source = a.at("source").get<std::string>();
         edit.building = a.value("building", false), edit.dropGone = a.value("drop_gone", false);
         must(doc::setWoodJointPlaces(m, edit));
         return doc::woodJointPlacesJson(m.document(), edit.ids);
       }},
      {"set_beam_holes",
       "Give the rule for holes through the beams: size, height, ends, spacing, forbidden, strengthening and source (who or which paper says so; "
       "needed when anything else is given). One line, 100 characters each; keys not given stay, \"\" clears one. Only the person's (the structural "
       "designer's, the maker's) figures: never write a usual one. One undo step. Returns what beam_holes returns.",
       SCHEMA({"type": "object", "properties": {"size": {"type": "string"}, "height": {"type": "string"}, "ends": {"type": "string"},
               "spacing": {"type": "string"}, "forbidden": {"type": "string"}, "strengthening": {"type": "string"}, "source": {"type": "string"}}}),
       [](doc::Modeler& m, const json& a) {
         const doc::BeamHoles before = doc::beamHolesOf(m.document());
         doc::BeamHoles now = before;
         for (const doc::BeamHoleField& f : doc::beamHoleFields())
           if (a.contains(f.key)) now.*(f.of) = text(a, f.key);
         if (!(now == before)) must(doc::setBeamHoles(m, now));
         return beamHolesJson(m.document());
       }},
