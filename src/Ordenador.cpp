#include "Ordenador.h"

#include "Celda.h"
#include "HojaCalculo.h"
#include "LibroTrabajo.h"

#include <QString>

namespace {

// Rango de "tipo" para el orden ascendente.
enum { RANGO_NUMERO = 0, RANGO_TEXTO = 1, RANGO_ERROR = 2, RANGO_VACIO = 3 };

struct Clave {
    int     rango;
    double  numero;
    QString texto;       // texto original (para desempatar)
    QString plegado;     // texto sin mayusculas ni tildes (para comparar)
    Clave() : rango(RANGO_VACIO), numero(0) {}
};

// Clave de texto INDEPENDIENTE del idioma del sistema: sin mayusculas ni tildes
// ("Ángel" queda junto a "alfa" en cualquier computadora, Linux o Windows).
QString claveTexto(const QString& texto)
{
    const QString descompuesto = texto.normalized(QString::NormalizationForm_D);
    QString limpio;
    limpio.reserve(descompuesto.size());
    for (int i = 0; i < descompuesto.size(); ++i)
        if (descompuesto.at(i).category() != QChar::Mark_NonSpacing)   // quita los acentos sueltos
            limpio += descompuesto.at(i);
    return limpio.toCaseFolded();
}

Clave leerClave(const Celda* celda)
{
    Clave k;
    if (celda == nullptr || celda->tipo() == TipoContenido::Vacio) return k;

    if (celda->error() != CodigoError::Ninguno) {
        k.rango = RANGO_ERROR;
        k.texto = celda->textoMostrado();
        k.plegado = k.texto;
    } else if (celda->esNumerica()) {
        k.rango = RANGO_NUMERO;
        k.numero = celda->valorNumerico();
    } else {
        k.rango = RANGO_TEXTO;
        k.texto = celda->textoMostrado();
        k.plegado = claveTexto(k.texto);
    }
    return k;
}

// <0 si a va antes que b, 0 si empatan, >0 si a va despues. Las vacias SIEMPRE al final.
int comparar(const Clave& a, const Clave& b, bool ascendente)
{
    if (a.rango == RANGO_VACIO && b.rango == RANGO_VACIO) return 0;
    if (a.rango == RANGO_VACIO) return 1;
    if (b.rango == RANGO_VACIO) return -1;

    int resultado = 0;
    if (a.rango != b.rango) {
        resultado = (a.rango < b.rango) ? -1 : 1;
    } else if (a.rango == RANGO_NUMERO) {
        resultado = (a.numero < b.numero) ? -1 : (a.numero > b.numero ? 1 : 0);
    } else {
        resultado = a.plegado.compare(b.plegado, Qt::CaseSensitive);
        if (resultado == 0) resultado = a.texto.compare(b.texto, Qt::CaseSensitive);
        resultado = (resultado < 0) ? -1 : (resultado > 0 ? 1 : 0);
    }
    return ascendente ? resultado : -resultado;
}

// Merge sort ESTABLE, iterativo, sobre un arreglo de indices.
void ordenarIndices(int* indices, int n, const Clave* claves, bool ascendente)
{
    if (n < 2) return;
    int* temporal = new int[n];

    for (int ancho = 1; ancho < n; ancho *= 2) {
        for (int inicio = 0; inicio < n; inicio += 2 * ancho) {
            const int medio = (inicio + ancho < n) ? inicio + ancho : n;
            const int fin   = (inicio + 2 * ancho < n) ? inicio + 2 * ancho : n;
            int i = inicio, j = medio, k = inicio;

            while (i < medio && j < fin) {
                // Se toma el de la derecha solo si va ESTRICTAMENTE antes (estabilidad).
                if (comparar(claves[indices[j]], claves[indices[i]], ascendente) < 0)
                    temporal[k++] = indices[j++];
                else
                    temporal[k++] = indices[i++];
            }
            while (i < medio) temporal[k++] = indices[i++];
            while (j < fin)   temporal[k++] = indices[j++];
        }
        for (int i = 0; i < n; ++i) indices[i] = temporal[i];
    }
    delete[] temporal;
}

bool estilosIguales(const EstiloCelda& a, const EstiloCelda& b)
{
    return a.negrita == b.negrita && a.cursiva == b.cursiva &&
           a.alineacion == b.alineacion &&
           a.colorTexto == b.colorTexto && a.colorFondo == b.colorFondo &&
           a.formato == b.formato && a.decimales == b.decimales;
}

} // namespace

bool Ordenador::ordenarRango(LibroTrabajo* libro, HojaCalculo* hoja,
                             const Rango& rangoEntrada, int columnaClave,
                             bool ascendente)
{
    if (libro == nullptr || hoja == nullptr) return false;

    Rango rango = rangoEntrada;
    rango.normalizar();
    if (!hoja->coordenadaValida(rango.fila1, rango.columna1) ||
        !hoja->coordenadaValida(rango.fila2, rango.columna2))
        return false;
    if (columnaClave < rango.columna1 || columnaClave > rango.columna2)
        return false;

    const int filas    = rango.cantidadFilas();
    const int columnas = rango.cantidadColumnas();
    if (filas < 2) return true;                       // nada que ordenar

    // ---- Instantanea del rango (contenido crudo + estilo) y claves -------
    QString*     contenidos = new QString[filas * columnas];
    EstiloCelda* estilos    = new EstiloCelda[filas * columnas];
    Clave*       claves     = new Clave[filas];
    int*         indices    = new int[filas];

    for (int i = 0; i < filas; ++i) {
        indices[i] = i;
        claves[i] = leerClave(hoja->celda(rango.fila1 + i, columnaClave));
        for (int j = 0; j < columnas; ++j) {
            const Celda* celda = hoja->celda(rango.fila1 + i, rango.columna1 + j);
            contenidos[i * columnas + j] = celda->contenidoCrudo();
            estilos[i * columnas + j]    = celda->estilo();
        }
    }

    ordenarIndices(indices, filas, claves, ascendente);

    // ---- Aplicar solo si algo cambia de lugar -----------------------------
    bool cambia = false;
    for (int i = 0; i < filas; ++i)
        if (indices[i] != i) { cambia = true; break; }

    if (cambia) {
        libro->iniciarGrupoAcciones(QStringLiteral("Ordenar"));
        for (int i = 0; i < filas; ++i) {
            const int origen = indices[i];
            if (origen == i) continue;
            for (int j = 0; j < columnas; ++j) {
                const int fila    = rango.fila1 + i;
                const int columna = rango.columna1 + j;
                const QString&     contenido = contenidos[origen * columnas + j];
                const EstiloCelda& estilo    = estilos[origen * columnas + j];

                libro->establecerContenidoCelda(hoja, fila, columna, contenido);
                if (!estilosIguales(hoja->celda(fila, columna)->estilo(), estilo))
                    libro->aplicarEstilo(hoja, fila, columna, estilo);
            }
        }
        libro->finalizarGrupoAcciones();
    }

    delete[] indices;
    delete[] claves;
    delete[] estilos;
    delete[] contenidos;
    return true;
}
