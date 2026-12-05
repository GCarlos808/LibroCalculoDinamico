#include "ArchivoCSV.h"

#include "Celda.h"
#include "HojaCalculo.h"
#include "LibroTrabajo.h"
#include "PilaHistorial.h"
#include "RutaArchivo.h"
#include "Tipos.h"

#include <QFile>

#include <algorithm>
#include <fstream>
#include <iterator>

namespace {
const size_t MAX_BYTES_IMPORTAR = 20u * 1024u * 1024u;   // 20 MB: limite de cordura
}

ArchivoCSV::ArchivoCSV() {}

QString ArchivoCSV::ultimoError() const { return mensajeError; }
QString ArchivoCSV::ultimoAviso() const { return mensajeAviso; }

bool ArchivoCSV::fallo(const QString& motivo)
{
    mensajeError = motivo;
    return false;
}

// ---------------------------------------------------------------------
//  Utilidades
// ---------------------------------------------------------------------
QString ArchivoCSV::escaparCampo(const QString& texto, char separador)
{
    const QChar sep = QLatin1Char(separador);
    const bool necesitaComillas =
        texto.contains(sep) || texto.contains(QLatin1Char('"')) ||
        texto.contains(QLatin1Char('\n')) || texto.contains(QLatin1Char('\r')) ||
        texto.startsWith(QLatin1Char(' ')) || texto.endsWith(QLatin1Char(' '));
    if (!necesitaComillas) return texto;

    QString duplicado = texto;
    duplicado.replace(QLatin1Char('"'), QStringLiteral("\"\""));
    return QLatin1Char('"') + duplicado + QLatin1Char('"');
}

// Detecta el separador mirando las primeras lineas (fuera de comillas).
// Un separador REAL aparece el mismo numero de veces en todas las lineas;
// las comas decimales ("1,5;2,25") varian de una linea a otra y no cuentan.
char ArchivoCSV::detectarSeparador(const std::string& datos, size_t inicio)
{
    const int MAX_LINEAS = 10;
    int  lineasVistas = 0, pc = 0, co = 0;
    int  primeraPC = 0, primeraCo = 0;
    bool consistentePC = true, consistenteCo = true;
    bool contenidoLinea = false, entreComillas = false;

    auto cerrarLinea = [&]() {
        if (!contenidoLinea) { pc = co = 0; return; }
        if (lineasVistas == 0) { primeraPC = pc; primeraCo = co; }
        else {
            if (pc != primeraPC) consistentePC = false;
            if (co != primeraCo) consistenteCo = false;
        }
        ++lineasVistas;
        pc = co = 0;
        contenidoLinea = false;
    };

    for (size_t i = inicio; i < datos.size() && lineasVistas < MAX_LINEAS; ++i) {
        const char c = datos[i];
        if (c == '"') { entreComillas = !entreComillas; contenidoLinea = true; }
        else if (!entreComillas && (c == '\n' || c == '\r')) cerrarLinea();
        else {
            contenidoLinea = true;
            if (!entreComillas) { if (c == ';') ++pc; else if (c == ',') ++co; }
        }
    }
    if (contenidoLinea && lineasVistas < MAX_LINEAS) cerrarLinea();

    const bool validoPC = primeraPC > 0 && consistentePC;
    const bool validoCo = primeraCo > 0 && consistenteCo;
    if (validoPC && !validoCo) return ';';
    if (validoCo && !validoPC) return ',';
    if (validoPC && validoCo)  return ';';     // ambos consistentes: las comas suelen ser decimales
    if (primeraPC > 0) return ';';
    if (primeraCo > 0) return ',';
    return ';';
}

bool ArchivoCSV::esUtf8Valido(const std::string& datos)
{
    size_t i = 0;
    const size_t n = datos.size();
    while (i < n) {
        const unsigned char c = static_cast<unsigned char>(datos[i]);
        int extra = 0;
        if      (c < 0x80)           extra = 0;
        else if ((c & 0xE0) == 0xC0) extra = 1;
        else if ((c & 0xF0) == 0xE0) extra = 2;
        else if ((c & 0xF8) == 0xF0) extra = 3;
        else return false;
        if (extra > 0 && i + static_cast<size_t>(extra) >= n) return false;   // secuencia truncada
        for (int k = 1; k <= extra; ++k)
            if ((static_cast<unsigned char>(datos[i + k]) & 0xC0) != 0x80) return false;
        i += static_cast<size_t>(extra) + 1;
    }
    return true;
}

QString ArchivoCSV::decodificar(const std::string& campo, bool utf8)
{
    return utf8 ? QString::fromUtf8(campo.data(), static_cast<int>(campo.size()))
                : QString::fromLatin1(campo.data(), static_cast<int>(campo.size()));
}

// "3,5" / "-0,25" / "+12,0"  ->  "3.5" ... (solo si TODO el campo es un numero con coma)
QString ArchivoCSV::normalizarDecimal(const QString& texto)
{
    int i = 0;
    const int n = texto.size();
    if (i < n && (texto[i] == QLatin1Char('+') || texto[i] == QLatin1Char('-'))) ++i;
    int digitosAntes = 0, digitosDespues = 0, comas = 0;
    for (; i < n; ++i) {
        const QChar c = texto[i];
        if (c.isDigit() && c.unicode() < 128) { if (comas == 0) ++digitosAntes; else ++digitosDespues; }
        else if (c == QLatin1Char(',') && comas == 0) ++comas;
        else return texto;
    }
    if (comas != 1 || digitosAntes == 0 || digitosDespues == 0) return texto;
    QString convertido = texto;
    convertido.replace(QLatin1Char(','), QLatin1Char('.'));
    return convertido;
}

// ---------------------------------------------------------------------
//  EXPORTAR
// ---------------------------------------------------------------------
bool ArchivoCSV::exportar(const QString& ruta, const HojaCalculo* hoja, char separador)
{
    mensajeError.clear();
    mensajeAviso.clear();
    if (hoja == nullptr)
        return fallo(QStringLiteral("No hay una hoja para exportar."));
    if (separador != ';' && separador != ',')
        return fallo(QStringLiteral("Separador no válido (use ';' o ',')."));

    // Area usada
    int ultimaFila = -1, ultimaColumna = -1;
    for (int f = 0; f < hoja->filas(); ++f) {
        for (int c = 0; c < hoja->columnas(); ++c) {
            const Celda* celda = hoja->celda(f, c);
            if (celda != nullptr && !celda->contenidoCrudo().isEmpty()) {
                ultimaFila    = std::max(ultimaFila, f);
                ultimaColumna = std::max(ultimaColumna, c);
            }
        }
    }

    const QString temporal = ruta + QStringLiteral(".tmp");
    {
        std::ofstream salida(RutaArchivo::desdeQString(temporal), std::ios::binary | std::ios::trunc);
        if (!salida)
            return fallo(QStringLiteral("No se pudo crear el archivo: %1").arg(ruta));

        const char bom[3] = { char(0xEF), char(0xBB), char(0xBF) };
        salida.write(bom, 3);

        for (int f = 0; f <= ultimaFila; ++f) {
            for (int c = 0; c <= ultimaColumna; ++c) {
                if (c > 0) salida.put(separador);

                QString texto;
                const Celda* celda = hoja->celda(f, c);
                if (celda != nullptr && celda->tipo() != TipoContenido::Vacio) {
                    if (celda->error() == CodigoError::Ninguno && celda->esNumerica()) {
                        texto = QString::number(celda->valorNumerico(), 'g', 15);
                        if (separador == ';') texto.replace(QLatin1Char('.'), QLatin1Char(','));
                    } else {
                        texto = celda->textoMostrado();
                    }
                }
                const QByteArray bytes = escaparCampo(texto, separador).toUtf8();
                salida.write(bytes.constData(), bytes.size());
            }
            salida.write("\r\n", 2);
        }

        salida.flush();
        if (!salida) {
            salida.close();
            QFile::remove(temporal);
            return fallo(QStringLiteral("Error de escritura (¿disco lleno o sin permisos?)."));
        }
    }

    if (!RutaArchivo::reemplazar(temporal, ruta))
        return fallo(QStringLiteral("No se pudo reemplazar el archivo destino: %1").arg(ruta));
    return true;
}

// ---------------------------------------------------------------------
//  IMPORTAR
// ---------------------------------------------------------------------
bool ArchivoCSV::importar(const QString& ruta, LibroTrabajo* libro, HojaCalculo* hoja, char separador)
{
    mensajeError.clear();
    mensajeAviso.clear();
    if (libro == nullptr || hoja == nullptr)
        return fallo(QStringLiteral("No hay una hoja donde importar."));
    if (separador != 0 && separador != ';' && separador != ',')
        return fallo(QStringLiteral("Separador no válido (use ';' o ',')."));

    // ---- Leer todo el archivo ------------------------------------------
    std::string datos;
    {
        std::ifstream entrada(RutaArchivo::desdeQString(ruta), std::ios::binary);
        if (!entrada)
            return fallo(QStringLiteral("No se pudo abrir el archivo: %1").arg(ruta));
        datos.assign(std::istreambuf_iterator<char>(entrada), std::istreambuf_iterator<char>());
    }
    if (datos.size() > MAX_BYTES_IMPORTAR)
        return fallo(QStringLiteral("El archivo es demasiado grande (máximo 20 MB)."));

    size_t inicio = 0;
    if (datos.size() >= 3 &&
        static_cast<unsigned char>(datos[0]) == 0xEF &&
        static_cast<unsigned char>(datos[1]) == 0xBB &&
        static_cast<unsigned char>(datos[2]) == 0xBF)
        inicio = 3;

    const bool utf8 = esUtf8Valido(datos);
    if (separador == 0) separador = detectarSeparador(datos, inicio);

    // ---- Pasada 1: validar y medir (la hoja NO se toca) ------------------
    int filasLeidas = 0, columnasLeidas = 0;
    if (!recorrer(datos, inicio, separador, utf8, nullptr, nullptr, 0, 0, filasLeidas, columnasLeidas))
        return false;
    if (filasLeidas == 0 || columnasLeidas == 0)
        return fallo(QStringLiteral("El archivo CSV está vacío."));

    int filasUsar    = std::min(filasLeidas, Config::MAX_FILAS);
    int columnasUsar = std::min(columnasLeidas, Config::MAX_COLUMNAS);

    // ---- Crecer la hoja si hace falta -------------------------------------
    while (hoja->filas() < filasUsar && libro->insertarFila(hoja, hoja->filas())) {}
    while (hoja->columnas() < columnasUsar && libro->insertarColumna(hoja, hoja->columnas())) {}
    filasUsar    = std::min(filasUsar, hoja->filas());
    columnasUsar = std::min(columnasUsar, hoja->columnas());

    if (filasUsar < filasLeidas || columnasUsar < columnasLeidas)
        mensajeAviso = QStringLiteral("El CSV tiene %1 filas x %2 columnas; la hoja admite %3 x %4. "
                                      "Se descartó lo que excede.")
                           .arg(filasLeidas).arg(columnasLeidas).arg(filasUsar).arg(columnasUsar);

    // ---- Pasada 2: aplicar ----------------------------------------------------
    // La importacion NO entra al historial: son miles de ediciones y el historial
    // guarda solo las ultimas LIMITE_HISTORIAL, asi que un Ctrl+Z revertiria apenas
    // un pedazo. En su lugar se LIMPIA el historial (las acciones viejas apuntarian
    // a datos que ya no existen). La interfaz avisa al usuario antes de importar.
    // Escritura MASIVA: directo en las celdas y UN solo recalculo al final
    // (pasar por establecerContenidoCelda() recalcula todo el libro en cada celda).
    for (int f = 0; f < hoja->filas(); ++f)            // la importacion REEMPLAZA el contenido
        for (int c = 0; c < hoja->columnas(); ++c) {
            Celda* celda = hoja->celda(f, c);
            if (celda != nullptr && !celda->contenidoCrudo().isEmpty())
                celda->establecerContenido(QString());
        }

    int f2 = 0, c2 = 0;
    const bool ok = recorrer(datos, inicio, separador, utf8, libro, hoja,
                             filasUsar, columnasUsar, f2, c2);

    libro->reconstruirDependencias();
    libro->recalcularTodo();
    if (libro->historial() != nullptr)
        libro->historial()->limpiar();
    return ok;
}

// ---------------------------------------------------------------------
//  Maquina de estados RFC 4180
// ---------------------------------------------------------------------
bool ArchivoCSV::recorrer(const std::string& datos, size_t inicio, char separador, bool utf8,
                          LibroTrabajo* libro, HojaCalculo* hoja,
                          int limiteFilas, int limiteColumnas,
                          int& filasLeidas, int& columnasLeidas)
{
    const bool aplicar = (libro != nullptr && hoja != nullptr);
    std::string campo;
    bool entreComillas = false;
    bool inicioCampo   = true;     // true justo despues de un separador o salto de linea
    int  fila = 0, columna = 0, maxColumnas = 0;

    auto cerrarCampo = [&]() {
        if (aplicar && fila < limiteFilas && columna < limiteColumnas && !campo.empty()) {
            QString texto = decodificar(campo, utf8);
            if (separador == ';') texto = normalizarDecimal(texto);
            hoja->celda(fila, columna)->establecerContenido(texto);
        }
        campo.clear();
        ++columna;
        inicioCampo = true;
    };
    auto cerrarFila = [&]() {
        maxColumnas = std::max(maxColumnas, columna);
        ++fila;
        columna = 0;
        inicioCampo = true;
    };

    for (size_t i = inicio; i < datos.size(); ++i) {
        const char c = datos[i];

        if (entreComillas) {
            if (c == '"') {
                if (i + 1 < datos.size() && datos[i + 1] == '"') { campo += '"'; ++i; }
                else entreComillas = false;
            } else {
                campo += c;
            }
            continue;
        }

        if (c == '"' && inicioCampo) {
            entreComillas = true;
            inicioCampo = false;
        } else if (c == separador) {
            cerrarCampo();
        } else if (c == '\r' || c == '\n') {
            if (c == '\r' && i + 1 < datos.size() && datos[i + 1] == '\n') ++i;
            cerrarCampo();
            cerrarFila();
        } else {
            campo += c;
            inicioCampo = false;
        }
    }

    if (entreComillas)
        return fallo(QStringLiteral("El CSV tiene comillas sin cerrar (archivo dañado o truncado)."));

    // Ultima linea sin salto de linea final
    if (!campo.empty() || columna > 0 || !inicioCampo) {
        cerrarCampo();
        cerrarFila();
    }

    filasLeidas    = fila;
    columnasLeidas = maxColumnas;
    return true;
}
