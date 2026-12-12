// Forja 3D — plataforma Windows (Win32 + WGL, OpenGL 3.3).
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <windowsx.h>
#include <shellapi.h>
#include <shlobj.h>
#include <commdlg.h>
#include <mmsystem.h>
#include <GL/gl.h>
#include <deque>
#include <set>
#include <string>
#include "plat.h"

namespace {
HWND hwnd = nullptr;
HDC hdc = nullptr;
HGLRC hrc = nullptr;
int cw = 1280, chh = 720;
std::deque<plat::Event> queue;
std::set<int> down;
LARGE_INTEGER qpf;
HMODULE gl32 = nullptr;

std::wstring wide(const std::string& s) {
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, nullptr, 0);
    std::wstring w(n > 0 ? n - 1 : 0, 0);
    if (n > 1) MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, &w[0], n);
    return w;
}
std::string narrow(const std::wstring& w) {
    int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, nullptr, 0, nullptr, nullptr);
    std::string s(n > 0 ? n - 1 : 0, 0);
    if (n > 1) WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, &s[0], n, nullptr, nullptr);
    return s;
}

int mapKey(WPARAM vk) {
    switch (vk) {
        case VK_LEFT: return plat::KEY_LEFT; case VK_RIGHT: return plat::KEY_RIGHT;
        case VK_UP: return plat::KEY_UP; case VK_DOWN: return plat::KEY_DOWN;
        case VK_SPACE: return plat::KEY_SPACE; case VK_RETURN: return plat::KEY_ENTER;
        case VK_ESCAPE: return plat::KEY_ESCAPE; case VK_BACK: return plat::KEY_BACKSPACE;
        case VK_DELETE: return plat::KEY_DELETE; case VK_TAB: return plat::KEY_TAB;
        case VK_SHIFT: return plat::KEY_SHIFT; case VK_CONTROL: return plat::KEY_CTRL; case VK_MENU: return plat::KEY_ALT;
        case VK_HOME: return plat::KEY_HOME; case VK_END: return plat::KEY_END;
        case VK_F1: return plat::KEY_F1; case VK_F2: return plat::KEY_F2; case VK_F5: return plat::KEY_F5;
    }
    if ((vk >= 'A' && vk <= 'Z') || (vk >= '0' && vk <= '9')) return (int)vk;
    return 0;
}

void push(plat::Event e) { queue.push_back(e); }

LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    plat::Event e;
    switch (m) {
        case WM_CLOSE: e.type = plat::Event::QUIT; push(e); return 0;
        case WM_SIZE: cw = LOWORD(l); chh = HIWORD(l); e.type = plat::Event::RESIZE; push(e); return 0;
        case WM_MOUSEMOVE: e.type = plat::Event::MOUSE_MOVE; e.x = (float)GET_X_LPARAM(l); e.y = (float)GET_Y_LPARAM(l); push(e); return 0;
        case WM_LBUTTONDOWN: case WM_RBUTTONDOWN: case WM_MBUTTONDOWN:
        case WM_LBUTTONUP: case WM_RBUTTONUP: case WM_MBUTTONUP: {
            const bool isDown = m == WM_LBUTTONDOWN || m == WM_RBUTTONDOWN || m == WM_MBUTTONDOWN;
            e.type = isDown ? plat::Event::MOUSE_DOWN : plat::Event::MOUSE_UP;
            e.button = (m == WM_LBUTTONDOWN || m == WM_LBUTTONUP) ? 0 : ((m == WM_RBUTTONDOWN || m == WM_RBUTTONUP) ? 1 : 2);
            e.x = (float)GET_X_LPARAM(l); e.y = (float)GET_Y_LPARAM(l);
            if (isDown) SetCapture(h); else ReleaseCapture();
            push(e);
            return 0;
        }
        case WM_MOUSEWHEEL: {
            POINT p = {GET_X_LPARAM(l), GET_Y_LPARAM(l)};
            ScreenToClient(h, &p);
            e.type = plat::Event::WHEEL; e.wheel = GET_WHEEL_DELTA_WPARAM(w) / 120.0f; e.x = (float)p.x; e.y = (float)p.y;
            push(e);
            return 0;
        }
        case WM_KEYDOWN: case WM_SYSKEYDOWN: case WM_KEYUP: case WM_SYSKEYUP: {
            const bool isDown = m == WM_KEYDOWN || m == WM_SYSKEYDOWN;
            e.type = isDown ? plat::Event::KEY_DOWN : plat::Event::KEY_UP;
            e.key = mapKey(w);
            e.ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
            e.shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
            if (isDown) down.insert(e.key); else down.erase(e.key);
            push(e);
            if (m == WM_SYSKEYDOWN && w == VK_F4) break;
            return 0;
        }
        case WM_CHAR:
            if (w >= 32 && w != 127 && !(GetKeyState(VK_CONTROL) & 0x8000)) { e.type = plat::Event::CHAR; e.ch = (unsigned)w; push(e); }
            return 0;
        case WM_KILLFOCUS: down.clear(); return 0;
    }
    return DefWindowProcW(h, m, w, l);
}
}

bool plat::init(const char* title, int w, int h) {
    QueryPerformanceFrequency(&qpf);
    SetProcessDPIAware();
    HINSTANCE inst = GetModuleHandleW(nullptr);
    WNDCLASSW wc{};
    wc.style = CS_OWNDC;
    wc.lpfnWndProc = proc;
    wc.hInstance = inst;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(1));
    wc.lpszClassName = L"Forja3D";
    RegisterClassW(&wc);
    RECT r = {0, 0, w, h};
    AdjustWindowRect(&r, WS_OVERLAPPEDWINDOW, FALSE);
    hwnd = CreateWindowW(L"Forja3D", wide(title).c_str(), WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, r.right - r.left, r.bottom - r.top, nullptr, nullptr, inst, nullptr);
    if (!hwnd) return false;
    hdc = GetDC(hwnd);
    PIXELFORMATDESCRIPTOR pfd{};
    pfd.nSize = sizeof pfd; pfd.nVersion = 1;
    pfd.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
    pfd.iPixelType = PFD_TYPE_RGBA; pfd.cColorBits = 32; pfd.cDepthBits = 24; pfd.cStencilBits = 8;
    SetPixelFormat(hdc, ChoosePixelFormat(hdc, &pfd), &pfd);
    HGLRC tmp = wglCreateContext(hdc);
    wglMakeCurrent(hdc, tmp);
    typedef HGLRC(WINAPI * CreateAttribs)(HDC, HGLRC, const int*);
    CreateAttribs create = (CreateAttribs)wglGetProcAddress("wglCreateContextAttribsARB");
    const int attrs[] = {0x2091, 3, 0x2092, 3, 0x9126, 0x00000001, 0};
    hrc = create ? create(hdc, nullptr, attrs) : nullptr;
    wglMakeCurrent(nullptr, nullptr);
    wglDeleteContext(tmp);
    if (!hrc) {
        MessageBoxW(hwnd, L"Tu tarjeta de video necesita OpenGL 3.3 o más nuevo.", L"Forja 3D", MB_ICONERROR);
        return false;
    }
    wglMakeCurrent(hdc, hrc);
    typedef BOOL(WINAPI * SwapInterval)(int);
    if (SwapInterval si = (SwapInterval)wglGetProcAddress("wglSwapIntervalEXT")) si(1);
    gl32 = LoadLibraryW(L"opengl32.dll");
    ShowWindow(hwnd, SW_SHOWMAXIMIZED);
    RECT cr; GetClientRect(hwnd, &cr); cw = cr.right; chh = cr.bottom;
    return true;
}

bool plat::poll(Event& e) {
    MSG msg;
    while (queue.empty() && PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    if (queue.empty()) return false;
    e = queue.front();
    queue.pop_front();
    return true;
}

void plat::swap() { SwapBuffers(hdc); }
void plat::size(int& w, int& h) { w = cw; h = chh; }
double plat::now() { LARGE_INTEGER c; QueryPerformanceCounter(&c); return (double)c.QuadPart / (double)qpf.QuadPart; }
void* plat::glProc(const char* name) {
    void* p = (void*)wglGetProcAddress(name);
    if (!p || p == (void*)1 || p == (void*)2 || p == (void*)3 || p == (void*)-1) p = (void*)GetProcAddress(gl32, name);
    return p;
}
void plat::setTitle(const std::string& t) { SetWindowTextW(hwnd, wide(t).c_str()); }
void plat::shutdown() { wglMakeCurrent(nullptr, nullptr); if (hrc) wglDeleteContext(hrc); }
bool plat::keyDown(int key) { return down.count(key) > 0; }

std::string plat::documentsDir() {
    PWSTR p = nullptr;
    std::string d = ".";
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Documents, 0, nullptr, &p))) { d = narrow(p); CoTaskMemFree(p); }
    d += "\\Forja 3D";
    makeDirs(d);
    return d;
}
bool plat::openFolder(const std::string& path) {
    std::wstring w = wide(path);
    for (wchar_t& c : w) if (c == L'/') c = L'\\';
    return (INT_PTR)ShellExecuteW(nullptr, L"open", w.c_str(), nullptr, nullptr, SW_SHOWNORMAL) > 32;
}
bool plat::readFile(const std::string& path, std::string& out) {
    HANDLE f = CreateFileW(wide(path).c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER sz; GetFileSizeEx(f, &sz);
    out.resize((size_t)sz.QuadPart);
    DWORD rd = 0;
    const BOOL ok = out.empty() || ReadFile(f, &out[0], (DWORD)out.size(), &rd, nullptr);
    CloseHandle(f);
    return ok != 0;
}
bool plat::writeFile(const std::string& path, const std::string& data) {
    HANDLE f = CreateFileW(wide(path).c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE) return false;
    DWORD wr = 0;
    const BOOL ok = data.empty() || WriteFile(f, data.data(), (DWORD)data.size(), &wr, nullptr);
    CloseHandle(f);
    return ok != 0;
}
bool plat::makeDirs(const std::string& path) {
    std::wstring w = wide(path);
    for (wchar_t& c : w) if (c == L'/') c = L'\\';
    SHCreateDirectoryExW(nullptr, w.c_str(), nullptr);
    return exists(path);
}
std::vector<std::string> plat::listDirs(const std::string& path) {
    std::vector<std::string> out;
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW(wide(path + "\\*").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return out;
    do {
        if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && fd.cFileName[0] != L'.') out.push_back(narrow(fd.cFileName));
    } while (FindNextFileW(h, &fd));
    FindClose(h);
    return out;
}
bool plat::exists(const std::string& path) { return GetFileAttributesW(wide(path).c_str()) != INVALID_FILE_ATTRIBUTES; }
bool plat::moveToTrash(const std::string& path) {
    std::wstring from = wide(path);
    from.push_back(0);   // doble cero al final
    SHFILEOPSTRUCTW op{};
    op.wFunc = FO_DELETE; op.pFrom = from.c_str();
    op.fFlags = FOF_ALLOWUNDO | FOF_NOCONFIRMATION | FOF_SILENT;
    return SHFileOperationW(&op) == 0;
}
long long plat::fileTime(const std::string& path) {
    WIN32_FILE_ATTRIBUTE_DATA a;
    if (!GetFileAttributesExW(wide(path).c_str(), GetFileExInfoStandard, &a)) return 0;
    ULARGE_INTEGER t; t.LowPart = a.ftLastWriteTime.dwLowDateTime; t.HighPart = a.ftLastWriteTime.dwHighDateTime;
    return (long long)(t.QuadPart / 10000000ULL - 11644473600ULL);
}
std::string plat::pickFile(const char* title, const char* filterDesc, const char* filterExts) {
    wchar_t file[1024] = {};
    std::wstring filter = wide(filterDesc);
    filter.push_back(0);
    filter += wide(filterExts);
    filter.push_back(0);
    filter.push_back(0);
    std::wstring t = wide(title);
    OPENFILENAMEW of{};
    of.lStructSize = sizeof of; of.hwndOwner = hwnd; of.lpstrFilter = filter.c_str();
    of.lpstrFile = file; of.nMaxFile = 1024; of.lpstrTitle = t.c_str();
    of.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
    return GetOpenFileNameW(&of) ? narrow(file) : std::string();
}

std::string plat::selfPath() {
    wchar_t b[2048] = {};
    GetModuleFileNameW(nullptr, b, 2048);
    return narrow(b);
}

void plat::playWav(const std::string& wav) {
    PlaySoundW((LPCWSTR)wav.data(), nullptr, SND_MEMORY | SND_ASYNC | SND_NODEFAULT);
}

bool forjaReadPacked(const std::string& path, std::string& out);   // files.cpp

// la música va por MCI (sirve para .mp3 y .wav y suena junto a los efectos)
static bool musicOpen = false;
void plat::stopMusic() {
    if (musicOpen) { mciSendStringW(L"close forjamusica", nullptr, 0, nullptr); musicOpen = false; }
}
void plat::playMusic(const std::string& path) {
    stopMusic();
    std::string file = path;
    if (path.rfind("@/", 0) == 0) {
        // juego exportado: la música viene adentro del .exe, se copia a una carpeta temporal
        std::string bytes;
        if (!forjaReadPacked(path, bytes)) return;
        wchar_t tmp[MAX_PATH] = {};
        GetTempPathW(MAX_PATH, tmp);
        const size_t slash = path.find_last_of('/');
        file = narrow(tmp) + "forja_" + path.substr(slash + 1);
        writeFile(file, bytes);
    }
    std::wstring w = wide(file);
    for (wchar_t& c : w) if (c == L'/') c = L'\\';
    const std::wstring open = L"open \"" + w + L"\" type mpegvideo alias forjamusica";
    if (mciSendStringW(open.c_str(), nullptr, 0, nullptr) != 0) return;
    musicOpen = true;
    mciSendStringW(L"play forjamusica repeat", nullptr, 0, nullptr);
}

int main(int, char**);
int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) { return main(0, nullptr); }
