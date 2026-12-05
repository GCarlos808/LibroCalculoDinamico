// MOCK SOLO PARA PRUEBAS de Serializador/ArchivoCSV. La implementacion real
// es de la Persona 1 y vive en src/. NO copiar a src/.
#include "Celda.h"

Celda::Celda() : tipoContenido(TipoContenido::Vacio), valor(0), resultadoEsTexto(false),
                 codigoError(CodigoError::Ninguno), listaDependientes(nullptr) {}
Celda::~Celda() { limpiarDependientes(); }

void Celda::establecerContenido(const QString& t)
{
    contenido = t;
    codigoError = CodigoError::Ninguno;
    resultadoEsTexto = false; valor = 0; textoResultado.clear();
    if (t.isEmpty()) { tipoContenido = TipoContenido::Vacio; return; }
    if (t.startsWith(QLatin1Char('='))) { tipoContenido = TipoContenido::Formula; return; }
    bool ok = false; const double d = t.toDouble(&ok);
    if (ok) { tipoContenido = TipoContenido::Numero; valor = d; return; }
    tipoContenido = TipoContenido::Texto; resultadoEsTexto = true; textoResultado = t;
}
QString Celda::contenidoCrudo() const { return contenido; }
TipoContenido Celda::tipo() const { return tipoContenido; }
void Celda::establecerResultadoNumero(double v) { valor = v; resultadoEsTexto = false; codigoError = CodigoError::Ninguno; }
void Celda::establecerResultadoTexto(const QString& t) { textoResultado = t; resultadoEsTexto = true; codigoError = CodigoError::Ninguno; }
void Celda::establecerError(CodigoError e) { codigoError = e; }
double Celda::valorNumerico() const { return valor; }
bool Celda::esNumerica() const
{
    if (codigoError != CodigoError::Ninguno) return false;
    return tipoContenido == TipoContenido::Numero ||
           (tipoContenido == TipoContenido::Formula && !resultadoEsTexto);
}
CodigoError Celda::error() const { return codigoError; }
QString Celda::textoMostrado() const
{
    switch (codigoError) {
    case CodigoError::DivCero: return QStringLiteral("#DIV/0!");
    case CodigoError::Valor:   return QStringLiteral("#VALOR!");
    case CodigoError::Ref:     return QStringLiteral("#REF!");
    case CodigoError::Nombre:  return QStringLiteral("#NOMBRE?");
    default: break;
    }
    if (esNumerica()) return QString::number(valor);
    return resultadoEsTexto ? textoResultado : contenido;
}
EstiloCelda& Celda::estilo() { return estiloCelda; }
const EstiloCelda& Celda::estilo() const { return estiloCelda; }
bool Celda::agregarDependiente(HojaCalculo* h, int f, int c)
{
    for (NodoRef* n = listaDependientes; n; n = n->siguiente)
        if (n->hoja == h && n->fila == f && n->columna == c) return false;
    NodoRef* nuevo = new NodoRef(h, f, c); nuevo->siguiente = listaDependientes; listaDependientes = nuevo; return true;
}
const NodoRef* Celda::dependientes() const { return listaDependientes; }
void Celda::limpiarDependientes()
{
    while (listaDependientes) { NodoRef* s = listaDependientes->siguiente; delete listaDependientes; listaDependientes = s; }
}
void Celda::vaciar() { establecerContenido(QString()); estiloCelda = EstiloCelda(); limpiarDependientes(); }
void Celda::copiarDesde(const Celda& o)
{
    contenido = o.contenido; tipoContenido = o.tipoContenido; valor = o.valor; textoResultado = o.textoResultado;
    resultadoEsTexto = o.resultadoEsTexto; codigoError = o.codigoError; estiloCelda = o.estiloCelda;
}
