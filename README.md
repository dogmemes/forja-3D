<h1 align="center"><img src="arte/forja3d-logo.svg" alt="" height="110"><br>Forja 3D</h1>

<p align="center"><strong>El hermano en 3D de <a href="https://github.com/dogmemes/forja-2D">Forja 2D</a>: la misma forma de trabajar, ahora en tres dimensiones.<br>Hecho desde cero en C++, sin motores de otros.</strong></p>

<p align="center">
  <a href="https://github.com/dogmemes/forja-3D/actions/workflows/windows.yml"><img alt="Compilación" src="https://github.com/dogmemes/forja-3D/actions/workflows/windows.yml/badge.svg?branch=main"></a>
  <img alt="Windows" src="https://img.shields.io/badge/editor-Windows-1aa7ff">
  <img alt="En español" src="https://img.shields.io/badge/idioma-espa%C3%B1ol-ffd43b">
</p>

<p align="center"><img src="docs/editor-mapa.png" alt="El editor de mapas de Forja 3D" width="90%"></p>

> [!NOTE]
> Forja 3D **v1.3**: las 6 etapas están hechas. Mapas en 3D, Probar, Bloques de Forja, Datos, UI, **tus modelos 3D** (.glb .gltf .obj con texturas, huesos y animaciones), luces y sombras, agua, partículas, sonidos y **exportar tu juego a .exe**.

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

### Bloques de Forja
Toca el engranaje de cualquier recurso (héroe, slime, moneda...) y programa con bloques: a la izquierda las categorías **Eventos, Movimiento, Control, Datos, Apariencia y Escena**; arrastra un bloque amarillo de evento a la hoja y pega debajo lo que quieres que haga. Para borrar, arrastra el bloque de vuelta a la izquierda.
<p align="center"><img src="docs/bloques.png" alt="Bloques de Forja" width="90%"></p>

### Datos y UI
**Datos**: las variables del juego (monedas, vidas, puntos...) con su valor inicial. **UI**: lo que se ve encima del juego, un dibujo y un texto como `{monedas}`; se arrastran sobre el mapa para acomodarlos.
<p align="center"><img src="docs/datos.png" alt="Datos" width="45%"> <img src="docs/ui.png" alt="UI" width="45%"></p>

### Probar
El juego funcionando: plataformas 3D (pisa a los enemigos, junta monedas, llega a la bandera), primera persona y vista desde arriba. Flechas o WASD caminan, Espacio salta, X dispara, Esc sale.
<p align="center"><img src="docs/jugar.png" alt="Jugando" width="45%"> <img src="docs/jugar-primera.png" alt="Primera persona" width="45%"></p>

### Tus modelos 3D
En el panel de abajo toca **Añadir**: elige un dibujo o **trae tu modelo** (.glb, .gltf, .obj). Se copia a la carpeta del proyecto con sus texturas. Si tiene animaciones, el juego usa solas las que se llamen *quieto, caminar, saltar, nadar* (o *idle, walk, jump, swim*); otras se ponen con el bloque **Animar**. En el engranaje del recurso → **Recurso** cambias el alto, la luz y el modelo. Con la herramienta elegir, **R** gira el objeto.
<p align="center"><img src="docs/modelos.png" alt="Modelos 3D" width="90%"></p>
<p align="center"><img src="docs/nuevo-recurso.png" alt="Nuevo recurso" width="45%"> <img src="docs/recurso.png" alt="Ajustes del recurso" width="45%"></p>

### Luces, sombras y agua
Sombras del sol de verdad, hora del día (**día, tarde, noche** con estrellas), antorchas que alumbran, agua con olas donde se nada, partículas y sonidos (moneda, salto, golpe, disparo, ganar...). En **Ajustes** de la escena.
<p align="center"><img src="docs/noche.png" alt="De noche" width="90%"></p>

### Más poder, igual de simple (1.3)
- **Bloques nuevos** (más de 70 en total):
  - **Eventos**: Al recibir el mensaje, Al recibir daño, Al tocar el suelo.
  - **Control**: Si / si no, Si el jugador está cerca, Si está en el suelo, Si está en el agua, Con probabilidad %, Repetir hasta que, Esperar hasta que, Detener estos bloques, Enviar el mensaje.
  - **Datos**: Fijar con operación (+ − × ÷ resto), Guardar la partida, Cargar la partida.
  - **Movimiento**: Buscar el camino al jugador (rodea paredes y sube escalones), Llevar al jugador a.
  - **Apariencia**: Curarse, Quitarse vida.
  - **Escena**: Poner música, Parar la música, Velocidad del juego (cámara lenta).
- **Componentes** del recurso: vida (golpes que aguanta), daño que hace, velocidad, sonido al morir y colisión (forma / caja / no).
- **Colisión con la forma real** de tus modelos: casas, rampas y árboles se pueden pisar y no se atraviesan (también las cajas con física).
- **Enemigos que buscan el camino** (A*) en primera persona y vista desde arriba.
- **Materiales PBR**: relieve (normal map), metal y rugosidad con brillo, y emisivo (brilla en la oscuridad). Ejemplo: `ejemplos/cofre_pbr.glb`.
- **Tus sonidos y música**: en el bloque Sonar o Poner música, "+ Traer mi sonido" (.wav) o música (.mp3/.wav).
- **Mapas grandes**: el mapa va en pedazos de 16×16×16; al pintar solo se rehace lo tocado y no se dibuja lo que no se ve.

<p align="center"><img src="docs/bloques-control.png" alt="Bloques de control" width="45%"> <img src="docs/pbr-noche.png" alt="Material PBR de noche" width="45%"></p>

### Física, ragdolls y animación (1.2)
- **Física de verdad** (motor propio): cajas que ruedan, se empujan y se apilan, pelotas que botan y ruedan. En el engranaje de un recurso → **Recurso** → *Física: Caja / Pelota*. Vienen de fábrica una **Caja** y una **Pelota**.
- **Ragdolls**: los enemigos con tu modelo (con huesos) caen como muñecos de trapo al morir, y el jugador también al perder. Bloque **Caer como muñeco**. Los modelos sin huesos caen y ruedan como caja. Bloque **Empujar**.
- **Animación**: los huesos se calculan en la tarjeta de video (modelos pesados van fluidos) y las animaciones pasan **suave** de una a otra.
- **Tiles con tu textura**: al crear un Tile, elige tu PNG o JPG para *arriba*, *lados* y *abajo*. En `ejemplos` hay un cristal para probar.

<p align="center"><img src="docs/ragdoll.png" alt="Ragdoll" width="45%"> <img src="docs/fisica.png" alt="Física" width="45%"></p>
<p align="center"><img src="docs/tile-textura.png" alt="Tile con textura" width="60%"></p>

### Más herramientas (1.1)
- **Rellenar**: arrastra un rectángulo de bloques (con Shift, borra). **Gotero**: toca algo para pintar con eso.
- **Elegir** un objeto abre su panel: posición X/Y/Z, giro, tamaño, duplicar y borrar. Ctrl+C, Ctrl+V, Ctrl+D.
- Escenas: cambiar nombre, duplicar, mapa inicial y borrar (el engranaje de cada tarjeta).
- **Ajustes del juego**: velocidad, salto, gravedad, cámara y ayuda de teclas.
- **Apariencia**: tamaño de la interfaz (85 % a 150 %) y cámara al revés. **Créditos**.
- Objetos nuevos: **puerta** (lleva a la escena siguiente), **resorte** (salta alto) y **pinchos** (hacen daño).
- Bloques nuevos: Si toca, Si está apretada, al azar, Multiplicar, Mirar al jugador, Girar, Sacudir la cámara.
<p align="center"><img src="docs/elegir.png" alt="Objeto elegido" width="45%"> <img src="docs/ajustes-juego.png" alt="Ajustes del juego" width="45%"></p>

### Exportar
En el tablero, **Exportar** crea `Documentos\Forja 3D\Juegos exportados\<nombre>\<nombre>.exe`: un solo archivo con tu juego adentro (y tus modelos), que se juega sin Forja 3D. Esc pausa.

En la carpeta `ejemplos` hay un robot (.glb con huesos y animaciones) y un árbol (.obj con textura) para probar.

## Etapas
| Etapa | Qué trae |
|---|---|
| 1 ✅ | Pantallas como Forja 2D (proyectos, nuevo proyecto, tablero, editor), mapas de bloques en 3D, actores y objetos, deshacer, guardar |
| 2 ✅ | **Probar**: jugar plataformas 3D, primera persona y vista desde arriba, con jugador, enemigos, monedas, vida y meta |
| 3 ✅ | **Bloques de Forja** para programar, Datos (variables) e interfaz del juego (HUD, menús) |
| 4 ✅ | **Tus modelos** (.glb, .gltf, .obj) con texturas y animaciones; editor de objetos y de dibujos |
| 5 ✅ | Luces y sombras de verdad, agua, partículas, cielo, sonido |
| 6 ✅ | Exportar tu juego a .exe, y más |

## Compilar
- **Windows**: `cmake -S . -B build` y `cmake --build build --config Release` (Visual Studio 2022 o más nuevo). También con MinGW.
- **Linux** (para probar): `sh build_linux.sh`.
- Las letras, íconos y dibujos van dentro del programa (`src/gen/assets.h`); si cambias algo de `arte/` o `tools/icons/`, corre `python3 tools/gen_assets.py` (necesita Pillow y rsvg-convert).

## Créditos
Todo el código, los íconos y los dibujos son de Forja (de Forja 2D). La letra es [Roboto](https://fonts.google.com/specimen/Roboto), con licencia SIL Open Font License (`tools/Roboto-OFL.txt`).

© alias. Todos los derechos reservados, salvo que se indique otra cosa.
