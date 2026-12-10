// s90es-probe 2: sessione guidata di prove con l'S90 ES (docs/Test/01_Verifiche_con_lo_strumento.md).
//
// Un piano di prove con un codice per ciascuna (A1, C4, F2...). Il programma dice cosa fare sullo
// strumento, esegue la prova, registra cosa è successo e prosegue. Ogni prova si può saltare; se
// la sessione si interrompe si riprende dalla stessa cartella con --continua.
//
// Fasi:
//   A Collegamento         porte, identità, Device Number
//   B Lettura              edit buffer, Model ID 7F 00, una posizione per banco, copia di sicurezza
//   C Voce corrente        l'edit buffer segue la voce scelta sullo strumento? Program Change nei modi
//   D Dati di fabbrica     le voci preset rispettano gli intervalli del catalogo? AEG Sustain Time
//   E Pannello             cosa trasmette lo strumento dal pannello, Bulk Dump avviato dallo strumento
//   F Scritture            (facoltativa) Parameter Change e Store su una posizione di prova, con ripristino
//   G Applicazione         elenco di prove da fare nell'app, con le risposte registrate qui
//
// Le fasi A–E non scrivono niente nella memoria dello strumento. C3–C5 cambiano solo la selezione
// (Mode Change e Program Change), dopo una conferma. F scrive, dopo una conferma esplicita, e rimette
// tutto com'era.
//
// Risultati in "S90ES-prove-<data>-<ora>/":
//   riepilogo.md    tabella di tutte le prove con esito e sintesi
//   rapporto.md     tutto quello che è successo, prova per prova
//   risultati.json  gli stessi esiti in forma leggibile da un programma
//   traffico.log    ogni byte inviato e ricevuto, con il tempo
//   dati/*.syx      i dati ricevuti;  log_app/  i log dell'applicazione degli ultimi giorni
//   e uno zip della cartella da mandare.
//
// Uso:  s90es-probe                  sessione con lo strumento
//       s90es-probe --sim            prova generale con il simulatore
//       s90es-probe --continua DIR   riprende una sessione interrotta
#include "../src/libremidi_transport.hpp"
#include "s90es/params.hpp"
#include "s90es/simulator.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iomanip>
#include <iostream>
#include <map>
#include <mutex>
#include <set>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#endif

using namespace s90es;
using namespace s90es::midi;
namespace fs = std::filesystem;
namespace pr = s90es::params;
using Steady = std::chrono::steady_clock;

namespace {

constexpr const char* kVersion = "2.7";

// ---- Uscita, rapporto e registro ----

std::ofstream g_report, g_log;
fs::path g_dir;
const Steady::time_point g_t0 = Steady::now();

double now_ms() { return std::chrono::duration<double, std::milli>(Steady::now() - g_t0).count(); }

std::string hex(ByteView b, std::size_t max = 48) {
    std::ostringstream o;
    for (std::size_t i = 0; i < b.size() && i < max; ++i) o << (i ? " " : "") << std::hex << std::uppercase << std::setw(2) << std::setfill('0') << int(b[i]);
    if (b.size() > max) o << " … (" << std::dec << b.size() << " byte)";
    return o.str();
}

void out(const std::string& s) {
    std::cout << s << "\n";
    g_report << s << "\n";
    g_report.flush();
}
void say(const std::string& s) { std::cout << s << "\n"; }

// Registra ogni messaggio inviato e ricevuto.
class LoggingTransport : public Transport {
public:
    explicit LoggingTransport(Transport& t) : t_(t) {}
    std::vector<std::string> input_ports() override { return t_.input_ports(); }
    std::vector<std::string> output_ports() override { return t_.output_ports(); }
    Message open(const std::string& in, const std::string& out) override {
        log("OPEN", Bytes{}, "IN=" + in + "  OUT=" + out);
        return t_.open(in, out);
    }
    void close() override {
        log("CLOSE", Bytes{}, "porte chiuse");
        t_.close();
    }
    bool is_open() const override { return t_.is_open(); }
    Message send(ByteView m) override {
        log("OUT ", m);
        return t_.send(m);
    }
    std::vector<Bytes> receive() override {
        auto v = t_.receive();
        for (const auto& m : v) log("IN  ", m);
        return v;
    }
    void mark(const std::string& what) { log("----", Bytes{}, what); }

private:
    void log(const char* dir, ByteView m, const std::string& extra = {}) {
        std::lock_guard l(mu_);
        g_log << std::fixed << std::setprecision(1) << std::setw(10) << now_ms() << " ms  " << dir << "  " << (extra.empty() ? hex(m, 100000) : extra) << "\n";
        g_log.flush();
    }
    Transport& t_;
    std::mutex mu_;
};

// ---- Esiti ----

struct Result {
    std::string id, title, status, summary;  // status: ok, ko, info, saltata
};
std::vector<Result> g_results;
std::set<std::string> g_done;  // prove già fatte (ripresa)

std::string json_escape(const std::string& s) {
    std::string o;
    for (unsigned char c : s) {
        if (c == '"' || c == '\\') o += '\\', o += char(c);
        else if (c == '\n') o += "\\n";
        else if (c < 0x20) { char b[8]; std::snprintf(b, sizeof b, "\\u%04x", c); o += b; }
        else o += char(c);
    }
    return o;
}

const char* status_label(const std::string& s) {
    return s == "ok" ? "✅ OK" : s == "ko" ? "❌ KO" : s == "info" ? "ℹ️ informazione" : s == "parziale" ? "⚠️ parziale" : "— saltata";
}

void write_results() {
    std::ofstream j(g_dir / "risultati.json");
    j << "{\n  \"programma\": \"s90es-probe " << kVersion << "\",\n  \"prove\": [\n";
    for (std::size_t i = 0; i < g_results.size(); ++i) {
        const auto& r = g_results[i];
        j << "    {\"id\": \"" << r.id << "\", \"titolo\": \"" << json_escape(r.title) << "\", \"esito\": \"" << r.status
          << "\", \"sintesi\": \"" << json_escape(r.summary) << "\"}" << (i + 1 < g_results.size() ? "," : "") << "\n";
    }
    j << "  ]\n}\n";
    std::ofstream m(g_dir / "riepilogo.md");
    m << "# Riepilogo delle prove\n\n| Prova | Esito | Sintesi |\n| --- | --- | --- |\n";
    for (const auto& r : g_results) {
        std::string s = r.summary;
        std::replace(s.begin(), s.end(), '\n', ' ');
        std::replace(s.begin(), s.end(), '|', '/');
        m << "| " << r.id << " " << r.title << " | " << status_label(r.status) << " | " << s << " |\n";
    }
}

void record(const std::string& id, const std::string& title, const std::string& status, const std::string& summary) {
    g_results.erase(std::remove_if(g_results.begin(), g_results.end(), [&](const Result& r) { return r.id == id; }), g_results.end());
    g_results.push_back({id, title, status, summary});
    write_results();
    if (status != "saltata") g_done.insert(id);
    out(std::string("\n**Esito ") + id + ": " + status_label(status) + "** — " + summary);
}

// Ripresa: legge gli esiti già registrati nella cartella
void load_results() {
    std::ifstream j(g_dir / "risultati.json");
    std::string line;
    auto field = [](const std::string& l, const std::string& k) {
        auto p = l.find("\"" + k + "\": \"");
        if (p == std::string::npos) return std::string();
        p += k.size() + 5;
        std::string v;
        for (std::size_t i = p; i < l.size(); ++i) {
            if (l[i] == '\\' && i + 1 < l.size()) { v += l[++i] == 'n' ? '\n' : l[i]; continue; }
            if (l[i] == '"') break;
            v += l[i];
        }
        return v;
    };
    while (std::getline(j, line)) {
        auto id = field(line, "id");
        if (id.empty()) continue;
        Result r{id, field(line, "titolo"), field(line, "esito"), field(line, "sintesi")};
        if (r.status != "saltata") g_done.insert(id);
        g_results.push_back(r);
    }
}

// ---- Domande all'utente ----

std::string ask(const std::string& q) {
    std::cout << q << " " << std::flush;
    std::string a;
    if (!std::getline(std::cin, a)) std::exit(0);
    g_report << "> " << q << " **" << a << "**\n";
    return a;
}

void finish_session();

bool yes(const std::string& q, bool def = false) {
    auto a = ask(q + (def ? " [S/n]" : " [s/N]"));
    if (a.empty()) return def;
    return a[0] == 's' || a[0] == 'S' || a[0] == 'y' || a[0] == 'Y';
}

std::string trim(std::string s) {
    while (!s.empty() && (s.back() == ' ' || s.back() == '\t')) s.pop_back();
    std::size_t i = 0;
    while (i < s.size() && (s[i] == ' ' || s[i] == '\t')) ++i;
    return s.substr(i);
}
std::string lower(std::string s) {
    for (auto& c : s) c = char(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

void save_syx(const std::string& name, ByteView data) {
    std::error_code ec;
    fs::create_directories(g_dir / "dati", ec);
    std::ofstream f(g_dir / "dati" / (name + ".syx"), std::ios::binary);
    f.write(reinterpret_cast<const char*>(data.data()), std::streamsize(data.size()));
}

std::string slug(std::string s) {
    for (auto& c : s)
        if (!std::isalnum(static_cast<unsigned char>(c))) c = '_';
    return s;
}

// ---- Servizio MIDI in modo sincrono ----

struct Rig {
    Transport& t;
    Service svc;
    explicit Rig(Transport& tr) : t(tr), svc(tr) {}
    Clock clock() const { return Clock(now_ms()); }
    template <class F>
    bool wait(F done, int timeout_ms) {
        auto end = now_ms() + timeout_ms;
        while (now_ms() < end) {
            svc.poll(clock());
            if (done()) return true;
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
        return done();
    }
    void pause(int ms) { wait([] { return false; }, ms); }
};

struct ReadResult {
    std::optional<Patch> patch;
    Message error;
    double ms = 0;
};

ReadResult read_patch(Rig& r, PatchKind k, std::uint8_t bank, std::uint8_t number) {
    ReadResult res;
    bool done = false;
    double t = now_ms();
    auto e = r.svc.request_patch(k, bank, number, [&](std::optional<Patch> p, const Message& err) {
        res.patch = std::move(p);
        res.error = err;
        done = true;
    }, r.clock());
    if (!e.empty()) {
        res.error = e;
        return res;
    }
    r.wait([&] { return done; }, 15000);
    res.ms = now_ms() - t;
    return res;
}

const char* kind_name(PatchKind k) {
    switch (k) {
        case PatchKind::NormalVoice: return "Voice";
        case PatchKind::DrumKit: return "Drum Kit";
        case PatchKind::PlgVoice: return "Voice PLG";
        case PatchKind::Performance: return "Performance";
        case PatchKind::Multi: return "Multi";
        case PatchKind::Master: return "Master";
    }
    return "?";
}

// Plausibilità: parametri del catalogo con valori fuori dal loro intervallo. Un edit buffer vero
// ne ha zero o pochissimi; molti valori fuori intervallo indicano dati non inizializzati.
struct Plausibility {
    int checked = 0, outside = 0;
    std::vector<std::string> examples;
};
Plausibility plausibility(const Patch& p) {
    Plausibility r;
    for (const auto& prm : pr::all()) {
        if (prm.control == pr::Control::Reserved || pr::patch_kind(prm.area) != p.kind() || pr::effect_slot(prm)) continue;
        auto insts = prm.per_instance ? pr::instances(prm.area) : std::vector<int>{0};
        for (int i : insts) {
            if (!pr::offset(prm, i) || !pr::relevant(p, prm, i)) continue;  // guadagni EQ non usati: 0 sullo strumento
            ++r.checked;
            const int v = pr::get(p, prm, i);
            if (v < pr::minimum(prm) || v > pr::maximum(prm)) {
                ++r.outside;
                if (r.examples.size() < 6)
                    r.examples.push_back(std::string(prm.id) + " " + prm.name + (prm.per_instance ? "[" + std::to_string(i) + "]" : "") + " = " +
                                         std::to_string(v) + " (" + std::to_string(pr::minimum(prm)) + "…" + std::to_string(pr::maximum(prm)) + ")");
            }
        }
    }
    return r;
}
std::string plaus_text(const Plausibility& p) {
    std::ostringstream o;
    o << p.outside << " valori fuori intervallo su " << p.checked;
    if (!p.examples.empty()) {
        o << " (es. ";
        for (std::size_t i = 0; i < p.examples.size(); ++i) o << (i ? "; " : "") << p.examples[i];
        o << ")";
    }
    return o.str();
}

// Ascolto grezzo del trasporto su un thread, mentre l'utente agisce sullo strumento.
// Ascolta da subito: niente «Invio per cominciare» (le azioni fatte prima del terzo Invio andavano
// perse, prove dell'8/12/2026). Un solo Invio per finire; «r» ricomincia l'ascolto da capo.
std::vector<std::pair<double, Bytes>> capture(Transport& t, const std::string& instructions) {
    say("\n  " + instructions);
    t.receive();  // via quello che era arrivato prima delle istruzioni
    std::vector<std::pair<double, Bytes>> got;
    std::atomic<bool> run{true};
    std::mutex mu;
    std::thread th([&] {
        while (run) {
            for (auto& m : t.receive()) {
                std::lock_guard l(mu);
                got.emplace_back(now_ms(), std::move(m));
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
    });
    for (;;) {
        auto a = ask("  In ascolto: fai l'azione sullo strumento, poi Invio (r = ricomincia l'ascolto)…");
        if (a != "r" && a != "R") break;
        std::lock_guard l(mu);
        got.clear();
        say("  Ascolto ricominciato.");
    }
    run = false;
    th.join();
    for (auto& m : t.receive()) got.emplace_back(now_ms(), std::move(m));
    return got;
}

std::string describe(ByteView m) {
    if (m.empty()) return "";
    int st = m[0] & 0xF0, ch = (m[0] & 0x0F) + 1;
    std::ostringstream o;
    if (st == 0x90 && m.size() >= 3) o << (m[2] ? "Note On " : "Note Off ") << int(m[1]) << " vel " << int(m[2]) << " ch " << ch;
    else if (st == 0x80 && m.size() >= 3) o << "Note Off " << int(m[1]) << " ch " << ch;
    else if (st == 0xB0 && m.size() >= 3) o << "Control Change " << int(m[1]) << " = " << int(m[2]) << " ch " << ch;
    else if (st == 0xC0 && m.size() >= 2) o << "Program Change " << int(m[1]) << " ch " << ch;
    else if (st == 0xE0 && m.size() >= 3) o << "Pitch Bend " << (((m[2] << 7) | m[1]) - 8192) << " ch " << ch;
    else if (st == 0xD0 && m.size() >= 2) o << "Aftertouch " << int(m[1]) << " ch " << ch;
    else if (m[0] == 0xF0 && m.size() > 8 && m[1] == 0x43 && (m[2] & 0xF0) == 0x10)
        o << "Parameter Change " << hex(ByteView(m.data() + 5, 3)) << " = " << hex(ByteView(m.data() + 8, m.size() - 9));
    else if (m[0] == 0xF0 && m.size() > 8 && m[1] == 0x43 && (m[2] & 0xF0) == 0x00)
        o << "Bulk Dump " << hex(ByteView(m.data() + 7, 3)) << " (" << m.size() << " byte)";
    else o << hex(m);
    return o.str();
}

int report_capture(const std::string& title, const std::vector<std::pair<double, Bytes>>& got, std::size_t max_lines = 40) {
    out("**" + title + "**: " + std::to_string(got.size()) + " messaggi");
    std::size_t shown = 0;
    int repeat = 0;
    for (const auto& [t, m] : got) {
        if (shown >= max_lines) {
            ++repeat;
            continue;
        }
        out("    " + describe(m) + "    [" + hex(m, 24) + "]");
        ++shown;
    }
    if (repeat) out("    … altri " + std::to_string(repeat) + " messaggi (tutti in traffico.log)");
    if (got.empty()) out("    (nessun messaggio)");
    return int(got.size());
}

std::string stamp(const char* fmt = "%Y%m%d-%H%M%S") {
    std::time_t t = std::time(nullptr);
    char b[32];
    std::strftime(b, sizeof b, fmt, std::localtime(&t));
    return b;
}

// ---- Zip senza compressione (per mandare la cartella in un file solo) ----

std::uint32_t crc32(const std::string& data) {
    static std::array<std::uint32_t, 256> t = [] {
        std::array<std::uint32_t, 256> a{};
        for (std::uint32_t i = 0; i < 256; ++i) {
            std::uint32_t c = i;
            for (int k = 0; k < 8; ++k) c = c & 1 ? 0xEDB88320u ^ (c >> 1) : c >> 1;
            a[i] = c;
        }
        return a;
    }();
    std::uint32_t c = 0xFFFFFFFFu;
    for (unsigned char b : data) c = t[(c ^ b) & 0xFF] ^ (c >> 8);
    return c ^ 0xFFFFFFFFu;
}

bool write_zip(const fs::path& dir, const fs::path& zip) {
    std::ofstream z(zip, std::ios::binary);
    if (!z) return false;
    auto u16 = [&](std::string& s, std::uint16_t v) { s += char(v & 0xFF); s += char(v >> 8); };
    auto u32 = [&](std::string& s, std::uint32_t v) { for (int i = 0; i < 4; ++i) s += char((v >> (8 * i)) & 0xFF); };
    std::string central;
    std::uint32_t offset = 0;
    std::uint16_t count = 0;
    const std::string root = dir.filename().string();
    for (const auto& e : fs::recursive_directory_iterator(dir)) {
        if (!e.is_regular_file()) continue;
        std::ifstream f(e.path(), std::ios::binary);
        std::string data((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
        std::string name = root + "/" + fs::relative(e.path(), dir).generic_string();
        const std::uint32_t crc = crc32(data);
        std::string h;
        u32(h, 0x04034b50); u16(h, 20); u16(h, 0x0800); u16(h, 0); u16(h, 0); u16(h, 0x21);
        u32(h, crc); u32(h, std::uint32_t(data.size())); u32(h, std::uint32_t(data.size()));
        u16(h, std::uint16_t(name.size())); u16(h, 0);
        h += name;
        z.write(h.data(), std::streamsize(h.size()));
        z.write(data.data(), std::streamsize(data.size()));
        std::string c;
        u32(c, 0x02014b50); u16(c, 20); u16(c, 20); u16(c, 0x0800); u16(c, 0); u16(c, 0); u16(c, 0x21);
        u32(c, crc); u32(c, std::uint32_t(data.size())); u32(c, std::uint32_t(data.size()));
        u16(c, std::uint16_t(name.size())); u16(c, 0); u16(c, 0); u16(c, 0); u16(c, 0); u32(c, 0); u32(c, offset);
        c += name;
        central += c;
        offset += std::uint32_t(h.size() + data.size());
        ++count;
    }
    std::string end;
    u32(end, 0x06054b50); u16(end, 0); u16(end, 0); u16(end, count); u16(end, count);
    u32(end, std::uint32_t(central.size())); u32(end, offset); u16(end, 0);
    z.write(central.data(), std::streamsize(central.size()));
    z.write(end.data(), std::streamsize(end.size()));
    return bool(z);
}

// Log dell'applicazione (QStandardPaths::AppLocalDataLocation + "/logs")
fs::path app_log_dir() {
    const char* app = "S90ES Architect";
#ifdef _WIN32
    if (const char* p = std::getenv("LOCALAPPDATA")) return fs::path(p) / app / app / "logs";
#elif defined(__APPLE__)
    if (const char* h = std::getenv("HOME")) return fs::path(h) / "Library" / "Application Support" / app / app / "logs";
#else
    if (const char* x = std::getenv("XDG_DATA_HOME"); x && *x) return fs::path(x) / app / app / "logs";
    if (const char* h = std::getenv("HOME")) return fs::path(h) / ".local" / "share" / app / app / "logs";
#endif
    return {};
}

// ---- Stato della sessione ----

struct Session {
    bool sim = false;
    LoggingTransport* tr = nullptr;
    Rig* rig = nullptr;
    Settings set;
    std::string in_port, out_port;
    std::uint8_t device = 0;
    int channel = 0;  // BasicRcvCh - 1
    bool connected = false;
    bool selection_ok = false;  // consenso a Mode Change e Program Change
    std::optional<Patch> voice_edit;
};
Session S;

void reconnect() {
    S.rig->svc.configure(S.set, S.rig->clock());
    S.rig->wait([] { return S.rig->svc.state() == State::Online; }, 1500);
}

// Invii di selezione (non scrivono la memoria): Mode Change, Bank Select, Program Change
void mode_change(int mode) {
    const Bytes d{std::uint8_t(mode)};
    S.rig->svc.parameter_change({0x0A, 0x00, 0x01}, d);
    S.rig->pause(250);
}
void program_change(int msb, int lsb, int n) {
    const std::uint8_t st = std::uint8_t(0xB0 | S.channel), pc = std::uint8_t(0xC0 | S.channel);
    if (msb >= 0) {
        const Bytes a{st, 0x00, std::uint8_t(msb)}, b{st, 0x20, std::uint8_t(lsb)};
        S.rig->svc.send_short(a);
        S.rig->svc.send_short(b);
    }
    const Bytes c{pc, std::uint8_t(n)};
    S.rig->svc.send_short(c);
    S.rig->pause(400);
}

bool ask_selection_consent() {
    if (S.selection_ok) return true;
    say("\n  Questa prova manda Mode Change e Program Change: cambia la selezione sullo strumento,");
    say("  non scrive niente nella memoria. Se stai modificando una voce sullo strumento, salvala prima.");
    S.selection_ok = yes("  Posso cambiare la selezione sullo strumento?", true);
    return S.selection_ok;
}

// ---- Prove ----

struct Check {
    const char* id;
    char phase;
    const char* title;
    const char* why;  // cosa chiarisce
    int minutes;
    bool writes;
    std::function<void()> run;
};

// A1 Preparazione
void a1() {
    say("Sullo strumento, prima di cominciare:");
    say("  - collegalo con il cavo USB (presa USB TO HOST) oppure con un'interfaccia MIDI (servono entrambi i cavi);");
    say("  - [UTILITY] → [F5] MIDI → [SF4] OTHER → MIDI IN/OUT: USB o MIDI, secondo il collegamento;");
    say("  - [UTILITY] → [F5] MIDI → [SF1] CH: annota DeviceNo e BasicRcvCh;");
    say("  - chiudi S90ES Architect (su Windows una porta MIDI la usa un programma alla volta);");
    say("  - metti lo strumento in modo VOICE.");
    std::string conn = ask("Come è collegato? (u = USB, m = interfaccia MIDI, Invio = non lo dico)");
    std::string devno = ask("DeviceNo letto sullo strumento (1-16, 'all', Invio = non lo so):");
    std::string ch = ask("BasicRcvCh letto sullo strumento (1-16, Invio = 1):");
    std::string os = ask("Sistema operativo e versione (es. Windows 11, macOS 14, Ubuntu 24.04):");
    try { S.channel = std::clamp(std::stoi(ch), 1, 16) - 1; } catch (...) { S.channel = 0; }
    std::string s = std::string("collegamento ") + (conn == "u" ? "USB" : conn == "m" ? "interfaccia MIDI" : "non indicato") + ", DeviceNo " +
                    (devno.empty() ? "non indicato" : devno) + ", BasicRcvCh " + std::to_string(S.channel + 1) + ", sistema " + (os.empty() ? "non indicato" : os);
    record("A1", "Preparazione", "info", s);
}

// A2 Porte
void a2() {
    auto& tr = *S.tr;
    auto ins = tr.input_ports(), outs = tr.output_ports();
    out("Ingressi (" + std::to_string(ins.size()) + "):");
    for (std::size_t i = 0; i < ins.size(); ++i) out("  " + std::to_string(i + 1) + ". " + ins[i]);
    out("Uscite (" + std::to_string(outs.size()) + "):");
    for (std::size_t i = 0; i < outs.size(); ++i) out("  " + std::to_string(i + 1) + ". " + outs[i]);
    if (ins.empty() || outs.empty()) {
        record("A2", "Porte MIDI", "ko", "nessuna porta: controlla il cavo e il driver");
        return;
    }
    double id_ms = 0;
    auto try_pair = [&](const std::string& i, const std::string& o) -> bool {
        S.set.in = i;
        S.set.out = o;
        double t = now_ms();
        if (!S.rig->svc.configure(S.set, S.rig->clock()).empty()) return false;
        bool ok = S.rig->wait([] { return S.rig->svc.state() == State::Online; }, 1200);
        id_ms = now_ms() - t;
        return ok;
    };
    S.in_port.clear();
    say("Cerco l'S90 ES provando tutte le coppie di porte (Identity Request)…");
    for (const auto& o : outs) {
        for (const auto& i : ins) {
            say("  prova  IN=" + i + "  OUT=" + o);
            if (try_pair(i, o)) { S.in_port = i; S.out_port = o; break; }
            if (S.rig->svc.note().key == "midi.other_instrument") out("  risponde un altro strumento: " + english(S.rig->svc.note()));
        }
        if (!S.in_port.empty()) break;
    }
    if (S.in_port.empty()) {
        out("Ricerca automatica senza risultato: scegli le porte a mano.");
        auto pick = [](const std::vector<std::string>& v, const std::string& what) {
            for (;;) {
                auto a = ask("Numero della porta di " + what + ":");
                try {
                    auto n = std::stoul(a);
                    if (n >= 1 && n <= v.size()) return v[n - 1];
                } catch (...) {
                }
            }
        };
        S.in_port = pick(ins, "ingresso (dall'S90 ES)");
        S.out_port = pick(outs, "uscita (verso l'S90 ES)");
        if (!try_pair(S.in_port, S.out_port)) {
            record("A2", "Porte MIDI", "ko", "nessuna Identity Reply su IN=" + S.in_port + ", OUT=" + S.out_port + ": controlla cavi, MIDI IN/OUT in UTILITY, programmi che usano le porte");
            S.connected = yes("Continuo lo stesso? (le letture probabilmente falliranno)");
            return;
        }
    }
    S.connected = true;
    record("A2", "Porte MIDI", "ok", "IN = " + S.in_port + ", OUT = " + S.out_port + "; Identity Reply in " + std::to_string(int(id_ms)) + " ms");
}

// A3 Identità e latenza
void a3() {
    auto& tr = *S.tr;
    std::vector<double> times;
    std::vector<Bytes> replies;
    for (int k = 0; k < 10; ++k) {
        tr.receive();
        double t = now_ms();
        tr.send(make_identity_request());
        bool got = false;
        while (now_ms() - t < 1000 && !got) {
            for (auto& m : tr.receive())
                if (parse_identity_reply(m)) { times.push_back(now_ms() - t); replies.push_back(m); got = true; }
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
    }
    if (replies.empty()) {
        record("A3", "Identità e tempi", "ko", "0/10 risposte all'Identity Request");
        return;
    }
    auto id = *parse_identity_reply(replies[0]);
    out("- Identity Reply: `" + hex(replies[0]) + "`");
    double mn = 1e9, mx = 0, sum = 0;
    for (double t : times) { mn = std::min(mn, t); mx = std::max(mx, t); sum += t; }
    std::ostringstream o;
    o << times.size() << "/10 risposte; famiglia " << std::hex << std::uppercase << std::setw(4) << std::setfill('0') << id.family << ", modello "
      << std::setw(4) << id.member << ", versione " << hex(ByteView(id.version, 4)) << std::dec << std::fixed << std::setprecision(1) << "; tempo minimo "
      << mn << " ms, medio " << sum / double(times.size()) << " ms, massimo " << mx << " ms";
    record("A3", "Identità e tempi", times.size() == 10 ? "ok" : "parziale", o.str());
}

// A4 Device Number
void a4() {
    std::vector<int> answering;
    for (int n = 0; n < 16; ++n) {
        auto s2 = S.set;
        s2.device = std::uint8_t(n);
        s2.retries = 0;
        s2.timeout_ms = 700;
        S.rig->svc.configure(s2, S.rig->clock());
        S.rig->wait([] { return S.rig->svc.state() == State::Online; }, 1200);
        // PRE1 001: le posizioni di memoria rispondono in ogni modo, l'edit buffer solo nel suo (prove del 4/12/2026)
        auto r = read_patch(*S.rig, PatchKind::NormalVoice, 0x00, 0);
        say("  Device " + std::to_string(n + 1) + ": " + (r.patch ? "risponde" : "nessuna risposta"));
        if (r.patch) answering.push_back(n);
    }
    if (!answering.empty()) S.device = std::uint8_t(answering[0]);
    S.set.device = S.device;
    S.set.retries = 1;
    S.set.timeout_ms = 3000;
    reconnect();
    if (answering.empty()) {
        record("A4", "Device Number", "ko", "nessun Device Number riceve risposta alla Dump Request");
        return;
    }
    std::string list;
    for (int n : answering) list += (list.empty() ? "" : ", ") + std::to_string(n + 1);
    record("A4", "Device Number", "ok", "rispondono " + list + (answering.size() == 16 ? " (strumento su all)" : "") + "; uso " + std::to_string(S.device + 1));
}

// B1 Edit buffer di ogni tipo
void b1() {
    // Prove del 4/12/2026: con lo strumento in MASTER ha risposto solo l'edit buffer del master.
    // Ipotesi: l'S90 ES invia solo l'edit buffer del modo in cui si trova.
    auto mode = ask("  In che modo è ora lo strumento (VOICE, PERFORM, MULTI, MASTER)? Invio se non lo sai:");
    out("- Modo dello strumento durante la prova: " + (mode.empty() ? std::string("non indicato") : mode));
    out("| Tipo | Esito | Nome | Tempo | Plausibilità |");
    out("| --- | --- | --- | --- | --- |");
    int ok = 0, bad = 0;
    for (auto k : {PatchKind::NormalVoice, PatchKind::DrumKit, PatchKind::PlgVoice, PatchKind::Performance, PatchKind::Multi, PatchKind::Master}) {
        if (k == PatchKind::PlgVoice) {
            auto s2 = S.set;
            s2.retries = 0;
            s2.timeout_ms = 1500;
            S.rig->svc.configure(s2, S.rig->clock());
            S.rig->wait([] { return S.rig->svc.state() == State::Online; }, 1500);
        }
        auto r = read_patch(*S.rig, k, edit_buffer_bank(k), 0);
        if (k == PatchKind::PlgVoice) reconnect();
        std::string esito = r.patch ? "ok" : english(r.error);
        if (k == PatchKind::PlgVoice && !r.patch) esito += " (atteso)";
        std::string pl;
        if (r.patch) {
            auto p = plausibility(*r.patch);
            pl = plaus_text(p);
            if (p.outside > 3) ++bad;
            ++ok;
            save_syx(std::string("edit_") + slug(kind_name(k)), r.patch->to_messages(S.device));
            if (k == PatchKind::NormalVoice) S.voice_edit = r.patch;
        }
        out("| " + std::string(kind_name(k)) + " | " + esito + " | " + (r.patch ? r.patch->name() : "") + " | " + std::to_string(int(r.ms)) + " ms | " + pl + " |");
    }
    record("B1", "Edit buffer di ogni tipo", bad ? "parziale" : ok ? "info" : "ko",
           std::to_string(ok) + " letti su 6 in modo " + (mode.empty() ? std::string("?") : mode) + " (atteso: solo quello del modo)" +
               (bad ? "; " + std::to_string(bad) + " con molti valori fuori intervallo: vedi rapporto" : ""));
}

// B2 Model ID 7F 00
void b2() {
    out("| Model ID della richiesta | Risposte | Model ID delle risposte | Byte |");
    out("| --- | --- | --- | --- |");
    int answered00 = 0;
    for (std::uint8_t model : {std::uint8_t(0x01), std::uint8_t(0x00)}) {
        S.rig->t.receive();
        // PRE1 001, che risponde in ogni modo (l'edit buffer risponde solo nel suo)
        const Bytes req = {0xF0, 0x43, std::uint8_t(0x20 | S.device), 0x7F, model, 0x0E, 0x00, 0x00, 0xF7};
        S.rig->t.send(ByteView(req.data(), req.size()));
        std::vector<Bytes> got;
        const double end = now_ms() + 2500;
        while (now_ms() < end) {
            for (auto& m : S.rig->t.receive())
                if (!m.empty() && m[0] == 0xF0) got.push_back(std::move(m));
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
        std::string models;
        std::size_t bytes = 0;
        for (const auto& m : got) {
            bytes += m.size();
            if (m.size() > 4 && m[1] == 0x43) {
                char b[8];
                std::snprintf(b, sizeof b, "%02X %02X", m[3], m[4]);
                if (models.find(b) == std::string::npos) models += (models.empty() ? "" : ", ") + std::string(b);
            }
        }
        if (!model) answered00 = int(got.size());
        out(std::string("| 7F ") + (model ? "01" : "00") + " | " + std::to_string(got.size()) + " | " + models + " | " + std::to_string(bytes) + " |");
    }
    reconnect();
    record("B2", "Model ID 7F 00 (Motif ES)", "info", answered00 ? "lo strumento risponde anche a 7F 00 (" + std::to_string(answered00) + " messaggi)" : "nessuna risposta a 7F 00");
}

// B3 Una posizione per banco
void b3() {
    struct Pos { const char* name; PatchKind k; std::uint8_t bank, number; };
    const Pos pos[] = {{"PRE1 001", PatchKind::NormalVoice, 0x00, 0}, {"PRE4 128", PatchKind::NormalVoice, 0x03, 127},
                       {"GM 001", PatchKind::NormalVoice, 0x06, 0}, {"USER1 001", PatchKind::NormalVoice, 0x08, 0},
                       {"USER2 001", PatchKind::NormalVoice, 0x09, 0}, {"DR PRE 01", PatchKind::DrumKit, 0x20, 0},
                       {"DR USER 01", PatchKind::DrumKit, 0x28, 0}, {"Performance 001", PatchKind::Performance, 0x40, 0},
                       {"Multi 01", PatchKind::Multi, 0x41, 0}, {"Master 001", PatchKind::Master, 0x70, 0}};
    out("| Posizione | Esito | Nome | Tempo | Plausibilità |");
    out("| --- | --- | --- | --- | --- |");
    int ok = 0;
    for (const auto& p : pos) {
        auto r = read_patch(*S.rig, p.k, p.bank, p.number);
        out("| " + std::string(p.name) + " | " + (r.patch ? "ok" : english(r.error)) + " | " + (r.patch ? r.patch->name() : "") + " | " +
            std::to_string(int(r.ms)) + " ms | " + (r.patch ? plaus_text(plausibility(*r.patch)) : "") + " |");
        if (r.patch) { ++ok; save_syx("mem_" + slug(p.name), r.patch->to_messages(S.device)); }
    }
    record("B3", "Una posizione per banco", ok == 10 ? "ok" : ok ? "parziale" : "ko", std::to_string(ok) + "/10 letture riuscite");
}

// B4 Copia di sicurezza
// B5 Parameter Request (Data List 3-6-6): l'app lo usa per sapere se l'arpeggio è acceso
void b5() {
    say("\n  Metti lo strumento in modo VOICE su una voce normale. Premi ARPEGGIO sullo strumento quando te lo chiedo.");
    const std::pair<const char*, int> steps[] = {{"Arpeggio com'è ora", 0}, {"Ora premi ARPEGGIO sullo strumento (cambia stato), poi Invio", 1}};
    std::vector<int> got;
    for (const auto& [what, ask_first] : steps) {
        if (ask_first) ask(std::string("  ") + what);
        S.rig->t.receive();
        const Bytes req = {0xF0, 0x43, std::uint8_t(0x30 | S.device), 0x7F, 0x01, 0x40, 0x70, 0x16, 0xF7};
        S.rig->t.send(ByteView(req.data(), req.size()));
        int v = -1;
        const double end = now_ms() + 1500;
        while (now_ms() < end && v < 0) {
            for (auto& m : S.rig->t.receive())
                if (m.size() == 10 && m[0] == 0xF0 && m[1] == 0x43 && (m[2] & 0xF0) == 0x10 && m[5] == 0x40 && m[6] == 0x70 && m[7] == 0x16) v = m[8];
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
        got.push_back(v);
        out("- " + std::string(ask_first ? "Dopo ARPEGGIO" : "Prima") + ": " + (v < 0 ? std::string("nessuna risposta") : "Arp Switch = " + std::to_string(v)));
    }
    reconnect();
    const bool answers = got[0] >= 0 && got[1] >= 0;
    record("B5", "Parameter Request (Arp Switch)", answers ? (got[0] != got[1] ? "ok" : "parziale") : "ko",
           !answers ? "lo strumento non risponde al Parameter Request" : got[0] != got[1] ? "risponde e segue il tasto ARPEGGIO" : "risponde, ma il valore non è cambiato premendo ARPEGGIO");
}

void b4() {
    struct Bank { const char* name; PatchKind k; std::uint8_t bank; int count; };
    const Bank banks[] = {{"USER1", PatchKind::NormalVoice, 0x08, 128}, {"USER2", PatchKind::NormalVoice, 0x09, 128},
                          {"DR_USER", PatchKind::DrumKit, 0x28, 32}, {"PERFORMANCE", PatchKind::Performance, 0x40, 128},
                          {"MULTI", PatchKind::Multi, 0x41, 64}, {"MASTER", PatchKind::Master, 0x70, 128}};
    std::ostringstream sum;
    int missing = 0;
    for (const auto& b : banks) {
        Bytes all;
        int ok = 0;
        double t = now_ms();
        for (int n = 0; n < b.count; ++n) {
            auto r = read_patch(*S.rig, b.k, b.bank, std::uint8_t(n));
            if (r.patch) {
                ++ok;
                auto h = make_bulk_header(S.device, b.bank, std::uint8_t(n));
                auto m = r.patch->to_messages(S.device);
                auto f = make_bulk_footer(S.device, b.bank, std::uint8_t(n));
                all.insert(all.end(), h.begin(), h.end());
                all.insert(all.end(), m.begin(), m.end());
                all.insert(all.end(), f.begin(), f.end());
            }
            std::cout << "\r  " << b.name << ": " << (n + 1) << "/" << b.count << std::flush;
        }
        std::cout << "\n";
        missing += b.count - ok;
        save_syx(std::string("backup_") + b.name, all);
        out("- " + std::string(b.name) + ": " + std::to_string(ok) + "/" + std::to_string(b.count) + " in " + std::to_string(int((now_ms() - t) / 1000)) + " s");
        sum << b.name << " " << ok << "/" << b.count << "  ";
    }
    record("B4", "Copia di sicurezza della memoria utente", missing ? "parziale" : "ok", sum.str() + "(dati/backup_*.syx)");
}

// C1 L'edit buffer della voce segue la voce scelta sullo strumento?
bool same_name(const std::string& shown, const std::string& read) {
    auto a = lower(trim(shown)), b = lower(trim(read));
    return !a.empty() && !b.empty() && (a == b || a.find(b) != std::string::npos || b.find(a) != std::string::npos);
}

void c_follow(const char* id, const char* title, PatchKind k, const char* where, int rounds) {
    out("| Giro | Sul display | Nell'edit buffer | Coincide | Plausibilità |");
    out("| --- | --- | --- | --- | --- |");
    int match = 0, asked = 0;
    for (int i = 1; i <= rounds; ++i) {
        say(std::string("\n  ") + where + (i > 1 ? " Scegline un'altra, meglio di un altro banco." : ""));
        auto shown = ask("  Scrivi il nome che vedi sul display (Invio se non vuoi), poi premo per leggere:");
        auto r = read_patch(*S.rig, k, edit_buffer_bank(k), 0);
        std::string got = r.patch ? r.patch->name() : english(r.error);
        bool m = r.patch && same_name(shown, got);
        if (!shown.empty()) { ++asked; match += m; }
        out("| " + std::to_string(i) + " | " + shown + " | " + got + " | " + (shown.empty() ? "—" : m ? "sì" : "**no**") + " | " +
            (r.patch ? plaus_text(plausibility(*r.patch)) : "") + " |");
        if (r.patch) save_syx(std::string(id) + "_giro" + std::to_string(i), r.patch->to_messages(S.device));
    }
    record(id, title, !asked ? "info" : match == asked ? "ok" : match ? "parziale" : "ko",
           std::to_string(match) + "/" + std::to_string(asked) + " nomi coincidono tra display ed edit buffer");
}

void c1() { c_follow("C1", "L'edit buffer della voce segue la voce scelta (modo VOICE)", PatchKind::NormalVoice, "In modo VOICE scegli una voce normale (non un drum kit) sullo strumento.", 2); }
void c2() { c_follow("C2", "L'edit buffer del Drum Kit segue il kit scelto (modo VOICE)", PatchKind::DrumKit, "In modo VOICE scegli un drum kit (banco DR PRE o DR USER).", 2); }

// C3 In PERFORM: cosa contengono gli edit buffer
void c3() {
    say("\n  Passa a PERFORM e scegli una performance.");
    auto shown = ask("  Scrivi il nome della performance che vedi sul display (Invio se non vuoi):");
    auto rp = read_patch(*S.rig, PatchKind::Performance, edit_buffer_bank(PatchKind::Performance), 0);
    auto rv = read_patch(*S.rig, PatchKind::NormalVoice, edit_buffer_bank(PatchKind::NormalVoice), 0);
    out("- Edit buffer Performance: " + (rp.patch ? rp.patch->name() + " — " + plaus_text(plausibility(*rp.patch)) : english(rp.error)));
    out("- Edit buffer Voice (in modo PERFORM): " + (rv.patch ? rv.patch->name() + " — " + plaus_text(plausibility(*rv.patch)) : english(rv.error)));
    if (rv.patch && S.voice_edit) out(std::string("- Rispetto all'edit buffer Voice letto in B1: ") + (rv.patch->data() == S.voice_edit->data() ? "identico" : "diverso"));
    if (rp.patch) save_syx("C3_performance", rp.patch->to_messages(S.device));
    if (rv.patch) save_syx("C3_voice_in_perform", rv.patch->to_messages(S.device));
    const bool m = rp.patch && same_name(shown, rp.patch->name());
    record("C3", "Edit buffer in modo PERFORM", shown.empty() ? "info" : m ? "ok" : "ko",
           std::string("performance ") + (rp.patch ? "«" + rp.patch->name() + "»" : "non letta") + (shown.empty() ? "" : m ? " come sul display" : " diversa dal display («" + shown + "»)") +
               "; edit buffer voce «" + (rv.patch ? rv.patch->name() : "?") + "»");
    say("  Ora torna in modo VOICE.");
}

// C4 Program Change da computer in modo VOICE: l'edit buffer diventa la voce della memoria?
void c4() {
    if (!ask_selection_consent()) { record("C4", "Program Change in modo VOICE", "saltata", "selezione non consentita"); return; }
    struct T { const char* name; int msb, lsb; std::uint8_t bank; int n; PatchKind k; };
    const T ts[] = {{"PRE1 001", 63, 0, 0x00, 0, PatchKind::NormalVoice}, {"PRE1 006", 63, 0, 0x00, 5, PatchKind::NormalVoice},
                    {"PRE3 010", 63, 2, 0x02, 9, PatchKind::NormalVoice}, {"USER1 001", 63, 8, 0x08, 0, PatchKind::NormalVoice},
                    {"GM 001", 0, 0, 0x06, 0, PatchKind::NormalVoice}, {"DR PRE 01", 63, 32, 0x20, 0, PatchKind::DrumKit}};
    out("| Selezione | Memoria | Edit buffer dopo il Program Change | Uguali |");
    out("| --- | --- | --- | --- |");
    int ok = 0, n = 0;
    mode_change(0);
    for (const auto& t : ts) {
        auto mem = read_patch(*S.rig, t.k, t.bank, std::uint8_t(t.n));
        S.tr->mark(std::string("Program Change ") + t.name);
        program_change(t.msb, t.lsb, t.n);
        auto ed = read_patch(*S.rig, t.k, edit_buffer_bank(t.k), 0);
        bool same = mem.patch && ed.patch && mem.patch->data() == ed.patch->data();
        ++n;
        ok += same;
        out("| " + std::string(t.name) + " | " + (mem.patch ? mem.patch->name() : english(mem.error)) + " | " + (ed.patch ? ed.patch->name() : english(ed.error)) +
            " | " + (same ? "sì" : "**no**") + " |");
    }
    auto shown = ask("  Cosa mostra ora il display (dovrebbe essere DR PRE 01)? Invio se coincide:");
    record("C4", "Program Change in modo VOICE (dal computer)", ok == n ? "ok" : ok ? "parziale" : "ko",
           std::to_string(ok) + "/" + std::to_string(n) + " edit buffer uguali alla memoria dopo Bank Select e Program Change" + (shown.empty() ? "" : "; display: " + shown));
}

// C5 Program Change in PERFORM, MULTI e MASTER
void c5() {
    // Prove del 4/12/2026: in PERFORM il Program Change basta. In MULTI e MASTER no: il Multi si sceglie con
    // Bank Select 63/65 + Program Change (Owner's Manual), il Master con il Parameter Change 0A 00 00 (Data List).
    if (!ask_selection_consent()) { record("C5", "Scelta del programma in PERFORM, MULTI e MASTER", "saltata", "selezione non consentita"); return; }
    struct T { const char* mode; int code; PatchKind k; std::uint8_t mem; const char* how; };
    const T ts[] = {{"PERFORM", 1, PatchKind::Performance, 0x40, "63/64 + Program Change"},
                    {"MULTI", 3, PatchKind::Multi, 0x41, "63/65 + Program Change"},
                    {"MASTER", 4, PatchKind::Master, 0x70, "Master Number Select 0A 00 00"}};
    out("| Modo | Programma | Messaggio | Edit buffer = memoria | Display |");
    out("| --- | --- | --- | --- | --- |");
    int ok = 0;
    std::string details;
    for (const auto& t : ts) {
        auto mem = read_patch(*S.rig, t.k, t.mem, 2);
        S.tr->mark(std::string("Mode Change ") + t.mode);
        mode_change(t.code);
        if (t.k == PatchKind::Master) {
            S.rig->svc.parameter_change({0x0A, 0x00, 0x00}, Bytes{2});
            S.rig->pause(400);
        } else {
            program_change(63, t.k == PatchKind::Multi ? 65 : 64, 2);
        }
        auto e = read_patch(*S.rig, t.k, edit_buffer_bank(t.k), 0);
        const bool same = mem.patch && e.patch && mem.patch->data() == e.patch->data();
        auto shown = ask(std::string("  Sul display, in ") + t.mode + ", che programma c'è (numero e nome)? Invio per saltare:");
        ok += same;
        out("| " + std::string(t.mode) + " | 003 " + (mem.patch ? mem.patch->name() : english(mem.error)) + " | " + t.how + " | " + (same ? "sì" : "**no**") + " | " + shown + " |");
        details += std::string(t.mode) + (same ? " sì" : " no") + "; ";
    }
    mode_change(0);
    record("C5", "Scelta del programma in PERFORM, MULTI e MASTER", ok == 3 ? "ok" : ok ? "parziale" : "ko", details + "lo strumento torna in VOICE");
}

// D1 Valori di fabbrica: intervalli del catalogo e AEG Sustain Time
void d1() {
    struct Bank { const char* name; PatchKind k; std::uint8_t bank; int count; };
    const Bank banks[] = {{"PRE1", PatchKind::NormalVoice, 0x00, 128}, {"PRE2", PatchKind::NormalVoice, 0x01, 32}, {"DR PRE", PatchKind::DrumKit, 0x20, 16}};
    std::map<std::string, std::pair<int, std::set<int>>> outside;  // parametro -> (volte, valori)
    std::map<int, int> sustain;                                     // AEG Sustain Time (41xx3E) degli Element accesi
    int read = 0, total = 0;
    const auto* sus = pr::find("41xx3E");
    const auto* esw = pr::find("41xx00");
    for (const auto& b : banks) {
        Bytes all;
        for (int n = 0; n < b.count; ++n) {
            ++total;
            auto r = read_patch(*S.rig, b.k, b.bank, std::uint8_t(n));
            std::cout << "\r  " << b.name << ": " << (n + 1) << "/" << b.count << std::flush;
            if (!r.patch) continue;
            ++read;
            auto m = r.patch->to_messages(S.device);
            all.insert(all.end(), m.begin(), m.end());
            for (const auto& prm : pr::all()) {
                if (prm.control == pr::Control::Reserved || pr::patch_kind(prm.area) != b.k || pr::effect_slot(prm)) continue;
                auto insts = prm.per_instance ? pr::instances(prm.area) : std::vector<int>{0};
                for (int i : insts) {
                    if (!pr::offset(prm, i) || !pr::relevant(*r.patch, prm, i)) continue;
                    int v = pr::get(*r.patch, prm, i);
                    if (v < pr::minimum(prm) || v > pr::maximum(prm)) {
                        auto& o = outside[std::string(prm.id) + " " + prm.name];
                        ++o.first;
                        o.second.insert(v);
                    }
                }
            }
            if (b.k == PatchKind::NormalVoice && sus && esw)
                for (int e = 0; e < 4; ++e)
                    if (pr::get(*r.patch, *esw, e)) ++sustain[pr::get(*r.patch, *sus, e)];
        }
        std::cout << "\n";
        save_syx(std::string("fabbrica_") + slug(b.name), all);
    }
    out("- Letti " + std::to_string(read) + "/" + std::to_string(total) + " programmi (dati/fabbrica_*.syx)");
    out("\n**Parametri con valori fuori dall'intervallo del catalogo**");
    if (outside.empty()) out("    nessuno");
    for (const auto& [k, v] : outside) {
        std::string vals;
        int c = 0;
        for (int x : v.second) { if (c++ < 8) vals += (vals.empty() ? "" : ", ") + std::to_string(x); }
        out("    " + k + ": " + std::to_string(v.first) + " volte, valori " + vals);
    }
    out("\n**AEG Sustain Time (41xx3E) negli Element accesi delle voci preset**");
    std::string hist;
    for (const auto& [v, c] : sustain) hist += (hist.empty() ? "" : ", ") + std::to_string(v) + "×" + std::to_string(c);
    out("    " + (hist.empty() ? std::string("nessun dato") : hist));
    record("D1", "Valori di fabbrica e intervalli del catalogo", read ? "info" : "ko",
           std::to_string(read) + " programmi letti; " + std::to_string(outside.size()) + " parametri con valori fuori intervallo; AEG Sustain Time: " + hist);
}

// E1 Messaggi dal pannello
void e1() {
    struct Action { const char* title; const char* todo; };
    const Action actions[] = {
        {"Tastiera", "Suona qualche nota, piano e forte."},
        {"Pitch bend e modulation", "Muovi la rotella del pitch bend e poi quella della modulation."},
        {"Cambio di programma", "In modo VOICE cambia voce con i tasti Bank, Group e Number, e con il data dial."},
        {"Cambio di modo", "Passa da VOICE a PERFORM, poi MULTI, MASTER e torna a VOICE."},
        {"Control slider PAN/SEND", "Accendi la Control function PAN/SEND e muovi i quattro slider."},
        {"Control slider TONE", "Accendi TONE e muovi i quattro slider."},
        {"Control slider ASSIGN", "Accendi ASSIGN (premi di nuovo PAN/SEND) e muovi i quattro slider."},
        {"Control slider ARP FX e MEF", "Accendi ARP FX, muovi gli slider; poi MEF (premi di nuovo ARP FX) e muovi gli slider."},
        {"Control slider EQ e VOLUME", "Accendi EQ e muovi gli slider; poi VOLUME e muovi gli slider."},
        {"ARPEGGIO", "Premi ARPEGGIO per accenderlo e suona una nota; poi spegnilo."},
        {"EFFECT BYPASS", "Premi EFFECT BYPASS due volte."},
        {"MUTE e SOLO", "In PERFORM, premi MUTE e poi un tasto Number; ripeti per toglierlo."},
        {"Modifica di un parametro", "In modo VOICE premi EDIT e cambia un parametro qualsiasi (per esempio il Cutoff) con il data dial."},
        {"Pedali e altri controlli", "Se ci sono pedali (sustain, foot controller), usali. Altrimenti premi s."},
    };
    std::string sum;
    for (const auto& a : actions) {
        auto r = ask(std::string("\n▶ Ascolto: ") + a.title + " — " + a.todo + "\n  [Invio] comincio ad ascoltare · s salta:");
        if (r == "s" || r == "S") continue;
        auto got = capture(*S.tr, "Ascolto: " + std::string(a.title));
        int n = report_capture(a.title, got);
        sum += std::string(a.title) + " " + std::to_string(n) + "; ";
    }
    record("E1", "Messaggi dal pannello", "info", sum.empty() ? "nessuna azione" : sum);
}

// E2 Bulk Dump avviato dallo strumento
// Blocchi dell'ultimo Bulk Dump completo (da Bulk Header a Bulk Footer): se il Bulk parte due volte, o
// prima arrivano Program Change e altri messaggi, si tiene solo l'ultimo (prove del 4/12/2026)
Bytes last_dump(const std::vector<std::pair<double, Bytes>>& got) {
    Bytes cur, last;
    bool open = false;
    for (const auto& [t, m] : got) {
        auto d = parse_bulk_dump(m);
        if (!d) continue;
        if (d->addr.hi == 0x0E) { cur.clear(); open = true; continue; }
        if (d->addr.hi == 0x0F) { if (open) last = cur; open = false; continue; }
        if (open) cur.insert(cur.end(), m.begin(), m.end());
    }
    return last.empty() ? cur : last;
}

void e2() {
    S.rig->svc.disconnect();
    S.tr->open(S.in_port, S.out_port);
    auto got = capture(*S.tr, "In modo VOICE, sulla stessa voce: [JOB] → BULK (Bulk Dump) → esegui. Aspetta la fine dell'invio.");
    Bytes stream;
    for (const auto& [t, m] : got) stream.insert(stream.end(), m.begin(), m.end());
    save_syx("bulk_dallo_strumento", stream);
    std::string status = "ko", summary = "nessun messaggio ricevuto";
    if (!got.empty()) {
        try {
            const Bytes body = last_dump(got);
            auto p = Patch::from_messages(PatchKind::NormalVoice, body);
            auto ed = read_patch(*S.rig, PatchKind::NormalVoice, 0x0F, 0);
            summary = std::to_string(got.size()) + " messaggi; voce «" + p.name() + "»";
            status = "ok";
            (void)ed;
        } catch (const FormatError& e) {
            summary = std::to_string(got.size()) + " messaggi, non si leggono come una voce: " + e.what();
            status = "parziale";
        }
    }
    reconnect();
    // Confronto con l'edit buffer subito dopo
    if (status == "ok") {
        auto ed = read_patch(*S.rig, PatchKind::NormalVoice, 0x0F, 0);
        if (ed.patch) {
            try {
                auto p = Patch::from_messages(PatchKind::NormalVoice, last_dump(got));
                summary += p.data() == ed.patch->data() ? ", identica all'edit buffer" : ", **diversa** dall'edit buffer («" + ed.patch->name() + "»)";
            } catch (...) {
            }
        }
    }
    record("E2", "Bulk Dump avviato dallo strumento", status, summary);
}

// F1 Parameter Change sull'edit buffer, con rilettura e ripristino
// Stesse impostazioni: parametri del catalogo che contano (niente riservati, guadagni EQ non usati,
// parametri degli effetti che il tipo non usa)
bool same_settings(const Patch& a, const Patch& b, std::string* first_diff) {
    if (a.kind() != b.kind()) return false;
    for (const auto& prm : pr::all()) {
        if (prm.control == pr::Control::Reserved || pr::patch_kind(prm.area) != a.kind()) continue;
        if (const auto slot = pr::effect_slot(prm)) {
            if (!pr::effect_param(pr::get(a, *slot->type, 0), slot->index, slot->insertion)) continue;
        }
        auto insts = prm.per_instance ? pr::instances(prm.area) : std::vector<int>{0};
        for (int i : insts) {
            if (!pr::offset(prm, i) || !pr::relevant(a, prm, i) || !pr::relevant(b, prm, i)) continue;
            if (pr::get(a, prm, i) != pr::get(b, prm, i)) {
                if (first_diff) *first_diff = std::string(prm.id) + " " + prm.name + "[" + std::to_string(i) + "] " +
                                              std::to_string(pr::get(b, prm, i)) + " → " + std::to_string(pr::get(a, prm, i));
                return false;
            }
        }
    }
    return true;
}

void f1() {
    say("\n  Questa prova SCRIVE nell'edit buffer (non nella memoria): cambia un parametro, lo rilegge e");
    say("  rimette l'edit buffer com'era. Abbassa il volume.");
    if (!yes("  Procedo?")) { record("F1", "Parameter Change sull'edit buffer", "saltata", "non consentita"); return; }
    struct T { const char* id; int mode; };
    const T ts[] = {{"400001", 0}, {"41xx3E", 0}, {"41xx0C", 0}, {"460004", 0}, {"47xx0E", 0}, {"37xx10", 3}, {"360034", 3}};
    out("| Parametro | Prima | Scritto | Riletto | Esito | Ripristino |");
    out("| --- | --- | --- | --- | --- | --- |");
    int ok = 0, n = 0, restored = 0;
    for (const auto& t : ts) {
        const auto* p = pr::find(t.id);
        if (!p) continue;
        auto k = pr::patch_kind(p->area);
        if (!k) continue;
        mode_change(t.mode);
        if (*k == PatchKind::DrumKit) {
            say("  Per i parametri del Drum Kit scegli un drum kit sullo strumento (modo VOICE).");
            ask("  Invio quando è scelto:");
        }
        auto before = read_patch(*S.rig, *k, edit_buffer_bank(*k), 0);
        if (!before.patch) { out("| " + std::string(t.id) + " | " + english(before.error) + " | | | | |"); continue; }
        const int old = pr::get(*before.patch, *p, 0);
        const int nv = old < pr::maximum(*p) ? old + 1 : old - 1;
        S.tr->mark(std::string("Parameter Change ") + t.id);
        S.rig->svc.parameter_change(pr::address(*p, 0), pr::encode(*p, nv));
        S.rig->pause(300);
        auto after = read_patch(*S.rig, *k, edit_buffer_bank(*k), 0);
        const int got = after.patch ? pr::get(*after.patch, *p, 0) : -1;
        // Ripristino: tutto l'edit buffer com'era
        bool sent = false;
        auto e = S.rig->svc.send_edit_buffer(*before.patch, [&](const Message&) { sent = true; }, S.rig->clock());
        if (e.empty()) S.rig->wait([&] { return sent; }, 8000);
        S.rig->pause(300);
        auto check = read_patch(*S.rig, *k, edit_buffer_bank(*k), 0);
        // Confronto dei parametri che contano: ricevendo la patch lo strumento azzera i byte che il tipo
        // di EQ o di effetto non usa (prove del 4/12/2026), quindi i dati non tornano identici byte per byte
        std::string diff;
        const bool back = check.patch && same_settings(*check.patch, *before.patch, &diff);
        if (check.patch && !back) out("  - Ripristino di " + std::string(t.id) + ": differisce " + diff);
        ++n;
        ok += got == nv;
        restored += back;
        out("| " + std::string(t.id) + " " + p->name + " | " + std::to_string(old) + " | " + std::to_string(nv) + " | " + std::to_string(got) + " | " +
            (got == nv ? "ok" : "**diverso**") + " | " + (back ? "ok" : "**no**") + " |");
    }
    mode_change(0);
    record("F1", "Parameter Change sull'edit buffer", ok == n && restored == n ? "ok" : "parziale",
           std::to_string(ok) + "/" + std::to_string(n) + " riletti con il valore scritto; " + std::to_string(restored) + "/" + std::to_string(n) + " edit buffer ripristinati");
}

// F2 Store su una posizione di prova, con ripristino
void f2() {
    say("\n  Questa prova SCRIVE nella memoria utente, in una sola posizione di prova, e poi la rimette com'era.");
    auto slot = ask("  Posizione di prova di USER2 (1-128, Invio = 128):");
    int n = 127;
    try { if (!slot.empty()) n = std::clamp(std::stoi(slot), 1, 128) - 1; } catch (...) {}
    if (!yes("  Scrivo in USER2 " + std::to_string(n + 1) + " e poi la ripristino?")) { record("F2", "Store su una posizione di prova", "saltata", "non consentita"); return; }
    auto orig = read_patch(*S.rig, PatchKind::NormalVoice, 0x09, std::uint8_t(n));
    if (!orig.patch) { record("F2", "Store su una posizione di prova", "ko", "lettura della posizione non riuscita: " + english(orig.error)); return; }
    save_syx("F2_originale_USER2_" + std::to_string(n + 1), orig.patch->to_messages(S.device));
    // La prova scrive la posizione stessa con un altro nome. Prima leggeva l'edit buffer della voce:
    // con un Drum Kit selezionato non risponde, la lettura scadeva, il collegamento diventava
    // «instabile» e lo Store veniva rifiutato (prove dell'8/12/2026).
    Patch test = *orig.patch;
    test.set_name("PROBE TEST");
    auto store = [&](const Patch& p) {
        bool done = false;
        Message err;
        auto e = S.rig->svc.store(p, 0x09, std::uint8_t(n), false, [&](const Message& m) { err = m; done = true; }, S.rig->clock());
        if (!e.empty()) return e;
        S.rig->wait([&] { return done; }, 20000);
        return done ? err : Message{"midi.timeout", {}};
    };
    S.tr->mark("Store di prova");
    auto e1 = store(test);
    S.tr->mark("Ripristino");
    auto e2 = store(*orig.patch);
    auto check = read_patch(*S.rig, PatchKind::NormalVoice, 0x09, std::uint8_t(n));
    const bool back = check.patch && check.patch->data() == orig.patch->data();
    record("F2", "Store su una posizione di prova", e1.empty() && back ? "ok" : "ko",
           std::string("scrittura e verifica: ") + (e1.empty() ? "ok" : english(e1)) + "; ripristino: " + (e2.empty() ? "ok" : english(e2)) + (back ? ", posizione identica all'originale" : ", **posizione diversa dall'originale**: c'è il file in dati/"));
}

// ---- H Impostazioni dello strumento (area System, [UTILITY]) ----
// Data List: blocchi System 00 00 00 (60 byte), Master EQ 00 20 00 (20), Master Effect 00 21 00 (35),
// slider del Master Effect 00 22 00 (32). «I dati System si trasmettono e si ricevono in ogni modo».
// La Dump Request di un blocco System non ha Bulk Header: si chiede l'indirizzo del blocco (da verificare).
struct SysBlock { const char* name; std::uint8_t mid; int size; };
const SysBlock kSysBlocks[] = {{"System", 0x00, 60}, {"Master EQ", 0x20, 20}, {"Master Effect", 0x21, 35}, {"Slider del Master Effect", 0x22, 32}};

std::optional<Bytes> request_system_block(std::uint8_t mid, Bytes* raw = nullptr) {
    S.rig->t.receive();
    const Bytes req = {0xF0, 0x43, std::uint8_t(0x20 | S.device), 0x7F, 0x01, 0x00, mid, 0x00, 0xF7};
    S.rig->t.send(ByteView(req.data(), req.size()));
    const double end = now_ms() + 1500;
    while (now_ms() < end) {
        for (auto& m : S.rig->t.receive()) {
            auto d = parse_bulk_dump(ByteView(m.data(), m.size()));
            if (d && d->addr.hi == 0x00 && d->addr.mid == mid) { if (raw) *raw = m; return d->data; }
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    return std::nullopt;
}

int request_system_param(std::uint8_t lo) {
    S.rig->t.receive();
    const Bytes req = {0xF0, 0x43, std::uint8_t(0x30 | S.device), 0x7F, 0x01, 0x00, 0x00, lo, 0xF7};
    S.rig->t.send(ByteView(req.data(), req.size()));
    const double end = now_ms() + 1500;
    while (now_ms() < end) {
        for (auto& m : S.rig->t.receive())
            if (m.size() >= 10 && m[0] == 0xF0 && m[1] == 0x43 && (m[2] & 0xF0) == 0x10 && m[5] == 0x00 && m[6] == 0x00 && m[7] == lo) return m[8];
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    return -1;
}

// Valore di un parametro System nel blocco 00 00 00 letto
int system_value(const Bytes& block, const pr::Param& p) {
    int v = 0;
    for (int i = 0; i < p.size; ++i) {
        const std::size_t at = std::size_t(p.lo) + std::size_t(i);
        if (at >= block.size()) return -1;
        v = p.size == 4 ? (v << 4) | (block[at] & 0x0F) : (v << 7) | block[at];
    }
    return v;
}

void h1() {
    say("\n  Sola lettura, in qualunque modo: leggo le impostazioni di [UTILITY] dallo strumento.");
    std::ostringstream sum;
    std::optional<Bytes> sys;
    Bytes all;
    for (const auto& b : kSysBlocks) {
        Bytes raw;
        auto d = request_system_block(b.mid, &raw);
        if (d) all.insert(all.end(), raw.begin(), raw.end());
        if (b.mid == 0x00) sys = d;
        out(std::string("- ") + b.name + " (00 " + hex(ByteView(&b.mid, 1)) + " 00): " +
            (d ? std::to_string(d->size()) + " byte" + (int(d->size()) == b.size ? "" : " (attesi " + std::to_string(b.size) + ")") : std::string("nessuna risposta")));
        sum << b.name << " " << (d ? "sì" : "no") << "; ";
    }
    if (!all.empty()) save_syx("system", ByteView(all.data(), all.size()));
    if (sys) {
        out("\n| Parametro | Indirizzo | Valore |\n| --- | --- | --- |");
        for (const auto& p : pr::all()) {
            if (p.area != pr::Area::System || p.hi != 0 || p.mid != 0) continue;
            const int v = system_value(*sys, p);
            out(std::string("| ") + p.name + " | " + p.id + " | " + (v < 0 ? std::string("—") : pr::display(p, v) + " (" + std::to_string(v) + ")") + " |");
        }
        auto shown = ask("\n  Sullo strumento: [UTILITY] → [F1] GENERAL. Coincidono Master Tune, Note Shift e Velocity Curve con quelli sopra? (s/n, Invio = non controllo):");
        if (!shown.empty()) out("- Confronto con il display: " + std::string(shown == "s" || shown == "S" ? "coincide" : "**diverso**"));
    }
    const int pv = request_system_param(0x00), pl = request_system_param(0x09);
    out("- Parameter Request di Master Volume (00 00 00): " + (pv < 0 ? std::string("nessuna risposta") : std::to_string(pv)));
    out("- Parameter Request di Local Control (00 00 09): " + (pl < 0 ? std::string("nessuna risposta") : std::to_string(pl)));
    sum << "Parameter Request " << (pv >= 0 || pl >= 0 ? "sì" : "no");
    reconnect();
    record("H1", "Lettura delle impostazioni (System)", sys ? "ok" : "ko", sum.str());
}

// H2: una modifica innocua (Keyboard Fixed Velocity, conta solo con la curva «fixed»), riletta e rimessa com'era
void h2() {
    const auto* p = pr::find("000013");
    if (!p) { record("H2", "Modifica di un'impostazione", "ko", "parametro 000013 non nel catalogo"); return; }
    auto sys = request_system_block(0x00);
    if (!sys) { reconnect(); record("H2", "Modifica di un'impostazione", "saltata", "la lettura del blocco System non risponde (H1): senza il valore di partenza non scrivo"); return; }
    const int old = system_value(*sys, *p);
    const int nv = old >= 100 ? old - 20 : old + 20;
    say("\n  Cambio Keyboard Fixed Velocity da " + std::to_string(old) + " a " + std::to_string(nv) + " (si sente solo con Velocity Curve = fixed), lo rileggo e lo rimetto com'era.");
    if (!yes("  Procedo?")) { reconnect(); record("H2", "Modifica di un'impostazione", "saltata", "non consentita"); return; }
    auto change = [&](int v) {
        const Bytes m = {0xF0, 0x43, std::uint8_t(0x10 | S.device), 0x7F, 0x01, 0x00, 0x00, 0x13, std::uint8_t(v), 0xF7};
        S.rig->t.send(ByteView(m.data(), m.size()));
        std::this_thread::sleep_for(std::chrono::milliseconds(150));
        auto r = request_system_block(0x00);
        return r ? system_value(*r, *p) : -1;
    };
    const int got = change(nv);
    auto shown = ask("  Sullo strumento: [UTILITY] → [F1] GENERAL → Fixed Velocity: mostra " + std::to_string(nv) + "? (s/n, Invio = non controllo):");
    const int back = change(old);
    out("| Scritto | Riletto | Ripristinato |\n| --- | --- | --- |\n| " + std::to_string(nv) + " | " + std::to_string(got) + " | " + std::to_string(back) + " |");
    if (!shown.empty()) out("- Display: " + std::string(shown == "s" || shown == "S" ? "mostra il nuovo valore" : "**non lo mostra**"));
    reconnect();
    record("H2", "Modifica di un'impostazione", got == nv && back == old ? "ok" : "ko",
           "scritto " + std::to_string(nv) + ", riletto " + std::to_string(got) + "; ripristinato " + std::to_string(back) + (back == old ? " (come prima)" : " (**diverso**)"));
}

// G Prove nell'applicazione
struct AppCheck { const char* id; const char* title; const char* todo; };
const AppCheck kAppChecks[] = {
    {"G1", "Editor Voice: lettura della voce corrente", "In modo VOICE scegli una voce sullo strumento. Nell'app: Editor › Voice › «Leggi dallo strumento». Il nome e i valori sono quelli della voce scelta?"},
    {"G2", "Editor Voice: Scegli una voce", "Nell'editor Voice premi «Scegli una voce…» e prendi PRE1 005. Lo strumento passa a quella voce e l'editor mostra i suoi valori?"},
    {"G3", "Key range", "Editor Voice, tastiera degli intervalli: trascina l'estremità sinistra e la destra di un Element. Suonando, l'Element suona solo nell'intervallo?"},
    {"G4", "Mixer della Performance: ON/OFF, Mute, Solo", "Editor Performance › MIXER: spegni una parte (OFF), poi prova M e S. Lo strumento si comporta di conseguenza?"},
    {"G5", "Voice Copier", "Scheda Editor › Performance (pulsanti in alto) › MIXER (colonna a sinistra) › pulsante Voice Copier… sopra le parti: metti una voce utente in una parte con tutte le opzioni. La parte suona come la voce in modo VOICE (effetti, arpeggio)?"},
    {"G6", "Multi: GM Reset", "Scheda Editor › Multi (pulsanti in alto) › MIXER (colonna a sinistra) › pulsante GM Reset sopra le parti, poi Invia. Con un file GM nel MIDI Player o da un sequencer, le parti suonano gli strumenti giusti?"},
    {"G7", "Multi: copia di una performance", "Editor Multi › MIXER › Copia una performance…: le parti 1–4 suonano come la performance?"},
    {"G8", "Master in modo PERFORM", "Editor Master: imposta Mode = Performance e un numero di performance, Store in una posizione di prova. Richiamando il Master, lo strumento va su quella performance?"},
    {"G9", "Nomi USER dopo una lettura", "Librarian: leggi USER1 dallo strumento. Nel pannello e nella Category Search compaiono i nomi delle voci utente?"},
    {"G10", "Librarian: Seleziona sullo strumento", "Librarian: scegli una posizione USER1 e premi «Seleziona sullo strumento». Lo strumento va su quella voce?"},
    {"G11", "Catalogo condiviso (solo Windows)", "Impostazioni › Catalogo suoni › «Visibile a tutti gli utenti», con un utente senza diritti di amministratore. L'importazione funziona?"},
};

void g_phase() {
    say("\n  Chiudo le porte MIDI: ora apri S90ES Architect e segui le istruzioni. Lascia aperta questa finestra.");
    if (S.rig) S.rig->svc.disconnect();
    // «r» rifà la prova precedente (un tasto sbagliato si corregge: prove dell'8/12/2026). Invio da solo
    // non vale come esito: si ripete la domanda.
    const AppCheck* prev = nullptr;
    for (std::size_t i = 0; i < std::size(kAppChecks); ++i) {
        const auto& c = kAppChecks[i];
        if (g_done.count(c.id) && &c != prev) continue;
        say(std::string("\n▶ ") + c.id + " " + c.title + "\n  " + c.todo);
        std::string a;
        for (;;) {
            a = ask(std::string("  Esito: o = ok, k = non va, s = salta") + (prev ? std::string(", r = rifai ") + prev->id : std::string()) + ", q = smetti:");
            if (!a.empty()) break;
        }
        if (a == "q" || a == "Q") break;
        if ((a == "r" || a == "R") && prev) {
            // si torna alla precedente e poi si riprende da questa
            for (std::size_t k = 0; k < std::size(kAppChecks); ++k) if (&kAppChecks[k] == prev) i = k - 1;
            g_done.erase(prev->id);
            prev = nullptr;
            continue;
        }
        if (a == "s" || a == "S") { record(c.id, c.title, "saltata", ""); prev = &c; continue; }
        auto note = ask("  Nota (cosa hai visto; Invio se niente):");
        record(c.id, c.title, a[0] == 'o' || a[0] == 'O' ? "ok" : "ko", note.empty() ? "—" : note);
        prev = &c;
    }
}

std::vector<Check> plan() {
    return {
        {"A1", 'A', "Preparazione", "collegamento, DeviceNo, canale, sistema", 2, false, a1},
        {"A2", 'A', "Porte MIDI", "quali porte usa lo strumento (spec 01)", 1, false, a2},
        {"A3", 'A', "Identità e tempi", "modello, versione, latenza", 1, false, a3},
        {"A4", 'A', "Device Number", "a quali Device Number risponde", 1, false, a4},
        {"B1", 'B', "Edit buffer di ogni tipo", "ricezione completa, plausibilità dei dati", 1, false, b1},
        {"B2", 'B', "Model ID 7F 00", "MPL-17: lo strumento accetta i dati del Motif ES?", 1, false, b2},
        {"B3", 'B', "Una posizione per banco", "indirizzi dei banchi in memoria", 1, false, b3},
        {"B4", 'B', "Copia di sicurezza", "backup prima delle scritture", 5, false, b4},
        {"B5", 'B', "Parameter Request (Arp Switch)", "l'app legge così lo stato di ARPEGGIO", 1, false, b5},
        {"C1", 'C', "Edit buffer e voce scelta (VOICE)", "perché l'editor Voice non mostra la voce del display", 2, false, c1},
        {"C2", 'C', "Edit buffer e kit scelto", "lo stesso per il Drum Kit", 2, false, c2},
        {"C3", 'C', "Edit buffer in PERFORM", "cosa contiene l'edit buffer della voce negli altri modi", 2, false, c3},
        {"C4", 'C', "Program Change in VOICE", "Bank Select e Program Change dal computer (pannello, Librarian)", 1, false, c4},
        {"C5", 'C', "Scelta del programma in PERFORM, MULTI, MASTER", "PAN-30: 63/64, 63/65 e Master Number Select", 2, false, c5},
        {"D1", 'D', "Valori di fabbrica", "intervalli del catalogo, AEG Sustain Time 0 o 127", 3, false, d1},
        {"E1", 'E', "Messaggi dal pannello", "spec 09: cosa trasmette lo strumento, Mode Change", 8, false, e1},
        {"E2", 'E', "Bulk Dump dallo strumento", "Job BULK", 2, false, e2},
        {"F1", 'F', "Parameter Change sull'edit buffer", "parametri da verificare, con ripristino", 3, true, f1},
        {"F2", 'F', "Store su una posizione di prova", "scrittura in memoria e ripristino", 2, true, f2},
        {"H1", 'H', "Lettura delle impostazioni (System)", "STR-05: come si leggono le impostazioni di [UTILITY]", 1, false, h1},
        {"H2", 'H', "Modifica di un'impostazione", "STR: Parameter Change System, riletto e ripristinato", 1, true, h2},
    };
}

void finish_session() {
    write_results();
    // Log dell'applicazione degli ultimi 3 giorni
    std::error_code ec;
    int copied = 0;
    for (const auto& logs : {app_log_dir()}) {
    if (logs.empty() || !fs::exists(logs, ec)) continue;
    {
        fs::create_directories(g_dir / "log_app", ec);
        const auto limit = fs::file_time_type::clock::now() - std::chrono::hours(72);
        for (const auto& e : fs::directory_iterator(logs, ec)) {
            if (!e.is_regular_file() || e.last_write_time(ec) < limit) continue;
            fs::copy_file(e.path(), g_dir / "log_app" / e.path().filename(), fs::copy_options::overwrite_existing, ec);
            copied += !ec;
        }
    }
    }
    out("\n" + std::to_string(copied) + " file di log dell'applicazione copiati in log_app/.");
    g_report.flush();
    g_log.flush();
    const fs::path zip = g_dir.parent_path() / (g_dir.filename().string() + ".zip");
    const bool zipped = write_zip(g_dir, zip);
    say("\nRisultati in: " + g_dir.string());
    if (zipped) say("Da mandare: " + zip.string());
    say("Riepilogo in riepilogo.md. La sessione si può riprendere con:  s90es-probe --continua \"" + g_dir.string() + "\"");
}

}  // namespace

int main(int argc, char** argv) {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
#endif
    std::string resume;
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        if (a == "--sim") S.sim = true;
        else if (a == "--continua" && i + 1 < argc) resume = argv[++i];
        else if (a == "--help" || a == "-h") {
            std::cout << "s90es-probe [--sim] [--continua CARTELLA]\n";
            return 0;
        }
    }
    g_dir = resume.empty() ? fs::current_path() / ("S90ES-prove-" + stamp()) : fs::path(resume);
    fs::create_directories(g_dir);
    if (!resume.empty()) load_results();
    g_report.open(g_dir / "rapporto.md", std::ios::app);
    g_log.open(g_dir / "traffico.log", std::ios::app);

    LibremidiTransport system;
    Simulator simulator;
    Transport& base = S.sim ? static_cast<Transport&>(simulator) : system;
    LoggingTransport tr(base);
    Rig rig(tr);
    S.tr = &tr;
    S.rig = &rig;

    g_report << "\n# " << (resume.empty() ? "Prove" : "Ripresa delle prove") << " con l'S90 ES — " << stamp() << (S.sim ? " (simulatore)" : "")
             << " — s90es-probe " << kVersion << "\n\n";
    const auto checks = plan();

    say("S90ES Architect — sessione guidata di prove con lo strumento (s90es-probe " + std::string(kVersion) + ")" + (S.sim ? "  [SIMULATORE]" : ""));
    say("Risultati nella cartella: " + g_dir.string());
    say("\nPIANO DELLE PROVE (tra parentesi i minuti circa; * = scrive, chiede conferma e ripristina)\n");
    const std::map<char, const char*> phases = {{'A', "Collegamento"}, {'B', "Lettura"}, {'C', "Voce corrente e selezione"}, {'D', "Dati di fabbrica"},
                                                {'E', "Pannello"}, {'F', "Scritture (facoltative)"}, {'G', "Prove nell'applicazione"}, {'H', "Impostazioni dello strumento"}};
    char last = 0;
    for (const auto& c : checks) {
        if (c.phase != last) { say(std::string("  ") + c.phase + " — " + phases.at(c.phase)); last = c.phase; }
        say(std::string("     ") + c.id + (c.writes ? "*" : " ") + " " + c.title + " (" + std::to_string(c.minutes) + ")  " + (g_done.count(c.id) ? "[fatta] " : "") + "— " + c.why);
    }
    say("  G — Prove nell'applicazione (" + std::to_string(std::size(kAppChecks)) + " prove, a porte chiuse: si fanno nell'app e si registrano qui)");
    say("\nOgni prova: [Invio] esegui · s salta · r rifai la prova precedente · q fine (quanto fatto resta salvato, e si riprende con --continua).");
    auto choice = ask("\nFasi da eseguire: Invio = A B C D E G H (senza scritture) · t = tutte, comprese le scritture F e H2 · oppure le lettere, es. \"A H\", o le singole prove, es. \"C5 H1\":");
    std::set<char> chosen;
    std::set<std::string> only;  // singole prove scelte per codice: si rifanno anche se già fatte
    if (choice.empty()) chosen = {'A', 'B', 'C', 'D', 'E', 'G', 'H'};
    else if (choice == "t" || choice == "T") chosen = {'A', 'B', 'C', 'D', 'E', 'F', 'G', 'H'};
    else {
        std::istringstream words(choice);
        for (std::string w; words >> w;) {
            for (auto& c : w) c = char(std::toupper(static_cast<unsigned char>(c)));
            if (w.size() >= 2 && std::isdigit(static_cast<unsigned char>(w[1]))) { only.insert(w); chosen.insert(w[0]); }
            else for (char c : w) if (std::isalpha(static_cast<unsigned char>(c))) chosen.insert(c);
        }
    }
    // Senza collegamento le prove MIDI non hanno senso: A2 e A4 servono sempre
    const bool midi = chosen.count('A') || chosen.count('B') || chosen.count('C') || chosen.count('D') || chosen.count('E') || chosen.count('F') || chosen.count('H');
    if (midi) chosen.insert('A');

    // Le scritture di H (H2) solo con «t», con la fase F scelta o con il codice della prova
    const bool writesWanted = choice == "t" || choice == "T" || chosen.count('F');
    bool quit = false;
    const Check* previous = nullptr;   // ultima prova eseguita: «r» la rifà (prerequisiti sbagliati…)
    auto runCheck = [&](const Check& c) {
        g_report << "\n## " << c.id << " " << c.title << "\n\n_" << c.why << "_\n\n";
        tr.mark(std::string("Prova ") + c.id + " " + c.title);
        c.run();
        previous = &c;
    };
    for (const auto& c : checks) {
        if (quit) break;
        if (!chosen.count(c.phase)) continue;
        if (c.writes && c.phase == 'H' && !writesWanted && !only.count(c.id)) continue;
        const bool needed = std::string(c.id) == "A2" || std::string(c.id) == "A4";  // porte e Device Number servono anche in ripresa
        if (!only.empty() && !only.count(c.id) && !needed && c.phase != 'A') continue;
        if (!only.empty() && c.phase == 'A' && !needed && !only.count(c.id)) continue;
        if (g_done.count(c.id) && !needed && !only.count(c.id)) continue;
        if (c.phase != 'A' && !S.connected) {
            record(c.id, c.title, "saltata", "strumento non collegato");
            continue;
        }
        for (;;) {
            const std::string again = previous ? std::string(" · r rifai ") + previous->id : std::string();
            auto a = needed ? std::string() : ask(std::string("\n▶ ") + c.id + (c.writes ? "*" : "") + " " + c.title + "\n  [Invio] esegui · s salta" + again + " · q fine:");
            if (needed) say(std::string("\n▶ ") + c.id + " " + c.title);
            if (a.empty()) { runCheck(c); break; }
            if ((a == "r" || a == "R") && previous) { say(std::string("  Rifaccio ") + previous->id + ": l'esito nuovo sostituisce il precedente."); runCheck(*previous); continue; }
            if (a == "s" || a == "S") { record(c.id, c.title, "saltata", "saltata dall'utente"); break; }
            if (a == "q" || a == "Q") { quit = true; break; }
        }
    }
    while (!quit && previous) {
        auto a = ask(std::string("\nProve finite. r = rifai ") + previous->id + " · Invio = avanti:");
        if (a != "r" && a != "R") break;
        runCheck(*previous);
    }
    if (!quit && chosen.count('G')) {
        g_report << "\n## G Prove nell'applicazione\n\n";
        g_phase();
    }
    auto notes = ask("\nNote finali per il rapporto (cosa hai visto, anomalie…; Invio se niente):");
    if (!notes.empty()) out("\n**Note:** " + notes);
    rig.svc.disconnect();
    finish_session();
    ask("Premi Invio per chiudere.");
    return 0;
}
