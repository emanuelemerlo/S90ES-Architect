#include "s90es/ysfc.hpp"

#include <algorithm>
#include <cstring>
#include <map>

namespace s90es {

namespace {
constexpr std::size_t kHeader = 0x80, kDirEnd = 0x200, kChunkHeader = 32, kEntry = 32;

std::string tag_at(ByteView b, std::size_t o) { return std::string(b.begin() + o, b.begin() + o + 4); }

std::string trim(std::string s) {
    while (!s.empty() && (s.back() == ' ' || s.back() == '\0')) s.pop_back();
    return s;
}
}  // namespace

bool looks_like_ysfc(ByteView b) {
    return b.size() >= kDirEnd && std::memcmp(b.data() + 0x30, "YSFC", 4) == 0;
}

bool is_sample_file(ByteView b) {
    return looks_like_ysfc(b) && std::memcmp(b.data() + 6, "SAMPLE", 6) == 0;
}

YsfcFile YsfcFile::parse(ByteView b) {
    if (!looks_like_ysfc(b)) throw FormatError(msg("ysfc.not_container"));
    if (is_sample_file(b)) throw FormatError(msg("ysfc.sample_file"));
    YsfcFile f;
    f.header_.assign(b.begin(), b.begin() + kHeader);

    std::vector<std::pair<std::string, std::uint32_t>> dir;
    std::size_t o = kHeader;
    while (o + 8 <= kDirEnd) {
        auto t = b.subspan(o, 4);
        bool empty = std::all_of(t.begin(), t.end(), [](auto c) { return c == 0; }) ||
                     std::all_of(t.begin(), t.end(), [](auto c) { return c == 0xFF; });
        if (empty) break;
        dir.emplace_back(tag_at(b, o), read_be32(b, o + 4));
        o += 8;
    }
    f.dir_fill_ = o < kDirEnd ? b[o] : 0;
    for (std::size_t i = o; i < kDirEnd; ++i)
        if (b[i] != f.dir_fill_) throw FormatError(msg("ysfc.dir_fill"));

    std::size_t expect = kDirEnd;
    for (std::size_t i = 0; i < dir.size(); ++i) {
        const auto& [tag, off] = dir[i];
        if (off != expect) throw FormatError(msg("ysfc.not_contiguous", tag));
        std::size_t end = i + 1 < dir.size() ? dir[i + 1].second : b.size();
        if (end < off || end > b.size()) throw FormatError(msg("ysfc.dir_unordered"));
        YsfcChunk c{tag, Bytes(b.begin() + off, b.begin() + std::ptrdiff_t(end)), true};
        if (end - off >= kChunkHeader && tag_at(b, off) == tag && read_be32(b, off + 4) == end - off) {
            // blocco regolare
        } else if (std::all_of(c.raw.begin(), c.raw.end(), [](auto x) { return x == 0; })) {
            c.proper = false;  // segnaposto vuoto
        } else {
            throw FormatError(msg("ysfc.bad_chunk", tag));
        }
        f.chunks_.push_back(std::move(c));
        expect = end;
    }
    return f;
}

Bytes YsfcFile::serialize() const {
    Bytes out = header_;
    out.resize(kDirEnd, dir_fill_);
    std::size_t o = kHeader, off = kDirEnd;
    for (const auto& c : chunks_) {
        if (o + 8 > kDirEnd) throw FormatError(msg("ysfc.too_many_chunks"));
        std::memcpy(out.data() + o, c.tag.data(), 4);
        write_be32(out, o + 4, std::uint32_t(off));
        o += 8;
        off += c.raw.size();
    }
    for (const auto& c : chunks_) {
        std::size_t at = out.size();
        out.insert(out.end(), c.raw.begin(), c.raw.end());
        if (c.proper) write_be32(out, at + 4, std::uint32_t(c.raw.size()));
    }
    return out;
}

std::string YsfcFile::model_code() const { return std::string(header_.begin(), header_.begin() + 5); }

std::string YsfcFile::file_type() const {
    std::string t(header_.begin() + 5, header_.begin() + 16);
    t.erase(0, t.find_first_not_of(' '));
    return trim(t);
}

YsfcModel YsfcFile::model() const {
    auto m = model_code();
    if (m == " 8E24") return YsfcModel::S90ES;
    if (m == "A0745") return YsfcModel::MotifES;
    if (m == " 8E57") return YsfcModel::MO;
    return YsfcModel::Other;
}

const YsfcChunk* YsfcFile::chunk(const std::string& tag) const {
    for (const auto& c : chunks_)
        if (c.tag == tag && c.proper) return &c;
    return nullptr;
}

YsfcChunk* YsfcFile::chunk_mut(const std::string& tag) {
    for (auto& c : chunks_)
        if (c.tag == tag && c.proper) return &c;
    return nullptr;
}

std::vector<YsfcObject> YsfcFile::objects(const std::string& k) const {
    std::vector<YsfcObject> out;
    const auto* e = chunk("E" + k);
    const auto* d = chunk("D" + k);
    if (!e || !d) return out;
    ByteView eb(e->raw), db(d->raw);
    for (std::size_t p = kChunkHeader, i = 0; p + kEntry <= eb.size(); p += kEntry, ++i) {
        auto en = eb.subspan(p, kEntry);
        if (en[0] == 0xFF && en[1] == 0xFF && en[2] == 0xFF && en[3] == 0xFF) continue;
        YsfcObject o;
        o.kind_tag = k;
        o.entry = i;
        std::string raw_name(en.begin(), en.begin() + 16);
        o.name = trim(raw_name.substr(0, raw_name.find('\0')));
        o.bank = en[17];
        o.number = en[19];
        o.size = read_be32(eb, p + 20);
        const std::size_t rec = read_be32(eb, p + 24);
        o.id = read_be32(eb, p + 28);
        if (rec < kChunkHeader || rec > db.size() || kEntry > db.size() - rec)
            throw FormatError(msg("ysfc.data_past_end", k));
        o.data_offset = read_be32(db, rec + 8);
        if (o.data_offset > db.size() || o.size > db.size() - o.data_offset)
            throw FormatError(msg("ysfc.data_past_end", k));
        out.push_back(o);
    }
    return out;
}

ByteView YsfcFile::object_data(const YsfcObject& o) const {
    const auto* d = chunk("D" + o.kind_tag);
    if (!d || o.data_offset > d->raw.size() || o.size > d->raw.size() - o.data_offset)
        throw FormatError(msg("ysfc.data_past_end", o.kind_tag));
    return ByteView(d->raw).subspan(o.data_offset, o.size);
}

void YsfcFile::set_object_data(const YsfcObject& o, ByteView data) {
    if (data.size() != o.size || data.size() < 10) throw FormatError(msg("ysfc.size_mismatch"));
    auto* d = chunk_mut("D" + o.kind_tag);
    if (!d || o.data_offset > d->raw.size() || o.size > d->raw.size() - o.data_offset)
        throw FormatError(msg("ysfc.data_past_end", o.kind_tag));
    auto* e = chunk_mut("E" + o.kind_tag);
    if (!e || o.entry > e->raw.size() / kEntry ||
        kChunkHeader > e->raw.size() || o.entry > (e->raw.size() - kChunkHeader) / kEntry ||
        kEntry > e->raw.size() - kChunkHeader - o.entry * kEntry)
        throw FormatError(msg("ysfc.data_past_end", o.kind_tag));
    std::copy(data.begin(), data.end(), d->raw.begin() + std::ptrdiff_t(o.data_offset));

    // Nome nell'indice (10 caratteri, il resto dei 16 byte invariato) e nella voce DROT con lo stesso id.
    const std::size_t p = kChunkHeader + o.entry * kEntry;
    std::copy(data.begin(), data.begin() + 10, e->raw.begin() + std::ptrdiff_t(p));
    if (auto* r = chunk_mut("DROT")) {
        for (std::size_t q = kChunkHeader; q + 32 <= r->raw.size(); q += 32) {
            if (tag_at(r->raw, q) == "E" + o.kind_tag && read_be32(r->raw, q + 4) == o.id) {
                std::copy(data.begin(), data.begin() + 10, r->raw.begin() + std::ptrdiff_t(q + 16));
                break;
            }
        }
    }
}

Patch YsfcFile::patch(const YsfcObject& o, PatchKind kind) const {
    auto d = object_data(o);
    std::size_t need = data_size(kind);
    if (kind == PatchKind::DrumKit && d.size() == 265 + 96 * 50) d = d.first(need);
    if (d.size() != need)
        throw FormatError(msg("ysfc.object_size", std::to_string(d.size()), std::to_string(need)));
    return Patch(kind, Bytes(d.begin(), d.end()));
}

// ---- Costruzione da zero --------------------------------------------------------------------

namespace {
void put_be32(Bytes& b, std::uint32_t v) {
    for (int i = 3; i >= 0; --i) b.push_back(std::uint8_t(v >> (8 * i)));
}
void put_text(Bytes& b, const std::string& s, std::size_t n, std::uint8_t fill) {
    for (std::size_t i = 0; i < n; ++i) b.push_back(i < s.size() ? std::uint8_t(s[i]) : fill);
}
Bytes chunk_head(const std::string& tag) {
    Bytes c;
    put_text(c, tag, 4, ' ');
    put_be32(c, 0);  // lunghezza, scritta alla fine
    c.resize(kChunkHeader, 0xFF);
    return c;
}
void close_chunk(Bytes& c) { write_be32(c, 4, std::uint32_t(c.size())); }
std::size_t pad16(std::size_t n) { return (n + 15) / 16 * 16; }
}  // namespace

Bytes build_ysfc(const std::string& model_code, const std::string& file_type, const std::vector<YsfcGroup>& groups,
                 std::uint32_t root_id) {
    Bytes header;
    put_text(header, model_code, 5, ' ');
    header.push_back(' ');
    put_text(header, file_type, 10, ' ');
    put_text(header, "Ver 01.00", 16, ' ');
    header.resize(0x30, 0xFF);
    put_text(header, "YSFC", 4, ' ');
    header.resize(kHeader, 0xFF);

    // id in ordine di gruppo e di posizione
    std::vector<std::vector<std::uint32_t>> ids;
    std::uint32_t next = 1;
    for (const auto& g : groups) {
        ids.emplace_back();
        for (std::size_t i = 0; i < g.items.size(); ++i) ids.back().push_back(next++);
    }
    const std::uint32_t total = next - 1;

    std::vector<std::pair<std::string, Bytes>> e_chunks, d_chunks;
    // EROT: una voce "root"
    {
        Bytes c = chunk_head("EROT");
        put_text(c, "root", 16, ' ');
        put_be32(c, 0);
        put_be32(c, 0);
        put_be32(c, std::uint32_t(kChunkHeader));
        put_be32(c, root_id);
        close_chunk(c);
        e_chunks.emplace_back("EROT", std::move(c));
    }
    // DROT
    Bytes rot = chunk_head("DROT");
    put_be32(rot, 0);
    put_be32(rot, total);
    put_be32(rot, std::uint32_t(kChunkHeader + 32 + std::size_t(total) * 32));
    rot.resize(kChunkHeader + 32, 0xFF);

    for (std::size_t gi = 0; gi < groups.size(); ++gi) {
        const auto& g = groups[gi];
        Bytes e = chunk_head("E" + g.kind_tag), d = chunk_head("D" + g.kind_tag);
        const std::size_t n = g.items.size();
        std::size_t data_at = kChunkHeader + n * 32;
        Bytes table, data;
        for (std::size_t i = 0; i < n; ++i) {
            const auto& it = g.items[i];
            const std::uint32_t id = ids[gi][i];
            const std::size_t rec = kChunkHeader + i * 32;
            // indice
            put_text(e, it.name, 16, 0x00);
            e.push_back(0);
            e.push_back(it.bank);
            e.push_back(0);
            e.push_back(it.number);
            put_be32(e, std::uint32_t(it.data.size()));
            put_be32(e, std::uint32_t(rec));
            put_be32(e, id);
            // tabella dei record e dati
            put_be32(table, id);
            put_be32(table, 0);
            put_be32(table, std::uint32_t(data_at + data.size()));
            table.resize(table.size() + 20, 0xFF);
            data.insert(data.end(), it.data.begin(), it.data.end());
            data.resize(data.size() + (pad16(it.data.size()) - it.data.size()), 0xFF);
            // radice
            put_text(rot, "E" + g.kind_tag, 4, ' ');
            put_be32(rot, id);
            rot.push_back(it.category);
            rot.push_back(it.root_bank);
            rot.push_back(0);
            rot.push_back(it.number);
            rot.resize(rot.size() + 4, 0xFF);
            put_text(rot, it.name, 16, 0x00);
        }
        d.insert(d.end(), table.begin(), table.end());
        d.insert(d.end(), data.begin(), data.end());
        close_chunk(e);
        close_chunk(d);
        e_chunks.emplace_back("E" + g.kind_tag, std::move(e));
        d_chunks.emplace_back("D" + g.kind_tag, std::move(d));
    }
    close_chunk(rot);
    d_chunks.insert(d_chunks.begin(), {"DROT", std::move(rot)});

    Bytes out = header;
    out.resize(kDirEnd, 0x00);
    std::size_t dir = kHeader, off = kDirEnd;
    for (auto* list : {&e_chunks, &d_chunks})
        for (const auto& [tag, c] : *list) {
            if (dir + 8 > kDirEnd) throw FormatError(msg("ysfc.too_many_chunks"));
            std::memcpy(out.data() + dir, tag.data(), 4);
            write_be32(out, dir + 4, std::uint32_t(off));
            dir += 8;
            off += c.size();
        }
    for (auto* list : {&e_chunks, &d_chunks})
        for (const auto& [tag, c] : *list) out.insert(out.end(), c.begin(), c.end());
    return out;
}

std::uint32_t ysfc_root_id(const YsfcFile& f) {
    const auto* r = f.chunk("EROT");
    return r && r->raw.size() >= kChunkHeader + kEntry ? read_be32(r->raw, kChunkHeader + 28) : 0;
}

std::vector<YsfcGroup> ysfc_groups(const YsfcFile& f) {
    // categoria dalla radice, per tag e id
    std::map<std::pair<std::string, std::uint32_t>, std::pair<std::uint8_t, std::uint8_t>> cat;
    if (const auto* r = f.chunk("DROT"))
        for (std::size_t q = kChunkHeader + 32; q + 32 <= r->raw.size(); q += 32)
            cat[{tag_at(r->raw, q), read_be32(r->raw, q + 4)}] = {r->raw[q + 8], r->raw[q + 9]};
    std::vector<YsfcGroup> out;
    for (const auto& c : f.chunks()) {
        if (c.tag.size() != 4 || c.tag[0] != 'E' || c.tag == "EROT") continue;
        YsfcGroup g{c.tag.substr(1), {}};
        for (const auto& o : f.objects(g.kind_tag)) {
            const auto& e = f.chunk(c.tag)->raw;
            std::size_t p = kChunkHeader + o.entry * kEntry;
            std::string raw(e.begin() + std::ptrdiff_t(p), e.begin() + std::ptrdiff_t(p + 16));
            while (!raw.empty() && raw.back() == '\0') raw.pop_back();
            auto d = f.object_data(o);
            auto [category, root_bank] = cat[{c.tag, o.id}];
            g.items.push_back({raw, category, o.bank, o.number, Bytes(d.begin(), d.end()), root_bank});
        }
        out.push_back(std::move(g));
    }
    return out;
}

namespace {
// Tasto non usato dei drum kit (23 dopo i 73 dello strumento)
constexpr std::uint8_t kUnusedDrumKey[50] = {
    0x01, 0x00, 0x00, 0x00, 0x01, 0x00, 0x05, 0x7C, 0x3F, 0x00, 0x00, 0x40, 0x00, 0x40, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x7F, 0x40, 0x00, 0x00, 0x60, 0x50, 0x00, 0x00, 0x00, 0x7F, 0x00, 0x00, 0x40, 0x40, 0x40,
    0x00, 0x01, 0x7F, 0x40, 0x10, 0x40, 0x00, 0x00, 0x00, 0x00, 0x00, 0x36, 0x40, 0x01, 0x67, 0x40};

// Voce PLG «----------» dei file Yamaha: il record più frequente fra le posizioni PLG vuote degli esempi
// (2494 volte su 6234, file di provenienze diverse)
constexpr std::uint8_t kEmptyPlg[349] = {
    0x2D, 0x2D, 0x2D, 0x2D, 0x2D, 0x2D, 0x2D, 0x2D, 0x2D, 0x2D, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x01, 0x12, 0x00, 0x01, 0x03, 0x00, 0x7F, 0x01, 0x7F, 0x00, 0x00, 0x00,
    0x02, 0x00, 0x00, 0x64, 0x00, 0x64, 0x01, 0x00, 0x01, 0x0A, 0x7F, 0x7F, 0x7F, 0x7F, 0x7F, 0x7F,
    0x7F, 0x7F, 0x7F, 0x7F, 0x02, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40,
    0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40,
    0x40, 0x00, 0x64, 0x01, 0x01, 0x01, 0x00, 0x42, 0x3E, 0x00, 0x00, 0x40, 0x01, 0x00, 0x00, 0x01,
    0x00, 0x00, 0x15, 0x00, 0x0A, 0x00, 0x1D, 0x00, 0x17, 0x00, 0x2B, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x2D, 0x00, 0x04, 0x00, 0x49, 0x00, 0x09, 0x00, 0x40, 0x00,
    0x00, 0x40, 0x40, 0x05, 0x00, 0x00, 0x06, 0x00, 0x36, 0x00, 0x4D, 0x00, 0x6A, 0x00, 0x00, 0x00,
    0x1C, 0x00, 0x40, 0x00, 0x2E, 0x00, 0x40, 0x00, 0x00, 0x00, 0x2E, 0x00, 0x40, 0x00, 0x0A, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x60, 0x40, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x2E,
    0x00, 0x40, 0x00, 0x0A, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x08, 0x00, 0x00, 0x40,
    0x00, 0x09, 0x00, 0x00, 0x40, 0x00, 0x00, 0x00, 0x00, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40,
    0x40, 0x0A, 0x00, 0x00, 0x40, 0x40, 0x40, 0x00, 0x00, 0x00, 0x10, 0x40, 0x40, 0x00, 0x00, 0x00,
    0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x0C, 0x36, 0x40, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x7F, 0x7F, 0x7F, 0x00,
};
}  // namespace

Patch empty_plg_voice() { return Patch(PatchKind::PlgVoice, Bytes(std::begin(kEmptyPlg), std::end(kEmptyPlg))); }

Bytes ysfc_record(const Patch& p) {
    Bytes d = p.data();
    if (p.kind() == PatchKind::DrumKit)
        for (int k = 0; k < 23; ++k) d.insert(d.end(), std::begin(kUnusedDrumKey), std::end(kUnusedDrumKey));
    return d;
}

YsfcItem ysfc_item(const Patch& p, std::uint8_t bank, std::uint8_t number) {
    const auto& d = p.data();
    std::uint8_t category = 0;
    if (p.kind() != PatchKind::Multi && p.kind() != PatchKind::Master && d.size() > 12) category = d[12];
    std::uint8_t index_bank = bank, root_bank = bank;
    switch (p.kind()) {
        case PatchKind::DrumKit: index_bank = 0; root_bank = 0x28; break;
        case PatchKind::Performance: index_bank = 0; root_bank = 0x40; break;
        case PatchKind::Multi: index_bank = 0; root_bank = 0x41; break;
        case PatchKind::Master: index_bank = 0; root_bank = 0; break;
        default: break;
    }
    return {std::string(d.begin(), d.begin() + 10), category, index_bank, number, ysfc_record(p), root_bank};
}

Bytes build_voice_file(const std::vector<Patch>& normal, const std::vector<Patch>& drums,
                       const std::vector<Patch>& plg, bool voice_editor) {
    if (normal.size() != 256 || drums.size() != 32 || plg.size() != 192)
        throw FormatError(msg("ysfc.incomplete_banks"));
    YsfcGroup nvc{"NVC", {}}, dvc{"DVC", {}}, pvc{"PVC", {}}, wfm{"WFM", {}};
    for (std::size_t i = 0; i < 256; ++i) nvc.items.push_back(ysfc_item(normal[i], std::uint8_t(0x08 + i / 128), std::uint8_t(i % 128)));
    for (std::size_t i = 0; i < 32; ++i) dvc.items.push_back(ysfc_item(drums[i], 0, std::uint8_t(i)));
    for (std::size_t i = 0; i < 192; ++i) pvc.items.push_back(ysfc_item(plg[i], std::uint8_t(0x18 + i / 64), std::uint8_t(i % 64)));
    return build_ysfc(" 8E24", voice_editor ? "VCE EDITOR" : "VOICE", {nvc, dvc, pvc, wfm});
}

}  // namespace s90es
