#include "s90es/patch.hpp"

#include <algorithm>

namespace s90es {

const char* to_string(PatchKind k) {
    switch (k) {
        case PatchKind::NormalVoice: return "normal voice";
        case PatchKind::DrumKit: return "drum kit";
        case PatchKind::PlgVoice: return "PLG voice";
        case PatchKind::Performance: return "performance";
        case PatchKind::Multi: return "multi";
        case PatchKind::Master: return "master";
    }
    return "?";
}

namespace {

std::vector<Block> make_voice() {
    std::vector<Block> v = {
        {{0x40, 0x70, 0x00}, 82}, {{0x40, 0x00, 0x00}, 17}, {{0x40, 0x00, 0x40}, 4},
        {{0x40, 0x01, 0x00}, 36}, {{0x40, 0x02, 0x00}, 37}, {{0x40, 0x03, 0x00}, 34},
        {{0x40, 0x04, 0x00}, 34}, {{0x40, 0x05, 0x00}, 30}, {{0x40, 0x06, 0x00}, 38},
    };
    for (std::uint8_t e = 0; e < 4; ++e) {
        // Oscillator 30 e Amplitude 31 byte: sull'S90 ES due in più rispetto alla Data List
        // (Half Damper Switch 41 ee 1D, AEG Sustain Time 41 ee 3E).
        v.insert(v.end(), {{{0x41, e, 0x00}, 30}, {{0x41, e, 0x20}, 31}, {{0x42, e, 0x00}, 30},
                           {{0x43, e, 0x00}, 50}, {{0x44, e, 0x00}, 8}, {{0x44, e, 0x40}, 8},
                           {{0x44, e, 0x50}, 4}});
    }
    return v;
}

std::vector<Block> make_drum() {
    std::vector<Block> v = {
        {{0x46, 0x70, 0x00}, 82}, {{0x46, 0x00, 0x00}, 8}, {{0x46, 0x00, 0x40}, 4},
        {{0x46, 0x01, 0x00}, 36}, {{0x46, 0x02, 0x00}, 37}, {{0x46, 0x03, 0x00}, 34},
        {{0x46, 0x04, 0x00}, 34}, {{0x46, 0x05, 0x00}, 30},
    };
    for (std::uint8_t k = 0; k < 73; ++k) {  // tasti C0-C6
        v.insert(v.end(), {{{0x47, k, 0x00}, 19}, {{0x47, k, 0x20}, 12}, {{0x48, k, 0x00}, 3},
                           {{0x49, k, 0x00}, 8}, {{0x4A, k, 0x00}, 8}});
    }
    return v;
}

std::vector<Block> make_plg() {
    return {{{0x4C, 0x70, 0x00}, 82}, {{0x4C, 0x00, 0x00}, 13}, {{0x4C, 0x01, 0x00}, 36},
            {{0x4C, 0x02, 0x00}, 37}, {{0x4C, 0x03, 0x00}, 34}, {{0x4C, 0x04, 0x00}, 34},
            {{0x4C, 0x05, 0x00}, 10}, {{0x4C, 0x10, 0x00}, 35}, {{0x4C, 0x20, 0x00}, 68}};
}

// Performance e multi hanno la stessa parte comune (365 byte), parti da 58 byte
// (4 o 16 parti più 3 parti PLG) e 5 parti degli ingressi audio da 8 byte.
std::vector<Block> make_mixing(std::uint8_t common, std::uint8_t part, std::uint8_t parts, std::uint8_t ad) {
    std::vector<Block> v = {{{common, 0x00, 0x00}, 101}, {{common, 0x01, 0x00}, 36}, {{common, 0x02, 0x00}, 37},
                            {{common, 0x03, 0x00}, 34},  {{common, 0x04, 0x00}, 34}, {{common, 0x10, 0x00}, 20},
                            {{common, 0x11, 0x00}, 35},  {{common, 0x20, 0x00}, 68}};
    for (std::uint8_t p = 0; p < parts; ++p) v.push_back({{part, p, 0x00}, 58});
    for (std::uint8_t p = 0x60; p < 0x63; ++p) v.push_back({{part, p, 0x00}, 58});
    for (std::uint8_t p = 0x40; p < 0x45; ++p) v.push_back({{ad, p, 0x00}, 8});
    return v;
}

std::vector<Block> make_master() {
    std::vector<Block> v = {{{0x33, 0x00, 0x00}, 19}};
    for (std::uint8_t z = 0; z < 4; ++z) v.push_back({{0x32, z, 0x00}, 16});
    return v;
}

}  // namespace

const std::vector<Block>& layout(PatchKind k) {
    static const std::vector<Block> voice = make_voice(), drum = make_drum(), plg = make_plg(),
                                    perf = make_mixing(0x30, 0x31, 4, 0x34),
                                    multi = make_mixing(0x36, 0x37, 16, 0x38), master = make_master();
    switch (k) {
        case PatchKind::NormalVoice: return voice;
        case PatchKind::DrumKit: return drum;
        case PatchKind::PlgVoice: return plg;
        case PatchKind::Performance: return perf;
        case PatchKind::Multi: return multi;
        case PatchKind::Master: return master;
    }
    return voice;
}

std::size_t data_size(PatchKind k) {
    std::size_t n = 0;
    for (const auto& b : layout(k)) n += b.size;
    return n;
}

Patch::Patch(PatchKind kind, Bytes data) : kind_(kind), data_(std::move(data)) {
    if (data_.size() != data_size(kind))
        throw FormatError(msg("patch.wrong_size", to_string(kind), std::to_string(data_.size())));
}

Patch Patch::from_messages(PatchKind kind, ByteView stream) {
    const auto& lay = layout(kind);
    auto msgs = split_messages(stream);
    if (msgs.size() != lay.size()) throw FormatError(msg("patch.block_count"));
    Bytes data;
    data.reserve(data_size(kind));
    for (std::size_t i = 0; i < msgs.size(); ++i) {
        auto d = parse_bulk_dump(msgs[i]);
        if (!d) throw FormatError(msg("patch.bad_dump", std::to_string(i)));
        if (!(d->addr == lay[i].addr) || d->data.size() != lay[i].size)
            throw FormatError(msg("patch.block_mismatch", std::to_string(i)));
        data.insert(data.end(), d->data.begin(), d->data.end());
    }
    return Patch(kind, std::move(data));
}

Bytes Patch::to_messages(std::uint8_t device) const {
    Bytes out;
    std::size_t o = 0;
    for (const auto& b : layout(kind_)) {
        auto m = make_bulk_dump(device, b.addr, ByteView(data_).subspan(o, b.size));
        out.insert(out.end(), m.begin(), m.end());
        o += b.size;
    }
    return out;
}

std::string Patch::name() const {
    std::string n(data_.begin(), data_.begin() + 10);
    while (!n.empty() && (n.back() == ' ' || n.back() == '\0')) n.pop_back();
    return n;
}

void Patch::set_name(const std::string& name) {
    for (std::size_t i = 0; i < 10; ++i) {
        char c = i < name.size() ? name[i] : ' ';
        data_[i] = (c >= 0x20 && c < 0x7F) ? std::uint8_t(c) : std::uint8_t('?');
    }
}

}  // namespace s90es
