#include "s90es/version.hpp"

#include <charconv>

namespace s90es::version {
namespace {

bool numeric(std::string_view s) {
    if (s.empty()) return false;
    for (char c : s)
        if (c < '0' || c > '9') return false;
    return true;
}

std::optional<int> number(std::string_view s) {
    if (!numeric(s) || (s.size() > 1 && s[0] == '0')) return std::nullopt;
    int v = 0;
    auto [p, ec] = std::from_chars(s.data(), s.data() + s.size(), v);
    if (ec != std::errc{} || p != s.data() + s.size()) return std::nullopt;
    return v;
}

std::vector<std::string_view> split(std::string_view s, char sep) {
    std::vector<std::string_view> out;
    std::size_t start = 0;
    for (std::size_t i = 0; i <= s.size(); ++i)
        if (i == s.size() || s[i] == sep) {
            out.push_back(s.substr(start, i - start));
            start = i + 1;
        }
    return out;
}

}  // namespace

std::optional<Version> parse(std::string_view text) {
    if (!text.empty() && (text[0] == 'v' || text[0] == 'V')) text.remove_prefix(1);
    if (auto plus = text.find('+'); plus != std::string_view::npos) text = text.substr(0, plus);
    std::string_view core = text, pre;
    if (auto dash = text.find('-'); dash != std::string_view::npos) {
        core = text.substr(0, dash);
        pre = text.substr(dash + 1);
        if (pre.empty()) return std::nullopt;
    }
    auto parts = split(core, '.');
    if (parts.size() != 3) return std::nullopt;
    Version v;
    auto a = number(parts[0]), b = number(parts[1]), c = number(parts[2]);
    if (!a || !b || !c) return std::nullopt;
    v.major = *a;
    v.minor = *b;
    v.patch = *c;
    if (!pre.empty())
        for (auto id : split(pre, '.')) {
            if (id.empty()) return std::nullopt;
            v.pre.emplace_back(id);
        }
    return v;
}

int compare(const Version& a, const Version& b) {
    if (a.major != b.major) return a.major < b.major ? -1 : 1;
    if (a.minor != b.minor) return a.minor < b.minor ? -1 : 1;
    if (a.patch != b.patch) return a.patch < b.patch ? -1 : 1;
    // Una versione finale viene dopo tutte le sue pre-release
    if (a.pre.empty() || b.pre.empty()) return a.pre.empty() == b.pre.empty() ? 0 : (a.pre.empty() ? 1 : -1);
    for (std::size_t i = 0; i < a.pre.size() && i < b.pre.size(); ++i) {
        const auto& x = a.pre[i];
        const auto& y = b.pre[i];
        const bool nx = numeric(x), ny = numeric(y);
        if (nx && ny) {
            if (x.size() != y.size()) return x.size() < y.size() ? -1 : 1;  // numeri senza zeri iniziali
            if (x != y) return x < y ? -1 : 1;
        } else if (nx != ny) {
            return nx ? -1 : 1;  // i numerici vengono prima degli alfanumerici
        } else if (x != y) {
            return x < y ? -1 : 1;
        }
    }
    if (a.pre.size() != b.pre.size()) return a.pre.size() < b.pre.size() ? -1 : 1;
    return 0;
}

std::optional<std::size_t> newest(const std::vector<Release>& releases, const Version& current, bool preview) {
    std::optional<std::size_t> best;
    std::optional<Version> bestV;
    for (std::size_t i = 0; i < releases.size(); ++i) {
        const auto& r = releases[i];
        if (r.draft) continue;
        auto v = parse(r.tag);
        if (!v) continue;
        if (!preview && (r.prerelease || v->prerelease())) continue;
        if (compare(*v, current) <= 0) continue;
        if (!bestV || compare(*v, *bestV) > 0) {
            best = i;
            bestV = v;
        }
    }
    return best;
}

}  // namespace s90es::version
