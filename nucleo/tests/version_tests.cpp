// Confronto delle versioni e scelta della release (specifica 13, aggiornamenti)
#include "s90es/version.hpp"

#include <iostream>

using namespace s90es::version;

namespace {
int checks = 0, failures = 0;
void check(bool ok, const char* what) {
    ++checks;
    if (!ok) {
        ++failures;
        std::cerr << "FALLITO: " << what << "\n";
    }
}
int cmp(const char* a, const char* b) { return compare(*parse(a), *parse(b)); }
}  // namespace

int main() {
    check(parse("v1.0.0-beta.1").has_value(), "tag con v");
    check(parse("1.2.3+build.5").has_value(), "metadati di build");
    check(!parse("1.0").has_value(), "due numeri soli");
    check(!parse("1.0.0-").has_value(), "trattino senza pre-release");
    check(!parse("01.0.0").has_value(), "zero iniziale");
    check(!parse("1.0.0-beta..1").has_value(), "identificatore vuoto");
    // Ordine dell'esempio di SemVer
    const char* order[] = {"1.0.0-alpha", "1.0.0-alpha.1", "1.0.0-alpha.beta", "1.0.0-beta", "1.0.0-beta.2",
                           "1.0.0-beta.11", "1.0.0-rc.1", "1.0.0", "1.0.1", "1.1.0", "2.0.0"};
    for (std::size_t i = 0; i + 1 < std::size(order); ++i) check(cmp(order[i], order[i + 1]) < 0, order[i]);
    check(cmp("v1.0.0-beta.1", "1.0.0-beta.1") == 0, "uguali");
    check(cmp("1.0.0+a", "1.0.0+b") == 0, "build ignorata");

    const std::vector<Release> rel = {
        {"v1.0.0-beta.1", true, false}, {"v1.0.0-beta.3", true, false}, {"v1.0.0-beta.2", true, false},
        {"v1.0.0", false, true},   // bozza: non conta
        {"nightly", true, false},  // tag non valido: non conta
    };
    auto cur = *parse("1.0.0-beta.1");
    auto n = newest(rel, cur, true);
    check(n && rel[*n].tag == "v1.0.0-beta.3", "anteprima: la beta più recente");
    check(!newest(rel, cur, false), "stabile: nessuna versione finale pubblicata");
    check(!newest(rel, *parse("1.0.0-beta.3"), true), "già aggiornato");
    const std::vector<Release> rel2 = {{"v1.0.0", false, false}, {"v1.1.0-rc.1", true, false}};
    auto s = newest(rel2, cur, false);
    check(s && rel2[*s].tag == "v1.0.0", "stabile: la finale, non la rc");
    auto p = newest(rel2, cur, true);
    check(p && rel2[*p].tag == "v1.1.0-rc.1", "anteprima: la rc più nuova");

    std::cout << checks << " verifiche, " << failures << " fallite\n";
    return failures ? 1 : 0;
}
