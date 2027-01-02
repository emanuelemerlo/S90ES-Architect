#include "s90es/sysex_file.hpp"

#include <map>

namespace s90es {

namespace {

std::uint32_t key(Address a) { return (std::uint32_t(a.hi) << 16) | (std::uint32_t(a.mid) << 8) | a.lo; }

// Tipo di patch di cui l'indirizzo è l'inizio di un blocco
std::optional<PatchKind> block_kind(Address a) {
    for (auto k : {PatchKind::NormalVoice, PatchKind::DrumKit, PatchKind::PlgVoice, PatchKind::Performance,
                   PatchKind::Multi, PatchKind::Master})
        for (const auto& b : layout(k))
            if (b.addr == a) return k;
    return std::nullopt;
}

// Messaggi F0..F7 del flusso; i byte fuori da un SysEx (note, controller salvati insieme) si saltano
std::vector<ByteView> sysex_messages(ByteView s) {
    std::vector<ByteView> out;
    std::size_t i = 0;
    while (i < s.size()) {
        if (s[i] != 0xF0) {
            ++i;
            continue;
        }
        std::size_t j = i + 1;
        while (j < s.size() && s[j] != 0xF7 && s[j] != 0xF0) ++j;
        if (j >= s.size()) break;      // ultimo messaggio non chiuso
        if (s[j] == 0xF0) {            // messaggio interrotto da un altro
            i = j;
            continue;
        }
        out.push_back(s.subspan(i, j - i + 1));
        i = j + 1;
    }
    return out;
}

bool is_edit_buffer(std::uint8_t bank) { return (bank & 0x0F) == 0x0F; }

struct Group {
    std::optional<std::uint8_t> bank;
    int number = -1;
    bool header = false;
    std::optional<PatchKind> kind;
    std::map<std::uint32_t, Bytes> blocks;
};

}  // namespace

SysexPatches read_sysex_patches(ByteView stream) {
    SysexPatches out;
    Group g;
    const auto flush = [&] {
        if (g.kind) {
            Bytes data;
            data.reserve(data_size(*g.kind));
            bool ok = true;
            for (const auto& b : layout(*g.kind)) {
                auto it = g.blocks.find(key(b.addr));
                if (it == g.blocks.end() || it->second.size() != b.size) {
                    ok = false;
                    break;
                }
                data.insert(data.end(), it->second.begin(), it->second.end());
            }
            if (ok) {
                SysexPatch sp{Patch(*g.kind, std::move(data)), std::nullopt, -1};
                if (g.bank && !is_edit_buffer(*g.bank)) {
                    sp.memory = *g.bank;
                    sp.number = g.number;
                }
                out.patches.push_back(std::move(sp));
            } else {
                ++out.incomplete;
            }
        }
        g = Group{};
    };
    for (auto m : sysex_messages(stream)) {
        auto d = parse_bulk_dump(m);
        if (!d) continue;
        if (d->addr.hi == 0x0E) {  // Bulk Header: comincia una patch
            flush();
            g.bank = d->addr.mid;
            g.number = d->addr.lo;
            g.header = true;
            continue;
        }
        if (d->addr.hi == 0x0F) {  // Bulk Footer
            flush();
            continue;
        }
        auto k = block_kind(d->addr);
        if (!k) continue;  // area System, Parameter Change in forma di bulk, indirizzi sconosciuti
        // Senza intestazione: un tipo diverso o un blocco ripetuto cominciano un'altra patch
        if (g.kind && (*g.kind != *k || g.blocks.count(key(d->addr)))) flush();
        g.kind = k;
        g.blocks[key(d->addr)] = std::move(d->data);
        if (!g.header && g.blocks.size() == layout(*k).size()) flush();
    }
    flush();
    return out;
}

Bytes sysex_file_for(const Patch& p, std::uint8_t device) {
    const std::uint8_t bank = midi::edit_buffer_bank(p.kind());
    Bytes out = make_bulk_header(device, bank, 0);
    const Bytes body = p.to_messages(device);
    out.insert(out.end(), body.begin(), body.end());
    const Bytes footer = make_bulk_footer(device, bank, 0);
    out.insert(out.end(), footer.begin(), footer.end());
    return out;
}

}  // namespace s90es
