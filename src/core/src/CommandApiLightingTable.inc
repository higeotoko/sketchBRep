      // Lane light1 (docs/lanes/light1.md): included in CommandApi.cpp's command table.
      {"place_device_row",
       "Lane light1: several lights, switches or outlets in a row, ONE undo step: 'kind' (place_device's light kinds), "
       "'from' and 'to' [x, y, z] (the ends; z any height of the storey), 'count' (both ends taken, evenly between), and "
       "'height' (above the floor; else the usual one, 目安), 'ports' (口数 of each outlet), 'earth', 'weatherproof', "
       "'product', 'note'. Each is put on the ceiling, or on the wall nearest it clear of doors and windows. Returns ids.",
       SCHEMA({"type": "object", "properties": {"kind": {"type": "string"},
               "from": {"type": "array", "items": {"type": "number"}}, "to": {"type": "array", "items": {"type": "number"}},
               "count": {"type": "integer", "minimum": 1, "maximum": 100}, "height": {"type": "number"}, "ports": {"type": "integer"},
               "earth": {"type": "boolean"}, "weatherproof": {"type": "boolean"}, "product": {"type": "string"}, "note": {"type": "string"}},
               "required": ["kind", "from", "to", "count"]}),
       [](doc::Modeler& m, const json& a) {
         json each = a;
         for (const char* k : {"from", "to", "count", "height", "ports"}) each.erase(k);
         if (a.contains("ports")) each["count"] = a.at("ports");
         const std::string kind = text(a, "kind");
         const doc::LightModel model = doc::lightModel(m.document());
         const auto fits = must(doc::fitLightRow(model, kind, lightPick(model, point(a, "from")), lightPick(model, point(a, "to")),
                                                 a.at("count").get<int>(), lightHeight(a)));
         const int openBefore = m.history().groupDepth();
         m.history().beginGroup("Place device row");
         try {
           json ids = json::array();
           for (const doc::LightFit& fit : fits) {
             doc::LightDeviceInput in = lightInput(each);
             in.kind = kind;
             in.position = fit.position;
             in.front = fit.front;
             in.guide = !a.contains("height") && doc::lightDeviceKind(kind)->place == "wall";
             ids.push_back(must(doc::placeLightDevice(m, in)));
           }
           m.history().endGroup();
           return json{{"ids", ids}, {"count", ids.size()}};
         } catch (...) {
           m.history().abortTo(openBefore);
           throw;
         }
       }},
      {"room_device_proposal",
       "Read only (lane light1): the usual lights, switches, outlets and air conditioner of a room ('room': its id, or its "
       "name when only one has it, or its storey and name 「2FL トイレ」), by its kind and size, for the person to accept, change or leave. Nothing is placed. "
       "Each row: key, on (offered ticked), kind, purpose, position, front, height (above the floor), count, earth, 'basis' "
       "(目安 and where it comes from: habits, never a rule) and, for a light, the rows of the switches that work it. Show "
       "the person the rows with their basis; apply_room_devices places them.",
       SCHEMA({"type": "object", "properties": {"room": {"type": "string"}}, "required": ["room"]}),
       [](doc::Modeler& m, const json& a) {
         return roomProposalJson(must(doc::proposeRoomDevices(m.document(), lightRoomId(m, text(a, "room")))));
       }},
      {"apply_room_devices",
       "Lane light1: room_device_proposal's rows that are 'on' placed, the lights joined to their switches: ONE undo step. "
       "'room' (id or name) and optional 'rows' [{key, on, height, count, position}]: the changes to the rows (a height or a "
       "count changed is the person's, no longer 目安). 'rooms': [{room, rows}] does several rooms in one call and one undo step. "
       "'all': true: every room of the house that has something offered (house_device_proposal). What is placed is marked 案 "
       "(proposed: true; the sheets say 「（案）」 and how many) until a person has looked: give 'confirmed': true only for rows "
       "the person has seen and said yes to, or use confirm_devices afterwards. Never confirm for the person.",
       SCHEMA({"type": "object", "properties": {"room": {"type": "string"}, "rows": {"type": "array", "items": {"type": "object"}},
               "rooms": {"type": "array", "items": {"type": "object"}}, "all": {"type": "boolean"}, "confirmed": {"type": "boolean"}}}),
       [](doc::Modeler& m, const json& a) {
         if (a.value("all", false)) {
           if (a.contains("room") || a.contains("rooms")) throw ApiError("'all' goes without 'room' and 'rooms'");
           if (a.value("confirmed", false)) throw ApiError("家の全部の案は、置いてから人が確かめます（confirm_devices）");
           std::vector<doc::ObjectId> rooms;
           for (const auto& p : doc::proposeHouseDevices(m.document())) rooms.push_back(p.room);
           const auto ids = must(doc::applyHouseDevices(m, rooms));
           return json{{"rooms", rooms}, {"ids", ids}, {"count", ids.size()}, {"proposed", true}};
         }
         if (!a.contains("rooms")) return applyRoomDevicesOne(m, a);
         return json{{"rooms", eachItem(m, a, "rooms", "Place room devices", applyRoomDevicesOne)}};
       }},
      {"house_device_proposal",
       "Read only (lane refcompare4): room_device_proposal for every room of the house that has something to offer (a house "
       "without lights and outlets has no 電灯・コンセント図). Nothing is placed. 'rooms': [{room, rows, notes}]. Show it to the "
       "person; apply_room_devices {all: true} (or {rooms: [...]}) places them marked 案, confirm_devices takes the mark off.",
       SCHEMA({"type": "object", "properties": {}}),
       [](doc::Modeler& m, const json&) {
         json rooms = json::array();
         for (const auto& p : doc::proposeHouseDevices(m.document())) rooms.push_back(roomProposalJson(p));
         return json{{"rooms", rooms}, {"already_proposed", doc::proposedLightDevices(m.document())}};
       }},
      {"confirm_devices",
       "Lane refcompare4: a person has looked at these lights, switches, outlets or air conditioners put from a proposal: the "
       "mark 案 taken off, one undo step. 'ids' [device ids], 'rooms' [id or name] or 'all': true. Only when the person says "
       "so, never on your own judgement. A height that is still the usual one stays 目安.",
       SCHEMA({"type": "object", "properties": {"ids": {"type": "array", "items": {"type": "string"}},
               "rooms": {"type": "array", "items": {"type": "string"}}, "all": {"type": "boolean"}}}),
       [](doc::Modeler& m, const json& a) {
         std::vector<doc::ObjectId> ids;
         if (a.contains("ids"))
           for (const json& id : a.at("ids")) ids.push_back(id.get<std::string>());
         std::set<doc::ObjectId> rooms;
         if (a.contains("rooms"))
           for (const json& r : a.at("rooms")) rooms.insert(lightRoomId(m, r.get<std::string>()));
         const bool all = a.value("all", false);
         if (ids.empty() && rooms.empty() && !all) throw ApiError("'ids', 'rooms' or 'all': true");
         const doc::LightModel model = doc::lightModel(m.document());
         for (const doc::LightDevice& d : doc::lightDevicesIn(m.document())) {
           const doc::LightRoom* room = model.roomOf(d);
           if (all || (room && rooms.count(room->id))) ids.push_back(d.id);
         }
         const int n = must(doc::confirmLightDevices(m, ids));
         return json{{"confirmed", n}, {"still_proposed", doc::proposedLightDevices(m.document())}};
       }},
      {"set_light_switches",
       "Lane light1: which switches work which lights: 'lights' [ids] and 'switches' [ids] (instead of the ones they had; [] "
       "none), or 'items' [{lights, switches}] for many in one undo step. The 電灯・コンセント図 writes the same letter "
       "(イ・ロ・ハ…) by the lights and their switches. Two switches for one light are switch_3way ones.",
       SCHEMA({"type": "object", "properties": {"lights": {"type": "array", "items": {"type": "string"}},
               "switches": {"type": "array", "items": {"type": "string"}}, "items": {"type": "array", "items": {"type": "object"}}}}),
       [](doc::Modeler& m, const json& a) {
         if (!a.contains("items")) return setLightSwitchesOne(m, a);
         return json{{"items", eachItem(m, a, "items", "Light switches", setLightSwitchesOne)}};
       }},
