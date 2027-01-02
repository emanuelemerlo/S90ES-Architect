#include "s90es/library.hpp"

#include <set>

#include "s90es/catalog.hpp"

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <map>

namespace s90es::library {

const std::vector<BankInfo>& banks() {
    static const std::vector<BankInfo> b = {
        {0x08, 0x08, PatchKind::NormalVoice, 128, "USER1", 63, 8},
        {0x09, 0x09, PatchKind::NormalVoice, 128, "USER2", 63, 9},
        {0x28, 0x28, PatchKind::DrumKit, 32, "DR USER", 63, 40},
        {0x18, 0x18, PatchKind::PlgVoice, 64, "PLG1 USER", 0, 0},
        {0x19, 0x19, PatchKind::PlgVoice, 64, "PLG2 USER", 0, 0},
        {0x1A, 0x1A, PatchKind::PlgVoice, 64, "PLG3 USER", 0, 0},
        {0x40, 0x40, PatchKind::Performance, 128, "PERFORMANCE", 0, 0},
        {0x41, 0x41, PatchKind::Multi, 64, "MULTI", 0, 0},
        {0x7F, 0x70, PatchKind::Master, 128, "MASTER", 0, 0},
    };
    return b;
}

const BankInfo* bank_info(std::uint8_t code) {
    for (const auto& b : banks())
        if (b.code == code) return &b;
    return nullptr;
}

bool has_category(PatchKind k) {
    return k == PatchKind::NormalVoice || k == PatchKind::DrumKit || k == PatchKind::PlgVoice || k == PatchKind::Performance;
}

std::string slot_label(const SlotRef& s) {
    const auto* b = bank_info(s.bank);
    char buf[48];
    if (b && b->size == 128)
        std::snprintf(buf, sizeof buf, "%s:%03d (%c%02d)", b->name, s.index + 1, 'A' + s.index / 16, s.index % 16 + 1);
    else
        std::snprintf(buf, sizeof buf, "%s:%03d", b ? b->name : "?", s.index + 1);
    return buf;
}

std::vector<PartRef> part_refs(const Patch& p) {
    std::vector<PartRef> refs;
    int parts = 0;
    bool layer_switch = false;
    if (p.kind() == PatchKind::Performance) {
        parts = 4;  // le parti PLG usano i banchi delle schede: esclusi
        layer_switch = true;
    } else if (p.kind() == PatchKind::Multi) {
        parts = 16;
    } else {
        return refs;  // master: regola da verificare (MST-09)
    }
    const auto& d = p.data();
    constexpr std::size_t kCommon = 365, kPart = 58;
    for (int i = 0; i < parts; ++i) {
        const std::size_t o = kCommon + std::size_t(i) * kPart;
        if (o + 0x20 > d.size()) break;
        if (layer_switch && !(d[o + 0x1F] & 1)) continue;
        for (const auto& b : banks()) {
            if (!b.msb || d[o] != b.msb || d[o + 1] != b.lsb) continue;
            if (d[o + 2] < b.size) refs.push_back({o, {b.code, d[o + 2]}});
        }
    }
    return refs;
}

bool Slot::operator==(const Slot& o) const {
    if (comment != o.comment || patch.has_value() != o.patch.has_value()) return false;
    return !patch || (patch->kind() == o.patch->kind() && patch->data() == o.patch->data());
}

TotalLibrary::TotalLibrary() {
    file_.model = "S90 ES";
    for (const auto& b : banks()) {
        EsAllBank eb;
        eb.code = b.code;
        eb.code2 = b.code == 0x7F ? 0x7F : 0x3F;
        eb.positions.resize(std::size_t(b.size));
        file_.banks.push_back(std::move(eb));
    }
}

TotalLibrary TotalLibrary::open(const std::filesystem::path& p) {
    TotalLibrary lib;
    lib.file_ = EsAllFile::parse(catalog::read_path(p));
    // Banchi mancanti nel file: aggiunti vuoti, così ogni posizione esiste.
    for (const auto& b : banks()) {
        if (lib.file_.bank(b.code)) continue;
        EsAllBank eb;
        eb.code = b.code;
        eb.code2 = b.code == 0x7F ? 0x7F : 0x3F;
        eb.positions.resize(std::size_t(b.size));
        lib.file_.banks.push_back(std::move(eb));
    }
    lib.path_ = p;
    return lib;
}

void TotalLibrary::save(const std::filesystem::path& p) {
    Bytes data = file_.serialize();
    // Scrittura atomica con copia della versione precedente in "<file>.bak" (LIB, Architettura §Sicurezza dei dati)
    catalog::write_atomic(p, data, true);
    path_ = p;
    modified_ = false;
}

Slot TotalLibrary::slot(const SlotRef& s) const {
    Slot r;
    const auto* b = file_.bank(s.bank);
    if (!b || s.index < 0 || std::size_t(s.index) >= b->positions.size()) return r;
    r.comment = b->positions[std::size_t(s.index)].comment;
    try {
        r.patch = file_.patch(s.bank, std::size_t(s.index));
    } catch (const FormatError&) {
        r.patch.reset();
    }
    return r;
}

std::string TotalLibrary::name(const SlotRef& s) const {
    auto v = slot(s);
    if (!v.patch) return {};
    auto n = v.patch->name();
    while (!n.empty() && n.back() == ' ') n.pop_back();
    return n;
}

void TotalLibrary::apply(Step step) {
    if (step.changes.empty()) return;
    for (const auto& c : step.changes) {
        auto* b = file_.bank(c.where.bank);
        auto& slot = b->positions[std::size_t(c.where.index)];
        slot.comment = c.after.comment;
        if (c.after.patch) file_.set_patch(c.where.bank, std::size_t(c.where.index), *c.after.patch);
        else slot.sysex.clear();
    }
    undo_.push_back(std::move(step));
    if (undo_.size() > 200) undo_.erase(undo_.begin());
    redo_.clear();
    modified_ = true;
}

void TotalLibrary::reindex(Step& step, const std::vector<std::pair<SlotRef, SlotRef>>& moved) {
    if (moved.empty()) return;
    std::map<SlotRef, SlotRef> where;
    for (const auto& [from, to] : moved) where[from] = to;
    // Stato dopo i cambi di posizione: le patch padre si leggono dai valori "after" del passo.
    std::map<SlotRef, Slot> after;
    for (const auto& c : step.changes) after[c.where] = c.after;
    for (const auto& b : banks()) {
        if (b.kind != PatchKind::Performance && b.kind != PatchKind::Multi) continue;
        for (int i = 0; i < b.size; ++i) {
            SlotRef ref{b.code, i};
            Slot cur = after.count(ref) ? after[ref] : slot(ref);
            if (!cur.patch) continue;
            bool changed = false;
            for (const auto& r : part_refs(*cur.patch)) {
                auto it = where.find(r.target);
                if (it == where.end()) continue;
                const auto* nb = bank_info(it->second.bank);
                auto& d = cur.patch->data();
                d[r.offset] = nb->msb;
                d[r.offset + 1] = nb->lsb;
                d[r.offset + 2] = std::uint8_t(it->second.index);
                changed = true;
            }
            if (!changed) continue;
            auto c = std::find_if(step.changes.begin(), step.changes.end(), [&](const Change& x) { return x.where == ref; });
            if (c != step.changes.end()) c->after = cur;
            else step.changes.push_back({ref, slot(ref), cur});
        }
    }
}

void TotalLibrary::set(const SlotRef& s, const Slot& v, const std::string& label) {
    const auto* b = bank_info(s.bank);
    if (!b || s.index < 0 || s.index >= b->size) throw FormatError(msg("esall.no_slot"));
    if (v.patch && v.patch->kind() != b->kind) throw FormatError(msg("esall.kind_mismatch"));
    Slot before = slot(s);
    if (before == v) return;
    apply({label, {{s, before, v}}});
}

void TotalLibrary::set_many(const std::vector<std::pair<SlotRef, Slot>>& values, const std::string& label) {
    Step step{label, {}};
    for (const auto& [s, v] : values) {
        const auto* b = bank_info(s.bank);
        if (!b || s.index < 0 || s.index >= b->size) continue;
        if (v.patch && v.patch->kind() != b->kind) continue;
        Slot before = slot(s);
        if (!(before == v)) step.changes.push_back({s, before, v});
    }
    apply(std::move(step));
}

std::optional<SlotRef> TotalLibrary::first_empty(const std::vector<std::uint8_t>& codes) const {
    for (auto code : codes) {
        const auto* b = bank_info(code);
        if (!b) continue;
        for (int i = 0; i < b->size; ++i)
            if (!slot({code, i}).patch) return SlotRef{code, i};
    }
    return std::nullopt;
}

void TotalLibrary::set_patch(const SlotRef& s, const Patch& p) {
    Slot v = slot(s);
    v.patch = p;
    set(s, v, "set");
}

void TotalLibrary::rename(const SlotRef& s, const std::string& name) {
    Slot v = slot(s);
    if (!v.patch) return;
    v.patch->set_name(name);
    set(s, v, "rename");
}

void TotalLibrary::set_comment(const SlotRef& s, const std::string& comment) {
    Slot v = slot(s);
    v.comment = comment;
    set(s, v, "comment");
}

int TotalLibrary::set_properties(const std::vector<SlotRef>& refs, std::optional<std::pair<int, int>> category,
                                 std::optional<std::string> comment) {
    std::vector<std::pair<SlotRef, Slot>> values;
    for (const auto& r : refs) {
        Slot v = slot(r);
        if (!v.patch) continue;
        const Slot before = v;
        if (category && has_category(v.patch->kind())) {
            auto& d = v.patch->data();
            d[12] = std::uint8_t(std::clamp(category->first, 0, 16));
            d[13] = std::uint8_t(category->first == 0 ? 0 : std::clamp(category->second, 0, 3));
        }
        if (comment) v.comment = *comment;
        if (!(v == before)) values.push_back({r, std::move(v)});
    }
    if (!values.empty()) set_many(values, "properties");
    return int(values.size());
}

void TotalLibrary::clear(const SlotRef& s) { set(s, Slot{}, "clear"); }

void TotalLibrary::swap(const SlotRef& a, const SlotRef& b) {
    if (a == b) return;
    const auto* ia = bank_info(a.bank);
    const auto* ib = bank_info(b.bank);
    if (!ia || !ib || ia->kind != ib->kind) throw FormatError(msg("esall.kind_mismatch"));
    Slot sa = slot(a), sb = slot(b);
    Step step{"swap", {{a, sa, sb}, {b, sb, sa}}};
    if (ia->kind == PatchKind::NormalVoice || ia->kind == PatchKind::DrumKit) reindex(step, {{a, b}, {b, a}});
    apply(std::move(step));
}

void TotalLibrary::move(std::uint8_t bank, std::vector<int> from, int to) {
    const auto* b = bank_info(bank);
    if (!b || from.empty()) return;
    std::sort(from.begin(), from.end());
    from.erase(std::unique(from.begin(), from.end()), from.end());
    std::vector<int> order;  // nuova sequenza di indici vecchi
    std::vector<int> rest;
    for (int i = 0; i < b->size; ++i)
        if (!std::binary_search(from.begin(), from.end(), i)) rest.push_back(i);
    // "to" è la posizione di destinazione della prima patch spostata, nel banco finale.
    int at = std::clamp(to, 0, int(rest.size()));
    order.insert(order.end(), rest.begin(), rest.begin() + at);
    order.insert(order.end(), from.begin(), from.end());
    order.insert(order.end(), rest.begin() + at, rest.end());
    Step step{"move", {}};
    std::vector<std::pair<SlotRef, SlotRef>> moved;
    for (int n = 0; n < b->size; ++n) {
        int old = order[std::size_t(n)];
        if (old == n) continue;
        SlotRef dst{bank, n};
        Slot before = slot(dst), after = slot({bank, old});
        if (!(before == after)) step.changes.push_back({dst, before, after});
        moved.push_back({{bank, old}, dst});
    }
    if (b->kind == PatchKind::NormalVoice || b->kind == PatchKind::DrumKit) reindex(step, moved);
    apply(std::move(step));
}

void TotalLibrary::paste(const std::vector<Slot>& clip, const SlotRef& to) {
    const auto* b = bank_info(to.bank);
    if (!b) return;
    Step step{"paste", {}};
    int i = to.index;
    for (const auto& c : clip) {
        if (i >= b->size) break;
        if (c.patch && c.patch->kind() != b->kind) continue;
        SlotRef dst{to.bank, i++};
        Slot before = slot(dst);
        if (!(before == c)) step.changes.push_back({dst, before, c});
    }
    apply(std::move(step));
}

void TotalLibrary::arrange(std::uint8_t bank, const std::vector<int>& rows, const std::vector<int>& order) {
    const auto* b = bank_info(bank);
    if (!b || rows.size() != order.size() || rows.empty()) return;
    {
        auto x = rows, y = order;
        std::sort(x.begin(), x.end());
        std::sort(y.begin(), y.end());
        if (x != y || std::adjacent_find(x.begin(), x.end()) != x.end()) return;
        if (x.front() < 0 || x.back() >= b->size) return;
    }
    Step step{"arrange", {}};
    std::vector<std::pair<SlotRef, SlotRef>> moved;
    for (std::size_t k = 0; k < rows.size(); ++k) {
        if (rows[k] == order[k]) continue;
        SlotRef dst{bank, rows[k]}, src{bank, order[k]};
        Slot before = slot(dst), after = slot(src);
        if (!(before == after)) step.changes.push_back({dst, before, after});
        moved.push_back({src, dst});
    }
    if (b->kind == PatchKind::NormalVoice || b->kind == PatchKind::DrumKit) reindex(step, moved);
    apply(std::move(step));
}

TotalLibrary::Clip TotalLibrary::clip(const SlotRef& s) const {
    Clip c{slot(s), {}};
    for (const auto& ch : children(s)) c.children.push_back({ch, slot(ch)});
    return c;
}

namespace {
bool same_patch(const Slot& a, const Slot& b) {
    return a.patch && b.patch && a.patch->kind() == b.patch->kind() && a.patch->data() == b.patch->data();
}
}  // namespace

TotalLibrary::PasteResult TotalLibrary::paste_family(const std::vector<Clip>& clip, const SlotRef& to, bool with_children) {
    PasteResult r;
    const auto* b = bank_info(to.bank);
    if (!b) return r;
    std::map<SlotRef, Slot> pending;  // stato dopo il passo
    auto cur = [&](const SlotRef& s) { auto it = pending.find(s); return it != pending.end() ? it->second : slot(s); };
    std::vector<SlotRef> written;
    int i = to.index;
    for (const auto& c : clip) {
        if (i >= b->size) break;
        if (c.slot.patch && c.slot.patch->kind() != b->kind) continue;
        SlotRef dst{to.bank, i++};
        pending[dst] = c.slot;
        written.push_back(dst);
        ++r.pasted;
    }
    if (with_children) {
        std::map<SlotRef, SlotRef> mapped;  // posizione d'origine -> posizione in questa libreria
        for (const auto& c : clip) {
            for (const auto& [from, child] : c.children) {
                if (mapped.count(from) || !child.patch) continue;
                if (same_patch(cur(from), child)) {
                    mapped[from] = from;
                    ++r.children_same;
                    continue;
                }
                std::optional<SlotRef> found, empty;
                for (const auto& bk : banks()) {
                    if (bk.kind != child.patch->kind() || !bk.msb) continue;
                    for (int k = 0; k < bk.size && !found; ++k) {
                        SlotRef s{bk.code, k};
                        Slot v = cur(s);
                        if (same_patch(v, child)) found = s;
                        else if (!v.patch && !empty) empty = s;
                    }
                }
                if (found) {
                    mapped[from] = *found;
                    ++r.children_reused;
                } else if (empty) {
                    pending[*empty] = child;
                    mapped[from] = *empty;
                    ++r.children_added;
                } else {
                    ++r.children_missing;
                }
            }
        }
        // Le parti delle patch incollate puntano alla nuova posizione delle voci
        for (const auto& dst : written) {
            Slot v = pending[dst];
            if (!v.patch) continue;
            bool changed = false;
            for (const auto& ref : part_refs(*v.patch)) {
                auto it = mapped.find(ref.target);
                if (it == mapped.end() || it->second == ref.target) continue;
                const auto* nb = bank_info(it->second.bank);
                auto& d = v.patch->data();
                d[ref.offset] = nb->msb;
                d[ref.offset + 1] = nb->lsb;
                d[ref.offset + 2] = std::uint8_t(it->second.index);
                changed = true;
            }
            if (changed) pending[dst] = v;
        }
    }
    Step step{"paste", {}};
    for (const auto& [where, after] : pending) {
        Slot before = slot(where);
        if (!(before == after)) step.changes.push_back({where, before, after});
    }
    apply(std::move(step));
    return r;
}

std::vector<std::vector<SlotRef>> TotalLibrary::duplicates(const std::vector<SlotRef>& scope, bool ignore_name) const {
    std::map<std::pair<int, Bytes>, std::vector<SlotRef>> groups;
    auto refs = scope;
    std::sort(refs.begin(), refs.end());
    refs.erase(std::unique(refs.begin(), refs.end()), refs.end());
    for (const auto& s : refs) {
        auto v = slot(s);
        if (!v.patch) continue;
        // Posizioni vuote come le lascia lo strumento («Init Voice», «Init Multi»…): non sono doppioni da
        // eliminare, sono posti liberi (23/12/2026: 31 «Init Multi» proposti come duplicati)
        if (v.patch->name().rfind("Init", 0) == 0) continue;
        Bytes d = v.patch->data();
        if (ignore_name)
            for (std::size_t k = 0; k < 10 && k < d.size(); ++k) d[k] = ' ';
        groups[{int(v.patch->kind()), std::move(d)}].push_back(s);
    }
    std::vector<std::vector<SlotRef>> out;
    for (auto& [k, g] : groups)
        if (g.size() > 1) out.push_back(std::move(g));
    std::sort(out.begin(), out.end(), [](const auto& a, const auto& b) { return a.front() < b.front(); });
    return out;
}

void TotalLibrary::remove_duplicates(const std::vector<std::pair<SlotRef, SlotRef>>& remove_keep) {
    Step step{"duplicates", {}};
    std::vector<std::pair<SlotRef, SlotRef>> moved;
    for (const auto& [rm, keep] : remove_keep) {
        if (rm == keep) continue;
        Slot before = slot(rm);
        if (!before.patch) continue;
        step.changes.push_back({rm, before, Slot{}});
        if (before.patch->kind() == PatchKind::NormalVoice || before.patch->kind() == PatchKind::DrumKit)
            moved.push_back({rm, keep});
    }
    reindex(step, moved);
    apply(std::move(step));
}

int TotalLibrary::import_voices(const std::vector<Patch>& voices, SlotRef start) {
    std::vector<Slot> clip;
    for (const auto& v : voices)
        if (v.kind() == PatchKind::NormalVoice) clip.push_back({v, {}});
    int done = 0;
    Step step{"import", {}};
    SlotRef at = start;
    for (const auto& c : clip) {
        const auto* b = bank_info(at.bank);
        if (at.index >= b->size) {
            if (at.bank == 0x08) at = {0x09, 0};
            else break;
        }
        step.changes.push_back({at, slot(at), c});
        ++at.index;
        ++done;
    }
    apply(std::move(step));
    return done;
}

void TotalLibrary::undo() {
    if (undo_.empty()) return;
    Step s = std::move(undo_.back());
    undo_.pop_back();
    for (auto it = s.changes.rbegin(); it != s.changes.rend(); ++it) {
        auto& slot = file_.bank(it->where.bank)->positions[std::size_t(it->where.index)];
        slot.comment = it->before.comment;
        if (it->before.patch) file_.set_patch(it->where.bank, std::size_t(it->where.index), *it->before.patch);
        else slot.sysex.clear();
    }
    redo_.push_back(std::move(s));
    modified_ = true;
}

void TotalLibrary::redo() {
    if (redo_.empty()) return;
    Step s = std::move(redo_.back());
    redo_.pop_back();
    auto keep = std::move(redo_);
    apply(std::move(s));
    redo_ = std::move(keep);
}

std::vector<SlotRef> TotalLibrary::children(const SlotRef& parent) const {
    std::vector<SlotRef> v;
    auto s = slot(parent);
    if (!s.patch) return v;
    for (const auto& r : part_refs(*s.patch))
        if (std::find(v.begin(), v.end(), r.target) == v.end()) v.push_back(r.target);
    return v;
}

std::vector<SlotRef> TotalLibrary::parents(const SlotRef& child) const {
    std::vector<SlotRef> v;
    for (const auto& b : banks()) {
        if (b.kind != PatchKind::Performance && b.kind != PatchKind::Multi) continue;
        for (int i = 0; i < b.size; ++i) {
            auto s = slot({b.code, i});
            if (!s.patch) continue;
            for (const auto& r : part_refs(*s.patch))
                if (r.target == child) {
                    v.push_back({b.code, i});
                    break;
                }
        }
    }
    return v;
}

int TotalLibrary::used(std::uint8_t bank) const {
    const auto* b = bank_info(bank);
    int n = 0;
    if (b)
        for (int i = 0; i < b->size; ++i) n += slot({bank, i}).patch ? 1 : 0;
    return n;
}

std::vector<TotalLibrary::Issue> TotalLibrary::check() const {
    std::vector<Issue> out;
    for (const auto& b : banks()) {
        if (b.kind == PatchKind::PlgVoice) {
            int n = 0, first = -1;
            for (int i = 0; i < b.size; ++i)
                if (slot({b.code, i}).patch) {
                    ++n;
                    if (first < 0) first = i;
                }
            if (n) out.push_back({Issue::Kind::NeedsBoard, {b.code, first}, {}, n});
            continue;
        }
        if (b.kind != PatchKind::Performance && b.kind != PatchKind::Multi) continue;
        for (int i = 0; i < b.size; ++i) {
            const SlotRef parent{b.code, i};
            for (const auto& c : children(parent)) {
                const auto* cb = bank_info(c.bank);
                if (!slot(c).patch) out.push_back({Issue::Kind::MissingVoice, parent, c, 0});
                else if (cb && cb->kind == PatchKind::PlgVoice) out.push_back({Issue::Kind::UsesPlgVoice, parent, c, 0});
            }
        }
    }
    return out;
}

// ---- Trasferimenti ----

Transfer::Transfer(midi::Service& s, std::vector<Item> items, bool force) : svc_(s), items_(std::move(items)), force_(force) {}

int Transfer::errors() const {
    return int(std::count_if(results_.begin(), results_.end(), [](const Result& r) { return !r.error.empty(); }));
}

bool Transfer::step(midi::Clock now) {
    if (waiting_) return false;
    if (cancelled_ || results_.size() >= items_.size()) {
        // Fine delle scritture: Bulk 11 00 00 e l'attesa, una volta sola per tutto il trasferimento
        if (writing_) {
            writing_ = false;
            waiting_ = true;
            svc_.end_write([this](const Message& e) { close_error_ = e; waiting_ = false; }, now);
            return false;
        }
        return true;
    }
    const auto& it = items_[results_.size()];
    const auto* b = bank_info(it.where.bank);
    if (!b) {
        results_.push_back({it.where, std::nullopt, msg("esall.no_slot")});
        return false;
    }
    Message e;
    waiting_ = true;
    if (it.write) {
        if (!writing_) { svc_.begin_write(); writing_ = true; }
        e = svc_.store(*it.write, b->memory, std::uint8_t(it.where.index), force_, [this, w = it.where](const Message& err) {
            results_.push_back({w, std::nullopt, err, svc_.last_readback()});
            waiting_ = false;
        }, now);
    } else {
        e = svc_.request_patch(b->kind, b->memory, std::uint8_t(it.where.index),
                               [this, w = it.where](std::optional<Patch> p, const Message& err) {
                                   results_.push_back({w, std::move(p), err});
                                   waiting_ = false;
                               }, now);
    }
    if (!e.empty()) {
        waiting_ = false;
        // Il servizio sta finendo un'altra operazione (lettura dell'editor, allineamento): si riprova
        // al prossimo giro invece di segnare la posizione come errore (prove dell'8/12/2026: una
        // lettura della memoria partita durante l'allineamento dava centinaia di errori)
        if (e.key == "midi.busy") return false;
        results_.push_back({it.where, std::nullopt, e});
        // Strumento non disponibile: inutile continuare.
        if (e.key == "midi.offline" || e.key == "midi.working_offline" || e.key == "midi.unstable_no_write" ||
            e.key == "midi.playback") cancelled_ = true;
    }
    return false;
}

// ---- File dello strumento come libreria ------------------------------------------------------

namespace {
struct YsfcKind { const char* tag; PatchKind kind; };
constexpr YsfcKind kYsfcKinds[] = {
    {"NVC", PatchKind::NormalVoice}, {"DVC", PatchKind::DrumKit}, {"PVC", PatchKind::PlgVoice},
    {"PFM", PatchKind::Performance}, {"MLT", PatchKind::Multi},   {"MST", PatchKind::Master},
};
// Banco della libreria per un oggetto del file: voci normali e PLG hanno il banco nell'indice,
// gli altri tipi un banco solo (l'indice ha 00)
std::uint8_t bank_code_for(PatchKind k, std::uint8_t file_bank) {
    switch (k) {
        case PatchKind::NormalVoice: return file_bank;
        case PatchKind::PlgVoice: return file_bank;
        case PatchKind::DrumKit: return 0x28;
        case PatchKind::Performance: return 0x40;
        case PatchKind::Multi: return 0x41;
        case PatchKind::Master: return 0x7F;
        default: return 0;
    }
}
}  // namespace

TotalLibrary library_from_ysfc(const YsfcFile& f) {
    TotalLibrary lib;
    std::vector<std::pair<SlotRef, Slot>> values;
    for (const auto& k : kYsfcKinds) {
        if (!f.chunk(std::string("E") + k.tag)) continue;
        for (const auto& o : f.objects(k.tag)) {
            const std::uint8_t code = bank_code_for(k.kind, o.bank);
            const auto* b = bank_info(code);
            if (!b || o.number >= b->size) continue;
            Slot s;
            s.patch = f.patch(o, k.kind);
            values.push_back({{code, o.number}, std::move(s)});
        }
    }
    if (!values.empty()) lib.set_many(values, "open");
    lib.mark_unmodified();
    return lib;
}

TotalLibrary library_from_classic_editor(const ClassicEditorFile& f) {
    TotalLibrary lib;
    std::vector<std::pair<SlotRef, Slot>> values;
    auto put = [&](std::uint8_t code, int n, const Patch& p) {
        Slot s;
        s.patch = p;
        values.push_back({{code, n}, std::move(s)});
    };
    for (std::size_t i = 0; i < f.voices.size() && i < 256; ++i) put(std::uint8_t(0x08 + i / 128), int(i % 128), f.voices[i]);
    for (std::size_t i = 0; i < f.drums.size() && i < 32; ++i) put(0x28, int(i), f.drums[i]);
    for (std::size_t i = 0; i < f.plg.size() && i < 192; ++i) put(std::uint8_t(0x18 + i / 64), int(i % 64), f.plg[i]);
    if (!values.empty()) lib.set_many(values, "open");
    return lib;
}

TotalLibrary library_from_sysex(const SysexPatches& f, int* unplaced) {
    TotalLibrary lib;
    std::vector<std::pair<SlotRef, Slot>> values;
    std::set<SlotRef> taken;
    std::vector<const SysexPatch*> loose;
    for (const auto& sp : f.patches) {
        const BankInfo* bank = nullptr;
        if (sp.memory)
            for (const auto& b : banks())
                if (b.memory == *sp.memory && b.kind == sp.patch.kind()) bank = &b;
        if (bank && sp.number >= 0 && sp.number < bank->size && !taken.count({bank->code, sp.number})) {
            Slot s;
            s.patch = sp.patch;
            taken.insert({bank->code, sp.number});
            values.push_back({{bank->code, sp.number}, std::move(s)});
        } else {
            loose.push_back(&sp);
        }
    }
    int left = 0;
    for (const auto* sp : loose) {
        bool placed = false;
        for (const auto& b : banks()) {
            if (b.kind != sp->patch.kind()) continue;
            for (int i = 0; i < b.size && !placed; ++i) {
                if (taken.count({b.code, i})) continue;
                Slot s;
                s.patch = sp->patch;
                taken.insert({b.code, i});
                values.push_back({{b.code, i}, std::move(s)});
                placed = true;
            }
            if (placed) break;
        }
        if (!placed) ++left;
    }
    if (!values.empty()) lib.set_many(values, "open");
    if (unplaced) *unplaced = left;
    return lib;
}

bool has_non_voice_patches(const TotalLibrary& lib) {
    for (const auto& b : banks())
        if (b.kind == PatchKind::Performance || b.kind == PatchKind::Multi || b.kind == PatchKind::Master)
            for (int i = 0; i < b.size; ++i)
                if (lib.slot({b.code, i}).patch) return true;
    return false;
}

bool has_comments(const TotalLibrary& lib) {
    for (const auto& b : banks())
        for (int i = 0; i < b.size; ++i)
            if (!lib.slot({b.code, i}).comment.empty()) return true;
    return false;
}

namespace {
std::vector<Patch> bank_patches(const TotalLibrary& lib, PatchKind kind, const std::function<Patch(PatchKind)>& init) {
    std::vector<Patch> out;
    for (const auto& b : banks())
        if (b.kind == kind)
            for (int i = 0; i < b.size; ++i) {
                auto p = lib.slot({b.code, i}).patch;
                out.push_back(p ? *p : init(kind));
            }
    return out;
}
}  // namespace

Bytes voice_file_from_library(const TotalLibrary& lib, bool voice_editor, const std::function<Patch(PatchKind)>& init) {
    return build_voice_file(bank_patches(lib, PatchKind::NormalVoice, init), bank_patches(lib, PatchKind::DrumKit, init),
                            bank_patches(lib, PatchKind::PlgVoice, init), voice_editor);
}

Bytes all_file_from_library(const TotalLibrary& lib, const YsfcFile& all_template, const std::function<Patch(PatchKind)>& init) {
    auto groups = ysfc_groups(all_template);
    for (auto& g : groups) {
        for (const auto& k : kYsfcKinds) {
            if (g.kind_tag != k.tag) continue;
            std::vector<YsfcItem> items;
            for (const auto& b : banks()) {
                if (b.kind != k.kind) continue;
                for (int i = 0; i < b.size; ++i) {
                    auto p = lib.slot({b.code, i}).patch;
                    const std::uint8_t file_bank = (k.kind == PatchKind::NormalVoice || k.kind == PatchKind::PlgVoice) ? b.code : 0;
                    items.push_back(ysfc_item(p ? *p : init(k.kind), file_bank, std::uint8_t(i)));
                }
            }
            if (items.size() != g.items.size()) throw FormatError(msg("ysfc.incomplete_banks"));
            g.items = std::move(items);
        }
    }
    return build_ysfc(all_template.model_code(), all_template.file_type(), groups, ysfc_root_id(all_template));
}

}  // namespace s90es::library
