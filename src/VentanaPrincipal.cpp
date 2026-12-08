#include "VentanaPrincipal.h"

#include <QAction>
#include <QFile>
#include <QFileDialog>
#include <QKeySequence>
#include <QLabel>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QStatusBar>
#include <QStyle>
#include <QTableWidget>
#include <QTabWidget>
#include <QLineEdit>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QWidget>
#include <QAbstractItemView>
#include <QStyledItemDelegate>
#include <QModelIndex>
#include <QSignalBlocker>
#include <QStringList>
#include <QDockWidget>
#include <QToolBar>
#include <QToolButton>
#include <QColorDialog>
#include <QInputDialog>
#include <QDialog>
#include <QFormLayout>
#include <QCheckBox>
#include <QPushButton>
#include <QDialogButtonBox>
#include <QClipboard>
#include <QGuiApplication>
#include <QFont>
#include <QBrush>
#include <functional>

#include "ArchivoCSV.h"
#include "BuscadorReemplazo.h"
#include "Celda.h"
#include "Coordenadas.h"
#include "GraficoEstadistico.h"
#include "HojaCalculo.h"
#include "LibroTrabajo.h"
#include "Ordenador.h"
#include "Serializador.h"
#include "TablaHoja.h"

namespace {

QString pedirArchivo(QWidget* padre, bool guardar, const QString& titulo,
                     const QString& filtro, const QString& sugerido)
{
    if (guardar)
        return QFileDialog::getSaveFileName(padre, titulo, sugerido, filtro);
    return QFileDialog::getOpenFileName(padre, titulo, sugerido, filtro);
}

// Al editar una celda (doble clic / F2) el editor debe mostrar lo que el usuario
// ESCRIBIO ("=A1+B1"), no el resultado que se ve en la celda ("7").
class DelegadoContenido : public QStyledItemDelegate {
public:
    typedef std::function<QString(int, int)> ObtenerCrudo;

    DelegadoContenido(ObtenerCrudo obtener, QObject* padre)
        : QStyledItemDelegate(padre), obtenerCrudo(obtener) {}

    void setEditorData(QWidget* editor, const QModelIndex& indice) const override
    {
        QLineEdit* linea = qobject_cast<QLineEdit*>(editor);
        if (linea == nullptr) {
            QStyledItemDelegate::setEditorData(editor, indice);
            return;
        }
        linea->setText(obtenerCrudo(indice.row(), indice.column()));
    }

private:
    ObtenerCrudo obtenerCrudo;
};

QColor colorDesde(unsigned int rgb)
{
    return QColor(static_cast<int>((rgb >> 16) & 0xFF),
                  static_cast<int>((rgb >> 8) & 0xFF),
                  static_cast<int>(rgb & 0xFF));
}

unsigned int colorAEntero(const QColor& color)
{
    return (static_cast<unsigned int>(color.red()) << 16) |
           (static_cast<unsigned int>(color.green()) << 8) |
           static_cast<unsigned int>(color.blue());
}

QString textoVisible(const Celda* celda)
{
    if (celda == nullptr)
        return QString();
    if (!celda->esNumerica())
        return celda->textoMostrado();

    const EstiloCelda& estilo = celda->estilo();
    const double valor = celda->valorNumerico();
    switch (estilo.formato) {
    case FormatoNumerico::Moneda:
        return QString("$%1").arg(valor, 0, 'f', estilo.decimales);
    case FormatoNumerico::Porcentaje:
        return QString("%1%").arg(valor * 100.0, 0, 'f', estilo.decimales);
    case FormatoNumerico::Decimales:
        return QString::number(valor, 'f', estilo.decimales);
    default:
        return celda->textoMostrado();
    }
}

bool celdaConDato(const HojaCalculo* hoja, int fila, int columna)
{
    if (hoja == nullptr || !hoja->coordenadaValida(fila, columna))
        return false;
    const Celda* celda = hoja->celda(fila, columna);
    if (celda == nullptr || celda->tipo() == TipoContenido::Vacio)
        return false;
    if (celda->error() != CodigoError::Ninguno)
        return false;
    return !celda->textoMostrado().trimmed().isEmpty();
}

bool franjaHorizontal(const HojaCalculo* hoja, int fila, int c1, int c2)
{
    for (int c = c1; c <= c2; ++c)
        if (celdaConDato(hoja, fila, c))
            return true;
    return false;
}

bool franjaVertical(const HojaCalculo* hoja, int columna, int f1, int f2)
{
    for (int f = f1; f <= f2; ++f)
        if (celdaConDato(hoja, f, columna))
            return true;
    return false;
}

Rango bloqueContiguo(const HojaCalculo* hoja, int fila, int columna)
{
    int f1 = fila, f2 = fila, c1 = columna, c2 = columna;
    bool crecio = true;
    while (crecio) {
        crecio = false;
        if (f1 > 0 && franjaHorizontal(hoja, f1 - 1, c1, c2)) { --f1; crecio = true; }
        if (f2 + 1 < hoja->filas() && franjaHorizontal(hoja, f2 + 1, c1, c2)) { ++f2; crecio = true; }
        if (c1 > 0 && franjaVertical(hoja, c1 - 1, f1, f2)) { --c1; crecio = true; }
        if (c2 + 1 < hoja->columnas() && franjaVertical(hoja, c2 + 1, f1, f2)) { ++c2; crecio = true; }
    }
    return Rango(f1, c1, f2, c2);
}

Rango rangoSeleccionado(const QTableWidget* tabla)
{
    const auto seleccion = tabla->selectedRanges();
    if (seleccion.isEmpty()) {
        int fila = tabla->currentRow();
        int columna = tabla->currentColumn();
        if (fila < 0) fila = 0;
        if (columna < 0) columna = 0;
        return Rango(fila, columna, fila, columna);
    }

    int f1 = seleccion.at(0).topRow();
    int c1 = seleccion.at(0).leftColumn();
    int f2 = seleccion.at(0).bottomRow();
    int c2 = seleccion.at(0).rightColumn();
    for (int i = 1; i < seleccion.size(); ++i) {
        const QTableWidgetSelectionRange& parte = seleccion.at(i);
        if (parte.topRow() < f1) f1 = parte.topRow();
        if (parte.leftColumn() < c1) c1 = parte.leftColumn();
        if (parte.bottomRow() > f2) f2 = parte.bottomRow();
        if (parte.rightColumn() > c2) c2 = parte.rightColumn();
    }
    return Rango(f1, c1, f2, c2);
}

enum Ajuste {
    AjusteNegrita = 1,
    AjusteCursiva,
    AjusteIzquierda,
    AjusteCentro,
    AjusteDerecha,
    AjusteColorTexto,
    AjusteColorFondo,
    AjusteGeneral,
    AjusteMoneda,
    AjustePorcentaje,
    AjusteDecimales
};

} // namespace

struct NodoCopia {
    int df;
    int dc;
    QString contenido;
    EstiloCelda estilo;
    NodoCopia* siguiente;

    NodoCopia(int f, int c, const QString& texto, const EstiloCelda& e)
        : df(f), dc(c), contenido(texto), estilo(e), siguiente(nullptr) {}
};

VentanaPrincipal::VentanaPrincipal(QWidget* parent)
    : QMainWindow(parent),
    libro(nullptr),
    tabla(nullptr),
    pestanas(nullptr),
    barraFormulas(nullptr),
    indicadorCelda(nullptr),
    cinta(nullptr),
    panelGraficos(nullptr),
    grafico(nullptr),
    etiquetaEstadisticas(nullptr),
    portapapeles(nullptr)
{
    setWindowTitle("Libro de Cálculo Dinámico");
    resize(1100, 700);
    setMinimumSize(800, 500);

    crearMenuPrincipal();
    aplicarEstilo();

    QLabel* portada = new QLabel(
        "Libro de Cálculo Dinámico\n\n"
        "Selecciona Archivo -> Nuevo libro para comenzar",
        this);

    portada->setAlignment(Qt::AlignCenter);

    setCentralWidget(portada);

    etiquetaEstadisticas = new QLabel("Suma: —    Promedio: —    Recuento: 0", this);
    statusBar()->addPermanentWidget(etiquetaEstadisticas);
    statusBar()->showMessage("Listo");
}


VentanaPrincipal::~VentanaPrincipal()
{
    liberarPortapapeles();
}

void VentanaPrincipal::crearMenuPrincipal()
{
    const QStyle* estilo = style();
    const QIcon iconoNuevo    = estilo->standardIcon(QStyle::SP_FileIcon);
    const QIcon iconoAbrir    = estilo->standardIcon(QStyle::SP_DialogOpenButton);
    const QIcon iconoGuardar  = estilo->standardIcon(QStyle::SP_DialogSaveButton);
    const QIcon iconoSalir    = estilo->standardIcon(QStyle::SP_DialogCloseButton);
    const QIcon iconoDeshacer = estilo->standardIcon(QStyle::SP_ArrowBack);
    const QIcon iconoRehacer  = estilo->standardIcon(QStyle::SP_ArrowForward);

    QMenu* archivo = menuBar()->addMenu("&Archivo");
    QAction* nuevo = archivo->addAction(iconoNuevo, "&Nuevo libro");
    nuevo->setShortcut(QKeySequence::New);
    nuevo->setStatusTip("Crea un libro en blanco");
    connect(nuevo, &QAction::triggered, this, &VentanaPrincipal::alNuevoLibro);

    QAction* abrir = archivo->addAction(iconoAbrir, "&Abrir...");
    abrir->setShortcut(QKeySequence::Open);
    abrir->setStatusTip("Abre un libro en formato nativo .xls3");
    connect(abrir, &QAction::triggered, this, &VentanaPrincipal::alAbrirXls3);

    QAction* guardar = archivo->addAction(iconoGuardar, "&Guardar");
    guardar->setShortcut(QKeySequence::Save);
    guardar->setStatusTip("Guarda el libro en formato .xls3");
    connect(guardar, &QAction::triggered, this, &VentanaPrincipal::alGuardarXls3);

    QAction* guardarComo = archivo->addAction("Guardar &como...");
    guardarComo->setShortcut(QKeySequence::SaveAs);
    guardarComo->setStatusTip("Guarda el libro .xls3 con otro nombre");
    connect(guardarComo, &QAction::triggered, this, &VentanaPrincipal::alGuardarComo);

    archivo->addSeparator();

    QAction* importar = archivo->addAction("&Importar CSV...");
    importar->setStatusTip("Trae una hoja desde un archivo .csv");
    connect(importar, &QAction::triggered, this, &VentanaPrincipal::alImportarCSV);

    QAction* exportar = archivo->addAction("&Exportar CSV...");
    exportar->setStatusTip("Exporta la hoja activa a un archivo .csv");
    connect(exportar, &QAction::triggered, this, &VentanaPrincipal::alExportarCSV);

    archivo->addSeparator();

    QAction* salir = archivo->addAction(iconoSalir, "&Salir");
    salir->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_Q));
    salir->setStatusTip("Cierra el programa");
    connect(salir, &QAction::triggered, this, &QWidget::close);

    QMenu* edicion = menuBar()->addMenu("&Edición");
    QAction* deshacer = edicion->addAction(iconoDeshacer, "&Deshacer");
    deshacer->setShortcut(QKeySequence::Undo);
    deshacer->setStatusTip("Revierte la última acción (Ctrl+Z)");
    connect(deshacer, &QAction::triggered, this, &VentanaPrincipal::alDeshacer);

    QAction* rehacer = edicion->addAction(iconoRehacer, "&Rehacer");
    rehacer->setShortcut(QKeySequence::Redo);
    rehacer->setStatusTip("Reaplica la acción deshecha (Ctrl+Y)");
    connect(rehacer, &QAction::triggered, this, &VentanaPrincipal::alRehacer);

    edicion->addSeparator();

    QAction* copiar = edicion->addAction("&Copiar");
    copiar->setStatusTip("Copia el rango seleccionado (Ctrl+C)");
    connect(copiar, &QAction::triggered, this, &VentanaPrincipal::alCopiar);

    QAction* pegar = edicion->addAction("&Pegar");
    pegar->setStatusTip("Pega a partir de la celda activa (Ctrl+V)");
    connect(pegar, &QAction::triggered, this, &VentanaPrincipal::alPegar);

    QAction* limpiar = edicion->addAction("&Limpiar celdas");
    limpiar->setStatusTip("Borra el contenido de la selección (Supr)");
    connect(limpiar, &QAction::triggered, this, &VentanaPrincipal::alLimpiarSeleccion);

    edicion->addSeparator();

    QAction* buscar = edicion->addAction("&Buscar y reemplazar...");
    buscar->setShortcut(QKeySequence::Find);
    buscar->setStatusTip("Busca y reemplaza texto en la hoja activa");
    connect(buscar, &QAction::triggered, this, &VentanaPrincipal::alBuscarReemplazar);

    QMenu* formato = menuBar()->addMenu("F&ormato");
    QAction* negrita = formato->addAction("&Negrita");
    connect(negrita, &QAction::triggered, this, &VentanaPrincipal::alNegrita);
    QAction* cursiva = formato->addAction("&Cursiva");
    connect(cursiva, &QAction::triggered, this, &VentanaPrincipal::alCursiva);
    formato->addSeparator();
    QAction* izq = formato->addAction("Alinear a la &izquierda");
    connect(izq, &QAction::triggered, this, &VentanaPrincipal::alAlinearIzquierda);
    QAction* centro = formato->addAction("Alinear al &centro");
    connect(centro, &QAction::triggered, this, &VentanaPrincipal::alAlinearCentro);
    QAction* der = formato->addAction("Alinear a la &derecha");
    connect(der, &QAction::triggered, this, &VentanaPrincipal::alAlinearDerecha);
    formato->addSeparator();
    QAction* colorTexto = formato->addAction("Color de &texto...");
    connect(colorTexto, &QAction::triggered, this, &VentanaPrincipal::alColorTexto);
    QAction* colorFondo = formato->addAction("Color de &relleno...");
    connect(colorFondo, &QAction::triggered, this, &VentanaPrincipal::alColorFondo);
    formato->addSeparator();
    QAction* fmtGeneral = formato->addAction("&General");
    connect(fmtGeneral, &QAction::triggered, this, &VentanaPrincipal::alFormatoGeneral);
    QAction* fmtMoneda = formato->addAction("&Moneda");
    connect(fmtMoneda, &QAction::triggered, this, &VentanaPrincipal::alFormatoMoneda);
    QAction* fmtPorcentaje = formato->addAction("&Porcentaje");
    connect(fmtPorcentaje, &QAction::triggered, this, &VentanaPrincipal::alFormatoPorcentaje);
    QAction* fmtDecimales = formato->addAction("&Decimales");
    connect(fmtDecimales, &QAction::triggered, this, &VentanaPrincipal::alFormatoDecimales);

    cinta = addToolBar("Formato");
    cinta->setMovable(false);
    cinta->addAction(negrita);
    cinta->addAction(cursiva);
    cinta->addSeparator();
    cinta->addAction(izq);
    cinta->addAction(centro);
    cinta->addAction(der);
    cinta->addSeparator();
    cinta->addAction(colorTexto);
    cinta->addAction(colorFondo);

    QMenu* datos = menuBar()->addMenu("&Datos");
    QAction* ascendente = datos->addAction("Ordenar de &A a Z");
    ascendente->setStatusTip("Ordena el rango seleccionado de menor a mayor");
    connect(ascendente, &QAction::triggered, this, &VentanaPrincipal::alOrdenarAscendente);

    QAction* descendente = datos->addAction("Ordenar de &Z a A");
    descendente->setStatusTip("Ordena el rango seleccionado de mayor a menor");
    connect(descendente, &QAction::triggered, this, &VentanaPrincipal::alOrdenarDescendente);

    QMenu* graficos = menuBar()->addMenu("&Gráficos");
    QAction* barras = graficos->addAction("Gráfico de &barras");
    barras->setStatusTip("Grafica el rango seleccionado en barras");
    connect(barras, &QAction::triggered, this, &VentanaPrincipal::alGraficarBarras);

    QAction* pastel = graficos->addAction("Gráfico de &pastel");
    pastel->setStatusTip("Grafica el rango seleccionado en pastel");
    connect(pastel, &QAction::triggered, this, &VentanaPrincipal::alGraficarPastel);

    graficos->addSeparator();
    QAction* guardarGrafico = graficos->addAction("Guardar &gráfico...");
    guardarGrafico->setStatusTip("Guarda el gráfico visible como imagen");
    connect(guardarGrafico, &QAction::triggered, this, &VentanaPrincipal::alGuardarGrafico);

    cinta->addSeparator();
    cinta->addAction(barras);
    cinta->addAction(pastel);

    QMenu* hoja = menuBar()->addMenu("&Hoja");
    QAction* nuevaHoja = hoja->addAction("&Nueva hoja");
    nuevaHoja->setStatusTip("Agrega una pestaña al libro");
    connect(nuevaHoja, &QAction::triggered, this, &VentanaPrincipal::alAgregarHoja);

    QAction* renombrar = hoja->addAction("&Renombrar hoja...");
    renombrar->setStatusTip("Cambia el nombre de la pestaña activa");
    connect(renombrar, &QAction::triggered, this, &VentanaPrincipal::alRenombrarHoja);

    QAction* quitarHoja = hoja->addAction("&Eliminar hoja");
    quitarHoja->setStatusTip("Quita la pestaña activa");
    connect(quitarHoja, &QAction::triggered, this, &VentanaPrincipal::alEliminarHoja);

    hoja->addSeparator();

    QAction* insertarFila = hoja->addAction("Insertar &fila");
    insertarFila->setStatusTip("Inserta una fila encima de la celda activa");
    connect(insertarFila, &QAction::triggered, this, &VentanaPrincipal::alInsertarFila);

    QAction* eliminarFila = hoja->addAction("Eliminar fi&la");
    eliminarFila->setStatusTip("Elimina la fila de la celda activa");
    connect(eliminarFila, &QAction::triggered, this, &VentanaPrincipal::alEliminarFila);

    QAction* insertarColumna = hoja->addAction("Insertar &columna");
    insertarColumna->setStatusTip("Inserta una columna a la izquierda de la celda activa");
    connect(insertarColumna, &QAction::triggered, this, &VentanaPrincipal::alInsertarColumna);

    QAction* eliminarColumna = hoja->addAction("Eliminar col&umna");
    eliminarColumna->setStatusTip("Elimina la columna de la celda activa");
    connect(eliminarColumna, &QAction::triggered, this, &VentanaPrincipal::alEliminarColumna);

    QMenu* ayuda = menuBar()->addMenu("A&yuda");
    QAction* acerca = ayuda->addAction("&Acerca de...");
    acerca->setStatusTip("Información del proyecto");
    connect(acerca, &QAction::triggered, this, [this]() {
        QMessageBox::about(
            this,
            "Acerca de",
            "Libro de Cálculo Dinámico\n"
            "Proyecto final de Programación 3\n\n"
            "Hoja de cálculo tipo Excel.\n"
            "Interfaz gráfica y eventos.");
    });
}

void VentanaPrincipal::aplicarEstilo()
{
    QFile archivo(":/estilo.qss");
    if (!archivo.open(QIODevice::ReadOnly | QIODevice::Text))
        return;
    setStyleSheet(QString::fromUtf8(archivo.readAll()));
}

// El usuario termino de editar una celda de la cuadricula: el texto va al
// LibroTrabajo (que clasifica, evalua las formulas y recalcula las dependientes)
// y la celda vuelve a mostrar el RESULTADO.
void VentanaPrincipal::alCambiarCelda(int fila, int columna)
{
    QTableWidget* origen = qobject_cast<QTableWidget*>(sender());
    if (origen == nullptr)
        origen = tabla;

    HojaCalculo* hoja = hojaDeTabla(origen);
    if (libro == nullptr || hoja == nullptr)
        return;

    QTableWidgetItem* item = origen->item(fila, columna);
    const QString texto = (item != nullptr) ? item->text() : QString();

    libro->establecerContenidoCelda(hoja, fila, columna, texto);

    // Si el contenido no cambio, el libro no avisa: se refresca igual para que
    // la celda no se quede mostrando la formula en vez del resultado.
    refrescarCelda(origen, hoja, fila, columna);

    if (origen == tabla)
        alSeleccionarCelda();

    statusBar()->showMessage("Celda " + Coordenadas::textoCelda(fila, columna) + " actualizada");
}

// Cambio la celda activa: se actualiza el indicador (A1) y la barra de formulas
// con el contenido CRUDO de la celda.
void VentanaPrincipal::alSeleccionarCelda()
{
    if (tabla == nullptr || indicadorCelda == nullptr || barraFormulas == nullptr)
        return;

    const int fila = tabla->currentRow();
    const int columna = tabla->currentColumn();
    if (fila < 0 || columna < 0)
        return;

    indicadorCelda->setText(Coordenadas::textoCelda(fila, columna));

    HojaCalculo* hoja = hojaDeTabla(tabla);
    const Celda* celda = (hoja != nullptr) ? hoja->celda(fila, columna) : nullptr;
    barraFormulas->setText(celda != nullptr ? celda->contenidoCrudo() : QString());
}

// Enter en la barra de formulas: aplica el texto a la celda activa.
void VentanaPrincipal::alConfirmarBarraFormulas()
{
    if (libro == nullptr || tabla == nullptr || barraFormulas == nullptr)
        return;

    HojaCalculo* hoja = hojaDeTabla(tabla);
    const int fila = tabla->currentRow();
    const int columna = tabla->currentColumn();
    if (hoja == nullptr || fila < 0 || columna < 0)
        return;

    libro->establecerContenidoCelda(hoja, fila, columna, barraFormulas->text());
    refrescarCelda(tabla, hoja, fila, columna);
    tabla->setFocus();
}

void VentanaPrincipal::alCambiarPestana(int indice)
{
    if (pestanas == nullptr || indice < 0)
        return;

    tabla = qobject_cast<QTableWidget*>(pestanas->widget(indice));

    HojaCalculo* hoja = hojaDeTabla(tabla);
    if (libro != nullptr && hoja != nullptr)
        libro->establecerHojaActiva(hoja);

    alSeleccionarCelda();
    statusBar()->showMessage(pestanas->tabText(indice));
}

void VentanaPrincipal::alAgregarHoja()
{
    if (libro == nullptr || pestanas == nullptr) {
        alNuevoLibro();
        return;
    }

    HojaCalculo* hoja = libro->agregarHoja();
    if (hoja == nullptr)
        return;

    const int indice = pestanas->addTab(crearTablaDeHoja(hoja), hoja->nombre());
    pestanas->setCurrentIndex(indice);

    statusBar()->showMessage("Nueva hoja creada: " + hoja->nombre());
}


void VentanaPrincipal::alActualizarBarraEstado()
{
    if (etiquetaEstadisticas == nullptr) {
        return;
    }
    if (tabla == nullptr || libro == nullptr) {
        etiquetaEstadisticas->setText("Suma: —    Promedio: —    Recuento: 0");
        return;
    }

    HojaCalculo* hoja = hojaDeTabla(tabla);
    if (hoja == nullptr) {
        etiquetaEstadisticas->setText("Suma: —    Promedio: —    Recuento: 0");
        return;
    }

    const auto seleccion = tabla->selectedRanges();
    double suma = 0.0;
    int cuenta = 0;

    if (seleccion.isEmpty()) {
        const int fila = tabla->currentRow();
        const int columna = tabla->currentColumn();
        const Celda* celda = (fila >= 0 && columna >= 0) ? hoja->celda(fila, columna) : nullptr;
        if (celda != nullptr && celda->esNumerica()) {
            suma = celda->valorNumerico();
            cuenta = 1;
        }
    } else {
        for (int i = 0; i < seleccion.size(); ++i) {
            const QTableWidgetSelectionRange& parte = seleccion.at(i);
            for (int f = parte.topRow(); f <= parte.bottomRow(); ++f) {
                for (int c = parte.leftColumn(); c <= parte.rightColumn(); ++c) {
                    const Celda* celda = hoja->celda(f, c);
                    if (celda != nullptr && celda->esNumerica()) {
                        suma += celda->valorNumerico();
                        ++cuenta;
                    }
                }
            }
        }
    }

    if (cuenta == 0) {
        etiquetaEstadisticas->setText("Suma: —    Promedio: —    Recuento: 0");
        return;
    }

    etiquetaEstadisticas->setText(
        QString("Suma: %1    Promedio: %2    Recuento: %3")
            .arg(suma, 0, 'g', 12)
            .arg(suma / cuenta, 0, 'g', 12)
            .arg(cuenta));
}

void VentanaPrincipal::alDeshacer()
{
    if (libro == nullptr) {
        statusBar()->showMessage("Crea un libro primero (Archivo -> Nuevo libro).");
        return;
    }

    if (libro->deshacer()) {
        alSeleccionarCelda();
        statusBar()->showMessage("Deshacer");
    } else {
        statusBar()->showMessage("No hay nada que deshacer.");
    }
}

void VentanaPrincipal::alRehacer()
{
    if (libro == nullptr) {
        statusBar()->showMessage("Crea un libro primero (Archivo -> Nuevo libro).");
        return;
    }

    if (libro->rehacer()) {
        alSeleccionarCelda();
        statusBar()->showMessage("Rehacer");
    } else {
        statusBar()->showMessage("No hay nada que rehacer.");
    }
}


void VentanaPrincipal::alNuevoLibro()
{
    rutaActual.clear();

    crearLibroVisual();

    setWindowTitle("Libro de Cálculo Dinámico - Libro nuevo");

    statusBar()->showMessage("Libro nuevo creado correctamente");
}


void VentanaPrincipal::alAbrirXls3()
{
    const QString ruta = pedirArchivo(
        this, false, "Abrir libro",
        "Libro de cálculo (*.xls3);;Todos los archivos (*)",
        rutaActual);
    if (ruta.isEmpty())
        return;

    asegurarLibro();
    Serializador serializador;
    if (!serializador.cargar(ruta, libro)) {
        QMessageBox::warning(this, "Abrir", serializador.ultimoError());
        return;
    }

    rutaActual = ruta;
    reconstruirVista();
    setWindowTitle("Libro de Cálculo Dinámico - " + ruta);
    statusBar()->showMessage("Libro abierto: " + ruta);
}

void VentanaPrincipal::alGuardarXls3()
{
    if (libro == nullptr) {
        statusBar()->showMessage("No hay un libro para guardar.");
        return;
    }
    if (rutaActual.isEmpty()) {
        alGuardarComo();
        return;
    }

    Serializador serializador;
    if (!serializador.guardar(rutaActual, libro)) {
        QMessageBox::warning(this, "Guardar", serializador.ultimoError());
        return;
    }
    setWindowTitle("Libro de Cálculo Dinámico - " + rutaActual);
    statusBar()->showMessage("Guardado en " + rutaActual);
}

void VentanaPrincipal::alGuardarComo()
{
    if (libro == nullptr) {
        statusBar()->showMessage("Crea un libro antes de guardar.");
        return;
    }

    QString ruta = pedirArchivo(
        this, true, "Guardar libro",
        "Libro de cálculo (*.xls3)",
        rutaActual.isEmpty() ? QString("libro.xls3") : rutaActual);
    if (ruta.isEmpty())
        return;
    if (!ruta.endsWith(".xls3", Qt::CaseInsensitive))
        ruta += ".xls3";

    rutaActual = ruta;
    alGuardarXls3();
}

void VentanaPrincipal::alImportarCSV()
{
    if (libro == nullptr || tabla == nullptr) {
        alNuevoLibro();
    }
    HojaCalculo* hoja = hojaDeTabla(tabla);
    if (hoja == nullptr)
        return;

    const QString ruta = pedirArchivo(
        this, false, "Importar CSV",
        "CSV (*.csv);;Todos los archivos (*)",
        QString());
    if (ruta.isEmpty())
        return;

    const auto respuesta = QMessageBox::question(
        this, "Importar CSV",
        "La importación reemplaza el contenido de la hoja activa.\n¿Continuar?");
    if (respuesta != QMessageBox::Yes)
        return;

    ArchivoCSV csv;
    if (!csv.importar(ruta, libro, hoja, 0)) {
        QMessageBox::warning(this, "Importar CSV", csv.ultimoError());
        return;
    }

    alEstructuraCambiada(hoja);
    refrescarHoja(tabla, hoja);
    if (!csv.ultimoAviso().isEmpty())
        QMessageBox::information(this, "Importar CSV", csv.ultimoAviso());
    statusBar()->showMessage("CSV importado: " + ruta);
}

void VentanaPrincipal::alExportarCSV()
{
    HojaCalculo* hoja = (tabla != nullptr) ? hojaDeTabla(tabla) : nullptr;
    if (hoja == nullptr) {
        statusBar()->showMessage("No hay una hoja para exportar.");
        return;
    }

    QString ruta = pedirArchivo(
        this, true, "Exportar CSV",
        "CSV (*.csv)",
        QString("hoja.csv"));
    if (ruta.isEmpty())
        return;
    if (!ruta.endsWith(".csv", Qt::CaseInsensitive))
        ruta += ".csv";

    ArchivoCSV csv;
    if (!csv.exportar(ruta, hoja, ';')) {
        QMessageBox::warning(this, "Exportar CSV", csv.ultimoError());
        return;
    }
    statusBar()->showMessage("CSV exportado: " + ruta);
}


HojaCalculo* VentanaPrincipal::hojaDeTabla(const QTableWidget* tablaHoja) const
{
    if (libro == nullptr || tablaHoja == nullptr)
        return nullptr;
    return libro->buscarPorId(tablaHoja->property("idHoja").toInt());
}

QTableWidget* VentanaPrincipal::tablaDeHoja(const HojaCalculo* hoja) const
{
    if (pestanas == nullptr || hoja == nullptr)
        return nullptr;

    for (int i = 0; i < pestanas->count(); ++i) {
        QTableWidget* candidata = qobject_cast<QTableWidget*>(pestanas->widget(i));
        if (candidata != nullptr && candidata->property("idHoja").toInt() == hoja->id())
            return candidata;
    }
    return nullptr;
}

// Muestra en la cuadricula el RESULTADO de la celda del modelo.
void VentanaPrincipal::refrescarCelda(QTableWidget* tablaHoja, HojaCalculo* hoja, int fila, int columna)
{
    if (tablaHoja == nullptr || hoja == nullptr)
        return;

    const Celda* celda = hoja->celda(fila, columna);
    if (celda == nullptr)
        return;

    // Sin esto, setText() dispararia cellChanged y se re-evaluaria en bucle.
    const QSignalBlocker bloqueo(tablaHoja);

    QTableWidgetItem* item = tablaHoja->item(fila, columna);
    if (item == nullptr) {
        item = new QTableWidgetItem();
        tablaHoja->setItem(fila, columna, item);
    }

    item->setText(textoVisible(celda));

    const EstiloCelda& estilo = celda->estilo();
    Qt::Alignment horizontal = Qt::AlignLeft;
    if (estilo.alineacion == Alineacion::Centro)
        horizontal = Qt::AlignHCenter;
    else if (estilo.alineacion == Alineacion::Derecha)
        horizontal = Qt::AlignRight;
    else if (celda->esNumerica())
        horizontal = Qt::AlignRight;
    item->setTextAlignment(horizontal | Qt::AlignVCenter);

    QFont fuente = item->font();
    fuente.setBold(estilo.negrita);
    fuente.setItalic(estilo.cursiva);
    item->setFont(fuente);
    item->setForeground(QBrush(colorDesde(estilo.colorTexto)));
    item->setBackground(QBrush(colorDesde(estilo.colorFondo)));
}

void VentanaPrincipal::refrescarHoja(QTableWidget* tablaHoja, HojaCalculo* hoja)
{
    if (tablaHoja == nullptr || hoja == nullptr)
        return;

    for (int f = 0; f < hoja->filas(); ++f)
        for (int c = 0; c < hoja->columnas(); ++c)
            refrescarCelda(tablaHoja, hoja, f, c);
}

// Una cuadricula del tamano EXACTO de la hoja del modelo (si la tabla fuera mas
// grande, las celdas sobrantes no existirian en el libro y nunca se evaluarian).
QTableWidget* VentanaPrincipal::crearTablaDeHoja(HojaCalculo* hoja)
{
    TablaHoja* nueva = new TablaHoja();
    nueva->setRowCount(hoja->filas());
    nueva->setColumnCount(hoja->columnas());
    nueva->setProperty("idHoja", hoja->id());

    QStringList columnas;
    for (int c = 0; c < hoja->columnas(); ++c)
        columnas << Coordenadas::indiceAColumna(c);
    nueva->setHorizontalHeaderLabels(columnas);

    nueva->horizontalHeader()->setDefaultSectionSize(90);
    nueva->verticalHeader()->setDefaultSectionSize(25);

    nueva->setSelectionBehavior(QAbstractItemView::SelectItems);
    nueva->setSelectionMode(QAbstractItemView::ExtendedSelection);
    nueva->setEditTriggers(QAbstractItemView::DoubleClicked |
                           QAbstractItemView::EditKeyPressed |
                           QAbstractItemView::AnyKeyPressed);

    nueva->setItemDelegate(new DelegadoContenido(
        [this, nueva](int fila, int columna) -> QString {
            HojaCalculo* h = hojaDeTabla(nueva);
            const Celda* celda = (h != nullptr) ? h->celda(fila, columna) : nullptr;
            return (celda != nullptr) ? celda->contenidoCrudo() : QString();
        },
        nueva));

    refrescarHoja(nueva, hoja);

    connect(nueva, &QTableWidget::cellChanged,
            this, &VentanaPrincipal::alCambiarCelda);
    connect(nueva, &QTableWidget::currentCellChanged,
            this, [this](int, int, int, int) { alSeleccionarCelda(); });
    connect(nueva, &QTableWidget::itemSelectionChanged,
            this, &VentanaPrincipal::alActualizarBarraEstado);
    connect(nueva, &TablaHoja::solicitaCopiar, this, &VentanaPrincipal::alCopiar);
    connect(nueva, &TablaHoja::solicitaPegar, this, &VentanaPrincipal::alPegar);
    connect(nueva, &TablaHoja::solicitaLimpiar, this, &VentanaPrincipal::alLimpiarSeleccion);
    connect(nueva, &TablaHoja::solicitaDeshacer, this, &VentanaPrincipal::alDeshacer);
    connect(nueva, &TablaHoja::solicitaRehacer, this, &VentanaPrincipal::alRehacer);
    connect(nueva, &TablaHoja::solicitaGuardar, this, &VentanaPrincipal::alGuardarXls3);

    return nueva;
}

void VentanaPrincipal::asegurarLibro()
{
    if (libro != nullptr)
        return;

    libro = new LibroTrabajo(this);
    connect(libro, &LibroTrabajo::celdaActualizada,
            this, [this](HojaCalculo* hoja, int fila, int columna) {
                refrescarCelda(tablaDeHoja(hoja), hoja, fila, columna);
            });
    connect(libro, &LibroTrabajo::estructuraCambiada,
            this, &VentanaPrincipal::alEstructuraCambiada);
}

void VentanaPrincipal::crearLibroVisual()
{
    asegurarLibro();
    libro->reiniciar();
    if (grafico != nullptr)
        grafico->limpiar();
    if (panelGraficos != nullptr)
        panelGraficos->hide();
    reconstruirVista();
}

void VentanaPrincipal::reconstruirVista()
{
    if (libro == nullptr)
        return;

    QWidget* contenedor = new QWidget(this);
    QVBoxLayout* layout = new QVBoxLayout(contenedor);

    QHBoxLayout* barra = new QHBoxLayout();
    indicadorCelda = new QLabel("A1", contenedor);
    barraFormulas = new QLineEdit(contenedor);
    barraFormulas->setPlaceholderText("Escribe un valor o formula...");
    barra->addWidget(indicadorCelda);
    barra->addWidget(barraFormulas);
    layout->addLayout(barra);

    pestanas = new QTabWidget(contenedor);
    pestanas->setTabPosition(QTabWidget::South);

    QToolButton* mas = new QToolButton(pestanas);
    mas->setText("+");
    mas->setToolTip("Nueva hoja");
    mas->setAutoRaise(true);
    connect(mas, &QToolButton::clicked, this, &VentanaPrincipal::alAgregarHoja);
    pestanas->setCornerWidget(mas, Qt::BottomRightCorner);

    layout->addWidget(pestanas);

    for (const NodoHoja* nodo = libro->primerNodo(); nodo != nullptr; nodo = nodo->siguiente)
        pestanas->addTab(crearTablaDeHoja(nodo->hoja), nodo->hoja->nombre());

    int indiceActiva = 0;
    HojaCalculo* activa = libro->hojaActiva();
    if (activa != nullptr) {
        for (int i = 0; i < pestanas->count(); ++i) {
            QTableWidget* candidata = qobject_cast<QTableWidget*>(pestanas->widget(i));
            if (candidata != nullptr && candidata->property("idHoja").toInt() == activa->id()) {
                indiceActiva = i;
                break;
            }
        }
    }
    pestanas->setCurrentIndex(indiceActiva);
    tabla = qobject_cast<QTableWidget*>(pestanas->currentWidget());

    connect(pestanas, &QTabWidget::currentChanged,
            this, &VentanaPrincipal::alCambiarPestana);
    connect(barraFormulas, &QLineEdit::returnPressed,
            this, &VentanaPrincipal::alConfirmarBarraFormulas);

    setCentralWidget(contenedor);
    alSeleccionarCelda();
    alActualizarBarraEstado();
}


bool VentanaPrincipal::pedirRangoActivo(HojaCalculo*& hoja, int& fila, int& columna) const
{
    hoja = nullptr;
    fila = -1;
    columna = -1;
    if (libro == nullptr || tabla == nullptr)
        return false;
    hoja = hojaDeTabla(tabla);
    fila = tabla->currentRow();
    columna = tabla->currentColumn();
    return hoja != nullptr && fila >= 0 && columna >= 0;
}

void VentanaPrincipal::alEstructuraCambiada(HojaCalculo* hoja)
{
    QTableWidget* tablaHoja = tablaDeHoja(hoja);
    if (tablaHoja == nullptr || hoja == nullptr)
        return;

    const QSignalBlocker bloqueo(tablaHoja);
    tablaHoja->setRowCount(hoja->filas());
    tablaHoja->setColumnCount(hoja->columnas());

    QStringList columnas;
    for (int c = 0; c < hoja->columnas(); ++c)
        columnas << Coordenadas::indiceAColumna(c);
    tablaHoja->setHorizontalHeaderLabels(columnas);
    refrescarHoja(tablaHoja, hoja);
    alActualizarBarraEstado();
}

void VentanaPrincipal::alInsertarFila()
{
    HojaCalculo* hoja = nullptr;
    int fila = 0, columna = 0;
    if (!pedirRangoActivo(hoja, fila, columna)) {
        statusBar()->showMessage("Selecciona una celda para insertar la fila.");
        return;
    }
    if (!libro->insertarFila(hoja, fila))
        statusBar()->showMessage("No se pudo insertar la fila (máximo " + QString::number(Config::MAX_FILAS) + ").");
    else
        statusBar()->showMessage("Fila insertada.");
}

void VentanaPrincipal::alEliminarFila()
{
    HojaCalculo* hoja = nullptr;
    int fila = 0, columna = 0;
    if (!pedirRangoActivo(hoja, fila, columna)) {
        statusBar()->showMessage("Selecciona la fila que quieres eliminar.");
        return;
    }
    if (!libro->eliminarFila(hoja, fila))
        statusBar()->showMessage("No se pudo eliminar la fila.");
    else
        statusBar()->showMessage("Fila eliminada.");
}

void VentanaPrincipal::alInsertarColumna()
{
    HojaCalculo* hoja = nullptr;
    int fila = 0, columna = 0;
    if (!pedirRangoActivo(hoja, fila, columna)) {
        statusBar()->showMessage("Selecciona una celda para insertar la columna.");
        return;
    }
    if (!libro->insertarColumna(hoja, columna))
        statusBar()->showMessage("No se pudo insertar la columna (máximo " + QString::number(Config::MAX_COLUMNAS) + ").");
    else
        statusBar()->showMessage("Columna insertada.");
}

void VentanaPrincipal::alEliminarColumna()
{
    HojaCalculo* hoja = nullptr;
    int fila = 0, columna = 0;
    if (!pedirRangoActivo(hoja, fila, columna)) {
        statusBar()->showMessage("Selecciona la columna que quieres eliminar.");
        return;
    }
    if (!libro->eliminarColumna(hoja, columna))
        statusBar()->showMessage("No se pudo eliminar la columna.");
    else
        statusBar()->showMessage("Columna eliminada.");
}

void VentanaPrincipal::alRenombrarHoja()
{
    HojaCalculo* hoja = (tabla != nullptr) ? hojaDeTabla(tabla) : nullptr;
    if (libro == nullptr || hoja == nullptr) {
        statusBar()->showMessage("No hay una hoja para renombrar.");
        return;
    }

    bool ok = false;
    const QString nombre = QInputDialog::getText(
        this, "Renombrar hoja", "Nombre:", QLineEdit::Normal, hoja->nombre(), &ok);
    if (!ok)
        return;
    if (!libro->renombrarHoja(hoja, nombre)) {
        statusBar()->showMessage("Ese nombre está vacío o ya lo usa otra hoja.");
        return;
    }
    const int indice = pestanas->indexOf(tabla);
    if (indice >= 0)
        pestanas->setTabText(indice, hoja->nombre());
    statusBar()->showMessage("Hoja renombrada: " + hoja->nombre());
}

void VentanaPrincipal::alEliminarHoja()
{
    HojaCalculo* hoja = (tabla != nullptr) ? hojaDeTabla(tabla) : nullptr;
    if (libro == nullptr || hoja == nullptr)
        return;
    if (libro->cantidadHojas() <= 1) {
        statusBar()->showMessage("El libro debe conservar al menos una hoja.");
        return;
    }

    const int indice = pestanas->indexOf(tabla);
    if (!libro->eliminarHoja(hoja))
        return;

    if (indice >= 0) {
        QWidget* pagina = pestanas->widget(indice);
        pestanas->removeTab(indice);
        delete pagina;
    }
    tabla = qobject_cast<QTableWidget*>(pestanas->currentWidget());
    libro->recalcularTodo();
    alSeleccionarCelda();
    statusBar()->showMessage("Hoja eliminada.");
}

void VentanaPrincipal::liberarPortapapeles()
{
    while (portapapeles != nullptr) {
        NodoCopia* siguiente = portapapeles->siguiente;
        delete portapapeles;
        portapapeles = siguiente;
    }
}

void VentanaPrincipal::alCopiar()
{
    HojaCalculo* hoja = (tabla != nullptr) ? hojaDeTabla(tabla) : nullptr;
    if (hoja == nullptr || tabla == nullptr)
        return;

    const Rango rango = rangoSeleccionado(tabla);
    liberarPortapapeles();

    NodoCopia* ultimo = nullptr;
    QString textoPlano;
    for (int f = rango.fila1; f <= rango.fila2; ++f) {
        for (int c = rango.columna1; c <= rango.columna2; ++c) {
            const Celda* celda = hoja->celda(f, c);
            const QString crudo = (celda != nullptr) ? celda->contenidoCrudo() : QString();
            const EstiloCelda estilo = (celda != nullptr) ? celda->estilo() : EstiloCelda();
            NodoCopia* nodo = new NodoCopia(f - rango.fila1, c - rango.columna1, crudo, estilo);
            if (portapapeles == nullptr)
                portapapeles = nodo;
            else
                ultimo->siguiente = nodo;
            ultimo = nodo;
            if (c > rango.columna1)
                textoPlano += "\t";
            textoPlano += crudo;
        }
        if (f < rango.fila2)
            textoPlano += "\n";
    }

    QClipboard* clipboard = QGuiApplication::clipboard();
    if (clipboard != nullptr)
        clipboard->setText(textoPlano);

    statusBar()->showMessage("Copiado " + Coordenadas::textoRango(rango));
}

void VentanaPrincipal::alPegar()
{
    HojaCalculo* hoja = nullptr;
    int fila = 0, columna = 0;
    if (!pedirRangoActivo(hoja, fila, columna)) {
        statusBar()->showMessage("Selecciona la celda donde quieres pegar.");
        return;
    }
    if (portapapeles == nullptr) {
        statusBar()->showMessage("No hay nada copiado.");
        return;
    }

    libro->iniciarGrupoAcciones("Pegar");
    for (const NodoCopia* nodo = portapapeles; nodo != nullptr; nodo = nodo->siguiente) {
        const int destinoFila = fila + nodo->df;
        const int destinoColumna = columna + nodo->dc;
        if (!hoja->coordenadaValida(destinoFila, destinoColumna))
            continue;
        libro->establecerContenidoCelda(hoja, destinoFila, destinoColumna, nodo->contenido, true);
        libro->aplicarEstilo(hoja, destinoFila, destinoColumna, nodo->estilo, true);
    }
    libro->finalizarGrupoAcciones();
    alSeleccionarCelda();
    statusBar()->showMessage("Pegado.");
}

void VentanaPrincipal::alLimpiarSeleccion()
{
    HojaCalculo* hoja = (tabla != nullptr) ? hojaDeTabla(tabla) : nullptr;
    if (hoja == nullptr || tabla == nullptr)
        return;

    const Rango rango = rangoSeleccionado(tabla);
    libro->iniciarGrupoAcciones("Limpiar");
    for (int f = rango.fila1; f <= rango.fila2; ++f)
        for (int c = rango.columna1; c <= rango.columna2; ++c)
            libro->establecerContenidoCelda(hoja, f, c, QString(), true);
    libro->finalizarGrupoAcciones();
    statusBar()->showMessage("Celdas limpiadas.");
}

void VentanaPrincipal::aplicarAjuste(int codigo, unsigned int color)
{
    HojaCalculo* hoja = (tabla != nullptr) ? hojaDeTabla(tabla) : nullptr;
    if (libro == nullptr || hoja == nullptr || tabla == nullptr)
        return;

    const Rango rango = rangoSeleccionado(tabla);
    libro->iniciarGrupoAcciones("Formato");
    for (int f = rango.fila1; f <= rango.fila2; ++f) {
        for (int c = rango.columna1; c <= rango.columna2; ++c) {
            Celda* celda = hoja->celda(f, c);
            if (celda == nullptr)
                continue;
            EstiloCelda estilo = celda->estilo();
            switch (codigo) {
            case AjusteNegrita: estilo.negrita = !estilo.negrita; break;
            case AjusteCursiva: estilo.cursiva = !estilo.cursiva; break;
            case AjusteIzquierda: estilo.alineacion = Alineacion::Izquierda; break;
            case AjusteCentro: estilo.alineacion = Alineacion::Centro; break;
            case AjusteDerecha: estilo.alineacion = Alineacion::Derecha; break;
            case AjusteColorTexto: estilo.colorTexto = color; break;
            case AjusteColorFondo: estilo.colorFondo = color; break;
            case AjusteGeneral: estilo.formato = FormatoNumerico::General; break;
            case AjusteMoneda: estilo.formato = FormatoNumerico::Moneda; break;
            case AjustePorcentaje: estilo.formato = FormatoNumerico::Porcentaje; break;
            case AjusteDecimales: estilo.formato = FormatoNumerico::Decimales; break;
            default: break;
            }
            libro->aplicarEstilo(hoja, f, c, estilo, true);
        }
    }
    libro->finalizarGrupoAcciones();
}

void VentanaPrincipal::alNegrita() { aplicarAjuste(AjusteNegrita, 0); }
void VentanaPrincipal::alCursiva() { aplicarAjuste(AjusteCursiva, 0); }
void VentanaPrincipal::alAlinearIzquierda() { aplicarAjuste(AjusteIzquierda, 0); }
void VentanaPrincipal::alAlinearCentro() { aplicarAjuste(AjusteCentro, 0); }
void VentanaPrincipal::alAlinearDerecha() { aplicarAjuste(AjusteDerecha, 0); }

void VentanaPrincipal::alColorTexto()
{
    const QColor color = QColorDialog::getColor(Qt::black, this, "Color de texto");
    if (color.isValid())
        aplicarAjuste(AjusteColorTexto, colorAEntero(color));
}

void VentanaPrincipal::alColorFondo()
{
    const QColor color = QColorDialog::getColor(Qt::white, this, "Color de relleno");
    if (color.isValid())
        aplicarAjuste(AjusteColorFondo, colorAEntero(color));
}

void VentanaPrincipal::alFormatoGeneral() { aplicarAjuste(AjusteGeneral, 0); }
void VentanaPrincipal::alFormatoMoneda() { aplicarAjuste(AjusteMoneda, 0); }
void VentanaPrincipal::alFormatoPorcentaje() { aplicarAjuste(AjustePorcentaje, 0); }
void VentanaPrincipal::alFormatoDecimales() { aplicarAjuste(AjusteDecimales, 0); }

void VentanaPrincipal::alOrdenarAscendente()
{
    HojaCalculo* hoja = (tabla != nullptr) ? hojaDeTabla(tabla) : nullptr;
    if (libro == nullptr || hoja == nullptr || tabla == nullptr) {
        statusBar()->showMessage("Selecciona un rango con al menos dos filas.");
        return;
    }
    Rango rango = rangoSeleccionado(tabla);
    if (rango.cantidadFilas() < 2) {
        statusBar()->showMessage("Selecciona al menos dos filas para ordenar.");
        return;
    }
    int clave = tabla->currentColumn();
    if (clave < rango.columna1 || clave > rango.columna2)
        clave = rango.columna1;
    if (!Ordenador::ordenarRango(libro, hoja, rango, clave, true))
        statusBar()->showMessage("No se pudo ordenar ese rango.");
    else
        statusBar()->showMessage("Ordenado de menor a mayor por la columna " + Coordenadas::indiceAColumna(clave) + ".");
}

void VentanaPrincipal::alOrdenarDescendente()
{
    HojaCalculo* hoja = (tabla != nullptr) ? hojaDeTabla(tabla) : nullptr;
    if (libro == nullptr || hoja == nullptr || tabla == nullptr) {
        statusBar()->showMessage("Selecciona un rango con al menos dos filas.");
        return;
    }
    Rango rango = rangoSeleccionado(tabla);
    if (rango.cantidadFilas() < 2) {
        statusBar()->showMessage("Selecciona al menos dos filas para ordenar.");
        return;
    }
    int clave = tabla->currentColumn();
    if (clave < rango.columna1 || clave > rango.columna2)
        clave = rango.columna1;
    if (!Ordenador::ordenarRango(libro, hoja, rango, clave, false))
        statusBar()->showMessage("No se pudo ordenar ese rango.");
    else
        statusBar()->showMessage("Ordenado de mayor a menor por la columna " + Coordenadas::indiceAColumna(clave) + ".");
}

void VentanaPrincipal::alBuscarReemplazar()
{
    if (libro == nullptr || tabla == nullptr) {
        statusBar()->showMessage("Crea un libro antes de buscar.");
        return;
    }

    QDialog dialogo(this);
    dialogo.setWindowTitle("Buscar y reemplazar");
    QFormLayout* forma = new QFormLayout(&dialogo);
    QLineEdit* buscar = new QLineEdit(&dialogo);
    QLineEdit* reemplazo = new QLineEdit(&dialogo);
    QCheckBox* mayusculas = new QCheckBox("Distinguir mayúsculas", &dialogo);
    QCheckBox* completa = new QCheckBox("Celda completa", &dialogo);
    forma->addRow("Buscar:", buscar);
    forma->addRow("Reemplazar con:", reemplazo);
    forma->addRow(mayusculas);
    forma->addRow(completa);

    QPushButton* botonBuscar = new QPushButton("Buscar siguiente", &dialogo);
    QPushButton* botonUno = new QPushButton("Reemplazar", &dialogo);
    QPushButton* botonTodo = new QPushButton("Reemplazar todo", &dialogo);
    QDialogButtonBox* caja = new QDialogButtonBox(QDialogButtonBox::Close, &dialogo);
    forma->addRow(botonBuscar);
    forma->addRow(botonUno);
    forma->addRow(botonTodo);
    forma->addRow(caja);
    connect(caja, &QDialogButtonBox::rejected, &dialogo, &QDialog::reject);

    BuscadorReemplazo buscador;
    connect(botonBuscar, &QPushButton::clicked, this, [this, &dialogo, &buscador, buscar, mayusculas, completa]() {
        HojaCalculo* hoja = hojaDeTabla(tabla);
        if (hoja == nullptr || buscar->text().isEmpty())
            return;
        buscador.configurar(buscar->text(), mayusculas->isChecked(), completa->isChecked());
        int fila = tabla->currentRow();
        int columna = tabla->currentColumn();
        if (!buscador.buscarSiguiente(hoja, fila, columna)) {
            statusBar()->showMessage("No hay coincidencias.");
            return;
        }
        tabla->setCurrentCell(fila, columna);
        tabla->scrollToItem(tabla->item(fila, columna));
        statusBar()->showMessage("Encontrado en " + Coordenadas::textoCelda(fila, columna));
        Q_UNUSED(dialogo);
    });
    connect(botonUno, &QPushButton::clicked, this, [this, &buscador, buscar, reemplazo, mayusculas, completa]() {
        HojaCalculo* hoja = hojaDeTabla(tabla);
        if (hoja == nullptr)
            return;
        buscador.configurar(buscar->text(), mayusculas->isChecked(), completa->isChecked());
        const int fila = tabla->currentRow();
        const int columna = tabla->currentColumn();
        if (buscador.reemplazarEnCelda(libro, hoja, fila, columna, reemplazo->text()))
            statusBar()->showMessage("Reemplazado en " + Coordenadas::textoCelda(fila, columna));
        else
            statusBar()->showMessage("La celda activa no coincide.");
    });
    connect(botonTodo, &QPushButton::clicked, this, [this, &buscador, buscar, reemplazo, mayusculas, completa]() {
        HojaCalculo* hoja = hojaDeTabla(tabla);
        if (hoja == nullptr)
            return;
        buscador.configurar(buscar->text(), mayusculas->isChecked(), completa->isChecked());
        const int cambios = buscador.reemplazarTodo(libro, hoja, reemplazo->text());
        statusBar()->showMessage(QString("Reemplazos: %1").arg(cambios));
    });

    dialogo.exec();
}

void VentanaPrincipal::asegurarPanelGraficos()
{
    if (panelGraficos != nullptr)
        return;

    grafico = new GraficoEstadistico(this);
    grafico->setMinimumSize(340, 280);
    panelGraficos = new QDockWidget("Gráfico", this);
    panelGraficos->setObjectName("panelGraficos");
    panelGraficos->setWidget(grafico);
    panelGraficos->setAllowedAreas(Qt::RightDockWidgetArea | Qt::BottomDockWidgetArea);
    addDockWidget(Qt::RightDockWidgetArea, panelGraficos);
    panelGraficos->setMinimumWidth(360);
}

void VentanaPrincipal::mostrarGrafico(int tipoPastel)
{
    HojaCalculo* hoja = (tabla != nullptr) ? hojaDeTabla(tabla) : nullptr;
    if (libro == nullptr || hoja == nullptr || tabla == nullptr) {
        statusBar()->showMessage("Crea un libro y escribe números antes de graficar.");
        return;
    }

    Rango rango = rangoSeleccionado(tabla);
    if (rango.cantidadCeldas() == 1 && celdaConDato(hoja, rango.fila1, rango.columna1))
        rango = bloqueContiguo(hoja, rango.fila1, rango.columna1);

    asegurarPanelGraficos();
    const TipoGrafico tipo = (tipoPastel == 1) ? TipoGrafico::Pastel : TipoGrafico::Barras;
    const QString titulo = (tipoPastel == 1 ? QString("Pastel · ") : QString("Barras · "))
                           + hoja->nombre() + " · " + Coordenadas::textoRango(rango);
    if (!grafico->establecerRango(hoja, rango, tipo, titulo)) {
        QMessageBox::information(
            this, "Gráficos",
            "Ese rango no tiene números para graficar.\n"
            "Selecciona una columna de valores, o una columna de nombres y otra de números.");
        return;
    }
    panelGraficos->show();
    panelGraficos->raise();
    statusBar()->showMessage("Gráfico actualizado con " + Coordenadas::textoRango(rango));
}

void VentanaPrincipal::alGraficarBarras()
{
    mostrarGrafico(0);
}

void VentanaPrincipal::alGraficarPastel()
{
    mostrarGrafico(1);
}

void VentanaPrincipal::alGuardarGrafico()
{
    if (grafico == nullptr) {
        statusBar()->showMessage("Primero genera un gráfico.");
        return;
    }
    QString ruta = pedirArchivo(this, true, "Guardar gráfico", "PNG (*.png);;JPEG (*.jpg)", "grafico.png");
    if (ruta.isEmpty())
        return;
    if (!ruta.endsWith(".png", Qt::CaseInsensitive) &&
        !ruta.endsWith(".jpg", Qt::CaseInsensitive) &&
        !ruta.endsWith(".jpeg", Qt::CaseInsensitive))
        ruta += ".png";
    if (grafico->guardarImagen(ruta))
        statusBar()->showMessage("Gráfico guardado en " + ruta);
    else
        QMessageBox::warning(this, "Gráficos", "No se pudo guardar la imagen.");
}
