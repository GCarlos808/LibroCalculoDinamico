#include "CintaFormato.h"

#include <QAction>
#include <QButtonGroup>
#include <QColorDialog>
#include <QConicalGradient>
#include <QFont>
#include <QHBoxLayout>
#include <QIcon>
#include <QMenu>
#include <QPainter>
#include <QPixmap>
#include <QToolButton>
#include <QVBoxLayout>
#include <QWidget>
#include <QWidget>
#include <QSizePolicy>

// ---------------------------------------------------------------------------
//  Iconos dibujados por codigo (32x32)
// ---------------------------------------------------------------------------
namespace {

const QColor TINTA("#e8e8e8");   // color de los trazos sobre fondo oscuro

QPixmap lienzo()
{
    QPixmap pm(32, 32);
    pm.fill(Qt::transparent);
    return pm;
}

// "N" y "K" grandes, como en la maqueta del profesor.
QIcon iconoLetra(const QString& letra, bool negrita, bool cursiva)
{
    QPixmap pm = lienzo();
    QPainter p(&pm);
    p.setRenderHint(QPainter::TextAntialiasing);

    QFont fuente;
    fuente.setPixelSize(24);
    fuente.setBold(negrita);
    fuente.setItalic(cursiva);

    p.setFont(fuente);
    p.setPen(TINTA);
    p.drawText(pm.rect(), Qt::AlignCenter, letra);
    return QIcon(pm);
}

// Cuatro lineas alineadas a la izquierda / centro / derecha.
QIcon iconoAlineacion(Alineacion alineacion)
{
    QPixmap pm = lienzo();
    QPainter p(&pm);
    p.setPen(QPen(TINTA, 2));

    const int anchos[4] = { 22, 14, 22, 10 };

    for (int i = 0; i < 4; i++) {
        const int y = 7 + i * 6;
        const int w = anchos[i];
        int x = 5;

        if (alineacion == Alineacion::Centro)
            x = (32 - w) / 2;
        else if (alineacion == Alineacion::Derecha)
            x = 27 - w;

        p.drawLine(x, y, x + w, y);
    }
    return QIcon(pm);
}

// Cubeta de pintura con la barra del color elegido debajo (boton "Relleno").
QIcon iconoRelleno(const QColor& barra)
{
    QPixmap pm = lienzo();
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);

    p.save();
    p.translate(15, 13);
    p.rotate(-30);
    p.setPen(QPen(TINTA, 2));
    p.setBrush(QColor("#555555"));
    p.drawRoundedRect(QRectF(-8, -7, 16, 13), 2, 2);
    p.restore();

    p.setPen(Qt::NoPen);
    p.setBrush(TINTA);
    p.drawEllipse(QPointF(26, 17), 2.5, 2.5);   // gota

    p.setBrush(barra);
    p.drawRect(QRect(5, 26, 22, 5));
    return QIcon(pm);
}

// Anillo de colores con el color de texto actual al centro (boton "Color texto").
QIcon iconoPaleta(const QColor& centro)
{
    QPixmap pm = lienzo();
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);

    QConicalGradient degradado(16, 16, 0);
    degradado.setColorAt(0.00, QColor("#ff3b30"));
    degradado.setColorAt(0.17, QColor("#ffcc00"));
    degradado.setColorAt(0.33, QColor("#34c759"));
    degradado.setColorAt(0.50, QColor("#00c7be"));
    degradado.setColorAt(0.67, QColor("#007aff"));
    degradado.setColorAt(0.83, QColor("#af52de"));
    degradado.setColorAt(1.00, QColor("#ff3b30"));

    p.setPen(Qt::NoPen);
    p.setBrush(degradado);
    p.drawEllipse(QRectF(3, 3, 26, 26));

    p.setBrush(centro);
    p.drawEllipse(QRectF(10, 10, 12, 12));
    return QIcon(pm);
}

} // namespace

// ---------------------------------------------------------------------------

CintaFormato::CintaFormato(QWidget* parent)
    : QToolBar("Formato", parent),
    btnNegrita(nullptr), btnCursiva(nullptr),
    btnIzquierda(nullptr), btnCentro(nullptr), btnDerecha(nullptr),
    btnRelleno(nullptr), btnColorTexto(nullptr),
    btnMoneda(nullptr), btnPorcentaje(nullptr), btnDecimales(nullptr),
    grupoAlineacion(nullptr),
    colorRelleno("#ffeb3b"),   // amarillo, como en la maqueta
    colorTexto("#e53935")
{
    setObjectName("cintaFormato");
    setMovable(false);
    setFloatable(false);
    setIconSize(QSize(28, 28));

    // Espacio expansible para centrar los botones.
    QWidget* espacioIzquierdo = new QWidget(this);
    espacioIzquierdo->setSizePolicy(
        QSizePolicy::Expanding,
        QSizePolicy::Preferred
        );

    addWidget(espacioIzquierdo);

    // ---- Negrita / Cursiva (se quedan presionadas) ----
    btnNegrita = crearBoton("Negrita", iconoLetra("N", true, false), "Negrita (aplica a toda la seleccion)", true);
    btnCursiva = crearBoton("Cursiva", iconoLetra("K", false, true), "Cursiva (aplica a toda la seleccion)", true);

    connect(btnNegrita, &QToolButton::clicked, this, [this](bool activa) { emit negritaCambiada(activa); });
    connect(btnCursiva, &QToolButton::clicked, this, [this](bool activa) { emit cursivaCambiada(activa); });

    addSeparator();

    // ---- Alineacion: siempre hay una marcada ----
    btnIzquierda = crearBoton("Izquierda", iconoAlineacion(Alineacion::Izquierda), "Alinear a la izquierda", true);
    btnCentro    = crearBoton("Centro",    iconoAlineacion(Alineacion::Centro),    "Centrar", true);
    btnDerecha   = crearBoton("Derecha",   iconoAlineacion(Alineacion::Derecha),   "Alinear a la derecha", true);

    grupoAlineacion = new QButtonGroup(this);
    grupoAlineacion->setExclusive(true);
    grupoAlineacion->addButton(btnIzquierda);
    grupoAlineacion->addButton(btnCentro);
    grupoAlineacion->addButton(btnDerecha);
    btnIzquierda->setChecked(true);

    connect(btnIzquierda, &QToolButton::clicked, this, [this]() { emit alineacionElegida(Alineacion::Izquierda); });
    connect(btnCentro,    &QToolButton::clicked, this, [this]() { emit alineacionElegida(Alineacion::Centro); });
    connect(btnDerecha,   &QToolButton::clicked, this, [this]() { emit alineacionElegida(Alineacion::Derecha); });

    addSeparator();

    // ---- Colores ----
    btnRelleno = crearBoton("Relleno", iconoRelleno(colorRelleno), "Color de relleno de la celda", false);
    connect(btnRelleno, &QToolButton::clicked, this, [this]() {
        const QColor elegido = QColorDialog::getColor(colorRelleno, this, "Color de relleno");
        if (!elegido.isValid())
            return;
        colorRelleno = elegido;
        btnRelleno->setIcon(iconoRelleno(colorRelleno));
        emit colorFondoElegido(elegido.rgb() & 0xFFFFFFu);
    });

    btnColorTexto = crearBoton("Color texto", iconoPaleta(colorTexto), "Color del texto", false);
    connect(btnColorTexto, &QToolButton::clicked, this, [this]() {
        const QColor elegido = QColorDialog::getColor(colorTexto, this, "Color del texto");
        if (!elegido.isValid())
            return;
        colorTexto = elegido;
        btnColorTexto->setIcon(iconoPaleta(colorTexto));
        emit colorTextoElegido(elegido.rgb() & 0xFFFFFFu);
    });

    addSeparator();

    // ---- Formato numerico: tres botones apilados (Moneda / Porcentaje / Decimales) ----
    QWidget* pila = new QWidget(this);
    QVBoxLayout* columna = new QVBoxLayout(pila);
    columna->setContentsMargins(0, 0, 0, 0);
    columna->setSpacing(1);

    btnMoneda     = crearBotonFormato("Moneda L.",     "Formato moneda (L 1,234.50)");
    btnPorcentaje = crearBotonFormato("Porcentaje %",  "Formato porcentaje (0.25 -> 25%)");
    btnDecimales  = crearBotonFormato("Decimales",     "Numero con decimales fijos");

    columna->addWidget(btnMoneda);
    columna->addWidget(btnPorcentaje);
    columna->addWidget(btnDecimales);
    addWidget(pila);

    // El boton "Decimales" tiene una flechita con mas opciones.
    QMenu* menuDecimales = new QMenu(btnDecimales);
    QAction* masDec = menuDecimales->addAction("Aumentar decimales (+.0)");
    QAction* menosDec = menuDecimales->addAction("Disminuir decimales (-.0)");
    menuDecimales->addSeparator();
    QAction* general = menuDecimales->addAction("Formato General");
    btnDecimales->setMenu(menuDecimales);
    btnDecimales->setPopupMode(QToolButton::MenuButtonPopup);

    connect(masDec,    &QAction::triggered, this, [this]() { emit decimalesCambiados(+1); });
    connect(menosDec,  &QAction::triggered, this, [this]() { emit decimalesCambiados(-1); });
    connect(general,   &QAction::triggered, this, [this]() {
        btnMoneda->setChecked(false);
        btnPorcentaje->setChecked(false);
        btnDecimales->setChecked(false);
        emit formatoElegido(FormatoNumerico::General);
    });

    connect(btnMoneda,     &QToolButton::clicked, this, [this]() { elegirFormato(btnMoneda,     FormatoNumerico::Moneda); });
    connect(btnPorcentaje, &QToolButton::clicked, this, [this]() { elegirFormato(btnPorcentaje, FormatoNumerico::Porcentaje); });
    connect(btnDecimales,  &QToolButton::clicked, this, [this]() { elegirFormato(btnDecimales,  FormatoNumerico::Decimales); });

    // Espacio expansible derecho para mantener los botones centrados.
    QWidget* espacioDerecho = new QWidget(this);
    espacioDerecho->setSizePolicy(
        QSizePolicy::Expanding,
        QSizePolicy::Preferred
        );

    addWidget(espacioDerecho);
}

QToolButton* CintaFormato::crearBoton(const QString& texto, const QIcon& icono,
                                      const QString& ayuda, bool marcable)
{
    QToolButton* boton = new QToolButton(this);
    boton->setText(texto);
    boton->setIcon(icono);
    boton->setToolTip(ayuda);
    boton->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);   // icono arriba, texto abajo
    boton->setIconSize(QSize(28, 28));
    boton->setCheckable(marcable);
    boton->setAutoRaise(true);
    boton->setMinimumWidth(58);
    addWidget(boton);
    return boton;
}

QToolButton* CintaFormato::crearBotonFormato(const QString& texto, const QString& ayuda)
{
    QToolButton* boton = new QToolButton();
    boton->setObjectName("botonFormato");
    boton->setText(texto);
    boton->setToolTip(ayuda);
    boton->setToolButtonStyle(Qt::ToolButtonTextOnly);
    boton->setCheckable(true);
    boton->setAutoRaise(true);
    boton->setMinimumWidth(112);
    return boton;
}

// Solo UN formato numerico a la vez; volver a pulsar el activo regresa a General.
void CintaFormato::elegirFormato(QToolButton* elegido, FormatoNumerico formato)
{
    QToolButton* todos[3] = { btnMoneda, btnPorcentaje, btnDecimales };

    for (int i = 0; i < 3; i++) {
        if (todos[i] != elegido)
            todos[i]->setChecked(false);
    }

    if (elegido->isChecked())
        emit formatoElegido(formato);
    else
        emit formatoElegido(FormatoNumerico::General);
}

void CintaFormato::mostrarEstilo(const EstiloCelda& estilo)
{
    btnNegrita->setChecked(estilo.negrita);
    btnCursiva->setChecked(estilo.cursiva);

    btnIzquierda->setChecked(estilo.alineacion == Alineacion::Izquierda);
    btnCentro->setChecked(estilo.alineacion == Alineacion::Centro);
    btnDerecha->setChecked(estilo.alineacion == Alineacion::Derecha);

    btnMoneda->setChecked(estilo.formato == FormatoNumerico::Moneda);
    btnPorcentaje->setChecked(estilo.formato == FormatoNumerico::Porcentaje);
    btnDecimales->setChecked(estilo.formato == FormatoNumerico::Decimales);
}
