#ifndef SERIALIZADOR_H
#define SERIALIZADOR_H

//  Serializador.h - Guardar / cargar el libro completo en formato
//  NATIVO .xls3 (texto estructurado) usando fstream.

#include <QString>

class LibroTrabajo;
class HojaCalculo;

class Serializador {
public:
    Serializador();

    // Devuelven false si falla; el motivo queda en ultimoError().
    bool guardar(const QString& ruta, const LibroTrabajo* libro);

    // Reemplaza TODO el contenido del libro (libro->reiniciar()).
    bool cargar(const QString& ruta, LibroTrabajo* libro);

    QString ultimoError() const;

private:
    QString mensajeError;

    // Recorre el archivo. Con aplicar=false solo VALIDA (libro puede ser nullptr).
    bool procesar(const QString& ruta, LibroTrabajo* libro, bool aplicar);
    bool fallo(int linea, const QString& motivo);

    static bool ajustarTamano(HojaCalculo* hoja, int filas, int columnas);
    static int  dividirCampos(const QString& linea, QString* campos, int maxCampos);
    static QString escapar(const QString& texto);
    static QString desescapar(const QString& texto, bool& valido);
};

#endif // SERIALIZADOR_H
