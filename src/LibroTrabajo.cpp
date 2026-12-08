#include "LibroTrabajo.h"

#include "HojaCalculo.h"
#include "Celda.h"
#include "EvaluadorFormulas.h"
#include "PilaHistorial.h"
#include "ColaRecalculo.h"

LibroTrabajo::LibroTrabajo(QObject* parent)
    : QObject(parent),
    cabeza(nullptr),
    cola_(nullptr),
    nodoActivo(nullptr),
    numHojas(0),
    siguienteIdHoja(1),
    motor(new EvaluadorFormulas()),
    pilas(new PilaHistorial()),
    colaRecalculo(new ColaRecalculo()),
    grupoAbierto(false),
    idGrupoActual(0)
{
    // Todo libro comienza con una hoja vacia.
    agregarHoja("Hoja 1");
}

LibroTrabajo::~LibroTrabajo()
{
    liberarHojas();

    delete motor;
    delete pilas;
    delete colaRecalculo;
}

// LIBERAR MEMORIA DE LAS HOJAS

void LibroTrabajo::liberarHojas()
{
    NodoHoja* actual = cabeza;

    while (actual != nullptr) {
        NodoHoja* siguiente = actual->siguiente;

        delete actual->hoja;
        delete actual;

        actual = siguiente;
    }

    cabeza = nullptr;
    cola_ = nullptr;
    nodoActivo = nullptr;
    numHojas = 0;
}

// AGREGAR UNA HOJA

HojaCalculo* LibroTrabajo::agregarHoja(const QString& nombre)
{
    QString nombreFinal = nombre.trimmed();

    if (nombreFinal.isEmpty()) {
        nombreFinal = "Hoja " + QString::number(numHojas + 1);
    }

    // Evitar nombres repetidos.
    QString base = nombreFinal;
    int consecutivo = 2;

    while (buscarHoja(nombreFinal) != nullptr) {
        nombreFinal = base + " (" +
                      QString::number(consecutivo) + ")";
        consecutivo++;
    }

    HojaCalculo* hoja = new HojaCalculo(nombreFinal);

    hoja->establecerId(siguienteIdHoja++);

    NodoHoja* nuevo = new NodoHoja(hoja);

    if (cabeza == nullptr) {
        cabeza = nuevo;
        cola_ = nuevo;
        nodoActivo = nuevo;
    } else {
        nuevo->anterior = cola_;
        cola_->siguiente = nuevo;
        cola_ = nuevo;
    }

    numHojas++;

    emit hojasCambiaron();
    emit hojaActivaCambio(nodoActivo->hoja);

    return hoja;
}

// ELIMINAR UNA HOJA

bool LibroTrabajo::eliminarHoja(HojaCalculo* hoja)
{
    // Nunca permitir que el libro quede sin hojas.
    if (hoja == nullptr || numHojas <= 1) {
        return false;
    }

    NodoHoja* actual = cabeza;

    while (actual != nullptr && actual->hoja != hoja) {
        actual = actual->siguiente;
    }

    if (actual == nullptr) {
        return false;
    }

    NodoHoja* nuevaActiva = nullptr;

    if (actual->anterior != nullptr) {
        actual->anterior->siguiente = actual->siguiente;
    } else {
        cabeza = actual->siguiente;
    }

    if (actual->siguiente != nullptr) {
        actual->siguiente->anterior = actual->anterior;
    } else {
        cola_ = actual->anterior;
    }

    if (nodoActivo == actual) {
        if (actual->siguiente != nullptr) {
            nuevaActiva = actual->siguiente;
        } else {
            nuevaActiva = actual->anterior;
        }
    }

    delete actual->hoja;
    delete actual;

    numHojas--;

    if (nuevaActiva != nullptr) {
        nodoActivo = nuevaActiva;
    }

    reconstruirDependencias();

    emit hojasCambiaron();
    emit hojaActivaCambio(hojaActiva());

    return true;
}

// RENOMBRAR UNA HOJA

bool LibroTrabajo::renombrarHoja(
    HojaCalculo* hoja,
    const QString& nuevoNombre)
{
    if (hoja == nullptr || nuevoNombre.trimmed().isEmpty()) {
        return false;
    }

    HojaCalculo* existente = buscarHoja(nuevoNombre);

    if (existente != nullptr && existente != hoja) {
        return false;
    }

    bool pertenece = false;

    for (NodoHoja* actual = cabeza;
         actual != nullptr;
         actual = actual->siguiente) {

        if (actual->hoja == hoja) {
            pertenece = true;
            break;
        }
    }

    if (!pertenece) {
        return false;
    }

    // Las formulas que mencionan esta hoja por nombre se reescriben con el nombre nuevo.
    const int formulasReescritas =
        motor->ajustarReferenciasPorRenombre(this, hoja, nuevoNombre.trimmed());

    hoja->establecerNombre(nuevoNombre.trimmed());

    if (formulasReescritas > 0) {
        recalcularTodo();
    }

    emit hojasCambiaron();

    return true;
}

// BUSCAR UNA HOJA POR NOMBRE

HojaCalculo* LibroTrabajo::buscarHoja(
    const QString& nombre) const
{
    NodoHoja* actual = cabeza;

    while (actual != nullptr) {

        if (actual->hoja->nombre().compare(
                nombre.trimmed(),
                Qt::CaseInsensitive) == 0) {

            return actual->hoja;
        }

        actual = actual->siguiente;
    }

    return nullptr;
}

// BUSCAR UNA HOJA POR IDENTIFICADOR

HojaCalculo* LibroTrabajo::buscarPorId(int id) const
{
    NodoHoja* actual = cabeza;

    while (actual != nullptr) {

        if (actual->hoja->id() == id) {
            return actual->hoja;
        }

        actual = actual->siguiente;
    }

    return nullptr;
}

// OBTENER HOJA POR POSICION

HojaCalculo* LibroTrabajo::hojaEnPosicion(int indice) const
{
    if (indice < 0 || indice >= numHojas) {
        return nullptr;
    }

    NodoHoja* actual = cabeza;

    for (int i = 0; i < indice; i++) {
        actual = actual->siguiente;
    }

    return actual->hoja;
}

// CANTIDAD DE HOJAS

int LibroTrabajo::cantidadHojas() const
{
    return numHojas;
}

// PRIMER NODO DE LA LISTA

const NodoHoja* LibroTrabajo::primerNodo() const
{
    return cabeza;
}

// OBTENER HOJA ACTIVA

HojaCalculo* LibroTrabajo::hojaActiva() const
{
    if (nodoActivo == nullptr) {
        return nullptr;
    }

    return nodoActivo->hoja;
}

// CAMBIAR HOJA ACTIVA

void LibroTrabajo::establecerHojaActiva(HojaCalculo* hoja)
{
    NodoHoja* actual = cabeza;

    while (actual != nullptr) {

        if (actual->hoja == hoja) {
            nodoActivo = actual;

            emit hojaActivaCambio(hoja);
            return;
        }

        actual = actual->siguiente;
    }
}

// SIGUIENTE HOJA

HojaCalculo* LibroTrabajo::hojaSiguiente() const
{
    if (nodoActivo == nullptr) {
        return nullptr;
    }

    NodoHoja* siguiente = nodoActivo->siguiente;

    if (siguiente == nullptr) {
        siguiente = cabeza;
    }

    return siguiente->hoja;
}

// HOJA ANTERIOR

HojaCalculo* LibroTrabajo::hojaAnterior() const
{
    if (nodoActivo == nullptr) {
        return nullptr;
    }

    NodoHoja* anterior = nodoActivo->anterior;

    if (anterior == nullptr) {
        anterior = cola_;
    }

    return anterior->hoja;
}

// MODIFICAR CONTENIDO DE UNA CELDA

void LibroTrabajo::establecerContenidoCelda(
    HojaCalculo* hoja,
    int fila,
    int columna,
    const QString& texto,
    bool registrarEnHistorial)
{
    if (hoja == nullptr ||
        !hoja->coordenadaValida(fila, columna)) {
        return;
    }

    Celda* celda = hoja->celda(fila, columna);

    if (celda == nullptr) {
        return;
    }

    QString anterior = celda->contenidoCrudo();

    if (anterior == texto) {
        return;
    }

    // Registrar la modificacion para poder deshacerla.
    if (registrarEnHistorial) {

        NodoAccion* accion = new NodoAccion();

        accion->tipo = TipoAccion::Contenido;
        accion->idHoja = hoja->id();
        accion->fila = fila;
        accion->columna = columna;

        accion->contenidoAnterior = anterior;
        accion->contenidoNuevo = texto;

        accion->descripcion = "Editar contenido";

        anotarEnHistorial(accion);
    }

    // Guardar el contenido original de la celda.
    // Si comienza con '=', Celda la clasifica automaticamente como formula.
    celda->establecerContenido(texto);

    // Dentro de un grupo (pegar, ordenar, reemplazar) se acumulan los
    // cambios y se recalcula una sola vez al cerrarlo.
    if (!grupoAbierto) {
        reconstruirDependencias();
        colaRecalculo->vaciar();
        if (celda->tipo() == TipoContenido::Formula)
            colaRecalculo->encolar(hoja, fila, columna);
        encolarDependientes(hoja, fila, columna);
        procesarColaRecalculo();
    }

    emit celdaActualizada(hoja, fila, columna);
}

// APLICAR FORMATO A UNA CELDA

void LibroTrabajo::aplicarEstilo(
    HojaCalculo* hoja,
    int fila,
    int columna,
    const EstiloCelda& estilo,
    bool registrarEnHistorial)
{
    if (hoja == nullptr ||
        !hoja->coordenadaValida(fila, columna)) {
        return;
    }

    Celda* celda = hoja->celda(fila, columna);

    if (celda == nullptr) {
        return;
    }

    if (registrarEnHistorial) {

        NodoAccion* accion = new NodoAccion();

        accion->tipo = TipoAccion::Formato;
        accion->idHoja = hoja->id();
        accion->fila = fila;
        accion->columna = columna;

        accion->estiloAnterior = celda->estilo();
        accion->estiloNuevo = estilo;

        accion->descripcion = "Cambiar formato";

        anotarEnHistorial(accion);
    }

    celda->estilo() = estilo;

    emit celdaActualizada(hoja, fila, columna);
}

// INICIAR GRUPO DE ACCIONES

void LibroTrabajo::anotarEnHistorial(NodoAccion* accion)
{
    if (accion == nullptr)
        return;

    if (grupoAbierto) {
        accion->idGrupo = idGrupoActual;
        if (!descripcionGrupo.isEmpty())
            accion->descripcion = descripcionGrupo;
    }

    pilas->registrar(accion);
}

void LibroTrabajo::aplicarAccion(const NodoAccion* accion, bool usarValorNuevo)
{
    if (accion == nullptr)
        return;

    HojaCalculo* hoja = buscarPorId(accion->idHoja);
    if (hoja == nullptr || !hoja->coordenadaValida(accion->fila, accion->columna))
        return;

    Celda* celda = hoja->celda(accion->fila, accion->columna);
    if (celda == nullptr)
        return;

    if (accion->tipo == TipoAccion::Contenido) {
        celda->establecerContenido(usarValorNuevo ? accion->contenidoNuevo
                                                  : accion->contenidoAnterior);
    } else {
        celda->estilo() = usarValorNuevo ? accion->estiloNuevo
                                         : accion->estiloAnterior;
    }

    emit celdaActualizada(hoja, accion->fila, accion->columna);
}

void LibroTrabajo::iniciarGrupoAcciones(const QString& descripcion)
{
    if (grupoAbierto)
        finalizarGrupoAcciones();

    grupoAbierto = true;
    idGrupoActual = pilas->nuevoIdGrupo();
    descripcionGrupo = descripcion;
}

void LibroTrabajo::finalizarGrupoAcciones()
{
    if (!grupoAbierto)
        return;

    grupoAbierto = false;
    idGrupoActual = 0;
    descripcionGrupo.clear();

    reconstruirDependencias();
    recalcularTodo();
}

// DESHACER. Si el tope pertenece a un grupo, se revierten juntas
// todas las acciones de ese grupo (un solo Ctrl+Z).

bool LibroTrabajo::deshacer()
{
    const NodoAccion* tope = pilas->topeDeshacer();
    if (tope == nullptr)
        return false;

    const int grupo = tope->idGrupo;
    bool aplicado = false;

    do {
        NodoAccion* accion = pilas->deshacer();
        if (accion == nullptr)
            break;
        aplicarAccion(accion, false);
        aplicado = true;
        if (grupo == 0)
            break;
    } while (pilas->topeDeshacer() != nullptr &&
             pilas->topeDeshacer()->idGrupo == grupo);

    if (aplicado) {
        reconstruirDependencias();
        recalcularTodo();
    }
    return aplicado;
}

// REHACER

bool LibroTrabajo::rehacer()
{
    const NodoAccion* tope = pilas->topeRehacer();
    if (tope == nullptr)
        return false;

    const int grupo = tope->idGrupo;
    bool aplicado = false;

    do {
        NodoAccion* accion = pilas->rehacer();
        if (accion == nullptr)
            break;
        aplicarAccion(accion, true);
        aplicado = true;
        if (grupo == 0)
            break;
    } while (pilas->topeRehacer() != nullptr &&
             pilas->topeRehacer()->idGrupo == grupo);

    if (aplicado) {
        reconstruirDependencias();
        recalcularTodo();
    }
    return aplicado;
}

// INSERTAR FILA

bool LibroTrabajo::insertarFila(
    HojaCalculo* hoja,
    int antesDe)
{
    if (hoja == nullptr) {
        return false;
    }

    if (!hoja->insertarFila(antesDe)) {
        return false;
    }

    motor->ajustarReferenciasPorEstructura(this, hoja, true,  antesDe, +1);   // las formulas siguen apuntando a lo mismo

    reconstruirDependencias();

    emit estructuraCambiada(hoja);

    recalcularTodo();

    return true;
}

// ELIMINAR FILA

bool LibroTrabajo::eliminarFila(
    HojaCalculo* hoja,
    int fila)
{
    if (hoja == nullptr) {
        return false;
    }

    if (!hoja->eliminarFila(fila)) {
        return false;
    }

    motor->ajustarReferenciasPorEstructura(this, hoja, true,  fila,   -1);   // las formulas siguen apuntando a lo mismo

    reconstruirDependencias();

    emit estructuraCambiada(hoja);

    recalcularTodo();

    return true;
}

// INSERTAR COLUMNA

bool LibroTrabajo::insertarColumna(
    HojaCalculo* hoja,
    int antesDe)
{
    if (hoja == nullptr) {
        return false;
    }

    if (!hoja->insertarColumna(antesDe)) {
        return false;
    }

    motor->ajustarReferenciasPorEstructura(this, hoja, false, antesDe, +1);   // las formulas siguen apuntando a lo mismo

    reconstruirDependencias();

    emit estructuraCambiada(hoja);

    recalcularTodo();

    return true;
}

// ELIMINAR COLUMNA

bool LibroTrabajo::eliminarColumna(
    HojaCalculo* hoja,
    int columna)
{
    if (hoja == nullptr) {
        return false;
    }

    if (!hoja->eliminarColumna(columna)) {
        return false;
    }

    motor->ajustarReferenciasPorEstructura(this, hoja, false, columna, -1);   // las formulas siguen apuntando a lo mismo

    reconstruirDependencias();

    emit estructuraCambiada(hoja);

    recalcularTodo();

    return true;
}

// RECONSTRUIR DEPENDENCIAS

void LibroTrabajo::reconstruirDependencias()
{
    // Primero eliminar las dependencias anteriores.
    NodoHoja* nodo = cabeza;

    while (nodo != nullptr) {

        HojaCalculo* hoja = nodo->hoja;

        for (int f = 0; f < hoja->filas(); f++) {

            for (int c = 0; c < hoja->columnas(); c++) {

                Celda* celda = hoja->celda(f, c);

                if (celda != nullptr) {
                    celda->limpiarDependientes();
                }
            }
        }

        nodo = nodo->siguiente;
    }

    // Volver a registrar las referencias de las formulas.
    nodo = cabeza;

    while (nodo != nullptr) {

        HojaCalculo* hoja = nodo->hoja;

        for (int f = 0; f < hoja->filas(); f++) {

            for (int c = 0; c < hoja->columnas(); c++) {

                Celda* celda = hoja->celda(f, c);

                if (celda == nullptr ||
                    celda->tipo() != TipoContenido::Formula) {
                    continue;
                }

                NodoRef* referencias =
                    motor->extraerReferencias(
                        celda->contenidoCrudo(),
                        hoja,
                        this);

                NodoRef* ref = referencias;

                while (ref != nullptr) {

                    if (ref->hoja != nullptr &&
                        ref->hoja->coordenadaValida(
                            ref->fila,
                            ref->columna)) {

                        Celda* origen = ref->hoja->celda(
                            ref->fila,
                            ref->columna);

                        if (origen != nullptr) {
                            origen->agregarDependiente(
                                hoja, f, c);
                        }
                    }

                    ref = ref->siguiente;
                }

                EvaluadorFormulas::liberarListaRefs(
                    referencias);
            }
        }

        nodo = nodo->siguiente;
    }
}

// RECALCULAR TODAS LAS FORMULAS

void LibroTrabajo::encolarDependientes(HojaCalculo* hoja, int fila, int columna)
{
    if (hoja == nullptr)
        return;

    const Celda* celda = hoja->celda(fila, columna);
    if (celda == nullptr)
        return;

    for (const NodoRef* dep = celda->dependientes(); dep != nullptr; dep = dep->siguiente)
        colaRecalculo->encolar(dep->hoja, dep->fila, dep->columna);
}

void LibroTrabajo::evaluarFormulaEnCola(HojaCalculo* hoja, int fila, int columna)
{
    if (hoja == nullptr)
        return;

    Celda* celda = hoja->celda(fila, columna);
    if (celda == nullptr || celda->tipo() != TipoContenido::Formula)
        return;

    const QString antes = celda->textoMostrado();

    if (motor->creaReferenciaCircular(celda->contenidoCrudo(), hoja, fila, columna, this)) {
        celda->establecerError(CodigoError::Ref);
    } else {
        ResultadoEvaluacion resultado = motor->evaluar(celda->contenidoCrudo(), hoja, this);
        if (resultado.error != CodigoError::Ninguno)
            celda->establecerError(resultado.error);
        else if (resultado.esTexto)
            celda->establecerResultadoTexto(resultado.texto);
        else
            celda->establecerResultadoNumero(resultado.numero);
    }

    if (celda->textoMostrado() == antes)
        return;

    emit celdaActualizada(hoja, fila, columna);
    encolarDependientes(hoja, fila, columna);
}

void LibroTrabajo::procesarColaRecalculo()
{
    // Tope: una cadena muy larga o una referencia circular que el detector
    // no alcanzo a cortar no puede crecer sin limite.
    const int limite = 50000;
    int pasos = 0;

    while (!colaRecalculo->vacia() && pasos < limite) {
        HojaCalculo* hoja = nullptr;
        int fila = 0;
        int columna = 0;
        if (!colaRecalculo->desencolar(hoja, fila, columna))
            break;
        evaluarFormulaEnCola(hoja, fila, columna);
        ++pasos;
    }

    while (!colaRecalculo->vacia()) {
        HojaCalculo* hoja = nullptr;
        int fila = 0;
        int columna = 0;
        if (!colaRecalculo->desencolar(hoja, fila, columna))
            break;
        if (hoja == nullptr)
            continue;
        Celda* celda = hoja->celda(fila, columna);
        if (celda != nullptr && celda->tipo() == TipoContenido::Formula) {
            celda->establecerError(CodigoError::Ref);
            emit celdaActualizada(hoja, fila, columna);
        }
    }
}

void LibroTrabajo::recalcularTodo()
{
    // Todas las formulas entran a la cola. Al evaluar una, si su resultado
    // cambia, sus dependientes se encolan al final (aunque ya se hayan
    // calculado con un valor viejo). Asi A1 =B1 se actualiza despues de B1
    // aunque B1 este mas abajo.
    colaRecalculo->vaciar();

    for (NodoHoja* nodo = cabeza; nodo != nullptr; nodo = nodo->siguiente) {
        HojaCalculo* hoja = nodo->hoja;
        for (int f = 0; f < hoja->filas(); ++f) {
            for (int c = 0; c < hoja->columnas(); ++c) {
                const Celda* celda = hoja->celda(f, c);
                if (celda != nullptr && celda->tipo() == TipoContenido::Formula)
                    colaRecalculo->encolar(hoja, f, c);
            }
        }
    }

    procesarColaRecalculo();
}

// REINICIAR LIBRO

void LibroTrabajo::reiniciar()
{
    liberarHojas();

    grupoAbierto = false;
    idGrupoActual = 0;
    descripcionGrupo.clear();
    pilas->limpiar();
    colaRecalculo->vaciar();

    siguienteIdHoja = 1;

    agregarHoja("Hoja 1");
}

// OBTENER EVALUADOR

EvaluadorFormulas* LibroTrabajo::evaluador() const
{
    return motor;
}

// OBTENER HISTORIAL

PilaHistorial* LibroTrabajo::historial() const
{
    return pilas;
}

// OBTENER COLA DE RECALCULO

ColaRecalculo* LibroTrabajo::cola() const
{
    return colaRecalculo;
}
