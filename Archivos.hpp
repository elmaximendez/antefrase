// Leer audio, escribir WAV, carpeta de exportación y arrastre al host.
#pragma once
#include <cstdint>
#include <string>
#include <vector>
namespace af {
bool leerAudio(const std::string& ruta, std::vector<float>& mono, double& sr);
bool leerMp3(const unsigned char* d, size_t n, std::vector<float>& mono, double& sr);
std::string carpetaExportar();                      // Documentos/Antefrase
bool existe(const std::string& ruta);
bool escribirWav(const std::string& ruta, const float* l, const float* d, size_t n, double sr, double ganancia);
bool arrastrarArchivo(const std::string& ruta);    // verdadero si el host lo aceptó
void mostrarEnCarpeta(const std::string& ruta);
void areaDePantalla(int& w, int& h);
}
