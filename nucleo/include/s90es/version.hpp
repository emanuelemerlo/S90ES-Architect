#pragma once
// Versioni dell'applicazione (Semantic Versioning 2.0): confronto e scelta della release più recente.
// Usato dal controllo degli aggiornamenti (specifica 13).
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace s90es::version {

struct Version {
    int major = 0, minor = 0, patch = 0;
    std::vector<std::string> pre;   // identificatori di pre-rilascio ("beta", "1"); vuoto = versione finale
    bool prerelease() const { return !pre.empty(); }
};

// "1.0.0-beta.1", con o senza "v" davanti; i metadati di build ("+…") si ignorano. Nessun valore se non è valida.
std::optional<Version> parse(std::string_view text);

// Negativo, zero o positivo come a < b, a == b, a > b (regole di precedenza di SemVer)
int compare(const Version& a, const Version& b);

struct Release {
    std::string tag;     // "v1.0.0-beta.2"
    bool prerelease = false;
    bool draft = false;
};

// La release più recente più nuova di `current`, tra quelle ammesse dal canale
// (preview: anche beta e RC). Restituisce l'indice in `releases`, o nessun valore.
std::optional<std::size_t> newest(const std::vector<Release>& releases, const Version& current, bool preview);

}  // namespace s90es::version
