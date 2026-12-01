#include "PilaHistorial.h"

PilaAcciones::PilaAcciones()
    : cima(nullptr), total(0) {}

PilaAcciones::~PilaAcciones() {
    vaciar();
}

void PilaAcciones::push(NodoAccion* nodo) {
    if (nodo == nullptr) {
        return;
    }
    nodo->siguiente = cima;
    cima = nodo;
    ++total;
}

NodoAccion* PilaAcciones::pop() {
    if (cima == nullptr) {
        return nullptr;
    }
    NodoAccion* extraido = cima;
    cima = cima->siguiente;
    extraido->siguiente = nullptr;
    --total;
    return extraido;
}

const NodoAccion* PilaAcciones::tope() const {
    return cima;
}

bool PilaAcciones::vacia() const {
    return cima == nullptr;
}

int PilaAcciones::cantidad() const {
    return total;
}

void PilaAcciones::vaciar() {
    while (cima != nullptr) {
        NodoAccion* temp = cima;
        cima = cima->siguiente;
        delete temp;
    }
    total = 0;
}

void PilaAcciones::eliminarMasAntigua() {
    if (cima == nullptr) {
        total = 0;
        return;
    }
    if (cima->siguiente == nullptr) {
        delete cima;
        cima = nullptr;
        total = 0;
        return;
    }

    NodoAccion* anterior = nullptr;
    NodoAccion* actual = cima;
    while (actual->siguiente != nullptr) {
        anterior = actual;
        actual = actual->siguiente;
    }

    anterior->siguiente = nullptr;
    delete actual;
    --total;
}

// ---------------------------------------------------------------------------

PilaHistorial::PilaHistorial()
    : contadorGrupos(0) {}

PilaHistorial::~PilaHistorial() {
    limpiar();
}

void PilaHistorial::registrar(NodoAccion* accion) {
    if (accion == nullptr) {
        return;
    }

    pilaRehacer.vaciar();
    pilaDeshacer.push(accion);

    while (pilaDeshacer.cantidad() > Config::LIMITE_HISTORIAL) {
        pilaDeshacer.eliminarMasAntigua();
    }
}

NodoAccion* PilaHistorial::deshacer() {
    if (!puedeDeshacer()) {
        return nullptr;
    }
    NodoAccion* nodo = pilaDeshacer.pop();
    pilaRehacer.push(nodo);
    return nodo;
}

NodoAccion* PilaHistorial::rehacer() {
    if (!puedeRehacer()) {
        return nullptr;
    }
    NodoAccion* nodo = pilaRehacer.pop();
    pilaDeshacer.push(nodo);
    return nodo;
}

bool PilaHistorial::puedeDeshacer() const {
    return !pilaDeshacer.vacia();
}

bool PilaHistorial::puedeRehacer() const {
    return !pilaRehacer.vacia();
}

const NodoAccion* PilaHistorial::topeDeshacer() const {
    return pilaDeshacer.tope();
}

const NodoAccion* PilaHistorial::topeRehacer() const {
    return pilaRehacer.tope();
}

int PilaHistorial::nuevoIdGrupo() {
    ++contadorGrupos;
    return contadorGrupos;
}

void PilaHistorial::limpiar() {
    pilaDeshacer.vaciar();
    pilaRehacer.vaciar();
    contadorGrupos = 0;
}