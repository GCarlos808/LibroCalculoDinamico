#include "BuscadorReemplazo.h"

#include "Celda.h"
#include "HojaCalculo.h"
#include "LibroTrabajo.h"

BuscadorReemplazo::BuscadorReemplazo()
    : mayusculas(false), completa(false) {}

void BuscadorReemplazo::configurar(const QString& textoBuscar,
                                   bool distinguirMayusculas, bool celdaCompleta)
{
    buscado    = textoBuscar;
    mayusculas = distinguirMayusculas;
    completa   = celdaCompleta;
}

bool BuscadorReemplazo::coincide(const QString& texto) const
{
    if (buscado.isEmpty()) return false;
    const Qt::CaseSensitivity cs = mayusculas ? Qt::CaseSensitive : Qt::CaseInsensitive;
    if (completa) return texto.compare(buscado, cs) == 0;
    return texto.contains(buscado, cs);
}

QString BuscadorReemplazo::sustituir(const QString& original, const QString& reemplazo) const
{
    if (completa) return reemplazo;                       // la celda completa se reemplaza
    const Qt::CaseSensitivity cs = mayusculas ? Qt::CaseSensitive : Qt::CaseInsensitive;
    QString nuevo = original;
    nuevo.replace(buscado, reemplazo, cs);
    return nuevo;
}

bool BuscadorReemplazo::buscarSiguiente(const HojaCalculo* hoja, int& fila, int& columna) const
{
    if (hoja == nullptr || buscado.isEmpty()) return false;

    const int columnas = hoja->columnas();
    const int total    = hoja->filas() * columnas;
    const int inicio   = hoja->coordenadaValida(fila, columna) ? fila * columnas + columna : -1;

    for (int paso = 1; paso <= total; ++paso) {
        const int pos = (inicio + paso) % total;
        const int f = pos / columnas;
        const int c = pos % columnas;

        const Celda* celda = hoja->celda(f, c);
        if (celda == nullptr || celda->tipo() == TipoContenido::Vacio) continue;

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
    if (libro == nullptr || hoja == nullptr) return false;
    const Celda* celda = hoja->celda(fila, columna);
    if (celda == nullptr) return false;

    const QString original = celda->contenidoCrudo();
    if (!coincide(original)) return false;                // solo sobre el contenido crudo

    const QString nuevo = sustituir(original, reemplazo);
    if (nuevo == original) return false;

    libro->establecerContenidoCelda(hoja, fila, columna, nuevo);
    return true;
}

int BuscadorReemplazo::reemplazarTodo(LibroTrabajo* libro, HojaCalculo* hoja,
                                      const QString& reemplazo)
{
    if (libro == nullptr || hoja == nullptr || buscado.isEmpty()) return 0;

    int cambiadas = 0;
    libro->iniciarGrupoAcciones(QStringLiteral("Reemplazar todo"));
    for (int f = 0; f < hoja->filas(); ++f)
        for (int c = 0; c < hoja->columnas(); ++c)
            if (reemplazarEnCelda(libro, hoja, f, c, reemplazo))
                ++cambiadas;
    libro->finalizarGrupoAcciones();
    return cambiadas;
}
