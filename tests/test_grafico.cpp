// Prueba de humo de GraficoEstadistico (Qt Charts) con plataforma "offscreen".
#include <QApplication>
#include <QFile>
#include <QTemporaryDir>
#include <cstdio>
#include "Celda.h"
#include "Coordenadas.h"
#include "GraficoEstadistico.h"
#include "HojaCalculo.h"
#include "LibroTrabajo.h"

static int g_fallos = 0;
#define COMPROBAR(c) do { if (!(c)) { ++g_fallos; std::printf("FALLO linea %d: %s\n", __LINE__, #c); } } while (0)

int main(int argc, char** argv)
{
    QApplication app(argc, argv);
    LibroTrabajo L; HojaCalculo* h = L.hojaEnPosicion(0);
    const char* nombres[] = { "A", "B", "C", "D" };
    const char* valores[] = { "50", "20", "-5", "30" };
    for (int i = 0; i < 4; ++i) {
        L.establecerContenidoCelda(h, i, 0, QString::fromLatin1(nombres[i]), true);
        L.establecerContenidoCelda(h, i, 1, QString::fromLatin1(valores[i]), true);
    }
    L.establecerContenidoCelda(h, 4, 0, QStringLiteral("texto"), true);
    L.establecerContenidoCelda(h, 4, 1, QStringLiteral("no numerico"), true);

    QTemporaryDir td;
    GraficoEstadistico g;
    g.resize(500, 350);

    COMPROBAR(g.establecerRango(h, Rango(0, 0, 4, 1), TipoGrafico::Barras, QStringLiteral("Ventas")));   // 2 columnas
    COMPROBAR(g.guardarImagen(td.path() + QStringLiteral("/barras.png")));
    COMPROBAR(QFile(td.path() + QStringLiteral("/barras.png")).size() > 1000);

    COMPROBAR(g.establecerRango(h, Rango(0, 1, 3, 1), TipoGrafico::Barras));                              // 1 columna
    COMPROBAR(g.establecerRango(h, Rango(0, 0, 3, 1), TipoGrafico::Pastel, QStringLiteral("Participación"))); // omite el -5
    COMPROBAR(g.guardarImagen(td.path() + QStringLiteral("/pastel.png")));

    for (int i = 0; i < 50; ++i)                                  // regraficar muchas veces: no debe fugar
        COMPROBAR(g.establecerRango(h, Rango(0, 0, 3, 1), (i % 2) ? TipoGrafico::Barras : TipoGrafico::Pastel));

    COMPROBAR(!g.establecerRango(h, Rango(4, 0, 4, 1), TipoGrafico::Barras));    // sin datos numericos
    COMPROBAR(!g.establecerRango(h, Rango(0, 0, 999, 1), TipoGrafico::Barras));  // fuera de limites
    COMPROBAR(!g.establecerRango(nullptr, Rango(0, 0, 1, 1), TipoGrafico::Pastel));
    g.limpiar();

    std::printf("%s\n", g_fallos == 0 ? "grafico: OK" : "grafico: CON FALLOS");
    return g_fallos == 0 ? 0 : 1;
}
