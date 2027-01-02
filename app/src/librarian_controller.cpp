#include "librarian_controller.hpp"

#include "catalog_controller.hpp"
#include "category_names.hpp"
#include "core_text.hpp"
#include "midi_controller.hpp"
#include "patch_editor_controller.hpp"
#include "s90es/convert_s90.hpp"
#include "s90es/ysfc.hpp"
#include "s90es/sysex_file.hpp"
#include "presets.hpp"
#include "s90es/catalog.hpp"
#include "s90es/params.hpp"
#include "app_log.hpp"
#include "audition.hpp"

#include <QTimer>
#include <QLocale>
#include <QJsonObject>
#include <QJsonDocument>
#include <QJsonArray>
#include <QPointer>

#include <QFile>
#include <QSaveFile>
#include <QRegularExpression>
#include <QFileInfo>
#include <QDateTime>
#include <QDir>
#include <QSettings>
#include <QStandardPaths>
#include <QTextStream>
#include <algorithm>

namespace lb = s90es::library;
namespace ct = s90es::catalog;

// File dello strumento (YSFC S90 ES) che la libreria apre e scrive
static bool isInstrumentExt(const QString& ext) {
    return ext == QLatin1String("s7a") || ext == QLatin1String("s7v") || ext == QLatin1String("s7e");
}

// SysEx dell'S90 ES e file di una sola patch di ES Tools (LIB-64)
static const QStringList& sysexExt() {
    static const QStringList e{QStringLiteral("syx"), QStringLiteral("voi"), QStringLiteral("drm"), QStringLiteral("prf"),
                               QStringLiteral("mix"), QStringLiteral("mst")};
    return e;
}

namespace {

QString q(const std::string& s) { return QString::fromUtf8(s.data(), qsizetype(s.size())); }

std::filesystem::path pathOf(const QUrl& u) {
    return ct::from_utf8(u.toLocalFile().toStdString());
}

QString kindName(s90es::PatchKind k) {
    switch (k) {
        case s90es::PatchKind::NormalVoice: return QStringLiteral("Voice");
        case s90es::PatchKind::DrumKit: return QStringLiteral("Drum Kit");
        case s90es::PatchKind::PlgVoice: return QStringLiteral("PLG");
        case s90es::PatchKind::Performance: return QStringLiteral("Performance");
        case s90es::PatchKind::Multi: return QStringLiteral("Multi");
        case s90es::PatchKind::Master: return QStringLiteral("Master");
    }
    return {};
}

// Indice nell'elenco di categoryChoices(): 0 nessuna, poi 3 sottocategorie per ogni categoria principale
int categoryIndex(int main, int sub) {
    if (main <= 0 || main >= 17) return 0;
    return 1 + (main - 1) * 3 + std::clamp(sub, 1, 3) - 1;
}

QString categoryOf(const lb::Slot& s) {
    if (!s.patch || !lb::has_category(s.patch->kind())) return QString();
    const auto& d = s.patch->data();
    return d.size() > 13 ? q(ct::category_name(d[12], d[13])) : QString();
}

}  // namespace

// ---- Modello delle posizioni ----

QHash<int, QByteArray> SlotsModel::roleNames() const {
    return {{LabelRole, "label"}, {NameRole, "name"}, {CategoryRole, "category"}, {CommentRole, "comment"},
            {EmptyRole, "empty"}, {ParentRole, "isParent"}, {ChildRole, "isChild"}, {SlotRole, "slot"}};
}

int SlotsModel::rowCount(const QModelIndex&) const {
    const auto* b = lb::bank_info(bank_);
    return lib_ && b ? b->size : 0;
}

int SlotsModel::rowOf(int slot) const {
    if (order_.empty()) return slot;
    auto it = std::find(order_.begin(), order_.end(), slot);
    return it == order_.end() ? -1 : int(it - order_.begin());
}

void SlotsModel::reset(const lb::TotalLibrary* lib, std::uint8_t bank, std::set<lb::SlotRef> parents, std::set<lb::SlotRef> children,
                       std::vector<int> order) {
    beginResetModel();
    order_ = std::move(order);
    lib_ = lib;
    bank_ = bank;
    parents_ = std::move(parents);
    children_ = std::move(children);
    endResetModel();
}

QVariant SlotsModel::data(const QModelIndex& index, int role) const {
    if (!lib_ || !index.isValid()) return {};
    lb::SlotRef r{bank_, slotAt(index.row())};
    switch (role) {
        case SlotRole: return r.index;
        case LabelRole: return q(lb::slot_label(r));
        case NameRole: return q(lib_->name(r));
        case CategoryRole: return categoryOf(lib_->slot(r));
        case CommentRole: return q(lib_->slot(r).comment);
        case EmptyRole: return !lib_->slot(r).patch.has_value();
        case ParentRole: return parents_.count(r) > 0;
        case ChildRole: return children_.count(r) > 0;
    }
    return {};
}

// ---- Controller ----

LibrarianController::LibrarianController(MidiController* midi, CatalogController* catalog, QObject* parent)
    : QObject(parent), midi_(midi), catalog_(catalog) {
    docs_.push_back(std::make_unique<lb::TotalLibrary>());
    audition_ = new Audition(midi_, this);
    midi_->mirrorPatch = [self = QPointer<LibrarianController>(this)](std::uint8_t code, int index) -> std::optional<s90es::Patch> {
        if (!self) return std::nullopt;
        const auto* b = lb::bank_info(code);
        if (!b || index < 0 || index >= b->size) return std::nullopt;
        return self->mirror_.slot(lb::SlotRef{code, index}).patch;
    };
    connect(audition_, &Audition::playingChanged, this, &LibrarianController::listeningChanged);
    QSettings st;
    startup_ = st.value(QStringLiteral("librarian/startup"), QStringLiteral("instrument")).toString();
    pasteChildren_ = st.value(QStringLiteral("librarian/pasteChildren"), QStringLiteral("ask")).toString();
    autoListen_ = st.value(QStringLiteral("librarian/autoListen"), false).toBool();
    mirrorSave_.setSingleShot(true);
    mirrorSave_.setInterval(1500);
    connect(&mirrorSave_, &QTimer::timeout, this, [this] {
        try {
            QDir().mkpath(QFileInfo(mirrorPath()).absolutePath());
            mirror_.save(ct::from_utf8(mirrorPath().toStdString()));
        } catch (const s90es::FormatError& e) {
            AppLog::event(AppLog::Level::Warning, QStringLiteral("librarian"), QStringLiteral("mirror.save_failed"),
                          {{QStringLiteral("error"), coreText(e.message())}});
        }
    });
    if (midi_)
        connect(midi_, &MidiController::memoryKnown, this, [this](int memory, int number, const s90es::Patch& p) {
            for (const auto& b : lb::banks())
                if (b.memory == memory && b.kind == p.kind()) { noteInstrument({b.code, number}, p); return; }
        });
    loadMirror();
    loadRecoveryList();
    QDir().mkpath(libraryFolder());
    autosave_.setInterval(qEnvironmentVariableIntValue("S90ES_AUTOSAVE_MS") > 0 ? qEnvironmentVariableIntValue("S90ES_AUTOSAVE_MS")
                                                                              : 60 * 1000);  // prove: intervallo più breve
    connect(&autosave_, &QTimer::timeout, this, [this] { writeRecovery(); });
    autosave_.start();
    timer_.setInterval(2);
    connect(&timer_, &QTimer::timeout, this, [this] {
        if (!transfer_) return;
        if (transfer_->step(midi_->now())) {
            finishTransfer();
            return;
        }
        progressText_ = tr("%1: %2 of %3").arg(transferWhat_).arg(transfer_->done()).arg(transfer_->total());
        emit progressChanged();
    });
    refresh();
}

QVariantList LibrarianController::banks() const {
    QVariantList l;
    for (const auto& b : lb::banks()) {
        int used = 0;
        for (int i = 0; i < b.size; ++i) used += lib().slot({b.code, i}).patch.has_value();
        l << QVariantMap{{"code", int(b.code)}, {"name", QString::fromLatin1(b.name)}, {"size", b.size}, {"used", used},
                         {"kind", kindName(b.kind)}, {"plg", b.kind == s90es::PatchKind::PlgVoice}};
    }
    return l;
}

void LibrarianController::setBank(int code) {
    if (code == bank_ || !lb::bank_info(std::uint8_t(code))) return;
    bank_ = code;
    refresh();
    emit bankChanged();
}

bool LibrarianController::isVoiceBank() const {
    const auto* b = lb::bank_info(std::uint8_t(bank_));
    return b && b->kind == s90es::PatchKind::NormalVoice;
}

QString LibrarianController::docTitle(const lb::TotalLibrary& L) const {
    // Il nome della libreria è quello del file, senza estensione
    if (!L.path().empty()) return QFileInfo(q(ct::utf8(L.path()))).completeBaseName();
    if (&L == instrumentDoc_) return tr("Instrument (last read)");
    const auto t = titles_.find(&L);
    return t != titles_.end() && !t->second.isEmpty() ? t->second : tr("New library");
}

QString LibrarianController::documentTitle(int doc) const {
    return doc >= 0 && doc < int(docs_.size()) ? docTitle(*docs_[std::size_t(doc)]) : QString();
}

QString LibrarianController::libraryFolder() const {
    // Nome nella lingua del primo avvio, poi fisso: cambiando lingua la cartella resta quella
    QSettings st;
    QString f = st.value(QStringLiteral("librarian/folder")).toString();
    if (f.isEmpty()) {
        f = QDir(QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation))
                .filePath(QStringLiteral("S90ES Architect/") + tr("Libraries"));
        st.setValue(QStringLiteral("librarian/folder"), f);
    }
    return f;
}

QVariantList LibrarianController::folderLibraries() const {
    QVariantList out;
    QDir dir(libraryFolder());
    const auto files = dir.entryInfoList({QStringLiteral("*.s90es"), QStringLiteral("*.all"), QStringLiteral("*.ALL")},
                                         QDir::Files, QDir::Time);
    for (const auto& f : files) {
        bool isOpen = false;
        for (const auto& d : docs_)
            if (!d->path().empty() && QFileInfo(q(ct::utf8(d->path()))) == f) isOpen = true;
        out << QVariantMap{{QStringLiteral("name"), f.completeBaseName()}, {QStringLiteral("path"), f.absoluteFilePath()},
                           {QStringLiteral("format"), f.suffix().toLower()},
                           {QStringLiteral("date"), QLocale().toString(f.lastModified(), QLocale::ShortFormat)},
                           {QStringLiteral("open"), isOpen}};
    }
    return out;
}

void LibrarianController::newNamed(const QString& name) {
    newLibrary();
    titles_[&lib()] = name.trimmed();
    refresh();
}

QString LibrarianController::renameDocument(int doc, const QString& name) {
    if (doc < 0 || doc >= int(docs_.size())) return {};
    const QString n = name.trimmed();
    if (n.isEmpty()) return tr("The name cannot be empty.");
    if (n.contains(QRegularExpression(QStringLiteral("[\\\\/:*?\"<>|]")))) return tr("The name cannot contain \\ / : * ? \" < > |");
    auto& L = *docs_[std::size_t(doc)];
    if (L.path().empty()) {
        titles_[&L] = n;
        refresh();
        return {};
    }
    const QFileInfo old(q(ct::utf8(L.path())));
    const QString target = old.dir().filePath(n + QLatin1Char('.') + old.suffix());
    if (QFileInfo(target) == old) return {};
    if (QFileInfo::exists(target)) return tr("A file named %1 already exists.").arg(QFileInfo(target).fileName());
    if (!QFile::rename(old.absoluteFilePath(), target)) return tr("Cannot rename %1.").arg(old.fileName());
    QFile::rename(old.absoluteFilePath() + QStringLiteral(".bak"), target + QStringLiteral(".bak"));
    L.set_path(ct::from_utf8(target.toStdString()));
    if (doc == active_) remember();
    AppLog::event(AppLog::Level::Info, QStringLiteral("librarian"), QStringLiteral("library.renamed"),
                  {{QStringLiteral("file_path"), target}});
    refresh();
    return {};
}

// ---- Recupero: copia ogni minuto delle librerie modificate, tolta all'uscita regolare ----

QString LibrarianController::recoveryDir() const {
    return QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)).filePath(QStringLiteral("recovery"));
}

void LibrarianController::writeRecovery() {
    // Una generazione alla volta (review del 29/12/2026): i file nuovi hanno nomi nuovi, l'indice si scrive
    // solo se sono andati tutti a buon fine, e solo dopo si tolgono quelli vecchi. Un errore (disco pieno)
    // lascia intatta la copia precedente, invece di cancellarla.
    QDir dir(recoveryDir());
    dir.mkpath(QStringLiteral("."));
    const QString gen = QString::number(QDateTime::currentMSecsSinceEpoch());
    QJsonArray index;
    QStringList written;
    bool ok = true;
    int n = 0;
    for (const auto& d : docs_) {
        if (!d->modified() || d.get() == instrumentDoc_) continue;
        const QString file = QStringLiteral("library-%1-%2.s90es").arg(gen).arg(++n);
        try {
            const auto bytes = d->serialize();
            QSaveFile f(dir.filePath(file));
            if (!f.open(QIODevice::WriteOnly) ||
                f.write(reinterpret_cast<const char*>(bytes.data()), qint64(bytes.size())) != qint64(bytes.size()) || !f.commit())
                ok = false;
        } catch (const std::exception&) {
            ok = false;
        }
        if (!ok) break;
        written << file;
        index.append(QJsonObject{{QStringLiteral("file"), file}, {QStringLiteral("title"), docTitle(*d)},
                                 {QStringLiteral("path"), q(ct::utf8(d->path()))},
                                 {QStringLiteral("saved"), QDateTime::currentDateTime().toString(Qt::ISODate)}});
    }
    if (ok && !index.isEmpty()) {
        QSaveFile f(dir.filePath(QStringLiteral("index.json")));
        const QByteArray json = QJsonDocument(index).toJson();
        ok = f.open(QIODevice::WriteOnly) && f.write(json) == json.size() && f.commit();
    }
    if (!ok) {  // si tiene la generazione di prima
        for (const auto& f : written) dir.remove(f);
        AppLog::event(AppLog::Level::Warning, QStringLiteral("librarian"), QStringLiteral("recovery.write_failed"), {});
        return;
    }
    if (index.isEmpty()) dir.remove(QStringLiteral("index.json"));
    for (const auto& f : dir.entryList({QStringLiteral("library-*.s90es")}, QDir::Files))
        if (!written.contains(f)) dir.remove(f);
}

void LibrarianController::loadRecoveryList() {
    recovery_.clear();
    QFile f(QDir(recoveryDir()).filePath(QStringLiteral("index.json")));
    if (f.open(QIODevice::ReadOnly))
        for (const auto& e : QJsonDocument::fromJson(f.readAll()).array()) {
            const auto o = e.toObject();
            if (!QFileInfo::exists(QDir(recoveryDir()).filePath(o.value(QStringLiteral("file")).toString()))) continue;
            recovery_ << QVariantMap{{QStringLiteral("file"), o.value(QStringLiteral("file")).toString()},
                                     {QStringLiteral("title"), o.value(QStringLiteral("title")).toString()},
                                     {QStringLiteral("path"), o.value(QStringLiteral("path")).toString()},
                                     {QStringLiteral("saved"), QLocale().toString(QDateTime::fromString(o.value(QStringLiteral("saved")).toString(), Qt::ISODate), QLocale::ShortFormat)}};
        }
    emit recoveryChanged();
}

void LibrarianController::restoreRecovery() {
    for (const auto& v : recovery_) {
        const auto m = v.toMap();
        try {
            auto L = std::make_unique<lb::TotalLibrary>(
                lb::TotalLibrary::open(ct::from_utf8(QDir(recoveryDir()).filePath(m.value(QStringLiteral("file")).toString()).toStdString())));
            const QString orig = m.value(QStringLiteral("path")).toString();
            L->set_path(orig.isEmpty() ? std::filesystem::path() : ct::from_utf8(orig.toStdString()));
            L->mark_modified();
            if (orig.isEmpty()) titles_[L.get()] = m.value(QStringLiteral("title")).toString();
            if (blank(lib())) docs_[std::size_t(active_)] = std::move(L);
            else {
                docs_.push_back(std::move(L));
                active_ = int(docs_.size()) - 1;
            }
        } catch (const std::exception&) {
            AppLog::event(AppLog::Level::Warning, QStringLiteral("librarian"), QStringLiteral("recovery.open_failed"),
                          {{QStringLiteral("file"), m.value(QStringLiteral("file")).toString()}});
        }
    }
    AppLog::event(AppLog::Level::Info, QStringLiteral("librarian"), QStringLiteral("recovery.restored"),
                  {{QStringLiteral("count"), int(recovery_.size())}});
    recovery_.clear();
    emit recoveryChanged();
    current_ = -1;
    emit currentChanged();
    refresh();
    writeRecovery();
}

void LibrarianController::discardRecovery() {
    QDir(recoveryDir()).removeRecursively();
    recovery_.clear();
    emit recoveryChanged();
}

void LibrarianController::cleanExit() {
    autosave_.stop();
    QDir(recoveryDir()).removeRecursively();
}

QString LibrarianController::fileName() const { return docTitle(lib()); }

QString LibrarianController::remainingText() const {
    if (!transfer_) return {};
    const int done = transfer_->done();
    const double elapsed = transferClock_.elapsed() / 1000.0;
    if (done < 5 || elapsed < 5 || std::size_t(done) > expected_.size()) return {};
    double before = 0, after = 0;
    for (std::size_t i = 0; i < expected_.size(); ++i) (int(i) < done ? before : after) += expected_[i];
    if (before <= 0) return {};
    const int left = int(after * elapsed / before + 0.5);  // le durate attese, alla velocità vista finora
    if (left < 60) return tr("less than a minute left");
    return tr("about %n minute(s) left", "", (left + 30) / 60);
}

double LibrarianController::progress() const {
    if (!transfer_ || !transfer_->total()) return 0;
    // in proporzione al tempo atteso: i Drum Kit durano dieci volte una voce
    double before = 0, all = 0;
    for (std::size_t i = 0; i < expected_.size(); ++i) { all += expected_[i]; if (int(i) < transfer_->done()) before += expected_[i]; }
    return all > 0 ? before / all : double(transfer_->done()) / transfer_->total();
}

void LibrarianController::refresh() {
    std::set<lb::SlotRef> parents, children;
    for (const auto& b : lb::banks()) {
        if (b.kind != s90es::PatchKind::Performance && b.kind != s90es::PatchKind::Multi) continue;
        for (int i = 0; i < b.size; ++i) {
            auto ch = lib().children({b.code, i});
            if (ch.empty()) continue;
            parents.insert({b.code, i});
            children.insert(ch.begin(), ch.end());
        }
    }
    // Vista ordinata (LIB-12): le posizioni vuote restano in fondo, a parità di chiave conta la posizione
    std::vector<int> order;
    if (!sortKey_.isEmpty()) {
        const auto* b = lb::bank_info(std::uint8_t(bank_));
        struct Row { int slot; bool empty; QString key; };
        std::vector<Row> rows;
        for (int i = 0; b && i < b->size; ++i) {
            auto s = lib().slot(ref(i));
            QString k = sortKey_ == QLatin1String("name") ? q(lib().name(ref(i)))
                      : sortKey_ == QLatin1String("category") ? categoryOf(s) : q(s.comment);
            rows.push_back({i, !s.patch, k});
        }
        std::stable_sort(rows.begin(), rows.end(), [this](const Row& a, const Row& b) {
            if (a.empty != b.empty) return b.empty;
            int c = QString::compare(a.key, b.key, Qt::CaseInsensitive);
            if (c == 0) return false;
            return sortDesc_ ? c > 0 : c < 0;
        });
        for (const auto& r : rows) order.push_back(r.slot);
    }
    model_.reset(&lib(), std::uint8_t(bank_), std::move(parents), std::move(children), std::move(order));
    emit libraryChanged();
}

void LibrarianController::newLibrary() {
    if (!blank(lib())) {  // con più librerie (LIB-03) «Nuova» ne apre un'altra accanto
        newDocument();
        return;
    }
    lib() = lb::TotalLibrary();
    refresh();
    AppLog::event(AppLog::Level::Info, QStringLiteral("librarian"), QStringLiteral("library.created"));
}

bool LibrarianController::open(const QUrl& file) {
    if (!file.isLocalFile()) {
        AppLog::event(AppLog::Level::Warning, QStringLiteral("librarian"), QStringLiteral("library.open_rejected"),
                      {{QStringLiteral("error_code"), QStringLiteral("library.local_file_required")}});
        emit message(tr("Choose a local library file."));
        return false;
    }
    const auto trace = AppLog::begin(QStringLiteral("librarian"), QStringLiteral("library.open"),
                                     {{QStringLiteral("file_path"), file.toLocalFile()}});
    try {
        // Già aperta: si passa a quella
        for (std::size_t d = 0; d < docs_.size(); ++d)
            if (!docs_[d]->path().empty() && docs_[d]->path() == pathOf(file)) {
                switchTo(int(d));
                // Con modifiche non salvate si vede la copia modificata, non il file: lo si dice
                if (docs_[d]->modified())
                    emit message(tr("“%1” is already open, with changes not saved: this is the changed copy, not the file. "
                                    "For the file as saved, close it without saving and open it again.")
                                     .arg(documents().value(int(d)).toMap().value("name").toString()));
                AppLog::end(trace, QStringLiteral("librarian"), QStringLiteral("library.open"), true);
                return true;
            }
        std::unique_ptr<lb::TotalLibrary> opened;
        const QString ext = QFileInfo(file.toLocalFile()).suffix().toLower();
        QString convertedTitle, sysexNote;
        static const QStringList classicExt{QStringLiteral("w4e"), QStringLiteral("w2e"), QStringLiteral("w4v"),
                                            QStringLiteral("w2v"), QStringLiteral("w4a"), QStringLiteral("w2a"),
                                            QStringLiteral("w6e")};
        if (classicExt.contains(ext)) {
            // File di S90, Motif (Voice Editor, Voice, All) o Motif Rack (Voice Editor): voci, drum kit e voci PLG convertiti come fa il Voice Editor
            // S90 ES di Yamaha. La libreria non resta legata al file: Salva chiede dove e in che formato.
            const auto f = s90es::ClassicEditorFile::parse(ct::read_path(pathOf(file)));
            opened = std::make_unique<lb::TotalLibrary>(lb::library_from_classic_editor(f));
            convertedTitle = tr("%1 (from %2)").arg(QFileInfo(file.toLocalFile()).completeBaseName(),
                                                    QString::fromStdString(s90es::classic_model_name(f.model)));
        } else if (sysexExt().contains(ext)) {
            // SysEx dell'S90 ES e file singoli di ES Tools (LIB-64): ogni patch nella sua posizione o nella prima libera
            const auto found = s90es::read_sysex_patches(ct::read_path(pathOf(file)));
            if (found.patches.empty()) {
                emit message(found.incomplete ? tr("%1: the S90 ES data in the file are incomplete.").arg(QFileInfo(file.toLocalFile()).fileName())
                                              : tr("%1 contains no voices, drum kits, performances, multis or masters of the S90 ES.").arg(QFileInfo(file.toLocalFile()).fileName()));
                AppLog::end(trace, QStringLiteral("librarian"), QStringLiteral("library.open"), false, QStringLiteral("library.no_patches"));
                return false;
            }
            int left = 0;
            opened = std::make_unique<lb::TotalLibrary>(lb::library_from_sysex(found, &left));
            convertedTitle = tr("%1 (SysEx)").arg(QFileInfo(file.toLocalFile()).completeBaseName());
            sysexNote = tr("Opened %1: %n sound(s) of the S90 ES. Save it as a library to keep it.", "", int(found.patches.size()))
                            .arg(QFileInfo(file.toLocalFile()).fileName());
            if (found.incomplete) sysexNote += QLatin1Char(' ') + tr("%n incomplete sound(s) left out.", "", found.incomplete);
            if (left) sysexNote += QLatin1Char(' ') + tr("%n sound(s) did not fit: the banks of their type are full.", "", left);
        } else if (isInstrumentExt(ext)) {
            // File dello strumento: la libreria resta legata al file (Salva lo riscrive nello stesso formato)
            const auto y = s90es::YsfcFile::parse(ct::read_path(pathOf(file)));
            if (y.model() != s90es::YsfcModel::S90ES) {
                emit message(tr("%1 is not a file of the S90 ES: use Add voices from a file… to bring its voices into a library.").arg(QFileInfo(file.toLocalFile()).fileName()));
                AppLog::end(trace, QStringLiteral("librarian"), QStringLiteral("library.open"), false, QStringLiteral("library.other_model"));
                return false;
            }
            opened = std::make_unique<lb::TotalLibrary>(lb::library_from_ysfc(y));
            opened->set_path(pathOf(file));
        } else {
            opened = std::make_unique<lb::TotalLibrary>(lb::TotalLibrary::open(pathOf(file)));
        }
        if (blank(lib())) {
            docs_[std::size_t(active_)] = std::move(opened);
        } else {
            docs_.push_back(std::move(opened));
            active_ = int(docs_.size()) - 1;
        }
        if (!convertedTitle.isEmpty()) titles_[docs_[std::size_t(active_)].get()] = convertedTitle;
        current_ = -1;
        emit currentChanged();
        refresh();
        remember();
        if (!sysexNote.isEmpty())
            emit message(sysexNote);
        else if (!convertedTitle.isEmpty())
            emit message(tr("Opened %1: voices, drum kits and PLG voices converted for the S90 ES. Save it as a library to keep it.")
                             .arg(QFileInfo(file.toLocalFile()).fileName()));
        else
            emit message(tr("Opened %1").arg(fileName()));
        AppLog::end(trace, QStringLiteral("librarian"), QStringLiteral("library.open"), true);
        return true;
    } catch (const s90es::FormatError& e) {
        emit message(tr("Cannot open the library: %1").arg(coreText(e.message())));
        AppLog::end(trace, QStringLiteral("librarian"), QStringLiteral("library.open"), false,
                    QString::fromStdString(e.message().key));
        return false;
    } catch (const std::exception&) {
        emit message(tr("Cannot open the library."));
        AppLog::end(trace, QStringLiteral("librarian"), QStringLiteral("library.open"), false,
                    QStringLiteral("library.open_failed"));
        return false;
    }
}

// ---- Scrittura nel formato scelto dall'estensione ----
//   .s90es / .all: formato di lavoro (identico al .all di ES Tools), tutto compreso i commenti
//   .S7A: tutto ciò che lo strumento tiene, con sistema, arpeggi e catena di un .S7A vero (modello)
//   .S7V / .S7E: solo le voci. Per lo strumento il nome sta in 8 caratteri.
// Restituisce "" se scritto, "@template" se per un .S7A serve il modello, altrimenti il motivo.

QString LibrarianController::writeLibrary(const std::filesystem::path& p, const QString& allTemplate) {
    const QFileInfo fi(q(ct::utf8(p)));
    const QString ext = fi.suffix().toLower();
    if (!isInstrumentExt(ext)) {
        lib().save(p);
        return {};
    }
    if (!QRegularExpression(QStringLiteral("^[A-Za-z0-9_-]{1,8}$")).match(fi.completeBaseName()).hasMatch()) {
        QString sug = fi.completeBaseName().toUpper();
        sug.remove(QRegularExpression(QStringLiteral("[^A-Z0-9_-]")));
        if (sug.isEmpty()) sug = QStringLiteral("LIBRARY");
        return tr("For the instrument the file name must have at most 8 letters, digits, - or _ (for example %1.%2).")
            .arg(sug.left(8), ext.toUpper());
    }
    const auto init = [](s90es::PatchKind k) {
        using K = PatchEditorController::Kind;
        switch (k) {
            case s90es::PatchKind::DrumKit: return PatchEditorController::initialPatch(K::Drum);
            case s90es::PatchKind::PlgVoice: return s90es::empty_plg_voice();
            case s90es::PatchKind::Performance: return PatchEditorController::initialPatch(K::Performance);
            case s90es::PatchKind::Multi: return PatchEditorController::initialPatch(K::Multi);
            case s90es::PatchKind::Master: return PatchEditorController::initialPatch(K::Master);
            default: return PatchEditorController::initialPatch(K::Voice);
        }
    };
    s90es::Bytes bytes;
    if (ext == QLatin1String("s7a")) {
        QString t = allTemplate;
        if (t.isEmpty() && QFileInfo(q(ct::utf8(lib().path()))).suffix().toLower() == QLatin1String("s7a") &&
            QFileInfo::exists(q(ct::utf8(lib().path()))))
            t = q(ct::utf8(lib().path()));
        if (t.isEmpty()) return QStringLiteral("@template");
        const auto tf = s90es::YsfcFile::parse(ct::read_path(ct::from_utf8(t.toStdString())));
        if (tf.model() != s90es::YsfcModel::S90ES || tf.file_type() != "ALL" || !tf.chunk("ESYS"))
            return tr("%1 is not an All file (.S7A) saved by the S90 ES.").arg(QFileInfo(t).fileName());
        bytes = lb::all_file_from_library(lib(), tf, init);
    } else {
        if (lb::has_non_voice_patches(lib()))
            return tr("A .%1 file holds only voices, and this library also has performances, multis or masters: choose .s90es (or .S7A) in Save as….")
                .arg(ext.toUpper());
        bytes = lb::voice_file_from_library(lib(), ext == QLatin1String("s7e"), init);
    }
    ct::write_atomic(p, s90es::ByteView(bytes.data(), bytes.size()), true);
    if (ext == QLatin1String("s7a")) {
        // Accanto a ogni .S7A lo strumento salva un .S8A vuoto con lo stesso nome: lo si crea anche qui,
        // perché la cartella sia come quella scritta dallo strumento. Uno già presente non si tocca.
        QString suffix = fi.suffix();
        suffix[1] = QLatin1Char('8');
        QFile companion(fi.dir().filePath(fi.completeBaseName() + QLatin1Char('.') + suffix));
        if (!companion.exists() && companion.open(QIODevice::WriteOnly)) companion.close();
    }
    lib().set_path(p);
    lib().mark_unmodified();
    return {};
}

QString LibrarianController::savedText() const {
    const QString ext = QFileInfo(q(ct::utf8(lib().path()))).suffix().toLower();
    if (!isInstrumentExt(ext)) return tr("Saved %1").arg(fileName());
    const QString type = ext == QLatin1String("s7a") ? QStringLiteral("All") : ext == QLatin1String("s7v") ? QStringLiteral("All Voice") : QStringLiteral("Voice Editor");
    return tr("Saved %1 for the instrument: on the S90 ES, FILE › LOAD, type %2.").arg(QFileInfo(q(ct::utf8(lib().path()))).fileName(), type) +
           (lb::has_comments(lib()) ? QStringLiteral(" ") + tr("Comments are not kept in files for the instrument.") : QString());
}

bool LibrarianController::save() {
    // Libreria nuova: si salva nella cartella delle librerie con il suo nome, se il file non c'è già
    if (lib().path().empty() && !instrumentCopy()) {
        const QString target = QDir(libraryFolder()).filePath(docTitle(lib()) + QStringLiteral(".s90es"));
        if (!QFileInfo::exists(target)) {
            QDir().mkpath(libraryFolder());
            return saveAs(QUrl::fromLocalFile(target));
        }
    }
    if (lib().path().empty()) {
        // Libreria senza nome: l'interfaccia apre "Salva con nome", non è un errore
        AppLog::event(AppLog::Level::Info, QStringLiteral("librarian"), QStringLiteral("library.save_rejected"),
                      {{QStringLiteral("error_code"), QStringLiteral("library.path_required")}});
        return false;
    }
    const auto trace = AppLog::begin(QStringLiteral("librarian"), QStringLiteral("library.save"),
                                     {{QStringLiteral("file_path"), q(ct::utf8(lib().path()))}});
    try {
        if (const QString e = writeLibrary(lib().path()); !e.isEmpty()) {
            // per esempio un .S7V che non può tenere le performance: l'interfaccia propone Salva con nome
            if (e != QLatin1String("@template")) emit message(e);
            AppLog::end(trace, QStringLiteral("librarian"), QStringLiteral("library.save"), false, QStringLiteral("library.format_limit"));
            emit saveAsNeeded();
            return false;
        }
        writeRecovery();
        emit libraryChanged();
        emit message(savedText());
        AppLog::end(trace, QStringLiteral("librarian"), QStringLiteral("library.save"), true);
        return true;
    } catch (const s90es::FormatError& e) {
        emit message(coreText(e.message()));
        AppLog::end(trace, QStringLiteral("librarian"), QStringLiteral("library.save"), false,
                    QString::fromStdString(e.message().key));
        return false;
    } catch (const std::exception&) {
        emit message(tr("Cannot save the library."));
        AppLog::end(trace, QStringLiteral("librarian"), QStringLiteral("library.save"), false,
                    QStringLiteral("library.save_failed"));
        return false;
    }
}

bool LibrarianController::saveAllWithTemplate(const QUrl& tmpl) {
    if (pendingAll_.isEmpty() || !tmpl.isLocalFile()) return false;
    const QUrl f = pendingAll_;
    pendingAll_.clear();
    return saveAs(f, tmpl.toLocalFile());
}

bool LibrarianController::saveAs(const QUrl& file, const QString& allTemplate) {
    if (!file.isLocalFile()) {
        AppLog::event(AppLog::Level::Warning, QStringLiteral("librarian"), QStringLiteral("library.save_as_rejected"),
                      {{QStringLiteral("error_code"), QStringLiteral("library.local_file_required")}});
        emit message(tr("Choose a local file for the library."));
        return false;
    }
    auto p = pathOf(file);
    if (p.extension().empty()) p += ".s90es";  // formato dell'app (identico al .all di ES Tools)
    const auto trace = AppLog::begin(QStringLiteral("librarian"), QStringLiteral("library.save_as"),
                                     {{QStringLiteral("file_path"), q(ct::utf8(p))}});
    try {
        if (const QString e = writeLibrary(p, allTemplate); !e.isEmpty()) {
            if (e == QLatin1String("@template")) {
                pendingAll_ = file;
                emit allTemplateNeeded();   // l'interfaccia chiede il file All dello strumento
            } else {
                emit message(e);
            }
            AppLog::end(trace, QStringLiteral("librarian"), QStringLiteral("library.save_as"), false, QStringLiteral("library.format_limit"));
            return false;
        }
        titles_.erase(&lib());
        remember();
        writeRecovery();
        emit libraryChanged();
        emit message(savedText());
        AppLog::end(trace, QStringLiteral("librarian"), QStringLiteral("library.save_as"), true);
        return true;
    } catch (const s90es::FormatError& e) {
        emit message(coreText(e.message()));
        AppLog::end(trace, QStringLiteral("librarian"), QStringLiteral("library.save_as"), false,
                    QString::fromStdString(e.message().key));
        return false;
    } catch (const std::exception&) {
        emit message(tr("Cannot save the library."));
        AppLog::end(trace, QStringLiteral("librarian"), QStringLiteral("library.save_as"), false,
                    QStringLiteral("library.save_failed"));
        return false;
    }
}

int LibrarianController::importFile(const QUrl& file, int index) {
    if (!file.isLocalFile()) {
        AppLog::event(AppLog::Level::Warning, QStringLiteral("librarian"), QStringLiteral("library.import_rejected"),
                      {{QStringLiteral("error_code"), QStringLiteral("library.local_file_required")}});
        emit message(tr("Choose a local file to import."));
        return 0;
    }
    const auto trace = AppLog::begin(QStringLiteral("librarian"), QStringLiteral("library.import"),
                                     {{QStringLiteral("file_path"), file.toLocalFile()}});
    try {
        auto data = ct::read_path(pathOf(file));
        auto info = s90es::analyze(data, ct::utf8(pathOf(file).filename()));
        std::vector<s90es::Patch> voices;
        for (const auto& v : info.voices) voices.push_back(v.voice);
        if (voices.empty()) {
            emit message(tr("No voices for the S90 ES in the file. %1").arg(coreText(info.note)));
            AppLog::end(trace, QStringLiteral("librarian"), QStringLiteral("library.import"), false,
                        QStringLiteral("library.no_voices"));
            return 0;
        }
        lb::SlotRef start = isVoiceBank() ? ref(std::max(0, index)) : lb::SlotRef{0x08, 0};
        int n = lib().import_voices(voices, start);
        refresh();
        emit message(tr("Imported %1 voices from %2, from %3").arg(n).arg(q(ct::utf8(pathOf(file).filename()))).arg(q(lb::slot_label(start))));
        AppLog::end(trace, QStringLiteral("librarian"), QStringLiteral("library.import"), true, {},
                    {{QStringLiteral("voice_count"), n}});
        return n;
    } catch (const s90es::FormatError& e) {
        emit message(coreText(e.message()));
        AppLog::end(trace, QStringLiteral("librarian"), QStringLiteral("library.import"), false,
                    QString::fromStdString(e.message().key));
        return 0;
    } catch (const std::exception&) {
        emit message(tr("Cannot import the file."));
        AppLog::end(trace, QStringLiteral("librarian"), QStringLiteral("library.import"), false,
                    QStringLiteral("library.import_failed"));
        return 0;
    }
}

void LibrarianController::rename(int index, const QString& name) {
    lib().rename(ref(index), name.left(10).toStdString());
    AppLog::event(AppLog::Level::Info, QStringLiteral("librarian"), QStringLiteral("slot.renamed"),
                  {{QStringLiteral("bank_code"), bank_}, {QStringLiteral("position"), index}});
    refresh();
}

QVariantList LibrarianController::categoryChoices() const {
    QVariantList out;
    out << QVariantMap{{"main", 0}, {"sub", 0}, {"label", tr("No category")}};
    for (int m = 1; m < ct::category_count(); ++m)
        for (int sub = 1; sub <= 3; ++sub)
            out << QVariantMap{{"main", m}, {"sub", sub},
                               {"label", q(ct::category_name(std::uint8_t(m), std::uint8_t(sub))) + QStringLiteral(" · ") + CategoryNames::longName(m)}};
    return out;
}

bool LibrarianController::anyCategory(const QVariantList& rows) const {
    for (const auto& r : rows) {
        const auto s = lib().slot(ref(r.toInt()));
        if (s.patch && lb::has_category(s.patch->kind())) return true;
    }
    return false;
}

int LibrarianController::setProperties(const QVariantList& rows, int categoryIndex, bool changeComment, const QString& comment) {
    std::vector<lb::SlotRef> refs;
    for (const auto& r : rows) refs.push_back(ref(r.toInt()));
    std::optional<std::pair<int, int>> cat;
    if (categoryIndex >= 0) {
        const auto c = categoryChoices().value(categoryIndex).toMap();
        cat = std::pair{c.value("main").toInt(), c.value("sub").toInt()};
    }
    std::optional<std::string> com;
    if (changeComment) com = comment.toStdString();
    const int n = lib().set_properties(refs, cat, com);
    AppLog::event(AppLog::Level::Info, QStringLiteral("librarian"), QStringLiteral("slots.properties_changed"),
                  {{QStringLiteral("bank_code"), bank_}, {QStringLiteral("slot_count"), n},
                   {QStringLiteral("category_changed"), cat.has_value()}, {QStringLiteral("comment_changed"), changeComment}});
    refresh();
    if (n > 1) emit message(tr("Properties changed in %n position(s)", "", n));
    return n;
}

void LibrarianController::setComment(int index, const QString& text) {
    lib().set_comment(ref(index), text.toStdString());
    AppLog::event(AppLog::Level::Info, QStringLiteral("librarian"), QStringLiteral("slot.comment_changed"),
                  {{QStringLiteral("bank_code"), bank_}, {QStringLiteral("position"), index},
                   {QStringLiteral("comment_present"), !text.isEmpty()}});
    refresh();
}

void LibrarianController::clear(const QVariantList& rows) {
    std::vector<std::pair<lb::SlotRef, lb::Slot>> v;
    for (const auto& r : rows) v.push_back({ref(r.toInt()), lb::Slot{}});
    lib().set_many(v, "clear");
    AppLog::event(AppLog::Level::Info, QStringLiteral("librarian"), QStringLiteral("slots.cleared"),
                  {{QStringLiteral("bank_code"), bank_}, {QStringLiteral("slot_count"), qint64(v.size())}});
    refresh();
}

void LibrarianController::move(const QVariantList& rows, int to) {
    std::vector<int> from;
    for (const auto& r : rows) from.push_back(r.toInt());
    lib().move(std::uint8_t(bank_), from, to);
    AppLog::event(AppLog::Level::Info, QStringLiteral("librarian"), QStringLiteral("slots.moved"),
                  {{QStringLiteral("bank_code"), bank_}, {QStringLiteral("slot_count"), qint64(from.size())},
                   {QStringLiteral("target_position"), to}});
    refresh();
}

void LibrarianController::copy(const QVariantList& rows) {
    clipboard_.clear();
    std::vector<int> v;
    for (const auto& r : rows) v.push_back(r.toInt());
    std::sort(v.begin(), v.end());
    for (int i : v) clipboard_.push_back(lib().clip(ref(i)));
    emit clipboardChanged();
    emit message(tr("Copied: %1").arg(clipboard_.size()));
}

void LibrarianController::paste(int index) {
    if (clipboard_.empty() || index < 0) return;
    // Voci usate dalle patch copiate che in questa libreria non sono nella stessa posizione (LIB-21)
    int missing = 0;
    for (const auto& c : clipboard_)
        for (const auto& [from, child] : c.children) {
            auto here = lib().slot(from);
            if (!(here.patch && child.patch && here.patch->data() == child.patch->data())) ++missing;
        }
    if (missing && pasteChildren_ == QLatin1String("ask")) {
        emit pasteChildrenNeeded(index, missing);
        return;
    }
    pasteWith(index, missing && pasteChildren_ == QLatin1String("always"));
}

void LibrarianController::pasteWith(int index, bool withChildren) {
    if (clipboard_.empty() || index < 0) return;
    auto r = lib().paste_family(clipboard_, ref(index), withChildren);
    AppLog::event(AppLog::Level::Info, QStringLiteral("librarian"), QStringLiteral("slots.pasted"),
                  {{QStringLiteral("bank_code"), bank_}, {QStringLiteral("slot_count"), r.pasted},
                   {QStringLiteral("children_added"), r.children_added}, {QStringLiteral("children_reused"), r.children_reused},
                   {QStringLiteral("children_missing"), r.children_missing}});
    refresh();
    if (withChildren) {
        QStringList parts;
        if (r.children_added) parts << tr("%n used voice(s) added", "", r.children_added);
        if (r.children_reused) parts << tr("%n already in the library elsewhere", "", r.children_reused);
        if (r.children_missing) parts << tr("%n without a free position: the parts still point to the old position", "", r.children_missing);
        if (!parts.isEmpty()) emit message(tr("Pasted: %1 (%2)").arg(r.pasted).arg(parts.join(QStringLiteral(", "))));
    }
}

void LibrarianController::undo() {
    if (!lib().can_undo()) return;
    lib().undo();
    AppLog::event(AppLog::Level::Info, QStringLiteral("librarian"), QStringLiteral("library.undo"));
    refresh();
}

void LibrarianController::redo() {
    if (!lib().can_redo()) return;
    lib().redo();
    AppLog::event(AppLog::Level::Info, QStringLiteral("librarian"), QStringLiteral("library.redo"));
    refresh();
}

QVariantMap LibrarianController::details(int index) const {
    if (index < 0) return {};
    auto r = ref(index);
    auto s = lib().slot(r);
    QStringList children, parents;
    for (const auto& c : lib().children(r)) children << q(lb::slot_label(c)) + QStringLiteral(" ") + q(lib().name(c));
    for (const auto& p : lib().parents(r)) parents << q(lb::slot_label(p)) + QStringLiteral(" ") + q(lib().name(p));
    const bool cat = s.patch && lb::has_category(s.patch->kind());
    return {{"label", q(lb::slot_label(r))}, {"name", q(lib().name(r))}, {"comment", q(s.comment)}, {"empty", !s.patch},
            {"children", children}, {"parents", parents}, {"hasCategory", cat},
            {"categoryIndex", cat ? categoryIndex(s.patch->data()[12], s.patch->data()[13]) : 0}};
}

QString LibrarianController::addCatalogSound(int catalogRow, int index) {
    auto v = catalog_->patchAt(catalogRow);
    if (!v) return tr("The sound cannot be read from the archive.");
    std::optional<lb::SlotRef> where;
    if (index >= 0 && isVoiceBank()) where = ref(index);
    else where = lib().first_empty({0x08, 0x09});
    if (!where) return tr("USER1 and USER2 are full: choose a position in the library.");
    lib().set_patch(*where, *v);
    refresh();
    const QString t = tr("“%1” is in %2 of the library").arg(q(lib().name(*where)), q(lb::slot_label(*where)));
    emit message(t);
    return t;
}

static QString kindKeyOf(s90es::PatchKind k) {
    switch (k) {
        case s90es::PatchKind::NormalVoice: return QStringLiteral("voice");
        case s90es::PatchKind::DrumKit: return QStringLiteral("drum");
        case s90es::PatchKind::Performance: return QStringLiteral("performance");
        case s90es::PatchKind::Master: return QStringLiteral("master");
        case s90es::PatchKind::Multi: return QStringLiteral("multi");
        case s90es::PatchKind::PlgVoice: return QStringLiteral("plg");
    }
    return {};
}

QVariantList LibrarianController::targetBanks(const QString& kind) const {
    QVariantList l;
    for (const auto& b : lb::banks())
        if (kindKeyOf(b.kind) == kind)
            l << QVariantMap{{"code", int(b.code)}, {"name", QString::fromLatin1(b.name)}, {"size", b.size}};
    return l;
}

QString LibrarianController::catalogKind(int catalogRow) const {
    auto v = catalog_->patchAt(catalogRow);
    return v ? kindKeyOf(v->kind()) : QString();
}

QVariantList LibrarianController::bankSlots(int code) const {
    QVariantList l;
    const auto* b = lb::bank_info(std::uint8_t(code));
    if (!b) return l;
    for (int i = 0; i < b->size; ++i) {
        const lb::SlotRef r{std::uint8_t(code), i};
        const bool empty = !lib().slot(r).patch;
        l << QVariantMap{{"name", empty ? QString() : q(lib().name(r))}, {"empty", empty}};
    }
    return l;
}

QString LibrarianController::slotName(int code, int index) const {
    const auto* b = lb::bank_info(std::uint8_t(code));
    if (!b || index < 0 || index >= b->size) return {};
    const lb::SlotRef r{std::uint8_t(code), index};
    return lib().slot(r).patch ? q(lib().name(r)).trimmed() : QString();
}

QString LibrarianController::masterMode(int index) const {
    const lb::SlotRef r{0x7F, index};
    const auto p = mirror_.slot(r).patch ? mirror_.slot(r).patch : lib().slot(r).patch;  // copia dello strumento, poi libreria
    const auto* mode = s90es::params::find("33000D");
    if (!p || !mode) return {};
    switch (s90es::params::get(*p, *mode, 0)) {
        case 0: return QStringLiteral("VOICE");
        case 1: return QStringLiteral("PERFORM");
        case 3: return QStringLiteral("MULTI/SEQPLAY");
    }
    return {};
}

QString LibrarianController::addCatalogSoundAt(int catalogRow, int code, int index) {
    auto v = catalog_->patchAt(catalogRow);
    if (!v) return tr("The sound cannot be read from the archive.");
    const auto* b = lb::bank_info(std::uint8_t(code));
    if (!b || b->kind != v->kind() || index < 0 || index >= b->size) return tr("This position does not take this kind of sound.");
    const lb::SlotRef where{std::uint8_t(code), index};
    lib().set_patch(where, *v);
    refresh();
    const QString t = tr("“%1” is in %2 of the library").arg(q(lib().name(where)), q(lb::slot_label(where)));
    AppLog::event(AppLog::Level::Info, QStringLiteral("librarian"), QStringLiteral("library.sound_added"),
                  {{QStringLiteral("slot"), q(lb::slot_label(where))}, {QStringLiteral("source"), QStringLiteral("catalog")}});
    emit message(t);
    return t;
}

// ---- Più suoni del catalogo in una libreria (ARC-60, ARC-62) ----

const std::optional<s90es::Patch>& LibrarianController::catalogPatch(int row) {
    auto it = catPatches_.find(row);
    if (it == catPatches_.end()) it = catPatches_.emplace(row, catalog_->patchAt(row)).first;
    return it->second;
}

// Posizione libera per il Catalogo: vuota, oppure con la patch iniziale di Yamaha (segnaposto)
static bool placeholder(const lb::TotalLibrary& L, const lb::SlotRef& r) {
    const auto p = L.slot(r).patch;
    if (!p) return true;
    static const std::set<std::string> names = {"Init Voice", "Init Kit", "Init Perf", "Init Mastr", "Init Multi", "----------"};
    std::string n = p->name();
    while (!n.empty() && n.back() == ' ') n.pop_back();
    return names.count(n) > 0;
}

LibrarianController::Plan LibrarianController::plan(const QVariantList& rows, const lb::TotalLibrary& dst, int code, int index,
                                                    bool freeOnly) {
    if (rows != catRowsCached_) {  // l'elenco del catalogo è cambiato: si rilegge
        catPatches_.clear();
        catRowsCached_ = rows;
    }
    Plan p;
    std::set<lb::SlotRef> taken;
    const auto* fixed = code >= 0 ? lb::bank_info(std::uint8_t(code)) : nullptr;
    int next = std::max(0, index);
    // Sostituendo di seguito: finito il banco scelto si continua nei banchi seguenti dello stesso tipo
    // (256 voci da USER1:001 vanno in USER1 e USER2)
    std::vector<const lb::BankInfo*> run;
    if (fixed) {
        bool reached = false;
        for (const auto& b : lb::banks()) {
            if (b.kind != fixed->kind) continue;
            if (b.code == fixed->code) reached = true;
            if (reached) run.push_back(&b);
        }
    }
    std::size_t runBank = 0;
    for (const auto& rv : rows) {
        const int row = rv.toInt();
        const auto& v = catalogPatch(row);
        if (!v) {
            ++p.unreadable;
            continue;
        }
        if (catalog_->convertedAt(row)) ++p.adapted;
        // Dalla posizione scelta in avanti, solo nelle libere: il banco scelto, poi i banchi seguenti dello stesso tipo
        if (fixed && freeOnly) {
            if (fixed->kind != v->kind()) {
                ++p.wrongKind;
                continue;
            }
            std::optional<lb::SlotRef> free;
            bool reached = false;
            for (const auto& b : lb::banks()) {
                if (b.kind != fixed->kind) continue;
                if (b.code == fixed->code) reached = true;
                if (!reached || free) continue;
                for (int i = b.code == fixed->code ? std::max(0, index) : 0; i < b.size && !free; ++i) {
                    const lb::SlotRef r{b.code, i};
                    if (placeholder(dst, r) && !taken.count(r)) free = r;
                }
            }
            if (!free) {
                ++p.left;
                continue;
            }
            taken.insert(*free);
            p.put.push_back({row, *free, false});
            continue;
        }
        if (fixed) {
            if (fixed->kind != v->kind()) {
                ++p.wrongKind;
                continue;
            }
            while (runBank < run.size() && next >= run[runBank]->size) {
                ++runBank;
                next = 0;
            }
            if (runBank >= run.size()) {
                ++p.left;
                continue;
            }
            const lb::SlotRef r{run[runBank]->code, next++};
            p.put.push_back({row, r, !placeholder(dst, r)});
            continue;
        }
        std::optional<lb::SlotRef> free;
        for (const auto& b : lb::banks()) {
            if (b.kind != v->kind() || free) continue;
            for (int i = 0; i < b.size && !free; ++i) {
                const lb::SlotRef r{b.code, i};
                if (placeholder(dst, r) && !taken.count(r)) free = r;
            }
        }
        if (!free) {
            ++p.left;
            continue;
        }
        taken.insert(*free);
        p.put.push_back({row, *free, false});
    }
    return p;
}

QVariantMap LibrarianController::planCatalogAdd(const QVariantList& rows, int doc, int code, int index, bool freeOnly) {
    static const lb::TotalLibrary blankLib;
    const auto& dst = doc >= 0 && doc < int(docs_.size()) ? *docs_[std::size_t(doc)] : blankLib;
    const auto p = plan(rows, dst, code, index, freeOnly);
    int over = 0;
    QVariantList places;   // per la griglia: dove va ogni suono
    int n = 0;
    for (const auto& x : p.put) {
        over += x.overwrite;
        const auto& v = catalogPatch(x.row);
        places << QVariantMap{{"code", int(x.where.bank)}, {"index", x.where.index}, {"n", ++n},
                              {"name", v ? q(v->name()) : QString()}, {"overwrite", x.overwrite}};
    }
    return {{"fits", int(p.put.size())}, {"overwrite", over}, {"left", p.left}, {"wrongKind", p.wrongKind}, {"places", places},
            {"adapted", p.adapted}, {"unreadable", p.unreadable},
            {"first", p.put.empty() ? QString() : q(lb::slot_label(p.put.front().where))},
            {"last", p.put.empty() ? QString() : q(lb::slot_label(p.put.back().where))}};
}

QVariantList LibrarianController::slotNames(int doc, int code) const {
    QVariantList out;
    const auto* b = lb::bank_info(std::uint8_t(code));
    if (!b) return out;
    for (int i = 0; i < b->size; ++i) {
        if (doc < 0 || doc >= int(docs_.size())) {
            out << QVariantMap{{"name", QString()}, {"empty", true}, {"label", q(lb::slot_label({b->code, i}))}};
            continue;
        }
        const auto& L = *docs_[std::size_t(doc)];
        out << QVariantMap{{"name", q(L.name({b->code, i}))}, {"empty", placeholder(L, {b->code, i})},
                           {"label", q(lb::slot_label({b->code, i}))}};
    }
    return out;
}

QString LibrarianController::addCatalogSounds(const QVariantList& rows, int doc, int code, int index, bool withOrigin,
                                              bool freeOnly) {
    if (busy()) return {};
    if (doc < 0 || doc >= int(docs_.size())) {
        if (!blank(lib())) newDocument();  // una libreria nuova ancora vuota si usa così com'è
        doc = active_;
    }
    auto& dst = *docs_[std::size_t(doc)];
    const auto p = plan(rows, dst, code, index, freeOnly);
    std::vector<std::pair<lb::SlotRef, lb::Slot>> values;
    for (const auto& x : p.put) {
        lb::Slot sl;
        sl.patch = *catalogPatch(x.row);
        sl.comment = withOrigin ? catalog_->originOf(x.row).toStdString() : dst.slot(x.where).comment;
        values.push_back({x.where, sl});
    }
    catPatches_.clear();
    catRowsCached_.clear();
    if (!values.empty()) dst.set_many(values, "catalog");
    if (doc != active_) switchTo(doc);
    else refresh();
    if (!values.empty()) setBank(values.front().first.bank);
    AppLog::event(AppLog::Level::Info, QStringLiteral("librarian"), QStringLiteral("library.catalog_sounds_added"),
                  {{QStringLiteral("sound_count"), qint64(values.size())}, {QStringLiteral("left"), p.left},
                   {QStringLiteral("adapted"), p.adapted}, {QStringLiteral("with_origin"), withOrigin}});
    const QString name = documents().value(doc).toMap().value("name").toString();
    QString t = values.empty() ? tr("Nothing added to “%1”").arg(name)
                               : tr("%n sound(s) added to “%1”, from %2 to %3", "", int(values.size()))
                                     .arg(name, q(lb::slot_label(values.front().first)), q(lb::slot_label(values.back().first)));
    if (p.left) t += QStringLiteral(" · ") + tr("%n did not fit", "", p.left);
    if (p.wrongKind) t += QStringLiteral(" · ") + tr("%n of another kind left out", "", p.wrongKind);
    if (p.adapted) t += QStringLiteral(" · ") + tr("%n adapted from another model", "", p.adapted);
    emit message(t);
    return t;
}

// ---- Controllo (ARC-64) ----
QVariantList LibrarianController::checkLibrary() const {
    QVariantList l;
    using K = lb::TotalLibrary::Issue::Kind;
    for (const auto& is : lib().check()) {
        QString kind, text;
        switch (is.kind) {
            case K::MissingVoice:
                kind = QStringLiteral("missing");
                text = tr("%1 “%2” uses %3, which is empty").arg(q(lb::slot_label(is.where)), q(lib().name(is.where)), q(lb::slot_label(is.target)));
                break;
            case K::NeedsBoard:
                kind = QStringLiteral("board");
                text = tr("%1: %n PLG voice(s); the instrument needs the matching board", "", is.count)
                           .arg(QString::fromLatin1(lb::bank_info(is.where.bank)->name));
                break;
            case K::UsesPlgVoice:
                kind = QStringLiteral("board");
                text = tr("%1 “%2” uses the PLG voice %3: it needs the board").arg(q(lb::slot_label(is.where)), q(lib().name(is.where)), q(lb::slot_label(is.target)));
                break;
        }
        l << QVariantMap{{"kind", kind}, {"text", text}, {"code", int(is.where.bank)}, {"slot", is.where.index}};
    }
    // Banchi in parte vuoti: non è un errore, si ricorda prima di trasmettere
    for (const auto& b : lb::banks()) {
        if (b.kind == s90es::PatchKind::PlgVoice) continue;
        const int used = lib().used(b.code);
        if (used > 0 && used < b.size)
            l << QVariantMap{{"kind", QStringLiteral("empty")},
                             {"text", tr("%1: %n empty position(s); transmitting the bank leaves the instrument's sound there", "", b.size - used)
                                          .arg(QString::fromLatin1(b.name))},
                             {"code", int(b.code)}, {"slot", -1}};
    }
    return l;
}

bool LibrarianController::listening() const { return audition_ && audition_->playing(); }
void LibrarianController::stopListening() { if (audition_) audition_->stop(); }

// Ascolta: il suono va nell'edit buffer (niente in memoria) e poi l'app suona una frase adatta alla
// sua categoria. L'edit buffer suona solo se lo strumento è nel modo giusto e con un programma dello
// stesso tipo scelto: se no prima si sceglie il primo programma di quel tipo (PRE1 001, DR PRE 01,
// PERFORMANCE 001...). Prima «Ascolta» mandava solo l'edit buffer e non si sentiva niente.
void LibrarianController::sendToEditBuffer(int index, bool phrase) {
    auto s = lib().slot(ref(index));
    if (!s.patch) return;
    audition_->stop();
    const auto kind = s.patch->kind();
    QString cat;
    const auto& d = s.patch->data();
    if (kind == s90es::PatchKind::DrumKit) cat = QStringLiteral("Dr");
    else if (kind == s90es::PatchKind::NormalVoice) cat = d.size() > 12 && d[12] > 0 && d[12] < ct::category_count() ? q(ct::category_code(d[12])) : QString();
    else cat = QStringLiteral("perf");
    const QString name = q(lib().name(ref(index)));
    auto send = [this, patch = *s.patch, name, cat, phrase] {
        auto e = midi_->sendEditBuffer(patch, name, [this, cat, phrase] { if (phrase) audition_->play(cat); });
        if (!e.isEmpty()) emit message(e);
        else emit message(tr("Listening to “%1” from the edit buffer: nothing is stored").arg(name));
    };
    const auto& cur = midi_->currentPatch();
    if (cur && cur->kind() == kind) { send(); return; }
    // Modo e programma del tipo giusto, senza la rilettura che segue un cambio di modo dall'app
    auto& svc = midi_->service();
    const std::uint8_t mode = kind == s90es::PatchKind::Performance ? 1 : kind == s90es::PatchKind::Multi ? 3 : kind == s90es::PatchKind::Master ? 4 : 0;
    const s90es::Bytes m{mode};
    svc.parameter_change({0x0A, 0x00, 0x01}, s90es::ByteView(m.data(), m.size()));
    const int ch = midi_->channel() - 1;
    auto pc = [&](int msb, int lsb) {
        const s90es::Bytes a{std::uint8_t(0xB0 | ch), 0, std::uint8_t(msb)}, b{std::uint8_t(0xB0 | ch), 32, std::uint8_t(lsb)}, c{std::uint8_t(0xC0 | ch), 0};
        svc.send_short(s90es::ByteView(a.data(), a.size()));
        svc.send_short(s90es::ByteView(b.data(), b.size()));
        svc.send_short(s90es::ByteView(c.data(), c.size()));
    };
    if (kind == s90es::PatchKind::NormalVoice || kind == s90es::PatchKind::DrumKit) {
        auto* pre = midi_->presets();
        for (int b = 0; b < pre->banks().size(); ++b)
            if (pre->isDrum(b) == (kind == s90es::PatchKind::DrumKit)) { pc(pre->msb(b), pre->lsb(b)); break; }
    } else if (kind == s90es::PatchKind::Performance) pc(63, 64);
    else if (kind == s90es::PatchKind::Multi) pc(63, 65);
    else { const s90es::Bytes z{0}; svc.parameter_change({0x0A, 0x00, 0x00}, s90es::ByteView(z.data(), z.size())); }
    QTimer::singleShot(450, this, send);   // il tempo di caricare il programma, poi l'edit buffer
}

void LibrarianController::receiveFromEditBuffer(int index) {
    const auto* b = lb::bank_info(std::uint8_t(bank_));
    if (!b) return;
    auto r = ref(index);
    QPointer<LibrarianController> self(this);
    auto e = midi_->service().request_edit_buffer(b->kind, [self, r, kind = b->kind](std::optional<s90es::Patch> p, const s90es::Message& err) {
        if (!self) return;
        if (!p) {
            // L'S90 ES invia solo l'edit buffer del modo in cui si trova (prove del 4/12/2026)
            const QString mode = kind == s90es::PatchKind::Performance ? QStringLiteral("PERFORM")
                               : kind == s90es::PatchKind::Multi       ? QStringLiteral("MULTI/SEQPLAY")
                               : kind == s90es::PatchKind::Master      ? QStringLiteral("MASTER")
                                                                       : QStringLiteral("VOICE");
            if (err.key == "midi.timeout" && kind == s90es::PatchKind::DrumKit)
                emit self->message(self->tr("%1. The instrument sends the drum kit only while a drum kit is chosen in VOICE mode: choose one and try again.").arg(coreText(err)));
            else if (err.key == "midi.timeout")
                emit self->message(self->tr("%1. The instrument sends the edit buffer only of the mode it is in: put it in %2 mode and try again.").arg(coreText(err), mode));
            else
                emit self->message(coreText(err));
            return;
        }
        self->lib().set_patch(r, *p);
        self->refresh();
        emit self->message(self->tr("Received from the edit buffer into %1").arg(q(lb::slot_label(r))));
    }, midi_->now());
    if (!e.empty()) emit message(coreText(e));
}

void LibrarianController::startTransfer(std::vector<lb::Transfer::Item> items, bool force, const QString& what,
                                        const QString& direction) {
    if (transfer_ || items.empty()) return;
    transferTrace_ = AppLog::begin(QStringLiteral("librarian"), QStringLiteral("bank_transfer"),
                                   {{QStringLiteral("direction"), direction},
                                    {QStringLiteral("item_count"), qint64(items.size())},
                                    {QStringLiteral("forced"), force}});
    // Durate misurate su un S90 ES (27/12/2026, memoria completa): scrittura con verifica, lettura
    expected_.clear();
    for (const auto& it : items) {
        const auto* b = lb::bank_info(it.where.bank);
        const auto k = b ? b->kind : s90es::PatchKind::NormalVoice;
        const bool w = it.write.has_value();
        double sec = w ? 1.25 : 0.33;
        if (k == s90es::PatchKind::DrumKit) sec = w ? 11.1 : 2.3;
        else if (k == s90es::PatchKind::Performance) sec = w ? 0.74 : 0.22;
        else if (k == s90es::PatchKind::Multi) sec = w ? 1.08 : 0.30;
        else if (k == s90es::PatchKind::Master) sec = w ? 0.31 : 0.15;
        expected_.push_back(sec);
    }
    transferClock_.start();
    transfer_ = std::make_unique<lb::Transfer>(midi_->service(), std::move(items), force);
    midi_->holdLive(true);  // le modifiche dal vivo aspettano la fine
    transferWhat_ = what;
    progressText_ = what;
    emit busyChanged();
    emit progressChanged();
    timer_.start();
}

void LibrarianController::finishTransfer() {
    timer_.stop();
    std::vector<std::pair<lb::SlotRef, lb::Slot>> received;
    int reads = 0, writes = 0;
    QString firstError;
    for (const auto& r : transfer_->results()) {
        if (!r.error.empty()) {
            if (firstError.isEmpty()) firstError = q(lb::slot_label(r.where)) + QStringLiteral(": ") + coreText(r.error);
            continue;
        }
        if (r.read) {
            lb::Slot s = lib().slot(r.where);
            s.patch = *r.read;
            received.push_back({r.where, s});
            ++reads;
        } else {
            ++writes;
        }
    }
    if (!received.empty() && !mirrorOnly_) lib().set_many(received, "receive");
    // Ciò che si è letto o scritto è ora certo: va nella copia dello strumento, e i nomi delle posizioni
    // (USER1/2, DR USER) al pannello e alla griglia del dial (bug 8)
    // Le scritture vanno com'è le ha rilette lo strumento; se la cornice non si è chiusa non sono certe
    const bool closed = transfer_->close_error().empty();
    for (const auto& r : transfer_->results()) {
        if (!r.error.empty()) continue;
        if (!r.read && !closed) continue;
        const auto patch = r.read ? std::optional<s90es::Patch>(*r.read) : r.stored ? r.stored : lib().slot(r.where).patch;
        if (patch) noteInstrument(r.where, *patch);
    }
    if (mirrorOnly_ && !transfer_->cancelled() && transfer_->errors() == 0) {
        QSettings().setValue(QStringLiteral("librarian/mirrorComplete"), QDateTime::currentDateTime());
        ++mirrorRevision_;   // chi mostra la data della lettura completa (copia di sicurezza) si aggiorna
        emit mirrorChanged();
    }
    // Verifica della copia aperta: si aggiornano solo le posizioni lette che risultano diverse
    QString verifyNote;
    if (verifying_ && instrumentDoc_) {
        lb::TotalLibrary* doc = nullptr;
        for (auto& d : docs_) if (d.get() == instrumentDoc_) doc = d.get();
        std::vector<std::pair<lb::SlotRef, lb::Slot>> changed;
        for (const auto& r : transfer_->results()) {
            if (!r.error.empty() || !r.read || !doc) continue;
            const auto old = doc->slot(r.where).patch;
            if (!old || old->data() != r.read->data()) {
                lb::Slot s = doc->slot(r.where);
                s.patch = *r.read;
                changed.push_back({r.where, s});
            }
        }
        if (doc && !changed.empty()) {
            const bool wasClean = !doc->modified();
            doc->set_many(changed, "instrument check");
            if (wasClean) doc->mark_unmodified();
        }
        verifyNote = changed.empty() ? tr("the copy matches the instrument")
                                     : tr("%n position(s) changed on the instrument, updated in the copy", "", int(changed.size()));
    }
    verifying_ = false;
    mirrorOnly_ = false;
    QString t = transfer_->cancelled() ? tr("%1 stopped").arg(transferWhat_) : tr("%1 finished").arg(transferWhat_);
    if (reads) t += QStringLiteral(" · ") + tr("received: %1").arg(reads);
    if (writes && closed) t += QStringLiteral(" · ") + tr("written and verified: %1").arg(writes);
    if (writes && !closed)
        t += QStringLiteral(" · ") + tr("written: %1, but the end of the writing did not reach the instrument (%2): they may not stay after switching off")
                                         .arg(writes).arg(coreText(transfer_->close_error()));
    if (transfer_->errors()) t += QStringLiteral(" · ") + tr("errors: %1 (%2)").arg(transfer_->errors()).arg(firstError);
    if (!verifyNote.isEmpty() && !transfer_->cancelled()) t += QStringLiteral(" · ") + verifyNote;
    const bool succeeded = transfer_->errors() == 0 && !transfer_->cancelled() && closed;
    AppLog::end(transferTrace_, QStringLiteral("librarian"), QStringLiteral("bank_transfer"), succeeded,
                succeeded ? QString() : (transfer_->cancelled() ? QStringLiteral("cancelled") : QStringLiteral("midi.transfer_failed")),
                {{QStringLiteral("read_count"), reads}, {QStringLiteral("written_count"), writes},
                 {QStringLiteral("error_count"), transfer_->errors()}, {QStringLiteral("cancelled"), transfer_->cancelled()}});
    transfer_.reset();
    midi_->holdLive(false);
    emit busyChanged();
    emit progressChanged();
    refresh();
    emit message(t);
}

void LibrarianController::receiveBanks(const QVariantList& codes) {
    std::vector<lb::Transfer::Item> items;
    for (const auto& c : codes) {
        const auto* b = lb::bank_info(std::uint8_t(c.toInt()));
        if (!b || b->kind == s90es::PatchKind::PlgVoice) continue;  // le voci PLG non rispondono alla Dump Request
        for (int i = 0; i < b->size; ++i) items.push_back({{b->code, i}, std::nullopt});
    }
    startTransfer(std::move(items), false, tr("Receiving banks"), QStringLiteral("receive"));
}

void LibrarianController::transmitBanks(const QVariantList& codes, bool force) {
    std::vector<lb::Transfer::Item> items;
    for (const auto& c : codes) {
        const auto* b = lb::bank_info(std::uint8_t(c.toInt()));
        if (!b) continue;
        for (int i = 0; i < b->size; ++i) {
            auto s = lib().slot({b->code, i});
            if (s.patch) items.push_back({{b->code, i}, s.patch});  // le posizioni vuote non si inviano
        }
    }
    startTransfer(std::move(items), force, tr("Transmitting banks"), QStringLiteral("transmit"));
}

int LibrarianController::childCount(const QVariantList& rows) const {
    std::set<lb::SlotRef> ch;
    for (const auto& r : rows)
        for (const auto& c : lib().children(ref(r.toInt()))) ch.insert(c);
    return int(ch.size());
}

void LibrarianController::receiveSelected(const QVariantList& rows, bool withChildren) {
    const auto* b = lb::bank_info(std::uint8_t(bank_));
    if (!b || b->kind == s90es::PatchKind::PlgVoice) return;
    std::vector<lb::Transfer::Item> items;
    for (const auto& r : rows) items.push_back({ref(r.toInt()), std::nullopt});
    // Le voci usate, secondo i riferimenti della libreria (LIB-33)
    if (withChildren) {
        std::set<lb::SlotRef> ch;
        for (const auto& r : rows)
            for (const auto& c : lib().children(ref(r.toInt()))) ch.insert(c);
        for (const auto& c : ch) items.push_back({c, std::nullopt});
    }
    startTransfer(std::move(items), false, tr("Receiving"), QStringLiteral("receive"));
}

void LibrarianController::transmitSelected(const QVariantList& rows, bool force, bool withChildren) {
    std::vector<lb::Transfer::Item> items;
    std::set<lb::SlotRef> ch;
    for (const auto& r : rows) {
        auto s = lib().slot(ref(r.toInt()));
        if (s.patch) items.push_back({ref(r.toInt()), s.patch});
        if (withChildren)
            for (const auto& c : lib().children(ref(r.toInt()))) ch.insert(c);
    }
    // Prima le voci, poi le patch che le usano (LIB-33)
    std::vector<lb::Transfer::Item> first;
    for (const auto& c : ch) {
        auto s = lib().slot(c);
        if (s.patch) first.push_back({c, s.patch});
    }
    items.insert(items.begin(), first.begin(), first.end());
    startTransfer(std::move(items), force, tr("Transmitting"), QStringLiteral("transmit"));
}

void LibrarianController::cancelTransfer() {
    if (transfer_) transfer_->cancel();
}

QString LibrarianController::slotLabel(int index) const { return q(lb::slot_label(ref(index))); }

void LibrarianController::putPatch(int bank, int index, const s90es::Patch& p) {
    lib().set_patch({std::uint8_t(bank), index}, p);
    refresh();
}

// ---- Opzioni (LIB-07, LIB-21) ----

void LibrarianController::setStartup(const QString& v) {
    if (v == startup_ || (v != QLatin1String("empty") && v != QLatin1String("last") && v != QLatin1String("instrument"))) return;
    startup_ = v;
    QSettings().setValue(QStringLiteral("librarian/startup"), v);
    emit optionsChanged();
}

void LibrarianController::setPasteChildren(const QString& v) {
    if (v == pasteChildren_ || (v != QLatin1String("ask") && v != QLatin1String("always") && v != QLatin1String("never"))) return;
    pasteChildren_ = v;
    QSettings().setValue(QStringLiteral("librarian/pasteChildren"), v);
    emit optionsChanged();
}

void LibrarianController::setAutoListen(bool on) {
    if (on == autoListen_) return;
    autoListen_ = on;
    QSettings().setValue(QStringLiteral("librarian/autoListen"), on);
    emit optionsChanged();
}

void LibrarianController::remember() {
    if (!lib().path().empty()) QSettings().setValue(QStringLiteral("librarian/last"), q(ct::utf8(lib().path())));
}

void LibrarianController::start() {
    // Copia dello strumento (di serie): l'ultima lettura della memoria, se c'è
    if (startup_ == QLatin1String("instrument")) {
        if (mirrorInfo().value(QStringLiteral("positions")).toInt() > 0) openMirrorCopy();
        return;
    }
    if (startup_ != QLatin1String("last")) return;
    const QString last = QSettings().value(QStringLiteral("librarian/last")).toString();
    if (last.isEmpty()) return;
    if (!QFileInfo::exists(last)) {
        AppLog::event(AppLog::Level::Warning, QStringLiteral("librarian"), QStringLiteral("library.last_missing"),
                      {{QStringLiteral("file_path"), last}});
        emit message(tr("The last library (%1) is no longer there: a new library is open.").arg(last));
        return;
    }
    open(QUrl::fromLocalFile(last));
}

QString LibrarianController::bankKind() const {
    const auto* b = lb::bank_info(std::uint8_t(bank_));
    return b ? kindKeyOf(b->kind) : QString();
}

// ---- Vista, ricerca, ordinamento (LIB-12, LIB-14, LIB-15) ----

void LibrarianController::sortBy(const QString& key) {
    if (key.isEmpty()) {
        sortKey_.clear();
        sortDesc_ = false;
    } else if (key == sortKey_) {
        sortDesc_ = !sortDesc_;
    } else {
        sortKey_ = key;
        sortDesc_ = false;
    }
    refresh();
}

void LibrarianController::sortSelected(const QVariantList& rows, const QString& key, bool descending) {
    std::vector<int> positions;
    for (const auto& r : rows) positions.push_back(r.toInt());
    std::sort(positions.begin(), positions.end());
    positions.erase(std::unique(positions.begin(), positions.end()), positions.end());
    if (positions.size() < 2) return;
    struct Row { int slot; bool empty; QString key; };
    std::vector<Row> v;
    for (int i : positions) {
        auto s = lib().slot(ref(i));
        QString k = key == QLatin1String("category") ? categoryOf(s) : key == QLatin1String("comment") ? q(s.comment) : q(lib().name(ref(i)));
        v.push_back({i, !s.patch, k});
    }
    std::stable_sort(v.begin(), v.end(), [descending](const Row& a, const Row& b) {
        if (a.empty != b.empty) return b.empty;
        int c = QString::compare(a.key, b.key, Qt::CaseInsensitive);
        return c != 0 && (descending ? c > 0 : c < 0);
    });
    std::vector<int> order;
    for (const auto& r : v) order.push_back(r.slot);
    lib().arrange(std::uint8_t(bank_), positions, order);
    AppLog::event(AppLog::Level::Info, QStringLiteral("librarian"), QStringLiteral("positions.sorted"),
                  {{QStringLiteral("bank_code"), bank_}, {QStringLiteral("slot_count"), qint64(positions.size())},
                   {QStringLiteral("sort_key"), key}});
    refresh();
}

QVariantList LibrarianController::search(const QString& text) const {
    // Su tutte le librerie aperte (LIB-15, evoluzione); prima quella attiva
    QVariantList out;
    const QString t = text.trimmed();
    if (t.isEmpty()) return out;
    std::vector<int> order{active_};
    for (int d = 0; d < int(docs_.size()); ++d)
        if (d != active_) order.push_back(d);
    for (int d : order) {
        const auto& L = *docs_[std::size_t(d)];
        const QString docName = docTitle(L);
        for (const auto& b : lb::banks()) {
            for (int i = 0; i < b.size; ++i) {
                lb::SlotRef r{b.code, i};
                auto s = L.slot(r);
                if (!s.patch) continue;
                const QString name = q(L.name(r)), cat = categoryOf(s), com = q(s.comment);
                QString field;
                if (name.contains(t, Qt::CaseInsensitive)) field = QStringLiteral("name");
                else if (cat.contains(t, Qt::CaseInsensitive)) field = QStringLiteral("category");
                else if (com.contains(t, Qt::CaseInsensitive)) field = QStringLiteral("comment");
                else continue;
                out << QVariantMap{{"doc", d}, {"docName", docName}, {"code", int(b.code)}, {"bank", QString::fromLatin1(b.name)}, {"index", i},
                                   {"label", q(lb::slot_label(r))}, {"name", name}, {"category", cat}, {"comment", com}, {"field", field}};
            }
        }
    }
    return out;
}

// ---- Scambio (LIB-22) ----

void LibrarianController::swapWith(int index, int code, int target) {
    lb::SlotRef a = ref(index), b{std::uint8_t(code), target};
    try {
        lib().swap(a, b);
    } catch (const s90es::FormatError& e) {
        emit message(coreText(e.message()));
        return;
    }
    AppLog::event(AppLog::Level::Info, QStringLiteral("librarian"), QStringLiteral("slots.swapped"),
                  {{QStringLiteral("bank_code"), bank_}, {QStringLiteral("position"), index},
                   {QStringLiteral("target_bank_code"), code}, {QStringLiteral("target_position"), target}});
    refresh();
    emit message(tr("Swapped %1 and %2").arg(q(lb::slot_label(a)), q(lb::slot_label(b))));
}

// ---- Duplicati (LIB-24) ----

QVariantList LibrarianController::findDuplicates(const QVariantList& rows, bool ignoreName) const {
    std::vector<lb::SlotRef> scope;
    if (rows.isEmpty()) {
        for (const auto& b : lb::banks())
            for (int i = 0; i < b.size; ++i) scope.push_back({b.code, i});
    } else {
        for (const auto& r : rows) scope.push_back(ref(r.toInt()));
    }
    QVariantList out;
    for (const auto& g : lib().duplicates(scope, ignoreName)) {
        QVariantList items;
        for (const auto& s : g)
            items << QVariantMap{{"code", int(s.bank)}, {"index", s.index}, {"label", q(lb::slot_label(s))},
                                 {"name", q(lib().name(s))}, {"comment", q(lib().slot(s).comment)},
                                 {"used", int(lib().parents(s).size())}};
        out << QVariantMap{{"items", items}};
    }
    return out;
}

void LibrarianController::removeDuplicates(const QVariantList& remove) {
    std::vector<std::pair<lb::SlotRef, lb::SlotRef>> v;
    for (const auto& x : remove) {
        auto m = x.toMap();
        v.push_back({{std::uint8_t(m.value("code").toInt()), m.value("index").toInt()},
                     {std::uint8_t(m.value("keepCode").toInt()), m.value("keepIndex").toInt()}});
    }
    if (v.empty()) return;
    lib().remove_duplicates(v);
    AppLog::event(AppLog::Level::Info, QStringLiteral("librarian"), QStringLiteral("duplicates.removed"),
                  {{QStringLiteral("slot_count"), qint64(v.size())}});
    refresh();
    emit message(tr("%n duplicate(s) removed. The parts that used them now use the copy that was kept. Undo brings them back.", "", int(v.size())));
}

// ---- Esportazioni (LIB-05, LIB-06) ----


bool LibrarianController::exportNames(const QUrl& file) {
    if (!file.isLocalFile()) return false;
    QFile f(file.toLocalFile());
    if (!f.open(QIODevice::WriteOnly | QIODevice::Text | QIODevice::Truncate)) {
        emit message(tr("Cannot write %1").arg(file.toLocalFile()));
        return false;
    }
    QTextStream out(&f);
    out << fileName() << "\n";
    for (const auto& b : lb::banks()) {
        int used = 0;
        for (int i = 0; i < b.size; ++i) used += lib().slot({b.code, i}).patch.has_value();
        if (!used) continue;
        out << "\n[" << b.name << "]\n";
        for (int i = 0; i < b.size; ++i) {
            lb::SlotRef r{b.code, i};
            auto s = lib().slot(r);
            if (!s.patch) continue;
            out << q(lb::slot_label(r)).leftJustified(24) << q(lib().name(r)).leftJustified(12);
            const QString cat = categoryOf(s);
            if (!cat.isEmpty()) out << "  " << cat.leftJustified(14);
            if (!s.comment.empty()) out << "  " << q(s.comment);
            out << "\n";
        }
    }
    AppLog::event(AppLog::Level::Info, QStringLiteral("librarian"), QStringLiteral("names.exported"),
                  {{QStringLiteral("file_path"), file.toLocalFile()}});
    emit message(tr("Names exported to %1").arg(QFileInfo(f).fileName()));
    return true;
}

bool LibrarianController::exportCakewalk(const QUrl& file) {
    if (!file.isLocalFile()) return false;
    QFile f(file.toLocalFile());
    if (!f.open(QIODevice::WriteOnly | QIODevice::Text | QIODevice::Truncate)) {
        emit message(tr("Cannot write %1").arg(file.toLocalFile()));
        return false;
    }
    // Instrument Definition (.ins) di Cakewalk/SONAR: nomi delle voci utente con il loro Bank Select
    const QString title = QStringLiteral("Yamaha S90 ES - ") + QFileInfo(fileName()).completeBaseName();
    QTextStream out(&f);
    out << "; " << title << "\n; S90ES Architect\n\n.Patch Names\n\n";
    QStringList refs;
    for (const auto& b : lb::banks()) {
        if (!b.msb) continue;  // performance, multi, master e PLG: non si richiamano con Bank Select dalle voci
        const QString bank = QStringLiteral("S90 ES ") + QString::fromLatin1(b.name);
        out << "[" << bank << "]\n";
        for (int i = 0; i < b.size; ++i) {
            QString n = q(lib().name({b.code, i}));
            out << i << "=" << (n.isEmpty() ? QStringLiteral("--") : n) << "\n";
        }
        out << "\n";
        refs << QStringLiteral("Patch[%1]=%2").arg(b.msb * 128 + b.lsb).arg(bank);
    }
    out << ".Instrument Definitions\n\n[" << title << "]\n";
    for (const auto& r : refs) out << r << "\n";
    out << "\n";
    AppLog::event(AppLog::Level::Info, QStringLiteral("librarian"), QStringLiteral("cakewalk.exported"),
                  {{QStringLiteral("file_path"), file.toLocalFile()}});
    emit message(tr("Instrument definition written to %1").arg(QFileInfo(f).fileName()));
    return true;
}

// ---- Program Change (LIB-45) ----

bool LibrarianController::selectable(int index) const {
    const auto* b = lb::bank_info(std::uint8_t(bank_));
    return b && index >= 0 && index < b->size && b->kind != s90es::PatchKind::PlgVoice;
}

void LibrarianController::selectOnInstrument(int index) {
    if (!selectable(index)) return;
    const auto* b = lb::bank_info(std::uint8_t(bank_));
    const QString label = q(lb::slot_label(ref(index))) + QStringLiteral(" ") + q(lib().name(ref(index)));
    switch (b->kind) {
        case s90es::PatchKind::NormalVoice:
        case s90es::PatchKind::DrumKit:
            midi_->modeChange(QStringLiteral("VOICE"));
            midi_->controlChange(0, b->msb);
            midi_->controlChange(32, b->lsb);
            break;
        case s90es::PatchKind::Performance:
        case s90es::PatchKind::Multi:
        case s90es::PatchKind::Master: {
            const QString mode = b->kind == s90es::PatchKind::Performance ? QStringLiteral("PERFORM")
                               : b->kind == s90es::PatchKind::Multi       ? QStringLiteral("MULTI/SEQPLAY")
                                                                          : QStringLiteral("MASTER");
            midi_->modeChange(mode);
            midi_->selectModeProgram(mode, index, label);
            AppLog::event(AppLog::Level::Info, QStringLiteral("librarian"), QStringLiteral("program.selected"),
                          {{QStringLiteral("bank_code"), bank_}, {QStringLiteral("position"), index}});
            return;
        }
        default: return;
    }
    midi_->programChange(index, label);
    AppLog::event(AppLog::Level::Info, QStringLiteral("librarian"), QStringLiteral("program.selected"),
                  {{QStringLiteral("bank_code"), bank_}, {QStringLiteral("position"), index}});
}

// ---- Più librerie aperte (LIB-03) e trascinamento (LIB-13) ----

bool LibrarianController::blank(const lb::TotalLibrary& l) const {
    if (titles_.count(&l)) return false;  // una libreria a cui l'utente ha dato un nome resta
    if (!l.path().empty() || l.modified()) return false;
    for (const auto& b : lb::banks())
        for (int i = 0; i < b.size; ++i)
            if (l.slot({b.code, i}).patch) return false;
    return true;
}

QVariantList LibrarianController::documents() const {
    QVariantList l;
    for (const auto& d : docs_)
        l << QVariantMap{{"name", docTitle(*d)},
                         {"modified", d->modified()}, {"path", q(ct::utf8(d->path()))}};
    return l;
}

bool LibrarianController::documentModified(int doc) const {
    return doc >= 0 && doc < int(docs_.size()) && docs_[std::size_t(doc)]->modified();
}

void LibrarianController::switchTo(int doc) {
    if (doc < 0 || doc >= int(docs_.size()) || doc == active_ || busy()) return;
    active_ = doc;
    current_ = -1;
    emit currentChanged();
    refresh();
}

void LibrarianController::newDocument() {
    if (busy()) return;
    docs_.push_back(std::make_unique<lb::TotalLibrary>());
    active_ = int(docs_.size()) - 1;
    current_ = -1;
    emit currentChanged();
    refresh();
    AppLog::event(AppLog::Level::Info, QStringLiteral("librarian"), QStringLiteral("library.created"));
}

void LibrarianController::closeDocument(int doc) {
    if (doc < 0 || doc >= int(docs_.size()) || busy()) return;
    AppLog::event(AppLog::Level::Info, QStringLiteral("librarian"), QStringLiteral("library.closed"),
                  {{QStringLiteral("file_path"), q(ct::utf8(docs_[std::size_t(doc)]->path()))}});
    if (docs_[std::size_t(doc)].get() == instrumentDoc_) instrumentDoc_ = nullptr;
    titles_.erase(docs_[std::size_t(doc)].get());
    docs_.erase(docs_.begin() + doc);
    QTimer::singleShot(0, this, [this] { writeRecovery(); });
    if (docs_.empty()) docs_.push_back(std::make_unique<lb::TotalLibrary>());
    if (active_ >= int(docs_.size()) || active_ > doc) active_ = std::max(0, active_ - (active_ > doc ? 1 : 0));
    active_ = std::min(active_, int(docs_.size()) - 1);
    current_ = -1;
    emit currentChanged();
    refresh();
}

void LibrarianController::dropRows(const QVariantList& rows, int toDoc, int target) {
    std::vector<int> sel;
    for (const auto& r : rows) sel.push_back(r.toInt());
    std::sort(sel.begin(), sel.end());
    sel.erase(std::unique(sel.begin(), sel.end()), sel.end());
    const auto* b = lb::bank_info(std::uint8_t(bank_));
    if (sel.empty() || !b || busy()) return;
    if (toDoc < 0 || toDoc >= int(docs_.size())) return;
    if (toDoc == active_) {
        // Spostamento nello stesso banco: le scelte vanno davanti a "target", nell'ordine di prima
        target = std::clamp(target, 0, b->size);
        std::vector<int> rest;
        for (int i = 0; i < b->size; ++i)
            if (!std::binary_search(sel.begin(), sel.end(), i)) rest.push_back(i);
        int before = 0;
        for (int i : sel) before += i < target;
        const int at = std::clamp(target - before, 0, int(rest.size()));
        std::vector<int> order(rest.begin(), rest.begin() + at);
        order.insert(order.end(), sel.begin(), sel.end());
        order.insert(order.end(), rest.begin() + at, rest.end());
        std::vector<int> all(std::size_t(b->size));
        for (int i = 0; i < b->size; ++i) all[std::size_t(i)] = i;
        if (order == all) return;
        lib().arrange(std::uint8_t(bank_), all, order);
        AppLog::event(AppLog::Level::Info, QStringLiteral("librarian"), QStringLiteral("slots.dragged"),
                      {{QStringLiteral("bank_code"), bank_}, {QStringLiteral("slot_count"), qint64(sel.size())}, {QStringLiteral("target"), target}});
        refresh();
        return;
    }
    // Copia in un'altra libreria aperta, nello stesso banco, dalla posizione "target"
    std::vector<lb::TotalLibrary::Clip> clips;
    for (int i : sel) clips.push_back(lib().clip(ref(i)));
    auto& dst = *docs_[std::size_t(toDoc)];
    const bool kids = pasteChildren_ != QLatin1String("never");
    if (target < 0) {
        // Trascinate sulla linguetta: il primo tratto di posizioni vuote abbastanza lungo, così nulla si sovrascrive
        const int n = int(sel.size());
        target = -1;
        for (int i = 0; i + n <= b->size && target < 0; ++i) {
            bool free = true;
            for (int k = 0; k < n && free; ++k) free = !dst.slot({std::uint8_t(bank_), i + k}).patch;
            if (free) target = i;
        }
        if (target < 0) {
            emit message(tr("“%1” has no room for %n patch(es) in this bank: open it and drop them on a position", "", n)
                             .arg(documents().value(toDoc).toMap().value("name").toString()));
            return;
        }
    }
    auto r = dst.paste_family(clips, {std::uint8_t(bank_), std::clamp(target, 0, b->size - 1)}, kids);
    AppLog::event(AppLog::Level::Info, QStringLiteral("librarian"), QStringLiteral("slots.dropped_to_library"),
                  {{QStringLiteral("bank_code"), bank_}, {QStringLiteral("slot_count"), r.pasted}, {QStringLiteral("children_added"), r.children_added}});
    emit libraryChanged();
    emit message(tr("Copied %n patch(es) into “%1”", "", r.pasted).arg(documents().value(toDoc).toMap().value("name").toString())
                 + (r.children_added ? tr(", with %n used voice(s)", "", r.children_added) : QString()));
}

// ---- Copia dello strumento ----

QString LibrarianController::mirrorPath() const {
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/strumento.all");
}

void LibrarianController::loadMirror() {
    const QString path = mirrorPath();
    if (!QFileInfo::exists(path)) return;
    try {
        mirror_ = lb::TotalLibrary::open(ct::from_utf8(path.toStdString()));
    } catch (const s90es::FormatError& e) {
        AppLog::event(AppLog::Level::Warning, QStringLiteral("librarian"), QStringLiteral("mirror.load_failed"),
                      {{QStringLiteral("error"), coreText(e.message())}});
        return;
    }
    for (const auto& b : lb::banks())
        for (int i = 0; i < b.size; ++i)
            if (const auto& p = mirror_.slot({b.code, i}).patch) publishName({b.code, i}, *p);
}

void LibrarianController::publishName(const lb::SlotRef& where, const s90es::Patch& patch) {
    auto* pr = midi_ ? midi_->presets() : nullptr;
    const auto* info = lb::bank_info(where.bank);
    if (!pr || !info) return;
    const int bank = pr->bankFor(info->msb, info->lsb);
    if (bank < 0) return;
    // Con la sigla della categoria, come i nomi dei preset («Ap:Natural S»): serve alla Category Search
    const auto& d = patch.data();
    const int main = patch.kind() == s90es::PatchKind::NormalVoice && d.size() > 12 ? d[12] : 0;
    const QString code = main > 0 && main < ct::category_count() ? q(ct::category_code(std::uint8_t(main))) : QString();
    pr->setName(bank, where.index, (code.isEmpty() ? QString() : code + QLatin1Char(':')) + q(patch.name()).trimmed());
}

void LibrarianController::noteInstrument(const lb::SlotRef& where, const s90es::Patch& p) {
    const auto* info = lb::bank_info(where.bank);
    if (!info || info->kind != p.kind() || info->kind == s90es::PatchKind::PlgVoice) return;
    const auto& cur = mirror_.slot(where).patch;
    if (cur && cur->data() == p.data()) return;
    lb::Slot s = mirror_.slot(where);
    s.patch = p;
    mirror_.set_many({{where, s}}, "instrument");
    publishName(where, p);
    QSettings().setValue(QStringLiteral("librarian/mirrorUpdated"), QDateTime::currentDateTime());
    ++mirrorRevision_;
    emit mirrorChanged();
    mirrorSave_.start();
}

QString LibrarianController::instrumentName(int code, int index) const {
    const auto* b = lb::bank_info(std::uint8_t(code));
    if (!b || index < 0 || index >= b->size) return {};
    const lb::SlotRef r{std::uint8_t(code), index};
    if (mirror_.slot(r).patch) return q(mirror_.name(r)).trimmed();
    return slotName(code, index);
}

QList<int> LibrarianController::instrumentSlotsNamed(int code, const QString& name) const {
    QList<int> l;
    if (const auto* b = lb::bank_info(std::uint8_t(code)))
        for (int i = 0; i < b->size; ++i)
            if (instrumentName(code, i).compare(name, Qt::CaseInsensitive) == 0) l << i;
    return l;
}

QVariantMap LibrarianController::mirrorInfo() const {
    int filled = 0, total = 0;
    for (const auto& b : lb::banks()) {
        if (b.kind == s90es::PatchKind::PlgVoice) continue;
        total += b.size;
        for (int i = 0; i < b.size; ++i) filled += mirror_.slot({b.code, i}).patch.has_value();
    }
    QSettings st;
    const auto complete = st.value(QStringLiteral("librarian/mirrorComplete")).toDateTime();
    const auto updated = st.value(QStringLiteral("librarian/mirrorUpdated")).toDateTime();
    const QLocale loc;
    return {{QStringLiteral("positions"), filled}, {QStringLiteral("total"), total},
            {QStringLiteral("complete"), complete.isValid() ? loc.toString(complete, QLocale::ShortFormat) : QString()},
            {QStringLiteral("updated"), updated.isValid() ? loc.toString(updated, QLocale::ShortFormat) : QString()}};
}

void LibrarianController::refreshMirror() {
    std::vector<lb::Transfer::Item> items;
    for (const auto& b : lb::banks()) {
        if (b.kind == s90es::PatchKind::PlgVoice) continue;
        for (int i = 0; i < b.size; ++i) items.push_back({{b.code, i}, std::nullopt});
    }
    if (transfer_) return;
    mirrorOnly_ = true;
    startTransfer(std::move(items), false, tr("Reading the instrument's memory"), QStringLiteral("mirror"));
}

void LibrarianController::fillFromMirror(lb::TotalLibrary& L) {
    std::vector<std::pair<lb::SlotRef, lb::Slot>> all;
    for (const auto& b : lb::banks())
        for (int i = 0; i < b.size; ++i)
            if (mirror_.slot({b.code, i}).patch) all.push_back({{b.code, i}, mirror_.slot({b.code, i})});
    if (!all.empty()) L.set_many(all, "instrument copy");
    L.mark_unmodified();   // è lo strumento com'era: niente da salvare finché non la cambi
    instrumentDoc_ = &L;
}

void LibrarianController::openMirrorCopy() {
    // La libreria vuota dell'avvio si riusa, invece di aprire una seconda scheda accanto
    bool reuse = docs_.size() == 1 && lib().path().empty() && !lib().modified();
    for (const auto& b : lb::banks())
        for (int i = 0; reuse && i < b.size; ++i)
            if (lib().slot({b.code, i}).patch) reuse = false;
    if (!reuse) newDocument();
    fillFromMirror(lib());
    refresh();
    emit message(tr("Copy of the instrument's memory opened (%n position(s)). To check it against the instrument: Check with the instrument.", "", mirrorInfo().value(QStringLiteral("positions")).toInt()));
}

void LibrarianController::putVoices(const std::vector<std::pair<lb::SlotRef, s90es::Patch>>& voices) {
    std::vector<std::pair<lb::SlotRef, lb::Slot>> v;
    for (const auto& [where, p] : voices) {
        lb::Slot s = lib().slot(where);
        s.patch = p;
        v.push_back({where, s});
    }
    if (v.empty()) return;
    lib().set_many(v, "user voices");   // un solo Annulla
    refresh();
}

QString LibrarianController::saveSafetyCopy() {
    if (mirrorInfo().value(QStringLiteral("positions")).toInt() == 0) return {};
    lb::TotalLibrary copy;   // non fillFromMirror: quella collega la libreria alla copia dello strumento
    std::vector<std::pair<lb::SlotRef, lb::Slot>> all;
    for (const auto& b : lb::banks())
        for (int i = 0; i < b.size; ++i)
            if (mirror_.slot({b.code, i}).patch) all.push_back({{b.code, i}, mirror_.slot({b.code, i})});
    copy.set_many(all, "safety copy");
    const QDateTime now = QDateTime::currentDateTime();
    QDir().mkpath(libraryFolder());
    const QString file = QDir(libraryFolder()).filePath(
        tr("S90 ES copy %1").arg(now.toString(QStringLiteral("yyyy-MM-dd HH-mm"))) + QStringLiteral(".s90es"));
    try {
        copy.save(file.toStdWString());
    } catch (const std::exception& e) {
        AppLog::event(AppLog::Level::Error, QStringLiteral("librarian"), QStringLiteral("safety_copy.failed"),
                      {{QStringLiteral("file"), file}, {QStringLiteral("error"), QString::fromUtf8(e.what())}});
        return {};
    }
    QSettings st;
    st.setValue(QStringLiteral("backup/file"), file);
    st.setValue(QStringLiteral("backup/date"), now);
    AppLog::event(AppLog::Level::Info, QStringLiteral("librarian"), QStringLiteral("safety_copy.saved"),
                  {{QStringLiteral("file"), file}, {QStringLiteral("positions"), int(all.size())}});
    emit message(tr("Safety copy of the instrument saved: %1").arg(QFileInfo(file).fileName()));
    emit mirrorChanged();
    return file;
}

QVariantMap LibrarianController::safetyCopyInfo() const {
    QSettings st;
    const QString file = st.value(QStringLiteral("backup/file")).toString();
    if (file.isEmpty() || !QFileInfo::exists(file)) return {};
    return {{QStringLiteral("file"), QFileInfo(file).fileName()}, {QStringLiteral("path"), file},
            {QStringLiteral("date"), QLocale().toString(st.value(QStringLiteral("backup/date")).toDateTime(), QLocale::ShortFormat)}};
}

void LibrarianController::verifyInstrumentCopy() {
    if (transfer_ || !instrumentCopy()) return;
    verifying_ = true;
    refreshMirror();
    if (!transfer_) verifying_ = false;
}

QString LibrarianController::instrumentLabel(int code, int index) const {
    const QString n = instrumentName(code, index);
    if (n.isEmpty() || code != 0x40) return n;
    const lb::SlotRef r{std::uint8_t(code), index};
    const auto p = mirror_.slot(r).patch ? mirror_.slot(r).patch : lib().slot(r).patch;
    const auto* cat = s90es::params::find("30000C");
    if (!p || !cat) return n;
    const int main = s90es::params::get(*p, *cat, 0);
    if (main <= 0 || main >= ct::category_count()) return n;
    return q(ct::category_code(std::uint8_t(main))) + QLatin1Char(':') + n;
}

QString LibrarianController::masterRecallText(int index) const {
    const lb::SlotRef r{0x7F, index};
    const auto p = mirror_.slot(r).patch ? mirror_.slot(r).patch : lib().slot(r).patch;
    const auto* mode = s90es::params::find("33000D");
    const auto* msb = s90es::params::find("33000E");
    const auto* lsb = s90es::params::find("33000F");
    const auto* prog = s90es::params::find("330010");
    if (!p || !mode || !msb || !lsb || !prog) return {};
    const int m = s90es::params::get(*p, *mode, 0), n = s90es::params::get(*p, *prog, 0);
    const auto pos = [n](int digits) {
        return QStringLiteral("%1(%2%3)").arg(n + 1, digits, 10, QLatin1Char('0')).arg(QLatin1Char("ABCDEFGH"[(n / 16) % 8])).arg(n % 16 + 1, 2, 10, QLatin1Char('0'));
    };
    if (m == 1) return QStringLiteral("Performance:USER:") + pos(3);
    if (m == 3) return QStringLiteral("Multi:USER:") + pos(2);
    auto* pr = midi_ ? midi_->presets() : nullptr;
    const int bank = pr ? pr->bankFor(s90es::params::get(*p, *msb, 0), s90es::params::get(*p, *lsb, 0)) : -1;
    return QStringLiteral("Voice:") + (bank >= 0 ? pr->banks().value(bank) : QStringLiteral("?")) + QLatin1Char(':') + pos(3);
}
