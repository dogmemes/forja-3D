// Forja 3D: el editor de bloques de Forja (archivos .bloques). Bloques de colores que se arrastran,
// disparadores ("Al empezar", "Cada cuadro", "Al chocar"...) y huecos para valores. Al guardar, el
// editor convierte los bloques a C# estilo Unity y de ahí a Lua (ForjaLang), como los demás scripts de Forja.
// Esta clase solo dibuja y edita: guardar y convertir llegan como funciones (ver ForjaBlocksWindow).
// SPDX-License-Identifier: MIT

#pragma once

#include "json.hpp"

#include <functional>
#include <map>
#include <string>
#include <vector>

namespace jasperengine::editor {

    class ForjaBlocksEditor {
    public:
        using Json = nlohmann::json;
        // guarda el texto; false si no se pudo
        using SaveFn = std::function<bool(const std::string& path, const std::string& text)>;
        // código generado: lang "cs" o "lua"; devuelve el código o "// error: ..."
        using GenerateFn = std::function<std::string(const std::string& json, const std::string& className, const std::string& lang)>;

        ForjaBlocksEditor(std::string path, std::string text, SaveFn save, GenerateFn generate);

        // dibuja dentro de la ventana actual (sin Begin/End)
        void draw();
        // título de la pestaña: "Jugador.bloques" (con * si hay cambios sin guardar)
        std::string title() const;
        const std::string& path() const { return filePath; }
        bool isDirty() const { return dirty; }
        bool save();
        // el archivo cambió en el disco (otro programa): se vuelve a leer si no hay cambios propios
        void reloadFrom(const std::string& text);

        static std::string newFileText(bool is2D);

    private:
        std::string filePath;
        std::string className;
        Json doc;
        SaveFn saveFn;
        GenerateFn generateFn;
        bool dirty = false;
        float changedAt = -1.0f;           // para guardar solo 1 s después del último cambio
        std::vector<std::string> undoStack, redoStack;
        std::string beforeEdit;            // el documento antes de la edición en curso (para deshacer)
        std::string selected;              // ruta JSON del bloque elegido ("/triggers/0/body/2")
        std::string selectedList;          // lista elegida (para poner bloques nuevos)
        std::string category = "Movimiento";
        std::string codeLang;              // "" (bloques), "cs" o "lua"
        std::string codeText;
        Json clipboard;
        std::map<std::string, std::pair<float, float>> sizes;   // tamaño del bloque en el cuadro anterior
        std::vector<std::function<void()>> pending;   // cambios de estructura: al final del cuadro

        bool is2D() const;
        void changed();
        void pushUndo();
        void undo();
        void redo();

        void drawToolbar();
        void drawPalette();
        void drawCanvas();
        void drawTrigger(size_t index);
        void drawList(const std::string& listPath, int depth);
        void drawStatement(const std::string& listPath, size_t index, int depth);
        void drawTemplate(Json& node, const std::string& tpl, const std::string& nodePath);
        void dropZone(const std::string& listPath, size_t index, float width);
        bool slot(Json& value, const std::string& id);
        void exprMenu(Json& value);
        void statementMenu(const std::string& listPath, size_t index);
        void triggerMenu(size_t index);
        void insertNew(const Json& node);
        void addTrigger(const std::string& kind);
        void move(const std::string& fromPath, const std::string& toList, size_t toIndex);
        void drawCode();
    };

}
