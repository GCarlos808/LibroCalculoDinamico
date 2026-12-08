#ifndef ARCHIVOCSV_H
#define ARCHIVOCSV_H

// =====================================================================
//  ArchivoCSV.h - Importar / exportar .csv compatible con Excel.
//  Responsable: Persona 5 (Archivos y herramientas)
//
//  EXPORTAR
//   - Separador ';' (Excel en espanol) o ','. Fin de linea CRLF (RFC 4180).
//   - UTF-8 con BOM, para que Excel respete tildes y enies.
//   - Celdas numericas: el NUMERO puro (sin simbolo de moneda ni %),
//     con coma decimal si el separador es ';' y punto si es ','.
//   - Texto y errores (#DIV/0!): el texto mostrado.
//   - Campos con separador, comillas o saltos de linea van entre comillas
//     dobles y las comillas internas se duplican ("").
//   - Solo se exporta el area usada (hasta la ultima fila/columna con datos).
//
//  IMPORTAR
//   - REEMPLAZA el contenido de la hoja indicada (la interfaz debe pedir
//     confirmacion al usuario antes de llamar).
//   - separador = 0 -> autodeteccion (el separador real se repite igual en todas las lineas).
//   - Acepta UTF-8 (con o sin BOM) y, si el archivo no es UTF-8 valido,
//     lo lee como Latin-1 (el "CSV" de Excel en Windows suele ser ANSI).
//   - Con separador ';' un campo como 3,5 se convierte a 3.5.
//   - Si el CSV es mas grande que la hoja, la hoja crece hasta
//     MAX_FILAS x MAX_COLUMNAS; lo que exceda se descarta y se explica
//     en ultimoAviso().
//   - La importacion NO se puede deshacer: no entra al historial y lo LIMPIA
//     (miles de ediciones desbordarian el limite y un Ctrl+Z revertiria solo
//     un pedazo). La interfaz debe avisarlo antes de importar.
//   - El archivo se valida completo (comillas sin cerrar, etc.) ANTES de
//     tocar la hoja.
// =====================================================================

#include <QString>
#include <string>
#include "Tipos.h"

class HojaCalculo;
class LibroTrabajo;

class ArchivoCSV {
public:
    ArchivoCSV();

    bool exportar(const QString& ruta, const HojaCalculo* hoja,
                  char separador = ';');

    bool importar(const QString& ruta, LibroTrabajo* libro, HojaCalculo* hoja,
                  char separador = 0);

    QString ultimoError() const;
    QString ultimoAviso() const;

private:
    QString mensajeError;
    QString mensajeAviso;

    bool fallo(const QString& motivo);

    // Recorre los datos como maquina de estados RFC 4180. Con libro == nullptr
    // solo cuenta filas/columnas y valida; con libro escribe en la hoja.
    bool recorrer(const std::string& datos, size_t inicio, char separador, bool utf8,
                  LibroTrabajo* libro, HojaCalculo* hoja,
                  int limiteFilas, int limiteColumnas,
                  int& filasLeidas, int& columnasLeidas);

    static QString escaparCampo(const QString& texto, char separador);
    static char    detectarSeparador(const std::string& datos, size_t inicio);
    static bool    esUtf8Valido(const std::string& datos);
    static QString decodificar(const std::string& campo, bool utf8);
    static QString normalizarDecimal(const QString& texto);   // "3,5" -> "3.5"
};

#endif // ARCHIVOCSV_H
