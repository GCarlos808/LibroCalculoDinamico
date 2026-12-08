#include "TablaHoja.h"

#include <QKeyEvent>

TablaHoja::TablaHoja(QWidget* parent)
    : QTableWidget(parent)
{
}

void TablaHoja::keyPressEvent(QKeyEvent* evento)
{
    if (evento == nullptr) {
        QTableWidget::keyPressEvent(evento);
        return;
    }

    const bool control = (evento->modifiers() & Qt::ControlModifier) != 0;
    const int tecla = evento->key();

    if (control && tecla == Qt::Key_C) {
        emit solicitaCopiar();
        return;
    }
    if (control && tecla == Qt::Key_V) {
        emit solicitaPegar();
        return;
    }
    if (control && tecla == Qt::Key_Z) {
        emit solicitaDeshacer();
        return;
    }
    if (control && tecla == Qt::Key_Y) {
        emit solicitaRehacer();
        return;
    }
    if (control && tecla == Qt::Key_S) {
        emit solicitaGuardar();
        return;
    }
    if (tecla == Qt::Key_Delete && evento->modifiers() == Qt::NoModifier) {
        emit solicitaLimpiar();
        return;
    }

    QTableWidget::keyPressEvent(evento);
}
