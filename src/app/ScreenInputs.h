#pragma once

// Lane mcpaudit2 (docs/lanes/mcpaudit2.md): inputs only MCP had, for the screen, and what only the screen had, for MCP
// (kept out of MainWindow.cpp, which only calls them).
#include <string>

#include <QString>
#include <nlohmann/json.hpp>

#include "sbr/Types.h"
#include "sbr/doc/Document.h"

class QWidget;

namespace sbr::doc {
class Modeler;
}

namespace sbr::app {

class Viewport;

// The 工事名 of the title blocks: the project's own (計画概要), else the one typed last on this computer (as the designer's,
// docs/363): one project's name was written on the next one's drawings.
std::string drawingProjectName(const doc::Document& document);

// A ready-made material of the マテリアル panel (MaterialsPanel::presets): its picture put in the document, and the material
// made with its colour, gloss and picture (one undo step).
Result<doc::MaterialTexture> presetTexture(doc::Modeler& modeler, int index);
Result<std::string> makePresetMaterial(doc::Modeler& modeler, int index);
nlohmann::json presetMaterials(const doc::Document& document);                                  // preset_materials
nlohmann::json addPresetMaterials(doc::Modeler& modeler, const nlohmann::json& args);           // add_preset_material
nlohmann::json setCameraView(Viewport& viewport, const nlohmann::json& args);                   // set_view {eye, target}

// The windows. True: written (one undo step); a refusal is said in the window, which stays with what was typed.
bool editDrainBasis(doc::Modeler& modeler, QWidget* parent);          // 排水管の太さと勾配の基準 (set_drain_basis)
bool confirmStageWithNote(doc::Modeler& modeler, int stage, QWidget* parent);  // 確認した人・メモ・日 (confirm_permit_stage)

}  // namespace sbr::app
