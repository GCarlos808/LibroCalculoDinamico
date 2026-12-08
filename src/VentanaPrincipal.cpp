#include "VentanaPrincipal.h"

#include <QAction>
#include <QBrush>
#include <QColor>
#include <QFont>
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
#include <QScrollBar>
#include <QTimer>
#include <QPointer>
#include <functional>
#include <algorithm>

#include "Celda.h"
#include "Coordenadas.h"
#include "HojaCalculo.h"
#include "LibroTrabajo.h"

namespace {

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

} // namespace


VentanaPrincipal::VentanaPrincipal(QWidget* parent)
    : QMainWindow(parent),
    libro(nullptr),
    tabla(nullptr),
    pestanas(nullptr),
    barraFormulas(nullptr),
    indicadorCelda(nullptr),
    cinta(nullptr),
    panelGraficos(nullptr),
    grafico(nullptr)
{
    setWindowTitle("Libro de Cálculo Dinámico");
    resize(1100, 700);
    setMinimumSize(800, 500);

    crearMenuPrincipal();
    crearCinta();
    aplicarEstilo();

    QLabel* portada = new QLabel(
        "Libro de Cálculo Dinámico\n\n"
        "Selecciona Archivo -> Nuevo libro para comenzar",
        this);

    portada->setAlignment(Qt::AlignCenter);

    setCentralWidget(portada);

    statusBar()->showMessage("Listo");
}


VentanaPrincipal::~VentanaPrincipal()
{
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

    QAction* buscar = edicion->addAction("&Buscar y reemplazar...");
    buscar->setShortcut(QKeySequence::Find);
    buscar->setStatusTip("Busca y reemplaza texto en la hoja activa");
    connect(buscar, &QAction::triggered, this, &VentanaPrincipal::alBuscarReemplazar);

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

    QMenu* hoja = menuBar()->addMenu("&Hoja");
    QAction* nuevaHoja = hoja->addAction("&Nueva hoja");
    nuevaHoja->setStatusTip("Agrega una pestaña al libro");
    connect(nuevaHoja, &QAction::triggered, this, &VentanaPrincipal::alAgregarHoja);

    QAction* masFilas = hoja->addAction("Agregar &filas (+50)");
    masFilas->setShortcut(QKeySequence("Ctrl+Shift+Down"));
    masFilas->setStatusTip("Agrega 50 filas al final de la hoja (tambien crece sola al llegar al final)");
    connect(masFilas, &QAction::triggered, this, &VentanaPrincipal::alAgregarFilas);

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

    if (cinta != nullptr)
        cinta->mostrarEstilo(hoja->celda(fila, columna)->estilo());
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


void VentanaPrincipal::alActualizarBarraEstado() {}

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

    item->setText(celda->textoMostrado());

    // ---- Estilo de la celda: los botones de la cinta guardan el estilo en el modelo
    // (Celda::estilo()) y aqui se DIBUJA en la cuadricula. ----
    const EstiloCelda& estilo = celda->estilo();

    // Negrita y cursiva: siempre parte de la fuente de la tabla, asi al desactivarlas vuelve a la normal.
    QFont fuente = tablaHoja->font();
    fuente.setBold(estilo.negrita);
    fuente.setItalic(estilo.cursiva);
    item->setFont(fuente);

    // Colores. 0x000000 (texto) y 0xFFFFFF (fondo) son los valores por defecto = "automatico":
    // en ese caso se deja el color del tema oscuro en vez de pintar negro sobre blanco.
    if (estilo.colorTexto != 0x000000u)
        item->setForeground(QBrush(QColor::fromRgb(estilo.colorTexto & 0xFFFFFFu)));
    else
        item->setData(Qt::ForegroundRole, QVariant());

    if (estilo.colorFondo != 0xFFFFFFu)
        item->setBackground(QBrush(QColor::fromRgb(estilo.colorFondo & 0xFFFFFFu)));
    else
        item->setData(Qt::BackgroundRole, QVariant());

    // Alineacion. Centro y Derecha se respetan siempre. "Izquierda" es el valor por defecto
    // = automatico, como en Excel: los numeros a la derecha y el texto a la izquierda.
    Qt::Alignment horizontal;
    if (estilo.alineacion == Alineacion::Centro)
        horizontal = Qt::AlignHCenter;
    else if (estilo.alineacion == Alineacion::Derecha)
        horizontal = Qt::AlignRight;
    else
        horizontal = celda->esNumerica() ? Qt::AlignRight : Qt::AlignLeft;

    item->setTextAlignment(horizontal | Qt::AlignVCenter);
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
    QTableWidget* nueva = new QTableWidget(hoja->filas(), hoja->columnas());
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
    // La hoja crece sola: al llegar a la ultima fila (con el teclado) o al final
    // del scroll (con el raton) se agregan 50 filas, hasta Config::MAX_FILAS.
    // Se hace en el siguiente ciclo de eventos para no tocar la tabla en pleno
    // manejo de la senal que la movio.
    QPointer<QTableWidget> guardia(nueva);
    auto pedirExtension = [this, guardia]() {
        QTimer::singleShot(0, this, [this, guardia]() {
            if (!guardia.isNull())
                extenderFilas(guardia.data(), 50);
        });
    };

    connect(nueva, &QTableWidget::currentCellChanged,
            this, [this, nueva, pedirExtension](int fila, int, int, int) {
                alSeleccionarCelda();
                if (fila >= 0 && fila >= nueva->rowCount() - 1)
                    pedirExtension();
            });

    connect(nueva->verticalScrollBar(), &QScrollBar::valueChanged,
            this, [nueva, pedirExtension](int valor) {
                if (valor > 0 && valor >= nueva->verticalScrollBar()->maximum())
                    pedirExtension();
            });

    return nueva;
}

// Agrega filas vacias AL FINAL de la hoja (no desplaza nada, asi que las formulas
// y el historial siguen valiendo) y hace crecer la cuadricula. Se detiene en
// Config::MAX_FILAS.
void VentanaPrincipal::extenderFilas(QTableWidget* tablaHoja, int cantidad)
{
    HojaCalculo* hoja = hojaDeTabla(tablaHoja);
    if (libro == nullptr || hoja == nullptr || cantidad <= 0)
        return;

    const int antes = hoja->filas();
    const int disponibles = Config::MAX_FILAS - antes;

    if (disponibles <= 0) {
        statusBar()->showMessage(
            QString("Limite alcanzado: %1 filas por hoja.").arg(Config::MAX_FILAS));
        return;
    }

    const int pedidas = std::min(cantidad, disponibles);
    int agregadas = 0;
    while (agregadas < pedidas && hoja->insertarFila(hoja->filas()))
        ++agregadas;

    if (agregadas == 0)
        return;

    // La matriz nueva no conserva las listas de dependientes: se rearman una vez.
    libro->reconstruirDependencias();

    {
        const QSignalBlocker bloqueo(tablaHoja);
        tablaHoja->setRowCount(hoja->filas());
    }

    for (int f = antes; f < hoja->filas(); ++f)
        for (int c = 0; c < hoja->columnas(); ++c)
            refrescarCelda(tablaHoja, hoja, f, c);

    statusBar()->showMessage(QString("Hoja ampliada: %1 filas.").arg(hoja->filas()));
}

void VentanaPrincipal::alAgregarFilas()
{
    if (libro == nullptr || tabla == nullptr) {
        statusBar()->showMessage("Crea un libro primero (Archivo -> Nuevo libro).");
        return;
    }
    extenderFilas(tabla, 50);
}

void VentanaPrincipal::crearLibroVisual()
{
    // El modelo (LibroTrabajo) se crea una sola vez; "Nuevo libro" lo reinicia.
    if (libro == nullptr) {
        libro = new LibroTrabajo(this);

        // Cada vez que el motor recalcula una celda, la cuadricula la repinta.
        connect(libro, &LibroTrabajo::celdaActualizada,
                this, [this](HojaCalculo* hoja, int fila, int columna) {
                    refrescarCelda(tablaDeHoja(hoja), hoja, fila, columna);
                });
    } else {
        libro->reiniciar();
    }

    construirVistaDelLibro();
}

// Arma la vista (barra de formulas + pestanas) con el LibroTrabajo ACTUAL, sin
// reiniciarlo. Sirve tanto para "Nuevo libro" como para abrir un archivo o
// importar un CSV.
void VentanaPrincipal::construirVistaDelLibro()
{
    // Widget principal del libro.
    QWidget* contenedor = new QWidget(this);
    QVBoxLayout* layout = new QVBoxLayout(contenedor);

    // Barra de formulas.
    QHBoxLayout* barra = new QHBoxLayout();

    indicadorCelda = new QLabel("A1", contenedor);

    barraFormulas = new QLineEdit(contenedor);
    barraFormulas->setPlaceholderText("Escribe un valor o formula...");

    barra->addWidget(indicadorCelda);
    barra->addWidget(barraFormulas);
    layout->addLayout(barra);

    // Pestanas: una por hoja del libro.
    pestanas = new QTabWidget(contenedor);
    layout->addWidget(pestanas);

    for (const NodoHoja* nodo = libro->primerNodo(); nodo != nullptr; nodo = nodo->siguiente)
        pestanas->addTab(crearTablaDeHoja(nodo->hoja), nodo->hoja->nombre());

    tabla = qobject_cast<QTableWidget*>(pestanas->currentWidget());

    connect(pestanas, &QTabWidget::currentChanged,
            this, &VentanaPrincipal::alCambiarPestana);
    connect(barraFormulas, &QLineEdit::returnPressed,
            this, &VentanaPrincipal::alConfirmarBarraFormulas);

    // Reemplaza la portada (o el libro anterior); Qt libera el widget viejo.
    setCentralWidget(contenedor);

    limpiarGrafico();   // un grafico viejo ya no corresponde a este libro
}


void VentanaPrincipal::crearCinta()
{
    cinta = new CintaFormato(this);

    addToolBar(Qt::TopToolBarArea, cinta);

    // NEGRITA
    connect(cinta, &CintaFormato::negritaCambiada,
            this, [this](bool activa) {
                aplicarASeleccion([activa](EstiloCelda& e) {
                    e.negrita = activa;
                });
            });

    // CURSIVA
    connect(cinta, &CintaFormato::cursivaCambiada,
            this, [this](bool activa) {
                aplicarASeleccion([activa](EstiloCelda& e) {
                    e.cursiva = activa;
                });
            });

    // ALINEACIÓN
    connect(cinta, &CintaFormato::alineacionElegida,
            this, [this](Alineacion alineacion) {
                aplicarASeleccion([alineacion](EstiloCelda& e) {
                    e.alineacion = alineacion;
                });
            });

    // COLOR DE FONDO
    connect(cinta, &CintaFormato::colorFondoElegido,
            this, [this](unsigned int color) {
                aplicarASeleccion([color](EstiloCelda& e) {
                    e.colorFondo = color;
                });
            });

    // COLOR DEL TEXTO
    connect(cinta, &CintaFormato::colorTextoElegido,
            this, [this](unsigned int color) {
                aplicarASeleccion([color](EstiloCelda& e) {
                    e.colorTexto = color;
                });
            });

    // FORMATO NUMÉRICO
    connect(cinta, &CintaFormato::formatoElegido,
            this, [this](FormatoNumerico formato) {
                aplicarASeleccion([formato](EstiloCelda& e) {
                    e.formato = formato;
                });
            });

    // AUMENTAR Y DISMINUIR DECIMALES
    connect(cinta, &CintaFormato::decimalesCambiados,
            this, [this](int cambio) {
                aplicarASeleccion([cambio](EstiloCelda& e) {
                    e.decimales += cambio;

                    if (e.decimales < 0)
                        e.decimales = 0;

                    if (e.decimales > 10)
                        e.decimales = 10;

                    e.formato = FormatoNumerico::Decimales;
                });
            });
}


// Aplica el cambio a TODAS las celdas seleccionadas (un solo Ctrl+Z).

void VentanaPrincipal::aplicarASeleccion(
    const std::function<void(EstiloCelda&)>& cambio)
{
    if (libro == nullptr || tabla == nullptr)
        return;

    HojaCalculo* hoja = hojaDeTabla(tabla);

    if (hoja == nullptr)
        return;

    QList<QTableWidgetSelectionRange> rangos = tabla->selectedRanges();

    if (rangos.isEmpty())
        return;

    libro->iniciarGrupoAcciones("Formato");

    for (const QTableWidgetSelectionRange& seleccion : rangos) {

        for (int f = seleccion.topRow();
             f <= seleccion.bottomRow(); f++) {

            for (int c = seleccion.leftColumn();
                 c <= seleccion.rightColumn(); c++) {

                Celda* celda = hoja->celda(f, c);

                if (celda == nullptr)
                    continue;

                EstiloCelda estilo = celda->estilo();

                cambio(estilo);

                libro->aplicarEstilo(hoja, f, c, estilo);
            }
        }
    }

    libro->finalizarGrupoAcciones();

    alSeleccionarCelda();
}
