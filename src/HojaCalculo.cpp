#include "HojaCalculo.h"

HojaCalculo::HojaCalculo(const QString& nombre, int filas, int columnas)
    : matrizCeldas(nullptr),
    numFilas(filas),
    numColumnas(columnas),
    idHoja(0),
    nombreHoja(nombre)
{
    if (numFilas < 1 || numFilas > Config::MAX_FILAS)
        numFilas = Config::FILAS_INICIALES;

    if (numColumnas < 1 || numColumnas > Config::MAX_COLUMNAS)
        numColumnas = Config::COLUMNAS_INICIALES;

    matrizCeldas = reservarMatriz(numFilas, numColumnas);
}

HojaCalculo::~HojaCalculo()
{
    liberarMatriz(matrizCeldas, numFilas);
}

Celda** HojaCalculo::reservarMatriz(int filas, int columnas) const
{
    Celda** matriz = new Celda*[filas];

    for (int f = 0; f < filas; f++)
    {
        matriz[f] = new Celda[columnas];
    }

    return matriz;
}

void HojaCalculo::liberarMatriz(Celda** matriz, int filas)
{
    if (matriz == nullptr)
        return;

    for (int f = 0; f < filas; f++)
        delete[] matriz[f];

    delete[] matriz;
}

int HojaCalculo::id() const
{
    return idHoja;
}

void HojaCalculo::establecerId(int nuevoId)
{
    idHoja = nuevoId;
}

QString HojaCalculo::nombre() const
{
    return nombreHoja;
}

void HojaCalculo::establecerNombre(const QString& nuevoNombre)
{
    nombreHoja = nuevoNombre;
}

int HojaCalculo::filas() const
{
    return numFilas;
}

int HojaCalculo::columnas() const
{
    return numColumnas;
}

bool HojaCalculo::coordenadaValida(int fila, int columna) const
{
    return fila >= 0 && fila < numFilas &&
           columna >= 0 && columna < numColumnas;
}

Celda* HojaCalculo::celda(int fila, int columna)
{
    if (!coordenadaValida(fila, columna))
        return nullptr;

    return &matrizCeldas[fila][columna];
}

const Celda* HojaCalculo::celda(int fila, int columna) const
{
    if (!coordenadaValida(fila, columna))
        return nullptr;

    return &matrizCeldas[fila][columna];
}

void HojaCalculo::limpiarCelda(int fila, int columna)
{
    Celda* c = celda(fila, columna);

    if (c != nullptr)
        c->vaciar();
}

void HojaCalculo::limpiarRango(const Rango& rango)
{
    for (int f = rango.fila1; f <= rango.fila2; f++)
    {
        for (int c = rango.columna1; c <= rango.columna2; c++)
        {
            limpiarCelda(f, c);
        }
    }
}

// ---------------------------------------------------------------------------
// Redimensionamiento dinamico. Se reserva una matriz nueva, se COPIAN las
// celdas (contenido, resultado y estilo) a su nueva posicion y se libera la
// vieja. Las listas de dependientes no se copian: LibroTrabajo llama a
// reconstruirDependencias() despues de cada cambio de estructura.
// ---------------------------------------------------------------------------

bool HojaCalculo::insertarFila(int antesDe)
{
    if (antesDe < 0 || antesDe > numFilas || numFilas >= Config::MAX_FILAS)
        return false;

    Celda** nueva = reservarMatriz(numFilas + 1, numColumnas);

    for (int f = 0; f < numFilas; f++)
    {
        const int destino = (f >= antesDe) ? f + 1 : f;

        for (int c = 0; c < numColumnas; c++)
            nueva[destino][c].copiarDesde(matrizCeldas[f][c]);
    }

    liberarMatriz(matrizCeldas, numFilas);
    matrizCeldas = nueva;
    numFilas++;

    return true;
}

bool HojaCalculo::eliminarFila(int fila)
{
    if (fila < 0 || fila >= numFilas || numFilas <= 1)
        return false;

    Celda** nueva = reservarMatriz(numFilas - 1, numColumnas);

    for (int f = 0; f < numFilas; f++)
    {
        if (f == fila)
            continue;

        const int destino = (f > fila) ? f - 1 : f;

        for (int c = 0; c < numColumnas; c++)
            nueva[destino][c].copiarDesde(matrizCeldas[f][c]);
    }

    liberarMatriz(matrizCeldas, numFilas);
    matrizCeldas = nueva;
    numFilas--;

    return true;
}

bool HojaCalculo::insertarColumna(int antesDe)
{
    if (antesDe < 0 || antesDe > numColumnas || numColumnas >= Config::MAX_COLUMNAS)
        return false;

    Celda** nueva = reservarMatriz(numFilas, numColumnas + 1);

    for (int f = 0; f < numFilas; f++)
    {
        for (int c = 0; c < numColumnas; c++)
        {
            const int destino = (c >= antesDe) ? c + 1 : c;
            nueva[f][destino].copiarDesde(matrizCeldas[f][c]);
        }
    }

    liberarMatriz(matrizCeldas, numFilas);
    matrizCeldas = nueva;
    numColumnas++;

    return true;
}

bool HojaCalculo::eliminarColumna(int columna)
{
    if (columna < 0 || columna >= numColumnas || numColumnas <= 1)
        return false;

    Celda** nueva = reservarMatriz(numFilas, numColumnas - 1);

    for (int f = 0; f < numFilas; f++)
    {
        for (int c = 0; c < numColumnas; c++)
        {
            if (c == columna)
                continue;

            const int destino = (c > columna) ? c - 1 : c;
            nueva[f][destino].copiarDesde(matrizCeldas[f][c]);
        }
    }

    liberarMatriz(matrizCeldas, numFilas);
    matrizCeldas = nueva;
    numColumnas--;

    return true;
}
