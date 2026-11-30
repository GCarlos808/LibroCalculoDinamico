#ifndef GRAFICOESTADISTICO_H
#define GRAFICOESTADISTICO_H

// =====================================================================
//  GraficoEstadistico.h - Widget con graficos de Barras y Pastel
//  (Qt Charts) generados a partir de un rango seleccionado.
//  Responsable: Persona 5 (junto con Persona 4 para ubicarlo en la UI)
//
//  Requiere el modulo Qt Charts (CMake: find_package(... Charts)).
//  Los datos se copian a arreglos dinamicos propios (new[]/delete[]);
//  no se usan QList/QVector del proyecto, solo los tipos internos de Qt Charts.
// =====================================================================

#include <QWidget>
#include <QString>
#include <QChartView>
#include "Tipos.h"

#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
QT_CHARTS_USE_NAMESPACE
#endif

class HojaCalculo;

enum class TipoGrafico { Barras, Pastel };

class GraficoEstadistico : public QWidget {
    Q_OBJECT
public:
    explicit GraficoEstadistico(QWidget* parent = nullptr);
    ~GraficoEstadistico();

    // Rango de UNA columna  -> valores; etiquetas = "A1","A2"...
    // Rango de 2+ columnas  -> 1a columna = etiquetas, 2a = valores.
    // Las filas sin valor numerico se omiten. En Pastel se omiten ademas los <= 0.
    // Devuelve false si no hay datos graficables.
    bool establecerRango(const HojaCalculo* hoja, const Rango& rango,
                         TipoGrafico tipo, const QString& titulo = QString());

    void mostrarBarras(const QString& titulo, const QString* etiquetas,
                       const double* valores, int cantidad);
    void mostrarPastel(const QString& titulo, const QString* etiquetas,
                       const double* valores, int cantidad);

    void limpiar();
    bool guardarImagen(const QString& ruta) const;   // PNG / JPG

private:
    QChartView* vista;

    void reemplazarGrafico(QChart* nuevo);   // libera el grafico anterior (evita fugas)
};

#endif // GRAFICOESTADISTICO_H
