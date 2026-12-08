#include "Ordenador.h"

#include "Celda.h"
#include "HojaCalculo.h"
#include "LibroTrabajo.h"

namespace {

struct DatoFila {
    QString contenido;
    EstiloCelda estilo;
    bool numerica;
    double valor;
    bool vacia;
};

bool estiloIgual(const EstiloCelda& a, const EstiloCelda& b)
{
    return a.negrita == b.negrita &&
           a.cursiva == b.cursiva &&
           a.alineacion == b.alineacion &&
           a.colorTexto == b.colorTexto &&
           a.colorFondo == b.colorFondo &&
           a.formato == b.formato &&
           a.decimales == b.decimales;
}

// Negativo si A va antes que B en orden ascendente. Los vacios quedan al final.
int compararClave(const DatoFila& a, const DatoFila& b)
{
    if (a.vacia && b.vacia) return 0;
    if (a.vacia) return 1;
    if (b.vacia) return -1;

    if (a.numerica && b.numerica) {
        if (a.valor < b.valor) return -1;
        if (a.valor > b.valor) return 1;
        return 0;
    }

    const int texto = a.contenido.compare(b.contenido, Qt::CaseInsensitive);
    if (texto < 0) return -1;
    if (texto > 0) return 1;
    return 0;
}

} // namespace

bool Ordenador::ordenarRango(LibroTrabajo* libro, HojaCalculo* hoja, const Rango& rangoEntrada,
                             int columnaClave, bool ascendente)
{
    if (libro == nullptr || hoja == nullptr)
        return false;

    Rango rango = rangoEntrada;
    rango.normalizar();
    if (!hoja->coordenadaValida(rango.fila1, rango.columna1) ||
        !hoja->coordenadaValida(rango.fila2, rango.columna2))
        return false;
    if (columnaClave < rango.columna1 || columnaClave > rango.columna2)
        return false;

    const int nFilas = rango.cantidadFilas();
    const int nCols = rango.cantidadColumnas();
    if (nFilas < 2)
        return false;

    const int total = nFilas * nCols;
    DatoFila* datos = new DatoFila[total];
    int* orden = new int[nFilas];

    for (int i = 0; i < nFilas; ++i) {
        orden[i] = i;
        for (int j = 0; j < nCols; ++j) {
            const int fila = rango.fila1 + i;
            const int columna = rango.columna1 + j;
            const Celda* celda = hoja->celda(fila, columna);
            DatoFila& dato = datos[i * nCols + j];
            dato.contenido = (celda != nullptr) ? celda->contenidoCrudo() : QString();
            dato.estilo = (celda != nullptr) ? celda->estilo() : EstiloCelda();
            dato.numerica = (celda != nullptr && celda->esNumerica());
            dato.valor = dato.numerica ? celda->valorNumerico() : 0.0;
            dato.vacia = dato.contenido.trimmed().isEmpty();
        }
    }

    const int indiceClave = columnaClave - rango.columna1;

    // Insercion: estable, y no usa contenedores de la STL.
    for (int i = 1; i < nFilas; ++i) {
        const int actual = orden[i];
        int j = i - 1;
        while (j >= 0) {
            int cmp = compararClave(datos[orden[j] * nCols + indiceClave],
                                    datos[actual * nCols + indiceClave]);
            if (!ascendente)
                cmp = -cmp;
            // Los vacios siguen al final tambien en descendente.
            const DatoFila& izquierda = datos[orden[j] * nCols + indiceClave];
            const DatoFila& derecha = datos[actual * nCols + indiceClave];
            if (izquierda.vacia != derecha.vacia)
                cmp = izquierda.vacia ? 1 : -1;
            if (cmp <= 0)
                break;
            orden[j + 1] = orden[j];
            --j;
        }
        orden[j + 1] = actual;
    }

    DatoFila* ordenados = new DatoFila[total];
    for (int i = 0; i < nFilas; ++i)
        for (int j = 0; j < nCols; ++j)
            ordenados[i * nCols + j] = datos[orden[i] * nCols + j];

    libro->iniciarGrupoAcciones(ascendente ? QString("Ordenar ascendente")
                                           : QString("Ordenar descendente"));

    for (int i = 0; i < nFilas; ++i) {
        for (int j = 0; j < nCols; ++j) {
            const int fila = rango.fila1 + i;
            const int columna = rango.columna1 + j;
            Celda* celda = hoja->celda(fila, columna);
            const DatoFila& dato = ordenados[i * nCols + j];
            if (celda == nullptr)
                continue;
            if (celda->contenidoCrudo() != dato.contenido)
                libro->establecerContenidoCelda(hoja, fila, columna, dato.contenido, true);
            if (!estiloIgual(celda->estilo(), dato.estilo))
                libro->aplicarEstilo(hoja, fila, columna, dato.estilo, true);
        }
    }

    libro->finalizarGrupoAcciones();

    delete[] ordenados;
    delete[] orden;
    delete[] datos;
    return true;
}
