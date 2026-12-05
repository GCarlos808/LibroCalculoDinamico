#ifndef SERIALIZADOR_H
#define SERIALIZADOR_H

// =====================================================================
//  Serializador.h - Guardar / cargar el libro completo en formato
//  NATIVO .xls3 (texto estructurado) usando fstream.
//  Responsable: Persona 5 (Archivos y herramientas)
//
//  FORMATO .xls3 (una linea por registro, campos separados por '|'):
//
//    #XLS3|1                                   <- cabecera y version
//    LIBRO|<numHojas>|<indiceHojaActiva>
//    HOJA|<nombre>|<filas>|<columnas>
//    C|<fila>|<col>|<neg>|<curs>|<alin>|<colTexto>|<colFondo>|<fmt>|<dec>|<contenido>
//    ...                                       <- solo celdas con contenido o estilo
//    FINHOJA
//    FINLIBRO
//
//  Campos numericos: fila/col base 0; neg/curs 0 o 1; alin 0=Izq 1=Centro 2=Der;
//  colores en decimal (0xRRGGBB); fmt 0=General 1=Moneda 2=Porcentaje 3=Decimales.
//
//  El <contenido> se guarda CRUDO (las formulas originales, p. ej.
//  =SUMA(A1:A5)). Se escapan en TODOS los campos de texto: '\' -> "\\",
//  '|' -> "\|", salto de linea -> "\n", retorno de carro -> "\r".
//  Los valores NO se guardan: se recalculan al cargar (recalcularTodo).
//
//  RENDIMIENTO: al cargar se escribe directo en las celdas y se recalcula el
//  libro UNA sola vez al final (editar celda por celda con
//  LibroTrabajo::establecerContenidoCelda tardaba ~23 s en un libro lleno).
//
//  Codificacion: UTF-8, saltos de linea '\n' (igual en Linux y Windows).
//
//  SEGURIDAD AL GUARDAR: se escribe a "<ruta>.tmp" y solo si todo salio
//  bien se reemplaza el archivo destino (nunca queda un archivo a medias).
//  SEGURIDAD AL CARGAR: el archivo se VALIDA completo antes de tocar el
//  libro; si esta corrupto, el libro actual queda intacto.
//
//  Supuestos sobre contratos de otros modulos (confirmar con el grupo):
//   - LibroTrabajo::reiniciar() deja exactamente UNA hoja vacia y limpia el historial.
//   - HojaCalculo::insertarFila/insertarColumna aceptan antesDe == filas()/columnas()
//     (agregar al final) y eliminarFila/eliminarColumna aceptan el ultimo indice.
// =====================================================================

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
