#include "DialogoBuscarReemplazar.h"

#include "Coordenadas.h"
#include "HojaCalculo.h"
#include "LibroTrabajo.h"

#include <QCheckBox>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>

DialogoBuscarReemplazar::DialogoBuscarReemplazar(LibroTrabajo* libroTrabajo, QWidget* parent)
    : QDialog(parent), libro(libroTrabajo), filaActual(-1), columnaActual(-1)
{
    setWindowTitle(QStringLiteral("Buscar y reemplazar"));
    setObjectName(QStringLiteral("dialogoBuscarReemplazar"));
    setAttribute(Qt::WA_DeleteOnClose);
    setModal(false);

    campoBuscar          = new QLineEdit(this);
    campoReemplazar      = new QLineEdit(this);
    casillaMayusculas    = new QCheckBox(QStringLiteral("Distinguir mayúsculas y minúsculas"), this);
    casillaCeldaCompleta = new QCheckBox(QStringLiteral("Coincidir con toda la celda"), this);
    etiquetaEstado       = new QLabel(this);
    etiquetaEstado->setMinimumHeight(20);

    QGridLayout* campos = new QGridLayout();
    campos->addWidget(new QLabel(QStringLiteral("Buscar:"), this), 0, 0);
    campos->addWidget(campoBuscar, 0, 1);
    campos->addWidget(new QLabel(QStringLiteral("Reemplazar con:"), this), 1, 0);
    campos->addWidget(campoReemplazar, 1, 1);

    QPushButton* botonBuscar   = new QPushButton(QStringLiteral("&Buscar siguiente"), this);
    QPushButton* botonReemp    = new QPushButton(QStringLiteral("&Reemplazar"), this);
    QPushButton* botonTodo     = new QPushButton(QStringLiteral("Reemplazar &todo"), this);
    QPushButton* botonCerrar   = new QPushButton(QStringLiteral("&Cerrar"), this);
    botonBuscar->setDefault(true);

    QHBoxLayout* botones = new QHBoxLayout();
    botones->addWidget(botonBuscar);
    botones->addWidget(botonReemp);
    botones->addWidget(botonTodo);
    botones->addStretch();
    botones->addWidget(botonCerrar);

    QVBoxLayout* principal = new QVBoxLayout(this);
    principal->addLayout(campos);
    principal->addWidget(casillaMayusculas);
    principal->addWidget(casillaCeldaCompleta);
    principal->addLayout(botones);
    principal->addWidget(etiquetaEstado);

    connect(botonBuscar, &QPushButton::clicked, this, &DialogoBuscarReemplazar::alBuscarSiguiente);
    connect(campoBuscar, &QLineEdit::returnPressed, this, &DialogoBuscarReemplazar::alBuscarSiguiente);
    connect(botonReemp,  &QPushButton::clicked, this, &DialogoBuscarReemplazar::alReemplazar);
    connect(botonTodo,   &QPushButton::clicked, this, &DialogoBuscarReemplazar::alReemplazarTodo);
    connect(botonCerrar, &QPushButton::clicked, this, &QDialog::close);
    connect(campoBuscar, &QLineEdit::textChanged, this, &DialogoBuscarReemplazar::alCambiarTextoBuscado);
}

void DialogoBuscarReemplazar::establecerPosicion(int fila, int columna)
{
    filaActual = fila;
    columnaActual = columna;
}

void DialogoBuscarReemplazar::configurarBuscador()
{
    buscador.configurar(campoBuscar->text(),
                        casillaMayusculas->isChecked(),
                        casillaCeldaCompleta->isChecked());
}

void DialogoBuscarReemplazar::alCambiarTextoBuscado()
{
    etiquetaEstado->clear();
}

void DialogoBuscarReemplazar::alBuscarSiguiente()
{
    HojaCalculo* hoja = (libro != nullptr) ? libro->hojaActiva() : nullptr;
    if (hoja == nullptr) return;

    if (campoBuscar->text().isEmpty()) {
        etiquetaEstado->setText(QStringLiteral("Escribe el texto que quieres buscar."));
        return;
    }

    configurarBuscador();
    int fila = filaActual, columna = columnaActual;
    if (buscador.buscarSiguiente(hoja, fila, columna)) {
        filaActual = fila;
        columnaActual = columna;
        etiquetaEstado->setText(QStringLiteral("Encontrado en la celda %1.")
                                    .arg(Coordenadas::textoCelda(fila, columna)));
        emit celdaEncontrada(fila, columna);
    } else {
        etiquetaEstado->setText(QStringLiteral("No se encontró «%1».").arg(campoBuscar->text()));
    }
}

void DialogoBuscarReemplazar::alReemplazar()
{
    HojaCalculo* hoja = (libro != nullptr) ? libro->hojaActiva() : nullptr;
    if (hoja == nullptr) return;
    if (campoBuscar->text().isEmpty()) {
        etiquetaEstado->setText(QStringLiteral("Escribe el texto que quieres buscar."));
        return;
    }

    configurarBuscador();
    // Si la celda donde estamos coincide, se reemplaza y se pasa a la siguiente.
    if (hoja->coordenadaValida(filaActual, columnaActual) &&
        buscador.reemplazarEnCelda(libro, hoja, filaActual, columnaActual,
                                   campoReemplazar->text())) {
        const QString reemplazada = Coordenadas::textoCelda(filaActual, columnaActual);
        alBuscarSiguiente();
        etiquetaEstado->setText(QStringLiteral("Se reemplazó en %1. %2")
                                    .arg(reemplazada).arg(etiquetaEstado->text()));
    } else {
        alBuscarSiguiente();
    }
}

void DialogoBuscarReemplazar::alReemplazarTodo()
{
    HojaCalculo* hoja = (libro != nullptr) ? libro->hojaActiva() : nullptr;
    if (hoja == nullptr) return;
    if (campoBuscar->text().isEmpty()) {
        etiquetaEstado->setText(QStringLiteral("Escribe el texto que quieres buscar."));
        return;
    }

    configurarBuscador();
    const int cambiadas = buscador.reemplazarTodo(libro, hoja, campoReemplazar->text());
    etiquetaEstado->setText(cambiadas == 0
        ? QStringLiteral("No se encontró nada que reemplazar.")
        : QStringLiteral("Se reemplazaron %1 celda(s).").arg(cambiadas));
}
