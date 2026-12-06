// Forja 3D: ver ForjaPanels.h
// SPDX-License-Identifier: MIT

#include "ForjaPanels.h"
#include "ForjaBlocksWindow.h"
#include "ForjaCreate.h"
#include "HierarchyWindow.h"
#include "ProjectWindow.h"

#include "Project.h"
#include "util/FileUtils.h"
#include "util/ForjaIdioma.h"

#include "external/IconsFontAwesome6.h"
#include "imgui.h"
#include "imgui_internal.h"

#include <algorithm>
#include <chrono>
#include <cstring>
#include <string>
#include <vector>

using namespace jasperengine;
using namespace jasperengine::editor;
namespace fs = std::filesystem;

namespace {

    // ---------- archivos del proyecto (se vuelven a buscar cada 3 segundos) ----------
    struct FileScan {
        std::vector<fs::path> models, blocks, scenes;
        fs::path root;
        std::chrono::steady_clock::time_point when{};
    };

    FileScan& scan(Project* project) {
        static FileScan cache;
        const fs::path root = project ? project->getProjectPath() : fs::path();
        const auto now = std::chrono::steady_clock::now();
        if (root == cache.root && now - cache.when < std::chrono::seconds(3)) return cache;
        cache = FileScan();
        cache.root = root;
        cache.when = now;
        if (root.empty()) return cache;
        std::error_code ec;
        int budget = 20000;   // proyectos enormes: no se queda pegado
        for (fs::recursive_directory_iterator it(root, fs::directory_options::skip_permission_denied, ec), end; it != end && budget-- > 0; it.increment(ec)) {
            if (ec) break;
            const fs::path& path = it->path();
            const std::string name = FileUtils::pathToUtf8(path.filename());
            if (it->is_directory(ec)) {
                if (!name.empty() && (name[0] == '.' || name == "build" || name == "Library")) it.disable_recursion_pending();
                continue;
            }
            std::string ext = FileUtils::pathToUtf8(path.extension());
            std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return (char)std::tolower(c); });
            if (ext == ".glb" || ext == ".gltf" || ext == ".obj" || ext == ".fbx" || ext == ".prefab") cache.models.push_back(path);
            else if (ext == ".bloques") cache.blocks.push_back(path);
            else if (ext == ".scene") cache.scenes.push_back(path);
        }
        auto byName = [](const fs::path& a, const fs::path& b) { return a.filename() < b.filename(); };
        std::sort(cache.models.begin(), cache.models.end(), byName);
        std::sort(cache.blocks.begin(), cache.blocks.end(), byName);
        std::sort(cache.scenes.begin(), cache.scenes.end(), byName);
        return cache;
    }

    bool& resourcesFlag() {
        static bool open = ForjaIdioma::pref("panel_recursos", "1") == "1";
        return open;
    }
    bool& boardFlag() {
        static bool open = ForjaIdioma::pref("panel_tablero", "1") == "1";
        return open;
    }

    // primera vez que aparece: se acopla junto a la ventana Proyecto (abajo) o a la escena
    void dockNextTo(const char* other) {
        ImGuiWindow* window = ImGui::FindWindowByName(other);
        if (window && window->DockId) ImGui::SetNextWindowDockID(window->DockId, ImGuiCond_FirstUseEver);
    }

    // ---------- una tarjeta grande con ícono y nombre ----------
    bool tile(const char* id, const char* icon, const std::string& label, const ImVec4& color, const char* tooltip = nullptr) {
        const float w = 92.0f, h = 92.0f;
        ImGui::PushID(id);
        const ImVec2 at = ImGui::GetCursorScreenPos();
        const bool pressed = ImGui::InvisibleButton("##tile", ImVec2(w, h));
        const bool hovered = ImGui::IsItemHovered();
        ImDrawList* dl = ImGui::GetWindowDrawList();
        const ImU32 fill = ImGui::GetColorU32(hovered ? ImGuiCol_ButtonHovered : ImGuiCol_FrameBg);
        dl->AddRectFilled(at, ImVec2(at.x + w, at.y + h), fill, 12.0f);
        dl->AddRect(at, ImVec2(at.x + w, at.y + h), hovered ? ImGui::GetColorU32(ImGuiCol_ButtonActive) : IM_COL32(0, 0, 0, 255), 12.0f, 0, 2.0f);
        // ícono grande
        ImFont* font = ImGui::GetFont();
        const float big = ImGui::GetFontSize() * 2.0f;
        const ImVec2 isz = font->CalcTextSizeA(big, FLT_MAX, 0.0f, icon);
        dl->AddText(font, big, ImVec2(at.x + (w - isz.x) * 0.5f, at.y + 14.0f), ImGui::ColorConvertFloat4ToU32(color), icon);
        // nombre, cortado si es largo
        std::string text = label;
        const float maxW = w - 8.0f;
        while (text.size() > 3 && ImGui::CalcTextSize(text.c_str()).x > maxW) text = text.substr(0, text.size() - 4) + "...";
        const ImVec2 tsz = ImGui::CalcTextSize(text.c_str());
        dl->AddText(ImVec2(at.x + (w - tsz.x) * 0.5f, at.y + h - tsz.y - 10.0f), ImGui::GetColorU32(ImGuiCol_Text), text.c_str());
        if (hovered) ImGui::SetTooltip("%s", tooltip ? tooltip : label.c_str());
        ImGui::PopID();
        return pressed;
    }

    // va poniendo las tarjetas en filas
    struct Flow {
        float right;
        bool first = true;
        Flow() { right = ImGui::GetWindowPos().x + ImGui::GetWindowContentRegionMax().x; }
        void next() {
            if (!first) {
                ImGui::SameLine();
                if (ImGui::GetCursorScreenPos().x + 92.0f > right) ImGui::NewLine();
            }
            first = false;
        }
    };

    const ImVec4 BLUE(0.10f, 0.65f, 1.0f, 1.0f), MINT(0.50f, 0.97f, 0.77f, 1.0f), YELLOW(1.0f, 0.83f, 0.23f, 1.0f), PINK(1.0f, 0.45f, 0.65f, 1.0f);

    void entriesTab(Project* project, HierarchyWindow* hierarchy, const std::vector<const char*>& submenus, bool topLevel, const ImVec4& color) {
        const SceneProject* scene = project->getSelectedScene();
        if (!scene) {
            ImGui::TextDisabled("Abre una escena en el Tablero para poner cosas.");
            return;
        }
        Flow flow;
        int n = 0;
        for (const CreateMenuEntry& entry : HierarchyWindow::getCreateMenuEntries()) {
            bool match = topLevel && entry.submenu == nullptr;
            for (const char* sm : submenus) {
                if (entry.submenu && (std::strcmp(entry.submenu, sm) == 0 || std::strncmp(entry.submenu, sm, std::strlen(sm)) == 0 && entry.submenu[std::strlen(sm)] == '/')) match = true;
            }
            if (!match || !HierarchyWindow::isCreateEntryAvailable(entry, scene->sceneType)) continue;
            if (entry.type == EntityCreationType::EMPTY) continue;   // "Crear vacío" queda en la Jerarquía
            flow.next();
            const std::string label = ForjaIdioma::translate(entry.label);
            if (tile(std::to_string(n++).c_str(), entry.icon ? entry.icon : ICON_FA_CUBE, label, color) && hierarchy) {
                hierarchy->createGameObject(entry);
            }
        }
        if (n == 0) ImGui::TextDisabled("No hay nada de esto para este tipo de escena.");
    }

    void drawResources(Project* project, HierarchyWindow* hierarchy) {
        if (!resourcesFlag()) return;
        dockNextTo(ProjectWindow::WINDOW_NAME);
        bool open = true;
        if (ImGui::Begin(ForjaPanels::RESOURCES_WINDOW, &open)) {
            if (ImGui::BeginTabBar("##forjaRecursos")) {
                if (ImGui::BeginTabItem(ICON_FA_CUBE " Formas")) { entriesTab(project, hierarchy, {"3D Object"}, false, BLUE); ImGui::EndTabItem(); }
                if (ImGui::BeginTabItem(ICON_FA_LIGHTBULB " Luces")) { entriesTab(project, hierarchy, {"Light"}, false, YELLOW); ImGui::EndTabItem(); }
                if (ImGui::BeginTabItem(ICON_FA_FIRE " Efectos")) { entriesTab(project, hierarchy, {"Effects"}, false, PINK); ImGui::EndTabItem(); }
                if (ImGui::BeginTabItem(ICON_FA_SQUARE " 2D")) { entriesTab(project, hierarchy, {"2D Object"}, false, MINT); ImGui::EndTabItem(); }
                if (ImGui::BeginTabItem(ICON_FA_TABLE_COLUMNS " Interfaz")) { entriesTab(project, hierarchy, {"UI"}, false, MINT); ImGui::EndTabItem(); }
                if (ImGui::BeginTabItem(ICON_FA_CAMERA " Otros")) { entriesTab(project, hierarchy, {"Audio", "Video", "Physics", "Tween"}, true, BLUE); ImGui::EndTabItem(); }
                if (ImGui::BeginTabItem(ICON_FA_PERSON " Modelos")) {
                    FileScan& files = scan(project);
                    if (files.models.empty()) ImGui::TextDisabled("Arrastra tus modelos (.glb, .gltf, .fbx, .obj) a la ventana Proyecto y aparecen aquí.");
                    Flow flow;
                    for (size_t i = 0; i < files.models.size(); i++) {
                        flow.next();
                        const fs::path& path = files.models[i];
                        const bool prefab = path.extension() == ".prefab";
                        if (tile(("m" + std::to_string(i)).c_str(), prefab ? ICON_FA_CUBES : ICON_FA_PERSON, FileUtils::pathToUtf8(path.stem()), prefab ? MINT : BLUE,
                                 FileUtils::pathToUtf8(path.lexically_relative(files.root)).c_str()) && hierarchy && project->getSelectedScene()) {
                            hierarchy->instantiateFiles({FileUtils::pathToUtf8(path)});
                        }
                    }
                    ImGui::EndTabItem();
                }
                if (ImGui::BeginTabItem(ICON_FA_PUZZLE_PIECE " Bloques")) {
                    FileScan& files = scan(project);
                    Flow flow;
                    flow.next();
                    if (tile("nuevo", ICON_FA_PLUS, "Nuevos", MINT, "Crear un script de bloques nuevo")) ForjaCreate::start(project, ForjaCreate::Kind::Blocks3D, project->getLuaPath());
                    for (size_t i = 0; i < files.blocks.size(); i++) {
                        flow.next();
                        const fs::path& path = files.blocks[i];
                        if (tile(("b" + std::to_string(i)).c_str(), ICON_FA_PUZZLE_PIECE, FileUtils::pathToUtf8(path.stem()), YELLOW,
                                 (FileUtils::pathToUtf8(path.filename()) + ": tócalo para abrirlo. Para usarlo, pon " + FileUtils::pathToUtf8(path.stem()) + ".lua en el objeto (Agregar componente > Script)").c_str())) {
                            ForjaBlocksWindow::open(project, path);
                        }
                    }
                    ImGui::EndTabItem();
                }
                ImGui::EndTabBar();
            }
        }
        ImGui::End();
        if (!open) ForjaPanels::setResourcesOpen(false);
    }

    void drawBoard(Project* project) {
        if (!boardFlag()) return;
        dockNextTo("Game");
        bool open = true;
        if (ImGui::Begin(ForjaPanels::BOARD_WINDOW, &open)) {
            ImGui::TextUnformatted("Escenas del juego");
            ImGui::SameLine();
            ImGui::TextDisabled("(toca una para abrirla)");
            if (ImGui::Button(ICON_FA_PLUS " Escena 3D")) project->createNewScene("Escena 3D", SceneType::SCENE_3D);
            ImGui::SameLine();
            if (ImGui::Button(ICON_FA_PLUS " Escena 2D")) project->createNewScene("Escena 2D", SceneType::SCENE_2D);
            ImGui::SameLine();
            if (ImGui::Button(ICON_FA_PLUS " Interfaz")) project->createNewScene("Interfaz", SceneType::SCENE_UI);
            ImGui::Separator();
            const SceneProject* current = project->getSelectedScene();
            FileScan& files = scan(project);
            if (files.scenes.empty()) ImGui::TextDisabled("Todavía no hay escenas guardadas. Crea una y guárdala con Ctrl+S.");
            Flow flow;
            for (size_t i = 0; i < files.scenes.size(); i++) {
                flow.next();
                const fs::path& path = files.scenes[i];
                const bool isCurrent = current && current->filepath == path;
                if (tile(("s" + std::to_string(i)).c_str(), isCurrent ? ICON_FA_PLAY : ICON_FA_MAP, FileUtils::pathToUtf8(path.stem()), isCurrent ? MINT : BLUE,
                         (FileUtils::pathToUtf8(path.lexically_relative(files.root)) + (isCurrent ? " (abierta)" : "")).c_str()) && !isCurrent) {
                    project->openScene(path);
                }
            }
        }
        ImGui::End();
        if (!open) ForjaPanels::setBoardOpen(false);
    }

}

void ForjaPanels::draw(Project* project, HierarchyWindow* hierarchy) {
    if (!project || project->getProjectPath().empty()) return;
    drawBoard(project);
    drawResources(project, hierarchy);
}

bool ForjaPanels::resourcesOpen() { return resourcesFlag(); }
void ForjaPanels::setResourcesOpen(bool open) {
    resourcesFlag() = open;
    ForjaIdioma::setPref("panel_recursos", open ? "1" : "0");
}
bool ForjaPanels::boardOpen() { return boardFlag(); }
void ForjaPanels::setBoardOpen(bool open) {
    boardFlag() = open;
    ForjaIdioma::setPref("panel_tablero", open ? "1" : "0");
}
