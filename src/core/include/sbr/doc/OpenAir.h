#pragma once
// Lane drawreview7b: what lies beside a wall, the one answer of the daylight, the ひさし, the envelope, the 矩計図, the windows'
// details and 延焼. A place the walls enclose is open air only where nothing is over it (a 中庭, a 光庭); with a roof, a floor or a
// ceiling over it, it is indoors, a room made there or not. Where the house has no roof yet, it is not told.
#include <map>
#include <memory>
#include <string>
#include <vector>

#include <gp_Dir.hxx>
#include <gp_Pnt.hxx>

#include "sbr/doc/Object.h"

namespace sbr::doc {
class Document;
struct RoomInfo;

enum class Beside {
  Outside,    // not enclosed by walls, a balcony behind its parapets (a roof over it or not), or a court under the open sky
  Inside,     // a room, or a place enclosed by walls and covered
  Undecided,  // enclosed, no room, and no roof to tell by
};
// 「要確認」 as it is written for an undecided one.
inline constexpr const char* kUndecidedSide = "要確認：壁の向こうの囲まれた所に室が無く、屋根もまだ無いので、外（中庭）か部屋か決められません（室を作るか、屋根を作ります）";

class OpenAir {
 public:
  explicit OpenAir(const Document& document);
  ~OpenAir();
  // The side of a wall at `at` (a point on its line or face) that `out` shows; `foot`: the wall's own foot (world z).
  Beside beside(const gp_Pnt& at, const gp_Dir& out, double foot);
  // `p`, within the room's outline, is in a place of its own walls in the middle of it (a 光庭 the room goes all round).
  bool apartFrom(const RoomInfo& room, const gp_Pnt& p);

 private:
  struct Cover;
  struct Region {
    std::vector<gp_Pnt> outline;
    double area = 0;
    int room = -1;       // -1 not looked for, 0 none, 1 a room's marker is in it
    double open = -1;    // the part of it nothing is over (-1: not looked for)
  };
  Region* regionAt(double x, double y, double foot);
  bool covered(double x, double y, double foot);
  double openPart(Region& region, double foot);

  bool behindParapets(double x, double y, double foot);

  const Document& document_;
  std::map<long, std::vector<Region>> regions_;  // by the foot, mm
  std::map<long, std::vector<std::vector<gp_Pnt>>> parapets_;
  std::vector<std::unique_ptr<Cover>> covers_;
  bool coversRead_ = false;
};
}  // namespace sbr::doc
