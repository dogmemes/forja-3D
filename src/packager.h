// Forja 3D — traer tus modelos al proyecto (con sus texturas) y exportar el juego a un .exe que se juega solo.
#pragma once
#include <string>
#include "project.h"

namespace packager {
// copia el modelo (y sus .bin, .mtl, texturas) a <proyecto>/modelos; `rel` = "modelos/robot.glb"
bool importModel(Project& p, const std::string& src, std::string& rel, std::string& err);
// copia una imagen (PNG/JPG) a <proyecto>/texturas; `rel` = "texturas/piedra.png"
bool importTexture(Project& p, const std::string& src, std::string& rel, std::string& err);
// copia un sonido o música a <proyecto>/sonidos y lo agrega a la lista del proyecto
bool importSound(Project& p, const std::string& src, std::string& rel, std::string& err);
// crea Documentos/Forja 3D/Juegos exportados/<nombre>/<nombre>.exe con el juego adentro
bool exportGame(const Project& p, std::string& outFile, std::string& err);
// si este programa es un juego exportado, carga su proyecto (los archivos quedan en "@/...")
bool loadEmbedded(Project& out);
}
