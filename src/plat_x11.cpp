// Forja 3D — plataforma Linux (X11 + GLX). Sirve para probar y sacar capturas; la versión principal es Windows.
#include "plat.h"
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#include <GL/glx.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <dirent.h>
#include <unistd.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <sstream>
#include <set>

namespace {
Display* dpy = nullptr;
Window win = 0;
GLXContext ctx = nullptr;
Atom wmDelete;
int cw = 1280, chh = 720;
std::set<int> down;

int mapKey(KeySym k) {
    switch (k) {
        case XK_Left: return plat::KEY_LEFT; case XK_Right: return plat::KEY_RIGHT;
        case XK_Up: return plat::KEY_UP; case XK_Down: return plat::KEY_DOWN;
        case XK_space: return plat::KEY_SPACE; case XK_Return: return plat::KEY_ENTER;
        case XK_Escape: return plat::KEY_ESCAPE; case XK_BackSpace: return plat::KEY_BACKSPACE;
        case XK_Delete: return plat::KEY_DELETE; case XK_Tab: return plat::KEY_TAB;
        case XK_Shift_L: case XK_Shift_R: return plat::KEY_SHIFT;
        case XK_Control_L: case XK_Control_R: return plat::KEY_CTRL;
        case XK_Alt_L: case XK_Alt_R: return plat::KEY_ALT;
        case XK_Home: return plat::KEY_HOME; case XK_End: return plat::KEY_END;
        case XK_F1: return plat::KEY_F1; case XK_F2: return plat::KEY_F2; case XK_F5: return plat::KEY_F5;
    }
    if (k >= XK_a && k <= XK_z) return 'A' + (int)(k - XK_a);
    if (k >= XK_A && k <= XK_Z) return 'A' + (int)(k - XK_A);
    if (k >= XK_0 && k <= XK_9) return '0' + (int)(k - XK_0);
    return 0;
}
}

bool plat::init(const char* title, int w, int h) {
    dpy = XOpenDisplay(nullptr);
    if (!dpy) return false;
    static int fbAttrs[] = {GLX_X_RENDERABLE, True, GLX_DRAWABLE_TYPE, GLX_WINDOW_BIT, GLX_RENDER_TYPE, GLX_RGBA_BIT,
                            GLX_RED_SIZE, 8, GLX_GREEN_SIZE, 8, GLX_BLUE_SIZE, 8, GLX_ALPHA_SIZE, 8, GLX_DEPTH_SIZE, 24,
                            GLX_DOUBLEBUFFER, True, GLX_SAMPLE_BUFFERS, 1, GLX_SAMPLES, 4, None};
    int n = 0;
    GLXFBConfig* fbs = glXChooseFBConfig(dpy, DefaultScreen(dpy), fbAttrs, &n);
    if (!fbs || n == 0) {
        fbAttrs[18] = None;   // sin multisample
        fbs = glXChooseFBConfig(dpy, DefaultScreen(dpy), fbAttrs, &n);
        if (!fbs || n == 0) return false;
    }
    GLXFBConfig fb = fbs[0];
    XFree(fbs);
    XVisualInfo* vi = glXGetVisualFromFBConfig(dpy, fb);
    XSetWindowAttributes swa{};
    swa.colormap = XCreateColormap(dpy, RootWindow(dpy, vi->screen), vi->visual, AllocNone);
    swa.event_mask = ExposureMask | KeyPressMask | KeyReleaseMask | ButtonPressMask | ButtonReleaseMask | PointerMotionMask | StructureNotifyMask;
    cw = w; chh = h;
    win = XCreateWindow(dpy, RootWindow(dpy, vi->screen), 0, 0, w, h, 0, vi->depth, InputOutput, vi->visual, CWColormap | CWEventMask, &swa);
    XFree(vi);
    XStoreName(dpy, win, title);
    wmDelete = XInternAtom(dpy, "WM_DELETE_WINDOW", False);
    XSetWMProtocols(dpy, win, &wmDelete, 1);
    XMapWindow(dpy, win);
    typedef GLXContext (*CreateCtx)(Display*, GLXFBConfig, GLXContext, Bool, const int*);
    CreateCtx create = (CreateCtx)glXGetProcAddressARB((const GLubyte*)"glXCreateContextAttribsARB");
    int ctxAttrs[] = {0x2091, 3, 0x2092, 3, 0x9126, 0x00000001, None};   // GL 3.3 core
    ctx = create ? create(dpy, fb, nullptr, True, ctxAttrs) : nullptr;
    if (!ctx) return false;
    glXMakeCurrent(dpy, win, ctx);
    return true;
}

bool plat::poll(Event& e) {
    e = Event();
    while (XPending(dpy)) {
        XEvent x;
        XNextEvent(dpy, &x);
        switch (x.type) {
            case ClientMessage:
                if ((Atom)x.xclient.data.l[0] == wmDelete) { e.type = Event::QUIT; return true; }
                break;
            case ConfigureNotify:
                if (x.xconfigure.width != cw || x.xconfigure.height != chh) {
                    cw = x.xconfigure.width; chh = x.xconfigure.height;
                    e.type = Event::RESIZE; return true;
                }
                break;
            case MotionNotify: e.type = Event::MOUSE_MOVE; e.x = x.xmotion.x; e.y = x.xmotion.y; return true;
            case ButtonPress:
            case ButtonRelease: {
                e.x = x.xbutton.x; e.y = x.xbutton.y;
                const unsigned b = x.xbutton.button;
                if (b == 4 || b == 5) {
                    if (x.type == ButtonRelease) break;
                    e.type = Event::WHEEL; e.wheel = b == 4 ? 1.f : -1.f; return true;
                }
                e.type = x.type == ButtonPress ? Event::MOUSE_DOWN : Event::MOUSE_UP;
                e.button = b == 1 ? 0 : (b == 3 ? 1 : 2);
                return true;
            }
            case KeyPress:
            case KeyRelease: {
                char buf[16] = {};
                KeySym ks = 0;
                const int len = XLookupString(&x.xkey, buf, sizeof buf, &ks, nullptr);
                e.key = mapKey(ks);
                e.ctrl = (x.xkey.state & ControlMask) != 0;
                e.shift = (x.xkey.state & ShiftMask) != 0;
                if (x.type == KeyPress) {
                    down.insert(e.key);
                    if (len == 1 && (unsigned char)buf[0] >= 32 && buf[0] != 127 && !e.ctrl) {
                        // se manda la tecla y, en el próximo poll, el carácter
                        static Event pending;
                        pending = Event(); pending.type = Event::CHAR; pending.ch = (unsigned char)buf[0];
                        XEvent fake{}; (void)fake;
                        e.type = Event::KEY_DOWN;
                        // un truco simple: devolvemos el carácter directo si no es una tecla especial
                        if (e.key == 0 || (e.key >= 'A' && e.key <= 'Z') || (e.key >= '0' && e.key <= '9') || e.key == KEY_SPACE) {
                            e.type = Event::CHAR; e.ch = (unsigned char)buf[0];
                            return true;
                        }
                    }
                    e.type = Event::KEY_DOWN;
                } else {
                    down.erase(e.key);
                    e.type = Event::KEY_UP;
                }
                return true;
            }
        }
    }
    return false;
}

void plat::swap() { glXSwapBuffers(dpy, win); }
void plat::size(int& w, int& h) { w = cw; h = chh; }
double plat::now() { timeval tv; gettimeofday(&tv, nullptr); return tv.tv_sec + tv.tv_usec * 1e-6; }
void* plat::glProc(const char* name) { return (void*)glXGetProcAddressARB((const GLubyte*)name); }
void plat::setTitle(const std::string& t) { XStoreName(dpy, win, t.c_str()); }
void plat::shutdown() { if (dpy) { glXMakeCurrent(dpy, None, nullptr); glXDestroyContext(dpy, ctx); XDestroyWindow(dpy, win); XCloseDisplay(dpy); } }
bool plat::keyDown(int key) { return down.count(key) > 0; }

std::string plat::documentsDir() {
    const char* home = getenv("HOME");
    std::string d = std::string(home ? home : ".") + "/Documentos/Forja 3D";
    makeDirs(d);
    return d;
}
bool plat::openFolder(const std::string& path) { return system(("xdg-open \"" + path + "\" >/dev/null 2>&1 &").c_str()) == 0; }
bool plat::readFile(const std::string& path, std::string& out) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return false;
    std::stringstream ss; ss << f.rdbuf(); out = ss.str();
    return true;
}
bool plat::writeFile(const std::string& path, const std::string& data) {
    std::ofstream f(path, std::ios::binary | std::ios::trunc);
    if (!f) return false;
    f << data;
    return (bool)f;
}
bool plat::makeDirs(const std::string& path) {
    std::string cur;
    for (size_t i = 0; i <= path.size(); i++) {
        if (i == path.size() || path[i] == '/') { if (!cur.empty()) mkdir(cur.c_str(), 0755); }
        if (i < path.size()) cur += path[i];
    }
    return exists(path);
}
std::vector<std::string> plat::listDirs(const std::string& path) {
    std::vector<std::string> out;
    if (DIR* d = opendir(path.c_str())) {
        while (dirent* e = readdir(d)) {
            if (e->d_name[0] == '.') continue;
            struct stat st;
            if (stat((path + "/" + e->d_name).c_str(), &st) == 0 && S_ISDIR(st.st_mode)) out.push_back(e->d_name);
        }
        closedir(d);
    }
    return out;
}
bool plat::exists(const std::string& path) { struct stat st; return stat(path.c_str(), &st) == 0; }
bool plat::moveToTrash(const std::string& path) { return system(("gio trash \"" + path + "\" >/dev/null 2>&1").c_str()) == 0; }
long long plat::fileTime(const std::string& path) { struct stat st; return stat(path.c_str(), &st) == 0 ? (long long)st.st_mtime : 0; }
std::string plat::pickFile(const char* title, const char*, const char* exts) {
    // en Linux se usa zenity si está instalado (o FORJA_ARCHIVO para las pruebas)
    if (const char* f = std::getenv("FORJA_ARCHIVO")) return f;
    std::string cmd = std::string("zenity --file-selection --title=\"") + title + "\" 2>/dev/null";
    (void)exts;
    FILE* p = popen(cmd.c_str(), "r");
    if (!p) return std::string();
    char buf[2048] = {};
    std::string out;
    if (fgets(buf, sizeof buf, p)) out = buf;
    pclose(p);
    while (!out.empty() && (out.back() == '\n' || out.back() == '\r')) out.pop_back();
    return out;
}

std::string plat::selfPath() {
    char b[4096] = {};
    const ssize_t n = readlink("/proc/self/exe", b, sizeof b - 1);
    return n > 0 ? std::string(b, (size_t)n) : std::string();
}

void plat::playWav(const std::string&) {}
void plat::playMusic(const std::string&) {}
void plat::stopMusic() {}   // en Linux (solo para probar) no suena
