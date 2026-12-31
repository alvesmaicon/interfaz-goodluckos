// Trabajo en segundo plano. El hilo que dibuja no toca nunca la tarjeta ni espera a otro programa: una SD
// lenta tarda decimas de segundo en un fsync o en listar una carpeta grande, y el menu pareceria colgado.
// Hay cuatro carriles, cada uno con su hilo, y dentro de un carril las tareas van en orden:
//   TARJETA     guardar ajustes, favoritos, recientes y registros
//   BIBLIOTECA  leer el catalogo y las carpetas de portadas
//   SISTEMA     volumen, bateria, abrir un juego, apagar
//   VIDEO       buscar, abrir y cerrar el video del juego elegido
#include "base.h"
#include <condition_variable>
#include <deque>
#include <mutex>
#include <thread>

namespace fondo {

constexpr Uint32 LENTA_MS = 3000;      // una tarea que tarde mas queda anotada en tirones.log

struct Tarea { const char* que; std::function<void()> hacer; };
struct Linea {
    std::mutex m;
    std::condition_variable cv, cvLibre;
    std::deque<Tarea> cola;
    std::thread hilo;
    bool fin = false, activa = false;
    const char* que = "";
    Uint32 desde = 0;
};
static Linea lineas[N_CARRILES];

static void trabajar(Linea& c) {
    std::unique_lock<std::mutex> l(c.m);
    for (;;) {
        c.cv.wait(l, [&] { return c.fin || !c.cola.empty(); });
        if (c.cola.empty()) return;      // fin, y ya sin nada pendiente
        Tarea t = std::move(c.cola.front());
        c.cola.pop_front();
        c.activa = true; c.que = t.que; c.desde = SDL_GetTicks();
        l.unlock();
        t.hacer();
        t.hacer = nullptr;
        Uint32 ms = SDL_GetTicks() - c.desde;
        if (ms > LENTA_MS) vigia::anotarTiron("en segundo plano", t.que, (int)ms);
        l.lock();
        c.activa = false;
        if (c.cola.empty()) c.cvLibre.notify_all();
    }
}

void pedir(Carril k, const char* que, std::function<void()> f) {
    Linea& c = lineas[k];
    std::lock_guard<std::mutex> l(c.m);
    if (c.fin) return;
    if (!c.hilo.joinable()) c.hilo = std::thread(trabajar, std::ref(c));
    c.cola.push_back({que, std::move(f)});
    c.cv.notify_one();
}

bool esperar(Carril k, int ms) {
    Linea& c = lineas[k];
    std::unique_lock<std::mutex> l(c.m);
    return c.cvLibre.wait_for(l, std::chrono::milliseconds(ms), [&] { return c.cola.empty() && !c.activa; });
}

void esperarTodo() { for (int k = 0; k < N_CARRILES; ++k) while (!esperar((Carril)k, 1000)) {} }

const char* atascada(int seg) {
    for (Linea& c : lineas) {
        std::lock_guard<std::mutex> l(c.m);
        if (c.activa && SDL_GetTicks() - c.desde > (Uint32)seg * 1000) return c.que;
    }
    return nullptr;
}

bool terminar(int ms) {
    bool bien = true;
    for (Linea& c : lineas) {
        { std::lock_guard<std::mutex> l(c.m); c.fin = true; c.cv.notify_all(); }
        if (!c.hilo.joinable()) continue;
        if (esperar((Carril)(&c - lineas), ms)) c.hilo.join(); else bien = false;
    }
    return bien;
}

}  // namespace fondo
