# Forja 3D: programar en C#, Python, Java o C++ (estilo Unity)

Forja 3D es un fork de JasperEngine con el look de Forja y scripts estilo Unity en cuatro lenguajes.

## Cómo se usa
1. En la ventana **Proyecto**, clic derecho en la carpeta Lua (o el botón **+**) > **Crear** > *Script C# (Forja)*, *Bloques*, *Python*, *Java* o *C++ (Forja)*. También está en el menú **Forja > Crear**. Los scripts de Lua, C++ nativo y HTML quedan en **Crear > Otros scripts**
   (o crea tú el archivo: `Jugador.cs`, `Jugador.py`, `Jugador.java` o `Jugador.fcpp`).
2. Escribe la clase como en Unity: `class Jugador : MonoBehaviour` (C#), `class Jugador(MonoBehaviour):` (Python),
   `class Jugador extends MonoBehaviour` (Java) o `class Jugador : public MonoBehaviour` (C++).
   **El nombre de la clase y el del archivo tienen que ser iguales.**
3. Al guardar, Forja crea `Jugador.lua` al lado: ese es el script que pones en el objeto (Add Component > Scripts).
   Si hay un error, sale en la Consola con su línea (`Forja: Jugador.py:12: Falta ':' al final de la línea`).
4. **Forja > Convertir todos los scripts** los vuelve a convertir todos.

Los scripts de C++ de Forja usan la extensión `.fcpp`, para no confundirse con los scripts C++ nativos del motor.

## Qué se puede usar
- Métodos de Unity: `Awake`, `Start`, `Update`, `FixedUpdate`, `LateUpdate`, `OnEnable`, `OnDisable`, `OnDestroy`,
  `OnCollisionEnter/Stay/Exit(2D)`, `OnTriggerEnter/Stay/Exit(2D)`. En Python también `start`, `update`, `on_collision_enter_2d`...
- `transform` (position, rotation, eulerAngles, localScale, Translate, Rotate, LookAt, forward, parent, Find...),
  `gameObject` (name, tag, SetActive, CompareTag), `GetComponent<T>()` (Rigidbody2D, Rigidbody, tus propios scripts y los
  componentes del motor), `Instantiate`, `Destroy`, `GameObject.Find / FindWithTag`.
- `Input.GetKey/GetKeyDown/GetKeyUp(KeyCode.X)`, `Input.GetAxis("Horizontal")`, `GetButtonDown("Jump")`, `Input.mousePosition`.
- `Time.deltaTime`, `Debug.Log`, `Mathf.*`, `Vector2/Vector3` (up, right, Distance, Lerp, MoveTowards...), `Quaternion.Euler`,
  `Random.Range`, `PlayerPrefs`, `SceneManager.LoadScene`.
- Rigidbody2D / Rigidbody: `velocity`, `AddForce(f, ForceMode.Impulse)`, `MovePosition`, `gravityScale`, `useGravity`...
- Corrutinas: `IEnumerator` + `yield return new WaitForSeconds(1)` (Python: `yield WaitForSeconds(1)`), `StartCoroutine`, `Invoke`.
- El lenguaje: variables, if/else, for, foreach, while, switch, try/catch, listas (`List`, `ArrayList`, `vector`, `[...]`),
  diccionarios (`Dictionary`, `HashMap`, `map`, `{...}`), textos con `$"..."`/f-strings, LINQ básico (Where, Select, Sum...),
  clases propias dentro del archivo, `static`, enums. En Python: list comprehensions, slices, `range`, `len`, `%` de textos...
- Los campos públicos simples (`public float velocidad = 5f;`, `velocidad = 5.0` en Python) salen en el Inspector.

## Cómo funciona
`editor/resources/forja/ForjaLang.lua` convierte los cuatro lenguajes a Lua (todo pasa por un mismo árbol) y
`Forja.lua` da los nombres de Unity sobre la API Lua del motor. Los dos van dentro del programa, no en tu proyecto:
`Forja.lua` lo da el motor en `require("Forja")` (también en los juegos exportados, `engine/core/script/LuaBinding.cpp`) y
ForjaLang lo usa el editor (`util/ForjaScripts.cpp`), que convierte al guardar (`reload/HotReloadService.cpp`). Las pruebas: `lua5.4 tools/forja/run_tests.lua`
desde `tools/forja` (corre ejemplos de los cuatro lenguajes en un motor falso). Tras cambiar los `.lua` de
`editor/resources/forja`, corre `python3 tools/forja/gen_kit_header.py`.

## Bloques de Forja (`.bloques`)

Igual que en Forja 2D: bloques de colores que se arrastran, sin escribir código.

1. En la ventana **Proyecto**: **Crear > Bloques (juego 3D)** (o *juego 2D*) pide el nombre y crea `NuevosBloques.bloques`.
2. Doble clic en el archivo abre el **editor de bloques**:
   - **+ Disparador**: "Al empezar", "Cada cuadro", "Al chocar", "Al tocar (trigger)", "Al presionar tecla", "Al recibir mensaje", "Al hacer clic", "Al destruirse"...
   - La paleta de la izquierda tiene las categorías (Movimiento, Control, Variables, Objetos, Sonido y animación, Escena). Arrastra un bloque al disparador o haz clic en él para ponerlo debajo del bloque elegido.
   - Los huecos blancos se editan ahí mismo; la **v** cambia el tipo de valor (número, texto, variable, operación, propiedad...).
   - Clic derecho o **...** en un bloque: duplicar, copiar, subir, bajar, borrar. `Ctrl+Z` / `Ctrl+Y` deshacen y rehacen, `Supr` borra.
   - **Ver C#** muestra los mismos bloques escritos en C# estilo Unity (para pasar a código cuando quieras) y **Ver Lua** el script que usa el motor.
3. Se guarda solo (1 segundo después del último cambio) y se convierte a `NuevosBloques.lua` al lado. Pon ese script en el objeto y dale a Jugar.

Por dentro: los bloques (JSON) se pasan a C# y el C# a Lua con ForjaLang, así que se comportan igual que un script C# de Forja. Las variables globales (`ForjaGlobals`) las comparten todos los objetos.

## Editor en español

El editor viene en español: menús, botones, casillas, títulos de ventanas y pestañas. Se cambia en **Forja > Editor en español** (se recuerda en `forja.ini`, en la carpeta de ajustes del editor). Los nombres de componentes y de la API (Transform, Rigidbody, Position...) quedan en inglés a propósito: son los mismos que escribes en el código y en los tutoriales de Unity.

Las traducciones están en `tools/forja/idioma_es.txt` (una línea por texto, `Inglés=Español`). Después de editarlo: `python3 tools/forja/gen_idioma.py`. La traducción solo cambia el texto que se ve (ImGui calcula los IDs con el texto original), así que los diseños de ventanas guardados no se pierden.

## Recursos, Tablero y lenguajes (como Forja 2D)

- **Recursos** (abajo, junto a Proyecto): pestañas Formas, Luces, Efectos, 2D, Interfaz, Otros, Modelos y Bloques. Tocas una tarjeta y aparece en la escena. *Modelos* muestra los .glb/.gltf/.fbx/.obj y prefabs del proyecto; *Bloques* tus scripts de bloques (y "Nuevos").
- **Tablero** (arriba, junto a la escena): las escenas del proyecto como tarjetas; toca una para abrirla, o crea una Escena 3D, 2D o Interfaz.
- Se muestran u ocultan en el menú **Forja > Recursos / Tablero de escenas**.
- **Lenguajes**: lo normal es programar con **bloques**. C#, Python, Java, C++ de Forja y los scripts de Lua, C++ nativo y HTML están escondidos; se activan en **Forja > Mostrar otros lenguajes**.

## Componentes de Forja

En **Recursos > Componentes**: elige un objeto y toca un componente para ponérselo. Sus valores se cambian en el Inspector.

| Componente | Qué hace |
|---|---|
| Jugador | Flechas/WASD para moverse, Espacio para saltar (con Rigidbody usa la física) |
| Vida | Vida del objeto; al llegar a 0 el jugador reinicia la escena y los demás desaparecen |
| Enemigo | Persigue al jugador cuando está cerca y le quita vida al tocarlo |
| Moneda | Gira; al tocarla el jugador suma puntos (`ForjaGlobals` "puntos") y desaparece |
| Meta | Al tocarla el jugador gana y pasa a la escena que escribas |
| Plataforma móvil | Va y viene sola |
| Cámara que sigue | En la cámara: sigue al jugador desde atrás y arriba |
| Girar | Gira sin parar |

Están escritos en C# (`tools/forja/componentes/`), se convierten a Lua con `lua5.4 tools/forja/gen_componentes.lua editor/resources/forja/ForjaComponentes_lua.h` y se prueban con `lua5.4 tools/forja/test_componentes.lua`. El editor los copia a `Lua/_forja/` del proyecto (la ventana Proyecto no muestra esa carpeta) al ponerlos en un objeto.
