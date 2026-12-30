#pragma once

// docs/369 (A8-4): what the site plan (配置図) must show of the site's drainage and safety that the model does not
// hold as building parts, as the person gives it:
// - 規則第1条の3 表一 配置図「擁壁の設置その他安全上適当な措置」: retaining walls (擁壁) along a line, their height,
//   structure and whether they are there already.
// - 同 表一 配置図「下水管、下水溝又はためますの位置及び排出経路又は処理経路」and 表五（三）（法第31条第1項）
//   「排水ます及び公共下水道の位置」: the catch basins (汚水ます・雨水ます), the public sewer's basin (公共ます),
//   the pipes from basin to basin (the way the water goes) and the public sewer main in the road.
// Kept as JSON in the document's settings (DocumentSettings::siteDrainage), one undo step per change. Drawn on the
// site plan in the drawing set; nothing here is a judgement of the drainage design.

#include <array>
#include <optional>
#include <string>
#include <vector>

#include "sbr/Types.h"

namespace sbr::doc {
class Document;

struct DrainagePoint {
  // sewage_basin 汚水ます / rain_basin 雨水ます / public_basin 公共ます / manhole マンホール / downspout 竪樋 (lane rule13b:
  // where the roof's water comes down, the rain's way starting there)
  std::string kind;
  std::array<double, 2> at{};  // world X, Y (mm)
  std::string name;  // optional label (e.g. "No.1")
  std::string note;  // optional (e.g. "φ150 深さ 600")
  std::string part = {};  // docs/lanes/roofparts1.md: a 竪樋 the model has on its roof (its object's id), not one entered here
  // Lane refcompare5, for the work (外構図 and its table; the 配置図 of the application as before): each empty when not given.
  std::string size = {}, cover = {};  // e.g. "φ150", "300×300"; its cover (ふた), e.g. "鋳鉄・T-8"
  std::optional<double> depthMm = {};   // from the ground's surface to its bottom
  std::optional<double> invertMm = {};  // the pipe's bottom (管底), from the drawings' ±0
  std::optional<double> topMm = {};     // lane exterior3: its top (天端: the cover's face), from the drawings' ±0
};

// Lane drawfix2: a 竪樋's thickness as it is given once: the point's own (size, note), else the 縦樋・竪樋 of the outside finishes'
// 雨樋 (「縦樋 塩ビ製 φ60」: 「φ60」; 「60角」); empty when neither says one, or the words say two.
std::string downspoutSize(const Document& document, const DrainagePoint& point);

struct DrainageRoute {
  std::string kind;  // sewage 汚水 / rain 雨水 / combined 合流 / effluent 放流管 (lane septic: from a septic tank)
  std::vector<std::array<double, 2>> points;  // downstream last (the way the water goes)
  std::string pipe;   // e.g. "VUφ100"
  std::string slope;  // e.g. "1/100"
};

struct PublicSewer {
  std::vector<std::array<double, 2>> points;  // the main in the road
  std::string label;  // e.g. "公共下水道（分流式・汚水）φ200"
};

struct RetainingWall {
  std::vector<std::array<double, 2>> points;
  double heightMm = 0;  // 0 = not given
  std::string structure;  // e.g. "RC造", "間知ブロック積み"
  bool existing = false;  // 既存（true）／新設
  std::string note;
};

// Lane septic (docs/lanes/septic.md): a septic tank (屎尿浄化槽・合併処理浄化槽, 法第31条第2項) as the person gives it, for
// 規則第1条の3 第4項 表一（四）: 配置図「浄化槽の位置及び当該浄化槽からの放流水の放流先又は放流方法」, 浄化槽の仕様書
// 「汚物処理性能」「処理対象人員及びその算出方法」「処理方式」「各槽の有効容量」, 浄化槽の構造詳細図「浄化槽の構造」.
// Nothing is filled in by guess; the performance is compared with 令第32条第1項の表 only when the area and the figures
// are given (SepticTank.h).
struct SepticTank {
  std::array<double, 2> at{};      // its centre, world X, Y (mm)
  double widthMm = 0, lengthMm = 0;  // its size in plan (x, y); 0: not given (drawn as a mark)
  std::string name;                // optional label
  std::optional<double> people;    // 処理対象人員（人）
  std::string peopleMethod;        // その算出方法, as given
  std::string model;               // 型式・認定番号 (国土交通大臣の認定・浄化槽法の型式認定), as given
  std::string method;              // 処理方式 (e.g. 嫌気ろ床接触ばっ気方式), as given
  std::optional<double> bodRemoval;  // 生物化学的酸素要求量の除去率 (%)
  std::optional<double> bodOut;      // 放流水の生物化学的酸素要求量 (mg/L)
  std::optional<double> coliform;    // 放流水の大腸菌数 (CFU/mL: コロニー形成単位)
  std::string zone;                // 令第32条第1項の表の区域: special 特に支障がある区域 / lenient 特に支障がない区域 / other その他の区域 / "" not given
  std::string volumes;             // 各槽の有効容量, as given
  std::string discharge;           // 放流先又は放流方法, as given
  std::string structure;           // 構造詳細図 (the drawing attached: メーカーの図面…), as given
  std::string note;
};

struct SiteDrainage {
  std::vector<DrainagePoint> points;
  std::vector<DrainageRoute> routes;
  std::vector<PublicSewer> sewers;
  std::vector<RetainingWall> walls;
  bool noRetainingWall = false;  // the person checked: no retaining wall is needed (擁壁なし)
  // Lane septic: where the sewage goes: public_sewer 公共下水道 / septic 浄化槽 / "" not chosen.
  std::string disposal;
  std::vector<SepticTank> septicTanks;
  // Lane rule13b: where the rain goes in the end (雨水の放流先: 道路側溝・公共下水道（雨水管）・敷地内浸透 ...), as given.
  std::string rainOutlet;
  std::string source;
  bool empty() const {
    return points.empty() && routes.empty() && sewers.empty() && walls.empty() && !noRetainingWall && disposal.empty() &&
           septicTanks.empty() && rainOutlet.empty() && source.empty();
  }
};

// As given, or nothing given; with the 竪樋 the model has on its roofs that come down to the ground (RoofParts.h).
SiteDrainage siteDrainageOf(const Document& document);

// Lane refcompare5: a basin's number on the 外構図 and in its table: 「汚 No.1」 by its name, else 「汚1」 by its order of its kind.
std::string drainagePointCode(const SiteDrainage& drainage, std::size_t point);
// What a pipe falls between two basins on it (a basin within 300 mm of a corner of its line) that both have their 管底: worked
// out from the two, beside the slope given. Nothing here judges the design.
struct DrainageFall {
  std::size_t route = 0, from = 0, to = 0;  // indices in routes and points
  double lengthMm = 0, dropMm = 0;          // along the line; less than 0: uphill
  std::optional<double> given;              // the slope given as a ratio (1/100: 0.01), when it can be read
  // Lane exterior3: a 管底 at one of its ends is worked out (drainageInverts), not given; `endCalculated`: the lower one's.
  bool calculated = false, endCalculated = false;
  bool uphill() const { return dropMm <= 0; }
  // The drop by the given slope is more than 10 mm from the drop of the two 管底. (Not one that comes in over the 管底 worked out
  // from another pipe of the same ます.)
  bool differs() const { return given && !uphill() && ((!endCalculated && dropMm - *given * lengthMm > 10.0) || dropMm - *given * lengthMm < -10.0); }
  std::string slope() const;  // 「1/98」, 「逆勾配」
};
std::vector<DrainageFall> drainageFalls(const SiteDrainage& drainage);
// Lane exterior3 (docs/lanes/exterior3.md): the 管底 of each point: the one given, else worked out from the nearest one given up or
// down its pipe by that pipe's slope and length (drainageSlope); nullopt: cannot be, 未入力. A ます several pipes come to takes
// the lowest of what they give. The step inside a ます (落差) is not counted: it has no input.
struct DrainageInvert {
  double mm = 0;
  bool calculated = false;
};
std::vector<std::optional<DrainageInvert>> drainageInverts(const SiteDrainage& drainage);
std::optional<double> drainageSlope(const std::string& words);  // 「1/100」「1:100」「2%」; none: cannot be read
// The JSON as kept (and as set_site_drainage takes it), checked: kinds, points, at least two points a line, a source
// with anything given. "{}" for nothing.
Result<std::string> normalizeSiteDrainage(const std::string& json);
// docs/369: the permit workflow's stage-1 row of it: 未入力 / 入力不足 / 入力済み with what is there and what is missing.
struct SiteDrainageCheck {
  std::string state, details;
  bool attention = false;
};
SiteDrainageCheck siteDrainageCheck(const Document& document);
// Lane rule13b (規則第1条の3 表一（い）配置図「下水管、下水溝又はためますその他これらに類する施設の位置及び排出経路又は処理
// 経路」, e-Gov 2026-12-21): the rain's way from the roofs as given: the 竪樋, the 雨水ます, the 雨水管 (rain or combined
// routes) and where it goes. `missing` names each one not given (none asked when the model has no roof; the 雨水管 not
// asked when the rain soaks into the site: an outlet saying 浸透). Nothing is guessed from the roofs' shapes.
struct RainRoute {
  bool roofs = false;
  int downspouts = 0, basins = 0, pipes = 0;
  int soaking = 0;  // lane sheeteyes1: of the basins, the 浸透ます (their name or note says so)
  // The basins are the 放流先 itself (all soak away, and the 放流先 given says 浸透): one place, not two in a row.
  bool basinsAreOutlet() const { return basins > 0 && soaking == basins && outlet.find("浸透") != std::string::npos; }
  std::string outlet;
  std::vector<std::string> missing;
  // 「雨水の排出経路：竪樋 2 → 雨水ます 1 → 雨水管 1 → 放流先 道路側溝」, 「（未入力：竪樋・雨水の放流先）」 after what is missing.
  std::string words() const;
};
RainRoute rainRoute(const Document& document);
// Words for a point's / route's kind ("汚水ます", "汚水管" ...).
std::string drainagePointName(const std::string& kind);
std::string drainageRouteName(const std::string& kind);

}  // namespace sbr::doc
