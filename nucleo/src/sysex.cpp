#include "s90es/sysex.hpp"

#include <cstdio>
#include <string>

#include <fstream>
#include <iterator>

namespace s90es {

Bytes read_file(const std::string& path) {
    std::ifstream f(path, std::ios::binary);
    if (!f) throw FormatError(msg("file.cannot_open", path));
    // A pezzi, non byte per byte (1/1/2027: lento nelle build Debug)
    Bytes out;
    char buf[1 << 16];
    while (f.read(buf, sizeof buf) || f.gcount() > 0) out.insert(out.end(), buf, buf + f.gcount());
    return out;
}

void write_file(const std::string& path, ByteView data) {
    std::ofstream f(path, std::ios::binary);
    if (!f) throw FormatError(msg("file.cannot_write", path));
    f.write(reinterpret_cast<const char*>(data.data()), std::streamsize(data.size()));
    f.close();
    if (!f) throw FormatError(msg("file.cannot_write", path));  // disco pieno, errore di scrittura
}

std::uint8_t checksum(ByteView bytes) {
    unsigned sum = 0;
    for (auto b : bytes) sum += b;
    return std::uint8_t((0x80 - (sum & 0x7F)) & 0x7F);
}

bool seven_bit(ByteView bytes) {
    for (auto b : bytes)
        if (b > 0x7F) return false;
    return true;
}

Bytes make_bulk_dump(std::uint8_t device, Address addr, ByteView data) {
    if (data.size() > 0x3FFF) throw FormatError(msg("sysex.block_too_large"));
    const std::uint8_t a[3] = {addr.hi, addr.mid, addr.lo};
    if (!seven_bit(a) || !seven_bit(data)) throw FormatError(msg("sysex.not_7bit"));
    Bytes m{0xF0, kYamahaId, std::uint8_t(device & 0x0F), kModelHi, kModelLo,
            std::uint8_t(data.size() >> 7), std::uint8_t(data.size() & 0x7F), addr.hi, addr.mid, addr.lo};
    m.insert(m.end(), data.begin(), data.end());
    m.push_back(checksum(ByteView(m).subspan(5)));
    m.push_back(0xF7);
    return m;
}

std::optional<BulkDump> parse_bulk_dump(ByteView m) {
    if (m.size() < 12 || m[0] != 0xF0 || m.back() != 0xF7) return std::nullopt;
    if (m[1] != kYamahaId || (m[2] & 0xF0) != 0x00 || m[3] != kModelHi || m[4] != kModelLo) return std::nullopt;
    std::size_t n = (std::size_t(m[5]) << 7) | m[6];
    if (m.size() != n + 12) return std::nullopt;
    if (!seven_bit(m.subspan(1, m.size() - 2))) return std::nullopt;  // dati MIDI: niente byte di stato dentro
    if (checksum(m.subspan(5, n + 5)) != m[m.size() - 2]) return std::nullopt;
    BulkDump d;
    d.device = m[2] & 0x0F;
    d.addr = {m[7], m[8], m[9]};
    d.data.assign(m.begin() + 10, m.begin() + 10 + std::ptrdiff_t(n));
    return d;
}

std::vector<ByteView> split_messages(ByteView s) {
    std::vector<ByteView> out;
    std::size_t i = 0;
    while (i < s.size()) {
        if (s[i] != 0xF0) throw FormatError(msg("sysex.stray_byte"));
        std::size_t j = i + 1;
        while (j < s.size() && s[j] != 0xF7) ++j;
        if (j == s.size()) throw FormatError(msg("sysex.unterminated"));
        out.push_back(s.subspan(i, j - i + 1));
        i = j + 1;
    }
    return out;
}

Bytes make_bulk_header(std::uint8_t device, std::uint8_t bank, std::uint8_t number) {
    return make_bulk_dump(device, {0x0E, bank, number}, {});
}

Bytes make_bulk_footer(std::uint8_t device, std::uint8_t bank, std::uint8_t number) {
    return make_bulk_dump(device, {0x0F, bank, number}, {});
}

SysexInfo classify_sysex(ByteView m) {
    SysexInfo r;
    if (m.size() < 4 || m.front() != 0xF0 || m.back() != 0xF7) return r;
    const std::uint8_t id = m[1];
    if (id == 0x7E || id == 0x7F) {
        r.cls = SysexClass::Universal;
        r.target = id == 0x7E ? "Universal Non Real Time" : "Universal Real Time";
        return r;
    }
    if (id != kYamahaId) {
        r.cls = SysexClass::OtherMaker;
        switch (id) {
            case 0x40: r.target = "Kawai"; break;
            case 0x41: r.target = "Roland"; break;
            case 0x42: r.target = "Korg"; break;
            case 0x44: r.target = "Casio"; break;
            case 0x47: r.target = "Akai"; break;
            case 0x00: r.target = "ID 00 " + std::to_string(m.size() > 3 ? m[2] : 0) + " " + std::to_string(m.size() > 3 ? m[3] : 0); break;
            default: {
                char b[16];
                std::snprintf(b, sizeof b, "ID %02X", id);
                r.target = b;
            }
        }
        return r;
    }
    if (m.size() < 6) {
        r.cls = SysexClass::OtherYamaha;
        r.target = "Yamaha";
        return r;
    }
    r.device = m[2] & 0x0F;
    const int type = m[2] >> 4;  // 0 Bulk Dump, 1 Parameter Change, 2-3 richieste
    const bool s90 = m[3] == kModelHi && m[4] == kModelLo;
    const bool motif_es = m[3] == kModelHi && m[4] == 0x00;
    if (!s90 && !motif_es) {
        r.cls = SysexClass::OtherYamaha;
        if (m[3] == 0x4C) {
            r.target = "Yamaha XG";
        } else {
            char b[24];
            std::snprintf(b, sizeof b, "Yamaha (model %02X)", m[3]);
            r.target = b;
        }
        return r;
    }
    // Indirizzo: dopo il Model ID per Parameter Change e richieste, dopo i due byte di lunghezza per i Bulk Dump.
    const std::size_t ah_at = type == 0 ? 7 : 5;
    const int ah = ah_at < m.size() - 1 ? m[ah_at] : -1;
    // Bulk Header 0E: scrive in memoria, tranne verso un edit buffer (banco xF: 0F, 2F, 4F, 5F, 7F),
    // come nei brani con il loro multi (demo di fabbrica, 17/12/2026)
    const int bank = ah_at + 1 < m.size() - 1 ? m[ah_at + 1] : -1;
    r.memory = type == 0 && ah == 0x0E && (bank < 0 || (bank & 0x0F) != 0x0F);
    if (motif_es) {
        r.cls = SysexClass::MotifEs;
        r.target = "Motif ES / Motif Rack ES";
        return r;
    }
    r.target = "S90 ES";
    if (type >= 2) r.cls = SysexClass::S90Request;
    else if (r.memory) r.cls = SysexClass::S90Memory;
    else if (ah == 0x00) r.cls = SysexClass::S90System;
    else r.cls = type == 0 ? SysexClass::S90EditBuffer : SysexClass::S90Parameter;
    return r;
}

Bytes with_device(ByteView msg, std::uint8_t device) {
    Bytes b(msg.begin(), msg.end());
    if (b.size() > 3 && b[0] == 0xF0 && b[1] == kYamahaId) b[2] = std::uint8_t((b[2] & 0xF0) | (device & 0x0F));
    return b;
}

}  // namespace s90es
