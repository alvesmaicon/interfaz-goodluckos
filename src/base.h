// Interfaz: lanzador de juegos con varios estilos para goodluckOS.
// Declaraciones compartidas por todos los modulos.
#pragma once
#include <SDL2/SDL.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <functional>
#include <initializer_list>
#include <memory>
#include <string>
#include <vector>

constexpr int ANCHO = 640;
constexpr int ALTO  = 480;
#define INTERFAZ_VERSION "1.8"

// ---------------------------------------------------------------- color ---
struct Color { Uint8 r = 255, g = 255, b = 255, a = 255; };

inline Color rgb(Uint32 hex, float alfa = 1.f) {
    return { (Uint8)(hex >> 16), (Uint8)(hex >> 8), (Uint8)hex, (Uint8)std::lround(255 * std::clamp(alfa, 0.f, 1.f)) };
}
inline Color conAlfa(Color c, float alfa) {
    c.a = (Uint8)std::lround(c.a * std::clamp(alfa, 0.f, 1.f));
    return c;
}
inline Color mezcla(Color a, Color b, float t) {
    t = std::clamp(t, 0.f, 1.f);
    return { (Uint8)(a.r + (b.r - a.r) * t), (Uint8)(a.g + (b.g - a.g) * t),
             (Uint8)(a.b + (b.b - a.b) * t), (Uint8)(a.a + (b.a - a.a) * t) };
}
inline float lerp(float a, float b, float t) { return a + (b - a) * t; }

// -------------------------------------------------------------- dibujo ---
enum Icono {
    I_RELOJ, I_ESTRELLA, I_MANDO, I_PORTATIL, I_CARTUCHO, I_DISCO, I_ARCADE, I_REJILLA,
    I_ENGRANAJE, I_ENCENDIDO, I_REINICIAR, I_INTERFAZ, I_SOL, I_ALTAVOZ, I_INFO,
    I_FLECHA_IZQ, I_FLECHA_DER, I_TERMINAL, I_MONITOR, I_TODOS, I_MARCA, I_RAYO, I_LUPA, I_BORRAR, I_NUM_ICONOS
};
enum Alin { IZQ, CENTRO, DER };
// Sistemas con ilustracion propia (consolas.cpp). CON_OTRA: cualquier otro.
enum Consola { CON_GB, CON_GBC, CON_GBA, CON_NES, CON_SNES, CON_N64, CON_NDS, CON_MD, CON_SMS, CON_GG, CON_SCD, CON_DC,
               CON_PSX, CON_PSP, CON_PCE, CON_NEO, CON_CPS, CON_ARC, CON_DOS, CON_DOOM, CON_OTRA, N_CONSOLAS };

struct Arte {
    SDL_Texture* tex = nullptr;
    int w = 0, h = 0;
    bool alfa = false;      // tiene zonas transparentes (logotipo suelto)
    Uint32 listo = 0;       // instante en que termino de cargarse (para el fundido)
    bool logo() const { return alfa && w < 200 && h < 190; }      // suelto y pequeno; una caratula cuadrada queda en 192 x 192
};

namespace graf {
extern SDL_Renderer* R;
extern Uint32 ahora;        // reloj de la interfaz en ms (lo fija el bucle principal)
extern int llamadas;        // ordenes de dibujo enviadas en el cuadro en curso (para medir)

bool iniciar(SDL_Renderer* r);
void cerrar();
void finCuadro();

void rect(float x, float y, float w, float h, Color c);
void degradadoV(float x, float y, float w, float h, Color arriba, Color abajo);
void degradado4(float x, float y, float w, float h, Color ai, Color ad, Color bi, Color bd);
void rrect(float x, float y, float w, float h, float r, Color c);
void rborde(float x, float y, float w, float h, float r, int grosor, Color c);
void halo(float x, float y, float w, float h, float r, int ext, Color c);
void circulo(float cx, float cy, float r, Color c);
void anillo(float cx, float cy, float r, int grosor, Color c);
void icono(Icono i, float cx, float cy, float tam, Color c);
// Ilustracion de una consola encajada en el hueco (4:3). Se pinta una vez por tamano y queda en una textura.
void consola(int id, Color tinte, float x, float y, float w, float h, float alfa = 1, bool* cargando = nullptr);
float sdCaja(float px, float py, float hx, float hy, float r);     // distancias con signo, para dibujar por codigo
float sdSeg(float x, float y, float ax, float ay, float bx, float by, float r);
float sdPoli(float x, float y, const float* p, int n);

int  anchoTexto(const std::string& s, int px, bool negrita = false);
int  altoTexto(int px);
// Dibuja una linea; y es el borde superior. Con maxW recorta y pone puntos suspensivos.
int  texto(const std::string& s, float x, float y, int px, Color c, Alin a = IZQ, int maxW = 0, bool negrita = false);
std::vector<std::string> envolver(const std::string& s, int px, int maxW, int maxLineas, bool negrita = false);

// Caratulas: se decodifican en hilos aparte. Devuelve nullptr mientras no este lista.
const Arte* arte(const std::string& ruta);
bool arteFallo(const std::string& ruta);
int  artePendiente();
bool bombearArte();          // sube a la GPU lo ya decodificado; true si hubo novedades
void dibArte(const Arte* a, float x, float y, float w, float h, bool cubrir, float alfa);
}

// ------------------------------------------------------- segundo plano ---
// Todo lo que toca la tarjeta o espera a otro programa va aqui; el hilo que dibuja solo recoge resultados.
namespace fondo {
enum Carril { TARJETA, BIBLIOTECA, SISTEMA, VIDEO, N_CARRILES };
void pedir(Carril c, const char* que, std::function<void()> f);
bool esperar(Carril c, int ms);              // a que el carril quede libre; nunca desde el hilo que dibuja
void esperarTodo();                          // solo en las pruebas, para que cada paso acabe antes del siguiente
const char* atascada(int seg);               // tarea que lleva mas de ese tiempo, o nullptr
bool terminar(int ms);                       // acaba lo pendiente al salir; false si algo quedo atascado
}

// --------------------------------------------------------------- video ---
namespace video {
void abrir(std::vector<std::string> rutas);  // el primero que exista; se busca y se abre en segundo plano
void parar();                                // no espera: el ffmpeg se cierra en segundo plano
bool abierto();
bool terminado();                            // no quedan cuadros: se acabo, no hay video o no se pudo leer
bool bombear();                              // sube a la GPU el ultimo cuadro; true si hay que redibujar
const Arte* cuadro();                        // el que esta en la GPU, o nullptr
}

// ------------------------------------------------------------ catalogo ---
enum Interna { INT_NO = 0, INT_AJUSTES, INT_APAGAR, INT_REINICIAR, INT_CONSOLA };

struct Entrada {
    std::string nombre;      // nombre tal cual (clave, igual que en Puppy)
    std::string visible;     // nombre que se muestra
    std::string desc;
    std::string cmd;         // orden completa, o plantilla si viene de un [ARCHIVE]
    std::string ruta;        // fichero de la ROM (solo [ARCHIVE])
    std::string icono;
    std::string catOrig;     // categoria original del .puppy
    int archivo = -1;        // indice del [ARCHIVE] del que sale, o -1
    bool iconoResuelto = false;
    std::string arte;        // carpeta con sus imagenes propias (portada, banner...), o vacio
    bool terminal = false;
    Color color;
    Icono glifo = I_MANDO;
    std::string corto;       // etiqueta corta del sistema ("SNES")
    Interna interna = INT_NO;
    int consola = -1;        // ilustracion de su sistema (enum Consola), o -1 si no es de ninguno
    std::string destino;     // INT_CONSOLA: categoria en la que se entra al abrirla
    bool reciente = false;   // juego de consola abierto hace poco: lleva un reloj en su mosaico
    // Juego de un emulador: se ve en su consola, en Favoritos y en el buscador, no en las demas listas.
    bool rom() const { return consola >= 0 && interna != INT_CONSOLA; }
    std::string clave() const { return catOrig + "\t" + nombre; }
};

struct Categoria {
    std::string id, nombre, corto;
    Icono icono = I_REJILLA;
    Color color;
    std::vector<int> ents;   // indices en el vector global de entradas
    int sel = 0;
    int consola = -1;        // >= 0: es un sistema; no sale en la barra, se entra a el desde "Consolas"
    int recientes = 0;       // cuantas de las primeras entradas son sus ultimos abiertos, repetidos delante
};

namespace cat {
extern std::vector<Entrada> E;
extern std::vector<Categoria> C;
enum { RECIENTES = 0, FAVORITOS = 1, TODO = 2 };   // siempre existen, aunque esten vacias
extern unsigned gen;                         // numero de catalogo: cambia cada vez que se relee
extern std::vector<std::string> errores;     // lecturas fallidas del ultimo intento
extern bool completa;                        // el catalogo en uso se leyo entero
extern int ultimaCargaMs;
// La tarjeta se lee en segundo plano. Sin forzar, solo se relee si cambio la huella de las carpetas.
struct Lectura;
void pedir(const char* motivo, bool forzar, int avisar);
bool pedida();                               // hay una revision en marcha o sin recoger
bool leyendo();                              // y es una lectura entera que ya se hace notar
Lectura* recoger();                          // la revision terminada, o nullptr
struct Resultado { bool cambio = false, puesta = false, bien = true; int avisar = 0; std::string motivo; };
Resultado poner(Lectura* l);                 // la pone en uso; si alguna lectura fallo y habia catalogo, se conserva
bool recogerIconos();                        // true si llego la lista de portadas de alguna consola
int totalJuegos();                           // todo lo que hay, juegos de consola incluidos
std::string resumen();
const std::string& iconoDe(Entrada& e);      // "" si no tiene, o si aun no se sabe
bool iconoPendiente(const Entrada& e);       // se esta listando la carpeta de sus portadas
bool iconoBarato(const Entrada& e);          // saber su icono no obliga ahora a listar una carpeta
std::string arteDe(const Entrada& e, float w, float h);   // imagen propia mas parecida a ese hueco, o ""
std::string arteBanner(const Entrada& e);
std::vector<std::string> videosDe(const Entrada& e);      // donde puede estar su video, sin mirar la tarjeta
std::string ordenDe(const Entrada& e);
int buscar(const std::string& clave);
int buscarCategoria(const std::string& id);
}

// -------------------------------------------------------------- estado ---
struct Ajustes {
    std::string interfaz;    // "", "ps", "sw" o "puppy"
    bool swOscuro = false;
    int psColor = 0;
    bool animado = true;
    bool inicioRecientes = false;   // al encender: false abre la Biblioteca completa, true los Recientes
    int sonido = -1;                // -1 segun el estilo (los dos primeros, callados), 0 no, 1 bajo, 2 medio
    int idioma = -1;                // indice en kIdiomas; -1 si todavia no se eligio
    bool verFps = false;            // medidor de cuadros por segundo en una esquina
};

namespace estado {
extern Ajustes aj;
extern std::vector<std::string> recientes, favoritos;
extern std::atomic<bool> falloGuardar;       // algo no se pudo escribir; lo recoge el bucle principal
void cargar();
void guardarAjustes();       // escribir en la tarjeta va siempre en segundo plano
bool esFavorito(const std::string& clave);
void alternarFavorito(const std::string& clave);
void anotarReciente(const std::string& clave);
void aplicarListas();        // vuelca recientes y favoritos a sus categorias
void anotarBiblioteca(const std::string& motivo);   // deja constancia en biblioteca.log si la lista cambio
// Donde estaba el menu al abrir un juego, para volver al mismo sitio.
struct Posicion {
    std::string cat, clave;                  // categoria y entrada bajo el cursor
    bool rejilla = false, recientes = false; // recientes: el cursor estaba en los ultimos abiertos de la consola
    std::string vieneDe;                     // dentro de una consola: categoria desde la que se entro
    bool buscando = false;                   // se abrio desde el buscador, con este texto y este resultado
    std::string busca, hallado;
};
void guardarPosicion(const Posicion& p);
bool leerPosicion(Posicion& p);
const std::string& leerArranque();  // clave del juego que arranca al encender (como en Puppy)
void ponerArranque(const Entrada* e);
}

// ------------------------------------------------------------- idiomas ---
struct Idioma { const char* id; const char* nombre; const char* elige; };
constexpr int N_IDIOMAS = 6;
extern const Idioma kIdiomas[N_IDIOMAS];
int idiomaDe(const std::string& id);         // -1 si no existe
const char* TR(const char* es);               // el texto en el idioma elegido (la clave es el espanol)
std::string rellena(const char* plantilla, std::initializer_list<std::string> valores);   // "{}" por cada valor
std::string cuantosJuegos(int n);

// ------------------------------------------------------------- sistema ---
namespace sis {
std::string raiz(const std::string& ruta);   // antepone INTERFAZ_RAIZ en las pruebas
// Lo que mira el hilo que dibuja es lo ultimo que se leyo en segundo plano.
void pedirBateria();
int  bateria(bool* cargando);
void pedirVolumen();
bool novedad();                              // cambio el volumen o la bateria desde la ultima pregunta
std::string hora();
bool brillo(int* valor, int* max);
void ponerBrillo(int valor);
int  volumen();
bool comoApp();                              // instalada con el App Installer: se abre desde Puppy y se vuelve a el
void ponerVolumen(int v);
enum Apertura { AP_NADA, AP_ESPERA, AP_EXISTE, AP_FALTA, AP_ABIERTO, AP_FALLO };
void comprobar(const std::string& ruta);     // sigue en la tarjeta?  -> AP_EXISTE o AP_FALTA
void lanzar(const Entrada& e);               // guarda lo pendiente, suelta el sonido y se lo pide a appd -> AP_ABIERTO o AP_FALLO
Apertura apertura();                         // como va lo anterior
void apagar();
void reiniciar();
}

// ------------------------------------------------------------ vigilante ---
namespace vigia {
void en(const char* que);                    // que esta haciendo el bucle principal
void anotarTiron(const char* donde, const char* que, int ms);      // deja constancia en tirones.log
void iniciar();
void latir(int tema);                        // una vez por vuelta del bucle
void terminar();
}

// ------------------------------------------------------------------ app ---
enum Accion { A_NADA, A_ARRIBA, A_ABAJO, A_IZQ, A_DER, A_OK, A_ATRAS, A_FAV, A_OPC, A_AJUSTES, A_L, A_R, A_SELECTOR, A_BUSCAR, A_SALIR };
enum Capa { CAPA_NO, CAPA_AJUSTES, CAPA_SELECTOR, CAPA_MENU, CAPA_CONTROLES, CAPA_IDIOMA, CAPA_BUSCAR };

struct OpcionMenu { std::string texto; int id; Icono icono; };

struct App {
    int tema = 0;                 // indice en kTemas
    int cat = 0;
    Capa capa = CAPA_NO;
    bool salir = false;
    int codigoSalida = 0;

    float dt = 0;                 // segundos del cuadro
    float tAmbiente = 0;          // tiempo de las animaciones de fondo
    bool animando = false;        // algun valor sigue moviendose: pedir otro cuadro
    bool sucio = true;
    int repeticion = 0;           // cuantas veces seguidas se repitio la direccion mantenida
    bool guion = false;           // modo de pruebas con entrada guionizada
    bool verFps = false; int fps = 0, llamadasCuadro = 0;   // medidor opcional (Ajustes > Mostrar FPS)

    // Estilo PlayStation
    float psCat = 0, psSel = 0, psLista = 1;
    std::string fondoRuta, fondoQuiere; float fondoAlfa = 0; Uint32 fondoDesde = 0;
    std::string videoClave; float videoAlfa = 0; Uint32 videoDesde = 0;      // videoDesde: 0 si ya se abrio

    // Estilo Switch
    int swFoco = 0, swBoton = 0, swFila = 0;
    bool swRejilla = false;
    float swScroll = 0, swObj = 0, swRejScroll = 0, swRejObj = 0;

    // Estilos nuevos: cada uno usa estos valores a su manera (se ponen a cero al cambiar de estilo)
    int foco = 0;                 // zona con el foco (0 la principal)
    float an[4] = {0, 0, 0, 0};   // posiciones animadas

    // Capas
    int ajSel = 0; float ajScroll = 0;
    int idSel = 0;
    int selSel = 0; bool selObligado = false; float selScroll = 0;
    SDL_Texture* vista[9] = {}; bool vistaLista[9] = {}; bool vistaSucia = false; Uint32 vistaHecha = 0;
    std::string menuTitulo; std::vector<OpcionMenu> menu; int menuSel = 0; int menuDe = -1;
    float capaAlfa = 0;
    float nivelT = 1;             // de 0 a 1 tras entrar o salir de una consola (para animar el cambio)
    std::string vieneDe;          // categoria desde la que se entro a la consola: B vuelve a ella

    // Buscador (buscador.cpp)
    std::string busca;            // lo escrito
    std::vector<int> hallados;    // entradas que coinciden, las mejores primero
    int busSel = 0, busPrimera = 0;      // resultado elegido y primero a la vista
    int busFila = 1, busCol = 0;  // tecla elegida
    bool busLista = false;        // el foco esta en los resultados, no en el teclado
    unsigned busGen = 0;          // catalogo con el que se busco
    Uint32 busToque = 0;          // ultima pulsacion: mientras se escribe no se leen carpetas de portadas

    std::string aviso; Uint32 avisoHasta = 0;
    std::string abriendoIcono;
    std::string abriendo; Uint32 abriendoDesde = 0; bool abriendoSigue = false;      // sigue: falta comprobar que el fichero existe

    int bat = -1; bool cargando = false; std::string hora;

    Entrada* actual();            // entrada seleccionada en la categoria actual
};

struct Paleta {
    Color fondo, panel, texto, tenue, acento, resalte, linea;
    bool oscuro;
    bool selBorde = false;        // la fila elegida se marca con un borde (si no, con una barra translucida)
    Color pista, menu;            // color de la letra dentro de las pistas de boton; fondo de los menus
};

// Un estilo: como se llama, como se pinta y como responde al mando.
enum { T_PS, T_SW, T_360, T_XBOX, T_SERIES, T_DS, T_WII, T_STEAM, N_TEMAS };
struct TemaDef {
    const char* id;               // lo que se guarda en ajustes.ini
    const char* nombre;
    const char* desc;
    void (*dibujar)(App&, bool vistaPrevia);
    void (*entrada)(App&, Accion);
    Paleta (*paleta)(const App&);
    void (*fondo)(App&);          // fondo de Ajustes y Controles
    const char* lr;               // que hacen L1 y R1 en este estilo (pagina de controles)
    const char* cruceta;          // y la cruceta
};
extern const TemaDef kTemas[N_TEMAS];
int temaDe(const std::string& id);          // -1 si no existe
void temaPoner(App& a, int tema);           // cambia de estilo y recoloca lo que haga falta

namespace sonido {
enum Ev { MOVER, ACEPTAR, ATRAS, ABRIR, N_EV };
void tocar(int tema, Ev e);       // no bloquea: el dispositivo se abre y se cierra en otro hilo
void soltar();                    // deja acabar lo que suena y suelta el dispositivo (antes de abrir un juego)
void terminar();                  // al salir del programa
int nivel(int tema);              // 0 no, 1 bajo, 2 medio, ya resuelto el "segun el estilo"
}

inline bool acercar(float& v, float objetivo, float dt, float vel = 14.f) {
    float d = objetivo - v;
    if (std::fabs(d) < 0.002f * std::max(1.f, std::fabs(objetivo)) + 0.01f) { v = objetivo; return false; }
    v += d * (1.f - std::exp(-vel * dt));
    return true;
}

// comun.cpp
Paleta paleta(const App& a);
void dibPortada(Entrada& e, float x, float y, float w, float h, bool cubrir, float alfa, bool* cargandoArte = nullptr);
float dibEstado(const App& a, float xDer, float cy, Color c, int px = 15, bool sinHora = false);   // reloj y bateria; devuelve x izquierda
float dibPista(float xDer, float cy, const char* boton, const std::string& texto, Color c, Color fondo);
// Pistas de botones de derecha a izquierda. Si no caben hasta xIzq se quitan las de menos peso.
struct Pista { const char* boton; std::string texto; int peso; };
float dibPistas(std::vector<Pista> ps, float xDer, float cy, Color c, Color fondo, float xIzq);
std::string posicion(const Categoria& c, const char* plantilla = "{} / {}");   // "12 / 340", o "Recientes 1 / 8"
void avisar(App& a, const std::string& s);
void abrir(App& a, int indiceEntrada);
void abrirSigue(App& a);                  // el fichero esta: se anota en recientes y se pide a appd que lo abra
void dibEspera(float cx, float cy, float r, Color c);      // circulo de puntos que gira
void moverCategoria(App& a, int delta);   // a la categoria de al lado en el nivel actual
void irCategoria(App& a, int indice);
// Niveles: las consolas no salen entre las categorias; se entra a ellas desde "Consolas" y, una vez dentro,
// cambiar de categoria pasa a la consola de al lado.
bool dentroConsola(const App& a);
const std::vector<int>& nivel(const App& a);          // categorias a la vista en el nivel actual
int posNivel(const App& a);                           // posicion de la categoria actual entre ellas
void entrarConsola(App& a, const Entrada& e);
bool salirConsola(App& a);                            // false si no se estaba dentro de ninguna
bool esCarpeta(const Entrada* e);                     // la entrada es una consola, no un juego
bool sinCaratula(Entrada& e);                         // no tiene imagen propia: se dibuja la consola suelta
void abrirOpciones(App& a);
void abrirEnergia(App& a);
void alternarFavorito(App& a, Entrada* e = nullptr);     // sin e, la elegida en la lista
// Pone en uso lo leido por cat::pedir conservando categoria y cursor.
// avisar: 0 nunca, 1 si cambio algo o fallo, 2 siempre, 3 solo si cambio.
cat::Resultado ponerBiblioteca(App& a, cat::Lectura* l);
void dibTecla(float x, float cy, const std::string& t, Color c, Color fondo, float* ancho = nullptr);
#define COMBO_SELECTOR "SELECT + X"
int filaInicio(const Categoria& c);   // mosaicos de la fila de inicio del estilo Switch
constexpr int FILA_MAX = 12;
enum { M_CANCELAR = 0, M_FAVORITO, M_ARRANQUE, M_APAGAR, M_REINICIAR, M_BUSCAR };

// temas
void psDibujar(App& a, bool vistaPrevia = false);
void psEntrada(App& a, Accion ac);
void psFondo(App& a, bool conArte);
void swDibujar(App& a, bool vistaPrevia = false);
void swEntrada(App& a, Accion ac);
#define TEMA(x) void x##Dibujar(App& a, bool vistaPrevia); void x##Entrada(App& a, Accion ac); Paleta x##Paleta(const App& a); void x##Fondo(App& a);
TEMA(x360) TEMA(xbox) TEMA(series) TEMA(ds) TEMA(wii) TEMA(steam)
#undef TEMA
// Piezas que comparten los estilos nuevos (temas.cpp)
void listaMover(App& a, int d);                       // mueve el cursor de la categoria actual
void accionComun(App& a, Accion ac);                  // A, X, Y y START, iguales en todos
float pistasComunes(App& a, float xDer, float cy, Color c, Color fondo, float xIzq = 24);
const char* vacioMsg(const App& a);
std::string fondoDe(Entrada* e);                      // imagen de un juego para llenar la pantalla
void fondoSeguir(App& a);                             // lleva a.fondoRuta y a.fondoAlfa hacia la del elegido
void videoSeguir(App& a);                             // abre y cierra el video del elegido, y lleva a.videoAlfa
Color psTinte(int i);
const char* psNombreColor(int i);
constexpr int PS_COLORES = 8;

// consolas.cpp
SDL_Surface* consolaPintar(int id, Color tinte, int ancho);   // la llaman los hilos de imagenes
bool consolaHoja(const char* ruta);

// buscador.cpp
namespace busca {
std::string normaliza(const std::string& s);            // minusculas, sin acentos ni signos
struct Dato { Uint32 ini; Uint16 largo; int e; };
struct Indice {
    std::string nombres;                 // todos los nombres normalizados, uno detras de otro
    std::vector<Dato> datos;             // en orden alfabetico
    std::vector<Uint16> catDe;           // de cada entrada, su categoria
};
void construir(const std::vector<Entrada>& E, const std::vector<Categoria>& C, Indice& out);      // al leer el catalogo
void poner(Indice& nuevo);                              // cambia el indice en uso por ese
void consultar(const std::string& texto, std::vector<int>& salida);
std::string sistemaDe(int entrada);                     // nombre de la categoria en la que vive
}
void buscaAbrir(App& a);
void buscaPoner(App& a, const std::string& texto, const std::string& elegido);   // tras volver de un juego
void buscaTeclear(App& a, const std::string& letra);
void buscaRepasar(App& a);                              // el catalogo cambio: busca de nuevo
void buscaDibujar(App& a);
void buscaEntrada(App& a, Accion ac);

// capas.cpp
void capaAbrir(App& a, Capa c);
void capaDibujar(App& a);
void capaEntrada(App& a, Accion ac);
void capaLiberar(App& a);
void capaCatalogoNuevo(App& a);       // el catalogo se releyo: los indices guardados ya no valen
