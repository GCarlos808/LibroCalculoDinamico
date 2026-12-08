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
    void alCambiarCelda(int fila, int columna);
    void alSeleccionarCelda();
    void alConfirmarBarraFormulas();
    void alCambiarPestana(int indice);
    void alAgregarHoja();
    void alAgregarFilas();
    void alActualizarBarraEstado();
    void alDeshacer();
    void alRehacer();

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
    CintaFormato* cinta;
    QDockWidget* panelGraficos;
    GraficoEstadistico* grafico;
    QLabel* etiquetaEstadisticas;
    QString rutaActual;
    NodoCopia* portapapeles;

    void aplicarASeleccion(const std::function<void(EstiloCelda&)>& cambio);
    void crearMenuPrincipal();
    void crearCinta();
    void aplicarEstilo();
    void asegurarLibro();
    void crearLibroVisual();
    void extenderFilas(QTableWidget* tablaHoja, int cantidad);
    void construirVistaDelLibro();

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
    void alEstructuraCambiada(HojaCalculo* hoja);
    void aplicarAjuste(int codigo, unsigned int color);
    void liberarPortapapeles();
    bool pedirRangoActivo(HojaCalculo*& hoja, int& fila, int& columna) const;
};

#endif // VENTANAPRINCIPAL_H
