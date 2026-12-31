// Video del juego elegido, sin sonido: lo lee un ffmpeg aparte (el que viene junto al programa, ver ffmpeg.sh, o
// el del sistema), que manda los cuadros por una tuberia a su ritmo. Un hilo los recoge y el bucle principal
// sube a la GPU solo el ultimo. Sin ffmpeg, o si el video no se puede leer, se queda la imagen de siempre.
// Buscarlo, abrirlo y cerrarlo toca la tarjeta o espera al ffmpeg: va en el carril VIDEO.
#include "base.h"
#include <csignal>
#include <cstring>
#include <fcntl.h>
#include <mutex>
#include <sys/prctl.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <thread>
#include <unistd.h>

namespace video {

struct Sesion {
    std::atomic<bool> fuera{false};       // el bucle principal ya no la quiere
    std::mutex mx;
    std::vector<Uint8> listo;             // ultimo cuadro entero (Y, U, V), con mx
    bool hay = false, fin = false;        // con mx
    int w = 0, h = 0;                     // con mx; no cambian mientras dura un video
    // Solo del carril VIDEO:
    pid_t hijo = -1;
    FILE* tubo = nullptr;
    std::thread hilo;
};
static std::shared_ptr<Sesion> ses;       // solo del hilo principal, igual que cua
static Arte cua;                          // el cuadro que esta en la GPU

static void acabar(Sesion& s) { std::lock_guard<std::mutex> l(s.mx); s.fin = true; }

static void leer(Sesion& s) {
    char l[256];
    int w = 0, h = 0;
    if (fgets(l, sizeof l, s.tubo) && strncmp(l, "YUV4MPEG2 ", 10) == 0) {
        for (char* p = strtok(l, " \n"); p; p = strtok(nullptr, " \n")) {
            if (*p == 'W') w = atoi(p + 1);
            else if (*p == 'H') h = atoi(p + 1);
        }
    }
    if (w > 0 && h > 0 && w <= ANCHO && h <= ALTO) {
        { std::lock_guard<std::mutex> lk(s.mx); s.w = w; s.h = h; }
        std::vector<Uint8> c((size_t)w * h + 2 * (size_t)((w + 1) / 2) * ((h + 1) / 2));
        while (fgets(l, sizeof l, s.tubo) && fread(c.data(), 1, c.size(), s.tubo) == c.size()) {
            std::lock_guard<std::mutex> lk(s.mx);
            if (s.listo.size() != c.size()) s.listo.resize(c.size());
            std::swap(s.listo, c);
            s.hay = true;
        }
    }
    acabar(s);
}

static bool arrancar(Sesion& s, const std::vector<std::string>& rutas) {
    if (s.fuera) return false;
    const char* ruta = nullptr;
    struct stat st;
    for (auto& r : rutas) if (stat(r.c_str(), &st) == 0 && S_ISREG(st.st_mode)) { ruta = r.c_str(); break; }
    if (!ruta) return false;
    char yo[512];
    ssize_t n = readlink("/proc/self/exe", yo, sizeof yo - 1);
    std::string prog(yo, n > 0 ? (size_t)n : 0);
    prog = prog.substr(0, prog.rfind('/') + 1) + "ffmpeg";
    if (access(prog.c_str(), X_OK) != 0) prog = "ffmpeg";
    if (s.fuera) return false;      // se paso a otro juego mientras la tarjeta contestaba
    // Nunca mas grande que la pantalla ni mas de 30 cuadros por segundo; los del Scraper ya vienen asi.
    const char* args[] = {prog.c_str(), "-nostdin", "-loglevel", "quiet", "-threads", "2", "-skip_loop_filter", "all", "-re", "-i", ruta,
        "-map", "0:v:0", "-vf", "scale=w='min(iw,640)':h='min(ih,480)':force_original_aspect_ratio=decrease:force_divisible_by=2:flags=fast_bilinear",
        "-pix_fmt", "yuv420p", "-fpsmax", "30", "-t", "60", "-f", "yuv4mpegpipe", "-", nullptr};
    int t[2];
    if (pipe2(t, O_CLOEXEC) != 0) return false;
    int nada = open("/dev/null", O_RDWR | O_CLOEXEC);
    s.hijo = fork();
    if (s.hijo == 0) {
        prctl(PR_SET_PDEATHSIG, SIGKILL);      // si acaba el hilo del carril, que solo pasa al salir
        dup2(nada, 0); dup2(t[1], 1); dup2(nada, 2);
        if (nice(5) == -1) {}
        execvp(args[0], (char* const*)args);
        _exit(127);
    }
    close(nada);
    close(t[1]);
    s.tubo = s.hijo > 0 ? fdopen(t[0], "r") : nullptr;
    if (!s.tubo) { close(t[0]); return false; }
    s.hilo = std::thread(leer, std::ref(s));
    return true;
}

static void cerrar(Sesion& s) {
    if (s.hijo > 0) kill(s.hijo, SIGKILL);
    if (s.hilo.joinable()) s.hilo.join();
    if (s.hijo > 0) waitpid(s.hijo, nullptr, 0);
    if (s.tubo) fclose(s.tubo);
}

void abrir(std::vector<std::string> rutas) {
    parar();
    if (rutas.empty()) return;
    ses = std::make_shared<Sesion>();
    fondo::pedir(fondo::VIDEO, "abrir el video", [s = ses, rutas = std::move(rutas)] { if (!arrancar(*s, rutas)) acabar(*s); });
}

void parar() {
    if (!ses) return;
    ses->fuera = true;
    fondo::pedir(fondo::VIDEO, "cerrar el video", [s = ses] { cerrar(*s); });
    ses.reset();
    if (cua.tex) SDL_DestroyTexture(cua.tex);
    cua = Arte();
}

bool abierto() { return ses != nullptr; }

bool terminado() {
    if (!ses) return true;
    std::lock_guard<std::mutex> l(ses->mx);
    return ses->fin && !ses->hay;
}

bool bombear() {
    if (!ses) return false;
    Sesion& s = *ses;
    std::lock_guard<std::mutex> l(s.mx);
    if (!s.hay) return s.fin;
    s.hay = false;
    if (!cua.tex) {
        cua.tex = SDL_CreateTexture(graf::R, SDL_PIXELFORMAT_IYUV, SDL_TEXTUREACCESS_STREAMING, s.w, s.h);
        if (!cua.tex) return false;
        SDL_SetTextureBlendMode(cua.tex, SDL_BLENDMODE_BLEND);
        SDL_SetTextureScaleMode(cua.tex, SDL_ScaleModeLinear);
        cua.w = s.w; cua.h = s.h;
    }
    int cw = (s.w + 1) / 2, ch = (s.h + 1) / 2;
    const Uint8* y = s.listo.data(), *u = y + (size_t)s.w * s.h, *v = u + (size_t)cw * ch;
    SDL_UpdateYUVTexture(cua.tex, nullptr, y, s.w, u, cw, v, cw);
    return true;
}

const Arte* cuadro() { return cua.tex ? &cua : nullptr; }

}  // namespace video
