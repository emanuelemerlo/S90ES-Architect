#include "s90es/catalog.hpp"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <optional>
#include <cstdio>
#include <fstream>
#include <set>
#include <sstream>

namespace s90es::catalog {

std::string utf8(const fs::path& p) {
    auto u = p.generic_u8string();
    return std::string(u.begin(), u.end());
}

fs::path from_utf8(const std::string& s) {
    return fs::path(std::u8string(s.begin(), s.end()));
}

Bytes read_path(const fs::path& p) {
    std::ifstream f(p, std::ios::binary | std::ios::ate);
    if (!f) throw FormatError(msg("file.cannot_open", utf8(p)));
    // In un colpo solo (1/1/2027: byte per byte era lento, soprattutto nelle build Debug)
    const auto end = f.tellg();
    if (end < 0) {  // dimensione sconosciuta: lettura a pezzi
        f.clear();
        f.seekg(0);
        Bytes out;
        char buf[1 << 16];
        while (f.read(buf, sizeof buf) || f.gcount() > 0) out.insert(out.end(), buf, buf + f.gcount());
        return out;
    }
    Bytes out(static_cast<std::size_t>(end));
    f.seekg(0);
    if (!out.empty() && !f.read(reinterpret_cast<char*>(out.data()), std::streamsize(out.size())))
        throw FormatError(msg("file.cannot_open", utf8(p)));
    return out;
}

void write_atomic(const fs::path& p, ByteView data, bool backup) {
    std::error_code dirError;
    if (fs::is_directory(p, dirError)) throw FormatError(msg("file.cannot_write", utf8(p)));
    const fs::path tmp = fs::path(p).concat(".tmp");
    {
        std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
        if (!out) throw FormatError(msg("file.cannot_write", utf8(p)));
        out.write(reinterpret_cast<const char*>(data.data()), std::streamsize(data.size()));
        out.flush();
        if (!out) {
            out.close();
            std::error_code ignore;
            fs::remove(tmp, ignore);
            throw FormatError(msg("file.cannot_write", utf8(p)));
        }
    }
    std::error_code ec;
    const bool existed = fs::exists(p, ec);
    if (existed && backup) {
        fs::copy_file(p, fs::path(p).concat(".bak"), fs::copy_options::overwrite_existing, ec);
        // un backup non riuscito non blocca il salvataggio: il file attuale resta comunque intatto fino alla sostituzione
    }
    ec.clear();
    fs::rename(tmp, p, ec);  // sostituisce la destinazione (POSIX e Windows)
    if (!ec) return;
    // Sostituzione non riuscita: si sposta da parte il vecchio file, si mette il nuovo, e in caso
    // di errore si rimette il vecchio. Il vecchio non si cancella mai prima.
    const fs::path old = fs::path(p).concat(".old");
    std::error_code ec2;
    fs::remove(old, ec2);
    if (existed) {
        fs::rename(p, old, ec2);
        if (ec2) {
            fs::remove(tmp, ec2);
            throw FormatError(msg("file.cannot_write", utf8(p)));
        }
    }
    fs::rename(tmp, p, ec2);
    if (ec2) {
        if (existed) fs::rename(old, p, ec2);
        fs::remove(tmp, ec2);
        throw FormatError(msg("file.cannot_write", utf8(p)));
    }
    fs::remove(old, ec2);
}

// ---- Categorie ----

namespace {

const char* const kMain[] = {"--", "Ap", "Kb", "Or", "Gt", "Ba", "St", "Br", "Rp",
                             "Ld", "Pd", "Sc", "Cp", "Dr", "Se", "Me", "Co"};
const char* const kSub[][3] = {
    {"", "", ""},
    {"A.PIANO", "E.GRAND", "OTHER"}, {"E.PIANO", "CLAVI", "OTHER"}, {"ELEC.", "PIPE", "OTHER"},
    {"A.GTR", "E.GTR", "PLUCK"}, {"A.BASS", "E.BASS", "SYNTH"}, {"SOLO", "ENSEM.", "SYNTH"},
    {"SOLO", "SECTION", "SYNTH"}, {"SAX", "PIPE", "OTHER"}, {"HARD", "SOFT", "OTHER"},
    {"BRIGHT", "SOFT", "CHOIR"}, {"HARD", "SOFT", "OTHER"}, {"MALLET", "BELL", "PERC."},
    {"DRUMS", "PERC", "OTHER"}, {"SYNTH", "NATUR.", "OTHER"}, {"MOTION", "HIT", "OTHER"},
    {"SPLIT", "SEQ", "OTHER"}};

}  // namespace

int category_count() { return 17; }

std::string category_code(std::uint8_t main) { return main < 17 ? kMain[main] : "--"; }

std::string category_name(std::uint8_t main, std::uint8_t sub) {
    if (main == 0 || main >= 17) return "--";
    std::string s = kMain[main];
    if (sub >= 1 && sub <= 3) s += std::string(":") + kSub[main][sub - 1];
    return s;
}

std::string content_hash(ByteView d) {
    std::uint64_t h = 14695981039346656037ull;
    for (auto b : d) {
        h ^= b;
        h *= 1099511628211ull;
    }
    char buf[17];
    std::snprintf(buf, sizeof buf, "%016llx", static_cast<unsigned long long>(h));
    return buf;
}

const char* to_string(Role r) {
    switch (r) {
        case Role::Sounds: return "sounds";
        case Role::Document: return "document";
        case Role::Midi: return "midi";
        case Role::Audio: return "audio";
        case Role::Other: return "other";
    }
    return "other";
}

namespace {

std::string lower_ext(const fs::path& p) {
    auto e = utf8(p.extension());
    std::transform(e.begin(), e.end(), e.begin(), [](unsigned char c) { return char(std::tolower(c)); });
    return e;
}

Role role_by_extension(const std::string& e) {
    static const std::set<std::string> docs{".pdf", ".txt", ".doc", ".docx", ".rtf", ".htm", ".html", ".jpg",
                                            ".jpeg", ".png", ".gif", ".bmp", ".nfo", ".md"};
    if (docs.count(e)) return Role::Document;
    if (e == ".mid" || e == ".midi" || e == ".smf") return Role::Midi;
    if (e == ".wav" || e == ".aif" || e == ".aiff" || e == ".mp3") return Role::Audio;
    return Role::Other;
}

bool is_empty_voice(const Patch& p) {
    std::string n = p.name();
    while (!n.empty() && n.back() == ' ') n.pop_back();
    if (n.empty() || n == "Init Voice" || n == "----------" || n == "Init Voice ") return true;
    const auto& d = p.data();
    return std::all_of(d.begin() + 10, d.end(), [](std::uint8_t b) { return b == 0; });
}

std::string today() {
    using namespace std::chrono;
    const year_month_day ymd{floor<days>(system_clock::now())};
    char b[16];
    std::snprintf(b, sizeof b, "%04d-%02u-%02u", int(ymd.year()), unsigned(ymd.month()), unsigned(ymd.day()));
    return b;
}

}  // namespace

std::vector<SourceDuplicates> source_duplicates(const Proposal& p) {
    std::map<std::string, std::vector<int>> by;
    for (std::size_t i = 0; i < p.files.size(); ++i) {
        const auto& f = p.files[i];
        if (f.role != Role::Document && !f.hash.empty() && !f.already) by[f.hash].push_back(int(i));
    }
    auto docs = [&](int pkg) {
        return int(std::count_if(p.files.begin(), p.files.end(), [&](const ScannedFile& f) { return f.package == pkg && f.role == Role::Document; }));
    };
    std::vector<SourceDuplicates> out;
    for (auto& [hash, v] : by) {
        if (v.size() < 2) continue;
        std::stable_sort(v.begin(), v.end(), [&](int a, int b) {
            const auto& fa = p.files[std::size_t(a)];
            const auto& fb = p.files[std::size_t(b)];
            if (docs(fa.package) != docs(fb.package)) return docs(fa.package) > docs(fb.package);
            const auto da = std::count(fa.rel.begin(), fa.rel.end(), '/'), db = std::count(fb.rel.begin(), fb.rel.end(), '/');
            if (da != db) return da < db;
            // Cartella per cartella: «Pack A» prima di «Pack A copia» (nel percorso intero lo spazio
            // viene prima della barra)
            const fs::path pa(fa.rel), pb(fb.rel);
            return std::lexicographical_compare(pa.begin(), pa.end(), pb.begin(), pb.end());
        });
        out.push_back({hash, v, v.front()});
    }
    return out;
}

void preselect_duplicates(Proposal& p) {
    for (const auto& g : source_duplicates(p)) {
        const bool any = std::any_of(g.files.begin(), g.files.end(), [&](int i) { return p.files[std::size_t(i)].include; });
        if (!any) continue;
        for (int i : g.files) p.files[std::size_t(i)].include = i == g.keep;
    }
    follow_documents(p);
}

void follow_documents(Proposal& p) {
    for (std::size_t pkg = 0; pkg < p.packages.size(); ++pkg) {
        const bool hasFiles = std::any_of(p.files.begin(), p.files.end(), [&](const ScannedFile& f) {
            return f.package == int(pkg) && f.role != Role::Document && f.include;
        });
        if (hasFiles) continue;
        // Senza file di suoni la libreria non si importa (31/12/2026): nemmeno i suoi documenti, che
        // creerebbero una cartella con i soli manuali
        for (auto& d : p.files)
            if (d.package == int(pkg) && d.role == Role::Document) d.include = false;
    }
}

int Proposal::count(Role r, bool only) const {
    int n = 0;
    for (const auto& f : files)
        if (f.role == r && (!only || (f.include && f.package >= 0 && packages[std::size_t(f.package)].include))) ++n;
    return n;
}

int Proposal::sounds(bool only) const {
    int n = 0;
    for (const auto& f : files)
        if (!only || (f.include && f.package >= 0 && packages[std::size_t(f.package)].include)) n += f.sounds;
    return n;
}

namespace {
// Somma il tempo passato nel blocco a un campo di PhaseTimes
class PhaseTimer {
public:
    explicit PhaseTimer(long long& acc) : acc_(acc), start_(std::chrono::steady_clock::now()) {}
    ~PhaseTimer() {
        acc_ += std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start_).count();
    }
    PhaseTimer(const PhaseTimer&) = delete;
    PhaseTimer& operator=(const PhaseTimer&) = delete;

private:
    long long& acc_;
    std::chrono::steady_clock::time_point start_;
};
}  // namespace

Proposal scan(const fs::path& root, const Progress& progress, const ScanOptions& opt) {
    Proposal p;
    std::optional<PhaseTimer> listing(std::in_place, p.times.list);
    p.root = root;
    std::vector<fs::path> paths;
    std::error_code ec;
    if (!fs::is_directory(root, ec) || ec) throw FormatError(msg("file.cannot_open", utf8(root)));
    fs::recursive_directory_iterator it(root, fs::directory_options::skip_permission_denied, ec), end;
    if (ec) throw FormatError(msg("file.cannot_open", utf8(root)));
    for (; it != end; it.increment(ec)) {
        if (ec) {
            // Una cartella che non si legge: si annota e si prova a proseguire oltre
            p.incomplete = true;
            p.errors.push_back(utf8(it->path()) + ": " + ec.message());
            ec.clear();
            it.disable_recursion_pending();
            continue;
        }
        const bool regular = it->is_regular_file(ec);
        if (ec) {
            p.incomplete = true;
            p.errors.push_back(utf8(it->path()) + ": " + ec.message());
            ec.clear();
            continue;
        }
        if (regular) paths.push_back(it->path());
    }
    std::sort(paths.begin(), paths.end());
    listing.reset();

    for (std::size_t i = 0; i < paths.size(); ++i) {
        const auto& path = paths[i];
        ScannedFile f;
        f.path = path;
        f.rel = utf8(path.lexically_relative(root));
        if (progress && !progress(i, paths.size(), f.rel)) {
            p.cancelled = true;
            break;
        }
        f.size = fs::file_size(path, ec);
        if (ec) {
            p.incomplete = true;
            p.errors.push_back(f.rel + ": " + ec.message());
            ec.clear();
            continue;
        }
        const auto ext = lower_ext(path);
        if (std::find(opt.skip_extensions.begin(), opt.skip_extensions.end(), ext) != opt.skip_extensions.end()) continue;
        if (f.size > opt.max_read) {
            f.role = role_by_extension(ext);
            f.compat = Compatibility::Unknown;
            f.note = msg("catalog.too_large", std::to_string(f.size >> 20));
        } else {
            try {
                Bytes data;
                {
                    PhaseTimer t(p.times.read);
                    data = read_path(path);
                }
                {
                    PhaseTimer t(p.times.hash);
                    f.hash = content_hash(data);
                }
                FileInfo info;
                {
                    PhaseTimer t(p.times.analyze);
                    info = analyze(data, utf8(path.filename()));
                }
                f.compat = info.compat;
                f.model = info.model;
                f.note = info.note;
                f.sounds = int(info.voices.size());
                if ((f.compat == Compatibility::NativeS90ES || f.compat == Compatibility::Adaptable) && f.sounds > 0)
                    f.role = Role::Sounds;
                else
                    f.role = info.compat == Compatibility::Unknown ? role_by_extension(ext) : Role::Other;
            } catch (const FormatError& e) {
                f.note = e.message();
                f.role = role_by_extension(ext);
                if (e.message().key == "file.cannot_open") {  // non leggibile: diverso da «formato sconosciuto»
                    p.incomplete = true;
                    p.errors.push_back(f.rel + ": " + e.message().key);
                }
            }
        }
        p.files.push_back(std::move(f));
    }
    if (progress && !p.cancelled) progress(paths.size(), paths.size(), {});
    PhaseTimer packaging(p.times.packages);

    // Pacchetti: cartella di primo livello con suoni (ARC-71), scendendo nelle cartelle che
    // contengono una sola sottocartella con suoni e nessun file di suoni.
    auto parts = [](const std::string& rel) {
        std::vector<std::string> v;
        std::string cur;
        for (char c : rel) {
            if (c == '/') {
                v.push_back(cur);
                cur.clear();
            } else {
                cur += c;
            }
        }
        return v;  // solo le cartelle, senza il nome del file
    };
    // Per ogni cartella di primo livello: la cartella del pacchetto, scendendo finché c'è una sola
    // sottocartella con suoni e nessun file di suoni proprio. Tutti i file sotto la cartella di
    // primo livello (anche i documenti fuori dalla cartella scesa) vanno in quel pacchetto.
    std::map<std::string, std::string> descended;
    auto descend = [&](const std::string& top) {
        std::vector<std::string> path{top};
        for (;;) {
            std::set<std::string> subs;
            bool own = false;
            for (const auto& g : p.files) {
                if (g.role != Role::Sounds) continue;
                auto d = parts(g.rel);
                if (d.size() < path.size() || !std::equal(path.begin(), path.end(), d.begin())) continue;
                if (d.size() == path.size()) own = true;
                else subs.insert(d[path.size()]);
            }
            if (own || subs.size() != 1) break;
            path.push_back(*subs.begin());
        }
        std::string folder;
        for (const auto& x : path) folder += (folder.empty() ? "" : "/") + x;
        return folder;
    };
    std::map<std::string, int> pkg_of_folder;
    for (auto& f : p.files) {
        auto dirs = parts(f.rel);
        std::string folder;
        if (!dirs.empty()) {
            auto it = descended.find(dirs[0]);
            if (it == descended.end()) it = descended.emplace(dirs[0], descend(dirs[0])).first;
            folder = it->second;
        }
        auto it = pkg_of_folder.find(folder);
        if (it == pkg_of_folder.end()) {
            ProposedPackage pk;
            pk.folder = folder;
            auto slash = folder.rfind('/');
            pk.name = folder.empty() ? utf8(root.filename()) : (slash == std::string::npos ? folder : folder.substr(slash + 1));
            it = pkg_of_folder.emplace(folder, int(p.packages.size())).first;
            p.packages.push_back(pk);
        }
        f.package = it->second;
    }
    // Selezione predefinita (ARC-73): suoni nativi e adattabili, documenti dei pacchetti con suoni.
    std::vector<int> has_sounds(p.packages.size(), 0);
    for (const auto& f : p.files)
        if (f.role == Role::Sounds) has_sounds[std::size_t(f.package)] += f.sounds;
    for (auto& f : p.files) f.include = f.role == Role::Sounds || (f.role == Role::Document && has_sounds[std::size_t(f.package)] > 0);
    for (std::size_t i = 0; i < p.packages.size(); ++i) p.packages[i].include = has_sounds[i] > 0;
    return p;
}

// ---- Indice ----

namespace {

std::string esc(const std::string& s) {
    std::string o;
    for (char c : s) {
        if (c == '\\') o += "\\\\";
        else if (c == '\t') o += "\\t";
        else if (c == '\n') o += "\\n";
        else if (c == '\r') o += "\\r";
        else o += c;
    }
    return o;
}

std::string unesc(const std::string& s) {
    std::string o;
    for (std::size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '\\' && i + 1 < s.size()) {
            char c = s[++i];
            o += c == 't' ? '\t' : c == 'n' ? '\n' : c == 'r' ? '\r' : c;
        } else {
            o += s[i];
        }
    }
    return o;
}

std::vector<std::string> split_tabs(const std::string& line) {
    std::vector<std::string> v;
    std::string cur;
    for (char c : line) {
        if (c == '\t') {
            v.push_back(unesc(cur));
            cur.clear();
        } else {
            cur += c;
        }
    }
    v.push_back(unesc(cur));
    return v;
}

// Chiave per confrontare percorsi dell'archivio come fa Windows (e macOS di serie): senza badare a maiuscole e
// minuscole. Solo ASCII: basta per i nomi delle cartelle che crea l'app e per i casi visti (VOICES / Voices).
std::string path_key(std::string s) {
    for (auto& c : s) c = char(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

std::string safe_name(std::string s) {
    for (auto& c : s)
        if (std::string("<>:\"/\\|?*").find(c) != std::string::npos || static_cast<unsigned char>(c) < 32) c = '_';
    while (!s.empty() && (s.back() == ' ' || s.back() == '.')) s.pop_back();
    while (!s.empty() && s.front() == ' ') s.erase(s.begin());
    return s.empty() ? "_" : s;
}

bool safe_archive_path(const std::string& value) {
    if (value.empty()) return false;
    const fs::path path = from_utf8(value);
    if (path.is_absolute() || path.has_root_name() || path.has_root_directory()) return false;
    for (const auto& part : path)
        if (part == "..") return false;
    const auto normalized = path.lexically_normal();
    return !normalized.empty() && normalized != "." && *normalized.begin() != "..";
}

bool inside_archive(const fs::path& root, const std::string& relative) {
    if (!safe_archive_path(relative)) return false;
    std::error_code ec;
    const auto canonicalRoot = fs::weakly_canonical(root, ec);
    if (ec) return false;
    const auto resolved = fs::weakly_canonical(root / from_utf8(relative), ec);
    if (ec) return false;
    const auto within = resolved.lexically_relative(canonicalRoot);
    return !within.empty() && !within.is_absolute() && *within.begin() != "..";
}

constexpr const char* kIndex = "catalog.idx";
constexpr const char* kHeader = "S90ES-ARCHITECT-CATALOG\t4";
// Indici scritti fino alla 0.35 con il nome precedente dell'app: si leggono ancora, e al primo
// salvataggio prendono l'intestazione nuova. La versione 4 vale com'è; 1-3 hanno impronte con
// un'altra regola (vedi sound_key), da ricalcolare.
// 1: tutti i byte della voce; 2: anche Element Group Number; 3: anche i byte dell'EQ non usati dal tipo.
constexpr const char* kLegacyHeader = "S90ES-STUDIO-CATALOG\t4";
constexpr const char* kLegacyHeaderV1 = "S90ES-STUDIO-CATALOG\t1";
constexpr const char* kLegacyHeaderV2 = "S90ES-STUDIO-CATALOG\t2";
constexpr const char* kLegacyHeaderV3 = "S90ES-STUDIO-CATALOG\t3";

// Elenchi di nomi in un campo dell'indice, separati da U+001F
std::string join_list(const std::vector<std::string>& v) {
    std::string o;
    for (const auto& x : v) {
        if (!o.empty()) o += '\x1f';
        o += x;
    }
    return o;
}
std::vector<std::string> split_list(const std::string& s) {
    std::vector<std::string> v;
    if (s.empty()) return v;
    std::string cur;
    for (char c : s) {
        if (c == '\x1f') {
            v.push_back(cur);
            cur.clear();
        } else {
            cur += c;
        }
    }
    v.push_back(cur);
    return v;
}

// Un record P, F o S dell'indice (anche nel file del cestino). Vero se la riga è uno di questi.
bool parse_record(const std::vector<std::string>& v, std::vector<PackageRec>& packages, std::vector<FileRec>& files,
                  std::vector<SoundRec>& sounds) {
    if (v[0] == "P" && v.size() >= 6) {
        if (!safe_archive_path(v[3])) throw std::invalid_argument("unsafe package path");
        PackageRec p;
        p.id = std::stoi(v[1]);
        p.name = v[2];
        p.folder = v[3];
        p.source = v[4];
        p.added = v[5];
        // Versioni (ARC-81): campi in più, che le versioni precedenti dell'app ignorano
        if (v.size() >= 15) {
            p.line = std::stoi(v[6]);
            p.replaced_by = std::stoi(v[7]);
            p.kind = v[8];
            p.derived = std::stoi(v[9]);
            p.note = v[10];
            p.changes.added = split_list(v[11]);
            p.changes.changed = split_list(v[12]);
            p.changes.removed = split_list(v[13]);
            p.changes.missing = split_list(v[14]);
        }
        packages.push_back(std::move(p));
        return true;
    }
    if (v[0] == "F" && v.size() >= 10) {
        FileRec f;
        f.id = std::stoi(v[1]);
        f.package = std::stoi(v[2]);
        f.archived = v[3];
        if (!safe_archive_path(f.archived)) throw std::invalid_argument("unsafe file path");
        f.original = v[4];
        f.hash = v[5];
        f.size = std::stoull(v[6]);
        f.role = Role(std::stoi(v[7]));
        f.compat = Compatibility(std::stoi(v[8]));
        f.model = v[9];
        files.push_back(f);
        return true;
    }
    if (v[0] == "S" && v.size() >= 12) {
        SoundRec s;
        s.file = std::stoi(v[1]);
        s.index = std::stoi(v[2]);
        s.where = v[3];
        s.name = v[4];
        s.main = std::uint8_t(std::stoi(v[5]));
        s.sub = std::uint8_t(std::stoi(v[6]));
        s.key = v[7];
        s.exact = v[8];
        s.converted = v[9] == "1";
        s.empty = v[10] == "1";
        sounds.push_back(s);
        return true;
    }
    return false;
}

void write_package(std::ostream& o, const PackageRec& p) {
    o << "P\t" << p.id << "\t" << esc(p.name) << "\t" << esc(p.folder) << "\t" << esc(p.source) << "\t" << p.added;
    o << "\t" << p.line << "\t" << p.replaced_by << "\t" << esc(p.kind) << "\t" << p.derived << "\t" << esc(p.note) << "\t"
      << esc(join_list(p.changes.added)) << "\t" << esc(join_list(p.changes.changed)) << "\t" << esc(join_list(p.changes.removed))
      << "\t" << esc(join_list(p.changes.missing)) << "\n";
}
void write_file(std::ostream& o, const FileRec& f) {
    o << "F\t" << f.id << "\t" << f.package << "\t" << esc(f.archived) << "\t" << esc(f.original) << "\t" << f.hash << "\t"
      << f.size << "\t" << int(f.role) << "\t" << int(f.compat) << "\t" << esc(f.model) << "\n";
}
void write_sound(std::ostream& o, const SoundRec& s) {
    o << "S\t" << s.file << "\t" << s.index << "\t" << esc(s.where) << "\t" << esc(s.name) << "\t" << int(s.main) << "\t"
      << int(s.sub) << "\t" << s.key << "\t" << s.exact << "\t" << (s.converted ? 1 : 0) << "\t" << (s.empty ? 1 : 0) << "\t\n";
}

}  // namespace

Catalog Catalog::open(const fs::path& root) {
    Catalog c;
    c.root_ = root;
    std::error_code ec;
    fs::create_directories(root, ec);
    if (ec) {
        std::error_code directoryError;
        if (!fs::is_directory(root, directoryError) || directoryError)
            throw FormatError(msg("file.cannot_write", utf8(root)));
    }
    const auto indexPath = root / kIndex;
    bool indexExists = fs::exists(indexPath, ec);
    if (ec) throw FormatError(msg("file.cannot_open", utf8(indexPath)));
    // Indice mancante ma copia di sicurezza presente (salvataggio interrotto): si riparte da quella
    if (!indexExists && fs::exists(fs::path(indexPath).concat(".bak"), ec)) {
        fs::copy_file(fs::path(indexPath).concat(".bak"), indexPath, ec);
        indexExists = !ec;
        c.recovered_ = indexExists;
    }
    if (!indexExists) return c;
    std::ifstream in(indexPath, std::ios::binary);
    if (!in) throw FormatError(msg("file.cannot_open", utf8(indexPath)));
    std::string line;
    std::getline(in, line);
    if (!line.empty() && line.back() == '\r') line.pop_back();
    if (line == kLegacyHeaderV1 || line == kLegacyHeaderV2 || line == kLegacyHeaderV3) c.needs_rekey_ = true;
    else if (line != kHeader && line != kLegacyHeader) throw FormatError(msg("catalog.bad_index"));
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) continue;
        auto v = split_tabs(line);
        try {
            if (parse_record(v, c.packages_, c.files_, c.sounds_)) {
                if (v[0] == "P") c.next_package_ = std::max(c.next_package_, c.packages_.back().id + 1);
                if (v[0] == "F") c.next_file_ = std::max(c.next_file_, c.files_.back().id + 1);
            } else if (v[0] == "N" && v.size() >= 3) {
                // Numeri già usati: non si riusano dopo una rimozione (il cestino può riportarli)
                c.next_package_ = std::max(c.next_package_, std::stoi(v[1]));
                c.next_file_ = std::max(c.next_file_, std::stoi(v[2]));
            } else if (v[0] == "M" && v.size() >= 5) {
                c.meta_[v[1]] = {v[2] == "1", std::stoi(v[3]), v[4]};
            }
        } catch (const std::exception&) {
            throw FormatError(msg("catalog.bad_index"));
        }
    }
    c.recount();
    return c;
}

void Catalog::recount() {
    // Le versioni sostituite non contano: i loro suoni non compaiono nel catalogo (ARC-81)
    std::set<int> old;
    for (const auto& p : packages_)
        if (!p.current()) old.insert(p.id);
    std::set<int> hidden;
    if (!old.empty())
        for (const auto& f : files_)
            if (old.count(f.package)) hidden.insert(f.id);
    copies_.clear();
    for (const auto& s : sounds_)
        if (!s.empty && !hidden.count(s.file)) ++copies_[s.key];
}

void Catalog::save() const {
    std::ostringstream o;
    o << kHeader << "\n";
    o << "N\t" << next_package_ << "\t" << next_file_ << "\n";
    for (const auto& p : packages_) write_package(o, p);
    for (const auto& f : files_) write_file(o, f);
    for (const auto& s : sounds_) write_sound(o, s);
    for (const auto& [k, m] : meta_)
        if (!m.empty()) o << "M\t" << k << "\t" << (m.favorite ? 1 : 0) << "\t" << m.rating << "\t" << esc(m.comment) << "\n";
    const auto text = o.str();
    write_atomic(root_ / kIndex, ByteView(reinterpret_cast<const std::uint8_t*>(text.data()), text.size()), true);
}

const PackageRec* Catalog::package(int id) const {
    for (const auto& p : packages_)
        if (p.id == id) return &p;
    return nullptr;
}

const FileRec* Catalog::file(int id) const {
    for (const auto& f : files_)
        if (f.id == id) return &f;
    return nullptr;
}

bool Catalog::has_file(const std::string& hash) const {
    return std::any_of(files_.begin(), files_.end(), [&](const FileRec& f) { return f.hash == hash; });
}

int Catalog::copies(const std::string& key) const {
    auto it = copies_.find(key);
    return it == copies_.end() ? 0 : it->second;
}

std::vector<const FileRec*> Catalog::documents(int package) const {
    std::vector<const FileRec*> v;
    for (const auto& f : files_)
        if (f.package == package && f.role == Role::Document) v.push_back(&f);
    return v;
}

void Catalog::mark_known(Proposal& p) const {
    std::vector<int> left(p.packages.size(), 0);
    for (auto& f : p.files) {
        f.already = !f.hash.empty() && has_file(f.hash);
        if (f.already) f.include = false;
        if (f.include && f.role == Role::Sounds) ++left[std::size_t(f.package)];
    }
    // Un pacchetto senza suoni nuovi non si propone (i suoi documenti restano selezionabili).
    for (std::size_t i = 0; i < p.packages.size(); ++i)
        if (!left[i]) p.packages[i].include = false;
}

// ---- Versioni di una libreria (ARC-81) ----

namespace {
std::string fold_name(std::string n) {
    while (!n.empty() && n.back() == ' ') n.pop_back();
    for (auto& c : n) c = char(std::tolower(static_cast<unsigned char>(c)));
    return n;
}
// Percorso relativo alla cartella d'origine, con '/'
std::string rel_to(const std::string& path, const std::string& folder) {
    std::string a = path, b = folder;
    std::replace(a.begin(), a.end(), '\\', '/');
    std::replace(b.begin(), b.end(), '\\', '/');
    while (!b.empty() && b.back() == '/') b.pop_back();
    if (!b.empty() && a.rfind(b + "/", 0) == 0) return a.substr(b.size() + 1);
    return a;
}
std::string norm_dir(std::string d) {
    std::replace(d.begin(), d.end(), '\\', '/');
    while (d.size() > 1 && d.back() == '/') d.pop_back();
    return d;
}
}  // namespace

void Catalog::match_versions(Proposal& p) const {
    for (std::size_t i = 0; i < p.packages.size(); ++i) {
        auto& pp = p.packages[i];
        const std::string src = norm_dir(utf8(p.root / from_utf8(pp.folder)));
        const PackageRec* base = nullptr;
        for (const auto& q : packages_)
            if (q.current() && norm_dir(q.source) == src && (!base || q.id > base->id)) base = &q;
        if (!base)
            for (const auto& q : packages_)
                if (q.current() && fold_name(q.name) == fold_name(pp.name) && (!base || q.id > base->id)) base = &q;
        if (!base) continue;
        pp.base = base->id;
        pp.mode = VersionMode::Update;
        pp.name = base->name;
        // Anteprima per file: nuovi, cambiati (stesso percorso, altro contenuto), spariti dall'origine
        std::map<std::string, std::string> old;  // percorso relativo -> impronta
        std::set<std::string> oldHashes;
        for (const auto& f : files_)
            if (f.package == base->id) {
                old[rel_to(f.original, base->source)] = f.hash;
                oldHashes.insert(f.hash);
            }
        std::set<std::string> newRels, newHashes;
        pp.new_files = pp.changed_files = 0;
        for (const auto& f : p.files) {
            if (f.package != int(i)) continue;
            const std::string rel = rel_to(f.rel, pp.folder);
            newRels.insert(rel);
            newHashes.insert(f.hash);
            if (f.role != Role::Sounds && f.role != Role::Document) continue;
            if (oldHashes.count(f.hash)) continue;
            if (old.count(rel)) ++pp.changed_files;
            else if (f.role == Role::Sounds) ++pp.new_files;
        }
        pp.missing.clear();
        for (const auto& [rel, hash] : old)
            if (!newRels.count(rel) && !newHashes.count(hash)) pp.missing.push_back(rel);
        pp.unchanged = pp.new_files == 0 && pp.changed_files == 0 && pp.missing.empty();
        set_version_mode(p, int(i), pp.unchanged ? VersionMode::New : VersionMode::Update);
        if (pp.unchanged) pp.mode = VersionMode::Update;  // resta collegata, ma non si importa
        pp.include = !pp.unchanged;
    }
}

void Catalog::set_version_mode(Proposal& p, int package, VersionMode mode, const std::string& variant) const {
    if (package < 0 || std::size_t(package) >= p.packages.size()) return;
    auto& pp = p.packages[std::size_t(package)];
    if (!pp.base) mode = VersionMode::New;
    pp.mode = mode;
    pp.variant = variant;
    // I file già nel catalogo: in una nuova versione si condividono, in una libreria nuova si lasciano fuori
    bool any = false;
    for (auto& f : p.files) {
        if (f.package != package) continue;
        if (f.already && (f.role == Role::Sounds || f.role == Role::Document)) f.include = mode != VersionMode::New;
        any = any || (f.include && f.role == Role::Sounds);
    }
    pp.include = any;
}

std::vector<const PackageRec*> Catalog::versions(int id) const {
    std::vector<const PackageRec*> v;
    const auto* p = package(id);
    if (!p) return v;
    for (const auto& q : packages_)
        if (q.line_id() == p->line_id()) v.push_back(&q);
    std::sort(v.begin(), v.end(), [](const PackageRec* a, const PackageRec* b) { return a->id > b->id; });
    return v;
}

void Catalog::make_current(int id) {
    const auto* p = package(id);
    if (!p || p->current()) return;
    const int line = p->line_id();
    for (auto& q : packages_)
        if (q.line_id() == line) q.replaced_by = q.id == id ? 0 : (q.current() ? id : q.replaced_by);
    recount();
    save();
}

void Catalog::set_note(int id, const std::string& note) {
    for (auto& q : packages_)
        if (q.id == id) q.note = note;
    save();
}

void Catalog::remove_line(int id) {
    std::vector<int> ids;
    for (const auto* q : versions(id)) ids.push_back(q->id);
    for (int i : ids) remove_package(i);
}

std::size_t Catalog::rekey(const Progress& progress) {
    Catalog updated = *this;
    std::size_t skipped = 0;
    std::map<std::string, std::string> renamed;  // impronta vecchia -> nuova
    std::size_t done = 0;
    for (const auto& f : updated.files_) {
        ++done;
        if (f.role != Role::Sounds) continue;
        if (progress && !progress(done, updated.files_.size(), f.archived)) return skipped;
        // File fuori dall'archivio, mancante o illeggibile: si salta (le sue impronte restano quelle di
        // prima) e lo si conta; il resto del catalogo si aggiorna comunque.
        FileInfo info;
        try {
            if (!inside_archive(updated.root_, f.archived)) throw FormatError(msg("file.cannot_open", f.archived));
            info = analyze(read_path(updated.root_ / from_utf8(f.archived)), utf8(from_utf8(f.archived).filename()));
        } catch (const std::exception&) {
            ++skipped;
            continue;
        }
        for (auto& s : updated.sounds_) {
            if (s.file != f.id || s.index < 0 || std::size_t(s.index) >= info.voices.size()) continue;
            char kb[17];
            std::snprintf(kb, sizeof kb, "%016llx", static_cast<unsigned long long>(sound_hash(info.voices[std::size_t(s.index)].voice)));
            if (s.key != kb) renamed[s.key] = kb;
            s.key = kb;
        }
    }
    // Metadati sulle nuove impronte: preferito se lo era una delle copie, valutazione più alta, commenti uniti
    std::map<std::string, Meta> meta;
    for (const auto& [k, m] : updated.meta_) {
        auto it = renamed.find(k);
        auto& d = meta[it == renamed.end() ? k : it->second];
        d.favorite = d.favorite || m.favorite;
        d.rating = std::max(d.rating, m.rating);
        if (!m.comment.empty() && d.comment.find(m.comment) == std::string::npos)
            d.comment = d.comment.empty() ? m.comment : d.comment + "\n" + m.comment;
    }
    updated.meta_ = std::move(meta);
    updated.recount();
    updated.needs_rekey_ = false;
    updated.save();
    *this = std::move(updated);
    return skipped;
}

void Catalog::index_sounds(const FileRec& f, const FileInfo& info) {
    for (std::size_t i = 0; i < info.voices.size(); ++i) {
        const auto& v = info.voices[i];
        SoundRec s;
        s.file = f.id;
        s.index = int(i);
        s.where = v.where;
        s.name = v.voice.name();
        while (!s.name.empty() && s.name.back() == ' ') s.name.pop_back();
        s.main = v.voice.data().size() > 13 ? v.voice.data()[12] : 0;
        s.sub = v.voice.data().size() > 13 ? v.voice.data()[13] : 0;
        char kb[17];
        std::snprintf(kb, sizeof kb, "%016llx", static_cast<unsigned long long>(sound_hash(v.voice)));
        s.key = kb;
        s.exact = content_hash(v.voice.data());
        s.converted = v.converted;
        s.empty = is_empty_voice(v.voice);
        if (!s.empty) ++copies_[s.key];
        sounds_.push_back(std::move(s));
    }
}

ImportResult Catalog::import(const Proposal& p, const Progress& progress) {
    ImportResult r;
    std::map<int, int> pkg_id;  // indice nella proposta -> id
    std::map<std::string, std::string> stored;  // hash -> percorso archiviato (in questa importazione)
    std::size_t total = 0, done = 0;
    for (const auto& f : p.files) total += f.include && p.packages[std::size_t(f.package)].include ? 1 : 0;
    // Cartelle già usate, confrontate senza maiuscole (31/12/2026: "VOICES" di una libreria e "Voices" di
    // un'altra finivano nella stessa cartella su Windows). Anche una cartella rimasta sul disco è occupata.
    std::set<std::string> used_folders;
    for (const auto& pk : packages_) used_folders.insert(path_key(pk.folder));
    auto folder_taken = [&](const std::string& folder) {
        std::error_code ec;
        return used_folders.count(path_key(folder)) > 0 || fs::exists(root_ / from_utf8(folder), ec);
    };

    for (const auto& f : p.files) {
        const auto& pp = p.packages[std::size_t(f.package)];
        if (!f.include || !pp.include) {
            ++r.excluded;
            continue;
        }
        if (progress && !progress(done, total, f.rel)) {
            r.cancelled = true;
            break;
        }
        ++done;
        const PackageRec* basePkg = pp.mode != VersionMode::New && pp.base ? package(pp.base) : nullptr;
        if (!pkg_id.count(f.package)) {
            PackageRec rec;
            rec.id = next_package_++;
            rec.name = pp.name;
            if (basePkg && pp.mode == VersionMode::Variant) {
                if (!pp.variant.empty()) rec.name = pp.variant;
                rec.kind = "variant";
                rec.derived = basePkg->line_id();
            } else if (basePkg) {
                rec.kind = "update";
                rec.line = basePkg->line_id();
            }
            std::string folder = "packages/" + safe_name(pp.name);
            for (int n = 2; folder_taken(folder); ++n) folder = "packages/" + safe_name(pp.name) + " (" + std::to_string(n) + ")";
            used_folders.insert(path_key(folder));
            rec.folder = folder;
            rec.source = utf8(p.root / from_utf8(pp.folder));
            rec.added = today();
            packages_.push_back(rec);
            pkg_id[f.package] = rec.id;
            if (basePkg) r.versions.push_back(rec.id);
            ++r.packages;
        }
        const int pid = pkg_id[f.package];
        const auto& prec = *package(pid);
        if (!f.hash.empty() && has_file(f.hash) && !stored.count(f.hash)) {
            if (!basePkg) {
                ++r.duplicates;  // già nell'archivio da un'importazione precedente
                continue;
            }
            // Nuova versione (ARC-81): il file identico già nell'archivio si condivide
            try {
                FileRec rec;
                for (const auto& g : files_)
                    if (g.hash == f.hash) {
                        rec = g;
                        break;
                    }
                rec.id = next_file_++;
                rec.package = pid;
                rec.original = utf8(f.path);
                if (!inside_archive(root_, rec.archived)) throw FormatError(msg("file.cannot_open", rec.archived));
                Bytes data;
                if (rec.role == Role::Sounds) {
                    PhaseTimer t(r.times.read);
                    data = read_path(root_ / from_utf8(rec.archived));
                }
                files_.push_back(rec);
                ++r.files;
                if (rec.role == Role::Sounds) {
                    FileInfo info;
                    {
                        PhaseTimer t(r.times.analyze);
                        info = analyze(data, utf8(f.path.filename()));
                    }
                    const auto before = sounds_.size();
                    {
                        PhaseTimer t(r.times.index);
                        index_sounds(files_.back(), info);
                    }
                    r.sounds += int(sounds_.size() - before);
                } else if (rec.role == Role::Document) {
                    ++r.documents;
                }
            } catch (const FormatError& e) {
                r.errors.push_back(e.message());
            }
            continue;
        }
        try {
            FileRec rec;
            rec.id = next_file_++;
            rec.package = pid;
            rec.original = utf8(f.path);
            rec.hash = f.hash;
            rec.size = f.size;
            rec.role = f.role;
            rec.compat = f.compat;
            rec.model = f.model;
            Bytes data;
            {
                PhaseTimer t(r.times.read);
                data = read_path(f.path);
            }
            if (rec.hash.empty()) {
                PhaseTimer t(r.times.hash);
                rec.hash = content_hash(data);
            }
            if (auto it = stored.find(rec.hash); it != stored.end()) {
                rec.archived = it->second;  // identico a un file di questa importazione: salvato una volta (ARC-77)
                ++r.duplicates;
            } else {
                std::string inside = f.rel;
                if (!pp.folder.empty() && inside.rfind(pp.folder + "/", 0) == 0) {
                    inside = inside.substr(pp.folder.size() + 1);
                } else if (auto slash = inside.find('/'); slash != std::string::npos && !pp.folder.empty()) {
                    inside = inside.substr(slash + 1);  // documento fuori dalla cartella scesa del pacchetto
                }
                rec.archived = prec.folder + "/" + inside;
                if (!safe_archive_path(rec.archived))
                    throw FormatError(msg("file.cannot_write", rec.archived));
                PhaseTimer copying(r.times.copy);
                const auto dest = root_ / from_utf8(rec.archived);
                std::error_code ec;
                fs::create_directories(dest.parent_path(), ec);
                if (ec || !inside_archive(root_, rec.archived))
                    throw FormatError(msg("file.cannot_write", utf8(dest)));
                std::ofstream out(dest, std::ios::binary | std::ios::trunc);
                out.write(reinterpret_cast<const char*>(data.data()), std::streamsize(data.size()));
                if (!out) throw FormatError(msg("file.cannot_write", utf8(dest)));
                stored[rec.hash] = rec.archived;
            }
            files_.push_back(rec);
            ++r.files;
            if (rec.role == Role::Sounds) {
                FileInfo info;
                {
                    PhaseTimer t(r.times.analyze);
                    info = analyze(data, utf8(f.path.filename()));
                }
                const auto before = sounds_.size();
                {
                    PhaseTimer t(r.times.index);
                    index_sounds(files_.back(), info);
                }
                r.sounds += int(sounds_.size() - before);
            } else if (rec.role == Role::Document) {
                ++r.documents;
            }
        } catch (const FormatError& e) {
            r.errors.push_back(e.message());
        }
    }
    std::optional<PhaseTimer> tidy(std::in_place, r.times.packages);
    // Una libreria senza suoni non resta nel catalogo (31/12/2026): se nessun file di suoni è entrato
    // (tutti già nel catalogo, o non letti) si tolgono anche i documenti copiati e la sua cartella
    for (auto it = pkg_id.begin(); it != pkg_id.end();) {
        const int pid = it->second;
        const bool hasSounds = std::any_of(files_.begin(), files_.end(),
                                           [&](const FileRec& f) { return f.package == pid && f.role == Role::Sounds; });
        if (hasSounds) {
            ++it;
            continue;
        }
        for (const auto& f : files_)
            if (f.package == pid) {
                --r.files;
                if (f.role == Role::Document) --r.documents;
            }
        remove_package(pid);
        --r.packages;
        std::erase(r.versions, pid);
        it = pkg_id.erase(it);
    }
    tidy.reset();
    std::optional<PhaseTimer> versions(std::in_place, r.times.versions);
    // Versioni (ARC-81): differenze con la versione di partenza; un aggiornamento la sostituisce
    for (const auto& [index, pid] : pkg_id) {
        const auto& pp = p.packages[std::size_t(index)];
        if (pp.mode == VersionMode::New || !pp.base || !package(pp.base)) continue;
        // Per nome, le impronte distinte: un file in più con gli stessi suoni (un altro formato, una copia)
        // non è un cambiamento (30/12/2026: contando le copie, una libreria reimportata dava 255 cambiati)
        auto names = [&](int pkg) {
            std::map<std::string, std::set<std::string>> m;
            std::set<int> ids;
            for (const auto& f : files_)
                if (f.package == pkg) ids.insert(f.id);
            for (const auto& s : sounds_)
                if (!s.empty && ids.count(s.file)) m[s.name].insert(s.key);
            return m;
        };
        const auto before = names(pp.base), after = names(pid);
        // Per nome: cambiato se un suono di prima non c'è più e al suo posto ce n'è uno nuovo; aggiunto se
        // c'è un suono nuovo e quelli di prima restano (un altro file con un suono omonimo); tolto se non
        // resta nessuno dei suoni di prima e non ne arriva uno nuovo
        VersionChanges ch;
        const std::set<std::string> none;
        std::set<std::string> all;
        for (const auto& [n, keys] : before) all.insert(n);
        for (const auto& [n, keys] : after) all.insert(n);
        for (const auto& n : all) {
            const auto b = before.find(n), a = after.find(n);
            const auto& kb = b == before.end() ? none : b->second;
            const auto& ka = a == after.end() ? none : a->second;
            const bool gone = std::any_of(kb.begin(), kb.end(), [&](const std::string& k) { return !ka.count(k); });
            const bool fresh = std::any_of(ka.begin(), ka.end(), [&](const std::string& k) { return !kb.count(k); });
            if (gone && fresh) ch.changed.push_back(n);
            else if (fresh) ch.added.push_back(n);
            else if (gone) ch.removed.push_back(n);
        }
        ch.missing = pp.missing;
        for (auto& q : packages_) {
            if (q.id == pid) q.changes = std::move(ch);
        }
        if (pp.mode == VersionMode::Update)
            for (auto& q : packages_)
                if (q.id == pp.base || (q.current() && q.line_id() == package(pp.base)->line_id() && q.id != pid)) q.replaced_by = pid;
    }
    recount();
    versions.reset();
    {
        PhaseTimer t(r.times.save);
        save();
    }
    return r;
}

void Catalog::remove_package(int id) {
    std::set<int> gone;
    for (const auto& f : files_)
        if (f.package == id) gone.insert(f.id);
    for (const auto& f : files_) {
        if (!gone.count(f.id)) continue;
        bool shared = std::any_of(files_.begin(), files_.end(),
                                  [&](const FileRec& g) { return !gone.count(g.id) && g.archived == f.archived; });
        if (!shared) {
            std::error_code ec;
            fs::remove(root_ / from_utf8(f.archived), ec);
        }
    }
    std::erase_if(sounds_, [&](const SoundRec& s) { return gone.count(s.file) > 0; });
    std::erase_if(files_, [&](const FileRec& f) { return gone.count(f.id) > 0; });
    if (auto* p = package(id)) {
        // Toglie le cartelle rimaste vuote; i file condivisi con altri pacchetti restano.
        std::error_code ec;
        const auto dir = root_ / from_utf8(p->folder);
        std::vector<fs::path> dirs;
        for (fs::recursive_directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec))
            if (it->is_directory(ec)) dirs.push_back(it->path());
        std::sort(dirs.rbegin(), dirs.rend());
        for (const auto& d : dirs) fs::remove(d, ec);  // remove() non cancella cartelle non vuote
        fs::remove(dir, ec);
    }
    // Versioni (ARC-81): senza la versione attuale, torna attuale la più recente rimasta
    int line = 0;
    bool wasCurrent = false;
    if (const auto* p = package(id)) {
        line = p->line_id();
        wasCurrent = p->current();
    }
    std::erase_if(packages_, [&](const PackageRec& p) { return p.id == id; });
    if (line) {
        PackageRec* newest = nullptr;
        PackageRec* cur = nullptr;
        for (auto& q : packages_)
            if (q.line_id() == line) {
                if (!newest || q.id > newest->id) newest = &q;
                if (q.current()) cur = &q;
            }
        if (wasCurrent && !cur && newest) cur = newest;
        for (auto& q : packages_)
            if (q.line_id() == line) q.replaced_by = &q == cur ? 0 : (q.replaced_by == id || q.current() ? (cur ? cur->id : 0) : q.replaced_by);
    }
    recount();
    save();
}

std::optional<Patch> Catalog::sound_patch(const SoundRec& s) const {
    const FileRec* f = file(s.file);
    if (!f || !inside_archive(root_, f->archived)) return std::nullopt;
    try {
        const fs::path path = root_ / from_utf8(f->archived);
        // la chiave comprende dimensione e data: un file rimpiazzato nell'archivio si rilegge
        std::error_code ec;
        const auto size = fs::file_size(path, ec);
        const auto when = static_cast<long long>(fs::last_write_time(path, ec).time_since_epoch().count());  // su macOS il contatore non è un long long
        const std::string key = utf8(path) + '|' + std::to_string(static_cast<unsigned long long>(size)) + '|' + std::to_string(when);
        std::shared_ptr<const FileInfo> info;
        {
            std::lock_guard<std::mutex> lock(last_->m);
            if (last_->info && last_->path == key) info = last_->info;
        }
        if (!info) {
            Bytes data = read_path(path);
            info = std::make_shared<const FileInfo>(analyze(data, utf8(from_utf8(f->archived).filename())));
            std::lock_guard<std::mutex> lock(last_->m);
            last_->path = key;
            last_->info = info;
        }
        if (s.index < 0 || std::size_t(s.index) >= info->voices.size()) return std::nullopt;
        return info->voices[std::size_t(s.index)].voice;
    } catch (const FormatError&) {
        return std::nullopt;
    }
}

Meta Catalog::meta(const std::string& key) const {
    auto it = meta_.find(key);
    return it == meta_.end() ? Meta{} : it->second;
}

void Catalog::set_meta(const std::string& key, const Meta& m) {
    if (m.empty()) meta_.erase(key);
    else meta_[key] = m;
    save();
}


// ---- Consolidamento e cestino (ARC-45, 15/12/2026) ----

namespace {

constexpr const char* kTrash = ".trash";
constexpr const char* kTrashIndex = "trash.idx";
constexpr const char* kTrashHeader = "S90ES-ARCHITECT-TRASH\t1";

// Giorni dall'epoca di una data AAAA-MM-GG (vuoto se non valida)
std::optional<int> day_number(const std::string& d) {
    int y = 0, m = 0, g = 0;
    if (std::sscanf(d.c_str(), "%d-%d-%d", &y, &m, &g) != 3) return std::nullopt;
    const std::chrono::year_month_day ymd{std::chrono::year{y}, std::chrono::month{unsigned(m)}, std::chrono::day{unsigned(g)}};
    if (!ymd.ok()) return std::nullopt;
    return int(std::chrono::sys_days{ymd}.time_since_epoch().count());
}

// Sposta un file creando le cartelle; se rename non riesce (altro disco) copia e cancella
bool move_file(const fs::path& from, const fs::path& to) {
    std::error_code ec;
    fs::create_directories(to.parent_path(), ec);
    fs::rename(from, to, ec);
    if (!ec) return true;
    ec.clear();
    fs::copy_file(from, to, fs::copy_options::overwrite_existing, ec);
    if (ec) return false;
    fs::remove(from, ec);
    return true;
}

// Toglie le cartelle rimaste vuote risalendo fino alla radice (esclusa); restituisce quelle tolte
std::vector<std::string> prune_empty(const fs::path& root, fs::path dir) {
    std::vector<std::string> gone;
    std::error_code ec;
    while (!dir.empty() && dir != root && dir.lexically_relative(root).native().find(fs::path("..").native()) != 0) {
        if (!fs::is_directory(dir, ec) || !fs::is_empty(dir, ec) || ec) break;
        fs::remove(dir, ec);
        if (ec) break;
        auto rel = utf8(dir.lexically_relative(root));
        std::replace(rel.begin(), rel.end(), '\\', '/');
        gone.push_back(std::move(rel));
        dir = dir.parent_path();
    }
    return gone;
}

}  // namespace

std::vector<RedundantGroup> Catalog::redundant() const {
    // Le versioni e le varianti di una libreria condividono di proposito i file identici (ARC-81)
    std::map<int, int> members;
    for (const auto& p : packages_) ++members[p.line_id()];
    std::set<int> versioned;
    for (const auto& p : packages_)
        if (members[p.line_id()] > 1 || p.derived) versioned.insert(p.id);
    for (const auto& p : packages_)
        if (p.derived)
            for (const auto& q : packages_)
                if (q.line_id() == p.derived) versioned.insert(q.id);
    std::map<std::string, std::vector<const FileRec*>> by;
    for (const auto& f : files_)
        if (f.role != Role::Document && !f.hash.empty() && !versioned.count(f.package)) by[f.hash].push_back(&f);
    auto docs = [&](int pkg) { return int(documents(pkg).size()); };
    auto added = [&](int pkg) { const auto* p = package(pkg); return p ? p->added : std::string(); };
    std::vector<RedundantGroup> out;
    for (auto& [hash, v] : by) {
        if (v.size() < 2) continue;
        // Si tiene: il pacchetto con più documenti, poi quello importato prima, poi il primo nell'indice
        std::stable_sort(v.begin(), v.end(), [&](const FileRec* a, const FileRec* b) {
            if (docs(a->package) != docs(b->package)) return docs(a->package) > docs(b->package);
            if (added(a->package) != added(b->package)) return added(a->package) < added(b->package);
            return a->id < b->id;
        });
        RedundantGroup g;
        g.hash = hash;
        g.keep = v.front()->id;
        for (const auto* f : v) g.files.push_back(f->id);
        out.push_back(std::move(g));
    }
    return out;
}

TrashResult Catalog::consolidate(const std::vector<int>& file_ids, const std::string& now) {
    TrashResult r;
    std::set<int> gone(file_ids.begin(), file_ids.end());
    std::erase_if(gone, [&](int id) { return !file(id); });
    if (gone.empty()) return r;
    // Documenti di un pacchetto che resta senza altri file: lo seguono se un documento identico resta altrove
    std::set<int> touched;
    for (int id : gone) touched.insert(file(id)->package);
    for (int pkg : touched) {
        const bool onlyDocs = std::none_of(files_.begin(), files_.end(), [&](const FileRec& f) {
            return f.package == pkg && f.role != Role::Document && !gone.count(f.id);
        });
        if (!onlyDocs) continue;
        for (const auto& d : files_) {
            if (d.package != pkg || d.role != Role::Document || gone.count(d.id)) continue;
            const bool elsewhere = std::any_of(files_.begin(), files_.end(), [&](const FileRec& f) {
                return f.package != pkg && f.hash == d.hash && !gone.count(f.id);
            });
            if (elsewhere) gone.insert(d.id);
        }
    }
    // Cartella del cestino: data e ora, unica
    std::string id = now;
    for (char& ch : id)
        if (ch == ' ' || ch == ':') ch = ch == ' ' ? '_' : '-';
    std::error_code ec;
    fs::path batch = root_ / kTrash / id;
    for (int n = 2; fs::exists(batch, ec); ++n) batch = root_ / kTrash / (id + "_" + std::to_string(n));
    fs::create_directories(batch, ec);  // «files» solo se si sposta davvero qualcosa
    if (ec) {
        r.errors.push_back(utf8(batch) + ": " + ec.message());
        return r;
    }
    r.batch = utf8(batch.filename());
    std::ostringstream o;
    o << kTrashHeader << "\n" << "D\t" << now.substr(0, 10) << "\n";
    // File fisici: si spostano solo quelli che nessun'altra voce dell'indice usa
    std::set<std::string> moved;
    std::set<fs::path> dirs;
    for (const auto& f : files_) {
        if (!gone.count(f.id)) continue;
        write_file(o, f);
        ++r.files;
        const bool used = std::any_of(files_.begin(), files_.end(), [&](const FileRec& g) { return !gone.count(g.id) && g.archived == f.archived; });
        if (used || moved.count(f.archived)) continue;
        const auto from = root_ / from_utf8(f.archived);
        if (!fs::exists(from, ec)) continue;
        if (move_file(from, batch / "files" / from_utf8(f.archived))) {
            moved.insert(f.archived);
            o << "R\t" << esc(f.archived) << "\n";
            dirs.insert(from.parent_path());
            ++r.moved;
        } else {
            r.errors.push_back(f.archived);
        }
    }
    for (const auto& s : sounds_)
        if (gone.count(s.file)) {
            write_sound(o, s);
            ++r.sounds;
        }
    std::erase_if(sounds_, [&](const SoundRec& s) { return gone.count(s.file) > 0; });
    std::erase_if(files_, [&](const FileRec& f) { return gone.count(f.id) > 0; });
    // Pacchetti rimasti senza file
    for (int pkg : touched) {
        const bool empty = std::none_of(files_.begin(), files_.end(), [&](const FileRec& f) { return f.package == pkg; });
        if (!empty) continue;
        if (const auto* p = package(pkg)) {
            write_package(o, *p);
            dirs.insert(root_ / from_utf8(p->folder));
            ++r.packages;
        }
        std::erase_if(packages_, [&](const PackageRec& p) { return p.id == pkg; });
    }
    for (const auto& d : dirs)
        for (auto& g : prune_empty(root_, d)) r.folders.push_back(std::move(g));
    std::sort(r.folders.begin(), r.folders.end());
    r.folders.erase(std::unique(r.folders.begin(), r.folders.end()), r.folders.end());
    for (const auto& g : r.folders) o << "G\t" << esc(g) << "\n";
    const auto text = o.str();
    write_atomic(batch / kTrashIndex, ByteView(reinterpret_cast<const std::uint8_t*>(text.data()), text.size()), false);
    recount();
    save();
    return r;
}

std::vector<TrashBatch> Catalog::trash() const {
    std::vector<TrashBatch> out;
    std::error_code ec;
    const auto dir = root_ / kTrash;
    if (!fs::is_directory(dir, ec)) return out;
    for (const auto& e : fs::directory_iterator(dir, ec)) {
        if (!e.is_directory(ec)) continue;
        std::ifstream in(e.path() / kTrashIndex, std::ios::binary);
        std::string line;
        if (!in || !std::getline(in, line)) continue;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line != kTrashHeader) continue;
        TrashBatch b;
        b.id = utf8(e.path().filename());
        std::vector<PackageRec> pk;
        std::vector<FileRec> fl;
        std::vector<SoundRec> sn;
        while (std::getline(in, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (line.empty()) continue;
            const auto v = split_tabs(line);
            try {
                if (v[0] == "D" && v.size() >= 2) b.date = v[1];
                else if (v[0] == "R" && v.size() >= 2) ++b.moved;
                else if (v[0] == "G" && v.size() >= 2) b.folders.push_back(v[1]);
                else parse_record(v, pk, fl, sn);
            } catch (const std::exception&) {
            }
        }
        b.files = int(fl.size());
        b.sounds = int(sn.size());
        b.packages = int(pk.size());
        for (const auto& f : fl) b.paths.push_back(f.archived);
        for (const auto& f : fs::recursive_directory_iterator(e.path() / "files", ec))
            if (f.is_regular_file(ec)) b.bytes += f.file_size(ec);
        out.push_back(std::move(b));
    }
    std::sort(out.begin(), out.end(), [](const TrashBatch& a, const TrashBatch& b) { return a.id > b.id; });
    return out;
}

TrashResult Catalog::restore(const std::string& batchId) {
    TrashResult r;
    r.batch = batchId;
    if (batchId.empty() || batchId.find('/') != std::string::npos || batchId.find('\\') != std::string::npos || batchId == ".." || batchId == ".")
        return r;
    const auto batch = root_ / kTrash / from_utf8(batchId);
    std::ifstream in(batch / kTrashIndex, std::ios::binary);
    std::string line;
    if (!in || !std::getline(in, line)) {
        r.errors.push_back(batchId);
        return r;
    }
    std::vector<PackageRec> pk;
    std::vector<FileRec> fl;
    std::vector<SoundRec> sn;
    std::vector<std::string> paths;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) continue;
        const auto v = split_tabs(line);
        try {
            if (v[0] == "R" && v.size() >= 2) {
                if (safe_archive_path(v[1])) paths.push_back(v[1]);
            } else {
                parse_record(v, pk, fl, sn);
            }
        } catch (const std::exception&) {
        }
    }
    in.close();  // su Windows un file aperto non si cancella: il lotto deve poter sparire alla fine
    // I file tornano al loro posto (le cartelle si ricreano); un file diverso già lì non si sovrascrive
    std::error_code ec;
    for (const auto& rel : paths) {
        const auto from = batch / "files" / from_utf8(rel), to = root_ / from_utf8(rel);
        if (fs::exists(to, ec)) {
            if (content_hash(read_path(to)) != content_hash(read_path(from))) r.errors.push_back(rel);
            continue;
        }
        if (move_file(from, to)) ++r.moved;
        else r.errors.push_back(rel);
    }
    if (!r.errors.empty()) {
        save();
        return r;  // il lotto resta nel cestino: si può riprovare
    }
    // Pacchetti: lo stesso (stessa cartella) se c'è ancora, altrimenti di nuovo, con un numero libero
    std::map<int, int> pkgMap, fileMap;
    for (const auto& p : pk) {
        const auto it = std::find_if(packages_.begin(), packages_.end(), [&](const PackageRec& q) { return q.folder == p.folder; });
        if (it != packages_.end()) {
            pkgMap[p.id] = it->id;
            continue;
        }
        PackageRec q = p;
        if (package(q.id)) q.id = next_package_;
        next_package_ = std::max(next_package_, q.id + 1);
        pkgMap[p.id] = q.id;
        packages_.push_back(q);
        ++r.packages;
    }
    for (const auto& f : fl) {
        FileRec g = f;
        if (auto it = pkgMap.find(g.package); it != pkgMap.end()) g.package = it->second;
        if (!package(g.package)) continue;  // pacchetto non più presente e non nel lotto
        if (file(g.id)) g.id = next_file_;
        next_file_ = std::max(next_file_, g.id + 1);
        fileMap[f.id] = g.id;
        files_.push_back(g);
        ++r.files;
    }
    for (const auto& s : sn) {
        auto it = fileMap.find(s.file);
        if (it == fileMap.end()) continue;
        SoundRec t = s;
        t.file = it->second;
        sounds_.push_back(t);
        ++r.sounds;
    }
    recount();
    save();
    fs::remove_all(batch, ec);
    return r;
}

int Catalog::purge_trash(int days, const std::string& today) {
    const auto now = day_number(today);
    if (!now || days < 1) return 0;
    int n = 0;
    std::error_code ec;
    for (const auto& b : trash()) {
        const auto d = day_number(b.date);
        if (!d || *now - *d < days) continue;
        fs::remove_all(root_ / kTrash / from_utf8(b.id), ec);
        if (!ec) ++n;
    }
    return n;
}

void Catalog::empty_trash() {
    std::error_code ec;
    fs::remove_all(root_ / kTrash, ec);
}

// ---- Controllo del catalogo (ARC-80) ----

IntegrityReport Catalog::check() const { return check_integrity(root_, files_); }

IntegrityReport check_integrity(const fs::path& root_, const std::vector<FileRec>& files_) {
    IntegrityReport r;
    std::error_code ec;
    std::set<std::string> known;
    for (const auto& f : files_) {
        known.insert(path_key(f.archived));  // come Windows: VOICES e Voices sono la stessa cartella
        const fs::path p = root_ / from_utf8(f.archived);
        if (!fs::exists(p, ec)) {
            r.missing.push_back(f.id);
        } else if (f.size && fs::file_size(p, ec) != f.size && !ec) {
            r.changed.push_back(f.id);
        }
    }
    // File che l'indice non conosce: nelle sottocartelle (in cima ci sono indice e collezioni), fuori dal cestino
    for (auto it = fs::recursive_directory_iterator(root_, fs::directory_options::skip_permission_denied, ec);
         !ec && it != fs::recursive_directory_iterator(); it.increment(ec)) {
        const fs::path rel = it->path().lexically_relative(root_);
        const std::string first = utf8(*rel.begin());
        if (!first.empty() && first[0] == '.') {
            if (it->is_directory(ec)) it.disable_recursion_pending();
            continue;
        }
        if (!it->is_regular_file(ec) || std::distance(rel.begin(), rel.end()) < 2) continue;
        std::string name = utf8(rel);
        std::replace(name.begin(), name.end(), '\\', '/');
        if (!known.count(path_key(name))) r.strays.push_back(name);
    }
    std::sort(r.strays.begin(), r.strays.end());
    return r;
}

int Catalog::relink(const fs::path& folder, const Progress& progress) {
    const auto rep = check();
    std::map<std::string, std::vector<const FileRec*>> wanted;  // impronta → file da rimettere
    for (const int id : rep.missing)
        if (const auto* f = file(id)) wanted[f->hash].push_back(f);
    for (const int id : rep.changed)
        if (const auto* f = file(id)) wanted[f->hash].push_back(f);
    if (wanted.empty()) return 0;
    std::set<std::uintmax_t> sizes;
    for (const auto& [h, v] : wanted)
        for (const auto* f : v) sizes.insert(f->size);
    std::vector<fs::path> candidates;
    std::error_code ec;
    for (auto it = fs::recursive_directory_iterator(folder, fs::directory_options::skip_permission_denied, ec);
         !ec && it != fs::recursive_directory_iterator(); it.increment(ec))
        if (it->is_regular_file(ec) && sizes.count(it->file_size(ec))) candidates.push_back(it->path());
    int put = 0;
    for (std::size_t i = 0; i < candidates.size() && !wanted.empty(); ++i) {
        if (progress && !progress(i, candidates.size(), utf8(candidates[i].filename()))) break;
        Bytes data;
        try {
            data = read_path(candidates[i]);
        } catch (const std::exception&) {
            continue;
        }
        const auto hit = wanted.find(content_hash(ByteView(data.data(), data.size())));
        if (hit == wanted.end()) continue;
        for (const auto* f : hit->second) {
            const fs::path to = root_ / from_utf8(f->archived);
            fs::create_directories(to.parent_path(), ec);
            write_atomic(to, ByteView(data.data(), data.size()), false);
            if (fs::exists(to, ec)) ++put;
        }
        wanted.erase(hit);
    }
    return put;
}

}  // namespace s90es::catalog

