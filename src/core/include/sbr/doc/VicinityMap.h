#pragma once

// docs/233: the vicinity map (付近見取図) from 国土地理院's map tiles (地理院タイル): where it is
// centred, which tiles cover it, and the sheet made from the picture the app puts together. The core
// does not fetch anything: the app fetches the tiles (or finds them in its cache), joins them into
// one picture in the order vicinityTiles() gives and hands it over in DrawingSetSpec.

#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "sbr/Types.h"
#include "sbr/draw/Drawing.h"

namespace sbr::doc {

class Document;

// docs/235: a landmark written on the map (a station, a road ...): its name and where it is.
struct VicinityMark {
  std::string name;
  double lat = 0.0, lon = 0.0;
  // A6-4 (docs/lanes/intake.md): a road's name: a second point on the road (lat2, lon2); the name is written along the
  // road between the two points, not at a dot.
  bool road = false;
  double lat2 = 0.0, lon2 = 0.0;
};
struct VicinityMap {
  double lat = 0.0, lon = 0.0;  // degrees (WGS84), the site
  int zoom = 16;                // tile zoom, 14..18
  std::string layer = "std";    // std 標準地図 / pale 淡色地図 / seamlessphoto 写真
  std::vector<VicinityMark> marks;  // docs/235: up to 20
};
// The layers offered: key, name, file extension.
struct VicinityLayer {
  std::string key, name, extension;
};
const std::vector<VicinityLayer>& vicinityLayers();
// As given (Modeler::setVicinityMap), or nothing.
std::optional<VicinityMap> vicinityMapOf(const Document& document);
// Checks the values (Japan and around it: latitude 20..46, longitude 122..154; zoom 14..18; a layer
// of vicinityLayers(); docs/235: at most 20 marks, each named in one line of up to 40 characters, in
// the same latitude / longitude range).
Status checkVicinityMap(const VicinityMap& map);
// docs/235: where (lat, lon) is from the site on the ground, east and north in mm (Web Mercator at the
// map's zoom, as the tiles are drawn: right within the few km of a vicinity map).
std::pair<double, double> vicinityOffset(const VicinityMap& map, double lat, double lon);
// A6-4 (docs/lanes/intake.md): the map moved so the site sits `eastM` / `northM` metres away from where it was (the
// person moves the site onto the right place on the map): the position (lat, lon) the other way round from
// vicinityOffset; the zoom, the layer and the marks stay.
VicinityMap vicinityMoved(const VicinityMap& map, double eastM, double northM);
// The site's boundary on the map, as the vicinity map draws it (docs/234): each corner east and north of its centre
// (mm), turned to true north; empty without a boundary or a true north.
std::vector<std::pair<double, double>> vicinitySiteOutline(const Document& document);

// A6-4 (docs/lanes/intake.md): the landmarks drawn on the vicinity map's view (view mm, the site at 0, 0, the frame
// x0..x1 / y0..y1, `scale` the paper's): a point mark is a small ring with its name put where it touches no other
// name, ring or the site's name (to the right first, then left, above, below and the corners, then further out); a
// road's name is written along the road (turned to read from the bottom or the right), moved along it if it would
// touch another name. `taken`: boxes already used (the site's ring and name). What was done, for the notes.
struct VicinityMarksDrawn {
  int offMap = 0;    // not on the map: not drawn
  int roads = 0;     // names written along a road
  int moved = 0;     // names put elsewhere than the first place (to the right / the road's middle)
  int crowded = 0;   // names that touch another all the same (no free place found)
};
struct VicinityBox {
  double x0 = 0, y0 = 0, x1 = 0, y1 = 0;
};
VicinityMarksDrawn drawVicinityMarks(std::vector<draw::Item>& items, const VicinityMap& map, double x0, double x1,
                                     double y0, double y1, double scale, std::vector<VicinityBox> taken);

struct VicinityTile {
  int z = 0, x = 0, y = 0;
  std::string url;  // https://cyberjapandata.gsi.go.jp/xyz/<layer>/<z>/<x>/<y>.<ext>
};
// The cols x rows tiles around the site, row by row from the north-west, 256 px each; where the site
// falls in the picture they make (pixels from its top left) and the ground size of a pixel there.
struct VicinityTiles {
  std::vector<VicinityTile> tiles;
  int cols = 0, rows = 0;
  double siteX = 0.0, siteY = 0.0;
  double metresPerPixel = 0.0;
};
VicinityTiles vicinityTiles(const VicinityMap& map, int cols = 3, int rows = 3);

// The picture the app made from vicinityTiles() (RGBA, rows from the top).
struct VicinityPicture {
  int width = 0, height = 0;
  std::shared_ptr<const std::vector<unsigned char>> rgba;
  double siteX = 0.0, siteY = 0.0;  // as VicinityTiles
  double metresPerPixel = 0.0;
  int missingTiles = 0;             // tiles that could not be had (left grey)
};

// The 出典 lines for the layer: what the map is (and, for 標準地図・淡色地図, that it is a 基本測量成果:
// whether an application is needed for the way it is used is checked with 国土地理院's guide), and
// that the site's mark and the north mark were added.
std::vector<std::string> vicinityAttribution(const std::string& layer);

}  // namespace sbr::doc
