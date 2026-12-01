// docs/lanes/struct2 (A1-3): 柱頭・柱脚の仕口の「表の道」(平12建告第1460号 第二号ただし書きイ、令和6年告示447号で改正):
// 横架材の上端の相互間の垂直距離が 3.2 m 以下の時、軸組の種類と柱の配置に応じて、平家部分又は最上階の柱は表一、その他の柱は
// 表二の表三(い)～(ぬ)。表一・表二は改正なし（447号 p.38「表一～表四（略）」）。表の中身は平成12年告示1460号の全文
// (国交省 告示データベース 2017, https://www.mlit.go.jp/notice/noticedata/pdf/201703/00006504.pdf pp.2-3) を頁の絵で読んだ。
#include "sbr/ConstructionWall.h"

#include <nlohmann/json.hpp>

namespace sbr::construction {
namespace {
// Marks (い)=0 ... (ぬ)=9.
constexpr const char* kMarks[] = {"(い)", "(ろ)", "(は)", "(に)", "(ほ)", "(へ)", "(と)", "(ち)", "(り)", "(ぬ)"};
enum { I, RO, HA, NI, HO, HE, TO, CHI, RI, NU };

// 表一: per frame kind, [出隅の柱, その他の軸組端部の柱]; the 30×90 and 45×90 single braces split by whether the
// brace's lower end is on the column (筋かいの下部が取り付く柱) or not (その他の柱).
struct Row1 {
  int corner, other;
};
constexpr Row1 kLath1 = {I, I};
constexpr Row1 kB15_1 = {RO, I};
constexpr Row1 kB30Foot1 = {RO, I};
constexpr Row1 kB30Other1 = {NI, RO};
constexpr Row1 kX15_1 = {NI, RO};
constexpr Row1 kB45Foot1 = {HA, RO};
constexpr Row1 kB45Other1 = {HO, RO};
constexpr Row1 kBoard1 = {HO, RO};
constexpr Row1 kX30_1 = {TO, HA};
constexpr Row1 kX45_1 = {TO, NI};

// 表二: [上階及び当該階の柱が共に出隅, 上階の柱が出隅で当該階の柱が出隅でない, 共に出隅でない].
struct Row2 {
  int both, upperOnly, neither;
};
constexpr Row2 kLath2 = {I, I, I};
constexpr Row2 kB15_2 = {RO, I, I};
constexpr Row2 kB30_2 = {NI, RO, I};
constexpr Row2 kX15_2 = {TO, HA, RO};
constexpr Row2 kB45_2 = {TO, HA, RO};
constexpr Row2 kBoard2 = {CHI, HE, HA};
constexpr Row2 kX30_2 = {RI, TO, NI};
constexpr Row2 kX45_2 = {NU, CHI, TO};
}  // namespace

const char* jointTableMark(int index) { return index >= 0 && index < 10 ? kMarks[index] : ""; }

std::optional<int> jointTableIndex(const JointTableFrame& f, bool table1, bool corner, bool upperCorner, std::string& why) {
  // The brace rows say 「…センチメートル以上」, so a 90×90 brace is in the 45×90 row; a 15×90 row holds 鉄筋φ9 too.
  const int cls = f.braceClass;
  if (table1) {
    Row1 r{};
    switch (f.kind) {
      case JointTableFrame::Lath: r = kLath1; break;
      case JointTableFrame::Board: r = kBoard1; break;
      case JointTableFrame::Brace:
        r = cls <= 0 ? kB15_1 : cls == 1 ? (f.footHere ? kB30Foot1 : kB30Other1) : (f.footHere ? kB45Foot1 : kB45Other1);
        break;
      case JointTableFrame::Cross: r = cls <= 0 ? kX15_1 : cls == 1 ? kX30_1 : kX45_1; break;
      default: why = "表一の軸組の種類に当たりません"; return std::nullopt;
    }
    return corner ? r.corner : r.other;
  }
  if (corner && !upperCorner) {
    why = "当該階の柱が出隅で上階の柱が出隅でない柱は、表二の列にありません";
    return std::nullopt;
  }
  Row2 r{};
  switch (f.kind) {
    case JointTableFrame::Lath: r = kLath2; break;
    case JointTableFrame::Board: r = kBoard2; break;
    case JointTableFrame::Brace: r = cls <= 0 ? kB15_2 : cls == 1 ? kB30_2 : kB45_2; break;
    case JointTableFrame::Cross: r = cls <= 0 ? kX15_2 : cls == 1 ? kX30_2 : kX45_2; break;
    default: why = "表二の軸組の種類に当たりません"; return std::nullopt;
  }
  return corner && upperCorner ? r.both : upperCorner ? r.upperOnly : r.neither;
}

std::optional<JointTableFrame::Kind> jointTableKindOfSpec(const std::string& name, const std::string& given) {
  if (given == "lath") return JointTableFrame::Lath;
  if (given == "board") return JointTableFrame::Board;
  if (given == "none") return JointTableFrame::Other;
  if (!given.empty()) return std::nullopt;
  for (const char* k : {"構造用合板", "パーティクルボード", "構造用パネル"})
    if (name.find(k) != std::string::npos) return JointTableFrame::Board;
  if (name.find("木ずり") != std::string::npos) return JointTableFrame::Lath;
  return std::nullopt;
}

std::string jointTableCell(const std::string& columnJson) {
  const nlohmann::json column = nlohmann::json::parse(columnJson);
  const nlohmann::json t = column.value("table_way", nlohmann::json::object());
  const std::string status = t.value("status", std::string());
  if (status == "evaluated") return t.value("table", std::string()) + t.value("mark", std::string());
  if (status == "not_applicable") return "使えない（3.2 m 超）";
  if (status == "no_wall") return "—";
  return status.empty() ? std::string() : "未評価";
}

std::string jointTableSummary(const std::string& reportJson) {
  const nlohmann::json n = nlohmann::json::parse(reportJson);
  std::string marks;
  const nlohmann::json counts = n.value("table_joints", nlohmann::json::object());  // kept: items() refers to it
  for (const auto& [mark, count] : counts.items()) marks += (marks.empty() ? "" : "、") + mark + " " + std::to_string(count.get<int>()) + " 本";
  std::string s = "表一・表二の道（告示1460号 第二号ただし書きイ）：" + (marks.empty() ? std::string("記号の出た柱なし") : marks);
  if (const int na = n.value("table_not_applicable", 0); na > 0)
    s += "、使えない柱 " + std::to_string(na) + " 本（横架材の上端間 3.2 m 超。N値計算による）";
  if (const int ne = n.value("table_not_evaluated", 0); ne > 0) s += "、未評価の柱 " + std::to_string(ne) + " 本";
  return s + "。";
}
}  // namespace sbr::construction
