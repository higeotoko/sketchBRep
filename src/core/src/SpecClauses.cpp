// See SpecClauses.h.
#include "sbr/doc/SpecClauses.h"

#include <algorithm>

namespace sbr::doc {
const std::vector<SpecClause>& specClauses() {
  static const std::vector<SpecClause> clauses = [] {
    std::vector<SpecClause> list = {
        {"as_built", "一般", "完成図書",
         {{"as_built_papers", "引渡しの時に、完成図・検査の記録・機器の説明書と保証書をまとめて {sets} 部渡す。", {{"sets", "部数", "数だけ"}}},
          {"as_built_changes", "工事の途中で変えた所は図面を直し、{format} でも渡す。", {{"format", "データの形", "ファイルの種類"}}},
          {"as_built_photos", "仕上げで隠れる所（配筋・金物・断熱・防水）は、隠れる前に写真を撮り、工程の順に並べて渡す。", {}}}},
        {"warranty", "一般", "保証",
         {{"warranty_main", "構造の主な部分と雨水の侵入を防ぐ部分は、引渡しから {years} 年の間、保証する。", {{"years", "年数", "数だけ"}}},
          {"warranty_part", "{part}は、引渡しから {years} 年の間、保証する。", {{"part", "対象", "部位か工事の名前"}, {"years", "年数", "数だけ"}}},
          {"warranty_visits", "引渡しの後、{times} に点検し、結果を書面で渡す。", {{"times", "点検の時期", "引渡しから何か月・何年か"}}},
          {"warranty_contract", "保証の範囲と期間は、工事の契約書による。", {}}}},
        {"neighbours", "仮設工事", "近隣への養生",
         {{"neighbours_notice", "着工の前に、近隣へ工期と連絡先を知らせる。作業の時間は {hours} とする。", {{"hours", "作業の時間", "何時から何時まで"}}},
          {"neighbours_screen", "隣地との境に {screen} を設け、ほこり・水・物の落下が隣へ及ばないようにする。", {{"screen", "養生の種類", "シートや板の名前"}}},
          {"neighbours_record", "隣の家・塀・前の道路は、着工の前に写真で残す。工事で傷めた所は元に戻す。", {}}}},
        {"buried", "基礎工事", "地中の障害物",
         {{"buried_found", "古い基礎・管・井戸・ごみなどが出た時は、その所の工事を止めて監理者に知らせ、扱いを決めてから進める。", {}},
          {"buried_search", "掘る前に {way} で地中の物を調べ、結果を監理者に知らせる。", {{"way", "調べ方", "試し掘り・図面の確かめなど"}}},
          {"buried_fill", "取り除いた跡は {fill} で埋め、層ごとに締め固める。", {{"fill", "埋める材料", "土・砕石などの種類"}}}}},
        {"concrete_arrival", "基礎工事", "コンクリートの受入れの試験",
         {{"concrete_arrival_site", "現場に着いたコンクリートは、スランプ・空気量・温度・塩化物量を測って記録する。スランプは {slump}、空気量は {air} とする。",
           {{"slump", "スランプ", "値と許す差（cm）"}, {"air", "空気量", "値と許す差（%）"}}},
          {"concrete_arrival_papers", "配合の計画書を打込みの前に出し、着いた車ごとの納入書と照らす。", {}}}},
        {"concrete_strength", "基礎工事", "コンクリートの強度の試験",
         {{"concrete_strength_28", "打込みの日ごとに供試体を {count} 本取り、材齢 {days} 日の圧縮強度を調べて報告する。",
           {{"count", "供試体の数", "数だけ"}, {"days", "材齢", "日数だけ"}}},
          {"concrete_strength_place", "試験は {place} で行う。", {{"place", "試験する所", "試験所か工場の名前"}}}}},
        {"concrete_curing", "基礎工事", "コンクリートの養生",
         {{"concrete_curing_wet", "打込みの後 {days} 日以上、シートなどで覆い、表面を乾かさない。", {{"days", "湿らせておく日数", "数だけ"}}},
          {"concrete_curing_cold", "寒い時期は、打込みの後 {days} 日以上、コンクリートを {temperature} ℃以上に保つ。",
           {{"days", "保温の日数", "数だけ"}, {"temperature", "保つ温度", "数だけ（℃）"}}},
          {"concrete_curing_load", "打込みの後 {days} 日の間は、上に物を載せず、揺らさない。", {{"days", "載せない日数", "数だけ"}}}}},
        {"formwork", "基礎工事", "型枠",
         {{"formwork_kind", "型枠は {kind} とする。", {{"kind", "型枠の種類", "鋼製・合板など"}}},
          {"formwork_days", "立上りの型枠は、打込みの後 {days} 日以上置いて外す。", {{"days", "外すまでの日数", "数だけ"}}},
          {"formwork_strength", "立上りの型枠は、圧縮強度が {strength} N/mm² 以上になった事を確かめて外す。", {{"strength", "外す時の強度", "数だけ（N/mm²）"}}},
          {"formwork_after", "型枠を外したら、豆板・ひび割れ・天端の高さを見て、直す所は方法を決めてから直す。", {}}}},
        {"erection", "木工事", "建方の精度",
         {{"erection_plumb", "建方の後に柱の倒れを {count} か所で測り、{tilt} 以内に直してから筋かい・面材を留める。",
           {{"count", "測る所の数", "数だけ"}, {"tilt", "倒れの限度", "高さに対する割合か mm"}}},
          {"erection_level", "土台の天端の高さの差は {level} mm 以内とする。", {{"level", "高さの差の限度", "数だけ（mm）"}}},
          {"erection_record", "測った値は図に書いて、監理者に出す。", {}}}},
    };
    // Of every one: not decided on the sheet, and said so (else the sheet says 未入力).
    for (SpecClause& c : list) c.sentences.push_back({c.key + "_later", "この図面では決めない。着工の前に、監理者と打ち合わせて書面で決める。", {}});
    return list;
  }();
  return clauses;
}

const SpecSentence* specSentence(const std::string& key) {
  for (const SpecClause& c : specClauses())
    for (const SpecSentence& s : c.sentences)
      if (s.key == key) return &s;
  return nullptr;
}

std::string specSentenceWords(const SpecSentence& sentence, const std::map<std::string, std::string>& values) {
  std::string out = sentence.text;
  for (const SpecBlank& b : sentence.blanks) {
    const std::string mark = "{" + b.key + "}";
    const auto it = values.find(b.key);
    if (const auto at = out.find(mark); at != std::string::npos) out.replace(at, mark.size(), it == values.end() || it->second.empty() ? "［" + b.label + " 未入力］" : it->second);
  }
  return out;
}

Result<SpecChoices> checkedSpecChoices(const SpecChoices& choices) {
  SpecChoices out;
  for (const auto& [key, values] : choices) {
    const SpecSentence* s = specSentence(key);
    if (!s) return Result<SpecChoices>::failure("特記仕様書の決まった項目に " + key + " はありません");
    auto& kept = out[key];
    for (const auto& [blank, given] : values) {
      const auto b = std::find_if(s->blanks.begin(), s->blanks.end(), [&, name = blank](const SpecBlank& x) { return x.key == name; });
      if (b == s->blanks.end()) return Result<SpecChoices>::failure("特記仕様書の " + key + " に " + blank + " の欄はありません");
      const auto from = given.find_first_not_of(" \t"), to = given.find_last_not_of(" \t");
      const std::string words = from == std::string::npos ? std::string() : given.substr(from, to - from + 1);
      if (words.find_first_of("\r\n") != std::string::npos ||
          std::count_if(words.begin(), words.end(), [](unsigned char c) { return (c & 0xC0) != 0x80; }) > 40)
        return Result<SpecChoices>::failure("「" + b->label + "」は 1 行、40 字までです");
      if (!words.empty()) kept[blank] = words;
    }
  }
  return out;
}
}  // namespace sbr::doc
