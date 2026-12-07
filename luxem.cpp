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
//    Ejemplo:  imp // "hola" ;   tiene 4 tokens:
//    [imp] [//] ["hola"] [;]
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
    {"real",     "true"},
    {"cero",     "false"},
    {"si",       "if"},
    {"sino",     "else"},
    {"por",      "for"},
    {"mientras", "while"},
    {"rest",     "return"},
    {"nulo",     "void"},
    {"imp",      "std::cout"},
    {"ect",      "std::cin"},
    {"inl",      "std::endl"},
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
    {"imp",         "texto"},
    {"ect",         "texto"},
    {"inl",         "texto"},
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

// Palabras viejas que ya no existen  ->  palabra nueva
std::map<std::string, std::string> palabrasViejas = {
    {"text",     "texto"},
    {"escrit",   "anotar"},
    {"mates",    "calculo"},
    {"nume",     "numen"},
    {"decim",    "fracc"},
    {"decimg",   "fracg"},
    {"sin",      "logic"},
    {"ver",      "real"},
    {"fal",      "cero"},
    {"devol",    "rest"},
    {"retend",   "nulo"},
    {"gard",     "ect"},
    {"sinalfa",  "logicalfa"},
    {"nsinalfa", "nologicalfa"},
    {"clue",     "base"},
    {"elev",     "elevar"},
    {"raizc",    "rzcb"},
    {"hipot",    "htns"},
    {"valab",    "vlas"},
    {"redond",   "rdcn"},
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
            // ---- PALABRA: imp, pasajeros, si... ----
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

    // Bloques abiertos con ':'  (sangria y linea donde se abrieron)
    std::vector<int> sangriaBloques;
    std::vector<int> lineaBloques;

    // Para saber que significa cada '//'
    std::string modoFlujo = "";       // "<<" despues de imp, ">>" despues de ect
    int profundidad = 0;              // cuantos parentesis ( hay abiertos
    std::vector<int> preguntas;       // profundidad de cada '?' que espera su '//'

    for (size_t n = 0; n < lineas.size(); n++) {
        int numLinea = (int)n + 1;
        const std::string& linea = lineas[n];
        std::vector<Token> tokens = separarEnTokens(linea, numLinea);

        // Tokens "de verdad" (sin contar el comentario)
        std::vector<Token> codigo;
        for (const Token& t : tokens)
            if (t.tipo != "comentario") codigo.push_back(t);

        // ---- Linea vacia o solo comentario: se copia ----
        if (codigo.empty()) {
            std::string res = "";
            for (const Token& t : tokens)
                res += t.espacioAntes + "//" + t.valor;
            salida.push_back(res);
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
            modoFlujo = "";

            std::string res = codigo[0].espacioAntes + "}";
            for (const Token& t : tokens)
                if (t.tipo == "comentario") res += t.espacioAntes + "//" + t.valor;
            salida.push_back(res);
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

        // ---- "activar" ya no existe: ahora es "agregar" ----
        if (codigo[0].valor == "activar")
            error(numLinea, "'activar' ya no existe, ahora se escribe: agregar");

        // ---- agregar X  ->  #include <...> ----
        if (codigo[0].valor == "agregar") {
            if (codigo.size() != 2 || codigo[1].tipo != "palabra")
                error(numLinea, "se escribe asi: agregar texto   (sin ';')");
            std::string nombre = codigo[1].valor;
            if (palabrasViejas.count(nombre))
                error(numLinea, "error de sintaxis: '" + nombre + "' ya no existe, corrigelo por la palabra nueva: "
                                + palabrasViejas[nombre]);
            if (!bibliotecas.count(nombre))
                error(numLinea, "no existe la biblioteca '" + nombre + "'");
            activadas.insert(nombre);

            std::string res = codigo[0].espacioAntes + "#include " + bibliotecas[nombre];
            for (const Token& t : tokens)
                if (t.tipo == "comentario") res += t.espacioAntes + "//" + t.valor;
            salida.push_back(res);
            continue;
        }

        // ---- Revisar el ';' del final ----
        // Toda linea normal termina en ';', salvo las que abren un bloque con ':'
        std::string ultimo = codigo.back().valor;
        if (ultimo != ";" && ultimo != ":")
            error(numLinea, "falta el ';' al final de la linea");

        // ---- Linea normal: traducir token por token ----
        std::string res = cierreAntes;
        for (size_t k = 0; k < tokens.size(); k++) {
            const Token& t = tokens[k];
            std::string traducido = t.valor;

            if (t.tipo == "comentario") {
                traducido = "//" + t.valor;
            }
            else if (t.tipo == "palabra") {
                // ---- Palabras viejas que ya no existen ----
                if (palabrasViejas.count(t.valor))
                    error(numLinea, "error de sintaxis: '" + t.valor + "' ya no existe, corrigelo por la palabra nueva: "
                                    + palabrasViejas[t.valor]);

                // ¿Esta activada su biblioteca?
                if (necesita.count(t.valor) && !activadas.count(necesita[t.valor]))
                    error(numLinea, "para usar '" + t.valor + "' primero escribe: agregar "
                                    + necesita[t.valor]);

                // ---- "prin" ya no existe: ahora es "iniciar" ----
                if (t.valor == "prin")
                    error(numLinea, "'prin' ya no existe, ahora se escribe: iniciar");

                if (t.valor == "imp")  modoFlujo = "<<";
                if (t.valor == "ect")  modoFlujo = ">>";

                // ---- else if: se escribe "sino cumplir" ----
                bool despuesDeSino = (k > 0 && tokens[k - 1].valor == "sino");
                if (t.valor == "si" && despuesDeSino)
                    error(numLinea, "error de sintaxis: en Luxem se escribe sino cumplir (no sino si)");
                if (t.valor == "cumplir") {
                    if (!despuesDeSino)
                        error(numLinea, "'cumplir' solo va despues de sino:  sino cumplir (...) :");
                    traducido = "if";
                }

                if (traducciones.count(t.valor)) traducido = traducciones[t.valor];
            }
            else if (t.tipo == "simbolo") {
                if (t.valor == "=>") traducido = ">=";
                else if (t.valor == "=<") traducido = "<=";
                // Simbolos de C++ que en Luxem se escriben diferente
                else if (t.valor == ">=") error(numLinea, "error de sintaxis: en Luxem se escribe => (no >=)");
                else if (t.valor == "<=") error(numLinea, "error de sintaxis: en Luxem se escribe =< (no <=)");
                else if (t.valor == "<<" || t.valor == ">>")
                    error(numLinea, "error de sintaxis: en Luxem se escribe // (no " + t.valor + ")");
                else if (t.valor == "(") profundidad++;
                else if (t.valor == ")") profundidad--;
                else if (t.valor == "?") preguntas.push_back(profundidad);
                else if (t.valor == ";") modoFlujo = "";
                else if (t.valor == "//") {
                    if (!preguntas.empty() && preguntas.back() == profundidad) {
                        traducido = ":";                 //  cond ? a // b
                        preguntas.pop_back();
                    } else if (modoFlujo != "") {
                        traducido = modoFlujo;           //  imp // ...   o   ect // ...
                    } else {
                        error(numLinea, "'//' solo se puede usar con imp, ect o en  cond ? a // b");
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
                    modoFlujo = "";
                }
            }
            res += t.espacioAntes + traducido;
        }
        salida.push_back(res);
    }

    // ---- Al terminar, no puede quedar ningun bloque abierto ----
    if (!sangriaBloques.empty())
        error(lineaBloques.back(), "a este bloque le falta su ':' de cierre");

    return salida;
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
