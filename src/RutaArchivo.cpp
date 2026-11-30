#include "RutaArchivo.h"

#include <QFile>

namespace RutaArchivo {

std::filesystem::path desdeQString(const QString& ruta)
{
    return std::filesystem::path(ruta.toStdU16String());
}

bool reemplazar(const QString& temporal, const QString& destino)
{
    if (QFile::exists(destino) && !QFile::remove(destino))
        return false;
    return QFile::rename(temporal, destino);
}

} // namespace RutaArchivo
