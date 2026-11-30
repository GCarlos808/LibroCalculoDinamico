// MOCK SOLO PARA PRUEBAS (la real es de la Persona 1).
#include "HojaCalculo.h"

HojaCalculo::HojaCalculo(const QString& n, int f, int c)
    : matrizCeldas(nullptr), numFilas(f), numColumnas(c), idHoja(0), nombreHoja(n)
{ matrizCeldas = reservarMatriz(f, c); }
HojaCalculo::~HojaCalculo() { liberarMatriz(matrizCeldas, numFilas); }

Celda** HojaCalculo::reservarMatriz(int f, int c) const
{
    Celda** m = new Celda*[f];
    for (int i = 0; i < f; ++i) m[i] = new Celda[c];
    return m;
}
void HojaCalculo::liberarMatriz(Celda** m, int f)
{
    if (!m) return;
    for (int i = 0; i < f; ++i) delete[] m[i];
    delete[] m;
}
int HojaCalculo::id() const { return idHoja; }
void HojaCalculo::establecerId(int i) { idHoja = i; }
QString HojaCalculo::nombre() const { return nombreHoja; }
void HojaCalculo::establecerNombre(const QString& n) { nombreHoja = n; }
int HojaCalculo::filas() const { return numFilas; }
int HojaCalculo::columnas() const { return numColumnas; }
bool HojaCalculo::coordenadaValida(int f, int c) const { return f >= 0 && f < numFilas && c >= 0 && c < numColumnas; }
Celda* HojaCalculo::celda(int f, int c) { return coordenadaValida(f, c) ? &matrizCeldas[f][c] : nullptr; }
const Celda* HojaCalculo::celda(int f, int c) const { return coordenadaValida(f, c) ? &matrizCeldas[f][c] : nullptr; }

static bool copiarConDesfase(Celda** nueva, int nf, int nc, Celda** vieja, int vf, int vc, int filaIns, int colIns, int dF, int dC)
{
    // dF/dC = +1 insertar, -1 eliminar (en filaIns/colIns)
    for (int f = 0; f < vf; ++f) {
        int nfila = f;
        if (dF == 1 && f >= filaIns) nfila = f + 1;
        if (dF == -1) { if (f == filaIns) continue; if (f > filaIns) nfila = f - 1; }
        for (int c = 0; c < vc; ++c) {
            int ncol = c;
            if (dC == 1 && c >= colIns) ncol = c + 1;
            if (dC == -1) { if (c == colIns) continue; if (c > colIns) ncol = c - 1; }
            if (nfila < nf && ncol < nc) nueva[nfila][ncol].copiarDesde(vieja[f][c]);
        }
    }
    return true;
}
bool HojaCalculo::insertarFila(int antes)
{
    if (antes < 0 || antes > numFilas || numFilas >= Config::MAX_FILAS) return false;
    Celda** n = reservarMatriz(numFilas + 1, numColumnas);
    copiarConDesfase(n, numFilas + 1, numColumnas, matrizCeldas, numFilas, numColumnas, antes, 0, 1, 0);
    liberarMatriz(matrizCeldas, numFilas); matrizCeldas = n; ++numFilas; return true;
}
bool HojaCalculo::eliminarFila(int fila)
{
    if (fila < 0 || fila >= numFilas || numFilas <= 1) return false;
    Celda** n = reservarMatriz(numFilas - 1, numColumnas);
    copiarConDesfase(n, numFilas - 1, numColumnas, matrizCeldas, numFilas, numColumnas, fila, 0, -1, 0);
    liberarMatriz(matrizCeldas, numFilas); matrizCeldas = n; --numFilas; return true;
}
bool HojaCalculo::insertarColumna(int antes)
{
    if (antes < 0 || antes > numColumnas || numColumnas >= Config::MAX_COLUMNAS) return false;
    Celda** n = reservarMatriz(numFilas, numColumnas + 1);
    copiarConDesfase(n, numFilas, numColumnas + 1, matrizCeldas, numFilas, numColumnas, 0, antes, 0, 1);
    liberarMatriz(matrizCeldas, numFilas); matrizCeldas = n; ++numColumnas; return true;
}
bool HojaCalculo::eliminarColumna(int col)
{
    if (col < 0 || col >= numColumnas || numColumnas <= 1) return false;
    Celda** n = reservarMatriz(numFilas, numColumnas - 1);
    copiarConDesfase(n, numFilas, numColumnas - 1, matrizCeldas, numFilas, numColumnas, 0, col, 0, -1);
    liberarMatriz(matrizCeldas, numFilas); matrizCeldas = n; --numColumnas; return true;
}
void HojaCalculo::limpiarCelda(int f, int c) { if (Celda* x = celda(f, c)) x->vaciar(); }
void HojaCalculo::limpiarRango(const Rango& r)
{ for (int f = r.fila1; f <= r.fila2; ++f) for (int c = r.columna1; c <= r.columna2; ++c) limpiarCelda(f, c); }
