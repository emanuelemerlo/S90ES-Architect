// Strumento a riga di comando per provare il nucleo.
//   s90es-tool info <file>     tipo, modello, voci
//   s90es-tool scan <cartella> classificazione e suoni distinti (come tools/scan_collection.py)
//   s90es-tool list <cartella> classe, modello e motivo per ogni file
#include "s90es/catalog.hpp"
#include "s90es/detect.hpp"
#include "s90es/params.hpp"

#include <algorithm>
#include <cstdlib>

#include <filesystem>
#include <iostream>
#include <map>
#include <set>

namespace fs = std::filesystem;
using namespace s90es;

static int info(const std::string& path) {
    auto b = read_file(path);
    auto r = analyze(b, fs::path(path).filename().string());
    std::cout << to_string(r.compat) << "  " << r.model << "  " << english(r.note) << "\n";
    for (const auto& v : r.voices) {
        std::cout << "  " << v.where << "  " << v.voice.name();
        if (v.conversion.changed()) {
            std::cout << "  [Element spenti:";
            for (int e : v.conversion.disabled_elements) std::cout << ' ' << e;
            std::cout << "]";
        }
        std::cout << "\n";
    }
    return 0;
}

static int scan(const std::string& root) {
    std::map<Compatibility, std::pair<int, int>> classes;  // file, voci
    std::set<std::uint64_t> distinct;
    int voices = 0;
    for (const auto& e : fs::recursive_directory_iterator(root)) {
        if (!e.is_regular_file()) continue;
        auto r = analyze(read_file(e.path().string()), e.path().filename().string());
        auto& c = classes[r.compat];
        c.first++;
        c.second += int(r.voices.size());
        for (const auto& v : r.voices) {
            auto n = v.voice.name();
            if (n.empty() || n == "Init Voice" || n == "----------") continue;
            ++voices;
            distinct.insert(sound_hash(v.voice));
        }
    }
    for (const auto& [k, v] : classes)
        std::cout << to_string(k) << ": " << v.first << " file, " << v.second << " voci\n";
    std::cout << "Voci lette (escluse le vuote): " << voices << ", suoni distinti: " << distinct.size() << "\n";
    return 0;
}

static int list(const std::string& root) {
    for (const auto& e : fs::recursive_directory_iterator(root)) {
        if (!e.is_regular_file()) continue;
        auto r = analyze(read_file(e.path().string()), e.path().filename().string());
        std::cout << int(r.compat) << "\t" << fs::relative(e.path(), root).string() << "\t" << r.model << "\t"
                  << english(r.note) << "\n";
    }
    return 0;
}

// Voci con lo stesso nome ma impronte diverse: quali byte le distinguono (per capire i "duplicati")
static int dups(const std::string& root) {
    std::map<std::string, std::map<std::uint64_t, std::pair<Patch, std::string>>> byName;
    const char* watch = std::getenv("DUPS_OFFSET");
    const long wo = watch ? std::atol(watch) : -1;
    for (const auto& e : fs::recursive_directory_iterator(root)) {
        if (!e.is_regular_file()) continue;
        auto r = analyze(read_file(e.path().string()), e.path().filename().string());
        for (const auto& v : r.voices) {
            if (v.voice.kind() != PatchKind::NormalVoice) continue;
            auto n = v.voice.name();
            while (!n.empty() && n.back() == ' ') n.pop_back();
            if (n.empty() || n == "Init Voice") continue;
            byName[n].emplace(sound_hash(v.voice), std::make_pair(v.voice, (v.converted ? std::string("(conv ") : std::string("(")) + e.path().filename().string() + " " + r.model + ")"));
        }
    }
    // Nome del parametro di ogni offset
    std::map<std::size_t, std::string> names_at;
    for (const auto& prm : params::all()) {
        const auto inst = params::instances(prm.area);
        for (int i : inst.empty() ? std::vector<int>{0} : inst) {
            auto o = params::offset(prm, i);
            if (!o || params::patch_kind(prm.area) != PatchKind::NormalVoice) continue;
            for (int b = 0; b < prm.size; ++b) names_at[*o + std::size_t(b)] = std::string(prm.id) + " " + prm.name + (prm.per_instance ? " [" + std::to_string(i + 1) + "]" : "");
        }
    }
    // Per ogni offset: in quanti nomi è l'unico byte diverso / uno dei byte diversi
    std::map<std::size_t, int> any, only;
    std::map<int, int> diffCount;
    std::map<std::string, int> classes;
    int names = 0;
    for (const auto& [n, vs] : byName) {
        if (vs.size() < 2) continue;
        ++names;
        std::vector<Bytes> keys;
        std::vector<std::string> conv;
        std::vector<Bytes> raw;
        for (const auto& [h, p] : vs) { keys.push_back(sound_key(p.first)); conv.push_back(p.second); raw.push_back(p.first.data()); }
        for (std::size_t i = 1; i < keys.size(); ++i) {
            std::vector<std::size_t> d;
            for (std::size_t k = 0; k < keys[0].size() && k < keys[i].size(); ++k)
                if (keys[0][k] != keys[i][k]) d.push_back(k);
            diffCount[std::min<int>(int(d.size()), 50)]++;
            if (wo >= 0 && d.size() <= 3 && std::find(d.begin(), d.end(), std::size_t(wo)) != d.end())
                std::cout << "  " << n << ": " << int(raw[0][wo]) << conv[0] << " vs " << int(raw[i][wo]) << conv[i] << "\n";
            for (auto k : d) any[k]++;
            if (d.size() <= 3) for (auto k : d) only[k]++;
            // Classe della differenza: per parametro
            std::set<std::string> what;
            for (auto k : d) {
                std::string nm = names_at[k];
                std::string cls = (nm.compare(0, 6, "407014") >= 0 && nm.compare(0, 6, "407033") <= 0 && nm.compare(0, 4, "4070") == 0) ? "arpeggio"
                                : nm.find("400001 ") == 0 ? "volume"
                                : nm.find("41xx3E") == 0 ? "AEG sustain time"
                                : nm.find("41xx02") == 0 ? "element group"
                                : "suono";
                what.insert(cls);
            }
            std::string key;
            for (auto& w : what) key += (key.empty() ? "" : " + ") + w;
            classes[key]++;
        }
    }
    std::cout << "Nomi con piu' impronte: " << names << "\n";
    for (auto& [c, n] : classes) std::cout << "  " << n << "  " << c << "\n";
    std::cout << "Byte diversi per coppia (quante coppie):";
    for (auto [k, c] : diffCount) std::cout << " " << k << ":" << c;
    std::cout << "\nByte diversi nelle coppie con al piu' 3 differenze:\n";
    std::vector<std::pair<int, std::size_t>> v;
    for (auto [k, c] : only) v.push_back({c, k});
    std::sort(v.rbegin(), v.rend());
    for (std::size_t i = 0; i < v.size() && i < 25; ++i) std::cout << "  " << v[i].first << "  @" << v[i].second << "  " << names_at[v[i].second] << "\n";
    std::cout << "Byte diversi in tutte le coppie:\n";
    v.clear();
    for (auto [k, c] : any) v.push_back({c, k});
    std::sort(v.rbegin(), v.rend());
    for (std::size_t i = 0; i < v.size() && i < 25; ++i) std::cout << "  " << v[i].first << "  @" << v[i].second << "  " << names_at[v[i].second] << "\n";
    return 0;
}

int main(int argc, char** argv) {
    try {
        if (argc == 3 && std::string(argv[1]) == "info") return info(argv[2]);
        if (argc == 3 && std::string(argv[1]) == "scan") return scan(argv[2]);
        if (argc == 3 && std::string(argv[1]) == "list") return list(argv[2]);
        if (argc == 3 && std::string(argv[1]) == "dups") return dups(argv[2]);
        if (argc == 4 && std::string(argv[1]) == "import") {
            // Importa una cartella nel Catalogo suoni (archivio indicato), con la selezione predefinita.
            namespace c = s90es::catalog;
            auto cat = c::Catalog::open(c::from_utf8(argv[3]));
            auto p = c::scan(c::from_utf8(argv[2]));
            cat.mark_known(p);
            auto r = cat.import(p);
            std::cout << "pacchetti " << r.packages << ", file " << r.files << ", suoni " << r.sounds << ", documenti "
                      << r.documents << ", duplicati " << r.duplicates << ", esclusi " << r.excluded << ", errori " << r.errors.size() << "\n";
            auto show = [](const char* what, const c::PhaseTimes& t) {
                std::cout << what << " (ms): elenco " << t.list << ", lettura " << t.read << ", impronte " << t.hash
                          << ", riconoscimento " << t.analyze << ", copia " << t.copy << ", indice " << t.index
                          << ", pacchetti " << t.packages << ", versioni " << t.versions << ", salvataggio " << t.save << "\n";
            };
            show("scansione", p.times);
            show("importazione", r.times);
            return r.errors.empty() ? 0 : 1;
        }
        std::cerr << "uso: s90es-tool info <file> | scan <cartella> | list <cartella> | import <cartella> <archivio>\n";
        return 2;
    } catch (const std::exception& e) {
        std::cerr << "errore: " << e.what() << "\n";
        return 1;
    }
}
