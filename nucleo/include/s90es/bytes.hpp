// Tipi e utilità di base per i dati binari.
#pragma once

#include "s90es/message.hpp"

#include <cstdint>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

namespace s90es {

using Bytes = std::vector<std::uint8_t>;
using ByteView = std::span<const std::uint8_t>;

// Errore di formato: il contenuto non corrisponde alla struttura attesa.
// what() dà il testo inglese; message() la chiave traducibile con gli argomenti.
class FormatError : public std::runtime_error {
public:
    explicit FormatError(Message m) : std::runtime_error(english(m)), msg_(std::move(m)) {}
    const Message& message() const { return msg_; }

private:
    Message msg_;
};

inline std::uint32_t read_be32(ByteView b, std::size_t o) {
    if (o + 4 > b.size()) throw FormatError(msg("data.read_past_end"));
    return (std::uint32_t(b[o]) << 24) | (std::uint32_t(b[o + 1]) << 16) |
           (std::uint32_t(b[o + 2]) << 8) | std::uint32_t(b[o + 3]);
}

inline std::uint32_t read_le32(ByteView b, std::size_t o) {
    if (o + 4 > b.size()) throw FormatError(msg("data.read_past_end"));
    return std::uint32_t(b[o]) | (std::uint32_t(b[o + 1]) << 8) |
           (std::uint32_t(b[o + 2]) << 16) | (std::uint32_t(b[o + 3]) << 24);
}

inline void write_be32(Bytes& b, std::size_t o, std::uint32_t v) {
    b[o] = std::uint8_t(v >> 24); b[o + 1] = std::uint8_t(v >> 16);
    b[o + 2] = std::uint8_t(v >> 8); b[o + 3] = std::uint8_t(v);
}

inline void append_le32(Bytes& b, std::uint32_t v) {
    for (int i = 0; i < 4; ++i) b.push_back(std::uint8_t(v >> (8 * i)));
}

inline std::string to_string(ByteView b) { return std::string(b.begin(), b.end()); }

// Legge un file intero; FormatError se non è leggibile.
Bytes read_file(const std::string& path);
void write_file(const std::string& path, ByteView data);

}  // namespace s90es
