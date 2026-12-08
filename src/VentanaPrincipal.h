#ifndef VENTANAPRINCIPAL_H
#define VENTANAPRINCIPAL_H

//  VentanaPrincipal.h - Ventana principal tipo suite ofimatica.

#include <QMainWindow>
#include <QString>

class QTabWidget;
class QLineEdit;
class QLabel;
class QToolBar;
class QDockWidget;
class QTableWidget;
class LibroTrabajo;
class HojaCalculo;
class GraficoEstadistico;
struct NodoCopia;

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
    void alGuardarGrafico();

    void alInsertarFila();
    void alEliminarFila();
    void alInsertarColumna();
    void alEliminarColumna();
    void alRenombrarHoja();
    void alEliminarHoja();

    void alCopiar();
    void alPegar();
    void alLimpiarSeleccion();

    void alNegrita();
    void alCursiva();
    void alAlinearIzquierda();
    void alAlinearCentro();
    void alAlinearDerecha();
    void alColorTexto();
    void alColorFondo();
    void alFormatoGeneral();
    void alFormatoMoneda();
    void alFormatoPorcentaje();
    void alFormatoDecimales();

private:
    LibroTrabajo* libro;
    QTableWidget* tabla;
    QTabWidget* pestanas;
    QLineEdit* barraFormulas;
    QLabel* indicadorCelda;
    QToolBar* cinta;
    QDockWidget* panelGraficos;
    GraficoEstadistico* grafico;
    QLabel* etiquetaEstadisticas;
    QString rutaActual;
    NodoCopia* portapapeles;

    void crearMenuPrincipal();
    void aplicarEstilo();
    void asegurarLibro();
    void crearLibroVisual();
    void reconstruirVista();
    QTableWidget* crearTablaDeHoja(HojaCalculo* hoja);
    void refrescarCelda(QTableWidget* tablaHoja, HojaCalculo* hoja, int fila, int columna);
    void refrescarHoja(QTableWidget* tablaHoja, HojaCalculo* hoja);
    HojaCalculo* hojaDeTabla(const QTableWidget* tablaHoja) const;
    QTableWidget* tablaDeHoja(const HojaCalculo* hoja) const;
    void alEstructuraCambiada(HojaCalculo* hoja);
    void asegurarPanelGraficos();
    void mostrarGrafico(int tipoPastel);
    void aplicarAjuste(int codigo, unsigned int color);
    void liberarPortapapeles();
    bool pedirRangoActivo(HojaCalculo*& hoja, int& fila, int& columna) const;
};

#endif // VENTANAPRINCIPAL_H
