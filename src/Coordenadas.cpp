#include "Coordenadas.h"

// ---------------------------------------------------------------------
// Utilidades de parseo de referencias. Todo es estatico y base 0.
// Columnas soportadas: 1 o 2 letras (A..Z, AA..ZZ). Los limites reales
// (52 columnas, 100 filas) los valida HojaCalculo::coordenadaValida().
// ---------------------------------------------------------------------

int Coordenadas::columnaAIndice(const QString& letras)
{
    int n = letras.length();
    if (n < 1 || n > 2) return -1;

    int indice = 0;
    for (int i = 0; i < n; i++) {
        ushort u = letras[i].toUpper().unicode();
        if (u < 'A' || u > 'Z') return -1;
        indice = indice * 26 + (u - 'A' + 1);
    }
    return indice - 1;      // "A" -> 0, "Z" -> 25, "AA" -> 26, "AZ" -> 51
}

QString Coordenadas::indiceAColumna(int indice)
{
    if (indice < 0) return QString();

    QString letras;
    int n = indice + 1;
    while (n > 0) {
        n--;
        letras.prepend(QChar('A' + n % 26));
        n /= 26;
    }
    return letras;
}

bool Coordenadas::parsearCelda(const QString& texto, int& fila, int& columna)
{
    int n = texto.length();
    int i = 0;

    while (i < n) {                                  // parte de letras
        ushort u = texto[i].toUpper().unicode();
        if (u < 'A' || u > 'Z') break;
        i++;
    }
    int col = columnaAIndice(texto.left(i));
    if (col < 0) return false;

    int digitos = n - i;                             // parte numerica
    if (digitos < 1 || digitos > 6) return false;
    int f = 0;
    for (int k = i; k < n; k++) {
        if (!texto[k].isDigit() || texto[k].unicode() > '9') return false;   // solo 0-9 ASCII
        f = f * 10 + (texto[k].unicode() - '0');
    }
    if (f < 1) return false;                         // la fila 0 no existe ("A0")

    fila = f - 1;
    columna = col;
    return true;
}

bool Coordenadas::parsearRango(const QString& texto, Rango& rango)
{
    int dosPuntos = texto.indexOf(':');
    if (dosPuntos < 0 || texto.indexOf(':', dosPuntos + 1) >= 0) return false;

    int f1, c1, f2, c2;
    if (!parsearCelda(texto.left(dosPuntos), f1, c1)) return false;
    if (!parsearCelda(texto.mid(dosPuntos + 1), f2, c2)) return false;

    rango = Rango(f1, c1, f2, c2);                   // el constructor normaliza
    return true;
}

QString Coordenadas::textoCelda(int fila, int columna)
{
    return indiceAColumna(columna) + QString::number(fila + 1);
}

QString Coordenadas::textoRango(const Rango& rango)
{
    return textoCelda(rango.fila1, rango.columna1) + ":" +
           textoCelda(rango.fila2, rango.columna2);
}
