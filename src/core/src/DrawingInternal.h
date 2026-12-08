#pragma once
// Shared by the drawing writers (not public).

#include <array>
#include <string>
#include <vector>

#include <gp_Dir.hxx>
#include <gp_Pnt.hxx>

#include "sbr/draw/Drawing.h"

class Bnd_Box;
namespace sbr::doc {
class Document;
}

namespace sbr::draw::detail {

// A fill (outer loop and holes) as triangles.
std::vector<std::array<gp_Pnt2d, 3>> triangulate(const Item& fill);
// An arc's point at angle a.
gp_Pnt2d arcPoint(const Item& arc, double a);
// The points a text's base line starts and ends at (left to right, on its
// angle), its width taken from its characters (full width = height).
void textBaseline(const Item& text, double scale, gp_Pnt2d& start, gp_Pnt2d& end);
// A6-4 (docs/lanes/intake.md, DrawingPicture.cpp): a picture (Item::Kind::Image) as a 24-bit BMP file; and the sheet's
// items with, for each picture, its BMP written beside `path` (<stem>_付近見取図.bmp) and a note saying where it goes.
bool writeBmp(const Item& picture, const std::string& path);
std::vector<Item> withPictureNotes(const Sheet& sheet, const std::string& path);
// Lane sitedraw (SitePlanMarks.cpp, 規則第1条の3): the site plan's sides, distances to the walls, eaves, highest part,
// north slant's checked point, daylight's horizontal distances and wall setback line; the elevations' daylight vertical
// distances and fences (from the ground line `groundZ`; `left`/`right` the building's ends, u0/u1 widened to the fences).
// Returns whether it drew distances to the walls. addElevationSiteMarks returns, per fence of siteFencesOf (same order),
// whether it was named on this elevation (it stands before the building: lane smallfix8, for the 地区計画's note).
bool addSitePlanMarks(const doc::Document& document, const ViewSpec& spec, View& view, Bnd_Box& all);
std::vector<bool> addElevationSiteMarks(const doc::Document& document, const ViewSpec& spec, double groundZ, double left, double right,
                                        View& view, double& u0, double& u1);
// Lane sectab (DrawingSeen.cpp, 例題H の 2 回目の比べ 申3): whether `point` is seen from the viewer: no other body of the
// building (wall, roof, slab…; not the object `itself`) on the way towards the viewer within `keepBeyond` mm (a section:
// up to the cut; an elevation: unbounded).
bool seenFromViewer(const doc::Document& document, const gp_Pnt& point, const gp_Dir& towardsViewer, const std::string& itself,
                    double keepBeyond);
// Lane layout: the site plan's building: the walls' outline solid (into `outline`), the roofs' lines dashed.
void siteBuildingLines(const doc::Document& document, const ViewSpec& spec, std::vector<Item>& visible, std::vector<Item>& hidden,
                       std::vector<Item>& outline);
// Lane district2 (DistrictPlanSheets.cpp, 細則 別表第1 (60)〜(68)): the 地区計画 on the site plan (壁面の位置の限度の線・外壁又は
// 柱の面の位置・垣又はさくの構造・区域の境界線), on the elevations (垣又はさくの構造) and the sections' note of its height line.
void addDistrictSitePlanMarks(const doc::Document& document, const ViewSpec& spec, View& view);
// Lane smallfix8: the site plan's legend words of 法54条's wall setback line and of the 地区計画's wall position limit line.
inline constexpr const char* kWallSetbackLegend = "外壁後退ライン（法54条）";
inline constexpr const char* kDistrictWallLimitLegend = "壁面の位置の限度の線（地区計画）";
// `named`: addElevationSiteMarks's answer (lane smallfix8: the note names only the fences named on this elevation, by
// their short name, not their whole words a second time).
void addDistrictElevationMarks(const doc::Document& document, const ViewSpec& spec, View& view, const std::vector<bool>& named);
void addDistrictSectionNotes(const ViewSpec& spec, View& view);

}  // namespace sbr::draw::detail
