// Forja 3D: ver ForjaBlocksWindow.h
// SPDX-License-Identifier: MIT

#include "ForjaBlocksWindow.h"
#include "ForjaBlocksEditor.h"

#include "DocumentFile.h"
#include "Out.h"
#include "Project.h"
#include "util/FileUtils.h"
#include "util/ForjaScripts.h"
#include "util/ProjectChecks.h"

#include "imgui.h"

#include <memory>
#include <vector>

using namespace jasperengine;
using namespace jasperengine::editor;
namespace fs = std::filesystem;

namespace {

    struct OpenBlocks {
        std::unique_ptr<ForjaBlocksEditor> editor;
        fs::path path;
        bool open = true;
        bool focus = true;
        fs::file_time_type stamp{};
    };

    std::vector<OpenBlocks>& windows() {
        static std::vector<OpenBlocks> list;
        return list;
    }

    Project* currentProject = nullptr;

    fs::file_time_type stampOf(const fs::path& path) {
        std::error_code ec;
        const auto t = fs::last_write_time(path, ec);
        return ec ? fs::file_time_type{} : t;
    }

    bool saveBlocks(const fs::path& path, const std::string& text) {
        const io::WriteResult written = DocumentFiles::write(path, text);
        if (!written.ok()) {
            Out::error(DocumentFiles::saveFailureMessage(path, written));
            return false;
        }
        // se convierte al tiro (el observador de archivos también lo haría, pero puede estar apagado)
        if (currentProject) {
            fs::path output;
            std::string error;
            if (!ForjaScripts::convert(*currentProject, path, output, error) && !error.empty()) Out::error("Forja: %s", error.c_str());
        }
        return true;
    }

    std::string generate(const std::string& json, const std::string& className, const std::string& lang) {
        std::string out, message;
        int line = 0;
        if (ForjaScripts::compileText(json, lang == "cs" ? "bloques-cs" : "bloques", className, out, line, message)) return out;
        return (lang == "cs" ? "// error: " : "-- error: ") + message;
    }

}

void ForjaBlocksWindow::open(Project* project, const fs::path& path) {
    currentProject = project;
    const fs::path normal = path.lexically_normal();
    for (OpenBlocks& w : windows()) {
        if (w.path == normal) {
            w.open = true;
            w.focus = true;
            return;
        }
    }
    std::string text;
    if (!ProjectChecks::readFile(normal, text)) {
        Out::error("Forja: no se pudo leer %s", FileUtils::pathToUtf8(normal).c_str());
        return;
    }
    OpenBlocks w;
    w.path = normal;
    w.stamp = stampOf(normal);
    w.editor = std::make_unique<ForjaBlocksEditor>(
        FileUtils::pathToUtf8(normal), text,
        [normal](const std::string&, const std::string& t) { return saveBlocks(normal, t); },
        generate);
    windows().push_back(std::move(w));
}

bool ForjaBlocksWindow::createFile(const fs::path& path, bool is2D) {
    std::error_code ec;
    if (fs::exists(path, ec)) return false;
    return DocumentFiles::write(path, ForjaBlocksEditor::newFileText(is2D)).ok();
}

void ForjaBlocksWindow::draw(Project* project) {
    currentProject = project;
    auto& list = windows();
    for (size_t i = 0; i < list.size();) {
        OpenBlocks& w = list[i];
        // otro programa cambió el archivo
        const auto stamp = stampOf(w.path);
        if (stamp != w.stamp) {
            w.stamp = stamp;
            std::string text;
            if (ProjectChecks::readFile(w.path, text)) w.editor->reloadFrom(text);
        }
        const std::string id = w.editor->title() + "###forjablocks" + FileUtils::pathToUtf8(w.path);
        ImGui::SetNextWindowSize(ImVec2(980, 640), ImGuiCond_FirstUseEver);
        if (w.focus) {
            ImGui::SetNextWindowFocus();
            w.focus = false;
        }
        if (ImGui::Begin(id.c_str(), &w.open, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse)) {
            w.editor->draw();
        }
        ImGui::End();
        if (w.editor->isDirty() && !w.open) w.editor->save();
        // lo que guardó el propio editor no cuenta como cambio de afuera
        if (!w.editor->isDirty()) w.stamp = stampOf(w.path);
        if (!w.open) list.erase(list.begin() + static_cast<long>(i));
        else ++i;
    }
}
