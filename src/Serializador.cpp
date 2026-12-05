#include "Serializador.h"

#include "Celda.h"
#include "HojaCalculo.h"
#include "LibroTrabajo.h"
#include "RutaArchivo.h"
#include "Tipos.h"

#include <QFile>

#include <fstream>
#include <string>

namespace {

const char* const MARCA_FORMATO   = "#XLS3";
const int         VERSION_FORMATO = 1;
const int         MAX_HOJAS       = 255;   // limite de cordura al leer
const int         MAX_CAMPOS      = 12;

bool esEstiloPorDefecto(const EstiloCelda& e)
{
    const EstiloCelda d;
    return e.negrita == d.negrita && e.cursiva == d.cursiva &&
           e.alineacion == d.alineacion &&
           e.colorTexto == d.colorTexto && e.colorFondo == d.colorFondo &&
           e.formato == d.formato && e.decimales == d.decimales;
}

bool leerEntero(const QString& campo, int minimo, int maximo, int& salida)
{
    bool ok = false;
    const int valor = campo.toInt(&ok);
    if (!ok || valor < minimo || valor > maximo) return false;
    salida = valor;
    return true;
}

bool leerColor(const QString& campo, unsigned int& salida)
{
    bool ok = false;
    const uint valor = campo.toUInt(&ok);
    if (!ok || valor > 0xFFFFFFu) return false;
    salida = valor;
    return true;
}

} // namespace

Serializador::Serializador() {}

QString Serializador::ultimoError() const { return mensajeError; }

bool Serializador::fallo(int linea, const QString& motivo)
{
    mensajeError = (linea > 0)
        ? QStringLiteral("Línea %1: %2").arg(linea).arg(motivo)
        : motivo;
    return false;
}

// ---------------------------------------------------------------------
//  Escape / desescape
// ---------------------------------------------------------------------
QString Serializador::escapar(const QString& texto)
{
    QString salida;
    salida.reserve(texto.size() + 8);
    for (int i = 0; i < texto.size(); ++i) {
        const QChar c = texto.at(i);
        if      (c == QLatin1Char('\\')) salida += QStringLiteral("\\\\");
        else if (c == QLatin1Char('|'))  salida += QStringLiteral("\\|");
        else if (c == QLatin1Char('\n')) salida += QStringLiteral("\\n");
        else if (c == QLatin1Char('\r')) salida += QStringLiteral("\\r");
        else                             salida += c;
    }
    return salida;
}

QString Serializador::desescapar(const QString& texto, bool& valido)
{
    valido = true;
    QString salida;
    salida.reserve(texto.size());
    for (int i = 0; i < texto.size(); ++i) {
        const QChar c = texto.at(i);
        if (c != QLatin1Char('\\')) { salida += c; continue; }

        if (i + 1 >= texto.size()) { valido = false; return QString(); }   // '\' suelta al final
        const QChar siguiente = texto.at(++i);
        if      (siguiente == QLatin1Char('\\')) salida += QLatin1Char('\\');
        else if (siguiente == QLatin1Char('|'))  salida += QLatin1Char('|');
        else if (siguiente == QLatin1Char('n'))  salida += QLatin1Char('\n');
        else if (siguiente == QLatin1Char('r'))  salida += QLatin1Char('\r');
        else { valido = false; return QString(); }                          // secuencia desconocida
    }
    return salida;
}

// Divide por '|' SIN ESCAPAR (un "\|" no separa). Los campos quedan aun escapados.
// Devuelve la cantidad de campos, o -1 si hay mas de maxCampos.
int Serializador::dividirCampos(const QString& linea, QString* campos, int maxCampos)
{
    int cantidad = 0;
    int inicio = 0;
    for (int i = 0; i <= linea.size(); ++i) {
        const bool fin = (i == linea.size());
        if (!fin && linea.at(i) == QLatin1Char('\\')) { ++i; continue; }   // salta el caracter escapado
        if (fin || linea.at(i) == QLatin1Char('|')) {
            if (cantidad >= maxCampos) return -1;
            campos[cantidad++] = linea.mid(inicio, i - inicio);
            inicio = i + 1;
        }
    }
    return cantidad;
}

// Lleva una hoja RECIEN CREADA (vacia) al tamano guardado en el archivo.
bool Serializador::ajustarTamano(HojaCalculo* hoja, int filas, int columnas)
{
    while (hoja->filas() < filas)
        if (!hoja->insertarFila(hoja->filas())) return false;
    while (hoja->filas() > filas)
        if (!hoja->eliminarFila(hoja->filas() - 1)) return false;
    while (hoja->columnas() < columnas)
        if (!hoja->insertarColumna(hoja->columnas())) return false;
    while (hoja->columnas() > columnas)
        if (!hoja->eliminarColumna(hoja->columnas() - 1)) return false;
    return true;
}

// ---------------------------------------------------------------------
//  GUARDAR
// ---------------------------------------------------------------------
bool Serializador::guardar(const QString& ruta, const LibroTrabajo* libro)
{
    mensajeError.clear();
    if (libro == nullptr)
        return fallo(0, QStringLiteral("No hay un libro para guardar."));

    const QString temporal = ruta + QStringLiteral(".tmp");

    {
        std::ofstream salida(RutaArchivo::desdeQString(temporal),
                             std::ios::binary | std::ios::trunc);
        if (!salida)
            return fallo(0, QStringLiteral("No se pudo crear el archivo: %1").arg(ruta));

        auto escribir = [&salida](const QString& linea) {
            const QByteArray bytes = linea.toUtf8();
            salida.write(bytes.constData(), bytes.size());
            salida.put('\n');
        };

        // Posicion de la hoja activa
        int indiceActiva = 0;
        {
            int i = 0;
            for (const NodoHoja* n = libro->primerNodo(); n != nullptr; n = n->siguiente, ++i)
                if (n->hoja == libro->hojaActiva()) { indiceActiva = i; break; }
        }

        escribir(QStringLiteral("%1|%2").arg(QLatin1String(MARCA_FORMATO)).arg(VERSION_FORMATO));
        escribir(QStringLiteral("LIBRO|%1|%2").arg(libro->cantidadHojas()).arg(indiceActiva));

        for (const NodoHoja* n = libro->primerNodo(); n != nullptr; n = n->siguiente) {
            const HojaCalculo* hoja = n->hoja;
            escribir(QStringLiteral("HOJA|%1|%2|%3")
                         .arg(escapar(hoja->nombre()))
                         .arg(hoja->filas())
                         .arg(hoja->columnas()));

            for (int f = 0; f < hoja->filas(); ++f) {
                for (int c = 0; c < hoja->columnas(); ++c) {
                    const Celda* celda = hoja->celda(f, c);
                    if (celda == nullptr) continue;

                    const QString contenido = celda->contenidoCrudo();
                    const EstiloCelda& e = celda->estilo();
                    if (contenido.isEmpty() && esEstiloPorDefecto(e)) continue;

                    escribir(QStringLiteral("C|%1|%2|%3|%4|%5|%6|%7|%8|%9")
                                 .arg(f).arg(c)
                                 .arg(e.negrita ? 1 : 0).arg(e.cursiva ? 1 : 0)
                                 .arg(static_cast<int>(e.alineacion))
                                 .arg(e.colorTexto).arg(e.colorFondo)
                                 .arg(static_cast<int>(e.formato)).arg(e.decimales)
                             + QLatin1Char('|') + escapar(contenido));
                }
            }
            escribir(QStringLiteral("FINHOJA"));
        }
        escribir(QStringLiteral("FINLIBRO"));

        salida.flush();
        if (!salida) {
            salida.close();
            QFile::remove(temporal);
            return fallo(0, QStringLiteral("Error de escritura (¿disco lleno o sin permisos?)."));
        }
    }   // se cierra el archivo aqui

    if (!RutaArchivo::reemplazar(temporal, ruta))
        return fallo(0, QStringLiteral("No se pudo reemplazar el archivo destino: %1").arg(ruta));

    return true;
}

// ---------------------------------------------------------------------
//  CARGAR (valida primero, aplica despues)
// ---------------------------------------------------------------------
bool Serializador::cargar(const QString& ruta, LibroTrabajo* libro)
{
    mensajeError.clear();
    if (libro == nullptr)
        return fallo(0, QStringLiteral("No hay un libro donde cargar."));

    if (!procesar(ruta, nullptr, false))   // 1) solo validar: el libro no se toca
        return false;
    return procesar(ruta, libro, true);    // 2) aplicar
}

bool Serializador::procesar(const QString& ruta, LibroTrabajo* libro, bool aplicar)
{
    std::ifstream entrada(RutaArchivo::desdeQString(ruta), std::ios::binary);
    if (!entrada)
        return fallo(0, QStringLiteral("No se pudo abrir el archivo: %1").arg(ruta));

    std::string cruda;
    int numLinea = 0;

    // Lee la siguiente linea NO vacia; false si se acabo el archivo.
    auto siguiente = [&](QString& linea) -> bool {
        while (std::getline(entrada, cruda)) {
            ++numLinea;
            if (!cruda.empty() && cruda.back() == '\r') cruda.pop_back();
            if (numLinea == 1 && cruda.size() >= 3 &&
                static_cast<unsigned char>(cruda[0]) == 0xEF &&
                static_cast<unsigned char>(cruda[1]) == 0xBB &&
                static_cast<unsigned char>(cruda[2]) == 0xBF)
                cruda.erase(0, 3);                               // BOM por si otro editor lo agrego
            if (cruda.empty()) continue;
            linea = QString::fromUtf8(cruda.data(), static_cast<int>(cruda.size()));
            return true;
        }
        return false;
    };

    QString linea;
    QString campos[MAX_CAMPOS];

    // ---- Cabecera ------------------------------------------------------
    if (!siguiente(linea))
        return fallo(0, QStringLiteral("El archivo está vacío."));
    int n = dividirCampos(linea, campos, MAX_CAMPOS);
    int version = 0;
    if (n != 2 || campos[0] != QLatin1String(MARCA_FORMATO) ||
        !leerEntero(campos[1], 1, 9999, version))
        return fallo(numLinea, QStringLiteral("no es un archivo .xls3 válido (falta la cabecera #XLS3)."));
    if (version != VERSION_FORMATO)
        return fallo(numLinea, QStringLiteral("versión de formato %1 no soportada (se esperaba %2).")
                                   .arg(version).arg(VERSION_FORMATO));

    // ---- LIBRO ----------------------------------------------------------
    int numHojas = 0, activa = 0;
    if (!siguiente(linea))
        return fallo(0, QStringLiteral("Falta el registro LIBRO."));
    n = dividirCampos(linea, campos, MAX_CAMPOS);
    if (n != 3 || campos[0] != QLatin1String("LIBRO") ||
        !leerEntero(campos[1], 1, MAX_HOJAS, numHojas) ||
        !leerEntero(campos[2], 0, numHojas - 1, activa))
        return fallo(numLinea, QStringLiteral("registro LIBRO inválido."));

    if (aplicar) libro->reiniciar();

    // ---- HOJAS -----------------------------------------------------------
    for (int h = 0; h < numHojas; ++h) {
        if (!siguiente(linea))
            return fallo(0, QStringLiteral("El archivo termina antes de lo esperado (faltan hojas)."));
        n = dividirCampos(linea, campos, MAX_CAMPOS);
        int filas = 0, columnas = 0;
        bool nombreValido = false;
        QString nombre;
        if (n == 4 && campos[0] == QLatin1String("HOJA"))
            nombre = desescapar(campos[1], nombreValido);
        if (!nombreValido ||
            !leerEntero(campos[2], 1, Config::MAX_FILAS, filas) ||
            !leerEntero(campos[3], 1, Config::MAX_COLUMNAS, columnas))
            return fallo(numLinea, QStringLiteral("registro HOJA inválido."));

        HojaCalculo* hoja = nullptr;
        if (aplicar) {
            if (h == 0) {                                  // reutiliza la hoja que deja reiniciar()
                hoja = libro->hojaEnPosicion(0);
                if (hoja != nullptr) libro->renombrarHoja(hoja, nombre);
            } else {
                hoja = libro->agregarHoja(nombre);
            }
            if (hoja == nullptr || !ajustarTamano(hoja, filas, columnas))
                return fallo(numLinea, QStringLiteral("no se pudo crear la hoja '%1'.").arg(nombre));
        }

        // ---- Celdas de la hoja ---------------------------------------------
        bool cerrada = false;
        while (siguiente(linea)) {
            n = dividirCampos(linea, campos, MAX_CAMPOS);
            if (n == 1 && campos[0] == QLatin1String("FINHOJA")) { cerrada = true; break; }

            int f = 0, c = 0, neg = 0, cur = 0, alin = 0, fmt = 0, dec = 0;
            unsigned int colorTexto = 0, colorFondo = 0;
            bool contenidoValido = false;
            QString contenido;
            if (n == 11 && campos[0] == QLatin1String("C"))
                contenido = desescapar(campos[10], contenidoValido);

            if (!contenidoValido ||
                !leerEntero(campos[1], 0, filas - 1, f) ||
                !leerEntero(campos[2], 0, columnas - 1, c) ||
                !leerEntero(campos[3], 0, 1, neg) ||
                !leerEntero(campos[4], 0, 1, cur) ||
                !leerEntero(campos[5], 0, 2, alin) ||
                !leerColor(campos[6], colorTexto) ||
                !leerColor(campos[7], colorFondo) ||
                !leerEntero(campos[8], 0, 3, fmt) ||
                !leerEntero(campos[9], 0, 15, dec))
                return fallo(numLinea, QStringLiteral("registro de celda inválido o fuera de la hoja."));

            if (aplicar) {
                // Carga MASIVA: se escribe directo en la celda y el libro se recalcula UNA
                // sola vez al final. Pasar por establecerContenidoCelda() reconstruye
                // dependencias y recalcula TODO el libro en cada celda (cuadratico):
                // un libro lleno tardaba ~23 segundos en abrir.
                Celda* celda = hoja->celda(f, c);
                if (!contenido.isEmpty())
                    celda->establecerContenido(contenido);

                EstiloCelda estilo;
                estilo.negrita    = (neg == 1);
                estilo.cursiva    = (cur == 1);
                estilo.alineacion = static_cast<Alineacion>(alin);
                estilo.colorTexto = colorTexto;
                estilo.colorFondo = colorFondo;
                estilo.formato    = static_cast<FormatoNumerico>(fmt);
                estilo.decimales  = dec;
                if (!esEstiloPorDefecto(estilo))
                    celda->estilo() = estilo;
            }
        }
        if (!cerrada)
            return fallo(0, QStringLiteral("Falta FINHOJA al final de la hoja %1 (archivo truncado).").arg(h + 1));
    }

    // ---- FINLIBRO -----------------------------------------------------------
    if (!siguiente(linea) || linea != QLatin1String("FINLIBRO"))
        return fallo(numLinea, QStringLiteral("Falta FINLIBRO (archivo truncado)."));
    if (siguiente(linea))
        return fallo(numLinea, QStringLiteral("hay datos inesperados después de FINLIBRO."));

    if (aplicar) {
        libro->reconstruirDependencias();
        libro->recalcularTodo();
        HojaCalculo* hojaActiva = libro->hojaEnPosicion(activa);
        if (hojaActiva != nullptr) libro->establecerHojaActiva(hojaActiva);
    }
    return true;
}
