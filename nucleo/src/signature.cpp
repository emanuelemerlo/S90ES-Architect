#include "s90es/signature.hpp"

#include "monocypher-ed25519.h"

namespace s90es::signature {

const PublicKey& release_key() {
    // firma_pub.pem: MCowBQYDK2VwAyEAfTjSukUMyNJWAC0KKqneOvE55PKEv89VFNJ1943l89Q= (gli ultimi 32 byte del DER)
    static const PublicKey k{0x7d, 0x38, 0xd2, 0xba, 0x45, 0x0c, 0xc8, 0xd2, 0x56, 0x00, 0x2d, 0x0a, 0x2a, 0xa9, 0xde, 0x3a, 0xf1, 0x39, 0xe4, 0xf2, 0x84, 0xbf, 0xcf, 0x55, 0x14, 0xd2, 0x75, 0xf7, 0x8d, 0xe5, 0xf3, 0xd4};
    return k;
}

bool verify(std::span<const std::uint8_t> message, std::span<const std::uint8_t> sig, const PublicKey& key) {
    if (sig.size() != 64) return false;
    return crypto_ed25519_check(sig.data(), key.data(), message.data(), message.size()) == 0;
}

}  // namespace s90es::signature
