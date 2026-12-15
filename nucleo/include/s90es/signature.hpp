#pragma once
// Firma degli aggiornamenti (UPD-06): la release porta SHA256SUMS.txt firmato con Ed25519
// (SHA256SUMS.txt.sig, 64 byte). La chiave privata è solo nei secret del repository pubblico;
// qui c'è la chiave pubblica, e l'app installa un pacchetto solo se la firma e l'impronta tornano.
#include <array>
#include <cstdint>
#include <span>

namespace s90es::signature {

using PublicKey = std::array<std::uint8_t, 32>;

// Chiave pubblica di S90ES Architect (creata il 13/12/2026)
const PublicKey& release_key();

// Vero se `sig` (64 byte) è la firma Ed25519 di `message` fatta con la chiave privata di `key`
bool verify(std::span<const std::uint8_t> message, std::span<const std::uint8_t> sig, const PublicKey& key = release_key());

}  // namespace s90es::signature
