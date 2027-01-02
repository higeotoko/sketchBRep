#pragma once

// Lane exterior3 (docs/lanes/exterior3.md): the things of the site that are chosen by their product and put in one place: 門灯・庭園灯・
// 外のコンセント (electrical: kinds of Lighting.h with place "site"), 表札・ポスト・散水栓 (here), and what the other lists already had
// (屋外水栓, インターホン子機, an outlet, a light or a camera outside). All are devices (docs/334: a point object with its kind), so the
// model, the 外構図, the 電灯・コンセント図 and the tables read the same one. On the construction set only.
//
// One is put by pointing near its place: to the face of a 門柱 or a 塀 (ExteriorWorks.h, SiteFence.h) when there is one near, else it
// stands on the ground there. The usual heights are 目安, no rule's values.

#include <optional>
#include <string>
#include <vector>

#include <gp_Dir.hxx>
#include <gp_Pnt.hxx>

#include "sbr/Types.h"
#include "sbr/doc/Lighting.h"
#include "sbr/draw/Drawing.h"

namespace sbr::doc {
class Document;
class Modeler;

struct SiteDeviceKind {
  std::string key, label;
  double height = 0;  // the usual height of its middle over the ground (目安); 0: on the ground
  std::string word;   // in its symbol
};
const std::vector<SiteDeviceKind>& siteDeviceKinds();  // 表札・ポスト・散水栓
const SiteDeviceKind* siteDeviceKind(const std::string& kind);
inline bool isSiteDeviceKind(const std::string& kind) { return siteDeviceKind(kind) != nullptr; }
// What is put outside by fitSiteDevice: the ones above, and Lighting.h's with place "site".
bool isPutOnSite(const std::string& kind);

// The faces a thing can be on: of every 門柱 and 塀 that stays.
std::vector<StandFace> standFaces(const Document& document);
const StandFace* standFaceAt(const std::vector<StandFace>& faces, const gp_Pnt& p, double within);
// `height`: over the ground (else the usual one).
Result<LightFit> fitSiteDevice(const std::vector<StandFace>& faces, double groundZ, const std::string& kind, const gp_Pnt& pick,
                               std::optional<double> height = std::nullopt);

struct SiteDeviceInput {
  std::string kind;  // when placed
  std::optional<gp_Pnt> position;
  std::optional<gp_Dir> front;
  std::optional<std::string> product, note;
  std::optional<bool> guide;
};
Result<ObjectId> placeSiteDevice(Modeler& modeler, const SiteDeviceInput& in);  // one undo step each
Status changeSiteDevice(Modeler& modeler, const ObjectId& id, const SiteDeviceInput& in);

// Every device outside the rooms on the ground storey that the 外構図 shows, in the order of their marks 設1, 設2 ….
struct ExteriorDevice {
  ObjectId id;
  std::string mark, kind, label;
  gp_Pnt at;
  std::optional<gp_Dir> front;
  double heightMm = 0;  // over the ground
  bool guide = false;   // the usual height, not yet a person's
  bool takesCircuit = false, outlet = false, weatherproof = false;
  std::string product, circuit, note;
};
std::vector<ExteriorDevice> exteriorDevices(const Document& document);
// Too far from the house for the storey's 電灯・コンセント図: the 外構図 has it (when there is one).
bool deviceOnExteriorPlanOnly(const Document& document, const LightModel& model, const LightDevice& device);

inline constexpr const char* kExteriorDeviceTitle = "外の設備の表";
draw::Table exteriorDeviceTable(const Document& document);
// Their symbols and marks on the 外構図; how many.
int addExteriorDevices(const Document& document, const draw::ViewSpec& spec, draw::View& view);
}  // namespace sbr::doc
