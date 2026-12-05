// MOCK SOLO PARA PRUEBAS (la real es de la Persona 2). Solo lo que usa el grafico.
#include "Coordenadas.h"

QString Coordenadas::indiceAColumna(int i)
{
    QString s;
    for (int n = i; n >= 0; n = n / 26 - 1) s.prepend(QChar('A' + n % 26));
    return s;
}
QString Coordenadas::textoCelda(int fila, int columna)
{ return indiceAColumna(columna) + QString::number(fila + 1); }
