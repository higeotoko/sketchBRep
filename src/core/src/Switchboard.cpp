// Lane refcompare5 (docs/lanes/refcompare5.md): the circuits of the 分電盤 (Switchboard.h).
#include "sbr/doc/Switchboard.h"

#include <algorithm>
#include <cctype>
#include <set>

#include "sbr/doc/Document.h"
#include "sbr/doc/Modeler.h"

namespace sbr::doc {

const char* const kSwitchboardTitle = "分電盤の回路表";
const char* const kCircuitProposalBasis =
    "目安：アプリの分け方（用途のある専用コンセントは 1 つずつ、照明は階ごと、ほかのコンセントは階ごとに 8 か所まで）。法令・規格の値ではないので、"
    "容量と分け方は電気工事をする人が決める";

namespace {
constexpr std::size_t kOutletsTogether = 8;  // the application's own number

int numberOf(const std::string& name) {
  return !name.empty() && name.size() < 4 && std::all_of(name.begin(), name.end(), [](unsigned char c) { return std::isdigit(c); }) ? std::atoi(name.c_str()) : 0;
}
bool before(const std::string& a, const std::string& b) {
  const int x = numberOf(a), y = numberOf(b);
  if ((x > 0) != (y > 0)) return x > 0;
  return x > 0 && x != y ? x < y : a < b;
}
bool oneLine(const std::string& t, std::size_t most) { return t.size() <= most && t.find_first_of("\r\n") == std::string::npos; }
}  // namespace

bool takesCircuit(const LightDevice& d) {
  const LightDeviceKind* k = lightDeviceKind(d.kind);
  return k && (k->group == "light" || isPowerOutlet(d.kind) || d.kind == "intercom_main");
}

std::string circuitMark(const std::string& name) {
  static const char* const rings[] = {"①", "②", "③", "④", "⑤", "⑥", "⑦", "⑧", "⑨", "⑩", "⑪", "⑫", "⑬", "⑭", "⑮", "⑯", "⑰", "⑱", "⑲", "⑳"};
  const int n = numberOf(name);
  return n >= 1 && n <= 20 ? rings[n - 1] : "（" + name + "）";
}

SwitchboardInfo switchboardOf(const Document& document) {
  SwitchboardInfo out;
  out.given = plumbingOf(document).board;
  const LightModel model = lightModel(document);
  const auto rowOf = [&](const std::string& name) -> CircuitRow& {
    for (CircuitRow& r : out.rows)
      if (r.circuit.name == name) return r;
    out.rows.push_back({});
    out.rows.back().circuit.name = name;
    return out.rows.back();
  };
  for (const SwitchboardCircuit& c : out.given.circuits) rowOf(c.name).circuit = c;
  auto devices = lightDevicesIn(document);
  std::stable_sort(devices.begin(), devices.end(), [&](const LightDevice& a, const LightDevice& b) { return model.storeyOf(a) < model.storeyOf(b); });
  for (LightDevice& d : devices) {
    if (!takesCircuit(d)) continue;
    if (d.circuit.empty()) {
      out.without.push_back(std::move(d));
      continue;
    }
    CircuitRow& r = rowOf(d.circuit);
    const LightRoom* room = model.roomOf(d);
    const int s = model.storeyOf(d);
    const std::string where = (s < 0 ? std::string() : model.storeys[static_cast<std::size_t>(s)].first + " ") + (room ? room->name : std::string("屋外"));
    if (std::find(r.rooms.begin(), r.rooms.end(), where) == r.rooms.end()) r.rooms.push_back(where);
    r.devices.push_back(std::move(d));
  }
  std::stable_sort(out.rows.begin(), out.rows.end(), [](const CircuitRow& a, const CircuitRow& b) { return before(a.circuit.name, b.circuit.name); });
  for (CircuitRow& r : out.rows) {
    int lights = 0, outlets = 0, others = 0;
    for (const LightDevice& d : r.devices) ++(lightDeviceKind(d.kind)->group == "light" ? lights : isPowerOutlet(d.kind) ? outlets : others);
    for (const auto& [n, word] : {std::pair{lights, "照明 "}, std::pair{outlets, "コンセント "}, std::pair{others, "インターホン "}})
      if (n > 0) r.what += (r.what.empty() ? "" : "・") + std::string(word) + std::to_string(n);
  }
  return out;
}

Status changeSwitchboard(Modeler& modeler, const std::vector<CircuitChange>& changes, const std::optional<std::string>& main,
                         const std::optional<std::string>& spare, const std::vector<ObjectId>& off) {
  if (changes.empty() && !main && !spare && off.empty()) return Status::failure("変える物がありません");
  PlumbingData data = plumbingOf(modeler.document());
  Switchboard& board = data.board;
  if (main) board.main = *main;
  if (spare) board.spare = *spare;
  std::map<ObjectId, std::string> now;
  for (const LightDevice& d : lightDevicesIn(modeler.document()))
    if (takesCircuit(d)) now[d.id] = d.circuit;
  std::map<ObjectId, std::string> to;
  for (const ObjectId& id : off) {
    if (!now.count(id)) return Status::failure("回路に入れる器具（照明・コンセント・インターホン親機）ではありません: " + id);
    to[id] = "";
  }
  for (const CircuitChange& c : changes) {
    if (c.name.empty()) return Status::failure("回路の番号がありません");
    if (!oneLine(c.name, 12)) return Status::failure("回路の番号は短く書きます（例：1、A1）");
    auto it = std::find_if(board.circuits.begin(), board.circuits.end(), [&](const SwitchboardCircuit& b) { return b.name == c.name; });
    if (c.remove) {
      const bool used = std::any_of(now.begin(), now.end(), [&](const auto& d) { return d.second == c.name; });
      if (it == board.circuits.end() && !used) return Status::failure("回路「" + c.name + "」はありません");
      if (it != board.circuits.end()) board.circuits.erase(it);
      for (const auto& [id, circuit] : now)
        if (circuit == c.name) to[id] = "";
      continue;
    }
    if (it == board.circuits.end()) it = board.circuits.insert(board.circuits.end(), SwitchboardCircuit{c.name, {}, {}, {}, {}, false});
    if (c.use) it->use = *c.use;
    if (c.voltage) it->voltage = *c.voltage;
    if (c.breaker) it->breaker = *c.breaker;
    if (c.note) it->note = *c.note;
    if (c.proposed) it->proposed = *c.proposed;
    for (const ObjectId& id : c.add) {
      if (!now.count(id)) return Status::failure("回路に入れる器具（照明・コンセント・インターホン親機）ではありません: " + id);
      to[id] = c.name;
    }
  }
  std::map<std::string, std::vector<ObjectId>> byCircuit;
  for (const auto& [id, name] : to)
    if (now.at(id) != name) byCircuit[name].push_back(id);
  const auto kept = normalizePlumbing(plumbingToJson(data));
  if (!kept) return Status::failure(kept.error());
  modeler.history().beginGroup("Switchboard circuits");
  Status ok = kept.value() == modeler.document().settings().plumbing ? Status::success() : modeler.setPlumbing(kept.value(), "Switchboard");
  for (const auto& [name, ids] : byCircuit)
    if (ok) ok = modeler.setAttribute(ids, "device_circuit", name);
  if (!ok) {
    modeler.history().abortGroup();
    return ok;
  }
  modeler.history().endGroup();
  return Status::success();
}

std::vector<CircuitChange> proposeCircuits(const Document& document) {
  const SwitchboardInfo info = switchboardOf(document);
  const LightModel model = lightModel(document);
  std::set<std::string> taken;
  for (const CircuitRow& r : info.rows) taken.insert(r.circuit.name);
  int next = 1;
  std::vector<CircuitChange> out;
  const auto open = [&](const std::string& use) -> CircuitChange& {
    while (taken.count(std::to_string(next))) ++next;
    CircuitChange c;
    c.name = std::to_string(next++);
    c.use = use;
    c.proposed = true;
    out.push_back(std::move(c));
    return out.back();
  };
  const auto storey = [&](const LightDevice& d) {
    const int s = model.storeyOf(d);
    return s < 0 ? std::string() : model.storeys[static_cast<std::size_t>(s)].first + " ";
  };
  // The rooms one after another, so that a circuit's outlets are near one another.
  std::vector<LightDevice> left = info.without;
  std::stable_sort(left.begin(), left.end(), [&](const LightDevice& a, const LightDevice& b) {
    const LightRoom *p = model.roomOf(a), *q = model.roomOf(b);
    if (model.storeyOf(a) != model.storeyOf(b)) return model.storeyOf(a) < model.storeyOf(b);
    return (p ? p - model.rooms.data() : 1 << 20) < (q ? q - model.rooms.data() : 1 << 20);
  });
  std::vector<std::pair<std::string, std::vector<ObjectId>>> lights, outlets;  // by storey
  std::vector<LightDevice> alone;
  const auto of = [](auto& list, const std::string& key) -> std::vector<ObjectId>& {
    for (auto& [name, ids] : list)
      if (name == key) return ids;
    list.push_back({key, {}});
    return list.back().second;
  };
  for (const LightDevice& d : left) {
    if (lightDeviceKind(d.kind)->group == "light") of(lights, storey(d)).push_back(d.id);
    else if (isPowerOutlet(d.kind) && dedicatedOutletUse(d.use)) alone.push_back(d);
    else of(outlets, storey(d)).push_back(d.id);
  }
  for (const auto& [name, ids] : lights) open(name + "照明").add = ids;
  for (const auto& [name, ids] : outlets)
    for (std::size_t i = 0; i < ids.size(); i += kOutletsTogether)
      open(name + "コンセント").add.assign(ids.begin() + static_cast<std::ptrdiff_t>(i), ids.begin() + static_cast<std::ptrdiff_t>(std::min(ids.size(), i + kOutletsTogether)));
  for (const LightDevice& d : alone) {
    const LightRoom* room = model.roomOf(d);
    open((room ? room->name + " " : std::string()) + d.use).add = {d.id};
  }
  return out;
}

Result<int> confirmCircuits(Modeler& modeler, const std::vector<std::string>& names) {
  std::vector<CircuitChange> changes;
  for (const SwitchboardCircuit& c : plumbingOf(modeler.document()).board.circuits)
    if (c.proposed && (names.empty() || std::find(names.begin(), names.end(), c.name) != names.end())) {
      CircuitChange change;
      change.name = c.name;
      change.proposed = false;
      changes.push_back(std::move(change));
    }
  if (changes.empty()) return Result<int>::failure("案の印の付いた回路がありません");
  if (const Status ok = changeSwitchboard(modeler, changes); !ok) return Result<int>::failure(ok.message());
  return static_cast<int>(changes.size());
}

draw::Table switchboardTable(const Document& document) {
  draw::Table t;
  t.title = kSwitchboardTitle;
  t.headers = {"回路", "用途", "つながる器具", "階・室", "電圧", "ブレーカー", "備考"};
  const SwitchboardInfo info = switchboardOf(document);
  if (info.rows.empty()) return t;
  const auto given = [](const std::string& s) { return s.empty() ? std::string("未入力") : s; };
  int proposed = 0;
  for (const CircuitRow& r : info.rows) {
    std::string where;
    for (const std::string& w : r.rooms) where += (where.empty() ? "" : "、") + w;
    proposed += r.circuit.proposed;
    t.rows.push_back({circuitMark(r.circuit.name) + (r.circuit.proposed ? "（案）" : ""), given(r.circuit.use), r.what.empty() ? "―" : r.what, where.empty() ? "―" : where,
                      given(r.circuit.voltage), given(r.circuit.breaker), r.circuit.note.empty() ? "―" : r.circuit.note});
  }
  const ElectricalService service = plumbingOf(document).electrical;
  t.notes.push_back("電源：" + given(service.supply) + "　主幹：" + given(info.given.main) + "　予備回路：" + given(info.given.spare));
  if (proposed > 0) t.notes.push_back("【案】" + std::to_string(proposed) + " 回路は、器具の用途と階から分けた案のままで、人がまだ確かめていない。" + kCircuitProposalBasis + "。");
  if (!info.without.empty()) t.notes.push_back("未入力：回路の決まっていない照明・コンセントなど " + std::to_string(info.without.size()) + " 個。");
  t.notes.push_back("電圧・ブレーカーは人が入れた値のまま。負荷・容量・分け方の適否は見ていない。番号は電灯・コンセント図の丸の中の番号。");
  return t;
}

}  // namespace sbr::doc
