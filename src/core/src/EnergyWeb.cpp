// docs/lanes/energy4.md (A3-2 段3): the envelope's XML for the national web program and its API's answer. See EnergyWeb.h.
#include "sbr/doc/EnergyWeb.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <map>
#include <set>
#include <nlohmann/json.hpp>

#include "sbr/doc/EnvelopeInputs.h"
#include "sbr/doc/Modeler.h"

namespace sbr::doc {

using json = nlohmann::json;

namespace {

std::string fixed(double v, int decimals) {
  char buffer[64];
  std::snprintf(buffer, sizeof buffer, "%.*f", decimals, v);
  std::string s = buffer;
  if (s == "-0" || s.rfind("-0.", 0) == 0) {  // no "-0.000"
    bool zero = true;
    for (char c : s)
      if (c >= '1' && c <= '9') zero = false;
    if (zero) s.erase(0, 1);
  }
  return s;
}

std::string escape(const std::string& s) {
  std::string out;
  for (char c : s) {
    switch (c) {
      case '&': out += "&amp;"; break;
      case '<': out += "&lt;"; break;
      case '>': out += "&gt;"; break;
      case '"': out += "&quot;"; break;
      case '\'': out += "&apos;"; break;
      default: out += c;
    }
  }
  return out;
}

std::string unescape(const std::string& s) {
  std::string out;
  for (std::size_t i = 0; i < s.size(); ++i) {
    if (s[i] != '&') {
      out += s[i];
      continue;
    }
    const std::size_t end = s.find(';', i);
    if (end == std::string::npos) {
      out += s[i];
      continue;
    }
    const std::string name = s.substr(i + 1, end - i - 1);
    if (name == "amp") out += '&';
    else if (name == "lt") out += '<';
    else if (name == "gt") out += '>';
    else if (name == "quot") out += '"';
    else if (name == "apos") out += '\'';
    else out += s.substr(i, end - i + 1);
    i = end;
  }
  return out;
}

std::string fnv(const std::string& s) {
  std::uint64_t h = 1469598103934665603ULL;
  for (unsigned char c : s) {
    h ^= c;
    h *= 1099511628211ULL;
  }
  char buffer[17];
  std::snprintf(buffer, sizeof buffer, "%016llx", static_cast<unsigned long long>(h));
  return buffer;
}

// 外皮の XML 仕様書 Ver.3.11.0 (docs/research/energy_web_inputs.md §4): Direction.
std::string xmlDirection(const std::string& d) {
  if (d == "top") return "Top";
  if (d == "bottom") return "Bottom";
  return d;  // N NE E SE S SW W NW
}
std::string xmlAdjacent(const std::string& code) {
  for (const auto& c : envelopeAdjacentChoices())
    if (code == c.code) return c.xml;
  return {};
}
std::string xmlType(const std::string& part) {
  if (part == "roof") return "Roof";
  if (part == "ceiling") return "Ceiling";
  if (part == "floor") return "Floor";
  return "ExternalWall";  // wall, foundation_wall
}
// 工法・断熱の位置 → ConstructionMethod / InsulationPlace (§8 of the research; 面積比率法 = Method "Simple").
bool simpleMethod(const std::string& method, std::string& construction, std::string& place) {
  static const std::map<std::string, std::pair<const char*, const char*>> table = {
      {"pillar", {"FrameWall", "PillarInterval"}},
      {"beam", {"", "RoofBeamInterval"}},
      {"rafter", {"", "RafterInterval"}},
      {"floor_beam_joist", {"FrameFloorBeam", "FloorJoistInterval"}},
      {"sleeper_joist", {"FrameSleeper", "FloorJoistInterval"}},
      {"sleeper_between", {"FrameSleeper", "FloorBeamInterval"}},
      {"rigid", {"FrameRigidFloor", ""}},  // 剛床: InsulationPlace is optional
      {"flush_joist", {"FrameSameLevel", "FloorJoistInterval"}}};
  const auto it = table.find(method);
  if (it == table.end()) return false;
  construction = it->second.first;
  place = it->second.second;
  return true;
}
std::string sashSpec(const std::string& frame) {
  if (frame == "wood_resin") return "WoodenOrResin";
  if (frame == "composite") return "Mix";
  if (frame == "metal") return "Metallic";
  return {};
}

std::string attribute(const char* name, const std::string& value) { return std::string(" ") + name + "=\"" + escape(value) + "\""; }

bool isRegionWords(const std::string& m) { return m.find("地域の区分") != std::string::npos; }

std::string rowWhere(const EnvelopePart& p) {
  std::string where = p.level;
  if (!p.direction.empty()) where += (where.empty() ? "" : "・") + envelopeDirectionLabel(p.direction);
  return where;
}

// The XML of one part; its preview words and what is missing go on `row`.
std::string partXml(const EnvelopeHeatRow& r, EnergyWebRow& row, std::set<std::string>& notes) {
  const EnvelopePart& p = r.part;
  const bool outside = p.adjacent == "outside";
  const bool sunny = outside && p.direction != "bottom";  // γ, FrameRef, FcMethod are asked for these
  const std::string adjacent = xmlAdjacent(p.adjacent);
  if (adjacent.empty()) row.missing.push_back("隣接空間が無い（表の「この行を入れる…」）");
  if (outside && p.direction.empty()) row.missing.push_back("方位が無い（敷地の北を入れる）");
  for (const std::string& m : r.heatMissing)
    if (!isRegionWords(m)) row.missing.push_back(m);
  const std::string where = outside && !p.direction.empty() ? attribute("Direction", xmlDirection(p.direction)) : std::string();

  if (p.part == "earth_floor") {
    row.element = "Foundation";
    if (!row.missing.empty() || r.psi < 0) {
      if (row.missing.empty()) row.missing.push_back("土間床等の外周部の Ψ が出ていない");
      return {};
    }
    row.values = "外周 " + fixed(p.perimeterM, 2) + " m・Ψ " + fixed(r.psi, 2) + "・面積 " + fixed(p.areaM2, 2) + " m²";
    return "  <Foundation" + attribute("Name", row.name) + attribute("Adjacent", adjacent.empty() ? "Outside" : adjacent) +
           attribute("Area", fixed(p.areaM2, 2)) + attribute("OuterLength", fixed(p.perimeterM, 2)) +
           attribute("PsiF", fixed(r.psi, 2)) + "/>\n";
  }

  if (p.part == "door") {
    row.element = "Door";
    if (row.missing.empty() && r.u < 0) row.missing.push_back("熱貫流率 U が無い（建具の性能）");
    if (!row.missing.empty()) return {};
    row.values = "U " + fixed(p.uValue, 2) + "・面積 " + fixed(p.areaM2, 2) + " m²";
    std::string partAttrs = attribute("Area", fixed(p.areaM2, 2)) + attribute("UValue", fixed(p.uValue, 3));
    if (sunny) partAttrs += attribute("HasShade", "No");
    partAttrs += attribute("Attachment", "No");
    return "  <Door" + attribute("Name", row.name) + attribute("Adjacent", adjacent) + where + ">\n    <DoorPart" + partAttrs +
           "/>\n  </Door>\n";
  }

  if (p.part == "window") {
    row.element = "Window";
    const std::string sash = sashSpec(p.frame);
    if (sash.empty()) row.missing.push_back("枠の種類が無い（XML の建具仕様に要る。表の「この行を入れる…」）");
    const bool byWindow = p.solarGain >= 0, byGlass = !byWindow && p.glassSolarGain >= 0;
    if (sunny && !byWindow && !byGlass) row.missing.push_back("日射熱取得率 η が無い（建具の η か、ガラスの η）");
    if (row.missing.empty() && p.uValue < 0) row.missing.push_back("熱貫流率 U が無い（建具の性能）");
    if (!row.missing.empty()) return {};
    std::string a = attribute("IsSetWindow", "No") + attribute("Area", fixed(p.areaM2, 2)) + attribute("SashSpec", sash) +
                    attribute("UValue", fixed(p.uValue, 3));
    if (p.shading == "shoji") a += attribute("AttachmentForUValue", "Shoji");
    else if (!p.shading.empty())
      notes.insert("付属部材（外付けブラインド・その他）は XML に書いていない（3.11.0 の日射の付属部材はガラスの仕様の区分と組で入れる）");
    row.values = "U " + fixed(p.uValue, 2) + "・面積 " + fixed(p.areaM2, 2) + " m²";
    if (byWindow || byGlass) {
      const double eta = byWindow ? p.solarGain : p.glassSolarGain;
      a += attribute("SolarHeatGainCoefficientHeating", fixed(eta, 3)) + attribute("SolarHeatGainCoefficientCooling", fixed(eta, 3));
      row.values += std::string(byWindow ? "・η " : "・ガラスの η ") + fixed(eta, 2);
    }
    if (sunny) {
      a += attribute("FrameRef", byGlass ? "Yes" : "No");
      if (p.z >= 0 && p.y1 >= 0 && p.y2 > 0) {
        a += attribute("FcMethod", "Simple") + attribute("HasShade", "Yes") +
             attribute("WindowTopToEaveHeight", fixed(std::round(p.y1), 0)) +
             attribute("WindowHeight", fixed(std::round(p.y2), 0)) + attribute("EaveDepth", fixed(std::round(p.z), 0));
        row.values += "・ひさし y1 " + fixed(p.y1, 0) + "・y2 " + fixed(p.y2, 0) + "・z " + fixed(p.z, 0);
      } else if (p.shade == "none") {
        a += attribute("FcMethod", "Simple") + attribute("HasShade", "No");
        row.values += "・ひさしなし";
      } else {
        a += attribute("FcMethod", "No");
        row.values += "・ひさしは形から取れない（f は計算しない）";
      }
    }
    if (p.shading == "shoji") row.values += "・和障子";
    return "  <Window" + attribute("Name", row.name) + attribute("Adjacent", adjacent) + where + ">\n    <WindowPart" + a +
           "/>\n  </Window>\n";
  }

  // roof / ceiling / wall / floor / foundation_wall
  row.element = "Wall";
  if (!row.missing.empty()) return {};
  std::string a = attribute("Name", row.name) + attribute("Adjacent", adjacent) + where + attribute("Area", fixed(p.areaM2, 2));
  if (sunny) a += attribute("GammaH", "1.000") + attribute("GammaC", "1.000");
  std::string construction, place;
  double lambda = p.conductivity;
  if (lambda <= 0 && p.resistance > 0 && p.thickness > 0) lambda = p.thickness / 1000.0 / p.resistance;
  if (p.part != "foundation_wall" && simpleMethod(p.method, construction, place) && p.thickness > 0 && lambda > 0) {
    // 面積比率法 (Simple): the program works out U from the layers. 外気側の種別 (Outside): No over a ventilated layer, an
    // attic (天井) or the space under a floor; Yes otherwise.
    const bool outsideAir = (p.part == "wall" || p.part == "roof") ? (outside && !p.ventilated) : (p.part == "floor" && outside);
    a += attribute("Method", "Simple") + attribute("Type", xmlType(p.part)) + attribute("Outside", outsideAir ? "Yes" : "No");
    if (!construction.empty()) a += attribute("ConstructionMethod", construction);
    if (!place.empty()) a += attribute("InsulationPlace", place);
    const std::string thickness = fixed(p.thickness / 1000.0, 4);
    std::string info = p.material;
    if (p.conductivity <= 0) info += "（R " + fixed(p.resistance, 2) + " と厚さから）";
    row.values = "面積比率法・断熱 " + fixed(p.thickness, 0) + " mm λ " + fixed(lambda, 3) + "・軸組の木材 " + fixed(p.thickness, 0) +
                 " mm・面積 " + fixed(p.areaM2, 2) + " m²";
    notes.insert("面積比率法の行は断熱材の層と、軸組部分（熱橋部）は断熱材と同じ厚さの天然木材の層だけを書いた（参考計算と同じ仮定）。"
                 "せっこうボード・面材などほかの層は書いていない");
    return "  <Wall" + a + ">\n    <GeneralPart><SolidLayer" + attribute("Thickness", thickness) +
           attribute("LambdaValue", fixed(lambda, 3)) + (info.empty() ? std::string() : attribute("MaterialInfo", info)) +
           "/></GeneralPart>\n    <HeatBridge><SolidLayer" + attribute("Thickness", thickness) + attribute("Material", "Wood") +
           "/></HeatBridge>\n  </Wall>\n";
  }
  if (r.u >= 0) {
    // 外張断熱・基礎壁・その他: U given directly (the reference calculation's), said in the preview and the notes.
    row.direct = true;
    a += attribute("Method", "Direct") + attribute("Type", xmlType(p.part)) + attribute("UValue", fixed(r.u, 3)) +
         attribute("UValueInfo", "SketchBRep 参考計算：" + r.uShort);
    row.values = "U を直接 " + fixed(r.u, 3) + "（参考計算：" + r.uShort + "）・面積 " + fixed(p.areaM2, 2) + " m²";
    notes.insert("U を直接入れた行（外張断熱・基礎壁など）は、参考計算の U をそのまま送る（Web プログラムは計算し直さない）");
    return "  <Wall" + a + "/>\n";
  }
  row.missing.push_back(p.method == "other" ? "工法が「その他」で U が出ていない（詳細計算の U を入れる）"
                                            : "断熱材の厚さと熱伝導率 λ が無い（R だけでは XML に書けない）");
  return {};
}

std::optional<double> number(const std::map<std::string, std::string>& attrs, const char* key) {
  const auto it = attrs.find(key);
  if (it == attrs.end() || it->second.empty()) return std::nullopt;
  char* end = nullptr;
  const double v = std::strtod(it->second.c_str(), &end);
  if (end == it->second.c_str()) return std::nullopt;
  return v;
}

// The attributes of the first element `tag` at or after `from` (a plain reading: name="value" pairs).
std::map<std::string, std::string> attributesOf(const std::string& xml, const std::string& tag, std::size_t& from) {
  std::map<std::string, std::string> out;
  std::size_t at = from;
  for (;;) {
    at = xml.find("<" + tag, at);
    if (at == std::string::npos) {
      from = std::string::npos;
      return out;
    }
    const char next = at + 1 + tag.size() < xml.size() ? xml[at + 1 + tag.size()] : '>';
    if (next == ' ' || next == '>' || next == '/' || next == '\n' || next == '\r' || next == '\t') break;
    at += 1;
  }
  const std::size_t end = xml.find('>', at);
  if (end == std::string::npos) {
    from = std::string::npos;
    return out;
  }
  std::size_t i = at + 1 + tag.size();
  while (i < end) {
    while (i < end && (xml[i] == ' ' || xml[i] == '\n' || xml[i] == '\r' || xml[i] == '\t' || xml[i] == '/')) ++i;
    const std::size_t eq = xml.find('=', i);
    if (eq == std::string::npos || eq >= end) break;
    std::string name = xml.substr(i, eq - i);
    while (!name.empty() && name.back() == ' ') name.pop_back();
    std::size_t q = eq + 1;
    while (q < end && xml[q] == ' ') ++q;
    if (q >= end || (xml[q] != '"' && xml[q] != '\'')) break;
    const char quote = xml[q];
    const std::size_t close = xml.find(quote, q + 1);
    if (close == std::string::npos || close > end) break;
    out[name] = unescape(xml.substr(q + 1, close - q - 1));
    i = close + 1;
  }
  from = end + 1;
  return out;
}

// The words of the error elements (<Message>…</Message>) or the body's start, without the tags.
std::string errorWords(const std::string& body) {
  std::string words;
  for (std::size_t at = body.find("<Message>"); at != std::string::npos; at = body.find("<Message>", at + 1)) {
    const std::size_t end = body.find("</Message>", at);
    if (end == std::string::npos) break;
    words += (words.empty() ? "" : "\n") + unescape(body.substr(at + 9, end - at - 9));
  }
  if (!words.empty()) return words;
  std::string plain;
  bool inTag = false;
  for (char c : body) {
    if (c == '<') inTag = true;
    else if (c == '>') {
      inTag = false;
      plain += ' ';
    } else if (!inTag) plain += c;
  }
  std::string squeezed;
  for (char c : plain) {
    if ((c == ' ' || c == '\n' || c == '\r' || c == '\t') && (squeezed.empty() || squeezed.back() == ' ')) continue;
    squeezed += (c == '\n' || c == '\r' || c == '\t') ? ' ' : c;
  }
  if (squeezed.size() > 600) {
    std::size_t cut = 600;
    while (cut > 0 && (static_cast<unsigned char>(squeezed[cut]) & 0xC0) == 0x80) --cut;  // not inside a UTF-8 letter
    squeezed = squeezed.substr(0, cut) + "…";
  }
  return squeezed;
}

constexpr const char* kToTheFile =
    "Web プログラムで計算するには、「XML を書き出す…」でファイルに保存して残すか、時間をおいてもう一度送ってください。";

json optionalNumber(const std::optional<double>& v) { return v ? json(*v) : json(nullptr); }

}  // namespace

const char* energyWebCredit() {
  return "本サービスは、住宅・住戸の省エネルギー性能の判定プログラムAPI機能を使用しています。ただし、本サービスの内容は"
         "国立研究開発法人建築研究所又は国土技術政策総合研究所によって保証されたものではありません。";
}

const char* energyWebPrivacyNote() {
  return "「送る」で、外皮の部位の値（面積・方位・隣接空間・断熱材の厚さと熱伝導率・建具の U と η・ひさしの寸法・"
         "土間床等の外周と Ψ）と地域の区分が、国の研究機関（建築研究所）の API のサーバーへ送られます。物件名・住所・"
         "人の名前・室名は送りません。送った値の扱いは API の利用規約に書かれていません。自動では送りません（1 回ずつ）。";
}

int EnvelopeXml::written() const {
  int n = 0;
  for (const EnergyWebRow& r : rows)
    if (r.written()) ++n;
  return n;
}

EnvelopeXml envelopeXmlOf(const EnvelopePerformance& performance) {
  EnvelopeXml out;
  out.region = performance.region;
  std::vector<const EnvelopeHeatRow*> rows;
  for (const EnvelopeHeatRow& r : performance.rows) rows.push_back(&r);
  std::sort(rows.begin(), rows.end(), [](const EnvelopeHeatRow* a, const EnvelopeHeatRow* b) { return a->inputRow < b->inputRow; });
  std::set<std::string> notes;
  std::string elements;
  for (const EnvelopeHeatRow* r : rows) {
    const EnvelopePart& p = r->part;
    EnergyWebRow row;
    row.inputRow = r->inputRow;
    row.id = p.id;
    row.part = p.part;
    row.adjacent = p.adjacent;
    row.direction = p.direction;
    row.areaM2 = p.areaM2;
    char number[16];
    std::snprintf(number, sizeof number, "%02zu", r->inputRow + 1);
    const std::string where = rowWhere(p);
    // no room names: the table's row number, the part, the level and the direction
    row.name = std::string(number) + " " + envelopePartLabel(p.part) + (where.empty() ? std::string() : " " + where);
    elements += partXml(*r, row, notes);
    for (const std::string& m : row.missing)
      out.missing.push_back(envelopePartLabel(p.part) + " " + p.name + (where.empty() ? std::string() : "（" + where + "）") + "：" + m);
    out.rows.push_back(std::move(row));
  }
  if (out.region <= 0) out.missing.insert(out.missing.begin(), "敷地：地域の区分が無い（敷地 › 省エネの適用ルート・地域）");
  if (out.rows.empty()) out.missing.push_back("外皮の部位がまだ無い（外壁・床・天井・屋根）");
  out.notes.assign(notes.begin(), notes.end());
  out.notes.push_back("名前（Name）は外皮の入力表の行の番号・部位・階・方位だけ（室名は書かない）。物件名・所在地は書かない");
  out.notes.push_back(std::string("外皮の XML 仕様書 Ver.") + kEnergyWebVersion + " の形。外皮の Web プログラムの画面は Excel の入力シートだけを読む（XML は API で使う）");
  out.body = "<Envelope" + attribute("Version", "3") + (out.region > 0 ? attribute("Region", std::to_string(out.region)) : std::string()) +
             ">\n" + elements + "</Envelope>\n";
  out.file = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n" + out.body;
  out.hash = fnv(out.body);
  return out;
}

EnvelopeXml envelopeXml(const Document& document) { return envelopeXmlOf(envelopePerformance(document)); }

EnvelopeWebResult parseEnvelopeWebResult(int httpStatus, const std::string& body, const std::string& networkError) {
  EnvelopeWebResult out;
  out.httpStatus = httpStatus;
  if (!networkError.empty() || httpStatus == 0) {
    out.error = "国の Web プログラムに届きませんでした（" + (networkError.empty() ? std::string("答えが無い") : networkError) +
                "）。インターネットにつながっているかを確かめてください。" + kToTheFile;
    return out;
  }
  if (httpStatus != 200) {
    const std::string words = errorWords(body);
    out.error = "国の Web プログラムが受け付けませんでした（HTTP " + std::to_string(httpStatus) + "）" +
                (words.empty() ? std::string("。") : "：\n" + words + "\n") +
                (httpStatus >= 500 || httpStatus == 429 ? std::string("相手の側の都合（混んでいる・止まっている）かもしれません。")
                                                        : std::string("送った値の形が合っていないかもしれません。")) +
                kToTheFile;
    return out;
  }
  std::size_t from = 0;
  const auto root = attributesOf(body, "CalcResult", from);
  if (root.empty()) {
    const std::string words = errorWords(body);
    out.error = "国の Web プログラムの答えに計算結果（CalcResult）がありませんでした" +
                (words.empty() ? std::string("。") : "：\n" + words + "\n") + kToTheFile;
    return out;
  }
  out.ua = number(root, "UA");
  out.uaStandard = number(root, "UAStandard");
  out.etaAC = number(root, "EaterAC");
  out.etaACStandard = number(root, "EaterACStandard");
  out.etaAH = number(root, "EaterAH");
  out.totalArea = number(root, "TotalArea");
  for (std::size_t at = from; at != std::string::npos;) {
    const auto attrs = attributesOf(body, "ComponentResult", at);
    if (attrs.empty()) break;
    EnvelopeWebPart part;
    if (const auto it = attrs.find("Name"); it != attrs.end()) part.name = it->second;
    part.u = number(attrs, "U");
    part.psi = number(attrs, "Psi");
    out.parts.push_back(std::move(part));
  }
  if (!out.ua) {
    out.error = std::string("国の Web プログラムの答えに UA がありませんでした。") + kToTheFile;
    return out;
  }
  out.ok = true;
  return out;
}

std::vector<EnergyWebPartCompare> compareEnergyWebParts(const Document& document, const EnvelopeWebResult& result) {
  const EnvelopePerformance ref = envelopePerformance(document);
  const EnvelopeXml xml = envelopeXmlOf(ref);
  std::vector<EnergyWebPartCompare> out;
  for (const EnvelopeWebPart& part : result.parts) {
    EnergyWebPartCompare c;
    c.name = part.name;
    c.webU = part.u;
    c.webPsi = part.psi;
    for (const EnergyWebRow& row : xml.rows) {
      if (row.name != part.name) continue;
      c.matched = true;
      c.inputRow = row.inputRow;
      for (const EnvelopeHeatRow& r : ref.rows) {
        if (r.inputRow != row.inputRow) continue;
        if (r.u >= 0) c.refU = r.u;
        if (r.psi >= 0) c.refPsi = r.psi;
      }
    }
    out.push_back(std::move(c));
  }
  return out;
}

std::optional<EnergyWebRecord> energyWebRecord(const Document& document) {
  const json all = json::parse(document.settings().projectOutline, nullptr, false);
  if (!all.is_object() || !all.contains("energy_web") || !all.at("energy_web").is_object()) return std::nullopt;
  const json& j = all.at("energy_web");
  EnergyWebRecord r;
  r.sentAt = j.value("sent_at", std::string());
  r.url = j.value("url", std::string());
  r.version = j.value("version", std::string());
  r.hash = j.value("hash", std::string());
  r.rows = j.value("rows", 0);
  const auto get = [&](const char* key) -> std::optional<double> {
    if (j.contains(key) && j.at(key).is_number()) return j.at(key).get<double>();
    return std::nullopt;
  };
  r.ua = get("ua");
  r.uaStandard = get("ua_standard");
  r.etaAC = get("eta_ac");
  r.etaACStandard = get("eta_ac_standard");
  r.etaAH = get("eta_ah");
  r.totalArea = get("total_area");
  r.refUa = get("ref_ua");
  r.refEtaAC = get("ref_eta_ac");
  r.refEtaAH = get("ref_eta_ah");
  r.refAEnv = get("ref_a_env");
  return r;
}

std::string energyWebResultLine(const EnergyWebRecord& r) {
  std::string t = "外皮 UA " + (r.ua ? fixed(*r.ua, 2) : std::string("―"));
  if (r.uaStandard) t += "（基準 " + fixed(*r.uaStandard, 2) + "）";
  t += "・ηAC " + (r.etaAC ? fixed(*r.etaAC, 1) : std::string("―"));
  if (r.etaACStandard) t += "（基準 " + fixed(*r.etaACStandard, 1) + "）";
  if (r.etaAH) t += "・ηAH " + fixed(*r.etaAH, 1);
  t += "／Ver." + r.version + "／" + r.sentAt.substr(0, 16);
  for (char& c : t)
    if (c == 'T') c = ' ';
  return t;
}

Status recordEnvelopeWebResult(Modeler& modeler, const EnvelopeXml& xml, const EnvelopeWebResult& result,
                               const std::string& sentAt, const std::string& url) {
  if (!result.ok || !result.ua) return Status::failure("答えに UA が無いので残しません");
  const EnvelopePerformance ref = envelopePerformance(modeler.document());
  json j = {{"sent_at", sentAt}, {"url", url}, {"version", kEnergyWebVersion}, {"hash", xml.hash}, {"rows", xml.written()},
            {"ua", optionalNumber(result.ua)}, {"ua_standard", optionalNumber(result.uaStandard)},
            {"eta_ac", optionalNumber(result.etaAC)}, {"eta_ac_standard", optionalNumber(result.etaACStandard)},
            {"eta_ah", optionalNumber(result.etaAH)}, {"total_area", optionalNumber(result.totalArea)},
            {"ref_ua", optionalNumber(ref.ua.value)}, {"ref_eta_ac", optionalNumber(ref.etaAC.value)},
            {"ref_eta_ah", optionalNumber(ref.etaAH.value)}, {"ref_a_env", ref.aEnv}};
  for (auto it = j.begin(); it != j.end();)
    if (it->is_null()) it = j.erase(it);
    else ++it;
  EnergyWebRecord record;
  record.sentAt = sentAt;
  record.version = kEnergyWebVersion;
  record.ua = result.ua;
  record.uaStandard = result.uaStandard;
  record.etaAC = result.etaAC;
  record.etaACStandard = result.etaACStandard;
  record.etaAH = result.etaAH;
  return modeler.setEnergyWebRecord(j.dump(), energyWebResultLine(record));
}

std::vector<PermitCheck> energyWebChecks(const Document& document) {
  std::vector<PermitCheck> out;
  if (envelopeRoute(document) == "spec") return out;  // 仕様基準: no calculation (the stages do not change)
  const EnvelopeXml xml = envelopeXml(document);
  if (xml.rows.empty()) return out;
  const auto record = energyWebRecord(document);
  const auto outline = projectOutline(document);
  const auto report = outline.find("energy_report");
  std::string details;
  std::string state;
  bool attention = true;
  if (!record) {
    state = "未送信";
    details = "外皮の値を国の Web プログラム（Ver." + std::string(kEnergyWebVersion) + " の API）で計算します。" +
              (xml.complete() ? "送れます（部位 " + std::to_string(xml.written()) + " 行）。"
                              : "未入力 " + std::to_string(xml.missing.size()) + " 件があるので、まだ送れません（XML の書き出しはできます）。") +
              "\n「Web プログラムで計算する…」で、送る値と送り先を見てから送ります。XML のファイルにも書き出せます（AI の energy_web_info・"
              "send_envelope_xml・export_envelope_xml）。";
  } else {
    const bool current = record->hash == xml.hash;
    const bool exceeds = (record->ua && record->uaStandard && *record->ua > *record->uaStandard + 1e-9) ||
                         (record->etaAC && record->etaACStandard && *record->etaAC > *record->etaACStandard + 1e-9);
    state = !current ? "古い結果" : exceeds ? "要確認" : "結果あり";
    attention = !current || exceeds;
    details = "Web プログラム：" + energyWebResultLine(*record);
    const EnvelopePerformance ref = envelopePerformance(document);
    details += "\n参考計算（今）：UA " + (ref.ua.value ? fixed(*ref.ua.value, 2) : std::string("未評価")) + "・ηAC " +
               (ref.etaAC.value ? fixed(*ref.etaAC.value, 1) : std::string("未評価"));
    if (!current) details += "\n送った後にモデルが変わりました。送り直すか、XML を書き出してください。";
    if (exceeds) details += "\n基準値を超えています（Web プログラムの値）。";
  }
  details += report == outline.end() ? "\n正式な計算書（Web の結果 PDF・適判用 PDF）は人が出します。在りかは計画概要の「省エネ計算書（PDF）の在りか」に。"
                                     : "\n計算書の在りか：" + report->second;
  std::vector<ObjectId> targets;
  for (const EnergyWebRow& r : xml.rows)
    if (!r.written() && !r.id.empty() && std::find(targets.begin(), targets.end(), r.id) == targets.end()) targets.push_back(r.id);
  out.push_back({"国の Web プログラム（外皮）", state, details, targets, attention});
  return out;
}

std::string energyWebJson(const Document& document, bool withXml) {
  const EnvelopeXml xml = envelopeXml(document);
  const EnvelopePerformance ref = envelopePerformance(document);
  json rows = json::array();
  for (const EnergyWebRow& r : xml.rows)
    rows.push_back({{"input_row", r.inputRow}, {"id", r.id}, {"element", r.element}, {"name", r.name}, {"part", r.part},
                    {"adjacent", r.adjacent}, {"direction", r.direction}, {"area_m2", r.areaM2}, {"values", r.values},
                    {"u_direct", r.direct}, {"written", r.written()}, {"missing", r.missing}});
  json out = {{"program", "住宅・住戸の外皮性能の計算プログラム"},
              {"version", kEnergyWebVersion},
              {"url", kEnvelopeEvalUrl},
              {"credit", energyWebCredit()},
              {"what_is_sent", energyWebPrivacyNote()},
              {"region", xml.region},
              {"can_send", xml.complete()},
              {"rows_written", xml.written()},
              {"rows", rows},
              {"missing", xml.missing},
              {"notes", xml.notes},
              {"hash", xml.hash},
              {"reference", {{"ua", optionalNumber(ref.ua.value)}, {"eta_ac", optionalNumber(ref.etaAC.value)},
                             {"eta_ah", optionalNumber(ref.etaAH.value)}, {"a_env_m2", ref.aEnv}}},
              {"how", "Send (the app only, one at a time, never by itself): send_envelope_xml with 'confirm': true after the "
                      "person has seen what goes where (without it nothing is sent and the preview comes back). Write the "
                      "file: export_envelope_xml {path}. The result goes to the project outline (energy_web_result) and "
                      "permit_checks stage 9 「国の Web プログラム（外皮）」; where the official PDF is: set_project_outline "
                      "energy_report."}};
  if (withXml) out["xml"] = xml.body;
  if (const auto record = energyWebRecord(document)) {
    json r = {{"sent_at", record->sentAt}, {"url", record->url}, {"version", record->version}, {"rows", record->rows},
              {"current", record->hash == xml.hash}, {"line", energyWebResultLine(*record)},
              {"ua", optionalNumber(record->ua)}, {"ua_standard", optionalNumber(record->uaStandard)},
              {"eta_ac", optionalNumber(record->etaAC)}, {"eta_ac_standard", optionalNumber(record->etaACStandard)},
              {"eta_ah", optionalNumber(record->etaAH)}, {"total_area_m2", optionalNumber(record->totalArea)},
              {"reference_when_sent", {{"ua", optionalNumber(record->refUa)}, {"eta_ac", optionalNumber(record->refEtaAC)},
                                       {"eta_ah", optionalNumber(record->refEtaAH)}, {"a_env_m2", optionalNumber(record->refAEnv)}}}};
    out["last_result"] = r;
  } else {
    out["last_result"] = nullptr;
  }
  const auto outline = projectOutline(document);
  if (const auto it = outline.find("energy_report"); it != outline.end()) out["report"] = it->second;
  return out.dump();
}

}  // namespace sbr::doc
