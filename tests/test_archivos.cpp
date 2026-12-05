// Pruebas de Serializador (.xls3) y ArchivoCSV. Persona 5.
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>

#include "ArchivoCSV.h"
#include "Celda.h"
#include "HojaCalculo.h"
#include "LibroTrabajo.h"
#include "Serializador.h"

extern int g_gruposIniciados, g_gruposFinalizados, g_recalculos, g_reconstrucciones, g_edicionesRegistradas;

static int g_total = 0, g_fallos = 0;
#define COMPROBAR(cond) do { ++g_total; if (!(cond)) { ++g_fallos; \
    std::printf("  FALLO (linea %d): %s\n", __LINE__, #cond); } } while (0)
#define COMPROBAR_IGUALES(a, b) do { ++g_total; if (!((a) == (b))) { ++g_fallos; \
    std::printf("  FALLO (linea %d): %s == %s\n     obtenido: [%s]\n     esperado: [%s]\n", __LINE__, #a, #b, \
    qPrintable(QString(a)), qPrintable(QString(b))); } } while (0)

static std::string leer(const QString& ruta)
{
    std::ifstream f(ruta.toStdString(), std::ios::binary);
    std::stringstream ss; ss << f.rdbuf(); return ss.str();
}
static void escribir(const QString& ruta, const std::string& datos)
{
    std::ofstream f(ruta.toStdString(), std::ios::binary | std::ios::trunc);
    f.write(datos.data(), static_cast<std::streamsize>(datos.size()));
}
static void poner(LibroTrabajo& l, HojaCalculo* h, int f, int c, const QString& t)
{ l.establecerContenidoCelda(h, f, c, t, true); }

static bool igualesLibros(const LibroTrabajo& a, const LibroTrabajo& b)
{
    if (a.cantidadHojas() != b.cantidadHojas()) { std::printf("  hojas distintas\n"); return false; }
    for (int i = 0; i < a.cantidadHojas(); ++i) {
        const HojaCalculo* x = a.hojaEnPosicion(i); const HojaCalculo* y = b.hojaEnPosicion(i);
        if (x->nombre() != y->nombre() || x->filas() != y->filas() || x->columnas() != y->columnas()) {
            std::printf("  hoja %d: nombre/tamano distinto\n", i); return false; }
        for (int f = 0; f < x->filas(); ++f)
            for (int c = 0; c < x->columnas(); ++c) {
                const Celda* p = x->celda(f, c); const Celda* q = y->celda(f, c);
                const EstiloCelda& e1 = p->estilo(); const EstiloCelda& e2 = q->estilo();
                if (p->contenidoCrudo() != q->contenidoCrudo() ||
                    e1.negrita != e2.negrita || e1.cursiva != e2.cursiva || e1.alineacion != e2.alineacion ||
                    e1.colorTexto != e2.colorTexto || e1.colorFondo != e2.colorFondo ||
                    e1.formato != e2.formato || e1.decimales != e2.decimales) {
                    std::printf("  hoja %d celda (%d,%d) distinta\n", i, f, c); return false; }
            }
    }
    return a.hojaActiva() == a.hojaEnPosicion(0) ? b.hojaActiva() == b.hojaEnPosicion(0)
         : (a.hojaActiva() != nullptr && b.hojaActiva() != nullptr && a.hojaActiva()->nombre() == b.hojaActiva()->nombre());
}

// ---------------------------------------------------------------------
static void pruebaXls3(const QString& dir)
{
    std::printf("[.xls3] ida y vuelta\n");
    LibroTrabajo A;
    HojaCalculo* h0 = A.hojaEnPosicion(0);
    A.renombrarHoja(h0, QStringLiteral("Presupuesto|2026"));
    poner(A, h0, 0, 0, QStringLiteral("Nombre"));
    poner(A, h0, 0, 1, QStringLiteral("Nota"));
    poner(A, h0, 1, 0, QStringLiteral("Ana; \"la\" mejor"));
    poner(A, h0, 1, 1, QStringLiteral("3.5"));
    poner(A, h0, 2, 0, QStringLiteral("=SUMA(B1:B5)"));
    poner(A, h0, 3, 0, QStringLiteral("línea1\nlínea2 | con barra \\ y ñ"));
    poner(A, h0, 5, 0, QStringLiteral("=A1&\"|\""));
    poner(A, h0, 6, 0, QStringLiteral("termina en barra\\"));
    poner(A, h0, 7, 0, QStringLiteral("\\n literal"));
    poner(A, h0, 8, 0, QStringLiteral("crlf\r\nfin"));
    EstiloCelda e1; e1.negrita = true; e1.colorFondo = 0xFFFF00; e1.alineacion = Alineacion::Centro;
    A.aplicarEstilo(h0, 4, 4, e1, true);                       // celda SOLO con estilo
    EstiloCelda e2; e2.cursiva = true; e2.colorTexto = 0xFF0000; e2.formato = FormatoNumerico::Moneda; e2.decimales = 2;
    A.aplicarEstilo(h0, 1, 1, e2, true);

    HojaCalculo* h1 = A.agregarHoja(QStringLiteral("Ventas"));
    while (h1->filas() < 60) h1->insertarFila(h1->filas());
    while (h1->columnas() < 30) h1->insertarColumna(h1->columnas());
    poner(A, h1, 59, 29, QStringLiteral("último"));
    poner(A, h1, 0, 0, QStringLiteral("=Presupuesto!B2"));
    HojaCalculo* h2 = A.agregarHoja(QStringLiteral("Estadísticas"));
    A.aplicarEstilo(h2, 0, 0, e1, true);
    A.establecerHojaActiva(h1);

    const QString ruta = dir + QStringLiteral("/libro.xls3");
    Serializador s;
    COMPROBAR(s.guardar(ruta, &A));
    COMPROBAR(!QFile::exists(ruta + QStringLiteral(".tmp")));          // no deja el temporal

    LibroTrabajo B;                                                      // libro con "basura" previa
    poner(B, B.hojaEnPosicion(0), 0, 0, QStringLiteral("basura"));
    B.agregarHoja(QStringLiteral("Sobrante"));
    const int rec0 = g_recalculos, rec1 = g_reconstrucciones;
    COMPROBAR(s.cargar(ruta, &B));
    COMPROBAR(igualesLibros(A, B));
    COMPROBAR(B.cantidadHojas() == 3);
    COMPROBAR(g_recalculos == rec0 + 1);                                 // recalcula al terminar
    COMPROBAR(g_reconstrucciones == rec1 + 1);

    std::printf("[.xls3] guardar sobre archivo existente y en carpeta inexistente\n");
    COMPROBAR(s.guardar(ruta, &A));                                      // sobrescribe sin problema
    COMPROBAR(!s.guardar(dir + QStringLiteral("/no_existe/libro.xls3"), &A));
    COMPROBAR(!s.ultimoError().isEmpty());
    COMPROBAR(!s.guardar(ruta, nullptr));

    std::printf("[.xls3] archivos corruptos: el libro NO debe cambiar\n");
    const std::string bueno = leer(ruta);
    struct Caso { const char* nombre; std::string contenido; };
    auto sin_final = bueno.substr(0, bueno.rfind("FINHOJA"));
    std::string malaFila = bueno;       malaFila.replace(malaFila.find("C|0|0|"), 6, "C|999|0|");
    std::string malaVersion = bueno;    malaVersion.replace(0, 7, "#XLS3|9");
    std::string malEscape = bueno;      malEscape.replace(malEscape.find("Nombre"), 6, "Nom\\qbre");
    std::string sobraDato = bueno + "BASURA|1|2\n";
    std::string malaColor = bueno;      malaColor.replace(malaColor.find("|16776960|"), 10, "|99999999999|");
    Caso casos[] = {
        { "truncado", sin_final },
        { "fila fuera de rango", malaFila },
        { "version futura", malaVersion },
        { "escape invalido", malEscape },
        { "datos de mas tras FINLIBRO", sobraDato },
        { "color invalido", malaColor },
        { "no es xls3", "hola mundo\nesto no es un libro\n" },
        { "vacio", "" },
        { "solo cabecera", "#XLS3|1\n" },
    };
    for (const Caso& caso : casos) {
        LibroTrabajo C;
        poner(C, C.hojaEnPosicion(0), 0, 0, QStringLiteral("intacto"));
        const QString malo = dir + QStringLiteral("/malo.xls3");
        escribir(malo, caso.contenido);
        const int rec = g_recalculos;
        const bool ok = s.cargar(malo, &C);
        if (ok) std::printf("  (caso: %s)\n", caso.nombre);
        COMPROBAR(!ok);
        COMPROBAR(!s.ultimoError().isEmpty());
        COMPROBAR(C.cantidadHojas() == 1);
        COMPROBAR(C.hojaEnPosicion(0)->celda(0, 0)->contenidoCrudo() == QLatin1String("intacto"));
        COMPROBAR(g_recalculos == rec);
    }
    LibroTrabajo D;
    COMPROBAR(!s.cargar(dir + QStringLiteral("/nada.xls3"), &D));       // archivo inexistente
    std::printf("  ejemplo de mensaje: %s\n", qPrintable(s.ultimoError()));
}

// ---------------------------------------------------------------------
static void pruebaCsvExportar(const QString& dir)
{
    std::printf("[CSV] exportar\n");
    LibroTrabajo L; HojaCalculo* h = L.hojaEnPosicion(0);
    poner(L, h, 0, 0, QStringLiteral("Nombre"));
    poner(L, h, 0, 1, QStringLiteral("Nota"));
    poner(L, h, 1, 0, QStringLiteral("Ana; \"la\" mejor"));
    poner(L, h, 1, 1, QStringLiteral("3.5"));
    poner(L, h, 2, 0, QStringLiteral("Luis"));
    poner(L, h, 2, 1, QStringLiteral("10"));
    poner(L, h, 3, 0, QStringLiteral("Pérez\nlinea"));
    poner(L, h, 3, 2, QStringLiteral("1234567.891"));
    poner(L, h, 4, 0, QStringLiteral("=1/0"));
    h->celda(4, 0)->establecerError(CodigoError::DivCero);
    EstiloCelda e; e.formato = FormatoNumerico::Moneda; h->celda(1, 1)->estilo() = e;  // el formato no debe afectar

    ArchivoCSV csv;
    const QString ruta = dir + QStringLiteral("/salida.csv");
    COMPROBAR(csv.exportar(ruta, h, ';'));
    const std::string esperado =
        std::string("\xEF\xBB\xBF") +
        "Nombre;Nota;\r\n"
        "\"Ana; \"\"la\"\" mejor\";3,5;\r\n"
        "Luis;10;\r\n"
        "\"P\xC3\xA9rez\nlinea\";;1234567,891\r\n"
        "#DIV/0!;;\r\n";
    COMPROBAR(leer(ruta) == esperado);
    COMPROBAR(!QFile::exists(ruta + QStringLiteral(".tmp")));

    COMPROBAR(csv.exportar(ruta, h, ','));
    const std::string esperadoComa =
        std::string("\xEF\xBB\xBF") +
        "Nombre,Nota,\r\n"
        "\"Ana; \"\"la\"\" mejor\",3.5,\r\n"
        "Luis,10,\r\n"
        "\"P\xC3\xA9rez\nlinea\",,1234567.891\r\n"
        "#DIV/0!,,\r\n";
    COMPROBAR(leer(ruta) == esperadoComa);

    COMPROBAR(!csv.exportar(ruta, h, '\t'));
    COMPROBAR(!csv.exportar(ruta, nullptr, ';'));
    COMPROBAR(!csv.exportar(dir + QStringLiteral("/no_existe/x.csv"), h, ';'));

    LibroTrabajo vacio;                                                   // hoja vacia -> solo BOM
    COMPROBAR(csv.exportar(ruta, vacio.hojaEnPosicion(0), ';'));
    COMPROBAR(leer(ruta) == "\xEF\xBB\xBF");
}

static QString txt(LibroTrabajo& l, int f, int c) { return l.hojaEnPosicion(0)->celda(f, c)->contenidoCrudo(); }

static void pruebaCsvImportar(const QString& dir)
{
    std::printf("[CSV] importar\n");
    ArchivoCSV csv;
    const QString ruta = dir + QStringLiteral("/entrada.csv");

    // a) ida y vuelta: exportar -> importar -> exportar produce los MISMOS bytes
    {
        LibroTrabajo L; HojaCalculo* h = L.hojaEnPosicion(0);
        poner(L, h, 0, 0, QStringLiteral("Nombre")); poner(L, h, 0, 1, QStringLiteral("Nota"));
        poner(L, h, 1, 0, QStringLiteral("Ana; \"la\" mejor")); poner(L, h, 1, 1, QStringLiteral("3.5"));
        poner(L, h, 2, 0, QStringLiteral("Pérez\nlinea")); poner(L, h, 2, 1, QStringLiteral("1234567.891"));
        COMPROBAR(csv.exportar(ruta, h, ';'));
        const std::string primera = leer(ruta);

        LibroTrabajo M; poner(M, M.hojaEnPosicion(0), 20, 20, QStringLiteral("viejo"));
        const int rec = g_recalculos, reg = g_edicionesRegistradas;
        COMPROBAR(csv.importar(ruta, &M, M.hojaEnPosicion(0), 0));
        COMPROBAR_IGUALES(txt(M, 1, 0), QStringLiteral("Ana; \"la\" mejor"));
        COMPROBAR_IGUALES(txt(M, 1, 1), QStringLiteral("3.5"));               // 3,5 -> 3.5
        COMPROBAR_IGUALES(txt(M, 2, 0), QStringLiteral("Pérez\nlinea"));
        COMPROBAR_IGUALES(txt(M, 2, 1), QStringLiteral("1234567.891"));
        COMPROBAR_IGUALES(txt(M, 20, 20), QString());                        // reemplazo la hoja
        COMPROBAR(g_recalculos == rec + 1);                                  // UN solo recalculo al final
        COMPROBAR(g_edicionesRegistradas == reg);                            // y nada entra al historial
        const QString ruta2 = dir + QStringLiteral("/entrada2.csv");
        COMPROBAR(csv.exportar(ruta2, M.hojaEnPosicion(0), ';'));
        COMPROBAR(leer(ruta2) == primera);
    }
    // b) coma + autodeteccion + mezcla de LF y CRLF + campo con coma y comillas dobles
    {
        escribir(ruta, "a,b,c\n1,\"x,y\",3.5\r\n\"He said \"\"hi\"\"\",\"\",z");
        LibroTrabajo M; COMPROBAR(csv.importar(ruta, &M, M.hojaEnPosicion(0), 0));
        COMPROBAR_IGUALES(txt(M, 0, 2), QStringLiteral("c"));
        COMPROBAR_IGUALES(txt(M, 1, 1), QStringLiteral("x,y"));
        COMPROBAR_IGUALES(txt(M, 1, 2), QStringLiteral("3.5"));               // con ',' el punto queda igual
        COMPROBAR_IGUALES(txt(M, 2, 0), QStringLiteral("He said \"hi\""));
        COMPROBAR_IGUALES(txt(M, 2, 1), QString());
        COMPROBAR_IGUALES(txt(M, 2, 2), QStringLiteral("z"));                 // ultima fila sin salto final
    }
    // c) Latin-1 (CSV de Excel en Windows) y UTF-8 con BOM
    {
        escribir(ruta, "caf\xE9;1\r\n");
        LibroTrabajo M; COMPROBAR(csv.importar(ruta, &M, M.hojaEnPosicion(0), 0));
        COMPROBAR_IGUALES(txt(M, 0, 0), QStringLiteral("café"));
        escribir(ruta, "\xEF\xBB\xBF" "caf\xC3\xA9;ni\xC3\xB1o\r\n");
        LibroTrabajo N; COMPROBAR(csv.importar(ruta, &N, N.hojaEnPosicion(0), 0));
        COMPROBAR_IGUALES(txt(N, 0, 0), QStringLiteral("café"));
        COMPROBAR_IGUALES(txt(N, 0, 1), QStringLiteral("niño"));
    }
    // d) lineas en blanco se conservan como filas vacias
    {
        escribir(ruta, "a\n\nb\n");
        LibroTrabajo M; COMPROBAR(csv.importar(ruta, &M, M.hojaEnPosicion(0), ';'));
        COMPROBAR_IGUALES(txt(M, 0, 0), QStringLiteral("a"));
        COMPROBAR_IGUALES(txt(M, 1, 0), QString());
        COMPROBAR_IGUALES(txt(M, 2, 0), QStringLiteral("b"));
        COMPROBAR_IGUALES(txt(M, 3, 0), QString());                          // el '\n' final NO crea otra fila
    }
    // e) comas decimales solo cuando TODO el campo es un numero
    {
        escribir(ruta, "1,5;-2,25;3,x;abc,1;1,2,3;,5;+7,0\r\n");
        LibroTrabajo M; COMPROBAR(csv.importar(ruta, &M, M.hojaEnPosicion(0), 0));
        COMPROBAR_IGUALES(txt(M, 0, 0), QStringLiteral("1.5"));
        COMPROBAR_IGUALES(txt(M, 0, 1), QStringLiteral("-2.25"));
        COMPROBAR_IGUALES(txt(M, 0, 2), QStringLiteral("3,x"));
        COMPROBAR_IGUALES(txt(M, 0, 3), QStringLiteral("abc,1"));
        COMPROBAR_IGUALES(txt(M, 0, 4), QStringLiteral("1,2,3"));
        COMPROBAR_IGUALES(txt(M, 0, 5), QStringLiteral(",5"));
        COMPROBAR_IGUALES(txt(M, 0, 6), QStringLiteral("+7.0"));
    }
    // e2) autodeteccion de un CSV de Excel en espanol: ';' + comas decimales que varian por linea
    {
        escribir(ruta, "Producto;Precio;Cant\r\nA;1,5;2\r\nB;2,25;3\r\nC;10;4,5\r\n");
        LibroTrabajo M; COMPROBAR(csv.importar(ruta, &M, M.hojaEnPosicion(0), 0));
        COMPROBAR_IGUALES(txt(M, 0, 1), QStringLiteral("Precio"));
        COMPROBAR_IGUALES(txt(M, 1, 1), QStringLiteral("1.5"));
        COMPROBAR_IGUALES(txt(M, 2, 1), QStringLiteral("2.25"));
        COMPROBAR_IGUALES(txt(M, 3, 2), QStringLiteral("4.5"));
        // un CSV con coma como separador y un ';' DENTRO de un campo entre comillas sigue siendo ','
        escribir(ruta, "a,b\r\n\"x;y\",z\r\n");
        LibroTrabajo N; COMPROBAR(csv.importar(ruta, &N, N.hojaEnPosicion(0), 0));
        COMPROBAR_IGUALES(txt(N, 1, 0), QStringLiteral("x;y"));
        COMPROBAR_IGUALES(txt(N, 1, 1), QStringLiteral("z"));
    }
    // f) comillas sin cerrar: error y la hoja NO se toca
    {
        escribir(ruta, "a;b\r\n\"sin cerrar;c\r\n");
        LibroTrabajo M; poner(M, M.hojaEnPosicion(0), 0, 0, QStringLiteral("intacto"));
        const int rec = g_recalculos;
        COMPROBAR(!csv.importar(ruta, &M, M.hojaEnPosicion(0), 0));
        COMPROBAR(!csv.ultimoError().isEmpty());
        COMPROBAR_IGUALES(txt(M, 0, 0), QStringLiteral("intacto"));
        COMPROBAR(g_recalculos == rec);                                       // no toco nada
    }
    // g) mas grande que el maximo: crece hasta 100x52 y avisa
    {
        std::string grande;
        for (int f = 0; f < 120; ++f) { for (int c = 0; c < 60; ++c) { if (c) grande += ';'; grande += '1'; } grande += "\r\n"; }
        escribir(ruta, grande);
        LibroTrabajo M;
        COMPROBAR(csv.importar(ruta, &M, M.hojaEnPosicion(0), 0));
        COMPROBAR(M.hojaEnPosicion(0)->filas() == Config::MAX_FILAS);
        COMPROBAR(M.hojaEnPosicion(0)->columnas() == Config::MAX_COLUMNAS);
        COMPROBAR_IGUALES(txt(M, 99, 51), QStringLiteral("1"));
        COMPROBAR(!csv.ultimoAviso().isEmpty());
        std::printf("  ejemplo de aviso: %s\n", qPrintable(csv.ultimoAviso()));
    }
    // h) vacios / inexistentes / argumentos invalidos
    {
        LibroTrabajo M;
        escribir(ruta, "");           COMPROBAR(!csv.importar(ruta, &M, M.hojaEnPosicion(0), 0));
        escribir(ruta, "\xEF\xBB\xBF"); COMPROBAR(!csv.importar(ruta, &M, M.hojaEnPosicion(0), 0));
        COMPROBAR(!csv.importar(dir + QStringLiteral("/nada.csv"), &M, M.hojaEnPosicion(0), 0));
        COMPROBAR(!csv.importar(ruta, nullptr, nullptr, 0));
        COMPROBAR(!csv.importar(ruta, &M, M.hojaEnPosicion(0), '\t'));
    }
}

int main(int argc, char** argv)
{
    QCoreApplication app(argc, argv);
    QTemporaryDir td(QDir::tempPath() + QStringLiteral("/prüeba ñ_XXXXXX"));   // ruta con tilde y eñe
    if (!td.isValid()) { std::printf("No se pudo crear carpeta temporal\n"); return 2; }
    std::printf("Carpeta de pruebas: %s\n", qPrintable(td.path()));

    pruebaXls3(td.path());
    pruebaCsvExportar(td.path());
    pruebaCsvImportar(td.path());

    std::printf("\n%d comprobaciones, %d fallos\n", g_total, g_fallos);
    return g_fallos == 0 ? 0 : 1;
}
