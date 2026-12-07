#ifndef CINTAFORMATO_H
#define CINTAFORMATO_H

//  CintaFormato.h - Cinta de herramientas superior (estilo Excel).
//
//  NO conoce el motor ni el libro: solo dibuja los botones y emite senales.
//  La ventana principal decide que hacer con ellas (ver USO.md).
//  Los iconos se dibujan con QPainter: no hacen falta archivos de imagen.

#include <QToolBar>
#include <QColor>
#include "Tipos.h"      // EstiloCelda, Alineacion, FormatoNumerico

class QToolButton;
class QButtonGroup;

class CintaFormato : public QToolBar {
    Q_OBJECT
public:
    explicit CintaFormato(QWidget* parent = nullptr);

    // Marca los botones segun el estilo de la celda activa (llamar al cambiar de celda).
    void mostrarEstilo(const EstiloCelda& estilo);

signals:
    void negritaCambiada(bool activa);
    void cursivaCambiada(bool activa);
    void alineacionElegida(Alineacion alineacion);
    void colorTextoElegido(unsigned int rgb);   // 0xRRGGBB
    void colorFondoElegido(unsigned int rgb);   // 0xRRGGBB
    void formatoElegido(FormatoNumerico formato);
    void decimalesCambiados(int delta);         // +1 / -1

private:
    QToolButton* crearBoton(const QString& texto, const QIcon& icono,
                            const QString& ayuda, bool marcable);
    QToolButton* crearBotonFormato(const QString& texto, const QString& ayuda);
    void elegirFormato(QToolButton* elegido, FormatoNumerico formato);

    QToolButton* btnNegrita;
    QToolButton* btnCursiva;
    QToolButton* btnIzquierda;
    QToolButton* btnCentro;
    QToolButton* btnDerecha;
    QToolButton* btnRelleno;
    QToolButton* btnColorTexto;
    QToolButton* btnMoneda;
    QToolButton* btnPorcentaje;
    QToolButton* btnDecimales;
    QButtonGroup* grupoAlineacion;

    QColor colorRelleno;
    QColor colorTexto;
};

#endif // CINTAFORMATO_H
