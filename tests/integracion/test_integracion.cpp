// Pruebas de INTEGRACION de la Persona 5 con los modulos REALES del grupo
// (LibroTrabajo, EvaluadorFormulas, HojaCalculo, Celda...) y la ventana.
#include <QApplication>
#include <QCheckBox>
#include <QDir>
#include <QDockWidget>
#include <QFile>
#include <QLineEdit>
#include <QPushButton>
#include <QTabWidget>
#include <QTableWidget>
#include <QTemporaryDir>
#include <QTimer>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>

#include "ArchivoCSV.h"
#include "BuscadorReemplazo.h"
#include "Celda.h"
#include "DialogoBuscarReemplazar.h"
#include "GraficoEstadistico.h"
#include "HojaCalculo.h"
#include "LibroTrabajo.h"
#include "Ordenador.h"
#include "PilaHistorial.h"
#include "Serializador.h"

#define private public          // SOLO en esta prueba: para llamar a los metodos privados de la ventana
#include "VentanaPrincipal.h"
#undef private

static int g_total = 0, g_fallos = 0;
#define OK(cond) do { ++g_total; if (!(cond)) { ++g_fallos; std::printf("  FALLO (linea %d): %s\n", __LINE__, #cond); } } while (0)
#define IGUALES(a, b) do { ++g_total; const QString _a = (a), _b = (b); if (_a != _b) { ++g_fallos; \
    std::printf("  FALLO (linea %d): %s\n     obtenido: [%s]\n     esperado: [%s]\n", __LINE__, #a, qPrintable(_a), qPrintable(_b)); } } while (0)

static QString mostrado(LibroTrabajo& l, int hoja, int f, int c) { return l.hojaEnPosicion(hoja)->celda(f, c)->textoMostrado(); }
static QString crudo(LibroTrabajo& l, int hoja, int f, int c)    { return l.hojaEnPosicion(hoja)->celda(f, c)->contenidoCrudo(); }
static void poner(LibroTrabajo& l, int hoja, int f, int c, const QString& t) { l.establecerContenidoCelda(l.hojaEnPosicion(hoja), f, c, t); }
static std::string leer(const QString& r) { std::ifstream f(r.toStdString(), std::ios::binary); std::stringstream s; s << f.rdbuf(); return s.str(); }

// ---------------------------------------------------------------------
static void pruebaXls3Real(const QString& dir)
{
    std::printf("[xls3 + modulos reales]\n");
    LibroTrabajo A;
    A.renombrarHoja(A.hojaEnPosicion(0), QStringLiteral("Ventas"));
    poner(A, 0, 0, 0, QStringLiteral("10"));
    poner(A, 0, 1, 0, QStringLiteral("20"));
    poner(A, 0, 2, 0, QStringLiteral("30"));
    poner(A, 0, 3, 0, QStringLiteral("=SUMA(A1:A3)"));
    poner(A, 0, 0, 1, QStringLiteral("=A1*2"));
    poner(A, 0, 4, 0, QStringLiteral("a|b \\ \"c\"\nlinea2"));
    EstiloCelda e; e.negrita = true; e.colorFondo = 0x00FF00; e.formato = FormatoNumerico::Moneda;
    A.aplicarEstilo(A.hojaEnPosicion(0), 3, 0, e);
    A.agregarHoja(QStringLiteral("Resumen"));
    poner(A, 1, 0, 0, QStringLiteral("=Ventas!A4+1"));            // referencia ENTRE hojas
    while (A.hojaEnPosicion(1)->filas() < 70) A.insertarFila(A.hojaEnPosicion(1), A.hojaEnPosicion(1)->filas());
    A.establecerHojaActiva(A.hojaEnPosicion(1));
    IGUALES(mostrado(A, 1, 0, 0), QStringLiteral("61"));

    Serializador s; const QString ruta = dir + QStringLiteral("/real.xls3");
    OK(s.guardar(ruta, &A));

    LibroTrabajo B; poner(B, 0, 0, 0, QStringLiteral("basura")); B.agregarHoja(QStringLiteral("Sobra"));
    OK(s.cargar(ruta, &B));
    OK(B.cantidadHojas() == 2);
    IGUALES(B.hojaEnPosicion(0)->nombre(), QStringLiteral("Ventas"));
    IGUALES(B.hojaEnPosicion(1)->nombre(), QStringLiteral("Resumen"));
    OK(B.hojaEnPosicion(1)->filas() == 70);
    IGUALES(crudo(B, 0, 3, 0), QStringLiteral("=SUMA(A1:A3)"));          // formula original intacta
    IGUALES(mostrado(B, 0, 3, 0), QStringLiteral("60"));                  // y RECALCULADA al cargar
    IGUALES(mostrado(B, 0, 0, 1), QStringLiteral("20"));
    IGUALES(mostrado(B, 1, 0, 0), QStringLiteral("61"));                  // la que cruza hojas tambien
    IGUALES(crudo(B, 0, 4, 0), QStringLiteral("a|b \\ \"c\"\nlinea2"));
    OK(B.hojaEnPosicion(0)->celda(3, 0)->estilo().negrita);
    OK(B.hojaEnPosicion(0)->celda(3, 0)->estilo().colorFondo == 0x00FF00u);
    OK(B.hojaActiva() == B.hojaEnPosicion(1));
    OK(!B.historial()->puedeDeshacer());                                  // cargar limpia el historial

    // La cascada sigue viva despues de cargar (las dependencias se reconstruyeron)
    poner(B, 0, 0, 0, QStringLiteral("100"));
    IGUALES(mostrado(B, 0, 3, 0), QStringLiteral("150"));
    IGUALES(mostrado(B, 1, 0, 0), QStringLiteral("151"));
}

// ---------------------------------------------------------------------
static void pruebaCsvReal(const QString& dir)
{
    std::printf("[CSV + modulos reales]\n");
    LibroTrabajo A;
    poner(A, 0, 0, 0, QStringLiteral("Producto")); poner(A, 0, 0, 1, QStringLiteral("Precio"));
    poner(A, 0, 1, 0, QStringLiteral("Café")); poner(A, 0, 1, 1, QStringLiteral("2.5"));
    poner(A, 0, 2, 0, QStringLiteral("Té"));   poner(A, 0, 2, 1, QStringLiteral("1.25"));
    poner(A, 0, 3, 0, QStringLiteral("Total")); poner(A, 0, 3, 1, QStringLiteral("=SUMA(B2:B3)"));
    ArchivoCSV csv; const QString ruta = dir + QStringLiteral("/ventas.csv");
    OK(csv.exportar(ruta, A.hojaEnPosicion(0), ';'));
    OK(leer(ruta) == std::string("\xEF\xBB\xBF" "Producto;Precio\r\nCaf\xC3\xA9;2,5\r\nT\xC3\xA9;1,25\r\nTotal;3,75\r\n"));  // la formula sale como VALOR

    LibroTrabajo B; poner(B, 0, 9, 9, QStringLiteral("viejo")); poner(B, 0, 8, 8, QStringLiteral("x"));
    poner(B, 0, 0, 5, QStringLiteral("=B2*10"));                          // formula que dependera de lo importado
    OK(csv.importar(ruta, &B, B.hojaEnPosicion(0), 0));
    IGUALES(crudo(B, 0, 1, 1), QStringLiteral("2.5"));                    // 2,5 -> 2.5 (numero real)
    OK(B.hojaEnPosicion(0)->celda(1, 1)->esNumerica());
    IGUALES(crudo(B, 0, 9, 9), QString());                                // reemplazo la hoja
    IGUALES(crudo(B, 0, 0, 5), QString());                                // (la formula previa tambien se borro)
    OK(!B.historial()->puedeDeshacer());                                  // importar limpia el historial
    poner(B, 0, 4, 0, QStringLiteral("=SUMA(B2:B3)*2"));                  // lo importado ya es operable
    IGUALES(mostrado(B, 0, 4, 0), QStringLiteral("7.5"));
}

// ---------------------------------------------------------------------
static void pruebaOrdenadorReal()
{
    std::printf("[Ordenador + modulos reales]\n");
    LibroTrabajo L; HojaCalculo* h = L.hojaEnPosicion(0);
    // A = clave (numeros, uno por FORMULA, uno vacio), B = nombre que debe acompanar a la clave
    poner(L, 0, 0, 0, QStringLiteral("5"));        poner(L, 0, 0, 1, QStringLiteral("e"));
    poner(L, 0, 1, 0, QStringLiteral("=1+2"));     poner(L, 0, 1, 1, QStringLiteral("c"));
    poner(L, 0, 2, 0, QStringLiteral("9"));        poner(L, 0, 2, 1, QStringLiteral("i"));
    poner(L, 0, 3, 0, QString());                  poner(L, 0, 3, 1, QStringLiteral("vacio"));
    poner(L, 0, 4, 0, QStringLiteral("1"));        poner(L, 0, 4, 1, QStringLiteral("a"));
    poner(L, 0, 5, 0, QStringLiteral("3"));        poner(L, 0, 5, 1, QStringLiteral("c2"));   // empata con =1+2 (estabilidad)
    EstiloCelda e; e.negrita = true; L.aplicarEstilo(h, 4, 1, e);          // el estilo viaja con la celda

    OK(Ordenador::ordenarRango(&L, h, Rango(0, 0, 5, 1), 0, true));
    const char* clavesAsc[]  = { "1", "3", "3", "5", "9", "" };
    const char* nombresAsc[] = { "a", "c", "c2", "e", "i", "vacio" };      // c antes que c2 = ESTABLE
    for (int f = 0; f < 6; ++f) {
        IGUALES(mostrado(L, 0, f, 0), QString::fromLatin1(clavesAsc[f]));
        IGUALES(mostrado(L, 0, f, 1), QString::fromLatin1(nombresAsc[f]));
    }
    IGUALES(crudo(L, 0, 1, 0), QStringLiteral("=1+2"));                    // la formula viaja como formula
    OK(h->celda(0, 1)->estilo().negrita && !h->celda(4, 1)->estilo().negrita);

    OK(Ordenador::ordenarRango(&L, h, Rango(0, 0, 5, 1), 0, false));
    const char* clavesDesc[] = { "9", "5", "3", "3", "1", "" };
    for (int f = 0; f < 6; ++f) IGUALES(mostrado(L, 0, f, 0), QString::fromLatin1(clavesDesc[f]));   // vacias SIEMPRE al final

    // texto con tildes + numeros mezclados: numeros < texto
    LibroTrabajo T; HojaCalculo* ht = T.hojaEnPosicion(0);
    const char* datos[] = { "zeta", "7", "Ángel", "alfa", "2" };
    for (int f = 0; f < 5; ++f) poner(T, 0, f, 0, QString::fromUtf8(datos[f]));
    OK(Ordenador::ordenarRango(&T, ht, Rango(0, 0, 4, 0), 0, true));
    IGUALES(mostrado(T, 0, 0, 0), QStringLiteral("2"));
    IGUALES(mostrado(T, 0, 1, 0), QStringLiteral("7"));
    IGUALES(mostrado(T, 0, 2, 0), QStringLiteral("alfa"));                 // "Ángel" va CON la A, no despues de la Z
    IGUALES(mostrado(T, 0, 3, 0), QStringLiteral("Ángel"));
    IGUALES(mostrado(T, 0, 4, 0), QStringLiteral("zeta"));

    // argumentos invalidos y casos limite
    OK(!Ordenador::ordenarRango(nullptr, h, Rango(0, 0, 1, 1), 0, true));
    OK(!Ordenador::ordenarRango(&L, nullptr, Rango(0, 0, 1, 1), 0, true));
    OK(!Ordenador::ordenarRango(&L, h, Rango(0, 0, 5, 1), 7, true));       // clave fuera del rango
    OK(!Ordenador::ordenarRango(&L, h, Rango(0, 0, 999, 1), 0, true));     // rango fuera de la hoja
    OK(Ordenador::ordenarRango(&L, h, Rango(2, 0, 2, 1), 0, true));        // una sola fila: nada que hacer

    // Deshacer revierte lo ordenado (cada edicion es una accion mientras los grupos no existan)
    LibroTrabajo U; HojaCalculo* hu = U.hojaEnPosicion(0);
    poner(U, 0, 0, 0, QStringLiteral("3")); poner(U, 0, 1, 0, QStringLiteral("1")); poner(U, 0, 2, 0, QStringLiteral("2"));
    OK(Ordenador::ordenarRango(&U, hu, Rango(0, 0, 2, 0), 0, true));
    IGUALES(mostrado(U, 0, 0, 0), QStringLiteral("1"));
    int pasos = 0; while (U.deshacer() && pasos < 100) ++pasos;
    OK(pasos >= 3);                                                          // deshizo las 3 ediciones de datos + el ordenamiento
    OK(crudo(U, 0, 0, 0).isEmpty());                                         // hasta dejar la hoja como al principio
}

// ---------------------------------------------------------------------
static void pruebaBuscadorReal()
{
    std::printf("[Buscador + modulos reales]\n");
    LibroTrabajo L; HojaCalculo* h = L.hojaEnPosicion(0);
    poner(L, 0, 0, 0, QStringLiteral("Casa"));
    poner(L, 0, 0, 2, QStringLiteral("la casa blanca"));
    poner(L, 0, 1, 0, QStringLiteral("10")); poner(L, 0, 2, 0, QStringLiteral("20"));
    poner(L, 0, 3, 0, QStringLiteral("=SUMA(A2:A3)"));                    // muestra 30
    poner(L, 0, 5, 1, QStringLiteral("CASA"));

    BuscadorReemplazo b; int f = -1, c = -1;
    b.configurar(QStringLiteral("casa"), false, false);
    OK(b.buscarSiguiente(h, f, c) && f == 0 && c == 0);
    OK(b.buscarSiguiente(h, f, c) && f == 0 && c == 2);
    OK(b.buscarSiguiente(h, f, c) && f == 5 && c == 1);
    OK(b.buscarSiguiente(h, f, c) && f == 0 && c == 0);                  // da la vuelta
    b.configurar(QStringLiteral("casa"), true, false);                   // distinguir mayusculas
    f = -1; c = -1; OK(b.buscarSiguiente(h, f, c) && f == 0 && c == 2);
    OK(b.buscarSiguiente(h, f, c) && f == 0 && c == 2);                  // una sola coincidencia: se repite
    b.configurar(QStringLiteral("casa"), false, true);                   // celda completa
    f = -1; c = -1; OK(b.buscarSiguiente(h, f, c) && f == 0 && c == 0);
    OK(b.buscarSiguiente(h, f, c) && f == 5 && c == 1);                  // "la casa blanca" NO coincide completa
    b.configurar(QStringLiteral("30"), false, false);                    // busca en el RESULTADO de la formula
    f = -1; c = -1; OK(b.buscarSiguiente(h, f, c) && f == 3 && c == 0);
    OK(!b.reemplazarEnCelda(&L, h, 3, 0, QStringLiteral("99")));         // pero NO se reemplaza el resultado
    IGUALES(crudo(L, 0, 3, 0), QStringLiteral("=SUMA(A2:A3)"));
    b.configurar(QStringLiteral("zzz"), false, false);
    f = -1; c = -1; OK(!b.buscarSiguiente(h, f, c));
    b.configurar(QString(), false, false);
    OK(!b.buscarSiguiente(h, f, c));

    // reemplazar
    b.configurar(QStringLiteral("casa"), false, false);
    OK(b.reemplazarEnCelda(&L, h, 0, 2, QStringLiteral("casa grande")));
    IGUALES(crudo(L, 0, 0, 2), QStringLiteral("la casa grande blanca"));
    OK(b.reemplazarTodo(&L, h, QStringLiteral("X")) == 3);               // "Casa", "la casa grande blanca", "CASA"
    IGUALES(crudo(L, 0, 0, 0), QStringLiteral("X"));
    IGUALES(crudo(L, 0, 0, 2), QStringLiteral("la X grande blanca"));
    IGUALES(crudo(L, 0, 5, 1), QStringLiteral("X"));
    OK(b.reemplazarTodo(&L, h, QStringLiteral("X")) == 0);               // ya no hay nada
    // reemplazar dentro de una FORMULA la modifica y se recalcula
    b.configurar(QStringLiteral("A2:A3"), false, false);
    OK(b.reemplazarTodo(&L, h, QStringLiteral("A2:A2")) == 1);
    IGUALES(mostrado(L, 0, 3, 0), QStringLiteral("10"));
    // vaciar con reemplazo vacio
    b.configurar(QStringLiteral("X"), true, true);
    OK(b.reemplazarTodo(&L, h, QString()) == 2);
    IGUALES(crudo(L, 0, 0, 0), QString());
}

// ---------------------------------------------------------------------
static QPushButton* boton(QWidget* w, const QString& texto)
{
    const auto botones = w->findChildren<QPushButton*>();
    for (QPushButton* b : botones) if (b->text().remove('&') == texto) return b;
    return nullptr;
}

static void pruebaVentana(const QString& dir)
{
    std::printf("[ventana completa (offscreen)]\n");
    VentanaPrincipal w; w.show();

    // sin libro: nada debe fallar ni cerrar la app
    w.alOrdenarAscendente(); w.alBuscarReemplazar(); w.alGuardarXls3(); w.alGraficarBarras(); w.alExportarCSV();
    OK(w.libro == nullptr);

    w.alNuevoLibro();
    OK(w.libro != nullptr && w.pestanas->count() == 1);
    w.libro->establecerContenidoCelda(w.libro->hojaActiva(), 0, 0, QStringLiteral("30"));
    w.libro->establecerContenidoCelda(w.libro->hojaActiva(), 1, 0, QStringLiteral("10"));
    w.libro->establecerContenidoCelda(w.libro->hojaActiva(), 2, 0, QStringLiteral("20"));
    w.libro->establecerContenidoCelda(w.libro->hojaActiva(), 0, 1, QStringLiteral("c"));
    w.libro->establecerContenidoCelda(w.libro->hojaActiva(), 1, 1, QStringLiteral("a"));
    w.libro->establecerContenidoCelda(w.libro->hojaActiva(), 2, 1, QStringLiteral("b"));
    w.libro->establecerContenidoCelda(w.libro->hojaActiva(), 3, 0, QStringLiteral("=SUMA(A1:A3)"));
    OK(w.tabla->item(0, 0) != nullptr && w.tabla->item(0, 0)->text() == QLatin1String("30"));

    // ordenar: seleccion con el raton A1:B3
    w.tabla->setCurrentCell(0, 0);
    w.tabla->setRangeSelected(QTableWidgetSelectionRange(0, 0, 2, 1), true);
    Rango r; bool una = false;
    OK(w.rangoSeleccionado(r, una) && !una && r.fila2 == 2 && r.columna2 == 1);
    OK(w.ordenarSeleccion(true));
    IGUALES(w.tabla->item(0, 0)->text(), QStringLiteral("10"));            // la CUADRICULA se refresco
    IGUALES(w.tabla->item(0, 1)->text(), QStringLiteral("a"));
    IGUALES(w.tabla->item(2, 0)->text(), QStringLiteral("30"));
    OK(w.ordenarSeleccion(false));
    IGUALES(w.tabla->item(0, 0)->text(), QStringLiteral("30"));
    IGUALES(w.tabla->item(0, 1)->text(), QStringLiteral("c"));
    IGUALES(w.tabla->item(3, 0)->text(), QStringLiteral("60"));            // la suma no cambia con el orden

    // seleccion discontinua -> se rechaza sin tocar nada (el mensaje es modal: se cierra con un timer)
    w.tabla->clearSelection();
    w.tabla->setRangeSelected(QTableWidgetSelectionRange(0, 0, 0, 0), true);
    w.tabla->setRangeSelected(QTableWidgetSelectionRange(2, 1, 2, 1), true);
    OK(!w.rangoSeleccionado(r, una));
    w.tabla->clearSelection();

    // guardar -> nuevo libro -> abrir
    w.libro->agregarHoja(QStringLiteral("Segunda"));
    w.construirVistaDelLibro();
    OK(w.pestanas->count() == 2);
    const QString ruta = dir + QStringLiteral("/ventana.xls3");
    OK(w.guardarEn(ruta));
    OK(w.rutaActual == ruta);
    w.alNuevoLibro();
    OK(w.pestanas->count() == 1 && w.rutaActual.isEmpty());
    IGUALES(w.tabla->item(0, 0)->text(), QString());
    OK(w.abrirArchivo(ruta));
    OK(w.pestanas->count() == 2);
    IGUALES(w.pestanas->tabText(1), QStringLiteral("Segunda"));
    w.pestanas->setCurrentIndex(0);
    IGUALES(w.tabla->item(0, 0)->text(), QStringLiteral("30"));
    IGUALES(w.tabla->item(3, 0)->text(), QStringLiteral("60"));
    OK(w.windowTitle().contains(QStringLiteral("ventana.xls3")));
    OK(!w.abrirArchivo(dir + QStringLiteral("/no_existe.xls3")));            // falla sin destruir el libro abierto
    // (el QMessageBox.warning es modal; en pruebas se descarta con el timer de main)
    OK(w.pestanas->count() == 2);
    IGUALES(w.libro->hojaEnPosicion(0)->celda(0, 0)->textoMostrado(), QStringLiteral("30"));

    // CSV desde la ventana
    w.pestanas->setCurrentIndex(0);
    const QString csv = dir + QStringLiteral("/ventana.csv");
    OK(w.exportarCSVA(csv, ';'));
    OK(leer(csv).find("30;c") != std::string::npos);
    w.alNuevoLibro();
    OK(w.importarCSVDesde(csv, 0));
    IGUALES(w.tabla->item(0, 0)->text(), QStringLiteral("30"));
    IGUALES(w.tabla->item(2, 1)->text(), QStringLiteral("a"));               // ya reordenado desde el estado guardado
    OK(!w.libro->historial()->puedeDeshacer());

    // graficos desde la ventana
    w.tabla->clearSelection();
    w.tabla->setRangeSelected(QTableWidgetSelectionRange(0, 0, 2, 0), true);
    OK(w.panelGraficos == nullptr);
    w.graficar(false);
    OK(w.panelGraficos != nullptr && w.panelGraficos->isVisible() == true && w.grafico != nullptr);
    w.graficar(true);                                                         // regraficar
    w.alGraficarBarras();
    QDockWidget* panel = w.panelGraficos;
    w.alNuevoLibro();                                                         // un libro nuevo limpia el grafico
    OK(w.panelGraficos == panel);

    // Buscar y reemplazar: dialogo real manejado por sus botones
    w.libro->establecerContenidoCelda(w.libro->hojaActiva(), 4, 2, QStringLiteral("hola mundo"));
    w.libro->establecerContenidoCelda(w.libro->hojaActiva(), 6, 3, QStringLiteral("mundo cruel"));
    w.tabla->setCurrentCell(0, 0);
    w.alBuscarReemplazar();
    DialogoBuscarReemplazar* d = w.findChild<DialogoBuscarReemplazar*>(QStringLiteral("dialogoBuscarReemplazar"));
    OK(d != nullptr && d->isVisible());
    w.alBuscarReemplazar();                                                   // no crea un segundo cuadro
    OK(w.findChildren<DialogoBuscarReemplazar*>().size() == 1);
    d->findChildren<QLineEdit*>().at(0)->setText(QStringLiteral("mundo"));
    d->findChildren<QLineEdit*>().at(1)->setText(QStringLiteral("planeta"));
    boton(d, QStringLiteral("Buscar siguiente"))->click();
    OK(w.tabla->currentRow() == 4 && w.tabla->currentColumn() == 2);          // la cuadricula salta a la celda
    boton(d, QStringLiteral("Reemplazar"))->click();                          // reemplaza y avanza a la siguiente
    IGUALES(w.libro->hojaActiva()->celda(4, 2)->contenidoCrudo(), QStringLiteral("hola planeta"));
    IGUALES(w.tabla->item(4, 2)->text(), QStringLiteral("hola planeta"));
    OK(w.tabla->currentRow() == 6 && w.tabla->currentColumn() == 3);
    d->findChildren<QLineEdit*>().at(0)->setText(QStringLiteral("planeta"));
    boton(d, QStringLiteral("Reemplazar todo"))->click();
    IGUALES(w.libro->hojaActiva()->celda(4, 2)->contenidoCrudo(), QStringLiteral("hola planeta"));   // ya no hay "mundo"
    d->findChildren<QLineEdit*>().at(0)->setText(QStringLiteral("mundo"));
    d->findChildren<QLineEdit*>().at(1)->setText(QStringLiteral("M"));
    boton(d, QStringLiteral("Reemplazar todo"))->click();
    IGUALES(w.libro->hojaActiva()->celda(6, 3)->contenidoCrudo(), QStringLiteral("M cruel"));
    IGUALES(w.tabla->item(6, 3)->text(), QStringLiteral("M cruel"));
    boton(d, QStringLiteral("Cerrar"))->click();
    QApplication::processEvents(); QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    OK(w.findChild<DialogoBuscarReemplazar*>(QStringLiteral("dialogoBuscarReemplazar")) == nullptr);
}

int main(int argc, char** argv)
{
    QApplication app(argc, argv);
    QTemporaryDir td(QDir::tempPath() + QStringLiteral("/integración ñ_XXXXXX"));
    if (!td.isValid()) return 2;

    // Los QMessageBox son modales: en pruebas se cierran solos para que la ejecucion no se cuelgue.
    QTimer cierra; cierra.setInterval(50);
    QObject::connect(&cierra, &QTimer::timeout, [] {
        if (QWidget* m = QApplication::activeModalWidget()) m->close();
    });
    cierra.start();

    pruebaXls3Real(td.path());
    pruebaCsvReal(td.path());
    pruebaOrdenadorReal();
    pruebaBuscadorReal();
    pruebaVentana(td.path());

    std::printf("\n%d comprobaciones, %d fallos\n", g_total, g_fallos);
    return g_fallos == 0 ? 0 : 1;
}
