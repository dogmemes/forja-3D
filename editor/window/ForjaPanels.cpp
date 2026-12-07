// Forja 3D: ver ForjaPanels.h
// SPDX-License-Identifier: MIT

#include "ForjaPanels.h"
#include "ForjaBlocksWindow.h"
#include "ForjaCreate.h"
#include "HierarchyWindow.h"
#include "ProjectWindow.h"

#include "Project.h"
#include "DocumentFile.h"
#include "Out.h"
#include "util/ScriptAttach.h"
#include "resources/forja/ForjaComponentes_lua.h"
#include "util/FileUtils.h"
#include "util/ForjaIdioma.h"

#include "external/IconsFontAwesome6.h"
#include "imgui.h"
#include "imgui_internal.h"

#include <algorithm>
#include <fstream>
#include <iterator>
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

    // pedidos de los botones de la barra: mostrar la ventana al frente y abrir una pestaña
    bool focusResources = true, focusBoard = false;
    const char* selectTab = nullptr;

    // se acopla junto a otra ventana (Proyecto abajo, Juego arriba) si está suelta o nunca se mostró;
    // si la otra no está acoplada, aparece flotando en el medio. Una vez por sesión: después el usuario manda
    void dockNextTo(const char* self, const char* other, bool& done) {
        if (done) return;
        ImGuiWindow* target = ImGui::FindWindowByName(other);
        if (!target) return;   // la otra todavía no se dibujó: se prueba el próximo cuadro
        done = true;
        ImGuiWindow* me = ImGui::FindWindowByName(self);
        if (target->DockId && (!me || me->DockId == 0)) ImGui::SetNextWindowDockID(target->DockId, ImGuiCond_Always);
        else if (!me) {
            const ImGuiViewport* vp = ImGui::GetMainViewport();
            ImGui::SetNextWindowPos(ImVec2(vp->WorkPos.x + vp->WorkSize.x * 0.5f, vp->WorkPos.y + vp->WorkSize.y * 0.7f), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
            ImGui::SetNextWindowSize(ImVec2(820, 260), ImGuiCond_Always);
        }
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

    // ---------- componentes de Forja (como en Forja 2D: jugador, enemigo, vida, moneda...) ----------
    struct ComponentInfo { const char* name; const char* label; const char* icon; const char* help; };
    constexpr ComponentInfo COMPONENTS[] = {
        {"ForjaJugador", "Jugador", ICON_FA_PERSON_RUNNING, "Lo controlas tú: flechas o WASD para moverte y Espacio para saltar (con Rigidbody usa la física)."},
        {"ForjaVida", "Vida", ICON_FA_HEART, "Vida del objeto. Los enemigos le quitan; al llegar a 0 el jugador reinicia la escena y los demás desaparecen."},
        {"ForjaEnemigo", "Enemigo", ICON_FA_SKULL, "Persigue al jugador cuando está cerca y le quita vida al tocarlo."},
        {"ForjaMoneda", "Moneda", ICON_FA_COINS, "Gira; cuando el jugador la toca suma puntos y desaparece."},
        {"ForjaMeta", "Meta", ICON_FA_FLAG_CHECKERED, "Al tocarla el jugador gana y pasa a la escena que escribas."},
        {"ForjaPlataformaMovil", "Plataforma móvil", ICON_FA_ARROWS_LEFT_RIGHT, "Va y viene sola."},
        {"ForjaCamaraSigue", "Cámara que sigue", ICON_FA_VIDEO, "Ponla en la cámara: sigue al jugador desde atrás y arriba."},
        {"ForjaGirar", "Girar", ICON_FA_ROTATE, "Gira sin parar."},
    };

    const char* componentLua(const char* name) {
        for (const ForjaComponentSource& c : kForjaComponents) if (std::strcmp(c.name, name) == 0) return c.lua;
        return nullptr;
    }

    // escribe el componente en Lua/_forja/ (una carpeta que la ventana Proyecto no muestra) si falta o cambió
    fs::path componentFile(Project* project, const char* name) {
        const char* lua = componentLua(name);
        if (!lua || project->getLuaPath().empty()) return {};
        const fs::path file = project->getLuaPath() / "_forja" / (std::string(name) + ".lua");
        std::string current;
        std::error_code ec;
        if (fs::exists(file, ec)) {
            std::ifstream in(file, std::ios::binary);
            current.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
        }
        if (current != lua) {
            fs::create_directories(file.parent_path(), ec);
            if (!DocumentFiles::write(file, lua).ok()) return {};
        }
        return file;
    }

    void componentsTab(Project* project) {
        SceneProject* scene = project->getSelectedScene();
        const std::vector<Entity> selected = scene ? project->getSelectedEntities(project->getSelectedSceneId()) : std::vector<Entity>();
        if (selected.empty()) ImGui::TextDisabled("Elige un objeto en la escena o en la Jerarquía y toca un componente para ponérselo.");
        else ImGui::TextDisabled("Toca un componente para ponérselo a lo que tienes elegido (%d). Sus valores se cambian en el Inspector.", (int)selected.size());
        Flow flow;
        int i = 0;
        for (const ComponentInfo& c : COMPONENTS) {
            flow.next();
            const ImVec4 color = i % 3 == 0 ? BLUE : (i % 3 == 1 ? MINT : YELLOW);
            if (tile(("c" + std::to_string(i++)).c_str(), c.icon, c.label, color, c.help) && scene && !selected.empty()) {
                const fs::path file = componentFile(project, c.name);
                if (file.empty()) Out::error("Forja: no se pudo preparar el componente %s", c.label);
                else ScriptAttach::attachFile(project, scene, selected, file);
            }
        }
    }

    bool tabItem(const char* label, const char* key) {
        const bool select = selectTab && std::strcmp(selectTab, key) == 0;
        const bool open = ImGui::BeginTabItem(label, nullptr, select ? ImGuiTabItemFlags_SetSelected : 0);
        if (select) selectTab = nullptr;
        return open;
    }

    void drawResources(Project* project, HierarchyWindow* hierarchy) {
        if (!resourcesFlag()) return;
        static bool docked = false;
        dockNextTo(ForjaPanels::RESOURCES_WINDOW, ProjectWindow::WINDOW_NAME, docked);
        if (focusResources && docked) {
            ImGui::SetNextWindowFocus();
            focusResources = false;
        }
        bool open = true;
        if (ImGui::Begin(ForjaPanels::RESOURCES_WINDOW, &open)) {
            if (ImGui::BeginTabBar("##forjaRecursos")) {
                if (tabItem(ICON_FA_STAR " Componentes", "componentes")) { componentsTab(project); ImGui::EndTabItem(); }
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
                if (tabItem(ICON_FA_PUZZLE_PIECE " Bloques", "bloques")) {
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
        static bool docked = false;
        dockNextTo(ForjaPanels::BOARD_WINDOW, "Game", docked);
        if (focusBoard && docked) {
            ImGui::SetNextWindowFocus();
            focusBoard = false;
        }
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

void ForjaPanels::toolbarButtons(float rowHeight) {
    // los botones de Forja: grandes, de color, como los de Forja 2D
    const auto button = [rowHeight](const char* label, const ImVec4& color, const char* tip) {
        ImGui::PushStyleColor(ImGuiCol_Button, color);
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(color.x * 0.85f + 0.15f, color.y * 0.85f + 0.15f, color.z * 0.85f + 0.15f, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.05f, 0.05f, 0.06f, 1.0f));
        const bool pressed = ImGui::Button(label, ImVec2(0.0f, rowHeight));
        ImGui::PopStyleColor(3);
        ImGui::SetItemTooltip("%s", tip);
        return pressed;
    };
    if (button(ICON_FA_PUZZLE_PIECE " Bloques", MINT, "Programa con bloques de colores: abre tus bloques o crea unos nuevos")) {
        setResourcesOpen(true);
        focusResources = true;
        selectTab = "bloques";
    }
    ImGui::SameLine(0.0f, 6.0f);
    if (button(ICON_FA_STAR " Recursos", ImVec4(1.0f, 0.83f, 0.23f, 1.0f), "Componentes, formas, luces, modelos...: toca uno y aparece en la escena")) {
        setResourcesOpen(true);
        focusResources = true;
        selectTab = "componentes";
    }
    ImGui::SameLine(0.0f, 6.0f);
    if (button(ICON_FA_MAP " Tablero", ImVec4(0.45f, 0.80f, 1.0f, 1.0f), "Tus escenas como tarjetas")) {
        setBoardOpen(true);
        focusBoard = true;
    }
}
