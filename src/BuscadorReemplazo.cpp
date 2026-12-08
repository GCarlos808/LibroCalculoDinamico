#include "BuscadorReemplazo.h"

#include "Celda.h"
#include "HojaCalculo.h"
#include "LibroTrabajo.h"

BuscadorReemplazo::BuscadorReemplazo()
    : mayusculas(false), completa(false)
{
}

void BuscadorReemplazo::configurar(const QString& textoBuscar, bool distinguirMayusculas, bool celdaCompleta)
{
    buscado = textoBuscar;
    mayusculas = distinguirMayusculas;
    completa = celdaCompleta;
}

bool BuscadorReemplazo::coincide(const QString& texto) const
{
    if (buscado.isEmpty())
        return false;

    const Qt::CaseSensitivity modo = mayusculas ? Qt::CaseSensitive : Qt::CaseInsensitive;
    if (completa)
        return texto.compare(buscado, modo) == 0;
    return texto.contains(buscado, modo);
}

bool BuscadorReemplazo::buscarSiguiente(const HojaCalculo* hoja, int& fila, int& columna) const
{
    if (hoja == nullptr || buscado.isEmpty())
        return false;

    const int filas = hoja->filas();
    const int columnas = hoja->columnas();
    const int total = filas * columnas;
    if (total <= 0)
        return false;

    int indice = 0;
    if (fila >= 0 && columna >= 0 && fila < filas && columna < columnas)
        indice = fila * columnas + columna;
    else
        indice = -1;

    for (int paso = 1; paso <= total; ++paso) {
        const int i = (indice + paso) % total;
        const int f = i / columnas;
        const int c = i % columnas;
        const Celda* celda = hoja->celda(f, c);
        if (celda == nullptr)
            continue;
        if (coincide(celda->contenidoCrudo()) || coincide(celda->textoMostrado())) {
            fila = f;
            columna = c;
            return true;
        }
    }
    return false;
}

bool BuscadorReemplazo::reemplazarEnCelda(LibroTrabajo* libro, HojaCalculo* hoja,
                                          int fila, int columna, const QString& reemplazo)
{
    if (libro == nullptr || hoja == nullptr || !hoja->coordenadaValida(fila, columna))
        return false;

    Celda* celda = hoja->celda(fila, columna);
    if (celda == nullptr)
        return false;

    const QString crudo = celda->contenidoCrudo();
    const Qt::CaseSensitivity modo = mayusculas ? Qt::CaseSensitive : Qt::CaseInsensitive;
    QString nuevo = crudo;

    if (completa) {
        if (!coincide(crudo))
            return false;
        nuevo = reemplazo;
    } else {
        if (!crudo.contains(buscado, modo))
            return false;
        nuevo.replace(buscado, reemplazo, modo);
    }

    if (nuevo == crudo)
        return false;

    libro->establecerContenidoCelda(hoja, fila, columna, nuevo, true);
    return true;
}

int BuscadorReemplazo::reemplazarTodo(LibroTrabajo* libro, HojaCalculo* hoja, const QString& reemplazo)
{
    if (libro == nullptr || hoja == nullptr || buscado.isEmpty())
        return 0;

    libro->iniciarGrupoAcciones("Reemplazar todo");
    int cambios = 0;

    for (int f = 0; f < hoja->filas(); ++f) {
        for (int c = 0; c < hoja->columnas(); ++c) {
            if (reemplazarEnCelda(libro, hoja, f, c, reemplazo))
                ++cambios;
        }
    }

    libro->finalizarGrupoAcciones();
    return cambios;
}
