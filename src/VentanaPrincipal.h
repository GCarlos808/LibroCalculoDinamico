#ifndef VENTANAPRINCIPAL_H
#define VENTANAPRINCIPAL_H

//  VentanaPrincipal.h - Ventana principal tipo suite ofimatica.

#include "CintaFormato.h"
#include <QMainWindow>
#include <QString>
#include "Tipos.h"
#include <functional>

class QTabWidget;
class QLineEdit;
class QLabel;
class QToolBar;
class QDockWidget;
class QTableWidget;
class LibroTrabajo;
class HojaCalculo;
class GraficoEstadistico;

class VentanaPrincipal : public QMainWindow {
    Q_OBJECT
public:
    explicit VentanaPrincipal(QWidget* parent = nullptr);
    ~VentanaPrincipal();

private slots:
    // edicion y formato
    void alCambiarCelda(int fila, int columna);
    void alSeleccionarCelda();
    void alConfirmarBarraFormulas();
    void alCambiarPestana(int indice);
    void alAgregarHoja();
    void alAgregarFilas();
    void alActualizarBarraEstado();
    void alDeshacer();
    void alRehacer();

    // archivos y herramientas
    void alNuevoLibro();
    void alAbrirXls3();
    void alGuardarXls3();
    void alGuardarComo();
    void alImportarCSV();
    void alExportarCSV();
    void alOrdenarAscendente();
    void alOrdenarDescendente();
    void alBuscarReemplazar();
    void alGraficarBarras();
    void alGraficarPastel();
    void crearCinta();

private:
    LibroTrabajo* libro;
    QTableWidget* tabla;
    QTabWidget* pestanas;
    QLineEdit* barraFormulas;
    QLabel* indicadorCelda;
    CintaFormato* cinta;
    QDockWidget* panelGraficos;
    GraficoEstadistico* grafico;
    QString rutaActual;

    void aplicarASeleccion(const std::function<void(EstiloCelda&)>& cambio);
    void crearMenuPrincipal();
    void aplicarEstilo();
    void crearLibroVisual();
    void extenderFilas(QTableWidget* tablaHoja, int cantidad);   // agrega filas al final (hasta MAX_FILAS)
    void construirVistaDelLibro();   // arma pestanas y barra de formulas con el libro ACTUAL

    // --- Persona 5: archivos y herramientas (VentanaPrincipalArchivos.cpp) ---
    bool abrirArchivo(const QString& ruta);
    bool guardarEn(const QString& ruta);
    bool importarCSVDesde(const QString& ruta, char separador);
    bool exportarCSVA(const QString& ruta, char separador);
    bool rangoSeleccionado(Rango& rango, bool& unaSolaCelda) const;
    bool ordenarSeleccion(bool ascendente);
    void graficar(bool pastel);
    void limpiarGrafico();
    QTableWidget* crearTablaDeHoja(HojaCalculo* hoja);
    void refrescarCelda(QTableWidget* tablaHoja, HojaCalculo* hoja, int fila, int columna);
    void refrescarHoja(QTableWidget* tablaHoja, HojaCalculo* hoja);
    HojaCalculo* hojaDeTabla(const QTableWidget* tablaHoja) const;
    QTableWidget* tablaDeHoja(const HojaCalculo* hoja) const;
};

#endif // VENTANAPRINCIPAL_H
