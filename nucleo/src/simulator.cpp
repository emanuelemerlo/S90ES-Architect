#include "s90es/simulator.hpp"

#include "s90es/params.hpp"

#include <algorithm>

namespace s90es::midi {

namespace {

// Valori iniziali del catalogo: un edit buffer tutto a zero non somiglia a quello dello strumento
Patch init_patch(PatchKind k, const char* name) { return params::default_patch(k, name); }

std::uint16_t slot(std::uint8_t bank, std::uint8_t number) { return std::uint16_t((bank << 8) | number); }

}  // namespace

Simulator::Simulator() {
    for (auto k : {PatchKind::NormalVoice, PatchKind::DrumKit, PatchKind::PlgVoice, PatchKind::Performance,
                   PatchKind::Multi, PatchKind::Master})
        edit_.emplace(k, init_patch(k, "Simulator"));
    // Impostazioni di sistema: valori iniziali del catalogo, o a metà dell'intervallo
    for (auto [mid, size] : {std::pair<std::uint8_t, int>{0x00, 60}, {0x20, 20}, {0x21, 35}, {0x22, 32}})
        system_[mid] = Bytes(std::size_t(size), 0);
    for (const auto& p : params::all()) {
        if (p.area != params::Area::System || p.hi != 0 || !system_.count(p.mid)) continue;
        int v = p.size == 4 ? 1024 : p.def != params::kNoDefault ? p.def : std::clamp(64, p.min, p.max);  // Master Tune: centro
        auto& b = system_[p.mid];
        for (int i = p.size - 1; i >= 0; --i) {
            const std::size_t at = std::size_t(p.lo) + std::size_t(i);
            if (at < b.size()) b[at] = std::uint8_t(p.size == 4 ? (v & 0x0F) : (v & 0x7F));
            v >>= p.size == 4 ? 4 : 7;
        }
    }
}

// Scollegato (cavo USB tolto, strumento spento): le porte spariscono dall'elenco, come su Windows
std::vector<std::string> Simulator::input_ports() { return unplugged ? std::vector<std::string>{} : std::vector<std::string>{kPortName}; }
std::vector<std::string> Simulator::output_ports() { return unplugged ? std::vector<std::string>{} : std::vector<std::string>{kPortName}; }

Message Simulator::open(const std::string& in, const std::string& out) {
    if (unplugged || in != kPortName || out != kPortName) return msg("midi.port_unavailable", in.empty() ? out : in);
    open_ = true;
    out_.clear();
    return {};
}

void Simulator::close() {
    open_ = false;
    out_.clear();
}

std::vector<Bytes> Simulator::receive() {
    std::vector<Bytes> r;
    if (slow_polls > 0 && !out_.empty()) {
        --slow_polls;
        return r;
    }
    r.swap(out_);
    return r;
}

Patch& Simulator::edit_buffer(PatchKind k) { return edit_.at(k); }

std::optional<Patch> Simulator::memory(std::uint8_t bank, std::uint8_t number) const {
    auto it = memory_.find(slot(bank, number));
    if (it == memory_.end()) return std::nullopt;
    return it->second;
}

void Simulator::set_memory(std::uint8_t bank, std::uint8_t number, const Patch& p) {
    memory_.insert_or_assign(slot(bank, number), p);
}

std::optional<PatchKind> Simulator::kind_of_bank(std::uint8_t b) {
    if (b <= 0x0F) return PatchKind::NormalVoice;
    if (b >= 0x18 && b <= 0x1F) return PatchKind::PlgVoice;
    if (b >= 0x20 && b <= 0x2F) return PatchKind::DrumKit;
    if (b == 0x40 || b == 0x4F) return PatchKind::Performance;
    if (b == 0x41 || b == 0x5F) return PatchKind::Multi;
    if (b == 0x70 || b == 0x7F) return PatchKind::Master;
    return std::nullopt;
}

Patch Simulator::patch_at(std::uint8_t bank, std::uint8_t number) {
    auto k = *kind_of_bank(bank);
    if (bank == edit_buffer_bank(k)) return edit_.at(k);
    if (auto m = memory(bank, number)) return *m;
    return init_patch(k, "Preset");
}

void Simulator::reply_dump(std::uint8_t bank, std::uint8_t number) {
    auto k = kind_of_bank(bank);
    if (!k || (*k == PatchKind::PlgVoice)) return;  // le voci PLG non rispondono alla Dump Request
    // L'edit buffer risponde solo nel modo corrispondente: prove del 4/12/2026 con lo strumento in
    // MASTER, risponde il master e non voce, kit, performance e multi (da confermare con le prove C)
    if (bank == edit_buffer_bank(*k)) {
        // In VOICE risponde solo il tipo della voce scelta: con una voce normale il drum kit no, e viceversa (B1, C2)
        const bool voice = *k == voice_kind_;
        // In MULTI lo strumento risponde anche all'edit buffer della voce (la voce della parte, log 8/12/2026)
        const bool match = ((mode_ == 0 || mode_ == 3) && voice) || (mode_ == 1 && *k == PatchKind::Performance) ||
                           (mode_ == 3 && *k == PatchKind::Multi) || (mode_ == 4 && *k == PatchKind::Master);
        if (!match && !edit_buffer_any_mode) return;
    }
    std::uint8_t dev = device == 16 ? 0 : device;
    if (other_device_dump) {
        other_device_dump = false;
        dev = 5;
    }
    if (late_dump) {  // risposta in ritardo a una richiesta precedente, di un'altra posizione
        late_dump = false;
        const std::uint8_t other = std::uint8_t(number ^ 1);
        out_.push_back(make_bulk_header(dev, bank, other));
        Bytes old = patch_at(bank, other).to_messages(dev);
        for (auto m : split_messages(old)) out_.emplace_back(m.begin(), m.end());
        out_.push_back(make_bulk_footer(dev, bank, other));
    }
    out_.push_back(make_bulk_header(dev, bank, number));
    Bytes all = patch_at(bank, number).to_messages(dev);
    bool first = true;
    for (auto m : split_messages(all)) {
        Bytes b(m.begin(), m.end());
        if ((corrupt_checksum || corrupt_dump) && first) b[b.size() - 2] ^= 0x01;
        first = false;
        out_.push_back(std::move(b));
    }
    out_.push_back(make_bulk_footer(dev, bank, number));
    corrupt_dump = false;
}

void Simulator::bulk(const BulkDump& d) {
    if (d.addr.hi == 0x0E) {
        receiving_ = std::pair{d.addr.mid, d.addr.lo};
        if (auto k = kind_of_bank(d.addr.mid)) incoming_ = edit_.at(*k);
        return;
    }
    if (d.addr.hi == 0x0F) {
        if (receiving_ && incoming_) {
            auto [bank, number] = *receiving_;
            auto k = incoming_->kind();
            if (bank == edit_buffer_bank(k)) {
                edit_.at(k) = *incoming_;
                if (k == PatchKind::NormalVoice || k == PatchKind::DrumKit) voice_kind_ = k;
            } else {
                if (conform_on_store) params::conform_effects(*incoming_);
                memory_.insert_or_assign(slot(bank, number), *incoming_);
                ++writes_;
            }
        }
        receiving_.reset();
        incoming_.reset();
        return;
    }
    auto where = locate(d.addr);
    if (!where) return;
    Patch& target = (receiving_ && incoming_ && incoming_->kind() == where->first) ? *incoming_ : edit_.at(where->first);
    if (where->second + d.data.size() > target.data().size()) return;
    std::copy(d.data.begin(), d.data.end(), target.data().begin() + std::ptrdiff_t(where->second));
}

Message Simulator::send(ByteView m) {
    if (!open_ || unplugged) return msg("midi.port_unavailable", kPortName);
    if (!powered || m.empty()) return {};
    if (m[0] != 0xF0) {
        shorts_.emplace_back(m.begin(), m.end());
        const int st = m[0] & 0xF0;
        if (st == 0xB0 && m.size() >= 3 && m[1] == 0x00) msb_ = m[2];
        if (st == 0xB0 && m.size() >= 3 && m[1] == 0x20) lsb_ = m[2];
        if (st == 0xC0 && m.size() >= 2) program_change(m[1]);
        return {};
    }
    Bytes b(m.begin(), m.end());
    if (b == make_identity_request()) {
        if (drop_identity > 0) {
            --drop_identity;
            return {};
        }
        out_.push_back({0xF0, 0x7E, 0x7F, 0x06, 0x02, 0x43, 0x00, 0x41, 0x32, 0x06, 0x00, 0x00, 0x00, 0x7F, 0xF7});
        return {};
    }
    if (b.size() < 6 || b[1] != kYamahaId || b[3] != kModelHi || b[4] != kModelLo) return {};
    std::uint8_t n = b[2] & 0x0F, type = b[2] & 0xF0;
    if (device != 16 && n != device) return {};
    // Area System (hi = 00): Dump Request del blocco, Parameter Request e Parameter Change, in ogni modo
    if ((type == 0x10 || type == 0x20 || type == 0x30) && b.size() >= 9 && b[5] == 0x00 && system_.count(b[6])) {
        auto& blk = system_[b[6]];
        const std::uint8_t dev = device == 16 ? 0 : device;
        if (type == 0x20 && b.size() == 9)
            out_.push_back(make_bulk_dump(dev, {0x00, b[6], 0x00}, ByteView(blk.data(), blk.size())));
        else if (type == 0x30 && b.size() == 9 && b[7] < blk.size())
            out_.push_back({0xF0, 0x43, std::uint8_t(0x10 | dev), kModelHi, kModelLo, 0x00, b[6], b[7], blk[b[7]], 0xF7});
        else if (type == 0x10 && b.size() > 9)
            for (std::size_t i = 8; i + 1 < b.size() && b[7] + i - 8 < blk.size(); ++i) blk[b[7] + i - 8] = b[i];
        return {};
    }
    if (type == 0x30 && b.size() == 9) {  // Parameter Request: risponde con il Parameter Change di un byte
        if (auto where = locate({b[5], b[6], b[7]})) {
            const auto& t = edit_.at(where->first).data();
            if (where->second < t.size())
                out_.push_back({0xF0, 0x43, std::uint8_t(0x10 | (device == 16 ? 0 : device)), kModelHi, kModelLo, b[5], b[6], b[7], t[where->second], 0xF7});
        }
    } else if (type == 0x20 && b.size() == 9) {
        if (b[5] == 0x0E) reply_dump(b[6], b[7]);
    } else if (type == 0x00) {
        if (auto d = parse_bulk_dump(b)) bulk(*d);
    } else if (type == 0x10 && b.size() > 9) {
        if (b[5] == 0x0A && b[6] == 0x00 && b[7] == 0x01) mode_ = b[8];  // Mode Change
        // Master Number Select: in MASTER il programma si sceglie così, non con il Program Change
        if (b[5] == 0x0A && b[6] == 0x00 && b[7] == 0x00 && mode_ == 4) edit_.at(PatchKind::Master) = patch_at(0x70, b[8]);
        if (auto where = locate({b[5], b[6], b[7]})) {
            auto& t = edit_.at(where->first).data();
            for (std::size_t i = 8; i + 1 < b.size() && where->second + i - 8 < t.size(); ++i)
                t[where->second + i - 8] = b[i];
        }
    }
    return {};
}

void Simulator::program_change(int n) {
    std::optional<std::uint8_t> bank;
    // Prove del 4/12/2026: in PERFORM basta il Program Change; in MULTI senza Bank Select 63/65 cambia solo
    // la parte (qui: niente); in MASTER il Program Change non sceglie il master
    if (mode_ == 1) bank = 0x40;
    else if (mode_ == 3) { if (msb_ == 63 && lsb_ == 65 && n < 64) bank = 0x41; else return; }
    else if (mode_ == 4) return;
    else if (msb_ == 63 && lsb_ <= 3) bank = std::uint8_t(lsb_);           // PRE1-PRE4
    else if (msb_ == 0 && lsb_ == 0) bank = 0x06;                          // GM
    else if (msb_ == 63 && (lsb_ == 8 || lsb_ == 9)) bank = std::uint8_t(lsb_);  // USER1, USER2
    else if (msb_ == 63 && lsb_ == 32) bank = 0x20;                        // DR PRE
    else if (msb_ == 63 && lsb_ == 40) bank = 0x28;                        // DR USER
    if (!bank) return;
    auto k = kind_of_bank(*bank);
    if (!k) return;
    edit_.at(*k) = patch_at(*bank, std::uint8_t(n));
    if (*k == PatchKind::NormalVoice || *k == PatchKind::DrumKit) voice_kind_ = *k;
}

}  // namespace s90es::midi
