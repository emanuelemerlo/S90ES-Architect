#include "s90es/restore.hpp"

#include "s90es/params.hpp"

#include <algorithm>
#include <map>

namespace s90es::smf {

namespace pr = s90es::params;

void Footprint::note(ByteView m) {
    if (m.empty()) return;
    if (m[0] == 0xF0) {
        sysex_ = true;
        return;
    }
    if (m[0] < 0x80 || m[0] >= 0xF0) return;
    auto& c = ch_[std::size_t(m[0] & 0x0F)];
    switch (m[0] & 0xF0) {
        case 0xB0: {
            if (m.size() < 3) return;
            const int n = m[1];
            if (n == 101) { c.rpn_msb = m[2]; return; }
            if (n == 100) { c.rpn_lsb = m[2]; return; }
            if (n == 99 || n == 98) { c.rpn_msb = c.rpn_lsb = 127; return; }  // NRPN: lo strumento non li usa
            if (n == 6 || n == 38 || n == 96 || n == 97) {
                if (c.rpn_msb != 0) return;
                if (c.rpn_lsb == 0) c.pb_range = true;
                else if (c.rpn_lsb == 1) c.fine = true;
                else if (c.rpn_lsb == 2) c.coarse = true;
                return;
            }
            if (n >= 120) return;  // messaggi di modo: niente da rimettere
            c.cc.set(std::size_t(n));
            return;
        }
        case 0xC0: c.program = true; return;
        case 0xD0: case 0xE0: c.other = true; return;
        default: return;
    }
}

bool Footprint::empty() const { return !sysex_ && channels() == 0; }

int Footprint::channels() const {
    return int(std::count_if(ch_.begin(), ch_.end(), [](const Channel& c) { return c.touched(); }));
}

namespace {

// Control Change che cambiano un parametro della parte (Data List, Control Change ricevuti; il
// manuale: valori di offset sulla voce) e il parametro del multi che li tiene
const std::map<int, const char*>& ccParams() {
    static const std::map<int, const char*> m{
        {5, "37xx1B"},   // Portamento Time
        {7, "37xx0D"},   // Volume
        {10, "37xx0E"},  // Pan
        {65, "37xx1A"},  // Portamento Switch
        {71, "37xx18"},  // Harmonic Content: Resonance
        {72, "37xx26"},  // Release Time
        {73, "37xx23"},  // Attack Time
        {74, "37xx17"},  // Brightness: Cutoff
        {75, "37xx25"},  // Decay Time
        {91, "37xx12"},  // Effect 1 Depth: Reverb Send
        {93, "37xx13"},  // Effect 3 Depth: Chorus Send
    };
    return m;
}

}  // namespace

RestorePlan restore_plan(const Footprint& f, const Patch* multi, const std::set<int>& silent) {
    RestorePlan plan;
    for (int ch = 0; ch < 16; ++ch)
        if (f.channel(ch).touched()) plan.channel.push_back({std::uint8_t(0xB0 | ch), 121, 0});
    plan.full = f.sysex();

    const bool usable = multi && multi->kind() == PatchKind::Multi;
    const auto* chanParam = pr::find("37xx03");
    const auto* volume = pr::find("37xx0D");
    std::set<int> parts;
    // Solo le 16 parti: le parti PLG richiedono la scheda e non sono verificate
    for (int part = 0; usable && part < 16; ++part) {
        std::vector<std::string> ids;
        if (chanParam && pr::offset(*chanParam, part)) {
            const int ch = pr::get(*multi, *chanParam, part);
            if (ch >= 0 && ch < 16 && !plan.full) {
                const auto& c = f.channel(ch);
                for (const auto& [cc, id] : ccParams())
                    if (c.cc.test(std::size_t(cc))) ids.push_back(id);
                if (c.program || c.cc.test(0) || c.cc.test(32)) {
                    ids.push_back("37xx00");
                    ids.push_back("37xx01");
                    ids.push_back("37xx02");
                }
                if (c.pb_range) {
                    ids.push_back("37xx09");
                    ids.push_back("37xx0A");
                }
                if (c.fine) ids.push_back("37xx10");    // Detune: da verificare con lo strumento
                if (c.coarse) ids.push_back("37xx16");  // Note Shift: da verificare con lo strumento
            }
        }
        bool partTouched = false;
        for (const auto& id : ids) {
            const auto* p = pr::find(id);
            if (!p || !pr::offset(*p, part)) continue;
            Bytes data = id == "37xx0D" && silent.count(part) ? pr::encode(*p, 0) : pr::stored(*multi, *p, part);
            plan.params.push_back({pr::address(*p, part), std::move(data)});
            partTouched = true;
        }
        // Dopo il multi intero, o se il brano ha cambiato il volume: la parte zittita resta muta
        const bool volumeSent = std::find(ids.begin(), ids.end(), std::string("37xx0D")) != ids.end();
        if (silent.count(part) && volume && pr::offset(*volume, part) && plan.full && !volumeSent) {
            plan.params.push_back({pr::address(*volume, part), pr::encode(*volume, 0)});
            partTouched = true;
        }
        if (partTouched) parts.insert(part);
    }
    plan.parts = int(parts.size());
    // Servivano i valori del multi: parametri delle parti toccati o il multi intero da rimandare
    if (!usable) {
        bool needed = plan.full;
        for (int ch = 0; ch < 16 && !needed; ++ch) {
            const auto& c = f.channel(ch);
            if (c.program || c.pb_range || c.fine || c.coarse || c.cc.test(0) || c.cc.test(32)) needed = true;
            for (const auto& [cc, id] : ccParams())
                if (c.cc.test(std::size_t(cc))) needed = true;
        }
        plan.missing = needed;
        plan.full = false;
    }
    return plan;
}

}  // namespace s90es::smf
