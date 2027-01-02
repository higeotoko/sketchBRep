// Lane houses5 (docs/lanes/houses5.md): what stands where in the plan, for the answers and for stage 3's rows:
// - the columns a frame put inside a room by itself (generate_frame's beam_supports, or the second storey's outline over a room),
//   away from every wall, that nobody asked for (not in the frame's 'columns');
// - the devices placed off the house (a slip of the figures: a vent 800 m away was taken without a word).
#pragma once

#include <gp_Dir.hxx>
#include <gp_Pnt.hxx>

#include <optional>
#include <string>
#include <vector>

#include "sbr/Types.h"
#include "sbr/doc/Modeler.h"

namespace sbr::doc {
struct PermitCheck;

// How many letters a text has (UTF-8), as a person counts them and as the screen's fields do; not its bytes.
std::size_t letterCount(const std::string& text);

// The closed rooms, each from its floor up to the next storey's.
class StoreyRooms {
 public:
  explicit StoreyRooms(const Document& document);
  const RoomInfo* at(const gp_Pnt& p) const;  // within the walls' centre lines
  // A device's room. A vent, a fan or a hood stands in the wall: on its centre line or its outer face it is in no room by its
  // place alone, and is taken for the room its air comes to or leaves.
  const RoomInfo* of(const Modeler::DeviceInfo& device) const;
  bool empty() const { return rooms_.empty(); }

 private:
  struct Room {
    RoomInfo info;
    double z0 = 0, z1 = 0;
  };
  std::vector<Room> rooms_;
};

struct RoomColumn {
  ObjectId id, frame, room;
  std::string roomName, level;  // level: as the sheets say it (2FL)
  double x = 0, y = 0;          // its centre, world mm
  bool joint = false;           // added to hold a beam's joint (attribute beam_support)
  std::string words() const;    // 「2FL 洋室1 の中（X 910・Y 2,730）：長い梁を継ぐための柱」
};
std::vector<RoomColumn> columnsInRooms(const Document& document);
extern const char* const kRoomColumnsItem;       // the row's name (stage 3)
std::string roomColumnsWords(const std::vector<RoomColumn>& columns);  // the places and what to do; "" for none

// How far a device is off the house, or nothing when it is where such a device can be. Within 1 m of the walls for the devices of
// a room; for the services outdoors (a meter, a pole's service point ...) the house and the site with 20 m round them.
std::optional<double> deviceOffHouse(const Document& document, const Modeler::DeviceInfo& device);
extern const char* const kStrayDevicesItem;

// Stage 3's rows of the two: none when there is nothing to say.
void addPlanPlaceChecks(const Document& document, std::vector<PermitCheck>& out);
}  // namespace sbr::doc
