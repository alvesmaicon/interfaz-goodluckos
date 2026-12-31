// Catalogo: lee los mismos ficheros .puppy que el lanzador Puppy y los ordena en categorias.
// El formato y las reglas (quien pisa a quien, como se arma la orden) siguen a puppy.cpp.
#include "base.h"
#include <cerrno>
#include <cstring>
#include <dirent.h>
#include <fstream>
#include <map>
#include <mutex>
#include <set>
#include <string_view>
#include <sys/stat.h>
#include <unordered_map>
#include <unordered_set>

namespace cat {

std::vector<Entrada> E;
std::vector<Categoria> C;
bool completa = true;
unsigned gen = 0;                       // sube con cada catalogo nuevo: invalida indices guardados
std::vector<std::string> errores;       // lecturas que fallaron en el ultimo intento ("ruta: motivo")
int ultimaCargaMs = 0;
static int total = 0;                   // juegos y apps distintos, los de consola incluidos

struct Archivo {
    std::string nombre, desc, cmd, iconoDef;
    std::vector<std::string> dirs, exts, iconDirs;
    enum { SIN_PEDIR, PEDIDOS, LISTOS } estadoIconos = SIN_PEDIR;
    std::unordered_map<std::string, std::string> iconos;   // nombre sin extension -> ruta
};
static std::vector<Archivo> archivos;
// Los juegos nativos no tienen carpeta propia: el Scraper de goodluckOS deja lo suyo aqui, por nombre.
static const std::string kPorts = "/home/player/ports/media/";
static std::unordered_map<std::string, int> indice;        // clave de cada entrada -> su posicion
static std::vector<std::string> fallos;      // se llena durante una lectura; solo la usa el carril BIBLIOTECA

// Lo que sale de una revision de la tarjeta. Se prepara entero en segundo plano, indices incluidos, para que
// ponerlo en uso sea solo un cambio de punteros.
struct Lectura {
    bool leida = false, cambio = false;      // leida: hubo que leer; si no, la huella era la misma
    std::string motivo;
    int avisar = 0, total = 0, ms = 0;
    Uint64 firma = 0;
    std::vector<Entrada> E;
    std::vector<Categoria> C;
    std::vector<Archivo> archivos;
    std::vector<std::string> vigilados, fallos;            // vigilados: ficheros y carpetas de los que sale el catalogo
    std::unordered_map<std::string, int> indice;
    busca::Indice nombres;
};
static void listarIconos(Archivo& a);
static Uint64 firma(const std::vector<std::string>& vigilados);

static void fallo(const std::string& ruta, int err) {
    fallos.push_back(ruta + ": " + (err ? strerror(err) : "lectura cortada"));
}

struct Registro { bool esArchivo = false; Entrada e; Archivo a; std::string colorTxt, declarada; };

static void ponerArte(std::vector<Entrada>& E);

// ----------------------------------------------------------- utilidades ---
static std::string recorta(const std::string& s) {
    size_t a = 0, b = s.size();
    while (a < b && isspace((unsigned char)s[a])) ++a;
    while (b > a && isspace((unsigned char)s[b - 1])) --b;
    return s.substr(a, b - a);
}
static std::string mayus(std::string s) { for (auto& c : s) c = (char)toupper((unsigned char)c); return s; }
static std::string minus(std::string s) { for (auto& c : s) c = (char)tolower((unsigned char)c); return s; }

static std::vector<std::string> lista(const std::string& s) {
    std::vector<std::string> out;
    size_t ini = 0;
    while (ini <= s.size()) {
        size_t fin = s.find(';', ini);
        if (fin == std::string::npos) fin = s.size();
        std::string item = recorta(s.substr(ini, fin - ini));
        if (!item.empty()) out.push_back(item);
        ini = fin + 1;
    }
    return out;
}

// Nombre de un juego como fichero en la FAT de HOME, igual que lo escribe el Scraper.
static std::string nombreFat(std::string s) {
    for (char& c : s) if (strchr("\\/:*?\"<>|", c)) c = '_';
    return s;
}

static std::string comillas(const std::string& s) {
    std::string out = "'";
    for (char c : s) { if (c == '\'') out += "'\\''"; else out += c; }
    return out + "'";
}

// Sustituye los bytes que no son UTF-8 valido (nombres de fichero raros) por '?'.
static std::string utf8(const std::string& s) {
    std::string out;
    size_t i = 0;
    while (i < s.size()) {
        unsigned char c = (unsigned char)s[i];
        int n = c < 0x80 ? 1 : (c >> 5) == 6 ? 2 : (c >> 4) == 14 ? 3 : (c >> 3) == 30 ? 4 : 0;
        bool ok = n > 0 && i + n <= s.size();
        for (int k = 1; ok && k < n; ++k) ok = ((unsigned char)s[i + k] & 0xC0) == 0x80;
        if (ok && c >= 0x20) { out.append(s, i, n); i += n; }
        else if (ok) { out += ' '; i += n; }
        else { out += '?'; ++i; }
    }
    return out;
}

// "Juego (USA, Europe) [!]" -> "Juego"
static std::string nombreVisible(const std::string& s) {
    std::string t = utf8(s);
    for (;;) {
        while (!t.empty() && t.back() == ' ') t.pop_back();
        if (t.size() < 3) break;
        char cierra = t.back(), abre = cierra == ')' ? '(' : cierra == ']' ? '[' : 0;
        if (!abre) break;
        size_t p = t.rfind(abre);
        if (p == std::string::npos || p == 0) break;
        t.erase(p);
    }
    for (auto& c : t) if (c == '_') c = ' ';
    return t.empty() ? utf8(s) : t;
}

// Si el nombre empieza por un numero de serie ("0007 ", "12. ", "003 - "), posicion donde sigue el titulo.
static size_t trasNumero(const std::string& s) {
    size_t i = 0;
    while (i < s.size() && isdigit((unsigned char)s[i])) ++i;
    if (i < 2 || i > 5) return 0;
    size_t j = i;
    while (j < s.size() && (s[j] == ' ' || s[j] == '.' || s[j] == '-' || s[j] == '_')) ++j;
    return j > i && j < s.size() ? j : 0;
}

static Color colorHex(const std::string& s, Color def) {
    if (s.size() == 7 && s[0] == '#') {
        char* fin = nullptr;
        unsigned long v = strtoul(s.c_str() + 1, &fin, 16);
        if (fin && !*fin) return rgb((Uint32)v);
    }
    return def;
}

// Color estable a partir del nombre, para lo que no trae uno propio.
static Color colorDeNombre(const std::string& s) {
    Uint32 h = 2166136261u;
    for (unsigned char c : s) { h ^= c; h *= 16777619u; }
    static const Uint32 gama[] = {0x3B6FD9, 0x7A4FD6, 0xC2477A, 0xD0563A, 0xC98A1B, 0x3E9A56, 0x1F9AA8, 0x5567A8, 0x9A4FB8, 0x2F7FBF};
    return rgb(gama[h % (sizeof gama / sizeof *gama)]);
}

// Sistemas conocidos, por el nombre de su carpeta de juegos. El orden de las consolas en el menu es el de
// la enumeracion Consola: primero las portatiles de Nintendo, luego sus sobremesa, Sega, Sony, etc.
struct Sistema { const char* dir; const char* corto; Uint32 color; Icono glifo; Consola consola; };
static const Sistema kSistemas[] = {
    {"gb", "GB", 0x6E8B3D, I_PORTATIL, CON_GB},          {"gbc", "GBC", 0x8A4FBF, I_PORTATIL, CON_GBC},
    {"gba", "GBA", 0x4B55C9, I_PORTATIL, CON_GBA},       {"nes", "NES", 0xB5372E, I_CARTUCHO, CON_NES},
    {"snes", "SNES", 0x6957B0, I_CARTUCHO, CON_SNES},    {"n64", "N64", 0x2E8F5B, I_CARTUCHO, CON_N64},
    {"nds", "NDS", 0x7C8799, I_PORTATIL, CON_NDS},       {"genesis", "MD", 0x2F4C9E, I_CARTUCHO, CON_MD},
    {"sms", "SMS", 0xB8402F, I_CARTUCHO, CON_SMS},       {"gg", "GG", 0x1F78B4, I_PORTATIL, CON_GG},
    {"segacd", "SCD", 0x3A66A8, I_DISCO, CON_SCD},       {"dreamcast", "DC", 0xD9712B, I_DISCO, CON_DC},
    {"psx", "PSX", 0x55678F, I_DISCO, CON_PSX},          {"psp", "PSP", 0x4A5068, I_PORTATIL, CON_PSP},
    {"pcengine", "PCE", 0xCF5A22, I_CARTUCHO, CON_PCE},  {"neogeo", "NEO", 0xB8941F, I_ARCADE, CON_NEO},
    {"cps1", "CPS", 0x2B62B8, I_ARCADE, CON_CPS},        {"cps2", "CPS", 0x2B62B8, I_ARCADE, CON_CPS},
    {"cps3", "CPS", 0x2B62B8, I_ARCADE, CON_CPS},        {"mame", "ARC", 0xA83C78, I_ARCADE, CON_ARC},
    {"arcade", "ARC", 0xA83C78, I_ARCADE, CON_ARC},      {"dos", "DOS", 0x4D7A8C, I_MONITOR, CON_DOS},
    {"doom", "DOOM", 0x9C3A2B, I_MONITOR, CON_DOOM},
};
// Otros nombres de carpeta y extensiones de juego que delatan el sistema cuando la carpeta se llama de otro modo.
struct Alias { const char* nombre; const char* dir; };
static const Alias kCarpetas[] = {
    {"gameboy", "gb"}, {"megadrive", "genesis"}, {"md", "genesis"}, {"mastersystem", "sms"}, {"gamegear", "gg"},
    {"megacd", "segacd"}, {"sfc", "snes"}, {"fc", "nes"}, {"famicom", "nes"}, {"dc", "dreamcast"}, {"ps1", "psx"},
    {"psone", "psx"}, {"pce", "pcengine"}, {"tg16", "pcengine"}, {"fbneo", "arcade"}, {"fba", "arcade"},
};
static const Alias kExtensiones[] = {
    {"gb", "gb"}, {"gbc", "gbc"}, {"gba", "gba"}, {"nes", "nes"}, {"fds", "nes"}, {"sfc", "snes"}, {"smc", "snes"},
    {"n64", "n64"}, {"z64", "n64"}, {"v64", "n64"}, {"nds", "nds"}, {"md", "genesis"}, {"smd", "genesis"}, {"gen", "genesis"},
    {"sms", "sms"}, {"gg", "gg"}, {"pce", "pcengine"}, {"pbp", "psx"}, {"cso", "psp"}, {"cdi", "dreamcast"}, {"gdi", "dreamcast"},
    {"wad", "doom"},
};

// nombres.tsv, opcional en cada carpeta de juegos: "nombre_sin_extension<TAB>titulo", una linea por juego.
// Es para los que no se pueden renombrar (los .zip de arcade). Las lineas mal formadas se saltan.
static void leerTitulos(const std::string& ruta, std::unordered_map<std::string, std::string>& out) {
    std::ifstream in(ruta);
    std::string l;
    bool primera = true;
    while (in && std::getline(in, l)) {
        if (primera && l.compare(0, 3, "\xEF\xBB\xBF") == 0) l.erase(0, 3);
        primera = false;
        while (!l.empty() && (l.back() == '\r' || l.back() == ' ' || l.back() == '\t')) l.pop_back();
        size_t t = l.find('\t');
        if (t == std::string::npos || t == 0 || l.size() > 600) continue;
        std::string clave = l.substr(0, t), titulo = l.substr(t + 1);
        size_t otra = titulo.find('\t');
        if (otra != std::string::npos) titulo.erase(otra);
        while (!titulo.empty() && titulo[0] == ' ') titulo.erase(0, 1);
        while (!clave.empty() && clave.back() == ' ') clave.pop_back();
        if (clave.empty() || titulo.empty()) continue;
        out.emplace(clave, utf8(titulo));
    }
}

static const Sistema* sistemaDir(const std::string& dir) {
    for (const auto& s : kSistemas) if (dir == s.dir) return &s;
    return nullptr;
}

// De que sistema es un [ARCHIVE]: por su carpeta y, si no se reconoce, por las extensiones que admite.
static const Sistema* sistemaDe(const Archivo& a) {
    for (auto dir : a.dirs) {
        while (!dir.empty() && dir.back() == '/') dir.pop_back();
        size_t p = dir.rfind('/');
        std::string base = minus(p == std::string::npos ? dir : dir.substr(p + 1));
        if (const Sistema* s = sistemaDir(base)) return s;
        for (const auto& al : kCarpetas) if (base == al.nombre) return sistemaDir(al.dir);
    }
    for (auto e : a.exts) {
        if (!e.empty() && e[0] == '.') e.erase(0, 1);
        for (const auto& al : kExtensiones) if (minus(e) == al.nombre) return sistemaDir(al.dir);
    }
    return nullptr;
}

// Una [ENTRY] suelta que abre un juego con un emulador ("retroarch ... /home/player/roms/psp/X/EBOOT.PBP")
// es de esa consola aunque se declare como Games: el sistema sale de la carpeta de roms de su orden.
static const Sistema* sistemaDeOrden(const std::string& cmd) {
    if (cmd.find("retroarch") == std::string::npos) return nullptr;
    size_t p = cmd.find("/roms/");
    if (p == std::string::npos) return nullptr;
    p += 6;
    size_t f = cmd.find('/', p);
    if (f == std::string::npos) return nullptr;
    std::string dir = minus(cmd.substr(p, f - p));
    if (const Sistema* s = sistemaDir(dir)) return s;
    for (const auto& al : kCarpetas) if (dir == al.nombre) return sistemaDir(al.dir);
    return nullptr;
}

// Entradas del sistema que se muestran en espanol. La orden que se ejecuta no cambia.
struct Trad { const char* en; const char* es; const char* desc; };
static const Trad kTrad[] = {
    {"Reboot", "Reiniciar", "Reinicia la consola"},
    {"Power Off", "Apagar", "Apaga la consola"},
    {"Eject TF-2", "Expulsar TF-2", "Expulsa la tarjeta de la ranura TF-2"},
    {"System Settings", "Ajustes del sistema", "Brillo, volumen y demás opciones de goodluckOS"},
    {"App Installer", "Instalador de apps", "Instala o quita apps desde la carpeta apps"},
    {"Resize Home", "Ampliar HOME", "Cambia el tamaño de la partición HOME"},
    {"User Guide", "Guía de uso", "Cómo usar goodluckOS (en inglés)"},
    {"Credits", "Créditos", "Quién hizo goodluckOS"},
    {"Last App Log", "Registro de la última app", "Lo que escribió la última app al ejecutarse"},
    {"Process Viewer", "Procesos", "Procesos en marcha (top)"},
    {"AlsaMixer", "Mezclador de sonido", "Ajustes de sonido (alsamixer)"},
    {"Dmesg", "Registro del núcleo", "Mensajes del núcleo"},
    {"Lsblk", "Almacenamiento", "Tarjetas y particiones conectadas"},
};

// ------------------------------------------------------------- lectura ---
static void anadir(std::vector<Registro>& regs, const Registro& r) {
    for (auto& x : regs) {
        if (x.esArchivo != r.esArchivo) continue;
        if (r.esArchivo ? x.a.nombre == r.a.nombre : (x.e.catOrig == r.e.catOrig && x.e.nombre == r.e.nombre)) { x = r; return; }
    }
    regs.push_back(r);
}

static void leerPuppy(const std::string& ruta, std::vector<Registro>& regs) {
    errno = 0;
    std::ifstream in(ruta);
    if (!in) {
        // Que no exista es normal (carpeta de app sin app.puppy); cualquier otro motivo es un fallo de lectura.
        if (errno != ENOENT && errno != ENOTDIR) fallo(ruta, errno);
        return;
    }
    std::string seccion, linea;
    std::map<std::string, std::string> kv;
    auto get = [&](const char* k) { auto it = kv.find(k); return it == kv.end() ? std::string() : it->second; };
    auto volcar = [&]() {
        if (!get("INTERFAZ_OCULTAR").empty()) { kv.clear(); return; }
        if (seccion == "ENTRY") {
            Registro r;
            r.e.catOrig = get("CATEGORY").empty() ? "Applications" : get("CATEGORY");
            r.e.nombre = get("NAME");
            r.e.desc = utf8(get("DESCRIPTION"));
            r.e.terminal = !get("TERMINAL").empty();
            r.e.cmd = get("COMMAND");
            r.e.icono = get("ICON");
            r.colorTxt = get("COLOR");
            if (!r.e.nombre.empty() && !r.e.cmd.empty()) anadir(regs, r);
        } else if (seccion == "ARCHIVE") {
            Registro r;
            r.esArchivo = true;
            r.a.nombre = get("NAME");
            r.a.desc = utf8(get("DESCRIPTION"));
            r.a.cmd = get("COMMAND");
            r.a.iconoDef = get("DEFAULT_ICON");
            r.a.dirs = lista(get("ENTRY_DIRECTORIES"));
            r.a.exts = lista(get("ENTRY_EXTENSIONS"));
            r.a.iconDirs = lista(get("ENTRY_ICONS_DIRECTORIES"));
            if (!r.a.nombre.empty() && !r.a.dirs.empty()) anadir(regs, r);
        }
        kv.clear();
    };
    while (std::getline(in, linea)) {
        linea = recorta(linea);
        if (linea.empty() || linea[0] == '#' || linea[0] == ';') continue;
        if (linea.front() == '[' && linea.back() == ']') {
            volcar();
            seccion = mayus(recorta(linea.substr(1, linea.size() - 2)));
            continue;
        }
        size_t eq = linea.find('=');
        if (eq == std::string::npos) continue;
        kv[mayus(recorta(linea.substr(0, eq)))] = recorta(linea.substr(eq + 1));
    }
    if (in.bad()) { fallo(ruta, errno ? errno : EIO); return; }   // cortado a medias: no se da por bueno
    volcar();
}

// Lista un directorio: nombres de ficheros normales (o de todo, si soloFicheros es falso).
// Que la carpeta no exista no es un error (consola sin juegos, tarjeta TF-2 sin poner). Un fallo al
// abrirla o a mitad de la lectura si lo es: se reintenta, y si persiste queda anotado en `fallos`
// para que quien llama no tome una lista vacia o cortada por la verdad.
static bool listarUna(const std::string& dir, bool soloFicheros, std::vector<std::string>& out, int& err) {
    out.clear();
    err = 0;
    DIR* d = opendir(dir.c_str());
    if (!d) {
        if (errno == ENOENT || errno == ENOTDIR) return true;
        err = errno ? errno : EIO;
        return false;
    }
    for (;;) {
        errno = 0;
        dirent* e = readdir(d);
        if (!e) { err = errno; break; }
        if (e->d_name[0] == '.') continue;
        if (soloFicheros) {
            bool fichero = e->d_type == DT_REG;
            if (e->d_type == DT_UNKNOWN || e->d_type == DT_LNK) {
                struct stat st;
                fichero = stat((dir + "/" + e->d_name).c_str(), &st) == 0 && S_ISREG(st.st_mode);
            }
            if (!fichero) continue;
        }
        out.push_back(e->d_name);
    }
    closedir(d);
    return err == 0;
}

static std::vector<std::string> listar(const std::string& dir, bool soloFicheros) {
    std::vector<std::string> out;
    int err = 0;
    for (int intento = 0; intento < 3; ++intento) {
        if (listarUna(dir, soloFicheros, out, err)) return out;
        SDL_Delay(30 * (intento + 1));
    }
    fallo(dir, err);
    return out;
}

static void partir(const std::string& fichero, std::string& base, std::string& ext) {
    size_t p = fichero.rfind('.');
    if (p == std::string::npos || p == 0) { base = fichero; ext.clear(); }
    else { base = fichero.substr(0, p); ext = minus(fichero.substr(p + 1)); }
}

static int prioridad(const std::string& ruta) {
    std::string base, ext;
    partir(ruta, base, ext);
    return ext == "m3u" ? 3 : ext == "cue" ? 2 : ext == "chd" ? 1 : 0;
}

static Categoria& categoria(std::vector<Categoria>& v, const std::string& id, const std::string& nombre,
                            const std::string& corto, Icono icono, Color color) {
    for (auto& c : v) if (c.id == id) return c;
    Categoria c;
    c.id = id; c.nombre = nombre; c.corto = corto; c.icono = icono; c.color = color;
    v.push_back(c);
    return v.back();
}

// Lee todo de nuevo en vectores aparte y solo al final los cambia por los que estan en uso.
// Corre en segundo plano. conIconos: consolas cuyas portadas ya estaban listadas; se listan otra vez aqui para
// que al poner el catalogo nuevo no desaparezcan un momento de la pantalla.
static void leer(Lectura& lec, const std::set<std::string>& conIconos) {
    Uint32 t0 = SDL_GetTicks();
    auto &E = lec.E;                        // tapan a los globales
    auto &C = lec.C;
    auto &archivos = lec.archivos;
    auto &vigilados = lec.vigilados;
    fallos.clear();
    std::vector<Registro> regs;
    for (const char* f : {"/usr/share/puppy/apps.puppy", "/home/player/apps.puppy"}) {
        vigilados.push_back(sis::raiz(f));
        leerPuppy(sis::raiz(f), regs);
    }
    {
        std::string dir = sis::raiz("/home/player/.local/share/applications");
        vigilados.push_back(dir);
        for (auto& f : listar(dir, true)) {
            std::string base, ext;
            partir(f, base, ext);
            if (ext == "puppy") { vigilados.push_back(dir + "/" + f); leerPuppy(dir + "/" + f, regs); }
        }
    }
    // Apps instaladas: una carpeta por app en HOME/apps con su app.puppy; se ejecutan dentro de su carpeta.
    {
        std::string dir = sis::raiz("/home/player/apps");
        vigilados.push_back(dir);
        std::vector<Registro> apps;
        for (auto& carpeta : listar(dir, false)) {
            std::vector<Registro> halladas;
            vigilados.push_back(dir + "/" + carpeta + "/app.puppy");
            leerPuppy(dir + "/" + carpeta + "/app.puppy", halladas);
            for (auto& r : halladas) {
                if (r.esArchivo) continue;
                std::string real = "/home/player/apps/" + carpeta;
                r.declarada = r.e.catOrig;       // lo que la app dice ser ("Games"); Puppy la pone siempre en Apps
                r.e.catOrig = TR("Apps");
                r.e.cmd = "cd " + comillas(real) + " && " + r.e.cmd;
                if (!r.e.icono.empty() && r.e.icono[0] != '/') r.e.icono = real + "/" + r.e.icono;
                apps.push_back(r);
            }
        }
        std::sort(apps.begin(), apps.end(), [](const Registro& l, const Registro& r) { return minus(l.e.nombre) < minus(r.e.nombre); });
        for (auto& r : apps) anadir(regs, r);
    }

    // Imagenes del Scraper para los juegos nativos. Son adorno: si no se pueden leer, no cuenta como fallo.
    std::unordered_map<std::string, std::string> suImagen;
    {
        std::string dir = sis::raiz(kPorts + "images");
        std::vector<std::string> fs;
        int err = 0;
        vigilados.push_back(dir);
        listarUna(dir, true, fs, err);
        for (auto& f : fs) {
            std::string base, ext;
            partir(f, base, ext);
            if (ext == "png" || ext == "jpg" || ext == "jpeg") suImagen.emplace(base, dir + "/" + f);
        }
    }

    std::vector<Categoria> juegos, consolas, otras, apps, sistema;
    Categoria& cJuegos = categoria(juegos, "juegos", TR("Juegos"), TR("Juegos"), I_MANDO, rgb(0x3B6FD9));
    Categoria& cApps = categoria(apps, "apps", TR("Apps"), TR("Apps"), I_REJILLA, rgb(0x3E9A56));
    Categoria& cSis = categoria(sistema, "sistema", TR("Sistema"), TR("Sistema"), I_ENGRANAJE, rgb(0x6B7280));
    std::vector<int> terminal;
    std::unordered_map<std::string, std::string> porSistema, consolaDe;   // carpeta del sistema / nombre del [ARCHIVE] -> categoria
    std::vector<std::string> juntadas;
    std::unordered_set<std::string> tituladas;

    auto interna = [&](const char* nombre, const char* desc, Interna que, Icono glifo) {
        Entrada e;
        e.nombre = nombre; e.visible = TR(nombre); e.desc = TR(desc); e.catOrig = "Interfaz"; e.interna = que;
        e.glifo = glifo; e.color = rgb(0x4B5563); e.corto = "";
        E.push_back(e);
        cSis.ents.push_back((int)E.size() - 1);
    };
    interna("Ajustes", "Interfaz, colores, brillo, volumen y controles", INT_AJUSTES, I_ENGRANAJE);

    for (auto& r : regs) {
        if (r.esArchivo) {
            int ia = (int)archivos.size();
            archivos.push_back(r.a);
            Archivo& a = archivos.back();
            const Sistema* sist = sistemaDe(a);
            std::vector<std::string> exts;
            for (auto e : a.exts) { if (!e.empty() && e[0] == '.') e.erase(0, 1); exts.push_back(minus(e)); }
            std::vector<Entrada> nuevas;
            std::unordered_set<std::string> conTitulo;
            for (auto& dir : a.dirs) {
                vigilados.push_back(sis::raiz(dir));
                vigilados.push_back(sis::raiz(dir) + "/nombres.tsv");
                std::unordered_map<std::string, std::string> titulos;
                leerTitulos(sis::raiz(dir) + "/nombres.tsv", titulos);
                for (auto& f : listar(sis::raiz(dir), true)) {
                    std::string base, ext;
                    partir(f, base, ext);
                    if (!exts.empty() && std::find(exts.begin(), exts.end(), ext) == exts.end()) continue;
                    Entrada e;
                    auto ti = titulos.find(base);
                    if (ti != titulos.end()) conTitulo.insert(base);
                    e.nombre = base; e.visible = ti != titulos.end() ? ti->second : nombreVisible(base); e.desc = a.desc.empty() ? utf8(a.nombre) : a.desc;
                    e.cmd = a.cmd; e.ruta = dir + "/" + f; e.catOrig = a.nombre; e.archivo = ia;
                    nuevas.push_back(std::move(e));
                }
            }
            if (nuevas.empty()) continue;      // las consolas sin juegos no se muestran
            // Familia Game Boy: el modelo sale de los juegos que hay de verdad. Con alguno de Advance, la SP,
            // que los abre todos; si no, con alguno de Color, la Color; y si solo hay de la primera, la clasica.
            if (sist && sist->consola <= CON_GBA) {
                int modelo = -1;
                for (auto& e : nuevas) {
                    std::string base, ext;
                    partir(e.ruta, base, ext);
                    modelo = std::max(modelo, ext == "gba" ? 2 : ext == "gbc" ? 1 : ext == "gb" ? 0 : -1);
                }
                if (modelo >= 0) sist = sistemaDir(modelo == 2 ? "gba" : modelo == 1 ? "gbc" : "gb");
            }
            // Sistema desconocido: su nombre (que se recorta al dibujar) y un color estable.
            std::string corto = sist ? sist->corto : utf8(a.nombre);
            Color color = sist ? rgb(sist->color) : colorDeNombre(a.nombre);
            Icono glifo = sist ? sist->glifo : I_CARTUCHO;
            int consola = sist ? sist->consola : CON_OTRA;
            for (auto& e : nuevas) { e.color = color; e.glifo = glifo; e.corto = corto; e.consola = consola; }
            // Colecciones numeradas ("0007 Juego"): el numero se queda para ordenar, pero no se muestra.
            // Vale si casi todos van numerados, o si hay una tanda con ceros delante ("0007"), que no es un titulo.
            size_t numeradas = 0, conCero = 0;
            // Los que traen titulo en nombres.tsv se quedan como vienen.
            for (auto& e : nuevas) if (!conTitulo.count(e.nombre) && trasNumero(e.visible)) { ++numeradas; if (e.visible[0] == '0') ++conCero; }
            bool todas = nuevas.size() >= 8 && numeradas > 0 && numeradas * 10 >= (nuevas.size() - conTitulo.size()) * 6;
            if (todas || conCero >= 5)
                for (auto& e : nuevas) {
                    size_t p = conTitulo.count(e.nombre) ? 0 : trasNumero(e.visible);
                    if (p && (todas || (e.visible[0] == '0' && p >= 4))) e.visible.erase(0, p);
                }
            // Orden: por nombre de fichero, o por titulo si la carpeta trae nombres.tsv.
            bool porTitulo = !conTitulo.empty();
            std::sort(nuevas.begin(), nuevas.end(), [porTitulo](const Entrada& l, const Entrada& r) {
                if (porTitulo) { std::string a = minus(l.visible), b = minus(r.visible); if (a != b) return a < b; }
                return minus(l.nombre) < minus(r.nombre);
            });
            // Dos [ARCHIVE] del mismo sistema (los discos de PlayStation y sus .pbp) son una sola consola,
            // con el nombre del primero; cada juego conserva la orden de su propio [ARCHIVE].
            std::string idCat = "c:" + a.nombre;
            if (sist) {
                auto it = porSistema.find(sist->dir);
                if (it != porSistema.end()) idCat = it->second; else porSistema[sist->dir] = idCat;
            }
            consolaDe[a.nombre] = idCat;
            Categoria& c = categoria(consolas, idCat, utf8(a.nombre), corto, glifo, color);
            c.consola = consola;
            size_t antes = c.ents.size();
            if (antes) juntadas.push_back(idCat);
            if (porTitulo) tituladas.insert(idCat);
            for (auto& e : nuevas) {
                // Mismo juego con varias extensiones (.cue y .bin): queda una sola entrada, la mejor.
                if (c.ents.size() > antes && E[c.ents.back()].nombre == e.nombre) {
                    if (prioridad(e.ruta) > prioridad(E[c.ents.back()].ruta)) E[c.ents.back()] = std::move(e);
                    continue;
                }
                E.push_back(std::move(e));
                c.ents.push_back((int)E.size() - 1);
            }
            continue;
        }
        Entrada e = r.e;
        e.visible = utf8(e.nombre);
        e.iconoResuelto = true;
        if (!e.icono.empty() && e.icono[0] == '/') e.icono = sis::raiz(e.icono);
        auto im = suImagen.find(nombreFat(e.nombre));
        if (im != suImagen.end()) e.icono = im->second;
        e.color = colorHex(r.colorTxt, colorDeNombre(e.nombre));
        e.glifo = I_MANDO;
        const std::string& co = e.catOrig;
        Categoria* dest;
        Categoria* suConsola = nullptr;
        if (co == "Games" || co == "Ports")
            if (const Sistema* s = sistemaDeOrden(e.cmd)) {
                auto it = porSistema.find(s->dir);
                if (it != porSistema.end()) for (auto& c : consolas) if (c.id == it->second) suConsola = &c;
            }
        if (suConsola) dest = suConsola;
        else if (co == "Games" || co == "Ports") { dest = &cJuegos; e.corto = co == "Ports" ? "PORT" : ""; }
        // Un juego puesto con el Instalador de apps va con los juegos, que es donde se le busca.
        else if (co == TR("Apps") && (r.declarada == "Games" || r.declarada == "Ports")) { dest = &cJuegos; e.corto = "APP"; }
        else if (co == TR("Apps") || co == "Applications" || co == "Emulators/Frontends") { dest = &cApps; e.glifo = I_REJILLA; }
        else if (co == "System" || co == "Terminal") {
            dest = &cSis; e.glifo = co == "Terminal" ? I_TERMINAL : I_ENGRANAJE; e.color = rgb(0x4B5563);
            for (const auto& t : kTrad) if (e.nombre == t.en) { e.visible = TR(t.es); e.desc = TR(t.desc); }
            if (e.nombre == "Reboot") { e.interna = INT_REINICIAR; e.glifo = I_REINICIAR; }
            if (e.nombre == "Power Off") { e.interna = INT_APAGAR; e.glifo = I_ENCENDIDO; }
        } else {
            dest = nullptr;
            auto it = consolaDe.find(co);
            if (it != consolaDe.end()) for (auto& c : consolas) if (c.id == it->second) dest = &c;
            if (!dest) dest = &categoria(otras, "o:" + co, utf8(co), utf8(co), I_REJILLA, colorDeNombre(co));
        }
        // Lo que va dentro de una consola es de esa consola, venga de un [ARCHIVE] o de una [ENTRY].
        if (dest->consola >= 0) { juntadas.push_back(dest->id); e.consola = dest->consola; e.glifo = dest->icono; e.corto = dest->corto; e.color = dest->color; }
        E.push_back(e);
        int idx = (int)E.size() - 1;
        if (co == "Terminal") terminal.push_back(idx); else dest->ents.push_back(idx);
    }
    for (int i : terminal) cSis.ents.push_back(i);

    auto porNombre = [&E](std::vector<int>& v) {
        std::stable_sort(v.begin(), v.end(), [&E](int l, int r) { return minus(E[l].visible) < minus(E[r].visible); });
    };
    porNombre(cJuegos.ents);
    porNombre(cApps.ents);

    // Consolas hechas de varios [ARCHIVE]: en orden, y un fichero que admiten dos de ellos sale una vez.
    for (auto& c : consolas) {
        if (std::find(juntadas.begin(), juntadas.end(), c.id) == juntadas.end()) continue;
        bool porTitulo = tituladas.count(c.id) > 0;
        std::stable_sort(c.ents.begin(), c.ents.end(), [&E, porTitulo](int l, int r) {
            if (porTitulo) { std::string a = minus(E[l].visible), b = minus(E[r].visible); if (a != b) return a < b; }
            return minus(E[l].nombre) < minus(E[r].nombre);
        });
        std::unordered_set<std::string> vistas;
        std::vector<int> unicas;
        for (int i : c.ents) if (E[i].ruta.empty() || vistas.insert(E[i].ruta).second) unicas.push_back(i);
        c.ents.swap(unicas);
    }

    // Consolas: una entrada por sistema con juegos. Abrirla lleva a la lista de ese sistema, que ya no sale
    // suelta entre las categorias.
    std::stable_sort(consolas.begin(), consolas.end(), [](const Categoria& l, const Categoria& r) { return l.consola < r.consola; });
    Categoria cCon;
    cCon.id = "consolas"; cCon.nombre = TR("Consolas"); cCon.corto = TR("Consolas"); cCon.icono = I_PORTATIL; cCon.color = rgb(0x7A4FD6);
    for (auto& c : consolas) {
        if (c.ents.empty()) continue;
        Entrada e;
        e.nombre = c.id; e.visible = c.nombre; e.desc = cuantosJuegos((int)c.ents.size()); e.catOrig = "Interfaz";
        e.interna = INT_CONSOLA; e.destino = c.id; e.consola = c.consola; e.color = c.color; e.glifo = c.icono; e.corto = c.corto;
        e.iconoResuelto = true;
        E.push_back(e);
        cCon.ents.push_back((int)E.size() - 1);
    }

    Categoria rec, fav;
    rec.id = "recientes"; rec.nombre = TR("Recientes"); rec.corto = TR("Recientes"); rec.icono = I_RELOJ; rec.color = rgb(0x3B6FD9);
    fav.id = "favoritos"; fav.nombre = TR("Favoritos"); fav.corto = TR("Favoritos"); fav.icono = I_ESTRELLA; fav.color = rgb(0xC98A1B);
    // Biblioteca: los ports y las apps por nombre y, detras, las consolas como carpetas. Los juegos de
    // emulador no se mezclan aqui: se ven dentro de su consola. En la cuenta total si entran; una ROM que
    // sale en dos consolas (misma ruta) cuenta una vez.
    int cuenta = 0;
    Categoria todo;
    todo.id = "todo"; todo.nombre = TR("Biblioteca"); todo.corto = TR("Todo"); todo.icono = I_TODOS; todo.color = rgb(0xE5484D);
    {
        std::vector<std::pair<std::string, int>> orden;
        for (auto* grupo : {&juegos, &otras, &apps})
            for (auto& c : *grupo)
                for (int i : c.ents) orden.emplace_back(minus(E[i].visible), i);
        std::unordered_set<std::string_view> rutas;
        rutas.reserve(E.size());
        cuenta = (int)orden.size();
        for (auto& c : consolas)
            for (int i : c.ents) cuenta += E[i].ruta.empty() || rutas.insert(E[i].ruta).second;
        std::stable_sort(orden.begin(), orden.end(), [](const auto& l, const auto& r) { return l.first < r.first; });
        todo.ents.reserve(orden.size() + cCon.ents.size());
        for (auto& o : orden) todo.ents.push_back(o.second);
        todo.ents.insert(todo.ents.end(), cCon.ents.begin(), cCon.ents.end());
    }
    C.push_back(rec);
    C.push_back(fav);
    C.push_back(todo);
    for (auto* grupo : {&juegos, &consolas, &otras, &apps, &sistema}) {
        if (grupo == &consolas && !cCon.ents.empty()) C.push_back(cCon);
        for (auto& c : *grupo)
            if (!c.ents.empty()) C.push_back(c);
    }

    ponerArte(E);
    lec.fallos = fallos;
    lec.total = cuenta;
    lec.firma = firma(vigilados);
    lec.ms = (int)(SDL_GetTicks() - t0);
    lec.indice.reserve(E.size());
    for (size_t i = 0; i < E.size(); ++i) lec.indice.emplace(E[i].clave(), (int)i);
    busca::construir(E, C, lec.nombres);
    for (auto& a : archivos) if (conIconos.count(a.nombre)) listarIconos(a);
}

// Huella barata del origen del catalogo: un stat por fichero o carpeta vigilados. Cambia si se anade,
// borra o renombra algo en ellas, o si aparece o desaparece una carpeta entera (tarjeta TF-2).
// Sin el numero de inodo: en FAT lo inventa el nucleo cada vez que vuelve a cargar la entrada, asi que
// cambiaria solo, con la memoria justa, y se releeria la tarjeta entera sin motivo.
static Uint64 firma(const std::vector<std::string>& vigilados) {
    Uint64 h = 1469598103934665603ull;
    auto mete = [&h](Uint64 v) { for (int i = 0; i < 8; ++i) { h ^= (v >> (i * 8)) & 0xFF; h *= 1099511628211ull; } };
    for (auto& r : vigilados) {
        struct stat st;
        if (stat(r.c_str(), &st) != 0) { mete(0xDEAD0000u + (Uint64)errno); continue; }
        mete((Uint64)st.st_dev); mete((Uint64)st.st_mtim.tv_sec); mete((Uint64)st.st_mtim.tv_nsec); mete((Uint64)st.st_size);
        if (S_ISDIR(st.st_mode)) mete((Uint64)st.st_nlink);
    }
    return h;
}

// ------------------------------------------------------ revisar la tarjeta ---
struct Orden { std::string motivo; bool forzar = false; int avisar = 0; };
static std::shared_ptr<const std::vector<std::string>> vigiladosEnUso = std::make_shared<std::vector<std::string>>();
static Uint64 firmaEnUso = 0;
static bool enMarcha = false, repetir = false;      // solo del hilo principal
static Orden despues;
static std::mutex mxLec;
static Lectura* terminada = nullptr;
static std::atomic<Uint32> leyendoDesde{0};

void pedir(const char* motivo, bool forzar, int avisar) {
    if (enMarcha) {       // la que esta en marcha pudo empezar antes de este cambio (otro idioma): se repite al acabar
        if (forzar) { repetir = true; despues = {motivo, true, std::max(avisar, despues.avisar)}; }
        return;
    }
    enMarcha = true;
    std::set<std::string> conIconos;
    for (auto& a : archivos) if (a.estadoIconos == Archivo::LISTOS) conIconos.insert(a.nombre);
    fondo::pedir(fondo::BIBLIOTECA, "leer la biblioteca",
                 [o = Orden{motivo, forzar, avisar}, conIconos = std::move(conIconos), vig = vigiladosEnUso, antes = firmaEnUso] {
        Lectura* l = new Lectura;
        l->motivo = o.motivo; l->avisar = o.avisar;
        l->cambio = firma(*vig) != antes;
        if (o.forzar || l->cambio) {
            leyendoDesde = SDL_GetTicks() | 1;
            leer(*l, conIconos);
            l->leida = true;
            leyendoDesde = 0;
        }
        std::lock_guard<std::mutex> g(mxLec);
        terminada = l;
    });
}

bool pedida() { return enMarcha; }
bool leyendo() { Uint32 d = leyendoDesde; return d && SDL_GetTicks() - d > 250; }

Lectura* recoger() {
    std::lock_guard<std::mutex> g(mxLec);
    Lectura* l = terminada;
    terminada = nullptr;
    return l;
}

// Si alguna lectura fallo y ya habia un catalogo bueno, se conserva el anterior.
Resultado poner(Lectura* l) {
    Resultado res;
    res.cambio = l->cambio; res.avisar = l->avisar; res.motivo = l->motivo;
    enMarcha = false;
    if (l->leida) {
        errores = l->fallos;
        res.bien = errores.empty();
        if (!res.bien && gen > 0) {
            fprintf(stderr, "BIBLIOTECA motivo=%s FALLO de lectura (%d), se conserva la lista anterior: %s\n",
                    l->motivo.c_str(), (int)errores.size(), errores[0].c_str());
        } else {
            res.puesta = true;
            E.swap(l->E);
            C.swap(l->C);
            archivos.swap(l->archivos);
            indice.swap(l->indice);
            busca::poner(l->nombres);
            vigiladosEnUso = std::make_shared<std::vector<std::string>>(std::move(l->vigilados));
            total = l->total;
            ++gen;
            completa = errores.empty();
            ultimaCargaMs = l->ms;
            firmaEnUso = l->firma;
            fprintf(stderr, "BIBLIOTECA motivo=%s gen=%u ms=%d %s\n", l->motivo.c_str(), gen, l->ms, resumen().c_str());
        }
    }
    fondo::pedir(fondo::BIBLIOTECA, "soltar la lista anterior", [l] { delete l; });      // miles de textos: tampoco es gratis
    if (repetir) { repetir = false; Orden o = despues; despues = Orden(); pedir(o.motivo.c_str(), o.forzar, o.avisar); }
    return res;
}

int totalJuegos() { return total; }

// "total=7012 juegos=29 c:Playstation=11 ... errores=0": lo que hay en cada categoria.
std::string resumen() {
    std::string s = "total=" + std::to_string(totalJuegos());
    for (size_t i = TODO + 1; i < C.size(); ++i) s += " " + C[i].id + "=" + std::to_string((int)C[i].ents.size() - C[i].recientes);
    s += " errores=" + std::to_string(errores.size());
    for (auto& e : errores) s += " [" + e + "]";
    return s;
}

// ---------------------------------------------------- portadas de las ROM ---
static bool deArchivo(const Entrada& e) { return e.archivo >= 0 && e.archivo < (int)archivos.size(); }
bool iconoBarato(const Entrada& e) { return e.iconoResuelto || !deArchivo(e) || archivos[e.archivo].estadoIconos == Archivo::LISTOS; }
bool iconoPendiente(const Entrada& e) { return !iconoBarato(e); }

static void listarIconos(Archivo& a) {
    // Ademas de las carpetas declaradas, la "icons" de cada carpeta de juegos (tambien las de la TF-2).
    std::vector<std::string> donde = a.iconDirs;
    for (auto d : a.dirs) {
        while (!d.empty() && d.back() == '/') d.pop_back();
        d += "/icons";
        bool ya = false;
        for (auto o : donde) { while (!o.empty() && o.back() == '/') o.pop_back(); ya |= o == d; }
        if (!ya) donde.push_back(d);
    }
    for (auto& dir : donde) {
        std::string real = sis::raiz(dir);
        for (auto& f : listar(real, true)) {
            std::string base, ext;
            partir(f, base, ext);
            if (ext == "png" || ext == "jpg" || ext == "jpeg") a.iconos.emplace(base, real + "/" + f);
        }
    }
    a.estadoIconos = Archivo::LISTOS;
}

struct IconosHechos { unsigned gen; int archivo; Archivo a; };
static std::vector<IconosHechos> iconosHechos;      // con mxLec

bool recogerIconos() {
    std::vector<IconosHechos> v;
    { std::lock_guard<std::mutex> g(mxLec); v.swap(iconosHechos); }
    bool hubo = false;
    for (auto& h : v) if (h.gen == gen) { archivos[h.archivo].iconos.swap(h.a.iconos); archivos[h.archivo].estadoIconos = Archivo::LISTOS; hubo = true; }
    return hubo;
}

// El icono de una ROM se busca la primera vez que hace falta, con un solo listado por carpeta. Ese listado va
// en segundo plano (una carpeta de 2700 portadas tarda): mientras llega, no hay icono y queda por resolver.
const std::string& iconoDe(Entrada& e) {
    if (e.iconoResuelto) return e.icono;
    if (!deArchivo(e)) { e.iconoResuelto = true; return e.icono; }
    Archivo& a = archivos[e.archivo];
    if (a.estadoIconos == Archivo::SIN_PEDIR) {
        a.estadoIconos = Archivo::PEDIDOS;
        Archivo copia;
        copia.dirs = a.dirs; copia.iconDirs = a.iconDirs;
        fondo::pedir(fondo::BIBLIOTECA, "listar portadas", [g = gen, i = e.archivo, copia = std::move(copia)]() mutable {
            listarIconos(copia);
            std::lock_guard<std::mutex> l(mxLec);
            iconosHechos.push_back({g, i, std::move(copia)});
        });
    }
    if (a.estadoIconos != Archivo::LISTOS) return e.icono;
    e.iconoResuelto = true;
    auto it = a.iconos.find(e.nombre);
    if (it != a.iconos.end()) e.icono = it->second;
    return e.icono;
}

// Imagenes propias, opcionales: ~/.local/share/interfaz/arte/<nombre del juego>/ con alta (104x138),
// cuadro (188x188), media (268x200), mini (128x96) y banner (458x204) en .jpg, e icono.png. Vienen ya
// al tamano en que se dibujan. El menu no trae ninguna; si faltan se usa el icono de siempre.
static std::string slug(const std::string& s) {
    std::string out;
    for (unsigned char c : s) {
        if (c < 0x80 && isalnum(c)) out += (char)tolower(c);
        else if (!out.empty() && out.back() != '-') out += '-';
    }
    while (!out.empty() && out.back() == '-') out.pop_back();
    return out;
}

static void ponerArte(std::vector<Entrada>& E) {
    std::string dir = sis::raiz("/home/player/.local/share/interfaz/arte");
    DIR* d = opendir(dir.c_str());       // sin apuntar fallos: es solo adorno y no debe tocar la biblioteca
    if (!d) return;
    std::unordered_map<std::string, bool> hay;
    while (dirent* e = readdir(d)) if (e->d_name[0] != '.') hay[e->d_name] = true;
    closedir(d);
    for (auto& e : E) {
        if (e.archivo >= 0 || e.interna != INT_NO) continue;
        std::string s = slug(e.nombre);
        if (hay.count(s)) e.arte = dir + "/" + s;
    }
}

std::string arteDe(const Entrada& e, float w, float h) {
    if (e.arte.empty()) return "";
    float r = w / h;
    return e.arte + (r < .88f ? "/alta.jpg" : r < 1.15f ? "/cuadro.jpg" : r > 1.8f ? "/banner.jpg" : w <= 156 ? "/mini.jpg" : "/media.jpg");
}
std::string arteBanner(const Entrada& e) { return e.arte.empty() ? "" : e.arte + "/banner.jpg"; }

// Donde los deja el Scraper de goodluckOS (media/videos, junto a las ROMs), o en una carpeta videos. Los de
// los juegos nativos, en ports/media/videos.
std::vector<std::string> videosDe(const Entrada& e) {
    if (e.interna != INT_NO) return {};
    if (e.archivo < 0) return {sis::raiz(kPorts + "videos/" + nombreFat(e.nombre) + ".mp4")};
    size_t p = e.ruta.rfind('/');
    if (p == std::string::npos) return {};
    std::string roms = sis::raiz(e.ruta.substr(0, p));
    return {roms + "/media/videos/" + e.nombre + ".mp4", roms + "/videos/" + e.nombre + ".mp4"};
}

// Orden que se pasa a appctl, armada igual que en Puppy.
std::string ordenDe(const Entrada& e) {
    if (e.archivo < 0) return e.cmd;
    std::string q = comillas(e.ruta);
    if (e.cmd.empty()) return q;
    std::string out = e.cmd;
    bool hubo = false;
    size_t pos = 0;
    while ((pos = out.find("%s", pos)) != std::string::npos) { out.replace(pos, 2, q); pos += q.size(); hubo = true; }
    if (!hubo) out += " " + q;
    return out;
}

int buscar(const std::string& clave) {
    auto it = indice.find(clave);
    return it == indice.end() ? -1 : it->second;
}

int buscarCategoria(const std::string& id) {
    for (size_t i = 0; i < C.size(); ++i) if (C[i].id == id) return (int)i;
    return -1;
}

}  // namespace cat
