// =====================================================================
//  luxem.cpp  -  Traductor del idioma LUXEM a C++
//
//  Uso:
//      luxem programa.lux
//
//  Lee el archivo escrito en Luxem, crea "programa_traducido.cpp",
//  lo compila con g++ y lo ejecuta.
// =====================================================================

#include <iostream>
#include <fstream>
#include <string>
#include <vector>
#include <map>
#include <set>
#include <cstdlib>
#include <cctype>

// ---------------------------------------------------------------------
// 1) TOKEN: una "pieza" de una linea de codigo.
//    Ejemplo:  mostrar "hola" ;   tiene 3 tokens:
//    [mostrar] ["hola"] [;]
// ---------------------------------------------------------------------
struct Token {
    std::string tipo;          // "palabra", "numero", "texto", "simbolo" o "comentario"
    std::string valor;         // lo que esta escrito
    std::string espacioAntes;  // los espacios que habia antes (para respetar tu formato)
};

// ---------------------------------------------------------------------
// 2) DICCIONARIOS del idioma
// ---------------------------------------------------------------------

// Palabra de Luxem  ->  palabra de C++
std::map<std::string, std::string> traducciones = {
    {"iniciar",  "int main()"},
    {"numen",    "int"},
    {"fracc",    "float"},
    {"fracg",    "double"},
    {"logic",    "bool"},
    {"anotar",   "std::string"},
    {"caracter", "char"},
    {"terminar", "break"},
    {"y",        "&&"},
    {"o",        "||"},
    {"no",       "!"},
    {"real",     "true"},
    {"cero",     "false"},
    {"si",       "if"},
    {"sino",     "else"},
    {"mientras", "while"},
    {"rest",     "return"},
    {"nulo",     "void"},
    {"mostrar",  "std::cout"},
    {"ect",      "std::cin"},
    {"ren",      "std::endl"},
    {"logicalfa",   "std::boolalpha"},
    {"nologicalfa", "std::noboolalpha"},
    {"base",     "srand"},
    {"tiempo",   "time"},
    {"azar",     "rand() %"},
    {"elevar",   "std::pow"},
    {"raiz",     "std::sqrt"},
    {"rzcb",     "std::cbrt"},
    {"htns",     "std::hypot"},
    {"vlas",     "std::abs"},
    {"residuo",  "std::fmod"},
    {"techo",    "std::ceil"},
    {"piso",     "std::floor"},
    {"rdcn",     "std::round"},
    {"entero",   "std::trunc"},
    {"pi",       "std::numbers::pi"},
};

// true si el traductor armo el main solito (el archivo no tiene "iniciar")
bool mainAutomatico = false;

// true si el traductor puso solito las bibliotecas texto o anotar
bool bibliotecasAutomaticas = false;

// Bibliotecas que el traductor pone solito cuando las necesitas
// (si alguien escribe  agregar texto  se acepta, pero no hace nada)
std::set<std::string> automaticas = {"texto", "anotar"};

// "agregar X"  ->  #include de C++
std::map<std::string, std::string> bibliotecas = {
    {"texto",   "<iostream>"},
    {"anotar",  "<string>"},
    {"azar",    "<cstdlib>"},
    {"tiempo",  "<ctime>"},
    {"calculo", "<cmath>"},
    {"numeros", "<numbers>"},
};

// Palabra  ->  biblioteca que necesita estar agregada para usarla
std::map<std::string, std::string> necesita = {
    {"mostrar",     "texto"},
    {"ect",         "texto"},
    {"ren",         "texto"},
    {"preguntar",   "texto"},
    {"logicalfa",   "texto"},
    {"nologicalfa", "texto"},
    {"anotar",      "anotar"},
    {"base",        "azar"},
    {"azar",        "azar"},
    {"tiempo",      "tiempo"},
    {"elevar",      "calculo"},
    {"raiz",        "calculo"},
    {"rzcb",        "calculo"},
    {"htns",        "calculo"},
    {"vlas",        "calculo"},
    {"residuo",     "calculo"},
    {"techo",       "calculo"},
    {"piso",        "calculo"},
    {"rdcn",        "calculo"},
    {"entero",      "calculo"},
    {"pi",          "numeros"},
};

// Simbolos de 2 caracteres (hay que mirarlos antes que los de 1)
std::set<std::string> simbolosDobles = {
    "//", "=>", "=<", "==", "!=", "&&", "||", "++", "--",
    "+=", "-=", "*=", "/=", "%=", "<=", ">=", "<<", ">>"
};

// ---------------------------------------------------------------------
// 3) ERRORES: muestra el mensaje y termina el programa
// ---------------------------------------------------------------------
void error(int numLinea, const std::string& mensaje) {
    std::cerr << "Error en la linea " << numLinea << ": " << mensaje << std::endl;
    std::exit(1);
}

// ---------------------------------------------------------------------
// 4) LEXER: corta una linea en tokens
// ---------------------------------------------------------------------
bool esLetra(char c) {
    unsigned char u = (unsigned char)c;
    return std::isalpha(u) || c == '_' || u >= 128;   // u >= 128: letras con tilde, ñ...
}

bool esDigito(char c) {
    return std::isdigit((unsigned char)c);
}

std::vector<Token> separarEnTokens(const std::string& linea, int numLinea) {
    std::vector<Token> tokens;
    size_t i = 0;

    while (i < linea.size()) {
        // Guardamos los espacios que hay antes del token
        std::string espacios = "";
        while (i < linea.size() && (linea[i] == ' ' || linea[i] == '\t' || linea[i] == '\r')) {
            if (linea[i] != '\r') espacios += linea[i];
            i++;
        }
        if (i >= linea.size()) break;

        Token t;
        t.espacioAntes = espacios;
        char c = linea[i];

        if (c == '"') {
            // ---- TEXTO entre comillas: se copia tal cual ----
            size_t inicio = i;
            i++;
            while (i < linea.size() && linea[i] != '"') {
                if (linea[i] == '\\') i++;     // saltar \" o \n dentro del texto
                i++;
            }
            if (i >= linea.size()) error(numLinea, "falta cerrar las comillas \"");
            i++;                                // la comilla de cierre
            t.tipo = "texto";
            t.valor = linea.substr(inicio, i - inicio);
        }
        else if (c == '#' && i + 1 < linea.size() && esLetra(linea[i + 1])) {
            // ---- VARIABLE ESPECIAL: #y  (puede llamarse como una palabra de Luxem) ----
            i++;
            size_t inicio = i;
            while (i < linea.size() && (esLetra(linea[i]) || esDigito(linea[i]))) i++;
            t.tipo = "especial";
            t.valor = linea.substr(inicio, i - inicio);   // sin el #: en C++ queda  y
        }
        else if (c == '\'') {
            // ---- CARACTER entre comillas simples: 'a' ----
            size_t inicio = i;
            i++;
            while (i < linea.size() && linea[i] != '\'') {
                if (linea[i] == '\\') i++;     // saltar \' o \n dentro
                i++;
            }
            if (i >= linea.size()) error(numLinea, "falta cerrar la comilla simple '");
            i++;                                // la comilla de cierre
            t.tipo = "caracter";
            t.valor = linea.substr(inicio, i - inicio);
            if (t.valor == "''") error(numLinea, "entre las comillas simples va una letra:  'a'");
        }
        else if (c == '\\' && i + 1 < linea.size() && linea[i + 1] == '\\') {
            // ---- COMENTARIO  \\  : todo lo que queda de la linea ----
            t.tipo = "comentario";
            t.valor = linea.substr(i + 2);
            i = linea.size();
        }
        else if (esDigito(c)) {
            // ---- NUMERO: 120, 3.14 ----
            size_t inicio = i;
            while (i < linea.size() && (esDigito(linea[i]) || linea[i] == '.')) i++;
            t.tipo = "numero";
            t.valor = linea.substr(inicio, i - inicio);
        }
        else if (esLetra(c)) {
            // ---- PALABRA: mostrar, pasajeros, si... ----
            size_t inicio = i;
            while (i < linea.size() && (esLetra(linea[i]) || esDigito(linea[i]))) i++;
            t.tipo = "palabra";
            t.valor = linea.substr(inicio, i - inicio);
        }
        else {
            // ---- SIMBOLO: primero probamos los de 2 caracteres ----
            std::string dos = linea.substr(i, 2);
            if (simbolosDobles.count(dos)) {
                t.valor = dos;
                i += 2;
            } else {
                t.valor = std::string(1, c);
                i += 1;
            }
            t.tipo = "simbolo";
        }

        tokens.push_back(t);
    }
    return tokens;
}

// ---------------------------------------------------------------------
// 5) Cuenta los espacios del inicio de la linea (la sangria)
// ---------------------------------------------------------------------
int contarSangria(const std::string& linea) {
    int n = 0;
    while (n < (int)linea.size() && (linea[n] == ' ' || linea[n] == '\t')) n++;
    return n;
}

// ---------------------------------------------------------------------
// 6) TRADUCTOR: recorre todas las lineas y las convierte a C++
// ---------------------------------------------------------------------
std::vector<std::string> traducir(const std::vector<std::string>& lineas) {
    std::vector<std::string> salida;

    std::set<std::string> activadas;  // bibliotecas agregadas con "agregar"
    std::set<std::string> usadas;     // bibliotecas automaticas que el programa necesita

    // Bloques abiertos con ':'  (sangria y linea donde se abrieron)
    std::vector<int> sangriaBloques;
    std::vector<int> lineaBloques;
    std::vector<std::string> tipoBloques;   // "en caso de", "repetir", "mientras" u otro ("")

    // Para saber que significa cada '//'
    std::string modoFlujo = "";       // "<<" despues de mostrar, ">>" despues de ect
    int profundidad = 0;              // cuantos parentesis ( hay abiertos
    std::vector<int> preguntas;       // profundidad de cada '?' que espera su '//'

    // Para el "main" automatico (cuando el archivo NO tiene "iniciar"):
    // cada linea traducida se guarda con su seccion:
    //   "cabecera" -> los agregar (y lo que haya antes del primer codigo)
    //   "funcion"  -> las funciones que crea el usuario (van afuera del main)
    //   "main"     -> todo lo demas (va adentro del main)
    std::vector<std::string> seccion;
    bool hayIniciar = false;          // el archivo tiene "iniciar"
    bool dentroFuncion = false;       // estamos dentro de una funcion del usuario
    bool yaHayCodigo = false;         // ya paso la primera linea de codigo
    std::set<std::string> tiposFuncion = {"nulo", "numen", "fracc", "fracg", "logic", "anotar", "caracter"};

    // Variables que se han creado:  nombre -> tipo  (numen, anotar...)
    // Sirve para revisar  "repetir vueltas veces"  y  "preguntar ... guardar (nombre)"
    std::map<std::string, std::string> variables;

    // Variables especiales: llevan # y pueden llamarse como una palabra de Luxem
    //   fracc #y = 56 / 15        si #si == 5 :
    // #y siempre es la variable;  y  sin # sigue siendo "y" (&&)
    std::set<std::string> especiales;

    // ---- fracc automatico ----
    // tipoReal: lo que el traductor eligio para cada variable:  nombre -> "float" o "double"
    std::map<std::string, std::string> tipoReal;
    std::set<std::string> variablesFracc;     // variables creadas con fracc (sin avanzado)
    bool usandoFracg = false;                 // estamos entre  usar fracg  y  dejar fracg
    bool necesitaIomanip = false;             // mostrar necesita std::setprecision

    // Primero se mira todo el archivo: en que lineas esta activo "usar fracg"
    // (sirve para  fracc x  que recibe su valor mas abajo)
    std::vector<std::vector<Token>> codigoDe(lineas.size());
    std::vector<bool> fracgActivo(lineas.size(), false);
    {
        bool activo = false;
        for (size_t m = 0; m < lineas.size(); m++) {
            for (const Token& t : separarEnTokens(lineas[m], (int)m + 1))
                if (t.tipo != "comentario") codigoDe[m].push_back(t);
            const std::vector<Token>& c = codigoDe[m];
            if (c.size() >= 2 && c[0].valor == "usar"  && c[1].valor == "fracg") activo = true;
            if (c.size() >= 2 && c[0].valor == "dejar" && c[1].valor == "fracg") activo = false;
            fracgActivo[m] = activo;
        }
    }

    // Que tipo necesita un valor:
    //   un numero escrito: 0 a 6 decimales -> float,  7 o mas -> double
    //   una cuenta: float  (double si esta activo "usar fracg")
    auto tipoDeValor = [](const std::vector<Token>& v, bool conFracg) -> std::string {
        size_t i = 0;
        if (!v.empty() && (v[0].valor == "-" || v[0].valor == "+")) i = 1;
        if (v.size() == i + 1 && v[i].tipo == "numero") {
            size_t punto = v[i].valor.find('.');
            size_t decimales = (punto == std::string::npos) ? 0 : v[i].valor.size() - punto - 1;
            return decimales >= 7 ? "double" : "float";
        }
        return conFracg ? "double" : "float";
    };

    // fracc x  (sin valor): se mira la primera vez que x recibe algo mas abajo
    auto tipoMasAbajo = [&](const std::string& nombre, size_t desde) -> std::string {
        for (size_t m = desde + 1; m < codigoDe.size(); m++) {
            const std::vector<Token>& c = codigoDe[m];
            if (c.empty()) continue;
            if (c[0].valor == "preguntar" && c.size() >= 5 && c[4].valor == nombre)
                return "double";             // no se sabe que va a escribir la persona
            if (c.size() >= 3 && c[0].valor == nombre && c[1].valor == "=") {
                std::vector<Token> valor(c.begin() + 2, c.end());
                if (!valor.empty() && valor.back().valor == ";") valor.pop_back();
                return tipoDeValor(valor, fracgActivo[m]);
            }
            if (c.size() >= 2 && c[0].valor == nombre
                && (c[1].valor == "+=" || c[1].valor == "-=" || c[1].valor == "*=" || c[1].valor == "/="))
                return fracgActivo[m] ? "double" : "float";
        }
        return "float";                      // nunca recibe nada
    };

    for (size_t n = 0; n < lineas.size(); n++) {
        int numLinea = (int)n + 1;
        const std::string& linea = lineas[n];
        std::vector<Token> tokens = separarEnTokens(linea, numLinea);

        // Tokens "de verdad" (sin contar el comentario)
        std::vector<Token> codigo;
        for (const Token& t : tokens)
            if (t.tipo != "comentario") codigo.push_back(t);

        // Cada linea es una instruccion: lo de "mostrar //" no pasa a la siguiente
        modoFlujo = "";

        // ---- Linea vacia o solo comentario: se copia ----
        if (codigo.empty()) {
            std::string res = "";
            for (const Token& t : tokens)
                res += t.espacioAntes + "//" + t.valor;
            salida.push_back(res);
            seccion.push_back(dentroFuncion ? "funcion" : (yaHayCodigo ? "main" : "cabecera"));
            continue;
        }

        int sangria = contarSangria(linea);

        // ---- Linea que es solo ':'  ->  cierre de bloque  } ----
        if (codigo.size() == 1 && codigo[0].valor == ":") {
            if (sangriaBloques.empty())
                error(numLinea, "hay un ':' de cierre pero no hay ningun bloque abierto");
            if (sangria != sangriaBloques.back())
                error(numLinea, "el ':' de cierre debe tener la misma sangria que la linea "
                                + std::to_string(lineaBloques.back()) + " donde se abrio el bloque");
            sangriaBloques.pop_back();
            lineaBloques.pop_back();
            tipoBloques.pop_back();
            modoFlujo = "";

            std::string res = codigo[0].espacioAntes + "}";
            for (const Token& t : tokens)
                if (t.tipo == "comentario") res += t.espacioAntes + "//" + t.valor;
            salida.push_back(res);
            seccion.push_back(dentroFuncion ? "funcion" : "main");
            if (sangriaBloques.empty()) dentroFuncion = false;   // se cerro la funcion
            continue;
        }

        // ---- Linea que empieza con ':' y sigue con 'sino'  ->  } else ... ----
        //      : sino :                ->  } else {
        //      : sino cumplir (...) :  ->  } else if (...) {
        std::string cierreAntes = "";
        if (codigo[0].valor == ":") {
            if (codigo[1].valor != "sino")
                error(numLinea, "el ':' de cierre debe ir solo en su linea "
                                "(solo se puede juntar con sino:  ': sino :'  o  ': sino cumplir (...) :')");
            if (sangriaBloques.empty())
                error(numLinea, "hay un ':' de cierre pero no hay ningun bloque abierto");
            if (sangria != sangriaBloques.back())
                error(numLinea, "el ':' de cierre debe tener la misma sangria que la linea "
                                + std::to_string(lineaBloques.back()) + " donde se abrio el bloque");
            sangriaBloques.pop_back();
            lineaBloques.pop_back();
            tipoBloques.pop_back();
            modoFlujo = "";

            cierreAntes = tokens[0].espacioAntes + "}";
            tokens.erase(tokens.begin());
            codigo.erase(codigo.begin());
        }

        // ---- Revisar sangria dentro de un bloque ----
        if (!sangriaBloques.empty() && sangria <= sangriaBloques.back())
            error(numLinea, "falta sangria: esta linea esta dentro del bloque abierto en la linea "
                            + std::to_string(lineaBloques.back())
                            + " (o a ese bloque le falta su ':' de cierre)");

        // ---- El ';' del final no se escribe: el traductor lo pone solito ----
        if (codigo.back().valor == ";")
            error(numLinea, "no se escribe ';' al final de la linea, el traductor lo pone solito");

        // ---- agregar X  ->  #include <...> ----
        if (codigo[0].valor == "agregar") {
            if (codigo.size() != 2 || codigo[1].tipo != "palabra")
                error(numLinea, "se escribe asi: agregar texto   (sin ';')");
            std::string nombre = codigo[1].valor;
            // ---- agregar avanzado: desbloquea lo tecnico (no es un #include) ----
            //      repetir (numen i = 0; i < 3; i++) :     si (vida == 3) :     ect >> x
            if (nombre == "avanzado") {
                activadas.insert(nombre);
                std::string res = codigo[0].espacioAntes + "// agregar avanzado";
                for (const Token& t : tokens)
                    if (t.tipo == "comentario") res += t.espacioAntes + "//" + t.valor;
                salida.push_back(res);
                seccion.push_back("cabecera");
                continue;
            }
            if (!bibliotecas.count(nombre))
                error(numLinea, "no existe la biblioteca '" + nombre + "'");
            // ---- agregar texto / agregar anotar: se aceptan pero no hacen nada ----
            if (automaticas.count(nombre)) {
                std::string res = codigo[0].espacioAntes + "// agregar " + nombre;
                for (const Token& t : tokens)
                    if (t.tipo == "comentario") res += t.espacioAntes + "//" + t.valor;
                salida.push_back(res);
                seccion.push_back("cabecera");
                continue;
            }
            activadas.insert(nombre);

            std::string res = codigo[0].espacioAntes + "#include " + bibliotecas[nombre];
            for (const Token& t : tokens)
                if (t.tipo == "comentario") res += t.espacioAntes + "//" + t.valor;
            salida.push_back(res);
            seccion.push_back("cabecera");
            continue;
        }

        // ---- usar fracg / dejar fracg ----
        //   entre los dos, las cuentas que se guardan en fracc son double
        if ((codigo[0].valor == "usar" || codigo[0].valor == "dejar")
            && codigo.size() >= 2 && codigo[1].tipo == "palabra") {
            bool bienEscrito = codigo[1].valor == "fracg"
                               && (codigo.size() == 2 || (codigo.size() == 3 && codigo[2].valor == ";"));
            if (!bienEscrito)
                error(numLinea, "se escribe asi:  " + codigo[0].valor + " fracg");
            if (activadas.count("avanzado"))
                error(numLinea, "con agregar avanzado no se usa '" + codigo[0].valor
                                + " fracg': fracc es float y para double escribe fracg");
            if (codigo[0].valor == "usar") {
                if (usandoFracg) error(numLinea, "ya escribiste 'usar fracg' antes (falta 'dejar fracg')");
                usandoFracg = true;
            } else {
                if (!usandoFracg) error(numLinea, "'dejar fracg' va despues de 'usar fracg'");
                usandoFracg = false;
            }
            std::string res = cierreAntes + codigo[0].espacioAntes + "// " + codigo[0].valor + " fracg";
            for (const Token& t : tokens)
                if (t.tipo == "comentario") res += t.espacioAntes + "//" + t.valor;
            salida.push_back(res);
            seccion.push_back(dentroFuncion ? "funcion" : (yaHayCodigo ? "main" : "cabecera"));
            continue;
        }

        // ---- fracc automatico (sin avanzado) ----
        //   fracc x = 3.5        ->  float x = 3.5;
        //   fracc x = 3.1415926  ->  double x = 3.1415926;
        //   fracc y = 15 / 56    ->  float y = 15 / (float) 56;   (la division da 0.267857, no 0)
        std::string tipoFraccLinea = "float";   // lo que vale "fracc" en esta linea
        std::string castDivision = "";          // se pone despues de cada '/'
        if (!activadas.count("avanzado")) {
            bool esFuncion = codigo.size() >= 3 && codigo[2].valor == "(";
            if (codigo[0].valor == "fracc" && codigo.size() >= 2
                && (codigo[1].tipo == "palabra" || codigo[1].tipo == "especial") && !esFuncion) {
                // Separar las variables:  fracc a = 1.5, b
                std::vector<std::string> nombres;
                size_t i = 1;
                size_t fin = codigo.size();
                if (codigo.back().valor == ";" || codigo.back().valor == ":") fin--;
                while (i < fin) {
                    std::string nombre = codigo[i].valor;
                    nombres.push_back(nombre);
                    std::vector<Token> valor;
                    size_t j = i + 1;
                    // array:  fracc notas[3] = {...}   se salta el [3]
                    if (j < fin && codigo[j].valor == "[") {
                        int dc = 0;
                        for (; j < fin; j++) {
                            if (codigo[j].valor == "[") dc++;
                            if (codigo[j].valor == "]") { dc--; if (dc == 0) { j++; break; } }
                        }
                    }
                    bool tieneValor = (j < fin && codigo[j].valor == "=");
                    if (tieneValor) j++;
                    int d = 0;
                    for (; j < fin; j++) {
                        if (codigo[j].valor == "(" || codigo[j].valor == "{" || codigo[j].valor == "[") d++;
                        if (codigo[j].valor == ")" || codigo[j].valor == "}" || codigo[j].valor == "]") d--;
                        if (codigo[j].valor == "," && d == 0) break;
                        valor.push_back(codigo[j]);
                    }
                    std::string tipo = tieneValor ? tipoDeValor(valor, usandoFracg) : tipoMasAbajo(nombre, n);
                    // {1.5, 3.123456789}: si al menos un numero es double, todo el array es double
                    if (tieneValor && !valor.empty() && valor[0].valor == "{" && valor.back().valor == "}") {
                        tipo = "float";
                        std::vector<Token> uno;
                        int dv = 0;
                        for (size_t m = 1; m < valor.size(); m++) {
                            const std::string& v = valor[m].valor;
                            bool corta = (m == valor.size() - 1) || (v == "," && dv == 0);
                            if (corta) {
                                if (!uno.empty() && tipoDeValor(uno, usandoFracg) == "double") tipo = "double";
                                uno.clear();
                                continue;
                            }
                            if (v == "(" || v == "{" || v == "[") dv++;
                            if (v == ")" || v == "}" || v == "]") dv--;
                            uno.push_back(valor[m]);
                        }
                    }
                    if (tipo == "double") tipoFraccLinea = "double";
                    i = j + 1;
                }
                for (const std::string& nombre : nombres) {
                    tipoReal[nombre] = tipoFraccLinea;
                    variablesFracc.insert(nombre);
                }
                castDivision = "(" + tipoFraccLinea + ")";
            }
            // y = 15 / 56   donde y es fracc:  la division tambien se arregla
            //   notas[0] = 1 / 3  (una cajita de un array):  el signo va despues del ]
            size_t signo = 1;
            if (codigo.size() >= 2 && codigo[1].valor == "[") {
                int d = 0;
                for (size_t j = 1; j < codigo.size(); j++) {
                    if (codigo[j].valor == "[") d++;
                    if (codigo[j].valor == "]") { d--; if (d == 0) { signo = j + 1; break; } }
                }
            }
            if (codigo.size() > signo && variablesFracc.count(codigo[0].valor)
                && (codigo[signo].valor == "=" || codigo[signo].valor == "+=" || codigo[signo].valor == "-="
                    || codigo[signo].valor == "*=" || codigo[signo].valor == "/="))
                castDivision = "(" + tipoReal[codigo[0].valor] + ")";
        }

        // ---- El ';' del final lo pone el traductor ----
        // Si la linea no termina en ':', el traductor le pone el ';'
        std::string ultimo = codigo.back().valor;
        bool ponerPuntoYComa = (ultimo != ";" && ultimo != ":");
        size_t ultimoCodigo = 0;          // posicion del ultimo token que no es comentario
        for (size_t k = 0; k < tokens.size(); k++)
            if (tokens[k].tipo != "comentario") ultimoCodigo = k;

        // ---- ¿Esta linea crea una funcion?  (para el main automatico) ----
        //      nulo saludar() :      numen sumar(numen a, numen b) :
        bool empiezaFuncion = cierreAntes == "" && sangriaBloques.empty() && sangria == 0
                              && codigo.size() >= 4
                              && tiposFuncion.count(codigo[0].valor)
                              && codigo[1].tipo == "palabra"
                              && codigo[2].valor == "("
                              && ultimo == ":";

        // ---- caso 1 :   ->  case 1:        por defecto :   ->  default: ----
        //      van dentro de  en caso de  y no abren bloque (no llevan ':' de cierre)
        bool esCaso = codigo[0].valor == "caso";
        bool esPorDefecto = codigo[0].valor == "por" && codigo.size() >= 2 && codigo[1].valor == "defecto";
        if (esCaso || esPorDefecto) {
            std::string nombre = esCaso ? "caso" : "por defecto";
            if (cierreAntes != "")
                error(numLinea, "'" + nombre + "' no va despues de ':'");
            if (tipoBloques.empty() || tipoBloques.back() != "en caso de")
                error(numLinea, "'" + nombre + "' va dentro de  en caso de ... :");
            std::string res = codigo[0].espacioAntes;
            if (esCaso) {
                if (codigo.size() < 3 || ultimo != ":")
                    error(numLinea, "se escribe asi:  caso 1 :");
                res += "case";
                for (size_t k = 1; k + 1 < codigo.size(); k++) {
                    if (codigo[k].valor == ":")
                        error(numLinea, "se escribe asi:  caso 1 :");
                    res += codigo[k].espacioAntes + codigo[k].valor;
                }
                res += ":";
            } else {
                if (codigo.size() != 3 || ultimo != ":")
                    error(numLinea, "se escribe asi:  por defecto :");
                res += "default:";
            }
            for (const Token& t : tokens)
                if (t.tipo == "comentario") res += t.espacioAntes + "//" + t.valor;
            salida.push_back(res);
            seccion.push_back(dentroFuncion ? "funcion" : "main");
            yaHayCodigo = true;
            continue;
        }

        // ---- preguntar "texto" guardar (variable) ----
        //      ->  std::cout << "texto"; std::cin >> variable;
        if (codigo[0].valor == "preguntar") {
            // guardar (puntos[i]):  lo que esta entre [ ] se copia
            std::string cajita = "";
            if (codigo.size() >= 9 && codigo[5].valor == "[" && codigo[codigo.size() - 2].valor == "]"
                && codigo.back().valor == ")") {
                for (size_t j = 5; j + 1 < codigo.size(); j++) {
                    if (codigo[j].tipo == "especial" && !especiales.count(codigo[j].valor))
                        error(numLinea, "la variable especial '#" + codigo[j].valor
                                        + "' no existe, primero creala, por ejemplo:  numen #" + codigo[j].valor);
                    cajita += (j == 5 ? "" : codigo[j].espacioAntes) + codigo[j].valor;
                }
                codigo.erase(codigo.begin() + 5, codigo.end() - 1);
            }
            bool bienEscrito = (codigo.size() == 6 || (codigo.size() == 7 && codigo[6].valor == ";"))
                               && codigo[1].tipo == "texto"
                               && codigo[2].valor == "guardar"
                               && codigo[3].valor == "("
                               && (codigo[4].tipo == "palabra" || codigo[4].tipo == "especial")
                               && codigo[5].valor == ")";
            if (!bienEscrito)
                error(numLinea, "se escribe asi:  preguntar \"Cual es tu nombre? \" guardar (nombre)"
                                "  o  guardar (puntos[0])");
            usadas.insert("texto");
            std::string nombre = codigo[4].valor;
            if (codigo[4].tipo == "especial" && !especiales.count(nombre))
                error(numLinea, "la variable especial '#" + nombre + "' no existe, primero creala, por ejemplo:  numen #"
                                + nombre);
            if (!variables.count(nombre))
                error(numLinea, "la variable '" + nombre + "' no existe, primero creala, por ejemplo:  anotar "
                                + nombre);

            std::string res = cierreAntes + codigo[0].espacioAntes + "std::cout << " + codigo[1].valor
                              + "; std::cin >> " + nombre + cajita + ";";
            for (const Token& t : tokens)
                if (t.tipo == "comentario") res += t.espacioAntes + "//" + t.valor;
            salida.push_back(res);
            seccion.push_back(dentroFuncion ? "funcion" : "main");
            yaHayCodigo = true;
            continue;
        }

        // ---- mostrar "Tienes " (vida) " vidas" ren ----
        //      ->  std::cout << "Tienes " << (vida) << " vidas" << std::endl;
        // Cada cosa que se muestra es: un "texto", algo entre ( ), ren, logicalfa o nologicalfa.
        // Antes de cada una el traductor pone el <<
        std::set<size_t> ponerFlechas;
        std::set<size_t> masDecimales;      // ( ... ) con un double: empieza std::setprecision(15)
        std::set<size_t> finMasDecimales;   // y aqui vuelve a std::setprecision(6)
        if (codigo[0].valor == "mostrar") {
            std::string ejemploMostrar = "  mostrar \"Tienes \" (vida) \" vidas\" ren";
            size_t primero = 0;
            while (tokens[primero].tipo == "comentario") primero++;
            size_t finMostrar = (ultimo == ";") ? ultimoCodigo : ultimoCodigo + 1;
            if (finMostrar == primero + 1)
                error(numLinea, "despues de mostrar escribe lo que quieres mostrar:  mostrar \"hola\"");
            size_t k = primero + 1;
            while (k < finMostrar) {
                const Token& t = tokens[k];
                if (t.tipo == "texto" || (t.tipo == "palabra"
                    && (t.valor == "ren" || t.valor == "logicalfa" || t.valor == "nologicalfa"))) {
                    ponerFlechas.insert(k);
                    k++;
                } else if (t.valor == "(") {
                    ponerFlechas.insert(k);
                    int d = 0;
                    size_t j = k;
                    for (; j < finMostrar; j++) {
                        if (tokens[j].valor == "(") d++;
                        if (tokens[j].valor == ")") { d--; if (d == 0) break; }
                    }
                    if (j >= finMostrar)
                        error(numLinea, "falta cerrar el parentesis ) en mostrar");
                    if (j == k + 1)
                        error(numLinea, "los parentesis estan vacios, escribe algo adentro:  mostrar (vida)");
                    // Si adentro hay una variable double: se ensenan todos los decimales
                    for (size_t m = k + 1; m < j; m++)
                        if (((tokens[m].tipo == "palabra" && !traducciones.count(tokens[m].valor))
                             || tokens[m].tipo == "especial") && tipoReal.count(tokens[m].valor)
                            && tipoReal[tokens[m].valor] == "double") {
                            masDecimales.insert(k);
                            finMasDecimales.insert(j);
                            necesitaIomanip = true;
                            break;
                        }
                    k = j + 1;
                } else {
                    error(numLinea, "en mostrar las variables y las cuentas van entre parentesis, '" + t.valor
                                    + "' esta afuera. Se escribe asi:" + ejemploMostrar);
                }
            }
        }

        // Condiciones sin parentesis:  si vida > 10 :  ->  if (vida > 10) {
        // el traductor pone "(" en abrirParen y ")" antes del ':' en cerrarParen
        size_t abrirParen = std::string::npos;
        size_t cerrarParen = std::string::npos;
        int profundidadLinea = profundidad;   // para las comas de  numen a = 1, b = 2

        // ---- Linea normal: traducir token por token ----
        std::string res = cierreAntes;
        for (size_t k = 0; k < tokens.size(); k++) {
            const Token& t = tokens[k];
            std::string traducido = t.valor;

            if (t.tipo == "comentario") {
                traducido = "//" + t.valor;
            }
            else if (t.tipo == "especial") {
                // ---- #y: se crea despues de un tipo (numen #y) o ya debe existir ----
                bool crea = k > 0 && ((tiposFuncion.count(tokens[k - 1].valor) && tokens[k - 1].valor != "nulo")
                                      || (tokens[k - 1].valor == "," && tiposFuncion.count(codigo[0].valor)
                                          && profundidad == profundidadLinea));
                if (crea) especiales.insert(t.valor);
                else if (!especiales.count(t.valor))
                    error(numLinea, "la variable especial '#" + t.valor + "' no existe, primero creala, por ejemplo:  numen #"
                                    + t.valor + " = 5");
            }
            else if (t.tipo == "palabra") {
                // ¿Esta activada su biblioteca?
                if (necesita.count(t.valor) && automaticas.count(necesita[t.valor]))
                    usadas.insert(necesita[t.valor]);
                else if (necesita.count(t.valor) && !activadas.count(necesita[t.valor]))
                    error(numLinea, "para usar '" + t.valor + "' primero escribe: agregar "
                                    + necesita[t.valor]);

                // ---- iniciar: solo con agregar avanzado ----
                if (t.valor == "iniciar") {
                    if (!activadas.count("avanzado"))
                        error(numLinea, "no se escribe 'iniciar': el traductor arma el programa solito"
                                        "  (con agregar avanzado si se puede usar)");
                    hayIniciar = true;
                }

                // ---- Guardar las variables que se crean:  numen vueltas = 3 ----
                if (tiposFuncion.count(t.valor) && t.valor != "nulo"
                    && k < ultimoCodigo && (tokens[k + 1].tipo == "palabra" || tokens[k + 1].tipo == "especial"))
                    variables[tokens[k + 1].valor] = t.valor;

                // ---- ect solo en avanzado (lo normal es preguntar) ----
                if (t.valor == "ect" && !activadas.count("avanzado"))
                    error(numLinea, "para usar 'ect' primero escribe: agregar avanzado"
                                    "  (o usa:  preguntar \"...\" guardar (variable))");

                if (t.valor == "preguntar")
                    error(numLinea, "preguntar va al principio de la linea:  preguntar \"...\" guardar (variable)");

                // ---- repetir ----
                if (t.valor == "repetir") {
                    if (k < ultimoCodigo && tokens[k + 1].valor == "(") {
                        // repetir (numen i = 0; i < 3; i++) :   ->  for (...) {
                        if (!activadas.count("avanzado"))
                            error(numLinea, "para usar repetir (...) primero escribe: agregar avanzado"
                                            "  (o usa:  repetir 5 veces :)");
                        traducido = "for";
                    } else {
                        // repetir 5 veces :   ->  for (int luxem_vuelta_N = 0; luxem_vuelta_N < 5; luxem_vuelta_N++) {
                        // repetir 5 veces con i :  ->  for (int i = 0; i < 5; i++) {
                        bool conContador = codigo.size() == 6 && codigo[3].valor == "con"
                                           && (codigo[4].tipo == "palabra" || codigo[4].tipo == "especial");
                        if (k != 0 || (codigo.size() != 4 && !conContador) || codigo[2].valor != "veces"
                            || codigo.back().valor != ":")
                            error(numLinea, "se escribe asi:  repetir 5 veces :   o   repetir 5 veces con i :");
                        const Token& cuantas = tokens[k + 1];
                        if (cuantas.tipo == "numero") {
                            if (cuantas.valor.find('.') != std::string::npos)
                                error(numLinea, "repetir necesita un numero entero (sin decimales)");
                        } else if (cuantas.tipo == "palabra" || cuantas.tipo == "especial") {
                            if (!variables.count(cuantas.valor))
                                error(numLinea, "la variable '" + cuantas.valor + "' no existe, primero creala, por ejemplo:  numen "
                                                + cuantas.valor + " = 5");
                            if (variables[cuantas.valor] != "numen")
                                error(numLinea, "repetir necesita un numero entero: '" + cuantas.valor
                                                + "' es " + variables[cuantas.valor] + ", tiene que ser numen");
                        } else {
                            error(numLinea, "se escribe asi:  repetir 5 veces :");
                        }
                        std::string v = "luxem_vuelta_" + std::to_string(numLinea);
                        if (conContador) {
                            v = codigo[4].valor;
                            if (codigo[4].tipo == "palabra" && traducciones.count(v))
                                error(numLinea, "'" + v + "' no se puede usar como nombre del contador"
                                                " (es una palabra de Luxem): usa otro nombre o ponle #:  #" + v);
                            if (codigo[4].tipo == "especial") especiales.insert(v);
                            variables[v] = "numen";
                        }
                        res += t.espacioAntes + "for (int " + v + " = 0; " + v + " < " + cuantas.valor
                               + "; " + v + "++)";
                        k += conContador ? 4 : 2;   // ya se usaron el numero y "veces" (y "con i"); sigue el ':'
                        continue;
                    }
                }

                // ---- en caso de opcion :   ->  switch (opcion) { ----
                if (t.valor == "en" && k == 0 && codigo.size() >= 2 && codigo[1].valor == "caso") {
                    std::string ejemplo = "en caso de opcion :";
                    if (codigo.size() < 3 || codigo[2].valor != "de")
                        error(numLinea, "se escribe asi:  " + ejemplo);
                    if (codigo.size() == 3 || codigo[3].valor == ":")
                        error(numLinea, "falta la variable, se escribe asi:  " + ejemplo);
                    if (ultimo != ":")
                        error(numLinea, "al final va ':'  ->  " + ejemplo);
                    size_t ini = 3;
                    if (tokens[ini].valor == "(") {
                        int d = 0;
                        size_t cierre = ini;
                        for (size_t j = ini; j < ultimoCodigo; j++) {
                            if (tokens[j].valor == "(") d++;
                            if (tokens[j].valor == ")") { d--; if (d == 0) { cierre = j; break; } }
                        }
                        if (cierre == ultimoCodigo - 1 && !activadas.count("avanzado"))
                            error(numLinea, "para escribirlo entre parentesis primero escribe: agregar avanzado"
                                            "  (o escribelo sin parentesis:  " + ejemplo + ")");
                        if (cierre == ultimoCodigo - 1) ini = std::string::npos;   // ya trae sus ( )
                    }
                    if (ini != std::string::npos) {
                        abrirParen = 3;
                        cerrarParen = ultimoCodigo;
                    }
                    res += t.espacioAntes + "switch";
                    k += 2;   // ya se usaron "caso" y "de"
                    continue;
                }
                if (t.valor == "caso" || (t.valor == "por" && k < ultimoCodigo && tokens[k + 1].valor == "defecto"))
                    error(numLinea, "'" + std::string(t.valor == "caso" ? "caso" : "por defecto")
                                    + "' va al principio de la linea:  caso 1 :");

                // ---- terminar: sale de  en caso de, mientras o repetir ----
                if (t.valor == "terminar") {
                    bool dentro = false;
                    for (const std::string& b : tipoBloques)
                        if (b != "") dentro = true;
                    if (!dentro)
                        error(numLinea, "'terminar' solo va dentro de  en caso de, mientras o repetir");
                }

                if (t.valor == "mostrar" && k != 0)
                    error(numLinea, "mostrar va al principio de la linea:  mostrar \"hola\"");

                // ---- else if: se escribe "sino cumplir" ----
                bool despuesDeSino = (k > 0 && tokens[k - 1].valor == "sino");
                if (t.valor == "si" && despuesDeSino)
                    error(numLinea, "error de sintaxis: en Luxem se escribe sino cumplir (no sino si)");
                if (t.valor == "cumplir") {
                    if (!despuesDeSino)
                        error(numLinea, "'cumplir' solo va despues de sino:  sino cumplir (...) :");
                    traducido = "if";
                }

                // ---- Condicion de si / sino cumplir / mientras ----
                //   si vida > 10 :      ->  if (vida > 10) {
                //   si (vida > 10) :    ->  solo con "agregar avanzado"
                if ((t.valor == "si" && !despuesDeSino) || t.valor == "cumplir" || t.valor == "mientras") {
                    std::string ejemplo = (t.valor == "cumplir" ? "sino cumplir" : t.valor) + " vida > 10 :";
                    size_t ini = k + 1;
                    if (k == ultimoCodigo || tokens[ini].valor == ":")
                        error(numLinea, "falta la condicion, se escribe asi:  " + ejemplo);
                    bool terminaEnBloque = (ultimo == ":");
                    size_t fin = terminaEnBloque ? ultimoCodigo : ultimoCodigo + 1;   // donde termina la condicion
                    bool entreParentesis = false;
                    if (tokens[ini].valor == "(") {
                        int d = 0;
                        size_t cierre = ini;
                        for (size_t j = ini; j < fin; j++) {
                            if (tokens[j].valor == "(") d++;
                            if (tokens[j].valor == ")") { d--; if (d == 0) { cierre = j; break; } }
                        }
                        if (!terminaEnBloque || cierre == fin - 1) entreParentesis = true;
                    }
                    if (entreParentesis) {
                        if (!activadas.count("avanzado"))
                            error(numLinea, "para escribir la condicion entre parentesis primero escribe: agregar avanzado"
                                            "  (o escribela sin parentesis:  " + ejemplo + ")");
                    } else {
                        if (!terminaEnBloque)
                            error(numLinea, "al final de la condicion va ':'  ->  " + ejemplo);
                        abrirParen = ini;
                        cerrarParen = ultimoCodigo;
                    }
                }

                // ---- y / o / no  ->  && / || / ! ----
                if (t.valor == "y" || t.valor == "o" || t.valor == "no") {
                    bool esNombre = k > 0 && (tiposFuncion.count(tokens[k - 1].valor)
                                    || (tokens[k - 1].valor == "," && tiposFuncion.count(codigo[0].valor)
                                        && profundidad == profundidadLinea));
                    if (esNombre)
                        error(numLinea, "'" + t.valor + "' no se puede usar como nombre de variable"
                                        " (es una palabra de Luxem): usa otro nombre o ponle #:  numen #"
                                        + t.valor + " = 5");
                    // no: solo con logic
                    if (t.valor == "no" && k < ultimoCodigo && tokens[k + 1].tipo == "palabra"
                        && variables.count(tokens[k + 1].valor) && variables[tokens[k + 1].valor] != "logic")
                        error(numLinea, "'no' solo va con logic: '" + tokens[k + 1].valor + "' es "
                                        + variables[tokens[k + 1].valor]
                                        + "  (para comparar usa !=, por ejemplo:  si vida != 10 :)");
                }

                if (traducciones.count(t.valor)) traducido = traducciones[t.valor];

                // ---- fracc / fracg ----
                if (t.valor == "fracg") {
                    if (!activadas.count("avanzado"))
                        error(numLinea, "para usar 'fracg' primero escribe: agregar avanzado"
                                        "  (o usa fracc, que elige solito)");
                    if (k < ultimoCodigo && (tokens[k + 1].tipo == "palabra" || tokens[k + 1].tipo == "especial"))
                        tipoReal[tokens[k + 1].valor] = "double";
                }
                if (t.valor == "fracc" && k == 0) traducido = tipoFraccLinea;
            }
            else if (t.tipo == "simbolo") {
                // ---- &&  ||  ! : solo con agregar avanzado (lo normal es  y  o  no) ----
                if ((t.valor == "&&" || t.valor == "||" || t.valor == "!") && !activadas.count("avanzado"))
                    error(numLinea, "para usar '" + t.valor + "' primero escribe: agregar avanzado  (o usa:  "
                                    + std::string(t.valor == "&&" ? "y" : t.valor == "||" ? "o" : "no") + ")");
                if (t.valor == "/" && castDivision != "") traducido = "/ " + castDivision;
                else if (t.valor == "(") profundidad++;
                else if (t.valor == ")") profundidad--;
                else if (t.valor == "?") preguntas.push_back(profundidad);
                else if (t.valor == ",") {
                    // numen a = 1, b = 2   ->  b tambien es una variable
                    if (tiposFuncion.count(codigo[0].valor) && profundidad == profundidadLinea
                        && k < ultimoCodigo && (tokens[k + 1].tipo == "palabra" || tokens[k + 1].tipo == "especial"))
                        variables[tokens[k + 1].valor] = codigo[0].valor;
                }
                else if (t.valor == ";") modoFlujo = "";
                else if (t.valor == "//") {
                    if (!preguntas.empty() && preguntas.back() == profundidad) {
                        traducido = ":";                 //  cond ? a // b
                        preguntas.pop_back();
                    } else {
                        error(numLinea, "'//' solo se puede usar en  cond ? a // b");
                    }
                }
                else if (t.valor == ":") {
                    // Solo vale al final de la linea, para abrir un bloque
                    bool esUltimo = true;
                    for (size_t j = k + 1; j < tokens.size(); j++)
                        if (tokens[j].tipo != "comentario") esUltimo = false;
                    if (!esUltimo)
                        error(numLinea, "':' solo va al final de la linea para abrir un bloque "
                                        "(en el operador ? se usa //)");
                    traducido = "{";
                    sangriaBloques.push_back(sangria);
                    lineaBloques.push_back(numLinea);
                    if (codigo[0].valor == "en" && codigo.size() >= 2 && codigo[1].valor == "caso")
                        tipoBloques.push_back("en caso de");
                    else if (codigo[0].valor == "repetir" || codigo[0].valor == "mientras")
                        tipoBloques.push_back(codigo[0].valor);
                    else
                        tipoBloques.push_back("");
                    modoFlujo = "";
                }
            }
            if (ponerFlechas.count(k)) res += " <<";
            if (masDecimales.count(k)) res += " std::setprecision(15) <<";
            if (k == cerrarParen) res += ")";
            if (k == abrirParen) res += t.espacioAntes + "(" + traducido;
            else                 res += t.espacioAntes + traducido;
            if (finMasDecimales.count(k)) res += " << std::setprecision(6)";
            if (k == ultimoCodigo && ponerPuntoYComa) res += ";";
        }
        salida.push_back(res);
        if (empiezaFuncion) dentroFuncion = true;
        seccion.push_back(dentroFuncion ? "funcion" : "main");
        if (dentroFuncion && sangriaBloques.empty()) dentroFuncion = false;   // ': sino' que cerro la funcion
        yaHayCodigo = true;
    }

    // ---- Al terminar, no puede quedar ningun bloque abierto ----
    if (!sangriaBloques.empty())
        error(lineaBloques.back(), "a este bloque le falta su ':' de cierre");

    // ---- Bibliotecas automaticas: van arriba de todo ----
    //   "#line 1" le dice a g++ que despues empieza la linea 1 de tu archivo
    std::vector<std::string> arriba;
    for (const std::string& b : automaticas)
        if (usadas.count(b)) arriba.push_back("#include " + bibliotecas[b]);
    if (necesitaIomanip) arriba.push_back("#include <iomanip>");     // para std::setprecision
    if (!arriba.empty()) {
        bibliotecasAutomaticas = true;
        arriba.push_back("#line 1");
    }

    // ---- Si el archivo tiene "iniciar", se queda tal cual ----
    if (hayIniciar) {
        arriba.insert(arriba.end(), salida.begin(), salida.end());
        return arriba;
    }
    mainAutomatico = true;

    // ---- Si NO tiene "iniciar": el traductor arma el main solito ----
    //   1) los agregar   2) las funciones   3) int main() { todo lo demas }
    // "#line N" le dice a g++ el numero de linea de tu archivo .lux,
    // asi los errores de g++ siguen mostrando tus numeros de linea.
    std::vector<std::string> final = arriba;
    int anterior = 0;                 // ultima linea de tu archivo que se puso
    auto poner = [&](const std::string& queSeccion, const std::string& sangriaExtra) {
        for (size_t i = 0; i < salida.size(); i++) {
            if (seccion[i] != queSeccion) continue;
            int num = (int)i + 1;
            if (num != anterior + 1) final.push_back("#line " + std::to_string(num));
            final.push_back(sangriaExtra + salida[i]);
            anterior = num;
        }
    };
    poner("cabecera", "");
    poner("funcion", "");
    final.push_back("int main() {");
    anterior = -1;                    // la linea de arriba no es tuya: hace falta "#line"
    poner("main", "    ");
    final.push_back("}");
    return final;
}

// ---------------------------------------------------------------------
// 7) MAIN: leer archivo, traducir, guardar .cpp
// ---------------------------------------------------------------------
int main(int argc, char* argv[]) {
    if (argc != 2) {
        std::cout << "Uso: luxem programa.lux" << std::endl;
        return 1;
    }

    std::string entrada = argv[1];

    // Nombre del archivo de salida: mismo nombre pero con .cpp
    std::string base = entrada;
    size_t barra = base.find_last_of("/\\");
    size_t punto = base.find_last_of('.');
    if (punto != std::string::npos && (barra == std::string::npos || punto > barra))
        base = base.substr(0, punto);
    std::string salidaNombre = base + "_traducido.cpp";

    if (salidaNombre == entrada) {
        std::cerr << "Error: el archivo de entrada no puede ser un .cpp" << std::endl;
        return 1;
    }

    // Leer todas las lineas
    std::ifstream archivo(entrada);
    if (!archivo) {
        std::cerr << "Error: no se pudo abrir '" << entrada << "'" << std::endl;
        return 1;
    }
    std::vector<std::string> lineas;
    std::string linea;
    while (std::getline(archivo, linea)) lineas.push_back(linea);
    archivo.close();

    // Traducir
    std::vector<std::string> resultado = traducir(lineas);

    // Guardar el .cpp
    std::ofstream salida(salidaNombre);
    if (!salida) {
        std::cerr << "Error: no se pudo crear '" << salidaNombre << "'" << std::endl;
        return 1;
    }
    for (const std::string& l : resultado) salida << l << "\n";
    salida.close();

    std::cout << "Listo! Se creo " << salidaNombre << std::endl;

    // Compilar con g++
    // std::system() ejecuta un comando como si lo escribieras en la terminal
#ifdef _WIN32
    std::string ejecutable = base + ".exe";
    std::string ejecutar = "\"" + ejecutable + "\"";
#else
    std::string ejecutable = base;
    std::string ejecutar = (base.find('/') == std::string::npos) ? "./" + base : base;
    ejecutar = "\"" + ejecutar + "\"";
#endif
    std::string compilar = "g++ -std=c++20 \"" + salidaNombre + "\" -o \"" + ejecutable + "\"";
    // Con el main automatico las lineas cambian de lugar en el .cpp:
    // g++ dice bien tu numero de linea, pero el pedazo de codigo que muestra
    // seria otro. Por eso se le pide que no lo muestre.
    if (mainAutomatico || bibliotecasAutomaticas) compilar += " -fno-diagnostics-show-caret";

    std::cout << "Compilando..." << std::endl;
    if (std::system(compilar.c_str()) != 0) {
        std::cerr << "g++ encontro errores (los numeros de linea son los de tu archivo)" << std::endl;
        return 1;
    }

    // Ejecutar el programa
    std::cout << "Ejecutando..." << std::endl;
    std::cout << "--------------------------------" << std::endl;
    std::system(ejecutar.c_str());
    return 0;
}
