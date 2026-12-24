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
       "count changed is the person's, no longer 目安). 'rooms': [{room, rows}] does several rooms in one call and one undo step.",
       SCHEMA({"type": "object", "properties": {"room": {"type": "string"}, "rows": {"type": "array", "items": {"type": "object"}},
               "rooms": {"type": "array", "items": {"type": "object"}}}}),
       [](doc::Modeler& m, const json& a) {
         if (!a.contains("rooms")) return applyRoomDevicesOne(m, a);
         return json{{"rooms", eachItem(m, a, "rooms", "Place room devices", applyRoomDevicesOne)}};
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
