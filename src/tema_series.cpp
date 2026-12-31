// Estilo Xbox Series: la imagen del juego elegido llena la pantalla; abajo, una fila de mosaicos en la que
// crece el elegido, y debajo las categorias en tarjetas anchas. Arriba, accesos rapidos en circulos.
#include "base.h"

using namespace graf;

constexpr float X0 = 24, PIE = 346;                       // borde izquierdo y pie de los mosaicos
constexpr float MG = 150, MP = 88, MPASO = 98;            // mosaico elegido, los demas y su paso
constexpr float TY = 364, TW = 139, TH = 60, TPASO = 151; // tarjetas de categoria
constexpr float AY = 32, AR = 17, APASO = 42;             // accesos rapidos

// Zona con el foco (a.foco). De Z_ACCESOS en adelante, que circulo.
enum { Z_JUEGOS, Z_CATEGORIAS, Z_ACCESOS };
struct Acceso { Icono icono; const char* nombre; int cat; };
static const Acceso kAccesos[] = {
    {I_TODOS, "Biblioteca", cat::TODO}, {I_RELOJ, "Recientes", cat::RECIENTES}, {I_ESTRELLA, "Favoritos", cat::FAVORITOS},
    {I_ENGRANAJE, "Ajustes", -1}, {I_ENCENDIDO, "Energía", -1},
};
constexpr int N_ACCESOS = sizeof kAccesos / sizeof *kAccesos;

Paleta seriesPaleta(const App&) {
    Paleta p;
    p.fondo = rgb(0x0E1210); p.panel = rgb(0xFFFFFF, .10f); p.texto = rgb(0xFFFFFF); p.tenue = rgb(0xFFFFFF, .68f);
    p.acento = rgb(0x5BD25F); p.resalte = rgb(0x4CC552); p.linea = rgb(0xFFFFFF, .20f); p.oscuro = true;
    p.selBorde = true; p.pista = rgb(0x0E1210); p.menu = rgb(0x1B211D);
    return p;
}

void seriesFondo(App&) { degradado4(0, 0, ANCHO, ALTO, rgb(0x0B0E0C), rgb(0x111713), rgb(0x121C15), rgb(0x12401F)); }

static void foco(float x, float y, float w, float h, float r, Color c) {
    halo(x - 4, y - 4, w + 8, h + 8, r + 4, 9, conAlfa(c, .45f));
    rborde(x - 5, y - 5, w + 10, h + 10, r + 5, 3, c);
}

void seriesDibujar(App& a, bool vp) {
    auto& C = cat::C;
    Categoria& c = C[a.cat];
    int n = (int)c.ents.size();
    Paleta p = seriesPaleta(a);
    float primero = (float)std::clamp(c.sel - 1, 0, std::max(0, n - 5));                    // primer mosaico a la vista
    float tarjeta = (float)std::clamp(a.cat - 1, 0, std::max(0, (int)C.size() - 4));        // y primera tarjeta
    if ((int)a.an[2] != a.cat) { a.an[2] = (float)a.cat; a.an[1] = (float)c.sel; a.an[3] = primero; }
    if (!vp) {
        a.animando |= acercar(a.an[0], tarjeta, a.dt, 14);
        a.animando |= acercar(a.an[1], (float)c.sel, a.dt, 18);
        a.animando |= acercar(a.an[3], primero, a.dt, 15);
        a.animando |= acercar(a.psLista, 1, a.dt, 9);
        fondoSeguir(a);
        videoSeguir(a);
    }
    float ps = vp ? (float)c.sel : a.an[1], des = vp ? primero : a.an[3], dt = vp ? tarjeta : a.an[0], la = vp ? 1.f : a.psLista;
    Entrada* e = a.actual();

    // Fondo: la imagen del juego o su video, oscurecida arriba y abajo para que se lea todo.
    seriesFondo(a);
    const Arte* f = arte(vp ? fondoDe(e) : a.fondoRuta);
    float fa = f && !f->logo() ? (vp ? 1.f : a.fondoAlfa) : 0.f;      // un logotipo no llena la pantalla
    float m = f && f->alfa ? 90 : 0;                                   // los margenes transparentes, fuera de la pantalla
    const Arte* v = vp ? nullptr : video::cuadro();
    float va = v ? a.videoAlfa : 0.f;
    dibArte(f, -m, -m * .75f, ANCHO + 2 * m, ALTO + 1.5f * m, true, .72f * fa * (1 - va));
    dibArte(v, 0, 0, ANCHO, ALTO, true, .72f * va);
    fa = std::max(fa, va);
    degradadoV(0, 0, ANCHO, 110, rgb(0x000000, .20f + .52f * fa), rgb(0x000000, 0));
    degradadoV(0, 130, ANCHO, ALTO - 130, rgb(0x000000, 0), rgb(0x000000, .35f + .55f * fa));

    // Cabecera: la consola y sus juegos, los accesos rapidos, el reloj y la bateria.
    circulo(X0 + 16, AY, 16, p.resalte);
    icono(I_MANDO, X0 + 16, AY, 20, rgb(0xFFFFFF));
    texto("goodluckOS", X0 + 40, AY - 17, 13, p.texto, IZQ, 0, true);
    texto(cuantosJuegos(cat::totalJuegos()), X0 + 40, AY + 1, 12, p.tenue);
    for (int i = 0; i < N_ACCESOS; ++i) {
        float x = ANCHO / 2 + (i - (N_ACCESOS - 1) / 2.f) * APASO;
        bool sel = !vp && a.foco == Z_ACCESOS + i;
        circulo(x, AY, AR, rgb(0x000000, sel ? .85f : .45f));
        if (sel) {
            anillo(x, AY, AR + 3, 3, p.resalte);
            texto(TR(kAccesos[i].nombre), x, AY + AR + 6, 13, p.texto, CENTRO, 0, true);
        }
        icono(kAccesos[i].icono, x, AY, 18, conAlfa(p.texto, sel ? 1.f : .85f));
    }
    dibEstado(a, 616, AY, p.texto, 14);

    // Que se esta viendo, encima de la fila.
    float x = X0 + texto(c.nombre, X0, PIE - MG - 34, 17, p.texto, IZQ, 330, true) + 10;
    if (n > 0) texto(rellena(TR("{} de {}"), {std::to_string(c.sel + 1), std::to_string(n)}), x, PIE - MG - 31, 13, p.tenue);

    // Mosaicos: todos apoyados en la misma linea; el elegido crece y empuja a los que le siguen.
    if (n == 0) {
        rrect(X0, PIE - MG, MG, MG, 4, p.panel);
        icono(c.icono, X0 + MG / 2, PIE - MG / 2, 48, conAlfa(p.texto, .6f));
        texto(vacioMsg(a), X0 + MG + 16, PIE - 30, 15, p.tenue, IZQ, 430);
    }
    int desde = std::max(0, (int)std::floor(des) - 1), hasta = std::min(n - 1, (int)std::ceil(des) + 6);
    for (int i = desde; i <= hasta; ++i) {
        float k = 1 - std::min(1.f, std::fabs(i - ps)), m = lerp(MP, MG, k);
        float mx = X0 + (i - des) * MPASO + (MG - MP) * std::clamp(i - ps, 0.f, 1.f), my = PIE - m;
        if (mx > ANCHO || mx + m < 0) continue;
        Entrada& en = cat::E[c.ents[i]];
        if (i == c.sel && a.foco == Z_JUEGOS) foco(mx, my, m, m, 2, conAlfa(p.resalte, la));
        bool cargando = false;
        dibPortada(en, mx, my, m, m, true, la, &cargando);
        if (cargando && !vp) a.animando = true;
        bool fav = estado::esFavorito(en.clave());
        if (fav) { circulo(mx + m - 14, my + 14, 10, rgb(0x000000, .6f * la)); icono(I_ESTRELLA, mx + m - 14, my + 14, 13, rgb(0xFFD25A, la)); }
        if (k > .6f && !(en.arte.empty() && arteFallo(cat::iconoDe(en)))) {       // sin imagen, la caratula ya trae el nombre
            float al = la * (k - .6f) / .4f, alto = (float)altoTexto(13);
            auto lineas = envolver(en.visible, 13, (int)MG - 18, 2, true);
            float hb = lineas.size() * alto + 10, ty = PIE - hb + 5;
            rect(mx, PIE - hb, m, hb, rgb(0x0E1210, .84f * al));
            for (auto& l : lineas) { texto(l, mx + 9, ty, 13, conAlfa(p.texto, al), IZQ, (int)MG - 14, true); ty += alto; }
        }
    }

    // Tarjetas de categoria.
    for (int i = std::max(0, (int)dt - 1); i < (int)C.size() && i <= (int)dt + 5; ++i) {
        float tx = X0 + (i - dt) * TPASO;
        if (tx > ANCHO || tx + TW < 0) continue;
        bool sel = i == a.cat;
        if (sel && !vp && a.foco == Z_CATEGORIAS) foco(tx, TY, TW, TH, 2, p.resalte);
        degradado4(tx, TY, TW, TH, mezcla(C[i].color, rgb(0x0E1210), .35f), mezcla(C[i].color, rgb(0x0E1210), .55f),
                   mezcla(C[i].color, rgb(0x0E1210), .72f), mezcla(C[i].color, rgb(0x0E1210), .82f));
        icono(C[i].icono, tx + TW - 26, TY + 24, 30, conAlfa(p.texto, .30f));
        texto(C[i].corto, tx + 10, TY + TH - 25, 14, p.texto, IZQ, (int)TW - 20, true);
        if (sel) rect(tx, TY + TH - 3, TW, 3, p.resalte);
    }

    Color cp = conAlfa(p.texto, .92f);
    if (a.foco == Z_JUEGOS || vp) pistasComunes(a, 616, 456, cp, p.pista);
    else dibPista(dibPista(616, 456, "B", TR("Volver"), cp, p.pista), 456, "A", TR("Elegir"), cp, p.pista);
}

void seriesEntrada(App& a, Accion ac) {
    int paso = a.repeticion > 30 ? 5 : a.repeticion > 14 ? 2 : 1;
    if (ac == A_L || ac == A_R) { moverCategoria(a, ac == A_L ? -1 : 1); return; }
    if (a.foco == Z_JUEGOS) {
        switch (ac) {
        case A_IZQ:    listaMover(a, -paso); break;
        case A_DER:    listaMover(a, paso); break;
        case A_ARRIBA: a.foco = Z_ACCESOS; break;
        case A_ABAJO:  a.foco = Z_CATEGORIAS; break;
        default:       accionComun(a, ac); break;
        }
        return;
    }
    if (ac == A_AJUSTES) { capaAbrir(a, CAPA_AJUSTES); return; }
    if (a.foco == Z_CATEGORIAS) {
        switch (ac) {
        case A_IZQ: moverCategoria(a, -1); break;
        case A_DER: moverCategoria(a, 1); break;
        case A_ARRIBA: case A_OK: case A_ATRAS: a.foco = Z_JUEGOS; break;
        default: break;
        }
        return;
    }
    int i = a.foco - Z_ACCESOS;
    switch (ac) {
    case A_IZQ: if (i > 0) --a.foco; break;
    case A_DER: if (i < N_ACCESOS - 1) ++a.foco; break;
    case A_ABAJO: case A_ATRAS: a.foco = Z_JUEGOS; break;
    case A_OK:
        if (kAccesos[i].cat >= 0) { moverCategoria(a, kAccesos[i].cat - a.cat); a.foco = Z_JUEGOS; }
        else if (kAccesos[i].icono == I_ENGRANAJE) capaAbrir(a, CAPA_AJUSTES);
        else abrirEnergia(a);
        break;
    default: break;
    }
}
