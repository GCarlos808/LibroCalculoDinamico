#ifndef DIALOGOBUSCARREEMPLAZAR_H
#define DIALOGOBUSCARREEMPLAZAR_H

// =====================================================================
//  DialogoBuscarReemplazar.h - Cuadro NO modal de "Buscar y reemplazar".
//  Responsable: Persona 5 (Archivos y herramientas)
// =====================================================================

#include <QDialog>
#include "BuscadorReemplazo.h"

class QLineEdit;
class QCheckBox;
class QLabel;
class LibroTrabajo;

class DialogoBuscarReemplazar : public QDialog {
    Q_OBJECT
public:
    explicit DialogoBuscarReemplazar(LibroTrabajo* libro, QWidget* parent = nullptr);

    // Desde donde empieza a buscar (normalmente la celda activa de la cuadricula).
    void establecerPosicion(int fila, int columna);

signals:
    // La ventana principal selecciona esa celda en la cuadricula.
    void celdaEncontrada(int fila, int columna);

private slots:
    void alBuscarSiguiente();
    void alReemplazar();
    void alReemplazarTodo();
    void alCambiarTextoBuscado();

private:
    LibroTrabajo*     libro;
    BuscadorReemplazo buscador;
    int               filaActual;
    int               columnaActual;

    QLineEdit* campoBuscar;
    QLineEdit* campoReemplazar;
    QCheckBox* casillaMayusculas;
    QCheckBox* casillaCeldaCompleta;
    QLabel*    etiquetaEstado;

    void configurarBuscador();
};

#endif // DIALOGOBUSCARREEMPLAZAR_H
