#ifndef ORDENADOR_H
#define ORDENADOR_H

// =====================================================================
//  Ordenador.h - Ordenamiento ascendente / descendente de un rango.
//  Responsable: Persona 5 (Archivos y herramientas)
//
//  Ordena FILAS COMPLETAS del rango tomando una columna como clave.
//  - Algoritmo propio: merge sort estable sobre un arreglo dinamico de
//    indices (int*). Sin std::sort ni contenedores.
//  - Orden ascendente: numeros, luego texto, luego errores; las celdas
//    VACIAS siempre quedan al final (tambien en descendente).
//  - Descendente: invierte numeros/texto/errores (texto antes que numeros).
//  - Texto: comparacion SIN distinguir mayusculas ni tildes ("Ángel" va con
//    "alfa"), igual en cualquier computadora (no depende del idioma del
//    sistema operativo). Si dos textos solo difieren en mayusculas/tildes,
//    se desempata por el texto original.
//  - Se ordena por el VALOR EVALUADO; lo que se mueve es el CONTENIDO CRUDO
//    y el estilo. LIMITACION: las formulas se mueven como texto, sin
//    reescribir sus referencias relativas (a diferencia de Excel).
//  - Escribe con LibroTrabajo::establecerContenidoCelda / aplicarEstilo,
//    dentro de un grupo de acciones.
// =====================================================================

#include "Tipos.h"

class HojaCalculo;
class LibroTrabajo;

class Ordenador {
public:
    // columnaClave: indice ABSOLUTO de columna (debe estar dentro del rango).
    // Devuelve false si los argumentos son invalidos. Un rango de una sola
    // fila, o que ya esta ordenado, devuelve true sin modificar nada.
    static bool ordenarRango(LibroTrabajo* libro, HojaCalculo* hoja,
                             const Rango& rango, int columnaClave,
                             bool ascendente);
};

#endif // ORDENADOR_H
