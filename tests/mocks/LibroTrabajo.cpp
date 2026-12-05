// MOCK SOLO PARA PRUEBAS (el real es de la Persona 3).
#include "LibroTrabajo.h"
#include "HojaCalculo.h"
#include "Celda.h"

int g_gruposIniciados = 0, g_gruposFinalizados = 0, g_recalculos = 0, g_reconstrucciones = 0;
int g_edicionesRegistradas = 0, g_edicionesSinRegistro = 0;

LibroTrabajo::LibroTrabajo(QObject* p) : QObject(p), cabeza(nullptr), cola_(nullptr), nodoActivo(nullptr),
    numHojas(0), siguienteIdHoja(1), motor(nullptr), pilas(nullptr), colaRecalculo(nullptr)
{ agregarHoja(QString()); nodoActivo = cabeza; }
LibroTrabajo::~LibroTrabajo() { liberarHojas(); }

void LibroTrabajo::liberarHojas()
{
    while (cabeza) { NodoHoja* s = cabeza->siguiente; delete cabeza->hoja; delete cabeza; cabeza = s; }
    cola_ = nodoActivo = nullptr; numHojas = 0;
}
HojaCalculo* LibroTrabajo::agregarHoja(const QString& nombre)
{
    HojaCalculo* h = new HojaCalculo(nombre.isEmpty() ? QStringLiteral("Hoja %1").arg(numHojas + 1) : nombre);
    h->establecerId(siguienteIdHoja++);
    NodoHoja* n = new NodoHoja(h);
    if (!cabeza) cabeza = cola_ = n; else { cola_->siguiente = n; n->anterior = cola_; cola_ = n; }
    ++numHojas; return h;
}
bool LibroTrabajo::eliminarHoja(HojaCalculo*) { return false; }
bool LibroTrabajo::renombrarHoja(HojaCalculo* h, const QString& n) { h->establecerNombre(n); return true; }
HojaCalculo* LibroTrabajo::hojaEnPosicion(int i) const
{ const NodoHoja* n = cabeza; while (n && i-- > 0) n = n->siguiente; return n ? n->hoja : nullptr; }
int LibroTrabajo::cantidadHojas() const { return numHojas; }
const NodoHoja* LibroTrabajo::primerNodo() const { return cabeza; }
HojaCalculo* LibroTrabajo::hojaActiva() const { return nodoActivo ? nodoActivo->hoja : nullptr; }
void LibroTrabajo::establecerHojaActiva(HojaCalculo* h)
{ for (NodoHoja* n = cabeza; n; n = n->siguiente) if (n->hoja == h) nodoActivo = n; }
void LibroTrabajo::establecerContenidoCelda(HojaCalculo* h, int f, int c, const QString& t, bool reg)
{
    if (Celda* x = h->celda(f, c)) x->establecerContenido(t);
    if (reg) ++g_edicionesRegistradas; else ++g_edicionesSinRegistro;
}
void LibroTrabajo::aplicarEstilo(HojaCalculo* h, int f, int c, const EstiloCelda& e, bool)
{ if (Celda* x = h->celda(f, c)) x->estilo() = e; }
void LibroTrabajo::iniciarGrupoAcciones(const QString&) { ++g_gruposIniciados; }
void LibroTrabajo::finalizarGrupoAcciones() { ++g_gruposFinalizados; }
bool LibroTrabajo::insertarFila(HojaCalculo* h, int a) { return h->insertarFila(a); }
bool LibroTrabajo::insertarColumna(HojaCalculo* h, int a) { return h->insertarColumna(a); }
void LibroTrabajo::reconstruirDependencias() { ++g_reconstrucciones; }
void LibroTrabajo::recalcularTodo() { ++g_recalculos; }
PilaHistorial* LibroTrabajo::historial() const { return nullptr; }
void LibroTrabajo::reiniciar() { liberarHojas(); siguienteIdHoja = 1; agregarHoja(QString()); nodoActivo = cabeza; }
