#include <QApplication>
#include <QColor>
#include <QPalette>
#include <QFont>
#include <QStyleFactory>

#include "VentanaPrincipal.h"

// Paleta FIJA: la aplicacion se ve igual con el tema claro u oscuro de Windows.
// Todo es gris oscuro excepto las celdas (Base/Text = blanco/negro).
static void aplicarPaletaFija(QApplication& app)
{
    const QColor gris("#2a2f2c");
    const QColor grisBoton("#3a403c");
    const QColor texto("#e8e6e3");
    const QColor apagado("#7d827f");

    QPalette paleta(grisBoton);                      // calcula los tonos claros/oscuros a partir del boton

    paleta.setColor(QPalette::Window, gris);
    paleta.setColor(QPalette::WindowText, texto);
    paleta.setColor(QPalette::Base, Qt::white);          // celdas y editores de celda: BLANCOS
    paleta.setColor(QPalette::AlternateBase, QColor("#f3f3f3"));
    paleta.setColor(QPalette::Text, Qt::black);
    paleta.setColor(QPalette::Button, grisBoton);
    paleta.setColor(QPalette::ButtonText, texto);
    paleta.setColor(QPalette::BrightText, Qt::white);
    paleta.setColor(QPalette::Highlight, QColor("#217346"));
    paleta.setColor(QPalette::HighlightedText, Qt::white);
    paleta.setColor(QPalette::ToolTipBase, QColor("#f5f5f5"));
    paleta.setColor(QPalette::ToolTipText, QColor("#222222"));
    paleta.setColor(QPalette::PlaceholderText, QColor("#8a8f8c"));

    paleta.setColor(QPalette::Disabled, QPalette::WindowText, apagado);
    paleta.setColor(QPalette::Disabled, QPalette::ButtonText, apagado);
    paleta.setColor(QPalette::Disabled, QPalette::Text, apagado);

    app.setPalette(paleta);
}

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    QApplication::setStyle(QStyleFactory::create("Fusion"));
    aplicarPaletaFija(app);
    app.setFont(QFont("Segoe UI", 10));
    app.setApplicationName("Libro de Cálculo Dinámico");

    VentanaPrincipal ventana;
    ventana.show();
    return app.exec();
}
