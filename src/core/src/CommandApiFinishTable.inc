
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
