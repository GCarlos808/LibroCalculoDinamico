// =====================================================================
//  VentanaPrincipalArchivos.cpp
//  Parte de VentanaPrincipal que corresponde a la Persona 5:
//  abrir/guardar .xls3, importar/exportar CSV, ordenar, buscar y
//  reemplazar, y graficos. Vive en un archivo aparte para no chocar
//  con los cambios de la Persona 4 en VentanaPrincipal.cpp.
// =====================================================================

#include "VentanaPrincipal.h"

#include "ArchivoCSV.h"
#include "Celda.h"
#include "Coordenadas.h"
#include "DialogoBuscarReemplazar.h"
#include "GraficoEstadistico.h"
#include "HojaCalculo.h"
#include "LibroTrabajo.h"
#include "Ordenador.h"
#include "Serializador.h"

#include <QDockWidget>
#include <QFileDialog>
#include <QFileInfo>
#include <QInputDialog>
#include <QMessageBox>
#include <QPushButton>
#include <QStatusBar>
#include <QTabWidget>
#include <QTableWidget>
#include <QVBoxLayout>

namespace {

const QString TITULO_VENTANA = QStringLiteral("Libro de Cálculo Dinámico");
const QString MSG_SIN_LIBRO  = QStringLiteral("Crea un libro primero (Archivo → Nuevo libro).");

QString conExtension(const QString& ruta, const QString& extension)
{
    return QFileInfo(ruta).suffix().isEmpty() ? ruta + QLatin1Char('.') + extension : ruta;
}

bool hojaTieneContenido(const HojaCalculo* hoja)
{
    for (int f = 0; f < hoja->filas(); ++f)
        for (int c = 0; c < hoja->columnas(); ++c)
            if (!hoja->celda(f, c)->contenidoCrudo().isEmpty())
                return true;
    return false;
}

} // namespace

// ---------------------------------------------------------------------
//  Abrir / guardar .xls3
// ---------------------------------------------------------------------
void VentanaPrincipal::alAbrirXls3()
{
    const QString ruta = QFileDialog::getOpenFileName(
        this, QStringLiteral("Abrir libro"), rutaActual,
        QStringLiteral("Libro de cálculo (*.xls3);;Todos los archivos (*)"));
    if (ruta.isEmpty()) return;
    abrirArchivo(ruta);
}

bool VentanaPrincipal::abrirArchivo(const QString& ruta)
{
    if (libro == nullptr)
        crearLibroVisual();                      // crea el LibroTrabajo y su conexion con la vista

    Serializador serializador;

    // La vista se reconstruye completa al terminar: mientras se carga, el libro
    // no avisa celda por celda (las tablas viejas tienen otro tamano).
    libro->blockSignals(true);
    const bool ok = serializador.cargar(ruta, libro);
    libro->blockSignals(false);

    if (!ok) {
        QMessageBox::warning(this, QStringLiteral("No se pudo abrir el libro"), serializador.ultimoError());
        statusBar()->showMessage(QStringLiteral("No se pudo abrir: ") + serializador.ultimoError());
        return false;                            // el libro anterior queda intacto
    }

    construirVistaDelLibro();

    int indiceActiva = 0, i = 0;                 // vuelve a la pestana que estaba activa al guardar
    for (const NodoHoja* n = libro->primerNodo(); n != nullptr; n = n->siguiente, ++i)
        if (n->hoja == libro->hojaActiva()) { indiceActiva = i; break; }
    pestanas->setCurrentIndex(indiceActiva);

    rutaActual = ruta;
    setWindowTitle(TITULO_VENTANA + QStringLiteral(" - ") + QFileInfo(ruta).fileName());
    statusBar()->showMessage(QStringLiteral("Libro abierto: ") + ruta);
    return true;
}

void VentanaPrincipal::alGuardarXls3()
{
    if (libro == nullptr) {
        statusBar()->showMessage(MSG_SIN_LIBRO);
        return;
    }
    if (rutaActual.isEmpty()) {
        alGuardarComo();
        return;
    }
    guardarEn(rutaActual);
}

void VentanaPrincipal::alGuardarComo()
{
    if (libro == nullptr) {
        statusBar()->showMessage(MSG_SIN_LIBRO);
        return;
    }
    const QString elegida = QFileDialog::getSaveFileName(
        this, QStringLiteral("Guardar libro"),
        rutaActual.isEmpty() ? QStringLiteral("libro.xls3") : rutaActual,
        QStringLiteral("Libro de cálculo (*.xls3)"));
    if (elegida.isEmpty()) return;
    guardarEn(conExtension(elegida, QStringLiteral("xls3")));
}

bool VentanaPrincipal::guardarEn(const QString& ruta)
{
    if (libro == nullptr) return false;

    Serializador serializador;
    if (!serializador.guardar(ruta, libro)) {
        QMessageBox::warning(this, QStringLiteral("No se pudo guardar el libro"), serializador.ultimoError());
        statusBar()->showMessage(QStringLiteral("No se pudo guardar: ") + serializador.ultimoError());
        return false;
    }

    rutaActual = ruta;
    setWindowTitle(TITULO_VENTANA + QStringLiteral(" - ") + QFileInfo(ruta).fileName());
    statusBar()->showMessage(QStringLiteral("Libro guardado en ") + ruta);
    return true;
}

// ---------------------------------------------------------------------
//  CSV
// ---------------------------------------------------------------------
void VentanaPrincipal::alImportarCSV()
{
    HojaCalculo* hoja = (libro != nullptr) ? hojaDeTabla(tabla) : nullptr;
    if (hoja == nullptr) {
        statusBar()->showMessage(MSG_SIN_LIBRO);
        return;
    }

    if (hojaTieneContenido(hoja)) {
        const QMessageBox::StandardButton respuesta = QMessageBox::question(
            this, QStringLiteral("Importar CSV"),
            QStringLiteral("Importar REEMPLAZA el contenido de la hoja «%1».\n"
                           "Esta acción no se puede deshacer y borra el historial de Deshacer.\n\n"
                           "¿Deseas continuar?").arg(hoja->nombre()),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
        if (respuesta != QMessageBox::Yes) return;
    }

    const QString ruta = QFileDialog::getOpenFileName(
        this, QStringLiteral("Importar CSV"), QString(),
        QStringLiteral("CSV (*.csv);;Todos los archivos (*)"));
    if (ruta.isEmpty()) return;
    importarCSVDesde(ruta, 0);                   // 0 = detectar el separador
}

bool VentanaPrincipal::importarCSVDesde(const QString& ruta, char separador)
{
    HojaCalculo* hoja = (libro != nullptr) ? hojaDeTabla(tabla) : nullptr;
    if (hoja == nullptr) return false;

    const int pestanaActual = pestanas->currentIndex();
    ArchivoCSV csv;

    libro->blockSignals(true);                   // la vista se reconstruye al terminar
    const bool ok = csv.importar(ruta, libro, hoja, separador);
    libro->blockSignals(false);

    if (!ok) {
        QMessageBox::warning(this, QStringLiteral("No se pudo importar el CSV"), csv.ultimoError());
        statusBar()->showMessage(QStringLiteral("No se pudo importar: ") + csv.ultimoError());
        return false;
    }

    construirVistaDelLibro();
    pestanas->setCurrentIndex(pestanaActual);

    if (!csv.ultimoAviso().isEmpty())
        QMessageBox::information(this, QStringLiteral("Importar CSV"), csv.ultimoAviso());
    statusBar()->showMessage(QStringLiteral("CSV importado en la hoja «%1»: %2")
                                 .arg(hoja->nombre()).arg(ruta));
    return true;
}

void VentanaPrincipal::alExportarCSV()
{
    HojaCalculo* hoja = (libro != nullptr) ? hojaDeTabla(tabla) : nullptr;
    if (hoja == nullptr) {
        statusBar()->showMessage(MSG_SIN_LIBRO);
        return;
    }

    const QString elegida = QFileDialog::getSaveFileName(
        this, QStringLiteral("Exportar CSV"),
        hoja->nombre() + QStringLiteral(".csv"), QStringLiteral("CSV (*.csv)"));
    if (elegida.isEmpty()) return;

    QStringList opciones;
    opciones << QStringLiteral("Punto y coma ( ; )  –  Excel en español")
             << QStringLiteral("Coma ( , )  –  Excel en inglés");
    bool aceptado = false;
    const QString opcion = QInputDialog::getItem(
        this, QStringLiteral("Exportar CSV"), QStringLiteral("Separador de campos:"),
        opciones, 0, false, &aceptado);
    if (!aceptado) return;

    exportarCSVA(conExtension(elegida, QStringLiteral("csv")), opcion == opciones.at(0) ? ';' : ',');
}

bool VentanaPrincipal::exportarCSVA(const QString& ruta, char separador)
{
    HojaCalculo* hoja = (libro != nullptr) ? hojaDeTabla(tabla) : nullptr;
    if (hoja == nullptr) return false;

    ArchivoCSV csv;
    if (!csv.exportar(ruta, hoja, separador)) {
        QMessageBox::warning(this, QStringLiteral("No se pudo exportar el CSV"), csv.ultimoError());
        statusBar()->showMessage(QStringLiteral("No se pudo exportar: ") + csv.ultimoError());
        return false;
    }
    statusBar()->showMessage(QStringLiteral("Hoja «%1» exportada a %2").arg(hoja->nombre()).arg(ruta));
    return true;
}

// ---------------------------------------------------------------------
//  Seleccion de la cuadricula
// ---------------------------------------------------------------------
// Rectangulo seleccionado con el raton. Falso si no hay tabla o si la seleccion
// no es un rectangulo continuo. Sin seleccion explicita, usa la celda activa.
bool VentanaPrincipal::rangoSeleccionado(Rango& rango, bool& unaSolaCelda) const
{
    unaSolaCelda = false;
    if (tabla == nullptr || tabla->selectionModel() == nullptr) return false;

    int minF = tabla->rowCount(), maxF = -1;
    int minC = tabla->columnCount(), maxC = -1;
    int cuenta = 0;

    for (int f = 0; f < tabla->rowCount(); ++f)
        for (int c = 0; c < tabla->columnCount(); ++c)
            if (tabla->selectionModel()->isSelected(tabla->model()->index(f, c))) {
                ++cuenta;
                if (f < minF) minF = f;
                if (f > maxF) maxF = f;
                if (c < minC) minC = c;
                if (c > maxC) maxC = c;
            }

    if (cuenta == 0) {                           // sin seleccion: la celda activa
        const int f = tabla->currentRow(), c = tabla->currentColumn();
        if (f < 0 || c < 0) return false;
        rango = Rango(f, c, f, c);
        unaSolaCelda = true;
        return true;
    }
    if (cuenta != (maxF - minF + 1) * (maxC - minC + 1))
        return false;                            // seleccion discontinua

    rango = Rango(minF, minC, maxF, maxC);
    unaSolaCelda = (cuenta == 1);
    return true;
}

// ---------------------------------------------------------------------
//  Ordenar
// ---------------------------------------------------------------------
void VentanaPrincipal::alOrdenarAscendente()  { ordenarSeleccion(true); }
void VentanaPrincipal::alOrdenarDescendente() { ordenarSeleccion(false); }

bool VentanaPrincipal::ordenarSeleccion(bool ascendente)
{
    HojaCalculo* hoja = (libro != nullptr) ? hojaDeTabla(tabla) : nullptr;
    if (hoja == nullptr) {
        statusBar()->showMessage(MSG_SIN_LIBRO);
        return false;
    }

    Rango rango;
    bool unaCelda = false;
    if (!rangoSeleccionado(rango, unaCelda)) {
        QMessageBox::information(this, QStringLiteral("Ordenar"),
            QStringLiteral("Selecciona un rango rectangular de celdas para ordenar."));
        return false;
    }

    int columnaClave = tabla->currentColumn();
    if (unaCelda) {                              // una sola celda: se ordena toda el area con datos
        int ultimaFila = -1, ultimaColumna = -1;
        for (int f = 0; f < hoja->filas(); ++f)
            for (int c = 0; c < hoja->columnas(); ++c)
                if (!hoja->celda(f, c)->contenidoCrudo().isEmpty()) {
                    if (f > ultimaFila) ultimaFila = f;
                    if (c > ultimaColumna) ultimaColumna = c;
                }
        if (ultimaFila < 1) {
            QMessageBox::information(this, QStringLiteral("Ordenar"),
                QStringLiteral("No hay suficientes datos para ordenar."));
            return false;
        }
        rango = Rango(0, 0, ultimaFila, ultimaColumna);
    }
    if (columnaClave < rango.columna1 || columnaClave > rango.columna2)
        columnaClave = rango.columna1;

    if (!Ordenador::ordenarRango(libro, hoja, rango, columnaClave, ascendente)) {
        statusBar()->showMessage(QStringLiteral("No se pudo ordenar el rango."));
        return false;
    }

    statusBar()->showMessage(QStringLiteral("Rango %1 ordenado %2 por la columna %3")
        .arg(Coordenadas::textoRango(rango))
        .arg(ascendente ? QStringLiteral("de menor a mayor (A→Z)") : QStringLiteral("de mayor a menor (Z→A)"))
        .arg(Coordenadas::indiceAColumna(columnaClave)));
    return true;
}

// ---------------------------------------------------------------------
//  Buscar y reemplazar
// ---------------------------------------------------------------------
void VentanaPrincipal::alBuscarReemplazar()
{
    if (libro == nullptr || tabla == nullptr) {
        statusBar()->showMessage(MSG_SIN_LIBRO);
        return;
    }

    DialogoBuscarReemplazar* dialogo =
        findChild<DialogoBuscarReemplazar*>(QStringLiteral("dialogoBuscarReemplazar"));
    if (dialogo == nullptr) {
        dialogo = new DialogoBuscarReemplazar(libro, this);
        connect(dialogo, &DialogoBuscarReemplazar::celdaEncontrada, this,
                [this](int fila, int columna) {
                    if (tabla != nullptr) {
                        tabla->setCurrentCell(fila, columna);
                        tabla->scrollToItem(tabla->item(fila, columna));
                    }
                });
    }
    dialogo->establecerPosicion(tabla->currentRow(), tabla->currentColumn());
    dialogo->show();
    dialogo->raise();
    dialogo->activateWindow();
}

// ---------------------------------------------------------------------
//  Graficos (Qt Charts)
// ---------------------------------------------------------------------
void VentanaPrincipal::alGraficarBarras() { graficar(false); }
void VentanaPrincipal::alGraficarPastel() { graficar(true); }

void VentanaPrincipal::graficar(bool pastel)
{
    HojaCalculo* hoja = (libro != nullptr) ? hojaDeTabla(tabla) : nullptr;
    if (hoja == nullptr) {
        statusBar()->showMessage(MSG_SIN_LIBRO);
        return;
    }

    Rango rango;
    bool unaCelda = false;
    if (!rangoSeleccionado(rango, unaCelda) || unaCelda) {
        QMessageBox::information(this, QStringLiteral("Gráficos"),
            QStringLiteral("Selecciona con el ratón el rango que quieres graficar.\n\n"
                           "• Una columna: se grafican sus valores.\n"
                           "• Dos o más columnas: la primera son las etiquetas y la segunda los valores."));
        return;
    }

    if (panelGraficos == nullptr) {              // se crea la primera vez que se pide un grafico
        panelGraficos = new QDockWidget(QStringLiteral("Gráfico"), this);
        panelGraficos->setObjectName(QStringLiteral("panelGraficos"));

        QWidget* contenido = new QWidget(panelGraficos);
        QVBoxLayout* diseno = new QVBoxLayout(contenido);
        grafico = new GraficoEstadistico(contenido);
        QPushButton* guardarImagen = new QPushButton(QStringLiteral("Guardar imagen..."), contenido);
        diseno->addWidget(grafico, 1);
        diseno->addWidget(guardarImagen);
        panelGraficos->setWidget(contenido);
        panelGraficos->setMinimumWidth(360);
        addDockWidget(Qt::RightDockWidgetArea, panelGraficos);

        connect(guardarImagen, &QPushButton::clicked, this, [this]() {
            const QString ruta = QFileDialog::getSaveFileName(
                this, QStringLiteral("Guardar gráfico"), QStringLiteral("grafico.png"),
                QStringLiteral("Imagen PNG (*.png);;Imagen JPG (*.jpg)"));
            if (ruta.isEmpty()) return;
            if (!grafico->guardarImagen(conExtension(ruta, QStringLiteral("png"))))
                QMessageBox::warning(this, QStringLiteral("Gráficos"),
                                     QStringLiteral("No se pudo guardar la imagen."));
        });
    }

    const QString titulo = QStringLiteral("%1: %2 (%3)")
        .arg(pastel ? QStringLiteral("Pastel") : QStringLiteral("Barras"))
        .arg(Coordenadas::textoRango(rango)).arg(hoja->nombre());

    if (!grafico->establecerRango(hoja, rango, pastel ? TipoGrafico::Pastel : TipoGrafico::Barras, titulo)) {
        QMessageBox::information(this, QStringLiteral("Gráficos"),
            QStringLiteral("El rango seleccionado no tiene valores numéricos para graficar."));
        return;
    }
    panelGraficos->show();
    statusBar()->showMessage(titulo);
}

void VentanaPrincipal::limpiarGrafico()
{
    if (grafico != nullptr) grafico->limpiar();
}
