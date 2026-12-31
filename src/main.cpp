// Interfaz: lanzador de juegos con varios estilos para goodluckOS.
// Bucle principal: entrada del mando, animacion y redibujado solo cuando hace falta.
#include "base.h"
#include <cstdio>
#include <fstream>
#include <malloc.h>
#include <sstream>
#include <unistd.h>

constexpr Uint32 REPITE_TRAS_MS = 350, REPITE_CADA_MS = 70;
constexpr int PALANCA_PULSA = 16000, PALANCA_SUELTA = 8000;
constexpr Uint32 AMBIENTE_MS = 15000;      // las animaciones de fondo paran tras este rato sin tocar nada

static Accion deTecla(SDL_Keycode k) {
    switch (k) {
    case SDLK_UP: return A_ARRIBA;      case SDLK_DOWN: return A_ABAJO;
    case SDLK_LEFT: return A_IZQ;       case SDLK_RIGHT: return A_DER;
    case SDLK_RETURN: return A_OK;      case SDLK_ESCAPE: case SDLK_BACKSPACE: return A_ATRAS;
    case SDLK_y: return A_OPC;
    case SDLK_TAB: return A_AJUSTES;    case SDLK_q: return A_L;
    case SDLK_w: return A_R;            case SDLK_F1: return A_SELECTOR;
    default: return A_NADA;
    }
}

static Accion deBoton(Uint8 b) {
    switch (b) {
    case SDL_CONTROLLER_BUTTON_DPAD_UP: return A_ARRIBA;
    case SDL_CONTROLLER_BUTTON_DPAD_DOWN: return A_ABAJO;
    case SDL_CONTROLLER_BUTTON_DPAD_LEFT: return A_IZQ;
    case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: return A_DER;
    case SDL_CONTROLLER_BUTTON_A: return A_OK;
    case SDL_CONTROLLER_BUTTON_B: return A_ATRAS;
    case SDL_CONTROLLER_BUTTON_Y: return A_OPC;
    case SDL_CONTROLLER_BUTTON_LEFTSHOULDER: return A_L;
    case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER: return A_R;
    default: return A_NADA;
    }
}

// Combinacion para abrir el selector de interfaz: SELECT + X.
// SELECT solo, en un toque, abre el buscador: actua al soltarlo, y unicamente si mientras tanto no se pulso
// nada mas. X (favorito) tambien actua al soltarlo y solo si SELECT no intervino, de modo que da igual cual
// de los dos se pulse primero: la combinacion ni marca un favorito ni abre el buscador de paso.
// START + SELECT es de goodluckOS (cerrar el juego); en el menu no hace nada, salvo si la Interfaz se abrio
// como app: entonces se cierra y vuelve Puppy.
enum Fisico { FIS_SELECT, FIS_X, FIS_START };
constexpr Uint32 TOQUE_MS = 500;
struct Combo { bool sel = false, x = false, xPendiente = false, solo = false, start = false; Uint32 desde = 0; };

static Uint32 relojGuion = 0;      // en las pruebas, el tiempo simulado
static Uint32 reloj() { return relojGuion ? relojGuion : SDL_GetTicks(); }

static Accion fisico(Combo& c, Fisico b, bool abajo) {
    switch (b) {
    case FIS_SELECT:
        if (!abajo) {
            bool toque = c.sel && c.solo && reloj() - c.desde < TOQUE_MS;
            c.sel = c.solo = false;
            return toque ? A_BUSCAR : A_NADA;
        }
        c.sel = true; c.solo = !c.x && !c.start; c.desde = reloj();
        if (c.x && c.xPendiente) { c.xPendiente = false; return A_SELECTOR; }
        return c.start ? A_SALIR : A_NADA;
    case FIS_X:
        if (abajo) {
            if (c.x) return A_NADA;
            c.x = true;
            if (c.sel) { c.xPendiente = c.solo = false; return A_SELECTOR; }
            c.xPendiente = true;
            return A_NADA;
        }
        c.x = false;
        if (c.xPendiente) { c.xPendiente = false; return A_FAV; }
        return A_NADA;
    case FIS_START:
        c.start = abajo;
        if (!abajo) return A_NADA;
        if (c.sel) { c.solo = false; return A_SALIR; }
        return A_AJUSTES;
    }
    return A_NADA;
}

static bool esDireccion(Accion a) { return a == A_ARRIBA || a == A_ABAJO || a == A_IZQ || a == A_DER; }

// La palanca izquierda vale como la cruceta, con histeresis para que no rebote (como en Puppy).
static Accion dePalanca(int x, int y, Accion actual) {
    int ax = std::abs(x), ay = std::abs(y);
    Accion dir = ax >= ay ? (x < 0 ? A_IZQ : A_DER) : (y < 0 ? A_ARRIBA : A_ABAJO);
    int empuje = std::max(ax, ay);
    if (esDireccion(actual)) {
        if (dir != actual && empuje >= PALANCA_PULSA) return dir;
        int sigue = actual == A_IZQ ? -x : actual == A_DER ? x : actual == A_ARRIBA ? -y : y;
        return sigue >= PALANCA_SUELTA ? actual : A_NADA;
    }
    return empuje >= PALANCA_PULSA ? dir : A_NADA;
}

// Resumen de donde esta el cursor, para saber si una pulsacion movio algo (y que sonido toca).
static Uint32 huella(const App& a) {
    const Categoria& c = cat::C[a.cat];
    Uint32 h = 2166136261u;
    for (int v : {a.tema, a.cat, c.sel, (int)a.capa, a.ajSel, a.selSel, a.menuSel, a.swFoco, a.swBoton, a.swFila, (int)a.swRejilla,
                  a.foco, a.busSel, a.busFila, a.busCol, (int)a.busLista, (int)a.busca.size(), estado::aj.psColor, (int)estado::aj.swOscuro, estado::aj.sonido, (int)estado::favoritos.size()}) { h ^= (Uint32)v; h *= 16777619u; }
    return h;
}

static void despacharMudo(App& a, Accion ac);
static void despachar(App& a, Accion ac) {
    if (ac == A_NADA) return;
    Uint32 antes = huella(a);
    bool abria = !a.abriendo.empty();
    despacharMudo(a, ac);
    if (!abria && !a.abriendo.empty()) sonido::tocar(a.tema, sonido::ABRIR);
    else if (huella(a) != antes)
        sonido::tocar(a.tema, ac == A_OK ? sonido::ACEPTAR : ac == A_ATRAS ? sonido::ATRAS : esDireccion(ac) || ac == A_L || ac == A_R ? sonido::MOVER : sonido::ACEPTAR);
}

static void despacharMudo(App& a, Accion ac) {
    a.sucio = true;
    if (!a.abriendo.empty()) return;
    if (ac == A_SALIR) {
        if (sis::comoApp()) { a.salir = true; a.codigoSalida = 42; }      // launcher.sh abre Puppy
        return;
    }
    if (ac == A_SELECTOR) {      // la combinacion vale en el menu y en Ajustes; en el selector, lo cierra
        if (a.capa == CAPA_NO || a.capa == CAPA_AJUSTES || a.capa == CAPA_CONTROLES || a.capa == CAPA_BUSCAR) capaAbrir(a, CAPA_SELECTOR);
        else if (a.capa == CAPA_SELECTOR) capaEntrada(a, ac);
        return;
    }
    if (ac == A_BUSCAR) {        // SELECT abre el buscador desde el menu y lo cierra si ya estaba abierto
        if (a.capa == CAPA_BUSCAR) a.capa = CAPA_NO;
        else if (a.capa == CAPA_NO || a.capa == CAPA_AJUSTES || a.capa == CAPA_CONTROLES || a.capa == CAPA_MENU) buscaAbrir(a);
        return;
    }
    if (a.capa != CAPA_NO) capaEntrada(a, ac);
    else kTemas[a.tema].entrada(a, ac);
}

static void dibujar(App& a) {
    // El icono propio del elegido se pide ya, para que este listo en la pantalla "Abriendo".
    if (a.capa == CAPA_NO) if (Entrada* e = a.actual()) if (!e->arte.empty()) graf::arte(e->arte + "/icono.png");
    SDL_SetRenderDrawColor(graf::R, 0, 0, 0, 255);
    SDL_RenderClear(graf::R);
    if (a.capa != CAPA_AJUSTES && a.capa != CAPA_SELECTOR && a.capa != CAPA_CONTROLES && a.capa != CAPA_BUSCAR) {
        kTemas[a.tema].dibujar(a, false);
    } else { video::parar(); a.videoClave.clear(); }
    capaDibujar(a);
    if (estado::aj.verFps) {      // medidor: cuadros en el ultimo segundo con movimiento y ordenes de dibujo del cuadro anterior
        std::string t = std::to_string(a.fps) + " fps  " + std::to_string(a.llamadasCuadro) + " dib";
        graf::rect(0, 0, 112, 18, rgb(0x000000, .7f));
        graf::texto(t, 4, 1, 12, rgb(0x7CFF6B));
    }
}

static void capturar(const std::string& ruta) {
    SDL_Surface* s = SDL_CreateRGBSurfaceWithFormat(0, ANCHO, ALTO, 24, SDL_PIXELFORMAT_BGR24);
    if (!s) return;
    if (SDL_RenderReadPixels(graf::R, nullptr, SDL_PIXELFORMAT_BGR24, s->pixels, s->pitch) == 0) SDL_SaveBMP(s, ruta.c_str());
    else fprintf(stderr, "captura: %s\n", SDL_GetError());
    SDL_FreeSurface(s);
}

// Para las pruebas: lo que la interfaz ofrece en este momento, en texto.
//   V  categoria a la vista, cuantas entradas muestra y cual esta elegida      C  cada categoria      E  cada entrada
//   R  recientes repetidos delante de su consola      B  busqueda en curso      H  sus resultados (hasta 200)
static void volcar(const App& a, const std::string& ruta) {
    FILE* f = fopen(ruta.c_str(), "w");
    if (!f) { fprintf(stderr, "dump: no se pudo escribir %s\n", ruta.c_str()); return; }
    const Categoria& v = cat::C[a.cat];
    fprintf(f, "V\t%s\t%d\ttema=%d\trejilla=%d\tsel=%d\tcapa=%d\t%s\n", v.id.c_str(), (int)v.ents.size(), a.tema, a.swRejilla ? 1 : 0, v.sel, (int)a.capa,
            v.ents.empty() ? "" : cat::E[v.ents[std::clamp(v.sel, 0, (int)v.ents.size() - 1)]].nombre.c_str());
    if (a.capa == CAPA_BUSCAR) {
        fprintf(f, "B\t%s\t%d\tsel=%d\tlista=%d\n", a.busca.c_str(), (int)a.hallados.size(), a.busSel, (int)a.busLista);
        for (size_t k = 0; k < a.hallados.size() && k < 200; ++k)
            fprintf(f, "H\t%s\t%s\t%s\n", busca::sistemaDe(a.hallados[k]).c_str(), cat::E[a.hallados[k]].nombre.c_str(), cat::E[a.hallados[k]].visible.c_str());
    }
    for (auto& c : cat::C) {
        fprintf(f, "C\t%s\t%s\t%d\n", c.id.c_str(), c.nombre.c_str(), (int)c.ents.size() - c.recientes);
        for (size_t k = 0; k < c.ents.size(); ++k) {
            const Entrada& e = cat::E[c.ents[k]];
            if ((int)k < c.recientes) { fprintf(f, "R\t%s\t%s\t%s\n", c.id.c_str(), e.catOrig.c_str(), e.nombre.c_str()); continue; }
            fprintf(f, "E\t%s\t%s\t%s\t%s\t%d\n", c.id.c_str(), e.catOrig.c_str(), e.nombre.c_str(), cat::ordenDe(e).c_str(), (int)e.interna);
        }
    }
    fclose(f);
}

static void memoria(const char* etiqueta) {
    struct mallinfo2 mi = mallinfo2();
    long rss = 0;
    std::ifstream in("/proc/self/statm");
    long total; in >> total >> rss;
    fprintf(stderr, "MEM %s: heap en uso %.1f MB, reservado %.1f MB, RSS del proceso %.1f MB\n", etiqueta,
            (mi.uordblks + mi.hblkhd) / 1048576.0, (mi.arena + mi.hblkhd) / 1048576.0, rss * 4096 / 1048576.0);
}

static bool ambiente(const App& a) {
    if (!a.abriendo.empty() || a.capa == CAPA_SELECTOR) return false;
    if (a.tema == T_PS) return estado::aj.animado;
    if (a.tema == T_360 || a.tema == T_SERIES || a.tema == T_STEAM) return false;       // estilos sin nada que lata
    return a.capa == CAPA_NO || a.capa == CAPA_AJUSTES;     // pulso del borde de seleccion o de la esfera
}

static void posicionInicial(App& a) {
    auto& C = cat::C;
    estado::Posicion pos;
    a.cat = -1;
    if (estado::leerPosicion(pos)) {
        int ci = cat::buscarCategoria(pos.cat), ei = cat::buscar(pos.clave);
        if (ci >= 0) {
            a.cat = ci;
            // Un reciente de consola esta dos veces: se vuelve al sitio desde el que se abrio.
            for (int k = 0; k < (int)C[ci].ents.size(); ++k)
                if (C[ci].ents[k] == ei) { C[ci].sel = k; if (pos.recientes) break; }
            a.swRejilla = pos.rejilla && !C[ci].ents.empty();
            a.vieneDe = pos.vieneDe;
        }
        if (pos.buscando) buscaPoner(a, pos.busca, pos.hallado);
    }
    if (a.cat < 0)      // recien encendida: la biblioteca completa, o los recientes si asi se eligio en Ajustes
        a.cat = estado::aj.inicioRecientes && !C[cat::RECIENTES].ents.empty() ? (int)cat::RECIENTES : (int)cat::TODO;
    Categoria& c = C[a.cat];
    a.psCat = (float)posNivel(a); a.psSel = (float)c.sel;
    a.swFila = std::min(c.sel, std::max(0, filaInicio(c) - 1));
    a.swRejObj = a.swRejScroll = -1;
}

static bool asincrono = false;      // en las pruebas con guion cada paso espera a lo que dejo en segundo plano, salvo con INTERFAZ_ASINCRONO

static void senalDeVida() {          // launcher.sh espera esta senal de que la interfaz llego a pintar
    static bool hecha = false;
    if (hecha) return;
    hecha = true;
    const char* t = SDL_getenv("INTERFAZ_TMP");
    std::ofstream((t ? std::string(t) : std::string("/dev/shm")) + "/interfaz_viva") << "1\n";
}

// La primera lectura de la tarjeta, con algo en movimiento en la pantalla si tarda. Devuelve nullptr si se
// pidio salir o si en un minuto no hubo respuesta: launcher.sh lo cuenta como fallo, y al tercero abre Puppy.
static cat::Lectura* esperarBiblioteca(SDL_Renderer* ren) {
    Uint32 t0 = SDL_GetTicks();
    for (;;) {
        vigia::latir(-1);
        if (cat::Lectura* l = cat::recoger()) return l;
        Uint32 t = SDL_GetTicks() - t0;
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) if (ev.type == SDL_QUIT) return nullptr;
        if (t > 60000) { fprintf(stderr, "interfaz: la tarjeta no responde\n"); return nullptr; }
        if (t < 150) { SDL_Delay(5); continue; }
        vigia::en("presentar (GPU y pantalla)");
        graf::ahora = SDL_GetTicks();
        SDL_SetRenderDrawColor(ren, 0, 0, 0, 255);
        SDL_RenderClear(ren);
        dibEspera(ANCHO / 2, ALTO / 2, 22, rgb(0xFFFFFF, .85f));
        SDL_RenderPresent(ren);
        graf::finCuadro();
        senalDeVida();
        SDL_Delay(15);
    }
}

// Al salir se acaba de escribir lo pendiente. Si algo quedo atascado, no se le espera.
static int salir(int rc) {
    vigia::terminar();
    if (!fondo::terminar(5000)) { fflush(nullptr); _exit(rc); }
    return rc;
}

int main(int argc, char** argv) {
    if (argc > 1 && std::string(argv[1]) == "--version") { puts("interfaz " INTERFAZ_VERSION); return 0; }
    if (argc > 2 && std::string(argv[1]) == "--consolas") return consolaHoja(argv[2]) ? 0 : 1;   // hoja con los dibujos de las consolas

    estado::cargar();
    if (estado::aj.interfaz == "puppy" && !SDL_getenv("INTERFAZ_GUION")) return 42;   // launcher.sh abre Puppy
    cat::pedir("inicio", true, 0);      // se va leyendo mientras se prepara la pantalla
    asincrono = SDL_getenv("INTERFAZ_ASINCRONO") != nullptr;

    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "linear");
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER) != 0) { fprintf(stderr, "interfaz: SDL_Init: %s\n", SDL_GetError()); return salir(1); }
    SDL_Window* win = SDL_CreateWindow("Interfaz", SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED, ANCHO, ALTO, 0);
    if (!win) { fprintf(stderr, "interfaz: ventana: %s\n", SDL_GetError()); SDL_Quit(); return salir(1); }
    SDL_Renderer* ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!ren) ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE);
    if (!ren) { fprintf(stderr, "interfaz: renderer: %s\n", SDL_GetError()); SDL_Quit(); return salir(1); }
    SDL_RenderSetLogicalSize(ren, ANCHO, ALTO);
    SDL_ShowCursor(SDL_DISABLE);
    if (!graf::iniciar(ren)) { fprintf(stderr, "interfaz: no se pudo preparar el dibujo\n"); SDL_Quit(); return salir(1); }

    SDL_GameController* mando = nullptr;
    for (int i = 0; i < SDL_NumJoysticks() && !mando; ++i)
        if (SDL_IsGameController(i)) mando = SDL_GameControllerOpen(i);

    vigia::iniciar();
    {
        cat::Lectura* l = esperarBiblioteca(ren);
        if (!l) return salir(1);
        cat::poner(l);
        estado::aplicarListas();
        estado::anotarBiblioteca("inicio");
    }
    sis::pedirVolumen();      // para que Ajustes lo tenga al abrirse

    App a;
    posicionInicial(a);
    {
        bool rej = a.swRejilla;
        temaPoner(a, std::max(0, temaDe(estado::aj.interfaz)));
        a.swRejilla = (rej || dentroConsola(a)) && a.tema == T_SW && !cat::C[a.cat].ents.empty();      // vuelve a donde estaba
    }
    if (estado::aj.interfaz.empty()) { a.selObligado = true; capaAbrir(a, estado::aj.idioma < 0 ? CAPA_IDIOMA : CAPA_SELECTOR); }

    // Modo de pruebas: INTERFAZ_GUION="right,a,w300,art,shot=/tmp/x.bmp,quit"
    std::vector<std::string> guion;
    size_t paso = 0;
    int esperaSim = 0, pasoSim = 16;      // "paso=100": cuadros simulados mas largos, para que las pruebas tarden menos
    Uint32 esperaReal = 0;
    std::string captura;
    if (const char* g = SDL_getenv("INTERFAZ_GUION")) {
        std::stringstream ss(g);
        std::string t;
        while (std::getline(ss, t, ',')) if (!t.empty()) guion.push_back(t);
        a.guion = true;
    }

    Uint32 sim = 1000, ultimoCuadro = 0, ultimaEntrada = SDL_GetTicks(), ultimoEstado = 0;
    Accion mantenida = A_NADA, palanca = A_NADA;
    Uint32 proximaRep = 0;
    int palX = 0, palY = 0;
    Combo combo;
    // Vigilancia de la biblioteca: cada 2 s se comparan, en segundo plano, las huellas de sus carpetas (unos cuantos stat).
    // Tras un cambio se relee otra vez a los 3 s, por si seguian copiandose ficheros (en FAT la hora de
    // una carpeta solo tiene resolucion de 2 s). Si una lectura falla se reintenta cada vez mas espaciado.
    Uint32 proximaRevision = SDL_GetTicks() + 2000, asentarEn = 0;
    int reintentos = 0;
    bool leiaAntes = false;
    const bool ciego = a.guion && SDL_getenv("INTERFAZ_CIEGO");      // pruebas de logica: solo se pinta lo que se captura
    const bool medirFps = SDL_getenv("INTERFAZ_FPS") != nullptr;
    int cuadros = 0, cuadrosVer = 0;
    Uint32 verDesde = SDL_GetTicks();
    Uint32 fpsDesde = SDL_GetTicks();

    const Uint32 inicio = SDL_GetTicks();

    while (!a.salir) {
        vigia::latir(a.tema);
        Uint32 real = SDL_GetTicks();

        // ---- entrada ----
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            Accion ac = A_NADA;
            switch (ev.type) {
            case SDL_QUIT: a.salir = true; break;
            case SDL_WINDOWEVENT: if (ev.window.event == SDL_WINDOWEVENT_EXPOSED) a.sucio = true; break;
            case SDL_CONTROLLERDEVICEREMOVED:      // si se pierde el mando, se busca otro; al volver llega DEVICEADDED
                if (mando && SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(mando)) == ev.cdevice.which) {
                    SDL_GameControllerClose(mando); mando = nullptr;
                    mantenida = palanca = A_NADA; palX = palY = 0; combo = Combo();
                    for (int i = 0; i < SDL_NumJoysticks() && !mando; ++i) if (SDL_IsGameController(i)) mando = SDL_GameControllerOpen(i);
                }
                break;
            case SDL_CONTROLLERDEVICEADDED: if (!mando) mando = SDL_GameControllerOpen(ev.cdevice.which); break;
            case SDL_KEYDOWN:
                if (ev.key.repeat) break;
                if (ev.key.keysym.sym == SDLK_x) ac = fisico(combo, FIS_X, true);
                else if (ev.key.keysym.sym == SDLK_s) ac = fisico(combo, FIS_SELECT, true);
                else if (ev.key.keysym.sym == SDLK_TAB) ac = fisico(combo, FIS_START, true);
                else ac = deTecla(ev.key.keysym.sym);
                break;
            case SDL_KEYUP:
                if (ev.key.keysym.sym == SDLK_x) ac = fisico(combo, FIS_X, false);
                else if (ev.key.keysym.sym == SDLK_s) ac = fisico(combo, FIS_SELECT, false);
                else if (ev.key.keysym.sym == SDLK_TAB) ac = fisico(combo, FIS_START, false);
                else if (deTecla(ev.key.keysym.sym) == mantenida) mantenida = A_NADA;
                break;
            case SDL_CONTROLLERBUTTONDOWN:
                // En el mando de la consola SELECT llega como BACK (y a la vez como GUIDE, que se ignora).
                if (ev.cbutton.button == SDL_CONTROLLER_BUTTON_BACK) ac = fisico(combo, FIS_SELECT, true);
                else if (ev.cbutton.button == SDL_CONTROLLER_BUTTON_X) ac = fisico(combo, FIS_X, true);
                else if (ev.cbutton.button == SDL_CONTROLLER_BUTTON_START) ac = fisico(combo, FIS_START, true);
                else ac = deBoton(ev.cbutton.button);
                break;
            case SDL_CONTROLLERBUTTONUP: {
                if (ev.cbutton.button == SDL_CONTROLLER_BUTTON_BACK) { ac = fisico(combo, FIS_SELECT, false); break; }
                if (ev.cbutton.button == SDL_CONTROLLER_BUTTON_X) { ac = fisico(combo, FIS_X, false); break; }
                if (ev.cbutton.button == SDL_CONTROLLER_BUTTON_START) { ac = fisico(combo, FIS_START, false); break; }
                Accion s = deBoton(ev.cbutton.button);
                if (s == mantenida) mantenida = A_NADA;
                break;
            }
            case SDL_CONTROLLERAXISMOTION: {
                if (ev.caxis.axis == SDL_CONTROLLER_AXIS_LEFTX) palX = ev.caxis.value;
                else if (ev.caxis.axis == SDL_CONTROLLER_AXIS_LEFTY) palY = ev.caxis.value;
                else break;
                Accion dir = dePalanca(palX, palY, palanca);
                if (dir != palanca) {
                    if (mantenida == palanca) mantenida = A_NADA;
                    palanca = dir;
                    ac = dir;
                }
                break;
            }
            }
            if (ac == A_SALIR && real - inicio < 1000) ac = A_NADA;      // aun pulsados tras cerrar un juego: SDL los cuenta al abrir el mando
            if (ac != A_NADA) {
                ultimaEntrada = real;
                a.repeticion = 0;
                if (ac != A_BUSCAR && ac != A_SELECTOR) combo.solo = false;      // SELECT con otro boton no es un toque
                if (esDireccion(ac) || ac == A_L || ac == A_R || (ac == A_ATRAS && a.capa == CAPA_BUSCAR && !a.busLista && !a.busca.empty())) { mantenida = ac; proximaRep = real + REPITE_TRAS_MS; }
                despachar(a, ac);
            }
        }
        if (mantenida != A_NADA && (Sint32)(real - proximaRep) >= 0) {
            ++a.repeticion;
            proximaRep = real + (a.repeticion > 14 ? 45 : REPITE_CADA_MS);
            ultimaEntrada = real;
            despachar(a, mantenida);
        }

        // ---- guion de pruebas ----
        bool esperaArte = false;
        if (a.guion) {
            if (esperaSim > 0) esperaSim -= pasoSim;
            else if (paso >= guion.size()) a.salir = true;
            else {
                const std::string& t = guion[paso];
                static const struct { const char* n; Accion ac; } kAcc[] = {
                    {"up", A_ARRIBA}, {"down", A_ABAJO}, {"left", A_IZQ}, {"right", A_DER}, {"a", A_OK}, {"b", A_ATRAS},
                    {"x", A_FAV}, {"y", A_OPC}, {"start", A_AJUSTES}, {"l", A_L}, {"r", A_R}, {"selector", A_SELECTOR}, {"busca", A_BUSCAR}};
                // Botones fisicos, para probar la combinacion por el mismo camino que el mando.
                static const struct { const char* n; Fisico f; bool abajo; } kFis[] = {
                    {"sel+", FIS_SELECT, true}, {"sel-", FIS_SELECT, false}, {"x+", FIS_X, true}, {"x-", FIS_X, false},
                    {"start+", FIS_START, true}, {"start-", FIS_START, false}};
                bool consumido = true;
                if (t == "art") { if (graf::artePendiente() > 0) { consumido = false; esperaArte = true; } else esperaSim = 320; }
                else if (t[0] == 'w') esperaSim = atoi(t.c_str() + 1);
                else if (t.compare(0, 5, "shot=") == 0) captura = t.substr(5);
                else if (t.compare(0, 4, "mem=") == 0) memoria(t.c_str() + 4);
                else if (t.compare(0, 6, "coste=") == 0) fprintf(stderr, "COSTE %s: %d ordenes de dibujo en el cuadro\n", t.c_str() + 6, a.llamadasCuadro);
                else if (t.compare(0, 4, "rep=") == 0) a.repeticion = atoi(t.c_str() + 4);
                else if (t.compare(0, 5, "paso=") == 0) pasoSim = std::clamp(atoi(t.c_str() + 5), 16, 250);
                else if (t == "quit") a.salir = true;
                else if (t == "cuelga") for (;;) SDL_Delay(1000);      // para probar el vigilante
                else if (t.compare(0, 5, "dump=") == 0) volcar(a, t.substr(5));
                else if (t.compare(0, 3, "sh=") == 0) { if (system(t.substr(3).c_str()) != 0) fprintf(stderr, "guion: fallo %s\n", t.c_str()); }
                else if (t == "revisa") { cat::pedir("cambio", false, 1); esperaSim = 16; }
                else if (t.compare(0, 4, "esc=") == 0) {      // teclea ese texto en el buscador, letra a letra ("_" es un espacio)
                    for (size_t i = 4, n; i < t.size(); i += n) {
                        n = 1; while (i + n < t.size() && ((unsigned char)t[i + n] & 0xC0) == 0x80) ++n;
                        std::string l = t.substr(i, n);
                        buscaTeclear(a, l == "_" ? " " : l);
                    }
                    esperaSim = 16;
                }
                else if (t.compare(0, 5, "real=") == 0) {      // deja pasar tiempo de reloj (vigilancia periodica)
                    if (esperaReal == 0) esperaReal = SDL_GetTicks() + (Uint32)atoi(t.c_str() + 5);
                    if ((Sint32)(SDL_GetTicks() - esperaReal) < 0) { consumido = false; SDL_Delay(20); } else esperaReal = 0;
                }
                else if (t == "combo") {      // mantener SELECT, pulsar y soltar X, soltar SELECT
                    despachar(a, fisico(combo, FIS_SELECT, true)); despachar(a, fisico(combo, FIS_X, true));
                    despachar(a, fisico(combo, FIS_X, false)); despachar(a, fisico(combo, FIS_SELECT, false));
                    esperaSim = 16;
                }
                else {
                    for (auto& k : kAcc) if (t == k.n) despachar(a, k.ac);
                    for (auto& k : kFis) if (t == k.n) despachar(a, fisico(combo, k.f, k.abajo));
                    esperaSim = 16;
                }
                if (consumido) ++paso;
            }
        }

        // ---- estado que cambia solo: se recoge lo que dejaron hecho los hilos de fondo ----
        if (a.guion && !asincrono) fondo::esperarTodo();
        vigia::en("imagenes a la GPU");
        if (graf::bombearArte()) { a.sucio = true; a.vistaSucia = true; }
        if (cat::recogerIconos()) { a.sucio = true; a.vistaSucia = true; }
        if (video::bombear()) a.sucio = true;
        vigia::en("bateria y hora");
        if (real - ultimoEstado > 1000 || ultimoEstado == 0) {
            ultimoEstado = real;
            sis::pedirBateria();
            std::string hora = sis::hora();
            if (hora != a.hora) { a.hora = hora; a.sucio = true; }
        }
        a.bat = sis::bateria(&a.cargando);
        if (sis::novedad()) a.sucio = true;
        if (estado::falloGuardar.exchange(false)) avisar(a, TR("No se pudo guardar: tarjeta llena o protegida"));

        vigia::en("revisar biblioteca");
        bool leyendo = cat::leyendo();
        if (leyendo || leiaAntes) a.sucio = true;      // la senal de lectura gira, y al final se quita
        leiaAntes = leyendo;
        // El catalogo no se cambia en mitad de un menu emergente ni al abrir un juego: apuntan a sus entradas.
        bool sePuede = a.abriendo.empty() && a.capa != CAPA_MENU;
        if (sePuede) if (cat::Lectura* l = cat::recoger()) {
            cat::Resultado res = ponerBiblioteca(a, l);
            real = SDL_GetTicks();
            if (res.puesta || !res.bien) asentarEn = res.cambio ? (real + 3000) | 1 : 0;
            if (res.bien) reintentos = 0;
            else { ++reintentos; proximaRevision = real + (reintentos < 3 ? 3000u : reintentos < 6 ? 10000u : 30000u); }
        }
        if ((Sint32)(real - proximaRevision) >= 0 && !cat::pedida()) {
            proximaRevision = real + 2000;
            // Solo con el menu a la vista, no en el selector.
            if (sePuede && (a.capa == CAPA_NO || a.capa == CAPA_AJUSTES || a.capa == CAPA_CONTROLES || a.capa == CAPA_BUSCAR)) {
                bool toca = asentarEn && (Sint32)(real - asentarEn) >= 0, falto = !cat::errores.empty();
                cat::pedir(falto ? "reintento" : toca ? "asentar" : "cambio", toca || falto, reintentos ? 3 : 1);
            }
        }
        Uint32 hora = a.guion ? sim : real;
        if (!a.aviso.empty() && hora > a.avisoHasta) { a.aviso.clear(); a.sucio = true; }

        // ---- dibujo ----
        bool amb = ambiente(a) && (a.guion || real - ultimaEntrada < AMBIENTE_MS);
        if (!(a.sucio || a.animando || amb || a.guion)) {
            ultimoCuadro = 0;
            // En reposo no se redibuja nada: solo se mira la entrada, cada vez mas espaciado.
            vigia::en("reposo");
            SDL_Delay(graf::artePendiente() > 0 || video::abierto() ? 4 : real - ultimaEntrada > 5000 ? 25 : 10);
            continue;
        }
        if (esperaArte) SDL_Delay(5);
        if (a.guion) { sim += (Uint32)pasoSim; relojGuion = sim; a.dt = pasoSim == 16 ? 1 / 60.f : pasoSim / 1000.f; }
        else { a.dt = ultimoCuadro ? std::min((real - ultimoCuadro) / 1000.f, .05f) : 1 / 60.f; ultimoCuadro = real; }
        graf::ahora = hora;
        if (amb) a.tAmbiente += a.dt;
        a.animando = false;
        a.sucio = false;
        graf::llamadas = 0;
        vigia::en("dibujar");
        bool pinta = !ciego || !captura.empty();
        if (pinta) dibujar(a);
        a.llamadasCuadro = graf::llamadas;
        if (!captura.empty()) { capturar(captura); captura.clear(); }
        vigia::en("presentar (GPU y pantalla)");
        if (pinta) SDL_RenderPresent(ren);
        vigia::en("fin de cuadro");
        graf::finCuadro();
        if (medirFps) {      // INTERFAZ_FPS=1: cuadros pintados por segundo, al registro
            ++cuadros;
            Uint32 t = SDL_GetTicks();
            if (t - fpsDesde >= 1000) { fprintf(stderr, "FPS %d (ultimo cuadro %u ms, %d ordenes de dibujo, estilo %s)\n", cuadros, t - real, a.llamadasCuadro, kTemas[a.tema].id); cuadros = 0; fpsDesde = t; }
        }
        if (estado::aj.verFps) {
            ++cuadrosVer;
            Uint32 t = SDL_GetTicks();
            if (t - verDesde >= 1000) { a.fps = (int)std::lround(cuadrosVer * 1000.0 / (t - verDesde)); cuadrosVer = 0; verDesde = t; }
        }
        senalDeVida();
        if (!a.guion) {
            Uint32 tardo = SDL_GetTicks() - real;
            if (tardo < 15) SDL_Delay(15 - tardo);             // por si el renderer no espera al refresco
        }

        // ---- abrir el juego elegido: el aviso "Abriendo" sigue en pantalla mientras tanto ----
        if (!a.abriendo.empty()) {
            a.sucio = true;
            sis::Apertura va = sis::apertura();
            if (a.abriendoSigue) {
                if (va == sis::AP_EXISTE) abrirSigue(a);
                else if (va == sis::AP_FALTA) {      // la lista se pone al dia sola en un par de segundos
                    a.abriendo.clear();
                    avisar(a, TR("Ese juego ya no está en la tarjeta"));
                }
            } else if (va == sis::AP_ABIERTO && a.abriendoDesde == 0) a.abriendoDesde = SDL_GetTicks() | 1;
            else if (va == sis::AP_FALLO || (a.abriendoDesde && SDL_GetTicks() - a.abriendoDesde > (a.guion ? 200u : 6000u))) {
                // appd tendria que haber cerrado ya esta interfaz. Si sigue aqui, no se abrio.
                a.abriendo.clear();
                avisar(a, TR("No se pudo abrir"));
            }
        }
    }

    vigia::terminar();
    video::parar();
    bool acabado = fondo::terminar(5000);      // lo ultimo elegido llega a la tarjeta antes de salir
    if (!acabado) { fflush(nullptr); _exit(a.codigoSalida); }
    sonido::terminar();
    capaLiberar(a);
    graf::cerrar();
    if (mando) SDL_GameControllerClose(mando);
    SDL_DestroyRenderer(ren);
    SDL_DestroyWindow(win);
    SDL_Quit();
    return a.codigoSalida;
}
