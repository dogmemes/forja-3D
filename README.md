<h1 align="center"><img src="editor/resources/icons/jasperengine-logo.svg" alt="" height="110"><br>Forja 3D</h1>

<p align="center">
  <strong>Haz juegos 2D y 3D en un editor tipo Unity, en español,<br>programando con bloques, C#, Python, Java, C++ o Lua.</strong>
</p>

<p align="center">
  <a href="https://github.com/dogmemes/forja-3D/actions/workflows/forja3d-windows.yml"><img alt="Compilación de Windows" src="https://github.com/dogmemes/forja-3D/actions/workflows/forja3d-windows.yml/badge.svg?branch=main"></a>
  <a href="LICENSE"><img alt="Licencia: MIT" src="https://img.shields.io/badge/licencia-MIT-blue.svg"></a>
</p>

> [!NOTE]
> Forja 3D está en desarrollo. Las descargas son compilaciones de prueba, todavía no una versión estable.

## Qué es Forja 3D

Forja 3D es el hermano en 3D de **Forja 2D**: el mismo estilo y la misma forma de programar, ahora con un motor completo para juegos 2D y 3D.

- **Se siente como Unity.** Jerarquía, Inspector, Proyecto, Consola, vistas de Escena y Juego, prefabs y deshacer en todo.
- **En español.** Menús, botones y ventanas en español (se cambia en *Forja > Editor en español*).
- **Programa como quieras:**
  - **Bloques de Forja**: bloques de colores que se arrastran, sin escribir código.
  - **C#** estilo Unity (`MonoBehaviour`, `Update`, `OnCollisionEnter`...).
  - **Python**, **Java** y **C++** con la misma API.
  - **Lua**, el lenguaje del motor, si quieres ir directo.
- **2D y 3D en un solo motor.** Sprites, tilemaps y luces 2D, o mallas PBR, terreno, sombras y física 3D.

<p align="center">
  <img src="docs/images/forja/editor-bloques.png" alt="El editor de bloques de Forja 3D" width="90%">
</p>

## Descargar

Ve a [Actions > Forja 3D (Windows)](https://github.com/dogmemes/forja-3D/actions/workflows/forja3d-windows.yml), abre la última compilación que terminó bien y descarga **Forja3D-windows-x64** en *Artifacts*, descomprímelo y abre `Forja3D.exe`.

## Cómo programar

Mira [docs/forja-3d.md](docs/forja-3d.md): cómo crear scripts en cada lenguaje, qué se puede usar y cómo funcionan los bloques.

## Créditos y licencia

Forja 3D está basado en [JasperEngine](https://github.com/Arakuma-Studio/JasperEngine) (Arakuma Studio), que a su vez está basado en [Doriax](https://github.com/doriaxengine/doriax) de Eduardo Doria y colaboradores. Los dos son de licencia MIT y sus avisos de copyright se mantienen en [LICENSE](LICENSE). El detalle de lo que cambió y de cada biblioteca incluida está en [NOTICE.md](NOTICE.md). La documentación original del motor está en [docs/README-jasperengine.md](docs/README-jasperengine.md).

Forja 3D se publica bajo la [licencia MIT](LICENSE). Las bibliotecas incluidas mantienen sus propias licencias.
