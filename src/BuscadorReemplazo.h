#ifndef BUSCADORREEMPLAZO_H
#define BUSCADORREEMPLAZO_H

// =====================================================================
//  BuscadorReemplazo.h - Buscar y reemplazar en la hoja ACTIVA.
//  Responsable: Persona 5 (Archivos y herramientas)
//
//  - Busca en el contenido crudo (formulas incluidas) Y en el texto
//    mostrado (el resultado). Asi "150" encuentra la celda =SUMA(A1:A5).
//  - Reemplaza SIEMPRE sobre el contenido crudo. El resultado de una
//    formula no se puede reemplazar: hay que editar la formula.
//  - Las ediciones pasan por LibroTrabajo::establecerContenidoCelda.
// =====================================================================

#include <QString>

class HojaCalculo;
class LibroTrabajo;

class BuscadorReemplazo {
public:
    BuscadorReemplazo();

    void configurar(const QString& textoBuscar,
                    bool distinguirMayusculas = false,
                    bool celdaCompleta = false);

    // Busca a partir de la posicion (fila,columna) EXCLUSIVE, por filas,
    // y da la vuelta al inicio (la propia celda de partida se revisa al
    // final). Con una posicion invalida (p. ej. -1,-1) empieza en A1.
    // Si encuentra, actualiza fila/columna y devuelve true.
    bool buscarSiguiente(const HojaCalculo* hoja, int& fila, int& columna) const;

    // true si el contenido de la celda cambio.
    bool reemplazarEnCelda(LibroTrabajo* libro, HojaCalculo* hoja,
                           int fila, int columna, const QString& reemplazo);

    // Devuelve cuantas celdas cambio. Un solo grupo de acciones.
    int  reemplazarTodo(LibroTrabajo* libro, HojaCalculo* hoja,
                        const QString& reemplazo);

private:
    QString buscado;
    bool    mayusculas;
    bool    completa;

    bool coincide(const QString& texto) const;
    QString sustituir(const QString& original, const QString& reemplazo) const;
};

#endif // BUSCADORREEMPLAZO_H
