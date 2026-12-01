#include "sbr/doc/VentilationBasis.h"

#include <map>
#include <set>

namespace sbr::doc {

bool validVentMethod(const std::string& v) { return v.empty() || v == "type1" || v == "type2" || v == "type3"; }
bool validVentPressure(const std::string& v) { return v.empty() || v == "positive" || v == "airtight" || v == "f3star"; }
bool validVentCapacity(const std::string& v) { return v.empty() || v == "calculated" || v == "obvious"; }

std::string ventMethodLabel(const std::string& v) {
  if (v == "type1") return "第一種（給気機＋排気機）";
  if (v == "type2") return "第二種（給気機＋排気口）";
  if (v == "type3") return "第三種（給気口＋排気機）";
  return "";
}
std::string ventPressureLabel(const std::string& v) {
  if (v == "positive") return "本文：居室の空気圧を天井裏等以上にする";
  if (v == "airtight") return "イ：気密層・通気止めで区画";
  if (v == "f3star") return "ロ：下地材等を F☆☆☆ 以上";
  return "";
}
std::string ventCapacityLabel(const std::string& v) {
  if (v == "calculated") return "全圧力損失を考慮した計算";
  if (v == "obvious") return "明らかな場合（ただし書き）";
  return "";
}

namespace {

bool habitable(const RoomRow& r) { return r.daylightKind == "dwelling" || r.daylightKind == "other"; }

std::string place(const RoomRow& r) { return (r.level.empty() ? "" : r.level + " ") + r.name; }

// Up to `limit` lines, then 「ほか n」.
void addLines(std::string& to, const std::vector<std::string>& lines, std::size_t limit = 6) {
  for (std::size_t i = 0; i < lines.size() && i < limit; ++i) to += "\n・" + lines[i];
  if (lines.size() > limit) to += "\n・ほか " + std::to_string(lines.size() - limit);
}

}  // namespace

std::vector<PermitCheck> ventilationBasisChecks(const Document& document) {
  std::vector<const RoomRow*> rooms;
  const RoomSchedule schedule = roomSchedule(document);
  for (const RoomRow& r : schedule.rows)
    if (habitable(r)) rooms.push_back(&r);
  if (rooms.empty()) return {};
  std::vector<PermitCheck> out;

  // 1. The kind (令第129条の2の5第2項第一号).
  {
    std::vector<std::string> missing, given;
    std::vector<ObjectId> targets;
    std::map<std::string, std::set<std::string>> unitKinds;  // a unit given different kinds on its rooms
    for (const RoomRow* r : rooms) {
      if (r->ventMethod.empty()) {
        missing.push_back(place(*r));
        targets.push_back(r->id);
      } else {
        given.push_back(place(*r) + "：" + ventMethodLabel(r->ventMethod) + (r->fanUnit.empty() ? "" : "（" + r->fanUnit + "）"));
      }
      if (!r->fanUnit.empty() && !r->ventMethod.empty()) unitKinds[r->fanUnit].insert(r->ventMethod);
    }
    std::vector<std::string> mixed;
    for (const auto& [unit, kinds] : unitKinds)
      if (kinds.size() > 1) mixed.push_back("換気設備「" + unit + "」の室で方式が違います");
    std::string details;
    if (missing.empty() && mixed.empty()) {
      details = "どの居室にも機械換気の方式があります（令第129条の2の5第2項第一号：給気機と排気機・給気機と排気口・給気口と排気機）。";
    } else {
      details = "方式を確かめる居室 " + std::to_string(missing.size() + mixed.size()) +
                "：室のプロパティの「換気の方式」（AI では set_room_ventilation の method）で入れます。";
      addLines(details, missing);
      addLines(details, mixed);
    }
    addLines(details, given);
    details += "\n告示273号 第3（住宅等の居室で 0.5 回の機械換気が要らない物：常時開放の開口等が床面積の 15/10000 以上、真壁造の条件など）"
               "に当たる居室も、ここでは外していません。天井高 2.7m 以上の居室（同 第1）は内装の換気回数の区分の物で、ここでは見ていません。";
    out.push_back({"機械換気の方式", missing.empty() && mixed.empty() ? "入力済み" : "要確認", details, targets,
                   !missing.empty() || !mixed.empty()});
  }

  // 2. 告示274号 第1 三: the room's air pressure against the 天井裏・小屋裏・床裏 and the like.
  {
    std::vector<std::string> missing, doubtful, given;
    std::vector<ObjectId> targets;
    for (const RoomRow* r : rooms) {
      if (r->ventPressure.empty()) {
        missing.push_back(place(*r));
        targets.push_back(r->id);
      } else if (r->ventPressure == "positive" && r->ventMethod == "type3") {
        doubtful.push_back(place(*r) + "：第三種換気（給気口＋排気機）では居室が負圧になりやすく、本文（天井裏等以上の空気圧）"
                                       "では満たしにくいので、イかロで確かめます");
        targets.push_back(r->id);
      } else {
        given.push_back(place(*r) + "：" + ventPressureLabel(r->ventPressure));
      }
    }
    std::string details;
    if (missing.empty() && doubtful.empty())
      details = "どの居室にも、天井裏・小屋裏・床裏などとの空気圧をどう満たすかがあります（平成15年国土交通省告示第274号 第1 三）。";
    else
      details = "確かめる居室 " + std::to_string(missing.size() + doubtful.size()) +
                "：室のプロパティの「天井裏等との空気圧」（AI では set_room_ventilation の air_pressure）で入れます。";
    addLines(details, missing);
    addLines(details, doubtful);
    addLines(details, given);
    details += "\nイ：平成11年建設省告示第998号 3(3)イ(イ) の材料などで連続した気密層・通気止めを設けて区画（告示998号の本文は未確認）。"
               "ロ：下地材・断熱材などの面材に第一種・第二種ホルムアルデヒド発散建築材料と大臣認定の物を使わない（F☆☆☆ 以上）。"
               "どちらも矩計図・仕様書に書きます。告示274号は平成18年告示第1169号までの改正を入れた国交省の全文で確認（それより後は未確認）。";
    out.push_back({"居室の空気圧（天井裏等）", missing.empty() && doubtful.empty() ? "入力済み" : "要確認", details, targets,
                   !missing.empty() || !doubtful.empty()});
  }

  // 3. 告示274号 第1 一: the fans' capacity, worked out with the whole pressure loss, or plainly enough.
  {
    std::vector<std::string> missing, given;
    std::vector<ObjectId> targets;
    for (const RoomRow* r : rooms) {
      if (r->ventCapacity.empty() || r->ventCapacityBasis.empty()) {
        missing.push_back(place(*r) + (r->ventCapacity.empty() ? "" : "：" + ventCapacityLabel(r->ventCapacity) + "の根拠がありません"));
        targets.push_back(r->id);
      } else {
        given.push_back(place(*r) + "：" + ventCapacityLabel(r->ventCapacity) + "「" + r->ventCapacityBasis + "」");
      }
    }
    std::string details;
    if (missing.empty())
      details = "どの居室にも、給気機・排気機の能力の確かめ方と根拠があります（告示274号 第1 一）。";
    else
      details = "確かめる居室 " + std::to_string(missing.size()) +
                "：室のプロパティの「能力の確かめ方」と「根拠」（AI では set_room_ventilation の capacity・capacity_basis）で入れます。";
    addLines(details, missing);
    addLines(details, given);
    details += "\n計算は換気経路の全圧力損失（直管部損失・局部損失・諸機器その他の合計）を考えた物。計算の式・係数は法令に無いので、"
               "使った資料（機器の静圧－風量、解説書など）を根拠に書きます。「明らかな場合」（ダクトがほぼ無い壁付けの換気扇など）の扱いは審査機関に確かめます。"
               "計算書はまだ作りません（A2-6）。";
    out.push_back({"給気・排気能力の確かめ方", missing.empty() ? "入力済み" : "要確認", details, targets, !missing.empty()});
  }
  return out;
}

}  // namespace sbr::doc
