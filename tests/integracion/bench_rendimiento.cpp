#include <QCoreApplication>
#include <QElapsedTimer>
#include <QTemporaryDir>
#include <cstdio>
#include "ArchivoCSV.h"
#include "HojaCalculo.h"
#include "LibroTrabajo.h"
#include "Celda.h"
#include "Serializador.h"
#include "Coordenadas.h"
int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);
    QTemporaryDir td;
    // libro de 3 hojas "llenas": 100x52 de numeros + una columna de 100 formulas por hoja
    LibroTrabajo A;
    A.agregarHoja("H2"); A.agregarHoja("H3");
    QElapsedTimer t; t.start();
    for (int h = 0; h < 3; ++h) {
        HojaCalculo* hoja = A.hojaEnPosicion(h);
        while (hoja->filas() < 100) A.insertarFila(hoja, hoja->filas());
        while (hoja->columnas() < 52) A.insertarColumna(hoja, hoja->columnas());
        A.blockSignals(true);
        for (int f = 0; f < 100; ++f) for (int c = 0; c < 51; ++c)
            hoja->celda(f, c)->establecerContenido(QString::number(f * 51 + c));
        for (int f = 0; f < 100; ++f)
            hoja->celda(f, 51)->establecerContenido(QString("=SUMA(A%1:E%1)").arg(f + 1));
        A.blockSignals(false);
    }
    A.reconstruirDependencias(); A.recalcularTodo();
    std::printf("armar libro grande: %lld ms\n", (long long)t.elapsed());
    Serializador s; const QString r = td.path() + "/grande.xls3";
    t.restart(); bool ok = s.guardar(r, &A);  std::printf("guardar: %s %lld ms\n", ok ? "ok" : "FALLO", (long long)t.elapsed());
    LibroTrabajo B; B.blockSignals(true);
    t.restart(); ok = s.cargar(r, &B); std::printf("cargar : %s %lld ms\n", ok ? "ok" : "FALLO", (long long)t.elapsed());
    std::printf("  B!H1 F1 = %s\n", qPrintable(B.hojaEnPosicion(0)->celda(0,51)->textoMostrado()));
    ArchivoCSV csv; const QString rc = td.path() + "/grande.csv";
    ok = csv.exportar(rc, A.hojaEnPosicion(0), ';');
    LibroTrabajo C; C.blockSignals(true);
    t.restart(); ok = csv.importar(rc, &C, C.hojaEnPosicion(0), 0); std::printf("importar CSV 100x52: %s %lld ms\n", ok ? "ok" : "FALLO", (long long)t.elapsed());
    t.restart(); ok = csv.importar(rc, &B, B.hojaEnPosicion(0), 0); std::printf("importar CSV SOBRE hoja llena (3 hojas, 300 formulas): %s %lld ms\n", ok ? "ok" : "FALLO", (long long)t.elapsed());
    return 0;
}
