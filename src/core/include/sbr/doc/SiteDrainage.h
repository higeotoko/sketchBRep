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
  std::string kind;  // sewage 汚水 / rain 雨水 / combined 合流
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

struct SiteDrainage {
  std::vector<DrainagePoint> points;
  std::vector<DrainageRoute> routes;
  std::vector<PublicSewer> sewers;
  std::vector<RetainingWall> walls;
  bool noRetainingWall = false;  // the person checked: no retaining wall is needed (擁壁なし)
  std::string source;
  bool empty() const {
    return points.empty() && routes.empty() && sewers.empty() && walls.empty() && !noRetainingWall && source.empty();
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
