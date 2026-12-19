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
  std::string kind;  // sewage_basin 汚水ます / rain_basin 雨水ます / public_basin 公共ます / manhole マンホール
  std::array<double, 2> at{};  // world X, Y (mm)
  std::string name;  // optional label (e.g. "No.1")
  std::string note;  // optional (e.g. "φ150 深さ 600")
};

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
  std::optional<double> coliform;    // 放流水の大腸菌数 (個/mL, コロニー形成単位)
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
  std::string source;
  bool empty() const {
    return points.empty() && routes.empty() && sewers.empty() && walls.empty() && !noRetainingWall && disposal.empty() &&
           septicTanks.empty() && source.empty();
  }
};

// As given, or nothing given.
SiteDrainage siteDrainageOf(const Document& document);
// The JSON as kept (and as set_site_drainage takes it), checked: kinds, points, at least two points a line, a source
// with anything given. "{}" for nothing.
Result<std::string> normalizeSiteDrainage(const std::string& json);
// docs/369: the permit workflow's stage-1 row of it: 未入力 / 入力不足 / 入力済み with what is there and what is missing.
struct SiteDrainageCheck {
  std::string state, details;
  bool attention = false;
};
SiteDrainageCheck siteDrainageCheck(const Document& document);
// Words for a point's / route's kind ("汚水ます", "汚水管" ...).
std::string drainagePointName(const std::string& kind);
std::string drainageRouteName(const std::string& kind);

}  // namespace sbr::doc
