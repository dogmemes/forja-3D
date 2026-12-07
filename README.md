<h1 align="center"><img src="arte/forja3d-logo.svg" alt="" height="110"><br>Forja 3D</h1>

<p align="center"><strong>El hermano en 3D de <a href="https://github.com/dogmemes/forja-2D">Forja 2D</a>: la misma forma de trabajar, ahora en tres dimensiones.<br>Hecho desde cero en C++, sin motores de otros.</strong></p>

<p align="center">
  <a href="https://github.com/dogmemes/forja-3D/actions/workflows/windows.yml"><img alt="Compilación" src="https://github.com/dogmemes/forja-3D/actions/workflows/windows.yml/badge.svg?branch=main"></a>
  <img alt="Windows" src="https://img.shields.io/badge/editor-Windows-1aa7ff">
  <img alt="En español" src="https://img.shields.io/badge/idioma-espa%C3%B1ol-ffd43b">
</p>

<p align="center"><img src="docs/editor-mapa.png" alt="El editor de mapas de Forja 3D" width="90%"></p>

> [!NOTE]
> Forja 3D va por la **etapa 1**: se ve y se usa como Forja 2D, y ya se arman mapas en 3D. Probar el juego, los bloques de programación y tus modelos llegan en las siguientes etapas.

## Descargar
En [Actions](https://github.com/dogmemes/forja-3D/actions/workflows/windows.yml), abre la última compilación con ✅ y descarga **Forja3D-Windows**. Es un solo `Forja3D.exe`, no se instala.

## Cómo se ve
### Proyectos
Tus juegos con su vista en 3D, buscador, abrir carpeta y borrar (va a la papelera). Cada juego se guarda en `Documentos\Forja 3D\<nombre>`.
<p align="center"><img src="docs/proyectos.png" alt="Proyectos" width="90%"></p>

### Nuevo proyecto
Plantillas con su vista en 3D: **Plataformas 3D**, **Primera persona** y **Vista desde arriba**, cada una con nivel de ejemplo o vacía.
<p align="center"><img src="docs/nuevo-proyecto.png" alt="Nuevo proyecto" width="90%"></p>

### Tablero
Las escenas del juego como tarjetas, igual que los mapas de Forja 2D.
<p align="center"><img src="docs/tablero.png" alt="Tablero" width="90%"></p>

### Editor de mapas
Como en Forja 2D: abajo el panel **Tile / Deco / Actor / Prop / Item / Weapon**, a la derecha **Ajustes, Datos, UI, Guardar y Probar**, y las herramientas elegir, mano y goma. Tocas un tile y pintas bloques en 3D; tocas un actor u objeto y lo pones en el mundo.
<p align="center"><img src="docs/vista-arriba.png" alt="Vista desde arriba" width="90%"></p>

**Controles:** clic izquierdo pinta · clic derecho y arrastrar gira · rueda acerca · WASD/flechas mueven · Q/E bajan y suben · Ctrl+Z / Ctrl+Y / Ctrl+S.

## Etapas
| Etapa | Qué trae |
|---|---|
| **1 (lista)** | Pantallas como Forja 2D (proyectos, nuevo proyecto, tablero, editor), mapas de bloques en 3D, actores y objetos, deshacer, guardar |
| 2 | **Probar**: jugar plataformas 3D, primera persona y vista desde arriba, con jugador, enemigos, monedas, vida y meta |
| 3 | **Bloques de Forja** para programar, Datos (variables) e interfaz del juego (HUD, menús) |
| 4 | **Tus modelos** (.glb, .gltf, .obj) con texturas y animaciones; editor de objetos y de dibujos |
| 5 | Luces y sombras de verdad, agua, partículas, cielo, sonido |
| 6 | Exportar tu juego a .exe, y más |

## Compilar
- **Windows**: `cmake -S . -B build` y `cmake --build build --config Release` (Visual Studio 2022 o más nuevo). También con MinGW.
- **Linux** (para probar): `sh build_linux.sh`.
- Las letras, íconos y dibujos van dentro del programa (`src/gen/assets.h`); si cambias algo de `arte/` o `tools/icons/`, corre `python3 tools/gen_assets.py` (necesita Pillow y rsvg-convert).

## Créditos
Todo el código, los íconos y los dibujos son de Forja (de Forja 2D). La letra es [Roboto](https://fonts.google.com/specimen/Roboto), con licencia SIL Open Font License (`tools/Roboto-OFL.txt`).

© alias. Todos los derechos reservados, salvo que se indique otra cosa.
