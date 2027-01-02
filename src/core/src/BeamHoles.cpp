// See BeamHoles.h.
#include "sbr/doc/BeamHoles.h"

#include <algorithm>

#include <nlohmann/json.hpp>

#include "sbr/doc/Document.h"
#include "sbr/doc/Modeler.h"

namespace sbr::doc {
namespace {
constexpr char kKey[] = "beam_holes";
}

const std::vector<BeamHoleField>& beamHoleFields() {
  static const std::vector<BeamHoleField> fields = {
      {"size", "孔の大きさの上限", "梁せいに対する割合か径で", &BeamHoles::size},
      {"height", "孔を開けてよい高さの範囲", "梁の上端・下端からの離れで", &BeamHoles::height},
      {"ends", "梁の端・仕口・継手からの離れ", "柱の面・継手・金物からの距離で", &BeamHoles::ends},
      {"spacing", "孔どうしの間隔と数", "孔の径に対する倍数か距離、1 本の梁に開けてよい数", &BeamHoles::spacing},
      {"forbidden", "孔を開けてはいけない所", "梁・部材の名前や符号、梁のどの部分か", &BeamHoles::forbidden},
      {"strengthening", "決まりを外れる時の補強・手続き", "補強の方法、だれに確かめるか", &BeamHoles::strengthening},
      {"source", "出所", "構造設計者の指示書、金物・集成材メーカーの資料の名前と版など", &BeamHoles::source}};
  return fields;
}

BeamHoles beamHolesOf(const Document& document) {
  BeamHoles out;
  const auto all = nlohmann::json::parse(document.settings().projectOutline, nullptr, false);
  if (!all.is_object() || !all.contains(kKey) || !all.at(kKey).is_object()) return out;
  const auto& j = all.at(kKey);
  for (const BeamHoleField& f : beamHoleFields())
    if (j.contains(f.key) && j.at(f.key).is_string()) out.*(f.of) = j.at(f.key).get<std::string>();
  return out;
}

Status setBeamHoles(Modeler& modeler, const BeamHoles& holes) {
  nlohmann::json j = nlohmann::json::object();
  for (const BeamHoleField& f : beamHoleFields()) {
    const std::string& words = holes.*(f.of);
    const auto letters = std::count_if(words.begin(), words.end(), [](unsigned char c) { return (c & 0xC0) != 0x80; });
    if (words.find_first_of("\r\n") != std::string::npos || letters > 100)
      return Status::failure(std::string("梁の孔の「") + f.words + "」は 1 行、100 字までです");
    if (words.find_first_not_of(" ") != std::string::npos) j[f.key] = words;
  }
  if (!j.empty() && !j.contains("source")) return Status::failure("梁の孔の決まりには、出所（だれの・どの資料の決まりか）も入れます");
  return modeler.setProjectOutlineData(kKey, j.dump(), "", "", "Beam Holes");
}

void addBeamHoleRows(const Document& document, draw::Table& table) {
  if (table.headers.size() != 4) return;
  const BeamHoles holes = beamHolesOf(document);
  if (holes == BeamHoles{}) {
    table.rows.push_back({"梁に開けてよい孔（配管・ダクト・配線）", "未入力", "―", "未入力"});
    table.notes.push_back("梁の孔の決まりは、構造を決めた人の値と出所を入れる欄です。決まるまで、梁に孔を開ける時は監理者に確かめます。");
    return;
  }
  for (const BeamHoleField& f : beamHoleFields()) {
    if (f.of == &BeamHoles::source) continue;
    const std::string& words = holes.*(f.of);
    table.rows.push_back({std::string("梁の孔：") + f.words, words.empty() ? "未入力" : words, "―", words.empty() ? "未入力" : "入力済み"});
  }
  table.notes.push_back("梁の孔の決まりの出所：" + holes.source + "。入力した人の値で、このソフトは強さを確かめていません。");
}
}  // namespace sbr::doc
