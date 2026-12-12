// Forja 3D — capa de plataforma: ventana, OpenGL, teclado/mouse, tiempo y archivos.
// Hay una versión para Windows (plat_win.cpp) y otra para Linux (plat_x11.cpp).
#pragma once
#include <string>
#include <vector>

namespace plat {

enum Key {
    KEY_NONE = 0, KEY_LEFT, KEY_RIGHT, KEY_UP, KEY_DOWN, KEY_SPACE, KEY_ENTER, KEY_ESCAPE, KEY_BACKSPACE,
    KEY_DELETE, KEY_TAB, KEY_SHIFT, KEY_CTRL, KEY_ALT, KEY_HOME, KEY_END, KEY_F1, KEY_F2, KEY_F5,
    KEY_A = 'A', KEY_Z = 'Z', KEY_0 = '0', KEY_9 = '9'
};

struct Event {
    enum Type { NONE, MOUSE_MOVE, MOUSE_DOWN, MOUSE_UP, WHEEL, KEY_DOWN, KEY_UP, CHAR, RESIZE, QUIT } type = NONE;
    float x = 0, y = 0;     // posición del mouse (píxeles de la ventana)
    int button = 0;         // 0 izquierdo, 1 derecho, 2 medio
    float wheel = 0;        // + hacia arriba
    int key = 0;            // plat::Key o letra/número en mayúscula
    unsigned ch = 0;        // carácter escrito (UTF-32)
    bool ctrl = false, shift = false;
};

bool init(const char* title, int w, int h);
bool poll(Event& e);        // false cuando no hay más eventos
void swap();
void size(int& w, int& h);
double now();               // segundos
void* glProc(const char* name);
void setTitle(const std::string& title);
void shutdown();
bool keyDown(int key);

// archivos
std::string documentsDir(); // ...\Documentos\Forja 3D (se crea si falta)
bool openFolder(const std::string& path);
bool readFile(const std::string& path, std::string& out);
bool writeFile(const std::string& path, const std::string& data);
bool makeDirs(const std::string& path);
std::vector<std::string> listDirs(const std::string& path);
bool exists(const std::string& path);
bool moveToTrash(const std::string& path);
long long fileTime(const std::string& path);
std::string pickFile(const char* title, const char* filterDesc, const char* filterExts); // "" si se canceló
std::string selfPath();     // la ruta de este mismo programa (para exportar juegos)
void playWav(const std::string& wav);
void playMusic(const std::string& path);   // música en bucle (.mp3 o .wav), aparte de los sonidos
void stopMusic();   // suena un .wav que está en memoria (debe seguir vivo mientras suena)

}
