#include "EvaluadorFormulas.h"
#include "HojaCalculo.h"
#include "LibroTrabajo.h"
#include "Coordenadas.h"
#include <cmath>

// =====================================================================
//  EvaluadorFormulas.cpp - Persona 2 (Motor de formulas)
//
//  Flujo:   texto --tokenizar--> lista infija
//                 --aPostfijo (Shunting-Yard, PilaTokens)--> lista postfija
//                 --evaluarPostfijo (RPN, pila de valores)--> resultado
//
//  Propiedad de la memoria (para no tener fugas ni dobles delete):
//    - tokenizar()        crea la lista infija (o libera todo y devuelve nullptr).
//    - aPostfijo()        CONSUME la lista infija; devuelve la postfija (o nullptr).
//    - evaluarPostfijo()  CONSUME la lista postfija.
//  Los errores (#DIV/0!, #VALOR!, #REF!, #NOMBRE?) viajan como VALORES en la
//  pila RPN; asi SI(A1=0;0;10/A1) no falla por la rama que no se usa.
// =====================================================================

// ---------------------------------------------------------------------
//  PilaTokens (LIFO primitiva)
// ---------------------------------------------------------------------
PilaTokens::PilaTokens() : cima(nullptr), total(0) {}

PilaTokens::~PilaTokens() { vaciar(); }

void PilaTokens::push(NodoToken* nodo)
{
    if (nodo == nullptr) return;
    nodo->siguiente = cima;
    cima = nodo;
    total++;
}

NodoToken* PilaTokens::pop()
{
    if (cima == nullptr) return nullptr;
    NodoToken* nodo = cima;
    cima = nodo->siguiente;
    nodo->siguiente = nullptr;
    total--;
    return nodo;
}

NodoToken* PilaTokens::tope() const { return cima; }
bool PilaTokens::vacia() const { return cima == nullptr; }
int  PilaTokens::cantidad() const { return total; }

void PilaTokens::vaciar()
{
    while (cima != nullptr)
        delete pop();
}

// ---------------------------------------------------------------------
//  Ayudantes internos (no forman parte del contrato publico)
// ---------------------------------------------------------------------
namespace {

// Valor intermedio de la evaluacion RPN
struct Dato {
    enum Clase { Num, Txt, Err, Rng };

    Clase        clase;
    double       num;
    QString      txt;
    CodigoError  err;
    HojaCalculo* hoja;      // solo si clase == Rng
    Rango        rango;     // solo si clase == Rng

    Dato() : clase(Num), num(0), err(CodigoError::Ninguno), hoja(nullptr) {}

    static Dato numero(double d)         { Dato x; x.clase = Num; x.num = d; return x; }
    static Dato texto(const QString& t)  { Dato x; x.clase = Txt; x.txt = t; return x; }
    static Dato error(CodigoError e)     { Dato x; x.clase = Err; x.err = e; return x; }
};

// Pila LIFO primitiva de Datos (para el RPN)
struct NodoDato {
    Dato      dato;
    NodoDato* siguiente;
    NodoDato() : siguiente(nullptr) {}
};

class PilaDatos {
public:
    PilaDatos() : cima(nullptr) {}
    ~PilaDatos() {
        while (cima != nullptr) {
            NodoDato* n = cima;
            cima = n->siguiente;
            delete n;
        }
    }
    PilaDatos(const PilaDatos&) = delete;
    PilaDatos& operator=(const PilaDatos&) = delete;

    void push(const Dato& d) {
        NodoDato* n = new NodoDato;
        n->dato = d;
        n->siguiente = cima;
        cima = n;
    }
    bool pop(Dato& d) {
        if (cima == nullptr) return false;
        NodoDato* n = cima;
        d = n->dato;
        cima = n->siguiente;
        delete n;
        return true;
    }
    bool vacia() const { return cima == nullptr; }

private:
    NodoDato* cima;
};

bool esCaracterIdent(QChar c)
{
    return c.isLetterOrNumber() || c == QChar('_') || c == QChar('.');
}

NodoToken* nuevoToken(TipoToken tipo, const QString& texto = QString(),
                      int precedencia = 0, double valor = 0)
{
    NodoToken* t = new NodoToken;
    t->tipo = tipo;
    t->texto = texto;
    t->precedencia = precedencia;
    t->valor = valor;
    return t;
}

// Lee desde 'pos' una celda ("B4") o un rango ("A1:B10"). 'prefijo' es
// "Hoja1!" o "". Devuelve el token, o nullptr con 'error' puesto.
NodoToken* leerReferencia(const QString& s, int& pos, const QString& prefijo,
                          CodigoError errorSiInvalida, CodigoError& error)
{
    int n = s.length();
    int k = pos;
    while (k < n && s[k].isLetterOrNumber()) k++;

    QString parte1 = s.mid(pos, k - pos);
    int f, c;
    if (!Coordenadas::parsearCelda(parte1, f, c)) {
        error = errorSiInvalida;
        // Con forma de celda (1-2 letras + digitos) pero invalida, como "A0": es #REF!, no #NOMBRE?
        int letras = 0;
        while (letras < parte1.length()) {
            ushort u = parte1[letras].toUpper().unicode();
            if (u < 'A' || u > 'Z') break;
            letras++;
        }
        bool soloDigitos = (letras < parte1.length());
        for (int q = letras; q < parte1.length(); q++)
            if (parte1[q].unicode() < '0' || parte1[q].unicode() > '9') soloDigitos = false;
        if (letras >= 1 && letras <= 2 && soloDigitos) error = CodigoError::Ref;
        return nullptr;
    }

    if (k < n && s[k] == QChar(':')) {
        int m = k + 1;
        while (m < n && s[m].isLetterOrNumber()) m++;
        QString parte2 = s.mid(k + 1, m - k - 1);
        if (!Coordenadas::parsearCelda(parte2, f, c)) {
            error = CodigoError::Ref;
            return nullptr;
        }
        pos = m;
        return nuevoToken(TipoToken::Rango,
                          prefijo + parte1.toUpper() + ":" + parte2.toUpper());
    }

    pos = k;
    return nuevoToken(TipoToken::Referencia, prefijo + parte1.toUpper());
}

// "Hoja1!A1:B2" -> hoja="Hoja1", ref="A1:B2"   (sin '!' -> hoja vacia)
void separarHoja(const QString& texto, QString& hoja, QString& ref)
{
    int p = texto.lastIndexOf('!');
    if (p < 0) { hoja.clear(); ref = texto; }
    else       { hoja = texto.left(p); ref = texto.mid(p + 1); }
}

// Clave de comparacion de nombres de hoja: sin espacios y sin distinguir mayusculas.
// Asi "Hoja1" (como lo escribe el PDF: =Hoja1!A1) encuentra la hoja "Hoja 1" que el
// grupo crea por defecto.
QString claveHoja(const QString& nombre)
{
    QString clave;
    for (int i = 0; i < nombre.length(); i++)
        if (!nombre[i].isSpace()) clave += nombre[i].toCaseFolded();
    return clave;
}

HojaCalculo* buscarHojaPorNombre(const QString& nombre, HojaCalculo* actual, LibroTrabajo* libro)
{
    if (nombre.isEmpty()) return actual;
    if (actual != nullptr && actual->nombre().compare(nombre, Qt::CaseInsensitive) == 0)
        return actual;
    if (libro == nullptr) return nullptr;

    HojaCalculo* exacta = libro->buscarHoja(nombre);          // el nombre tal cual
    if (exacta != nullptr) return exacta;

    QString clave = claveHoja(nombre);                         // sin espacios ni mayusculas
    if (clave.isEmpty()) return nullptr;
    if (actual != nullptr && claveHoja(actual->nombre()) == clave) return actual;
    for (const NodoHoja* n = libro->primerNodo(); n != nullptr; n = n->siguiente)
        if (claveHoja(n->hoja->nombre()) == clave) return n->hoja;
    return nullptr;
}

// Alias en espanol de funciones (con y sin tilde)
QString nombreCanonicoFuncion(const QString& mayusculas)
{
    if (mayusculas == QStringLiteral("MAXIMO") || mayusculas == QStringLiteral("M\u00C1XIMO"))
        return QStringLiteral("MAX");
    if (mayusculas == QStringLiteral("MINIMO") || mayusculas == QStringLiteral("M\u00CDNIMO"))
        return QStringLiteral("MIN");
    return mayusculas;
}

// Token Referencia/Rango -> Dato (siempre de clase Rng, o un error)
Dato resolverReferencia(const QString& texto, bool esRango,
                        HojaCalculo* actual, LibroTrabajo* libro)
{
    QString nombreHoja, ref;
    separarHoja(texto, nombreHoja, ref);

    HojaCalculo* hoja = buscarHojaPorNombre(nombreHoja, actual, libro);
    if (hoja == nullptr) return Dato::error(CodigoError::Ref);

    Rango r;
    if (esRango) {
        if (!Coordenadas::parsearRango(ref, r)) return Dato::error(CodigoError::Ref);
    } else {
        int f, c;
        if (!Coordenadas::parsearCelda(ref, f, c)) return Dato::error(CodigoError::Ref);
        r = Rango(f, c, f, c);
    }

    if (!hoja->coordenadaValida(r.fila1, r.columna1) ||
        !hoja->coordenadaValida(r.fila2, r.columna2))
        return Dato::error(CodigoError::Ref);

    Dato d;
    d.clase = Dato::Rng;
    d.hoja = hoja;
    d.rango = r;
    return d;
}

// Valor de una celda concreta
Dato datoDeCelda(const Celda* c)
{
    if (c == nullptr) return Dato::error(CodigoError::Ref);
    if (c->error() != CodigoError::Ninguno) return Dato::error(c->error());
    if (c->esNumerica()) return Dato::numero(c->valorNumerico());
    if (c->tipo() == TipoContenido::Vacio) return Dato::numero(0);
    return Dato::texto(c->textoMostrado());
}

// Convierte un Rng de UNA celda en su valor; un rango grande es #VALOR!
Dato escalar(const Dato& d)
{
    if (d.clase != Dato::Rng) return d;
    if (d.rango.cantidadCeldas() != 1) return Dato::error(CodigoError::Valor);
    return datoDeCelda(d.hoja->celda(d.rango.fila1, d.rango.columna1));
}

Dato aritmetica(char op, const Dato& izq, const Dato& der)
{
    Dato a = escalar(izq);
    Dato b = escalar(der);
    if (a.clase == Dato::Err) return a;
    if (b.clase == Dato::Err) return b;
    if (a.clase != Dato::Num || b.clase != Dato::Num)
        return Dato::error(CodigoError::Valor);          // operar sobre texto

    switch (op) {
        case '+': return Dato::numero(a.num + b.num);
        case '-': return Dato::numero(a.num - b.num);
        case '*': return Dato::numero(a.num * b.num);
        case '/':
            if (b.num == 0) return Dato::error(CodigoError::DivCero);
            return Dato::numero(a.num / b.num);
        case '^': {
            if (a.num == 0 && b.num < 0) return Dato::error(CodigoError::DivCero);
            const double r = std::pow(a.num, b.num);
            if (!std::isfinite(r)) return Dato::error(CodigoError::Valor);   // (-8)^0.5, desbordamiento
            return Dato::numero(r);
        }
    }
    return Dato::error(CodigoError::Valor);
}

Dato comparacion(const QString& op, const Dato& izq, const Dato& der)
{
    Dato a = escalar(izq);
    Dato b = escalar(der);
    if (a.clase == Dato::Err) return a;
    if (b.clase == Dato::Err) return b;

    int cmp = 0;
    if (a.clase == Dato::Num && b.clase == Dato::Num) {
        cmp = (a.num < b.num) ? -1 : (a.num > b.num) ? 1 : 0;
    } else if (a.clase == Dato::Txt && b.clase == Dato::Txt) {
        cmp = a.txt.compare(b.txt, Qt::CaseInsensitive);
        cmp = (cmp < 0) ? -1 : (cmp > 0) ? 1 : 0;
    } else {                                              // numero vs texto
        if (op == "=")  return Dato::numero(0);
        if (op == "<>") return Dato::numero(1);
        return Dato::error(CodigoError::Valor);
    }

    bool r = false;
    if      (op == "=")  r = (cmp == 0);
    else if (op == "<>") r = (cmp != 0);
    else if (op == "<")  r = (cmp < 0);
    else if (op == ">")  r = (cmp > 0);
    else if (op == "<=") r = (cmp <= 0);
    else if (op == ">=") r = (cmp >= 0);
    return Dato::numero(r ? 1 : 0);
}

// Acumulador para SUMA / PROMEDIO / MAX / MIN / CONTAR
struct Acumulador {
    double      suma, minimo, maximo;
    int         cuenta;
    bool        hayError;
    CodigoError err;

    Acumulador() : suma(0), minimo(0), maximo(0), cuenta(0),
                   hayError(false), err(CodigoError::Ninguno) {}

    void agregar(double d) {
        if (cuenta == 0) { minimo = maximo = d; }
        else {
            if (d < minimo) minimo = d;
            if (d > maximo) maximo = d;
        }
        suma += d;
        cuenta++;
    }
    void fallo(CodigoError e) {
        if (!hayError) { hayError = true; err = e; }
    }
};

void acumular(const Dato& d, Acumulador& acu)
{
    switch (d.clase) {
    case Dato::Num: acu.agregar(d.num); break;
    case Dato::Txt: acu.fallo(CodigoError::Valor); break;
    case Dato::Err: acu.fallo(d.err); break;
    case Dato::Rng:
        for (int f = d.rango.fila1; f <= d.rango.fila2; f++) {
            for (int c = d.rango.columna1; c <= d.rango.columna2; c++) {
                const Celda* celda = d.hoja->celda(f, c);
                if (celda == nullptr) { acu.fallo(CodigoError::Ref); continue; }
                if (celda->error() != CodigoError::Ninguno) acu.fallo(celda->error());
                else if (celda->esNumerica()) acu.agregar(celda->valorNumerico());
                // texto y celdas vacias dentro de un rango se ignoran (como Excel)
            }
        }
        break;
    }
}

Dato aplicarFuncion(const QString& nombre, const Dato* args, int n)
{
    if (nombre == "SI") {
        if (n != 2 && n != 3) return Dato::error(CodigoError::Valor);
        Dato cond = escalar(args[0]);
        if (cond.clase == Dato::Err) return cond;
        if (cond.clase != Dato::Num) return Dato::error(CodigoError::Valor);
        if (cond.num != 0) return escalar(args[1]);
        if (n == 3)        return escalar(args[2]);
        return Dato::numero(0);
    }

    bool conocida = (nombre == "SUMA" || nombre == "PROMEDIO" || nombre == "MAX" ||
                     nombre == "MIN"  || nombre == "CONTAR");
    if (!conocida) return Dato::error(CodigoError::Nombre);

    Acumulador acu;
    for (int i = 0; i < n; i++)
        acumular(args[i], acu);

    if (nombre == "CONTAR") return Dato::numero(acu.cuenta);   // ignora errores y texto
    if (acu.hayError)       return Dato::error(acu.err);

    if (nombre == "SUMA") return Dato::numero(acu.suma);
    if (nombre == "MAX")  return Dato::numero(acu.cuenta ? acu.maximo : 0);
    if (nombre == "MIN")  return Dato::numero(acu.cuenta ? acu.minimo : 0);
    // PROMEDIO
    if (acu.cuenta == 0) return Dato::error(CodigoError::DivCero);
    return Dato::numero(acu.suma / acu.cuenta);
}

bool estaEnLista(const NodoRef* lista, const NodoRef* r)
{
    for (const NodoRef* p = lista; p != nullptr; p = p->siguiente)
        if (p->hoja == r->hoja && p->fila == r->fila && p->columna == r->columna)
            return true;
    return false;
}

} // namespace

// ---------------------------------------------------------------------
//  EvaluadorFormulas
// ---------------------------------------------------------------------
EvaluadorFormulas::EvaluadorFormulas() {}
EvaluadorFormulas::~EvaluadorFormulas() {}

void EvaluadorFormulas::liberarListaTokens(NodoToken* lista)
{
    while (lista != nullptr) {
        NodoToken* sig = lista->siguiente;
        delete lista;
        lista = sig;
    }
}

void EvaluadorFormulas::liberarListaRefs(NodoRef* lista)
{
    while (lista != nullptr) {
        NodoRef* sig = lista->siguiente;
        delete lista;
        lista = sig;
    }
}

ResultadoEvaluacion EvaluadorFormulas::evaluar(const QString& formula,
                                               HojaCalculo* hojaActual,
                                               LibroTrabajo* libro)
{
    ResultadoEvaluacion res;
    if (hojaActual == nullptr) { res.error = CodigoError::Ref; return res; }

    CodigoError error = CodigoError::Ninguno;

    NodoToken* infijos = tokenizar(formula, error);
    if (infijos == nullptr) {
        res.error = (error == CodigoError::Ninguno) ? CodigoError::Valor : error;
        return res;
    }

    NodoToken* postfijos = aPostfijo(infijos, error);       // consume 'infijos'
    if (postfijos == nullptr) {
        res.error = (error == CodigoError::Ninguno) ? CodigoError::Valor : error;
        return res;
    }

    return evaluarPostfijo(postfijos, hojaActual, libro);   // consume 'postfijos'
}

// ---- 1) Tokenizador --------------------------------------------------
NodoToken* EvaluadorFormulas::tokenizar(const QString& formula, CodigoError& error)
{
    error = CodigoError::Ninguno;

    QString s = formula.trimmed();
    if (s.startsWith('=')) s = s.mid(1);

    NodoToken* cab = nullptr;
    NodoToken* fin = nullptr;
    int i = 0, n = s.length();

    while (i < n && error == CodigoError::Ninguno) {
        QChar ch = s[i];
        if (ch.isSpace()) { i++; continue; }

        NodoToken* t = nullptr;
        int inicioTok = i;       // donde empieza este token
        int posCelda = -1;       // donde empieza la parte "A1" de una referencia

        if ((ch.isDigit() && ch.unicode() <= '9') || ch == QChar('.')) {          // numero
            int j = i;
            while (j < n && ((s[j].isDigit() && s[j].unicode() <= '9') || s[j] == QChar('.'))) j++;
            bool ok = false;
            double v = s.mid(i, j - i).toDouble(&ok);
            if (!ok) error = CodigoError::Valor;
            else { t = nuevoToken(TipoToken::Numero, QString(), 0, v); i = j; }
        }
        else if (ch == QChar('"')) {                                               // "texto"
            QString lit;
            int j = i + 1;
            bool cerrado = false;
            while (j < n) {
                if (s[j] == QChar('"')) {
                    if (j + 1 < n && s[j + 1] == QChar('"')) { lit += '"'; j += 2; continue; }
                    cerrado = true;
                    break;
                }
                lit += s[j];
                j++;
            }
            if (!cerrado) error = CodigoError::Valor;
            else { t = nuevoToken(TipoToken::Texto, lit); i = j + 1; }
        }
        else if (ch == QChar('\'')) {                                              // 'Hoja 1'!A1
            int j = s.indexOf('\'', i + 1);
            if (j < 0) { error = CodigoError::Valor; }
            else {
                QString hoja = s.mid(i + 1, j - i - 1);
                if (hoja.isEmpty() || j + 1 >= n || s[j + 1] != QChar('!')) {
                    error = CodigoError::Ref;
                } else {
                    i = j + 2;
                    posCelda = i;
                    t = leerReferencia(s, i, hoja + "!", CodigoError::Ref, error);
                }
            }
        }
        else if (ch.isLetter() || ch == QChar('_')) {                              // funcion, hoja!ref o ref
            int j = i;
            while (j < n && esCaracterIdent(s[j])) j++;

            if (j < n && s[j] == QChar('(')) {
                t = nuevoToken(TipoToken::Funcion, nombreCanonicoFuncion(s.mid(i, j - i).toUpper()));
                i = j + 1;                                    // el '(' va incluido en la funcion
            } else if (j < n && s[j] == QChar('!')) {
                QString prefijo = s.mid(i, j - i) + "!";
                i = j + 1;
                posCelda = i;
                t = leerReferencia(s, i, prefijo, CodigoError::Ref, error);
            } else {
                posCelda = i;
                t = leerReferencia(s, i, QString(), CodigoError::Nombre, error);
            }
        }
        else if (ch == QChar('>') || ch == QChar('<') || ch == QChar('=')) {      // comparadores
            QString op(ch);
            if (i + 1 < n) {
                QChar sig = s[i + 1];
                if ((ch == QChar('>') && sig == QChar('=')) ||
                    (ch == QChar('<') && (sig == QChar('=') || sig == QChar('>')))) {
                    op += sig;
                    i++;
                }
            }
            i++;
            t = nuevoToken(TipoToken::Comparador, op, 1);
        }
        else if (ch == QChar('+') || ch == QChar('-')) {
            t = nuevoToken(TipoToken::Operador, QString(ch), 2);
            i++;
        }
        else if (ch == QChar('*') || ch == QChar('/')) {
            t = nuevoToken(TipoToken::Operador, QString(ch), 3);
            i++;
        }
        else if (ch == QChar('^')) {                               // potencia
            t = nuevoToken(TipoToken::Operador, QStringLiteral("^"), 4);
            i++;
        }
        else if (ch == QChar('(')) { t = nuevoToken(TipoToken::ParentesisIzq, "("); i++; }
        else if (ch == QChar(')')) { t = nuevoToken(TipoToken::ParentesisDer, ")"); i++; }
        else if (ch == QChar(';')) { t = nuevoToken(TipoToken::SeparadorArg, ";"); i++; }
        else if (ch == QChar('#') &&
                 s.mid(i, 5).compare(QStringLiteral("#REF!"), Qt::CaseInsensitive) == 0) {
            t = nuevoToken(TipoToken::Referencia, QStringLiteral("#REF!"));   // celda eliminada
            i += 5;
        }
        else {
            error = CodigoError::Valor;                       // caracter no soportado
        }

        if (t != nullptr && (t->tipo == TipoToken::Referencia || t->tipo == TipoToken::Rango)) {
            t->inicio = inicioTok;
            t->fin = i;
            t->inicioCelda = (posCelda >= 0) ? posCelda : inicioTok;
        }

        if (t != nullptr) {
            if (fin == nullptr) cab = fin = t;
            else { fin->siguiente = t; fin = t; }
        }
    }

    if (error == CodigoError::Ninguno && cab == nullptr)
        error = CodigoError::Valor;                           // formula vacia ("=")

    if (error != CodigoError::Ninguno) {
        liberarListaTokens(cab);
        return nullptr;
    }
    return cab;
}

// ---- 2) Shunting-Yard (infijo -> postfijo) con PilaTokens -------------
NodoToken* EvaluadorFormulas::aPostfijo(NodoToken* tokensInfijos, CodigoError& error)
{
    error = CodigoError::Ninguno;

    PilaTokens ops;                          // operadores, parentesis y funciones
    NodoToken* cab = nullptr;                // salida (postfija)
    NodoToken* fin = nullptr;
    NodoToken* resto = tokensInfijos;
    bool esperaOperando = true;

    auto salida = [&](NodoToken* nodo) {
        nodo->siguiente = nullptr;
        if (fin == nullptr) cab = fin = nodo;
        else { fin->siguiente = nodo; fin = nodo; }
    };

    while (resto != nullptr && error == CodigoError::Ninguno) {
        NodoToken* t = resto;
        resto = resto->siguiente;
        t->siguiente = nullptr;

        switch (t->tipo) {

        case TipoToken::Numero:
        case TipoToken::Texto:
        case TipoToken::Referencia:
        case TipoToken::Rango:
            if (!esperaOperando) { error = CodigoError::Valor; delete t; break; }
            salida(t);
            esperaOperando = false;
            break;

        case TipoToken::Funcion:
            if (!esperaOperando) { error = CodigoError::Valor; delete t; break; }
            t->valor = 1;                    // cantidad de argumentos (al menos 1)
            ops.push(t);
            esperaOperando = true;
            break;

        case TipoToken::Operador:
        case TipoToken::Comparador:
            if (esperaOperando) {
                if (t->tipo == TipoToken::Operador && t->texto == "-") {   // negacion unaria
                    t->texto = "neg";
                    t->precedencia = 5;      // mas fuerte que '^' (4): -2^2 = 4, como en Excel
                    ops.push(t);             // asociativa a la derecha: no saca nada
                    break;
                }
                if (t->tipo == TipoToken::Operador && t->texto == "+") {   // + unario: se ignora
                    delete t;
                    break;
                }
                error = CodigoError::Valor;  // operador sin operando izquierdo
                delete t;
                break;
            }
            while (!ops.vacia() &&
                   (ops.tope()->tipo == TipoToken::Operador ||
                    ops.tope()->tipo == TipoToken::Comparador) &&
                   ops.tope()->precedencia >= t->precedencia)
                salida(ops.pop());
            ops.push(t);
            esperaOperando = true;
            break;

        case TipoToken::ParentesisIzq:
            if (!esperaOperando) { error = CodigoError::Valor; delete t; break; }
            ops.push(t);
            break;

        case TipoToken::SeparadorArg:
            if (esperaOperando) { error = CodigoError::Valor; delete t; break; }   // argumento vacio
            while (!ops.vacia() &&
                   ops.tope()->tipo != TipoToken::Funcion &&
                   ops.tope()->tipo != TipoToken::ParentesisIzq)
                salida(ops.pop());
            if (ops.vacia() || ops.tope()->tipo != TipoToken::Funcion)
                error = CodigoError::Valor;  // ';' fuera de una funcion
            else
                ops.tope()->valor += 1;
            delete t;
            esperaOperando = true;
            break;

        case TipoToken::ParentesisDer:
            if (esperaOperando) { error = CodigoError::Valor; delete t; break; }
            while (!ops.vacia() &&
                   ops.tope()->tipo != TipoToken::ParentesisIzq &&
                   ops.tope()->tipo != TipoToken::Funcion)
                salida(ops.pop());
            if (ops.vacia()) {
                error = CodigoError::Valor;  // ')' sin '('
            } else if (ops.tope()->tipo == TipoToken::ParentesisIzq) {
                delete ops.pop();
            } else {
                salida(ops.pop());           // la funcion sale con su cantidad de args
            }
            delete t;
            esperaOperando = false;
            break;
        }
    }

    if (error == CodigoError::Ninguno && esperaOperando)
        error = CodigoError::Valor;          // termina en operador o en '('

    while (error == CodigoError::Ninguno && !ops.vacia()) {
        NodoToken* t = ops.pop();
        if (t->tipo == TipoToken::ParentesisIzq || t->tipo == TipoToken::Funcion) {
            delete t;
            error = CodigoError::Valor;      // parentesis sin cerrar
        } else {
            salida(t);
        }
    }

    if (error != CodigoError::Ninguno) {
        liberarListaTokens(cab);
        liberarListaTokens(resto);           // lo que no llego a procesarse
        return nullptr;                      // 'ops' se libera sola (destructor)
    }
    return cab;
}

// ---- 3) Evaluacion RPN -------------------------------------------------
ResultadoEvaluacion EvaluadorFormulas::evaluarPostfijo(NodoToken* tokensPostfijos,
                                                       HojaCalculo* hojaActual,
                                                       LibroTrabajo* libro)
{
    PilaDatos pila;
    NodoToken* resto = tokensPostfijos;

    while (resto != nullptr) {
        NodoToken* t = resto;
        resto = resto->siguiente;
        t->siguiente = nullptr;

        switch (t->tipo) {

        case TipoToken::Numero:
            pila.push(Dato::numero(t->valor));
            break;

        case TipoToken::Texto:
            pila.push(Dato::texto(t->texto));
            break;

        case TipoToken::Referencia:
            pila.push(resolverReferencia(t->texto, false, hojaActual, libro));
            break;

        case TipoToken::Rango:
            pila.push(resolverReferencia(t->texto, true, hojaActual, libro));
            break;

        case TipoToken::Operador: {
            Dato a, b;
            if (t->texto == "neg") {
                if (!pila.pop(a)) { pila.push(Dato::error(CodigoError::Valor)); break; }
                a = escalar(a);
                if (a.clase == Dato::Err)      pila.push(a);
                else if (a.clase != Dato::Num) pila.push(Dato::error(CodigoError::Valor));
                else                           pila.push(Dato::numero(-a.num));
            } else {
                if (!pila.pop(b) || !pila.pop(a)) { pila.push(Dato::error(CodigoError::Valor)); break; }
                pila.push(aritmetica(t->texto[0].toLatin1(), a, b));
            }
            break;
        }

        case TipoToken::Comparador: {
            Dato a, b;
            if (!pila.pop(b) || !pila.pop(a)) { pila.push(Dato::error(CodigoError::Valor)); break; }
            pila.push(comparacion(t->texto, a, b));
            break;
        }

        case TipoToken::Funcion: {
            int n = static_cast<int>(t->valor);
            if (n < 1) n = 1;
            Dato* args = new Dato[n];
            bool ok = true;
            for (int i = n - 1; i >= 0; i--)
                if (!pila.pop(args[i])) ok = false;
            pila.push(ok ? aplicarFuncion(t->texto, args, n)
                         : Dato::error(CodigoError::Valor));
            delete[] args;
            break;
        }

        default:
            pila.push(Dato::error(CodigoError::Valor));
            break;
        }
        delete t;
    }

    ResultadoEvaluacion res;
    Dato fin;
    if (!pila.pop(fin) || !pila.vacia()) {
        res.error = CodigoError::Valor;
        return res;
    }

    fin = escalar(fin);
    switch (fin.clase) {
    case Dato::Num:
        if (!std::isfinite(fin.num)) res.error = CodigoError::Valor;   // desbordamiento (inf / nan)
        else                         res.numero = fin.num;
        break;
    case Dato::Txt: res.esTexto = true; res.texto = fin.txt; break;
    case Dato::Err: res.error = fin.err; break;
    default:        res.error = CodigoError::Valor; break;
    }
    return res;
}

// ---- Dependencias --------------------------------------------------------

NodoRef* EvaluadorFormulas::extraerReferencias(const QString& formula,
                                               HojaCalculo* hojaActual,
                                               LibroTrabajo* libro)
{
    if (hojaActual == nullptr)
        return nullptr;

    CodigoError error = CodigoError::Ninguno;
    NodoToken* tokens = tokenizar(formula, error);

    if (tokens == nullptr)
        return nullptr;

    NodoRef* cab = nullptr;
    NodoRef* fin = nullptr;

    for (NodoToken* t = tokens; t != nullptr; t = t->siguiente) {

        if (t->tipo != TipoToken::Referencia &&
            t->tipo != TipoToken::Rango)
            continue;

        QString nombreHoja, ref;
        separarHoja(t->texto, nombreHoja, ref);

        HojaCalculo* hoja =
            buscarHojaPorNombre(nombreHoja, hojaActual, libro);

        if (hoja == nullptr)
            continue;

        Rango r;

        if (t->tipo == TipoToken::Rango) {
            if (!Coordenadas::parsearRango(ref, r))
                continue;
        }
        else {
            int f, c;

            if (!Coordenadas::parsearCelda(ref, f, c))
                continue;

            r = Rango(f, c, f, c);
        }

        // Si cualquier extremo está fuera de la hoja,
        // la referencia no se agrega.
        if (!hoja->coordenadaValida(r.fila1, r.columna1) ||
            !hoja->coordenadaValida(r.fila2, r.columna2))
            continue;

        for (int f = r.fila1; f <= r.fila2; f++) {
            for (int c = r.columna1; c <= r.columna2; c++) {

                NodoRef* nuevo = new NodoRef(hoja, f, c);

                if (estaEnLista(cab, nuevo)) {
                    delete nuevo;
                    continue;
                }

                if (fin == nullptr)
                    cab = fin = nuevo;
                else {
                    fin->siguiente = nuevo;
                    fin = nuevo;
                }
            }
        }
    }

    liberarListaTokens(tokens);
    return cab;
}


bool EvaluadorFormulas::creaReferenciaCircular(const QString& formula, HojaCalculo* hoja,
                                               int fila, int columna, LibroTrabajo* libro)
{
    // Recorrido en profundidad ITERATIVO (sin recursion, para no agotar la pila
    // con cadenas largas de dependencias). 'pendientes' funciona como pila.
    NodoRef* pendientes = extraerReferencias(formula, hoja, libro);
    NodoRef* visitados = nullptr;
    bool circular = false;

    while (pendientes != nullptr && !circular) {
        NodoRef* r = pendientes;
        pendientes = r->siguiente;
        r->siguiente = nullptr;

        if (r->hoja == hoja && r->fila == fila && r->columna == columna) {
            circular = true;
            delete r;
            break;
        }
        if (estaEnLista(visitados, r)) { delete r; continue; }

        const Celda* c = r->hoja->celda(r->fila, r->columna);
        if (c != nullptr && c->tipo() == TipoContenido::Formula) {
            NodoRef* sub = extraerReferencias(c->contenidoCrudo(), r->hoja, libro);
            if (sub != nullptr) {
                NodoRef* ultimo = sub;
                while (ultimo->siguiente != nullptr) ultimo = ultimo->siguiente;
                ultimo->siguiente = pendientes;
                pendientes = sub;
            }
        }
        r->siguiente = visitados;
        visitados = r;
    }

    liberarListaRefs(pendientes);
    liberarListaRefs(visitados);
    return circular;
}

// ---------------------------------------------------------------------
//  Mantenimiento de referencias al insertar/eliminar filas o columnas y al
//  renombrar hojas (lo invoca LibroTrabajo; ver EvaluadorFormulas.h)
// ---------------------------------------------------------------------
namespace {

// Referencia de un token Referencia/Rango ya tokenizado.
bool leerTokenRef(const NodoToken* t, QString& nombreHoja, Rango& r)
{
    QString ref;
    separarHoja(t->texto, nombreHoja, ref);
    if (t->tipo == TipoToken::Rango)
        return Coordenadas::parsearRango(ref, r);

    int f, c;
    if (!Coordenadas::parsearCelda(ref, f, c)) return false;
    r = Rango(f, c, f, c);
    return true;
}

// Ajusta el intervalo [a,b] (filas o columnas) por una insercion (delta > 0) o una
// eliminacion (delta < 0) en 'k'. Devuelve false si la referencia deja de existir.
bool ajustarIndices(int& a, int& b, int k, int delta)
{
    if (delta > 0) {                         // se inserto antes de k
        if (a >= k) a++;
        if (b >= k) b++;                     // un rango que contiene k se estira
        return true;
    }
    if (k < a) { a--; b--; return true; }    // se elimino algo antes del rango
    if (k > b) return true;                  // se elimino algo despues
    if (a == b) return false;                // se elimino la celda referenciada
    b--;                                     // se elimino una fila del rango: se encoge
    return true;
}

// "Hoja1!" o "'Ventas 2024'!" (vacio si el nombre no se puede escribir en una formula)
QString prefijoDeHoja(const QString& nombre)
{
    QString n = nombre.trimmed();
    if (n.isEmpty() || n.contains(QChar('\''))) return QString();

    bool simple = (n[0].isLetter() || n[0] == QChar('_'));
    for (int i = 0; simple && i < n.length(); i++)
        if (!(n[i].isLetterOrNumber() || n[i] == QChar('_'))) simple = false;

    return simple ? n + "!" : "'" + n + "'!";
}

} // namespace

int EvaluadorFormulas::ajustarReferenciasPorEstructura(LibroTrabajo* libro, HojaCalculo* hojaModificada,
                                                       bool esFila, int indice, int delta)
{
    if (libro == nullptr || hojaModificada == nullptr || (delta != 1 && delta != -1))
        return 0;

    int cambiadas = 0;

    for (const NodoHoja* nodo = libro->primerNodo(); nodo != nullptr; nodo = nodo->siguiente) {
        HojaCalculo* hoja = nodo->hoja;

        for (int f = 0; f < hoja->filas(); f++) {
            for (int c = 0; c < hoja->columnas(); c++) {
                Celda* celda = hoja->celda(f, c);
                if (celda == nullptr || celda->tipo() != TipoContenido::Formula) continue;

                // Mismo texto que usa tokenizar(), para que las posiciones coincidan
                QString s = celda->contenidoCrudo().trimmed();
                if (s.startsWith('=')) s = s.mid(1);

                CodigoError error = CodigoError::Ninguno;
                NodoToken* tokens = tokenizar(celda->contenidoCrudo(), error);
                if (tokens == nullptr) continue;             // formula rota: se deja igual

                QString nueva;
                int copiado = 0;
                bool huboCambio = false;

                for (const NodoToken* t = tokens; t != nullptr; t = t->siguiente) {
                    if (t->tipo != TipoToken::Referencia && t->tipo != TipoToken::Rango) continue;

                    QString nombreHoja;
                    Rango r;
                    if (!leerTokenRef(t, nombreHoja, r)) continue;
                    if (buscarHojaPorNombre(nombreHoja, hoja, libro) != hojaModificada) continue;

                    int a = esFila ? r.fila1 : r.columna1;
                    int b = esFila ? r.fila2 : r.columna2;

                    if (!ajustarIndices(a, b, indice, delta)) {            // celda eliminada
                        nueva += s.mid(copiado, t->inicio - copiado) + QStringLiteral("#REF!");
                        copiado = t->fin;
                        huboCambio = true;
                        continue;
                    }

                    if (esFila) { r.fila1 = a;    r.fila2 = b; }
                    else        { r.columna1 = a; r.columna2 = b; }

                    QString textoNuevo = (t->tipo == TipoToken::Rango)
                                             ? Coordenadas::textoRango(r)
                                             : Coordenadas::textoCelda(r.fila1, r.columna1);
                    QString textoViejo = s.mid(t->inicioCelda, t->fin - t->inicioCelda);
                    if (textoNuevo.compare(textoViejo, Qt::CaseInsensitive) == 0) continue;

                    nueva += s.mid(copiado, t->inicioCelda - copiado) + textoNuevo;
                    copiado = t->fin;
                    huboCambio = true;
                }
                liberarListaTokens(tokens);

                if (huboCambio) {
                    nueva += s.mid(copiado);
                    celda->establecerContenido("=" + nueva);
                    cambiadas++;
                }
            }
        }
    }
    return cambiadas;
}

int EvaluadorFormulas::ajustarReferenciasPorRenombre(LibroTrabajo* libro, HojaCalculo* hojaRenombrada,
                                                     const QString& nuevoNombre)
{
    if (libro == nullptr || hojaRenombrada == nullptr) return 0;

    QString prefijoNuevo = prefijoDeHoja(nuevoNombre);
    if (prefijoNuevo.isEmpty()) return 0;            // nombre que no se puede escribir en una formula

    int cambiadas = 0;

    for (const NodoHoja* nodo = libro->primerNodo(); nodo != nullptr; nodo = nodo->siguiente) {
        HojaCalculo* hoja = nodo->hoja;

        for (int f = 0; f < hoja->filas(); f++) {
            for (int c = 0; c < hoja->columnas(); c++) {
                Celda* celda = hoja->celda(f, c);
                if (celda == nullptr || celda->tipo() != TipoContenido::Formula) continue;

                QString s = celda->contenidoCrudo().trimmed();
                if (s.startsWith('=')) s = s.mid(1);

                CodigoError error = CodigoError::Ninguno;
                NodoToken* tokens = tokenizar(celda->contenidoCrudo(), error);
                if (tokens == nullptr) continue;

                QString nueva;
                int copiado = 0;
                bool huboCambio = false;

                for (const NodoToken* t = tokens; t != nullptr; t = t->siguiente) {
                    if (t->tipo != TipoToken::Referencia && t->tipo != TipoToken::Rango) continue;
                    if (t->inicioCelda <= t->inicio) continue;      // sin hoja explicita

                    QString nombreHoja;
                    Rango r;
                    if (!leerTokenRef(t, nombreHoja, r)) continue;
                    if (buscarHojaPorNombre(nombreHoja, hoja, libro) != hojaRenombrada) continue;

                    nueva += s.mid(copiado, t->inicio - copiado) + prefijoNuevo;
                    copiado = t->inicioCelda;
                    huboCambio = true;
                }
                liberarListaTokens(tokens);

                if (huboCambio) {
                    nueva += s.mid(copiado);
                    celda->establecerContenido("=" + nueva);
                    cambiadas++;
                }
            }
        }
    }
    return cambiadas;
}
