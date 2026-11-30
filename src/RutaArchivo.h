#ifndef RUTAARCHIVO_H
#define RUTAARCHIVO_H

// =====================================================================
//  RutaArchivo.h - Utilidades de rutas para fstream (Linux y Windows).
//  Responsable: Persona 5 (Archivos y herramientas)
//
//  Por que existe: en Windows, std::ofstream(ruta.toStdString()) falla con
//  rutas que tienen tildes o enies (p. ej. C:\Users\Jose Perez\...).
//  std::filesystem::path convierte bien la ruta en ambos sistemas.
// =====================================================================

#include <QString>
#include <filesystem>

namespace RutaArchivo {

    // QString -> ruta nativa, segura con acentos en Windows y Linux.
    std::filesystem::path desdeQString(const QString& ruta);

    // Reemplaza 'destino' por 'temporal' (borra el destino si existe).
    // Se usa para escribir primero a un .tmp y no destruir un archivo
    // bueno si algo falla a la mitad de guardar.
    bool reemplazar(const QString& temporal, const QString& destino);
}

#endif // RUTAARCHIVO_H
