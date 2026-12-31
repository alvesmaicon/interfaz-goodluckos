// Pantallas por encima de los estilos: ajustes, selector de interfaz, menus y avisos.
#include "base.h"

using namespace graf;

// --------------------------------------------------------------- ajustes ---
enum { F_INTERFAZ, F_IDIOMA, F_TEMA, F_COLOR, F_ANIMADO, F_INICIO, F_SONIDO, F_FPS, F_BRILLO, F_VOLUMEN, F_BIBLIOTECA, F_CONTROLES, F_SISTEMA, F_REINICIAR, F_APAGAR, F_ACERCA };
struct Fila { int id; Icono icono; std::string etiqueta, valor; float nivel; bool opciones; std::string ayuda; };

static int brilloV = 0, brilloMax = 0, vol = -1, entSistema = -1;
static bool hayBrillo = false;
constexpr int AJ_VISIBLES = 8;

static std::vector<Fila> filas(const App& a) {
    vol = sis::volumen();
    std::vector<Fila> f;
    f.push_back({F_INTERFAZ, I_INTERFAZ, TR("Interfaz"), TR(kTemas[a.tema].nombre), -1, true,
                 TR("A abre el selector, con Puppy incluido. También: mantén SELECT y pulsa X")});
    f.push_back({F_IDIOMA, I_INFO, estado::aj.idioma == 1 ? "Language" : std::string(TR("Idioma")) + " / Language", kIdiomas[std::max(0, estado::aj.idioma)].nombre, -1, true, ""});
    if (a.tema == T_SW) f.push_back({F_TEMA, I_SOL, TR("Tema"), estado::aj.swOscuro ? TR("Oscuro") : TR("Claro"), -1, true, ""});
    else if (a.tema == T_PS || a.tema == T_SERIES) {
        if (a.tema == T_PS) f.push_back({F_COLOR, I_SOL, TR("Color"), TR(psNombreColor(estado::aj.psColor)), -1, true, ""});
        f.push_back({F_ANIMADO, I_RAYO, TR("Fondo animado"), estado::aj.animado ? TR("Sí") : TR("No"), -1, true, ""});
    }
    f.push_back({F_INICIO, I_RELOJ, TR("Al encender, abrir"), estado::aj.inicioRecientes ? TR("Recientes") : TR("Biblioteca"), -1, true,
                 TR("Biblioteca: ports, apps y consolas. Recientes: los últimos ports y apps")});
    {
        static const char* kNiv[] = {"No", "Bajo", "Medio"};
        int s = estado::aj.sonido;
        f.push_back({F_SONIDO, I_ALTAVOZ, TR("Sonidos del menú"),
                     s < 0 ? rellena(TR("Según el estilo ({})"), {TR(kNiv[sonido::nivel(a.tema)])}) : std::string(TR(kNiv[std::clamp(s, 0, 2)])), -1, true,
                     TR("Cada estilo tiene los suyos. No suenan dentro de los juegos")});
    }
    if (hayBrillo) f.push_back({F_BRILLO, I_SOL, TR("Brillo"), "", brilloV / (float)brilloMax, false, ""});
    if (vol >= 0) f.push_back({F_VOLUMEN, I_ALTAVOZ, TR("Volumen"), std::to_string(vol) + "%", vol / 100.f, false, ""});
    int n = cat::totalJuegos();
    f.push_back({F_BIBLIOTECA, I_TODOS, TR("Actualizar biblioteca"),
                 !cat::errores.empty() ? std::string(TR("Lectura incompleta")) : cuantosJuegos(n), -1, false,
                 TR("Vuelve a leer la tarjeta. Se hace sola al arrancar, al volver de un juego y si cambia algo")});
    f.push_back({F_CONTROLES, I_MANDO, TR("Controles"), "", -1, false, TR("Botones del menú y combinaciones")});
    f.push_back({F_FPS, I_RAYO, TR("Mostrar FPS"), estado::aj.verFps ? TR("Sí") : TR("No"), -1, true,
                 TR("Cuadros por segundo y órdenes de dibujo, en una esquina. Para medir la fluidez")});
    if (entSistema >= 0) f.push_back({F_SISTEMA, I_ENGRANAJE, TR("Ajustes del sistema"), "", -1, false, ""});
    f.push_back({F_REINICIAR, I_REINICIAR, TR("Reiniciar"), "", -1, false, ""});
    f.push_back({F_APAGAR, I_ENCENDIDO, TR("Apagar"), "", -1, false, ""});
    f.push_back({F_ACERCA, I_INFO, TR("Acerca de"), "Interfaz " INTERFAZ_VERSION " (goodluckOS)", -1, false, ""});
    return f;
}

static void cabeceraCapa(App& a, const Paleta& p, Icono ic, const char* titulo) {
    kTemas[a.tema].fondo(a);
    icono(ic, 44, 38, 28, p.acento);
    texto(titulo, 70, 22, 24, p.texto);
    dibEstado(a, 612, 38, p.texto, 15);
    rect(24, 68, ANCHO - 48, 1, p.linea);
}

static Color fondoPista(const App&, const Paleta& p) { return p.pista; }

static void dibAjustes(App& a) {
    Paleta p = paleta(a);
    cabeceraCapa(a, p, I_ENGRANAJE, TR("Ajustes"));

    auto f = filas(a);
    int n = (int)f.size();
    a.ajSel = std::clamp(a.ajSel, 0, n - 1);
    // La lista se desplaza lo justo para que la fila elegida quede a la vista.
    int primera = std::clamp((int)a.ajScroll, 0, std::max(0, n - AJ_VISIBLES));
    if (a.ajSel < primera) primera = a.ajSel;
    if (a.ajSel >= primera + AJ_VISIBLES) primera = a.ajSel - AJ_VISIBLES + 1;
    a.ajScroll = (float)primera;
    const float H = 40, Y = 76;
    for (int i = primera; i < n && i < primera + AJ_VISIBLES; ++i) {
        float y = Y + (i - primera) * H;
        bool sel = i == a.ajSel;
        if (sel) {
            if (!p.selBorde) { rrect(30, y + 2, ANCHO - 60, H - 4, 8, rgb(0xFFFFFF, .15f)); rrect(30, y + 9, 4, H - 18, 2, p.acento); }
            else {
                halo(30, y + 2, ANCHO - 60, H - 4, 6, 7, conAlfa(p.resalte, .5f));
                rrect(30, y + 2, ANCHO - 60, H - 4, 6, p.panel);
                rborde(29, y + 1, ANCHO - 58, H - 2, 7, 3, p.resalte);
            }
        }
        float cy = y + H / 2;
        icono(f[i].icono, 58, cy, 20, sel ? p.acento : p.tenue);
        texto(f[i].etiqueta, 82, cy - altoTexto(17) / 2.f, 17, p.texto);
        float xd = 588;
        if (f[i].nivel >= 0) {
            const float W = 170;
            float x0 = xd - W, lleno = W * std::clamp(f[i].nivel, 0.f, 1.f);
            rrect(x0, cy - 3, W, 6, 3, conAlfa(p.texto, .18f));
            rrect(x0, cy - 3, std::max(6.f, lleno), 6, 3, p.acento);
            if (sel) { circulo(x0 + lleno, cy, 9, p.acento); circulo(x0 + lleno, cy, 4, p.oscuro ? rgb(0x101216) : rgb(0xFFFFFF)); }
            if (!f[i].valor.empty()) texto(f[i].valor, x0 - 14, cy - altoTexto(14) / 2.f, 14, p.tenue, DER);
        } else if (!f[i].valor.empty()) {
            if (sel && f[i].opciones) { icono(I_FLECHA_DER, xd - 5, cy, 13, p.acento); xd -= 18; }
            float w = (float)texto(f[i].valor, xd, cy - altoTexto(15) / 2.f, 15, sel && f[i].opciones ? p.acento : p.tenue, DER);
            if (sel && f[i].opciones) icono(I_FLECHA_IZQ, xd - w - 13, cy, 13, p.acento);
        } else if (sel) {
            icono(I_FLECHA_DER, xd - 5, cy, 13, p.tenue);
        }
    }
    if (n > AJ_VISIBLES) {                      // barra de posicion
        float alto = AJ_VISIBLES * H - 8, th = alto * AJ_VISIBLES / n, ty = Y + 4 + (alto - th) * primera / (float)(n - AJ_VISIBLES);
        rrect(612, Y + 4, 4, alto, 2, conAlfa(p.texto, .12f));
        rrect(612, ty, 4, th, 2, conAlfa(p.texto, .5f));
    }
    rect(24, Y + AJ_VISIBLES * H + 6, ANCHO - 48, 1, conAlfa(p.linea, .5f));
    if (!f[a.ajSel].ayuda.empty()) texto(f[a.ajSel].ayuda, 30, 412, 13, p.tenue, IZQ, ANCHO - 60);
    float x = 612;
    x = dibPista(x, 456, "B", TR("Volver"), p.texto, fondoPista(a, p));
    dibPista(x, 456, "A", TR("Elegir"), p.texto, fondoPista(a, p));
}

// Cambia el idioma y relee el catalogo, porque los nombres de las categorias van en el.
static void ponerIdioma(App& a, int i) {
    estado::aj.idioma = i;
    estado::guardarAjustes();
    cat::pedir("idioma", true, 0);
    a.sucio = true;
}

static void ajustesEntrada(App& a, Accion ac) {
    auto f = filas(a);
    int id = f[std::clamp(a.ajSel, 0, (int)f.size() - 1)].id;
    int dir = ac == A_IZQ ? -1 : ac == A_DER || ac == A_OK ? 1 : 0;
    bool guardar = false;
    switch (ac) {
    case A_ARRIBA: a.ajSel = (a.ajSel + (int)f.size() - 1) % (int)f.size(); return;
    case A_ABAJO:  a.ajSel = (a.ajSel + 1) % (int)f.size(); return;
    case A_ATRAS: case A_AJUSTES: a.capa = CAPA_NO; return;
    case A_IZQ: case A_DER: case A_OK: break;
    default: return;
    }
    switch (id) {
    case F_INTERFAZ:
        if (ac == A_OK) { capaAbrir(a, CAPA_SELECTOR); return; }
        temaPoner(a, (a.tema + dir + N_TEMAS) % N_TEMAS);
        estado::aj.interfaz = kTemas[a.tema].id; a.ajSel = 0; guardar = true;
        cat::pedir("estilo", false, 1);
        break;
    case F_IDIOMA:
        if (ac == A_OK) { capaAbrir(a, CAPA_IDIOMA); return; }
        ponerIdioma(a, (std::max(0, estado::aj.idioma) + dir + N_IDIOMAS) % N_IDIOMAS);
        break;
    case F_TEMA:    estado::aj.swOscuro = !estado::aj.swOscuro; guardar = true; break;
    case F_COLOR:   estado::aj.psColor = (estado::aj.psColor + dir + PS_COLORES) % PS_COLORES; guardar = true; break;
    case F_ANIMADO: estado::aj.animado = !estado::aj.animado; guardar = true; break;
    case F_INICIO:  estado::aj.inicioRecientes = !estado::aj.inicioRecientes; guardar = true; break;
    case F_SONIDO:  estado::aj.sonido = (estado::aj.sonido + 1 + dir + 4) % 4 - 1; guardar = true; break;
    case F_FPS:     estado::aj.verFps = !estado::aj.verFps; guardar = true; break;
    case F_BRILLO:
        if (ac == A_OK) break;
        brilloV = std::clamp(brilloV + dir * std::max(1, brilloMax / 10), 1, brilloMax);
        sis::ponerBrillo(brilloV);
        break;
    case F_VOLUMEN:
        if (ac == A_OK) break;
        vol = std::clamp(vol + dir * 5, 0, 100);
        sis::ponerVolumen(vol);
        break;
    case F_BIBLIOTECA: if (ac == A_OK) cat::pedir("manual", true, 2); break;
    case F_CONTROLES:  if (ac == A_OK) a.capa = CAPA_CONTROLES; break;
    case F_SISTEMA:   if (ac == A_OK) { a.capa = CAPA_NO; abrir(a, entSistema); } break;
    case F_REINICIAR: if (ac == A_OK) { a.menuTitulo = TR("¿Reiniciar la consola?"); a.menu = {{TR("Reiniciar"), M_REINICIAR, I_REINICIAR}, {TR("Cancelar"), M_CANCELAR, I_FLECHA_IZQ}}; a.menuSel = 1; a.capa = CAPA_MENU; } break;
    case F_APAGAR:    if (ac == A_OK) { a.menuTitulo = TR("¿Apagar la consola?"); a.menu = {{TR("Apagar"), M_APAGAR, I_ENCENDIDO}, {TR("Cancelar"), M_CANCELAR, I_FLECHA_IZQ}}; a.menuSel = 1; a.capa = CAPA_MENU; } break;
    default: break;
    }
    if (guardar) estado::guardarAjustes();
}

// ------------------------------------------------------------- controles ---
struct Control { const char* teclas; const char* hace; };

static void dibControles(App& a) {
    Paleta p = paleta(a);
    cabeceraCapa(a, p, I_MANDO, TR("Controles"));
    const Control menu[] = {
        {TR("Cruceta"), TR(kTemas[a.tema].cruceta)},
        {"A", TR("Abrir el juego o elegir")},
        {"B", TR("Volver; en una lista, ir al principio")},
        {"X", TR("Marcar o quitar favorito")},
        {"Y", TR("Opciones del juego")},
        {"START", TR("Ajustes")},
        {"L1|R1", TR(kTemas[a.tema].lr)},
        {"SELECT", TR("Buscar un juego por su nombre")},
        {"SELECT+X", TR("Cambiar de interfaz: mantén SELECT y pulsa X")},
    };
    const Control sistema[] = {
        {"START+SELECT", sis::comoApp() ? TR("Cerrar el juego; en el menú, volver a Puppy") : TR("Cerrar el juego y volver al menú")},
        {"FN+VOL", TR("Brillo")},
        {TR("FN+ABAJO"), TR("Altavoz o audífonos")},
        {"L2+R2", TR("Al encender: abrir Puppy por esta vez")},
    };
    Color fondo = p.pista;
    Color tecla = p.oscuro ? conAlfa(p.texto, .92f) : p.texto;
    float y = 88;
    auto fila = [&](const Control& c, bool destacada) {
        float x = 34;
        std::string t = c.teclas;
        size_t ini = 0;
        while (ini <= t.size()) {
            size_t fin = t.find_first_of("+|", ini);
            if (fin == std::string::npos) fin = t.size();
            float w = 0;
            dibTecla(x, y, t.substr(ini, fin - ini), destacada ? p.acento : tecla, fondo, &w);
            x += w;
            if (fin < t.size()) x += 4 + texto(t[fin] == '+' ? "+" : "/", x + 4, y - altoTexto(13) / 2.f, 13, p.tenue) + 4;
            ini = fin + 1;
        }
        texto(c.hace, 236, y - altoTexto(15) / 2.f, 15, destacada ? p.texto : conAlfa(p.texto, .88f), IZQ, 380, destacada);
        y += 25;
    };
    for (auto& c : menu) fila(c, std::string(c.teclas) == "SELECT+X");
    y += 6;
    texto(TR("DEL SISTEMA (goodluckOS)"), 34, y - 8, 11, p.tenue, IZQ, 0, true);
    y += 20;
    for (auto& c : sistema) fila(c, false);
    dibPista(612, 456, "B", TR("Volver"), p.texto, fondoPista(a, p));
}

// ---------------------------------------------------------------- idioma ---
// La primera pantalla que se ve al estrenar el menu; despues, en Ajustes > Idioma.
static void dibIdioma(App& a) {
    const Color B = rgb(0xFFFFFF), CIAN = rgb(0x2CC8F0);
    degradadoV(0, 0, ANCHO, ALTO, rgb(0x0F1219), rgb(0x1D2433));
    texto(kIdiomas[a.idSel].elige, ANCHO / 2, 26, 26, B, CENTRO);
    const float W = 270, H = 84, X0 = 42, PX = 286, Y0 = 100, PY = 104;
    for (int i = 0; i < N_IDIOMAS; ++i) {
        float x = X0 + (i % 2) * PX, y = Y0 + (i / 2) * PY;
        bool sel = i == a.idSel;
        if (sel) { halo(x - 4, y - 4, W + 8, H + 8, 14, 10, conAlfa(CIAN, .5f)); rborde(x - 5, y - 5, W + 10, H + 10, 15, 4, CIAN); }
        rrect(x, y, W, H, 10, sel ? rgb(0x2B3850) : rgb(0x202839));
        texto(kIdiomas[i].nombre, x + W / 2, y + H / 2 - altoTexto(24) / 2.f, 24, sel ? B : conAlfa(B, .75f), CENTRO);
    }
    rect(0, 436, ANCHO, 44, rgb(0x0B0E14, .9f));
    icono(I_FLECHA_DER, 598, 458, 14, conAlfa(B, .9f));
    dibPista(582, 458, "A", kIdiomas[a.idSel].nombre, conAlfa(B, .9f), rgb(0x0B0E14));
}

static void idiomaEntrada(App& a, Accion ac) {
    switch (ac) {
    case A_IZQ:    if (a.idSel % 2) --a.idSel; break;
    case A_DER:    if (a.idSel % 2 == 0 && a.idSel + 1 < N_IDIOMAS) ++a.idSel; break;
    case A_ARRIBA: if (a.idSel >= 2) a.idSel -= 2; break;
    case A_ABAJO:  if (a.idSel + 2 < N_IDIOMAS) a.idSel += 2; break;
    case A_ATRAS: case A_AJUSTES: if (!a.selObligado) a.capa = CAPA_AJUSTES; break;
    case A_OK:
        ponerIdioma(a, a.idSel);
        if (a.selObligado) capaAbrir(a, CAPA_SELECTOR); else a.capa = CAPA_AJUSTES;
        break;
    default: break;
    }
}

// -------------------------------------------------------------- selector ---
constexpr int N_OPC = N_TEMAS + 1;          // los estilos y, al final, Puppy
constexpr int SEL_COLS = 4, SEL_FILAS = 2;    // 4 x 2 a la vez; el resto, bajando
static const char* nombreOpc(int i) { return i < N_TEMAS ? TR(kTemas[i].nombre) : TR("Puppy (original)"); }
static const char* descOpc(int i) { return i < N_TEMAS ? TR(kTemas[i].desc) : TR("El lanzador que trae goodluckOS, tal como venía"); }

// Imitacion esquematica de Puppy para su vista previa.
static void vistaPuppy(App& a) {
    rect(0, 0, ANCHO, ALTO, rgb(0x18181C));
    int j = cat::buscarCategoria("juegos");
    for (int f = -1; f <= 1; ++f)
        for (int c = 0; c < 3; ++c) {
            float x = 64 + c * 224, y = 164 + f * 160;
            rect(x, y, 192, 128, rgb(0x28282C));
            if (j >= 0 && f == 0 && c < (int)cat::C[j].ents.size())
                dibPortada(cat::E[cat::C[j].ents[c]], x, y, 192, 128, false, 1);
            else icono(f < 0 ? I_ENGRANAJE : I_CARTUCHO, x + 96, y + 64, 48, rgb(0xD2D2D2, .5f));
        }
    rborde(64, 164, 192, 128, 0, 3, rgb(0xFFCD3C));
    texto("Games", 16, 9, 22, rgb(0xFFFFFF));
    std::string nombre = j >= 0 && !cat::C[j].ents.empty() ? cat::E[cat::C[j].ents[0]].visible : "Puppy";
    texto(nombre, 16, 400, 32, rgb(0xFFFFFF), IZQ, 600);
    texto("goodluckOS", 16, 440, 20, rgb(0xAAAAAA));
    (void)a;
}

// Pinta la vista previa real de una opcion en su textura (a media resolucion). Una por cuadro, para
// que el selector se abra al instante aunque haya muchas.
static bool hacerVista(App& a, int i) {
    if (!SDL_RenderTargetSupported(R)) return false;
    if (!a.vista[i]) {
        a.vista[i] = SDL_CreateTexture(R, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_TARGET, ANCHO / 2, ALTO / 2);
        if (!a.vista[i]) return false;
        SDL_SetTextureScaleMode(a.vista[i], SDL_ScaleModeLinear);
    }
    if (SDL_SetRenderTarget(R, a.vista[i]) != 0) return false;
    SDL_RenderSetScale(R, .5f, .5f);
    App b = a;
    b.capa = CAPA_NO; b.dt = 0; b.aviso.clear(); b.abriendo.clear();
    if (cat::C[b.cat].ents.empty()) b.cat = !cat::C[cat::TODO].ents.empty() ? (int)cat::TODO : b.cat;
    if (i < N_TEMAS) { temaPoner(b, i); b.an[2] = (float)b.cat; kTemas[i].dibujar(b, true); }
    else vistaPuppy(b);
    for (auto& v : b.vista) v = nullptr;
    SDL_RenderSetScale(R, 1, 1);
    SDL_SetRenderTarget(R, nullptr);
    a.vistaLista[i] = true;
    return true;
}

static void dibSelector(App& a) {
    const Color B = rgb(0xFFFFFF), CIAN = rgb(0x2CC8F0);
    if (a.vistaSucia && ahora - a.vistaHecha > 250) {       // llegaron caratulas: se repintan, de una en una
        for (bool& l : a.vistaLista) l = false;
        a.vistaSucia = false; a.vistaHecha = ahora;
    }
    int fila = a.selSel / SEL_COLS, filas = (N_OPC + SEL_COLS - 1) / SEL_COLS;
    int primera = std::clamp((int)std::lround(a.selScroll), 0, filas - SEL_FILAS);
    if (fila < primera) primera = fila;
    if (fila >= primera + SEL_FILAS) primera = fila - SEL_FILAS + 1;
    a.animando |= acercar(a.selScroll, (float)primera, a.dt, 14);
    // Vista previa pendiente: primero la elegida, luego las que estan en pantalla, luego el resto.
    {
        int toca = -1;
        if (!a.vistaLista[a.selSel]) toca = a.selSel;
        for (int i = primera * SEL_COLS; toca < 0 && i < N_OPC && i < (primera + SEL_FILAS) * SEL_COLS; ++i) if (!a.vistaLista[i]) toca = i;
        for (int i = 0; toca < 0 && i < N_OPC; ++i) if (!a.vistaLista[i]) toca = i;
        if (toca >= 0) { hacerVista(a, toca); a.animando = true; }
    }
    degradadoV(0, 0, ANCHO, ALTO, rgb(0x0F1219), rgb(0x1D2433));
    texto(TR("Elige tu interfaz"), ANCHO / 2, 14, 24, B, CENTRO);
    texto(TR("Para cambiarla después: Ajustes, o mantén SELECT y pulsa X"), ANCHO / 2, 48, 13, conAlfa(B, .62f), CENTRO);
    const float W = 140, H = 105, X0 = 16, PX = 156, Y0 = 108, PY = 160;
    int enUso = temaDe(estado::aj.interfaz);
    SDL_Rect clip{0, 78, ANCHO, 352};
    SDL_RenderSetClipRect(R, &clip);
    for (int i = 0; i < N_OPC; ++i) {
        float x = X0 + (i % SEL_COLS) * PX, y = Y0 + (i / SEL_COLS - a.selScroll) * PY;
        if (y > 430 || y + H + 30 < 72) continue;
        bool sel = i == a.selSel;
        if (sel) { halo(x - 5, y - 5, W + 10, H + 10, 6, 10, conAlfa(CIAN, .55f)); rborde(x - 6, y - 6, W + 12, H + 12, 7, 4, CIAN); }
        if (a.vista[i]) {
            SDL_SetTextureColorMod(a.vista[i], 255, 255, 255);
            SDL_SetTextureAlphaMod(a.vista[i], 255);
            SDL_SetTextureBlendMode(a.vista[i], SDL_BLENDMODE_NONE);
            SDL_FRect d{x, y, W, H};
            ++llamadas; SDL_RenderCopyF(R, a.vista[i], nullptr, &d);
        } else {
            rect(x, y, W, H, rgb(0x2A3142));
            icono(I_INTERFAZ, x + W / 2, y + H / 2, 44, conAlfa(B, .5f));
        }
        if (!sel) rect(x, y, W, H, rgb(0x0F1219, .42f));
        if (i == enUso) {
            float tw = (float)anchoTexto(TR("EN USO"), 11, true) + 16;
            rrect(x + W / 2 - tw / 2, y - 11, tw, 20, 10, sel ? CIAN : rgb(0x8A93A6));
            texto(TR("EN USO"), x + W / 2, y - 1 - altoTexto(11) / 2.f, 11, rgb(0x0F1219), CENTRO, 0, true);
        }
        texto(nombreOpc(i), x + W / 2, y + H + 11, 13, sel ? B : conAlfa(B, .75f), CENTRO, (int)W + 14, sel);
    }
    SDL_RenderSetClipRect(R, nullptr);
    // Donde estamos: barra a la derecha y "1-8 de 12", solo si no caben todas.
    if (filas > SEL_FILAS) {
        float alto = 340, th = alto * SEL_FILAS / filas, ty = 80 + (alto - th) * a.selScroll / std::max(1, filas - SEL_FILAS);
        rrect(626, 80, 4, alto, 2, rgb(0xFFFFFF, .12f));
        rrect(626, ty, 4, th, 2, conAlfa(CIAN, .9f));
        int desde = primera * SEL_COLS + 1, hasta = std::min(N_OPC, (primera + SEL_FILAS) * SEL_COLS);
        std::string t = rellena(TR("{} de {}"), {std::to_string(desde) + "–" + std::to_string(hasta), std::to_string(N_OPC)});
        texto(t, 616, 50, 12, conAlfa(B, .62f), DER);
        if (primera + SEL_FILAS < filas) texto(TR("Hay más abajo"), 28, 50, 12, conAlfa(CIAN, .95f));
        else if (primera > 0) texto(TR("Hay más arriba"), 28, 50, 12, conAlfa(CIAN, .95f));
    }
    rect(0, 436, ANCHO, 44, rgb(0x0B0E14, .9f));
    float x = 612;
    if (!a.selObligado) x = dibPista(x, 458, "B", TR("Volver"), conAlfa(B, .9f), rgb(0x0B0E14));
    x = dibPista(x, 458, "A", TR("Elegir"), conAlfa(B, .9f), rgb(0x0B0E14));
    texto(descOpc(a.selSel), 24, 458 - altoTexto(13) / 2.f, 13, conAlfa(B, .8f), IZQ, (int)x - 30);
}

static void selectorEntrada(App& a, Accion ac) {
    switch (ac) {
    case A_IZQ:    if (a.selSel % SEL_COLS > 0) --a.selSel; break;
    case A_DER:    if (a.selSel % SEL_COLS < SEL_COLS - 1 && a.selSel + 1 < N_OPC) ++a.selSel; break;
    case A_ARRIBA: if (a.selSel >= SEL_COLS) a.selSel -= SEL_COLS; break;
    case A_ABAJO:  if (a.selSel + SEL_COLS < N_OPC) a.selSel += SEL_COLS; break;
    case A_ATRAS: case A_SELECTOR: if (!a.selObligado) { a.capa = CAPA_NO; capaLiberar(a); } break;
    case A_OK:
        if (a.selSel == N_TEMAS) {
            estado::aj.interfaz = "puppy";
            estado::guardarAjustes();
            a.salir = true; a.codigoSalida = 42;      // launcher.sh abre Puppy
        } else {
            temaPoner(a, a.selSel);
            estado::aj.interfaz = kTemas[a.tema].id;
            estado::guardarAjustes();
            a.capa = CAPA_NO; a.selObligado = false;
            capaLiberar(a);
            cat::pedir("estilo", false, 1);
        }
        break;
    default: break;
    }
}

// ------------------------------------------------------------------ menu ---
static void dibMenu(App& a) {
    Paleta p = paleta(a);
    rect(0, 0, ANCHO, ALTO, rgb(0x000000, .5f));
    const float W = 360, HF = 46;
    float h = 58 + a.menu.size() * HF + 12, x = (ANCHO - W) / 2, y = (ALTO - h) / 2;
    Color panel = p.menu;
    halo(x, y + 4, W, h, 14, 14, rgb(0x000000, .35f));
    rrect(x, y, W, h, 14, panel);
    texto(a.menuTitulo, ANCHO / 2, y + 18, 17, p.texto, CENTRO, (int)W - 40, true);
    rect(x + 20, y + 50, W - 40, 1, conAlfa(p.texto, .18f));
    for (int i = 0; i < (int)a.menu.size(); ++i) {
        float fy = y + 58 + i * HF;
        bool sel = i == a.menuSel;
        if (sel) {
            if (!p.selBorde) rrect(x + 12, fy + 3, W - 24, HF - 6, 8, rgb(0xFFFFFF, .16f));
            else { rrect(x + 12, fy + 3, W - 24, HF - 6, 6, p.panel); rborde(x + 11, fy + 2, W - 22, HF - 4, 7, 3, p.resalte); }
        }
        icono(a.menu[i].icono, x + 40, fy + HF / 2, 20, sel ? p.acento : p.tenue);
        texto(a.menu[i].texto, x + 64, fy + HF / 2 - altoTexto(17) / 2.f, 17, sel ? p.texto : conAlfa(p.texto, .8f), IZQ, (int)W - 90);
    }
}

static void menuEntrada(App& a, Accion ac) {
    int n = (int)a.menu.size();
    if (n == 0) { a.capa = CAPA_NO; return; }
    switch (ac) {
    case A_ARRIBA: a.menuSel = (a.menuSel + n - 1) % n; break;
    case A_ABAJO:  a.menuSel = (a.menuSel + 1) % n; break;
    case A_ATRAS: case A_OPC: a.capa = CAPA_NO; break;
    case A_OK: {
        int id = a.menu[a.menuSel].id;
        a.capa = CAPA_NO;
        Entrada* e = a.actual();
        if (id == M_BUSCAR) buscaAbrir(a);
        else if (id == M_FAVORITO) alternarFavorito(a);
        else if (id == M_ARRANQUE && e) {
            bool estaba = estado::leerArranque() == e->clave();
            estado::ponerArranque(estaba ? nullptr : e);
            avisar(a, estaba ? TR("Ya no se abrirá al encender") : TR("Se abrirá al encender la consola"));
        } else if (id == M_APAGAR) { avisar(a, TR("Apagando…")); a.avisoHasta += 60000; sis::apagar(); }
        else if (id == M_REINICIAR) { avisar(a, TR("Reiniciando…")); a.avisoHasta += 60000; sis::reiniciar(); }
        break;
    }
    default: break;
    }
}

// --------------------------------------------------------------- comunes ---
void capaAbrir(App& a, Capa c) {
    a.capa = c;
    a.sucio = true;
    if (c == CAPA_AJUSTES) {
        a.ajSel = 0; a.ajScroll = 0;
        hayBrillo = sis::brillo(&brilloV, &brilloMax);
        sis::pedirVolumen();
        entSistema = cat::buscar("System\tSystem Settings");
    } else if (c == CAPA_IDIOMA) {
        a.idSel = estado::aj.idioma < 0 ? 1 : estado::aj.idioma;      // estreno: empieza en ingles
    } else if (c == CAPA_SELECTOR) {
        a.selSel = estado::aj.interfaz.empty() ? 0 : a.tema;
        a.selScroll = (float)std::clamp(a.selSel / SEL_COLS - SEL_FILAS + 1, 0, (N_OPC + SEL_COLS - 1) / SEL_COLS - SEL_FILAS);
        for (bool& l : a.vistaLista) l = false;
        a.vistaSucia = false;
        a.vistaHecha = ahora;
    }
}

void capaDibujar(App& a) {
    if (a.capa == CAPA_AJUSTES) dibAjustes(a);
    else if (a.capa == CAPA_SELECTOR) dibSelector(a);
    else if (a.capa == CAPA_IDIOMA) dibIdioma(a);
    else if (a.capa == CAPA_MENU) dibMenu(a);
    else if (a.capa == CAPA_CONTROLES) dibControles(a);
    else if (a.capa == CAPA_BUSCAR) buscaDibujar(a);

    if (!a.abriendo.empty()) {
        rect(0, 0, ANCHO, ALTO, rgb(0x000000, .62f));
        if (const Arte* ic = arte(a.abriendoIcono)) dibArte(ic, ANCHO / 2 - 32, 126, 64, 64, false, 1);
        texto(TR("Abriendo"), ANCHO / 2, 204, 15, rgb(0xFFFFFF, .7f), CENTRO);
        texto(a.abriendo, ANCHO / 2, 228, 24, rgb(0xFFFFFF), CENTRO, ANCHO - 80);
    } else if (!a.aviso.empty()) {
        float w = (float)anchoTexto(a.aviso, 15) + 36;
        float x = (ANCHO - w) / 2, y = 388;
        halo(x, y + 3, w, 34, 17, 10, rgb(0x000000, .3f));
        rrect(x, y, w, 34, 17, rgb(0x16181D, .94f));
        texto(a.aviso, ANCHO / 2, y + 17 - altoTexto(15) / 2.f, 15, rgb(0xFFFFFF), CENTRO);
    }
}

void capaEntrada(App& a, Accion ac) {
    if (a.capa == CAPA_AJUSTES) ajustesEntrada(a, ac);
    else if (a.capa == CAPA_SELECTOR) selectorEntrada(a, ac);
    else if (a.capa == CAPA_IDIOMA) idiomaEntrada(a, ac);
    else if (a.capa == CAPA_MENU) menuEntrada(a, ac);
    else if (a.capa == CAPA_BUSCAR) buscaEntrada(a, ac);
    else if (a.capa == CAPA_CONTROLES) { if (ac == A_ATRAS || ac == A_OK || ac == A_AJUSTES) a.capa = CAPA_AJUSTES; }
}

void capaCatalogoNuevo(App& a) {
    entSistema = cat::buscar("System\tSystem Settings");
    if (a.capa == CAPA_BUSCAR) buscaRepasar(a);
    if (a.capa == CAPA_MENU) a.capa = CAPA_NO;      // el menu apuntaba a una entrada del catalogo anterior
}

void capaLiberar(App& a) {
    for (auto& v : a.vista) { if (v) SDL_DestroyTexture(v); v = nullptr; }
    for (bool& l : a.vistaLista) l = false;
}
