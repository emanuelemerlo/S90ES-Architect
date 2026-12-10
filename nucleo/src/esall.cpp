#include "s90es/esall.hpp"

namespace s90es {

namespace {

std::string read_mfc(ByteView b, std::size_t& o) {
    if (o >= b.size()) throw FormatError(msg("esall.mfc_past_end"));
    std::size_t n = b[o++];
    if (n == 0xFF) {
        if (o + 2 > b.size()) throw FormatError(msg("esall.mfc_truncated"));
        n = std::size_t(b[o]) | (std::size_t(b[o + 1]) << 8);
        o += 2;
        if (n == 0xFFFF) {
            n = read_le32(b, o);
            o += 4;
        }
    }
    if (o + n > b.size()) throw FormatError(msg("esall.mfc_truncated"));
    std::string s(b.begin() + o, b.begin() + o + n);
    o += n;
    return s;
}

void write_mfc(Bytes& out, const std::string& s) {
    if (s.size() < 0xFF) {
        out.push_back(std::uint8_t(s.size()));
    } else if (s.size() < 0xFFFF) {
        out.insert(out.end(), {0xFF, std::uint8_t(s.size()), std::uint8_t(s.size() >> 8)});
    } else {
        out.insert(out.end(), {0xFF, 0xFF, 0xFF});
        append_le32(out, std::uint32_t(s.size()));
    }
    out.insert(out.end(), s.begin(), s.end());
}

}  // namespace

std::optional<PatchKind> bank_kind(std::uint8_t c) {
    switch (c) {
        case 0x08: case 0x09: return PatchKind::NormalVoice;
        case 0x28: return PatchKind::DrumKit;
        case 0x18: case 0x19: case 0x1A: return PatchKind::PlgVoice;
        case 0x40: return PatchKind::Performance;
        case 0x41: return PatchKind::Multi;
        case 0x7F: return PatchKind::Master;
    }
    return std::nullopt;
}

const char* bank_name(std::uint8_t c) {
    switch (c) {
        case 0x08: return "Voice USER1";
        case 0x09: return "Voice USER2";
        case 0x28: return "Drum USER";
        case 0x18: return "PLG1 USER";
        case 0x19: return "PLG2 USER";
        case 0x1A: return "PLG3 USER";
        case 0x40: return "Performance";
        case 0x41: return "Multi";
        case 0x7F: return "Master";
    }
    return "?";
}

bool looks_like_esall(ByteView b) {
    if (b.size() < 8) return false;
    std::size_t n = b[0];
    if (n == 0 || n > 20 || n + 1 > b.size()) return false;
    std::string m(b.begin() + 1, b.begin() + 1 + std::ptrdiff_t(n));
    return m == "S90 ES" || m == "Motif ES" || m == "MO" || m == "Motif Rack ES" || m == "MOTIF ES";
}

EsAllFile EsAllFile::parse(ByteView b) {
    EsAllFile f;
    std::size_t o = 0;
    f.model = read_mfc(b, o);
    while (o < b.size()) {
        if (o + 6 > b.size()) throw FormatError(msg("esall.bank_truncated"));
        EsAllBank bank;
        bank.code = b[o];
        bank.code2 = b[o + 1];
        std::uint32_t count = read_le32(b, o + 2);
        o += 6;
        if (count > 1024) throw FormatError(msg("esall.slot_count"));
        for (std::uint32_t i = 0; i < count; ++i) {
            std::uint32_t n = read_le32(b, o);
            o += 4;
            if (o + n > b.size()) throw FormatError(msg("esall.slot_truncated"));
            EsAllSlot s;
            s.sysex.assign(b.begin() + o, b.begin() + o + n);
            o += n;
            if (n && (s.sysex.front() != 0xF0 || s.sysex.back() != 0xF7))
                throw FormatError(msg("esall.slot_not_sysex"));
            s.comment = read_mfc(b, o);
            bank.positions.push_back(std::move(s));
        }
        f.banks.push_back(std::move(bank));
    }
    return f;
}

Bytes EsAllFile::serialize() const {
    Bytes out;
    write_mfc(out, model);
    for (const auto& bank : banks) {
        out.push_back(bank.code);
        out.push_back(bank.code2);
        append_le32(out, std::uint32_t(bank.positions.size()));
        for (const auto& s : bank.positions) {
            append_le32(out, std::uint32_t(s.sysex.size()));
            out.insert(out.end(), s.sysex.begin(), s.sysex.end());
            write_mfc(out, s.comment);
        }
    }
    return out;
}

EsAllBank* EsAllFile::bank(std::uint8_t code) {
    for (auto& b : banks)
        if (b.code == code) return &b;
    return nullptr;
}

const EsAllBank* EsAllFile::bank(std::uint8_t code) const {
    for (const auto& b : banks)
        if (b.code == code) return &b;
    return nullptr;
}

std::optional<Patch> EsAllFile::patch(std::uint8_t code, std::size_t slot) const {
    const auto* b = bank(code);
    auto kind = bank_kind(code);
    if (!b || !kind || slot >= b->positions.size()) throw FormatError(msg("esall.no_slot"));
    if (b->positions[slot].empty()) return std::nullopt;
    return Patch::from_messages(*kind, b->positions[slot].sysex);
}

void EsAllFile::set_patch(std::uint8_t code, std::size_t slot, const Patch& p) {
    auto* b = bank(code);
    if (!b || slot >= b->positions.size()) throw FormatError(msg("esall.no_slot"));
    if (bank_kind(code) != p.kind()) throw FormatError(msg("esall.kind_mismatch"));
    b->positions[slot].sysex = p.to_messages(0);
}

}  // namespace s90es
