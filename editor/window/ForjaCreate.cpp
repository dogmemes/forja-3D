// Forja 3D: ver ForjaCreate.h
// SPDX-License-Identifier: MIT

#include "ForjaCreate.h"
#include "ForjaBlocksEditor.h"
#include "ForjaBlocksWindow.h"

#include "App.h"
#include "Backend.h"
#include "DocumentFile.h"
#include "Out.h"
#include "Project.h"
#include "util/FileUtils.h"
#include "util/ForjaScripts.h"
#include "util/ForjaIdioma.h"
#include "window/CodeEditor.h"

#include "external/IconsFontAwesome6.h"
#include "imgui.h"

#include <cstdio>
#include <string>

using namespace jasperengine;
using namespace jasperengine::editor;
namespace fs = std::filesystem;

namespace {

    struct KindInfo {
        ForjaCreate::Kind kind;
        const char* label;
        const char* extension;
        const char* base;
    };

    constexpr KindInfo KINDS[] = {
        {ForjaCreate::Kind::Blocks3D, ICON_FA_PUZZLE_PIECE " Bloques (juego 3D)", ".bloques", "NuevosBloques"},
        {ForjaCreate::Kind::Blocks2D, ICON_FA_PUZZLE_PIECE " Bloques (juego 2D)", ".bloques", "NuevosBloques"},
        {ForjaCreate::Kind::CSharp, ICON_FA_FILE_CODE " Script C# (Forja)", ".cs", "NuevoScript"},
        {ForjaCreate::Kind::Python, ICON_FA_FILE_CODE " Script Python", ".py", "NuevoScript"},
        {ForjaCreate::Kind::Java, ICON_FA_FILE_CODE " Script Java", ".java", "NuevoScript"},
        {ForjaCreate::Kind::Cpp, ICON_FA_FILE_CODE " Script C++ (Forja)", ".fcpp", "NuevoScript"},
    };

    const KindInfo& info(ForjaCreate::Kind kind) {
        for (const KindInfo& k : KINDS) if (k.kind == kind) return k;
        return KINDS[0];
    }

    std::string replaceAll(std::string text, const std::string& from, const std::string& to) {
        for (size_t at = text.find(from); at != std::string::npos; at = text.find(from, at + to.size())) text.replace(at, from.size(), to);
        return text;
    }

    std::string templateText(ForjaCreate::Kind kind, const std::string& name) {
        switch (kind) {
            case ForjaCreate::Kind::CSharp: return replaceAll(R"(using UnityEngine;

public class $NAME : MonoBehaviour
{
    public float velocidad = 5f;

    void Start()
    {
        Debug.Log("Hola, soy " + name);
    }

    void Update()
    {
        float h = Input.GetAxis("Horizontal");
        transform.Translate(h * velocidad * Time.deltaTime, 0, 0);
    }
}
)", "$NAME", name);
            case ForjaCreate::Kind::Python: return replaceAll(R"(class $NAME(MonoBehaviour):
    velocidad = 5.0

    def start(self):
        print("Hola, soy", self.name)

    def update(self):
        h = Input.GetAxis("Horizontal")
        self.transform.Translate(h * self.velocidad * Time.deltaTime, 0, 0)
)", "$NAME", name);
            case ForjaCreate::Kind::Java: return replaceAll(R"(public class $NAME extends MonoBehaviour {
    public float velocidad = 5f;

    void Start() {
        System.out.println("Hola, soy " + name);
    }

    void Update() {
        float h = Input.GetAxis("Horizontal");
        transform.Translate(h * velocidad * Time.deltaTime, 0, 0);
    }
}
)", "$NAME", name);
            case ForjaCreate::Kind::Cpp: return replaceAll(R"(class $NAME : public MonoBehaviour {
public:
    float velocidad = 5.0f;

    void Start() override {
        cout << "Hola, soy " << name << endl;
    }

    void Update() override {
        float h = Input::GetAxis("Horizontal");
        transform->Translate(h * velocidad * Time::deltaTime, 0, 0);
    }
};
)", "$NAME", name);
            case ForjaCreate::Kind::Blocks3D: return ForjaBlocksEditor::newFileText(false);
            case ForjaCreate::Kind::Blocks2D: return ForjaBlocksEditor::newFileText(true);
        }
        return std::string();
    }

    bool validName(const std::string& name) {
        if (name.empty() || (name[0] >= '0' && name[0] <= '9')) return false;
        for (char c : name) {
            if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_')) return false;
        }
        return true;
    }

    struct Pending {
        bool open = false;
        bool focus = false;
        ForjaCreate::Kind kind = ForjaCreate::Kind::CSharp;
        fs::path directory;
        char name[128] = {};
        std::string error;
    };

    Pending& pending() {
        static Pending p;
        return p;
    }

    fs::path fileFor(const Pending& p) { return p.directory / FileUtils::pathFromUtf8(std::string(p.name) + info(p.kind).extension); }

    bool create(Project* project, Pending& p) {
        const std::string name = p.name;
        if (!validName(name)) {
            p.error = "El nombre es el de la clase: letras, números y _, sin empezar con número ni usar espacios.";
            return false;
        }
        const fs::path file = fileFor(p);
        std::error_code ec;
        if (fs::exists(file, ec)) {
            p.error = FileUtils::pathToUtf8(file.filename()) + " ya existe aquí.";
            return false;
        }
        if (!DocumentFiles::write(file, templateText(p.kind, name)).ok()) {
            p.error = "No se pudo escribir " + FileUtils::pathToUtf8(file) + ".";
            return false;
        }
        fs::path output;
        std::string error;
        if (project && !ForjaScripts::convert(*project, file, output, error) && !error.empty()) Out::error("Forja: %s", error.c_str());
        // se abre al tiro: los bloques en su editor, el código en el editor de código
        if (p.kind == ForjaCreate::Kind::Blocks3D || p.kind == ForjaCreate::Kind::Blocks2D) {
            ForjaBlocksWindow::open(project, file);
        } else if (CodeEditor* code = Backend::getApp().getCodeEditor()) {
            code->openFile(file.string());
        }
        Out::info("Forja: creado %s (el %s de al lado es el que se pone en los objetos)", FileUtils::pathToUtf8(file.filename()).c_str(),
                  FileUtils::pathToUtf8(file.stem()).append(".lua").c_str());
        return true;
    }

}

bool ForjaCreate::otherLanguages() { return ForjaIdioma::pref("otros_lenguajes", "0") == "1"; }

void ForjaCreate::setOtherLanguages(bool on) { ForjaIdioma::setPref("otros_lenguajes", on ? "1" : "0"); }

void ForjaCreate::menuItems(Project* project, const fs::path& directory, const std::string& refusal) {
    const bool others = otherLanguages();
    for (const KindInfo& k : KINDS) {
        const bool blocks = k.kind == Kind::Blocks3D || k.kind == Kind::Blocks2D;
        if (!blocks && !others) continue;
        if (k.kind == Kind::Python || k.kind == Kind::CSharp) ImGui::Separator();
        if (ImGui::MenuItem(k.label, nullptr, false, refusal.empty())) {
            start(project, k.kind, directory);
            ImGui::CloseCurrentPopup();
        }
        if (!refusal.empty()) ImGui::SetItemTooltip("%s", refusal.c_str());
    }
}

void ForjaCreate::start(Project* project, Kind kind, const fs::path& directory) {
    Pending& p = pending();
    p = Pending();
    p.open = true;
    p.focus = true;
    p.kind = kind;
    p.directory = directory.empty() && project ? project->getLuaPath() : directory;
    std::string name = info(kind).base;
    for (int n = 2; ; n++) {
        std::snprintf(p.name, sizeof(p.name), "%s", name.c_str());
        std::error_code ec;
        if (!fs::exists(fileFor(p), ec) || n > 9999) break;
        name = std::string(info(kind).base) + std::to_string(n);
    }
}

void ForjaCreate::draw(Project* project) {
    Pending& p = pending();
    if (!p.open) return;
    const char* title = (p.kind == ForjaCreate::Kind::Blocks3D || p.kind == ForjaCreate::Kind::Blocks2D) ? "Nuevos bloques###ForjaCreate" : "Nuevo script###ForjaCreate";
    if (!ImGui::IsPopupOpen(title)) {
        ImGui::OpenPopup(title);
        ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    }
    if (!ImGui::BeginPopupModal(title, &p.open, ImGuiWindowFlags_AlwaysAutoResize)) {
        if (!p.open) p = Pending();
        return;
    }
    ImGui::TextUnformatted(info(p.kind).label);
    ImGui::TextDisabled("Nombre (es el nombre de la clase):");
    ImGui::SetNextItemWidth(340.0f);
    if (p.focus) {
        ImGui::SetKeyboardFocusHere();
        p.focus = false;
    }
    bool go = ImGui::InputText("##forjaName", p.name, sizeof(p.name), ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll);
    ImGui::TextDisabled("en %s", FileUtils::pathToUtf8(p.directory.filename()).c_str());
    if (!p.error.empty()) {
        ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + 340.0f);
        ImGui::TextColored(ImVec4(0.95f, 0.45f, 0.4f, 1.0f), "%s", p.error.c_str());
        ImGui::PopTextWrapPos();
    }
    ImGui::Spacing();
    if (ImGui::Button("Crear", ImVec2(120, 0))) go = true;
    ImGui::SameLine();
    if (ImGui::Button("Cancelar", ImVec2(120, 0)) || ImGui::IsKeyPressed(ImGuiKey_Escape)) {
        p = Pending();
        ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
        return;
    }
    if (go && create(project, p)) {
        p = Pending();
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
}

int ForjaCreate::convertAll(Project& project) {
    const fs::path root = project.getLuaPath();
    std::error_code ec;
    int ok = 0, bad = 0;
    for (fs::recursive_directory_iterator it(root, fs::directory_options::skip_permission_denied, ec), end; it != end; it.increment(ec)) {
        if (ec) break;
        const fs::path& path = it->path();
        if (it->is_directory(ec) && !path.filename().empty() && path.filename().string()[0] == '.') {
            it.disable_recursion_pending();
            continue;
        }
        if (!it->is_regular_file(ec) || !ForjaScripts::isSource(path)) continue;
        fs::path output;
        std::string error;
        if (ForjaScripts::convert(project, path, output, error)) ok++;
        else {
            bad++;
            Out::error("Forja: %s", error.c_str());
        }
    }
    Out::info("Forja: %d scripts convertidos, %d con errores", ok, bad);
    return ok;
}
