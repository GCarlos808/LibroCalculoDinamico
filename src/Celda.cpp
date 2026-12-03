#include "Celda.h"

Celda::Celda()
    : contenido(""),
    tipoContenido(TipoContenido::Vacio),
    valor(0.0),
    textoResultado(""),
    resultadoEsTexto(false),
    codigoError(CodigoError::Ninguno),
    listaDependientes(nullptr){
}

Celda::~Celda(){
    limpiarDependientes();
}

void Celda::establecerContenido(const QString& textoCrudo){
    contenido=textoCrudo;
    codigoError=CodigoError::Ninguno;

    QString limpio=textoCrudo.trimmed();

    if(limpio.isEmpty()){
        tipoContenido=TipoContenido::Vacio;
        valor=0.0;
        textoResultado="";
        resultadoEsTexto=false;
    }else if(limpio.startsWith('=')){
        tipoContenido=TipoContenido::Formula;
    }else{
        bool esNumero=false;
        double num=limpio.toDouble(&esNumero);

        if(esNumero){
            tipoContenido=TipoContenido::Numero;
            valor=num;
            textoResultado="";
            resultadoEsTexto=false;
        }else{
            tipoContenido=TipoContenido::Texto;
            valor=0.0;
            textoResultado=textoCrudo;
            resultadoEsTexto=true;
        }
    }
}

QString Celda::contenidoCrudo() const{
    return contenido;
}

TipoContenido Celda::tipo() const{
    return tipoContenido;
}

void Celda::establecerResultadoNumero(double val){
    valor=val;
    textoResultado="";
    resultadoEsTexto=false;
    codigoError=CodigoError::Ninguno;
}

void Celda::establecerResultadoTexto(const QString& texto){
    textoResultado=texto;
    valor=0.0;
    resultadoEsTexto=true;
    codigoError=CodigoError::Ninguno;
}

void Celda::establecerError(CodigoError codigo){
    codigoError=codigo;
    valor=0.0;
    textoResultado="";
    resultadoEsTexto=false;
}

double Celda::valorNumerico() const{
    return valor;
}

bool Celda::esNumerica() const{
    return (tipoContenido!=TipoContenido::Vacio) &&
           !resultadoEsTexto &&
           (codigoError==CodigoError::Ninguno);
}

CodigoError Celda::error() const{
    return codigoError;
}

QString Celda::textoMostrado() const{
    if(codigoError!=CodigoError::Ninguno){
        switch(codigoError){
        case CodigoError::DivCero:return "#DIV/0!";
        case CodigoError::Valor:return "#VALOR!";
        case CodigoError::Ref:return "#REF!";
        case CodigoError::Nombre:return "#NOMBRE?";
        default:return "#ERROR!";
        }
    }

    if(tipoContenido==TipoContenido::Vacio){
        return "";
    }

    if(resultadoEsTexto){
        return textoResultado;
    }

    // 'g' con 15 cifras: 1000000 se ve "1000000" (con el default de 6 cifras
    // saldria "1e+06") y 0.1+0.2 se ve "0.3".
    return QString::number(valor, 'g', 15);
}

EstiloCelda& Celda::estilo(){
    return estiloCelda;
}

const EstiloCelda& Celda::estilo() const{
    return estiloCelda;
}

bool Celda::agregarDependiente(HojaCalculo* hoja,int fila,int columna){
    NodoRef* actual=listaDependientes;
    while(actual!=nullptr){
        if(actual->hoja==hoja && actual->fila==fila && actual->columna==columna){
            return false;
        }
        actual=actual->siguiente;
    }

    NodoRef* nuevo=new NodoRef(hoja,fila,columna);
    nuevo->siguiente=listaDependientes;
    listaDependientes=nuevo;
    return true;
}

const NodoRef* Celda::dependientes() const{
    return listaDependientes;
}

void Celda::limpiarDependientes(){
    NodoRef* actual=listaDependientes;
    while(actual!=nullptr){
        NodoRef* siguiente=actual->siguiente;
        delete actual;
        actual=siguiente;
    }
    listaDependientes=nullptr;
}

void Celda::vaciar(){
    contenido="";
    tipoContenido=TipoContenido::Vacio;
    valor=0.0;
    textoResultado="";
    resultadoEsTexto=false;
    codigoError=CodigoError::Ninguno;
    estiloCelda=EstiloCelda();
}

void Celda::copiarDesde(const Celda& otra){
    if(this==&otra) return;

    contenido=otra.contenido;
    tipoContenido=otra.tipoContenido;
    valor=otra.valor;
    textoResultado=otra.textoResultado;
    resultadoEsTexto=otra.resultadoEsTexto;
    codigoError=otra.codigoError;
    estiloCelda=otra.estiloCelda;
}