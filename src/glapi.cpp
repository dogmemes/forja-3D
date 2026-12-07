// Forja 3D — carga de las funciones de OpenGL (ver glapi.h)
#include "glapi.h"
#include "plat.h"
#include <cstdio>

namespace fgl {
#define FGL_DEFINE(ret, name, ...) PFN_##name name = nullptr;
FGL_FUNCS(FGL_DEFINE)
#undef FGL_DEFINE
}

bool fglLoad() {
    bool ok = true;
#define FGL_LOAD(ret, name, ...) \
    fgl::name = (fgl::PFN_##name)plat::glProc(#name); \
    if (!fgl::name) { std::fprintf(stderr, "falta %s\n", #name); ok = false; }
    FGL_FUNCS(FGL_LOAD)
#undef FGL_LOAD
    return ok;
}
