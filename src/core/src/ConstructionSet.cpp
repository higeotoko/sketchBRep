// Lane ceiling1: the construction drawings' set. See ConstructionSet.h.
#include "sbr/doc/PlainSet.h"
#include "sbr/doc/ConstructionSet.h"

#include <algorithm>
#include <cstdio>

namespace sbr::doc {
namespace {
struct Rule {
  const char* words;  // in the sheet's name
  char discipline;    // 0: left out
  int order;
  const char* reason;
};

constexpr const char* kForms = "確認申請の書類・照合の表";
constexpr const char* kAreas = "面積・高さの算定";
constexpr const char* kEnergy = "省エネの計算・届出の書類";
constexpr const char* kAir = "採光・換気・シックハウスの計算";
constexpr const char* kStructure = "構造の確かめの計算（決まった金物・耐力壁は伏図と配置図にあります）";

// The first rule whose words are in the name.
const Rule kRules[] = {
    // left out: made for the application, not for the work
    {"確認申請書", 0, 0, kForms},
    {"建築計画概要書", 0, 0, kForms},
    {"その他の申請・届出", 0, 0, kForms},
    {"添付を要しない図書", 0, 0, kForms},
    {"図書の種類", 0, 0, kForms},
    {"軽微な変更", 0, 0, kForms},
    {"変更の一覧", 0, 0, kForms},
    {"地区計画の照合表", 0, 0, kForms},
    {"仕様表（建築基準法関係）", 0, 0, kForms},
    {"延焼確認", 0, 0, kForms},
    {"防火区画の", 0, 0, kForms},
    {"防火区画表", 0, 0, kForms},
    {"求積図", 0, 0, kAreas},
    {"面積の表", 0, 0, kAreas},
    {"室の表", 0, 0, kAreas},
    {"見付面積", 0, 0, kAreas},
    {"地盤面算出表", 0, 0, kAreas},
    {"小屋裏物置の扱い", 0, 0, kAreas},
    {"高さ制限", 0, 0, kAreas},
    {"道路斜線", 0, 0, kAreas},
    {"省エネ", 0, 0, kEnergy},
    {"外皮の", 0, 0, kEnergy},
    {"床面積の区分", 0, 0, kEnergy},
    {"採光・換気計算表", 0, 0, kAir},
    {"換気能力の計算書", 0, 0, kAir},
    {"必要換気量", 0, 0, kAir},
    {"換気経路の表", 0, 0, kAir},
    {"ホルムアルデヒド", 0, 0, kAir},
    {"使用建築材料表", 0, 0, kAir},
    {"容量及び傾斜の計算書", 0, 0, kAir},
    {"壁量計算表", 0, 0, kStructure},
    {"存在壁量", 0, 0, kStructure},
    {"四分割", 0, 0, kStructure},
    {"耐力壁の一覧", 0, 0, kStructure},
    {"柱頭柱脚金物算定表", 0, 0, kStructure},
    {"横架材の検討表", 0, 0, kStructure},
    {"柱の小径", 0, 0, kStructure},
    {"人通口の照合表", 0, 0, kStructure},
    // 設備
    {"設備図", 'M', 10, ""},
    {"電灯・コンセント図", 'M', 15, ""},  // lane light1
    {"照明・コンセント・空調 器具表", 'M', 16, ""},
    {"分電盤の回路表", 'M', 16, ""},  // lane refcompare5
    {"換気・空調図", 'M', 17, ""},  // lane refcompare5
    {"換気・空調 機器表", 'M', 18, ""},
    {"衛生器具表", 'M', 19, ""},  // lane refcompare5
    {"配管と構造の当たり", 'M', 19, ""},  // lane detailrest3
    {"配管設備", 'M', 20, ""},
    {"電気設備", 'M', 20, ""},
    {"浄化槽", 'M', 20, ""},
    {"機器表", 'M', 30, ""},
    // 意匠: the reflected ceiling plan after the floor plans, before the framing plans' 「伏図」
    {"外構", 'A', 3, ""},  // lane exterior1: 外構図, 外構表
    {"天井伏図", 'A', 40, ""},
    {"屋根伏図", 'A', 45, ""},
    {"平面詳細図", 'A', 35, ""},  // lane plandetail
    // 意匠: before the words of others in their names (仕様表, 仕上)
    {"断熱", 'A', 90, ""},  // 断熱範囲図, 断熱仕様表
    {"開口部仕様表", 'A', 81, ""},
    {"矩計図", 'A', 70, ""},
    {"部分詳細図", 'A', 72, ""},  // lane exterior1
    {"高さの一覧", 'A', 71, ""},  // lane detailrest1: after the sections and the 矩計図
    {"床の見切り", 'A', 71, ""},
    // 構造
    {"仕様表", 'S', 10, ""},
    {"使用構造材料", 'S', 11, ""},
    {"耐力壁仕様", 'S', 11, ""},
    {"基礎・地盤", 'S', 12, ""},
    {"杭", 'S', 13, ""},
    {"伏図", 'S', 20, ""},
    {"登り梁の表", 'S', 20, ""},
    {"部材符号表", 'S', 20, ""},
    {"基礎を貫くスリーブ", 'S', 20, ""},  // lane elevparts1: by the 基礎・土台伏図 when it has a sheet of its own
    {"軸組図", 'S', 30, ""},
    {"耐力壁配置図", 'S', 40, ""},
    {"柱頭柱脚金物算定平面図", 'S', 41, ""},
    {"金物", 'S', 42, ""},
    {"鉄筋の一覧", 'S', 50, ""},  // lane plainset1
    {"配筋表", 'S', 50, ""},
    {"構造詳細図", 'S', 50, ""},
    {"基礎", 'S', 50, ""},
    {"接合", 'S', 50, ""},
    // 意匠
    {"計画概要", 'A', 0, ""},
    {"特記仕様書", 'A', 0, ""},
    {"付近見取図", 'A', 1, ""},
    {"配置図", 'A', 2, ""},
    {"接地外周の高さ", 'A', 2, ""},
    {"仕上材の一覧", 'A', 11, ""},  // lane finishspec1: before the word 仕上
    {"仕上", 'A', 10, ""},
    {"部位の構成表", 'A', 11, ""},
    {"部位の構成図", 'A', 11, ""},
    {"外壁・屋根の構成", 'A', 11, ""},
    {"種類の表", 'A', 12, ""},
    {"層の数量", 'A', 12, ""},
    {"平面図", 'A', 30, ""},
    {"立面図", 'A', 50, ""},
    {"展開図", 'A', 75, ""},
    {"断面図", 'A', 60, ""},
    {"断面詳細図", 'A', 60, ""},  // lane workdraw1
    {"造作表", 'A', 77, ""},  // lane furniture1: after the 展開図
    {"造作", 'A', 76, ""},
    {"建具キープラン", 'A', 79, ""},  // lane workdraw1
    {"建具表", 'A', 80, ""},
    {"建具の姿図", 'A', 81, ""},  // lane refcompare4
};
constexpr int kOthers = 95;  // the sheets not named above, last of the 意匠
}  // namespace

ConstructionSheet constructionSheet(const std::string& name) {
  for (const Rule& r : kRules)
    if (name.find(r.words) != std::string::npos) {
      if (r.discipline == 0) return {false, 'A', 0, r.reason};
      // Lane plainset1: the structure's in the order of the application's (PlainSet.cpp): 仕様・標準, 基礎, 土台, 耐力壁, the floors
      // above, 軸組, the lists and the details.
      if (const PlainSheet plain = plainSheet(name); r.discipline == 'S' && plain.discipline == 'S') return {true, 'S', 2000 + plain.order % 1000, {}};
      return {true, r.discipline, (r.discipline == 'A' ? 0 : r.discipline == 'M' ? 1000 : 2000) + r.order, {}};
    }
  return {true, 'A', kOthers, {}};
}

std::vector<std::string> constructionNumbers(const std::vector<std::string>& names, const std::string& prefix) {
  std::vector<std::string> out;
  int a = 1, s = 0, m = 0;  // the 意匠's from 02
  for (const std::string& name : names) {
    const char d = constructionSheet(name).discipline;
    char text[16];
    std::snprintf(text, sizeof text, "%02d", d == 'S' ? ++s : d == 'M' ? ++m : ++a);
    out.push_back((d == 'S' ? std::string("S-") : d == 'M' ? std::string("M-") : prefix) + text);
  }
  return out;
}

std::vector<std::string> constructionListNotes(const std::vector<LeftOutSheet>& leftOut, bool furnishings,
                                               const std::vector<std::string>& notMade) {
  std::vector<std::string> notes{"実施図：工事に使う図面の一式です。図番の S- は構造、M- は設備、そのほかは意匠です。確認申請に出す図面は、図面一式の"
                                 "「出す範囲」の提出用で作ります。"};
  std::vector<std::pair<std::string, std::string>> groups;  // the reason -> the sheets
  for (const LeftOutSheet& l : leftOut) {
    auto it = std::find_if(groups.begin(), groups.end(), [&](const auto& g) { return g.first == l.reason; });
    if (it == groups.end()) it = groups.insert(groups.end(), {l.reason, std::string()});
    it->second += (it->second.empty() ? "" : "・") + l.name;
  }
  if (!groups.empty()) {
    std::string words = "工事の図面でないので外した紙（全部・保存用にあります）：";
    for (std::size_t i = 0; i < groups.size(); ++i) words += (i ? "／" : "") + groups[i].first + "＝" + groups[i].second;
    notes.push_back(words + "。");
  }
  if (!notMade.empty()) {  // lane sitefix3 (B-11): a sheet someone looks for, and why it is not there
    std::string words = "入力が無いので、この一式に無い図：";
    for (std::size_t i = 0; i < notMade.size(); ++i) words += (i ? "／" : "") + notMade[i];
    notes.push_back(words + "。");
  }
  notes.push_back("このソフトでまだ作れない図：電気設備の配線・置き家具の詳細。");
  // Lane furniture1: the 造作の図 is of what the model has.
  if (!furnishings) notes.push_back("造作（玄関収納・棚・押入の中段・手すりなど）は未入力なので、造作の図はありません。");
  return notes;
}

void asConstructionCover(draw::Table& cover) {
  for (std::string& n : cover.notes)
    if (n.rfind("目的：", 0) == 0)
      n = "目的：工事用の図面（実施図）";  // lane plainset1: what is left to decide is on the office's paper
}
}  // namespace sbr::doc
