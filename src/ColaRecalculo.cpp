#include "ColaRecalculo.h"
#include "HojaCalculo.h"

ColaRecalculo::ColaRecalculo()
    : frente(nullptr), final_(nullptr), total(0) {}

ColaRecalculo::~ColaRecalculo() {
    vaciar();
}

bool ColaRecalculo::contiene(const HojaCalculo* hoja, int fila, int columna) const {
    const NodoRecalculo* actual = frente;
    while (actual != nullptr) {
        if (actual->hoja == hoja && actual->fila == fila && actual->columna == columna) {
            return true;
        }
        actual = actual->siguiente;
    }
    return false;
}

bool ColaRecalculo::encolar(HojaCalculo* hoja, int fila, int columna) {
    if (hoja == nullptr || fila < 0 || columna < 0) {
        return false;
    }
    if (contiene(hoja, fila, columna)) {
        return false;
    }

    NodoRecalculo* nuevo = new NodoRecalculo(hoja, fila, columna);
    if (final_ == nullptr) {
        frente = nuevo;
        final_ = nuevo;
    } else {
        final_->siguiente = nuevo;
        final_ = nuevo;
    }
    ++total;
    return true;
}

bool ColaRecalculo::desencolar(HojaCalculo*& hoja, int& fila, int& columna) {
    if (frente == nullptr) {
        return false;
    }

    NodoRecalculo* temp = frente;
    hoja = temp->hoja;
    fila = temp->fila;
    columna = temp->columna;

    frente = frente->siguiente;
    if (frente == nullptr) {
        final_ = nullptr;
    }

    delete temp;
    --total;
    return true;
}

bool ColaRecalculo::vacia() const {
    return frente == nullptr;
}

int ColaRecalculo::cantidad() const {
    return total;
}

void ColaRecalculo::vaciar() {
    while (frente != nullptr) {
        NodoRecalculo* temp = frente;
        frente = frente->siguiente;
        delete temp;
    }
    final_ = nullptr;
    total = 0;
}