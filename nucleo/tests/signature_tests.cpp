// Firma degli aggiornamenti (UPD-06): vettori di prova di RFC 8032 (Ed25519, sezione 7.1)
#include "s90es/signature.hpp"

#include <cstdio>
#include <string>
#include <vector>

namespace {
int failures = 0;
#define CHECK(x) do { if (!(x)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #x); ++failures; } } while (0)

std::vector<std::uint8_t> hex(const std::string& h) {
    std::vector<std::uint8_t> v;
    for (std::size_t i = 0; i + 1 < h.size(); i += 2) v.push_back(std::uint8_t(std::stoi(h.substr(i, 2), nullptr, 16)));
    return v;
}
s90es::signature::PublicKey key(const std::string& h) {
    s90es::signature::PublicKey k{};
    const auto v = hex(h);
    for (std::size_t i = 0; i < k.size(); ++i) k[i] = v[i];
    return k;
}
}  // namespace

int main() {
    using s90es::signature::verify;
    // TEST 1: messaggio vuoto
    const auto k1 = key("d75a980182b10ab7d54bfed3c964073a0ee172f3daa62325af021a68f707511a");
    const auto s1 = hex("e5564300c360ac729086e2cc806e828a84877f1eb8e5d974d873e065224901555fb8821590a33bacc61e39701cf9b46bd25bf5f0595bbe24655141438e7a100b");
    CHECK(verify({}, s1, k1));
    // TEST 2: un byte
    const auto k2 = key("3d4017c3e843895a92b70aa74d1b7ebc9c982ccf2ec4968cc0cd55f12af4660c");
    const auto m2 = hex("72");
    const auto s2 = hex("92a009a9f0d4cab8720e820b5f642540a2b27b5416503f8fb3762223ebdb69da085ac1e43e15996e458f3613d0f11d8c387b2eaeb4302aeeb00d291612bb0c00");
    CHECK(verify(m2, s2, k2));
    // Messaggio cambiato, firma cambiata, chiave sbagliata, lunghezza sbagliata: rifiutati
    const auto m2b = hex("73");
    CHECK(!verify(m2b, s2, k2));
    auto s2b = s2;
    s2b[10] ^= 1;
    CHECK(!verify(m2, s2b, k2));
    CHECK(!verify(m2, s2, k1));
    CHECK(!verify(m2, std::vector<std::uint8_t>(s2.begin(), s2.end() - 1), k2));
    // La chiave della release è una chiave valida (32 byte, non tutti zero)
    bool nonzero = false;
    for (auto b : s90es::signature::release_key()) nonzero |= b != 0;
    CHECK(nonzero);
    if (failures) return 1;
    std::printf("signature: ok\n");
    return 0;
}
