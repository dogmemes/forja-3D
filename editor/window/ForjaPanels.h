// Forja 3D: paneles al estilo de Forja 2D.
// - Recursos: abajo, con pestañas (Formas, Luces, Efectos, 2D, Interfaz, Otros, Modelos, Bloques);
//   se toca un recurso y aparece en la escena.
// - Tablero: las escenas del proyecto como tarjetas; se toca una para abrirla.
// SPDX-License-Identifier: MIT

#pragma once

namespace jasperengine::editor {

    class Project;
    class HierarchyWindow;

    class ForjaPanels {
    public:
        static void draw(Project* project, HierarchyWindow* hierarchy);
        static bool resourcesOpen();
        static void setResourcesOpen(bool open);
        static bool boardOpen();
        static void setBoardOpen(bool open);

        // botones grandes en la barra de arriba (Bloques, Recursos, Tablero)
        static void toolbarButtons(float rowHeight);
        static constexpr const char* RESOURCES_WINDOW = "Recursos###ForjaRecursos";
        static constexpr const char* BOARD_WINDOW = "Tablero###ForjaTablero";
    };

}
