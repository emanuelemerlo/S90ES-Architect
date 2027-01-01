#include "catalog_controller.hpp"

#include "category_names.hpp"
#include "core_text.hpp"
#include "midi_controller.hpp"
#include "audition.hpp"
#include "s90es/params.hpp"

#include "app_log.hpp"

#include <QDate>
#include <QElapsedTimer>
#include <QThread>
#include <QLocale>
#include <QDateTime>
#include <QDesktopServices>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QDir>
#include <QFileInfo>
#include <QSettings>
#include <QMetaObject>
#include <QStandardPaths>
#include <QUrl>

#include <algorithm>
#include <array>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <set>
#include <unordered_set>

namespace cat = s90es::catalog;

namespace {
// Tempi delle fasi nel log (1/1/2027), per capire dove va il tempo di un'importazione
void addTimes(QJsonObject& o, const cat::PhaseTimes& t) {
    QJsonObject m{{QStringLiteral("list"), t.list},         {QStringLiteral("read"), t.read},
                  {QStringLiteral("hash"), t.hash},         {QStringLiteral("analyze"), t.analyze},
                  {QStringLiteral("copy"), t.copy},         {QStringLiteral("index"), t.index},
                  {QStringLiteral("packages"), t.packages}, {QStringLiteral("versions"), t.versions},
                  {QStringLiteral("save"), t.save}};
    o.insert(QStringLiteral("phase_ms"), m);
}
}  // namespace

namespace {

QString q(const std::string& s) { return QString::fromUtf8(s.data(), qsizetype(s.size())); }

QString roleName(cat::Role r) {
    switch (r) {
        case cat::Role::Sounds: return QStringLiteral("sounds");
        case cat::Role::Document: return QStringLiteral("document");
        case cat::Role::Midi: return QStringLiteral("midi");
        case cat::Role::Audio: return QStringLiteral("audio");
        case cat::Role::Other: return QStringLiteral("other");
    }
    return {};
}

QString compatName(s90es::Compatibility c) {
    switch (c) {
        case s90es::Compatibility::NativeS90ES: return QStringLiteral("native");
        case s90es::Compatibility::Adaptable: return QStringLiteral("adaptable");
        case s90es::Compatibility::NotCompatible: return QStringLiteral("notCompatible");
        case s90es::Compatibility::Unknown: return QStringLiteral("unknown");
    }
    return {};
}

}  // namespace

// ---- Modello dei suoni ----

QHash<int, QByteArray> SoundsModel::roleNames() const {
    return {{NameRole, "name"}, {CategoryRole, "category"}, {CodeRole, "code"}, {PackageRole, "packageName"},
            {WhereRole, "where"}, {CopiesRole, "copies"}, {FavoriteRole, "favorite"}, {RatingRole, "rating"},
            {CommentRole, "comment"}, {NativeRole, "isNative"}, {ConvertedRole, "converted"}, {KeyRole, "key"},
            {FileRole, "fileName"}, {DepthRole, "depth"}, {VersionsRole, "versions"}, {ExpandedRole, "expanded"},
            {DiffRole, "diff"}, {CategoryLongRole, "categoryLong"}, {TotalCopiesRole, "totalCopies"}};
}

void SoundsModel::reset(const cat::Catalog* c, std::vector<Row> rows) {
    beginResetModel();
    cat_ = c;
    rows_ = std::move(rows);
    endResetModel();
    emit countChanged();
}

void SoundsModel::refreshRow(int row) {
    if (row >= 0 && row < rowCount()) emit dataChanged(index(row), index(row));
}

void SoundsModel::refreshAll() {
    if (rowCount()) emit dataChanged(index(0), index(rowCount() - 1));
}

QVariant SoundsModel::data(const QModelIndex& index, int role) const {
    if (!cat_ || !index.isValid() || index.row() >= rowCount()) return {};
    const auto& r = rows_[std::size_t(index.row())];
    const auto& s = cat_->sounds()[std::size_t(r.sound)];
    const auto* f = cat_->file(s.file);
    switch (role) {
        case NameRole: return q(s.name);
        case CategoryRole: return q(cat::category_name(s.main, s.sub));
        case CategoryLongRole: return CategoryNames::longName(s.main < cat::category_count() ? s.main : 0);
        case CodeRole: return q(cat::category_code(s.main));
        case PackageRole: {
            const auto* p = f ? cat_->package(f->package) : nullptr;
            return p ? q(p->name) : QString();
        }
        case WhereRole: return q(s.where);
        case CopiesRole: return cat_->copies(s.key);
        case FavoriteRole: return cat_->meta(s.key).favorite;
        case RatingRole: return cat_->meta(s.key).rating;
        case CommentRole: return q(cat_->meta(s.key).comment);
        case NativeRole: return f && f->compat == s90es::Compatibility::NativeS90ES;
        case ConvertedRole: return s.converted;
        case KeyRole: return q(s.key);
        case FileRole: return f ? q(cat::utf8(cat::from_utf8(f->archived).filename())) : QString();
        case DepthRole: return r.depth;
        case VersionsRole: return r.versions;
        case ExpandedRole: return r.expanded;
        case DiffRole: return r.diff;
        case TotalCopiesRole: return r.totalCopies;
    }
    return {};
}

// ---- Controller ----

// Predefinita (APP-08): nei Documenti dell'utente, visibile e solo sua
QString CatalogController::defaultArchivePath() {
    QString docs = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    if (docs.isEmpty()) docs = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    return QDir::cleanPath(docs + QStringLiteral("/S90ES Architect/Catalogo suoni"));
}

// Condivisa con gli altri utenti del computer: la cartella pubblica tipica del sistema.
// Vuota dove non ha senso (tablet e telefoni).
QString CatalogController::sharedArchivePath() {
#if defined(Q_OS_WIN)
    QString pub = qEnvironmentVariable("PUBLIC");
    if (pub.isEmpty()) pub = QStringLiteral("C:/Users/Public");
    return QDir::cleanPath(pub + QStringLiteral("/Documents/S90ES Architect/Catalogo suoni"));
#elif defined(Q_OS_MACOS)
    return QStringLiteral("/Users/Shared/S90ES Architect/Catalogo suoni");
#elif defined(Q_OS_ANDROID) || defined(Q_OS_IOS)
    return {};
#else
    // Linux e altri Unix: non c'è una cartella pubblica standard; /srv è per i dati serviti a tutti.
    // Va creata dall'amministratore con i permessi di scrittura per gli utenti dello strumento.
    return QStringLiteral("/srv/s90es-architect/catalogo-suoni");
#endif
}

// Cartella usata fino alla 0.14.1, nascosta nei dati dell'applicazione
static QString legacyArchivePath() {
    return QDir::cleanPath(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/Catalogo suoni"));
}

QString CatalogController::archiveScope() const {
    const QString cur = archivePath();
    if (cur == defaultArchivePath()) return QStringLiteral("user");
    if (!sharedArchivePath().isEmpty() && cur == sharedArchivePath()) return QStringLiteral("shared");
    return QStringLiteral("custom");
}

struct FolderMoveResult {
    QString error;
    bool destinationReady = false;
    bool sourceRemoved = false;
};

// Sposta un catalogo; la copia di ripiego è cancellabile e conserva l'originale fino alla fine.
static FolderMoveResult moveCatalogFolder(const QString& fromDir, const QString& toDir,
                                          const std::function<bool()>& cancelled = {}) {
    namespace fs = std::filesystem;
    const fs::path from = cat::from_utf8(fromDir.toStdString()), to = cat::from_utf8(toDir.toStdString());
    const auto isCancelled = [&] { return cancelled && cancelled(); };
    if (isCancelled()) return {QStringLiteral("cancelled")};
    std::error_code ec;
    fs::create_directories(to.parent_path(), ec);
    if (ec) return {QString::fromStdString(ec.message())};
    const bool targetExists = fs::exists(to, ec);
    if (ec) return {QString::fromStdString(ec.message())};
    if (targetExists) {
        const bool targetEmpty = fs::is_empty(to, ec);
        if (ec) return {QString::fromStdString(ec.message())};
        if (!targetEmpty) return {QStringLiteral("destination is not empty")};
        fs::remove(to, ec);
        if (ec) return {QString::fromStdString(ec.message())};
    }
    fs::rename(from, to, ec);
    if (!ec) return {{}, true, true};

    ec.clear();
    std::vector<fs::path> entries;
    for (fs::recursive_directory_iterator it(from, ec), end; !ec && it != end; it.increment(ec)) entries.push_back(it->path());
    if (ec) return {QString::fromStdString(ec.message())};

    fs::create_directories(to, ec);
    if (ec) return {QString::fromStdString(ec.message())};
    auto cleanup = [&] {
        std::error_code ignored;
        fs::remove_all(to, ignored);
    };
    auto fail = [&](const QString& error) {
        cleanup();
        return FolderMoveResult{error};
    };
    std::array<char, 64 * 1024> buffer{};
    for (const auto& source : entries) {
        if (isCancelled()) return fail(QStringLiteral("cancelled"));
        const fs::path destination = to / source.lexically_relative(from);
        const auto status = fs::symlink_status(source, ec);
        if (ec) return fail(QString::fromStdString(ec.message()));
        if (fs::is_directory(status)) {
            fs::create_directories(destination, ec);
            if (ec) return fail(QString::fromStdString(ec.message()));
        } else if (fs::is_symlink(status)) {
            fs::create_directories(destination.parent_path(), ec);
            if (!ec) fs::copy_symlink(source, destination, ec);
            if (ec) return fail(QString::fromStdString(ec.message()));
        } else if (fs::is_regular_file(status)) {
            fs::create_directories(destination.parent_path(), ec);
            if (ec) return fail(QString::fromStdString(ec.message()));
            QString copyError;
            {
                std::ifstream input(source, std::ios::binary);
                std::ofstream output(destination, std::ios::binary | std::ios::trunc);
                if (!input || !output) {
                    copyError = QStringLiteral("cannot open a catalogue file");
                } else {
                    while (input) {
                        if (isCancelled()) {
                            copyError = QStringLiteral("cancelled");
                            break;
                        }
                        input.read(buffer.data(), std::streamsize(buffer.size()));
                        const auto count = input.gcount();
                        if (count > 0) output.write(buffer.data(), count);
                        if (!output) {
                            copyError = QStringLiteral("cannot write a catalogue file");
                            break;
                        }
                    }
                    if (copyError.isEmpty() && !input.eof()) copyError = QStringLiteral("cannot read a catalogue file");
                    if (copyError.isEmpty()) {
                        output.close();
                        if (!output) copyError = QStringLiteral("cannot finish writing a catalogue file");
                    }
                }
            }
            if (!copyError.isEmpty()) return fail(copyError);
        } else {
            return fail(QStringLiteral("unsupported file in catalogue folder"));
        }
    }
    if (isCancelled()) return fail(QStringLiteral("cancelled"));
    fs::remove_all(from, ec);
    if (ec) return {QString::fromStdString(ec.message()), true, false};
    return {{}, true, true};
}
bool CatalogController::archiveIsDefault() const {
    return QDir::cleanPath(archivePath()) == defaultArchivePath();
}

// Apre il catalogo nella cartella (creandola se serve); false se l'indice non si legge
bool CatalogController::openArchive(const QString& dir) {
    QDir().mkpath(dir);
    try {
        cat_ = cat::Catalog::open(cat::from_utf8(QDir::cleanPath(dir).toStdString()));
        afterOpen(dir);
        return true;
    } catch (const s90es::FormatError& e) {
        lastResult_ = coreText(e.message());
        emit resultChanged();
        return false;
    }
}

void CatalogController::afterOpen(const QString& dir) {
    if (cat_.needs_rekey()) QMetaObject::invokeMethod(this, [this] { rekey(); }, Qt::QueuedConnection);
    purgeTrash();
    // ARC-80: a ogni apertura, in sottofondo (solo esistenza e dimensione dei file)
    QMetaObject::invokeMethod(this, [this] { checkIntegrity(); }, Qt::QueuedConnection);
    if (cat_.recovered()) {
        lastResult_ = tr("The catalogue index was missing and has been restored from its backup copy.");
        AppLog::event(AppLog::Level::Warning, QStringLiteral("catalog"), QStringLiteral("index.recovered_from_backup"),
                      {{QStringLiteral("folder"), dir}});
    }
}

// Avvio (18/12/2026): con decine di migliaia di suoni la lettura dell'indice richiede qualche secondo.
// Si fa in un altro thread; finché dura il catalogo è vuoto e occupato (loading), e l'intestazione
// mostra la tastierina dell'attività. Le cartelle si provano nello stesso ordine di prima.
void CatalogController::loadAtStart(const QString& dir, const QString& def, bool chosen) {
    struct Loaded {
        std::optional<cat::Catalog> cat;
        QString dir, message;
    };
    auto out = std::make_shared<Loaded>();
    loading_ = true;
    loadingRoot_ = dir;
    setBusy(true);
    QElapsedTimer t;
    t.start();
    worker_ = QThread::create([out, dir, def, chosen] {
        auto attempt = [&](const QString& d) {
            QDir().mkpath(d);
            try {
                out->cat = cat::Catalog::open(cat::from_utf8(QDir::cleanPath(d).toStdString()));
                out->dir = d;
                return true;
            } catch (const s90es::FormatError& e) {
                out->message = coreText(e.message());
                return false;
            } catch (const std::exception&) {
                return false;
            }
        };
        if (attempt(dir)) return;
        if (chosen && attempt(def)) {
            out->message = tr("The catalogue in %1 cannot be read: the default folder is in use.").arg(dir);
            return;
        }
        attempt(dir + QStringLiteral("/nuovo"));
    });
    worker_->setParent(this);
    connect(worker_, &QThread::finished, this, [this, out, t] {
        const qint64 readMs = t.elapsed();
        worker_->deleteLater();
        worker_ = nullptr;
        if (out->cat) cat_ = std::move(*out->cat);
        if (!out->message.isEmpty()) lastResult_ = out->message;
        loading_ = false;
        loadingRoot_.clear();
        if (out->cat) afterOpen(out->dir);
        loadCollections();
        setBusy(false);
        rebuild();
        emit loadingChanged();
        if (!lastResult_.isEmpty()) emit resultChanged();
        AppLog::event(AppLog::Level::Info, QStringLiteral("catalog"), QStringLiteral("loaded"),
                      {{QStringLiteral("ms"), qint64(t.elapsed())}, {QStringLiteral("read_ms"), readMs},
                       {QStringLiteral("sounds"), qint64(cat_.sounds().size())}});
    });
    emit loadingChanged();
    worker_->start();
}

// Tempo dell'arpeggio di una voce o di un drum kit se il suo ARPEGGIO è acceso, altrimenti 0
static int arpTempoOf(const s90es::Patch& v) {
    const bool drum = v.kind() == s90es::PatchKind::DrumKit;
    if (!drum && v.kind() != s90es::PatchKind::NormalVoice) return 0;
    const auto* sw = s90es::params::find(drum ? "467016" : "407016");
    const auto* te = s90es::params::find(drum ? "467028" : "407028");
    if (!sw || !te || s90es::params::get(v, *sw, 0) == 0) return 0;
    return std::clamp(s90es::params::get(v, *te, 0), 1, 300);
}

CatalogController::CatalogController(MidiController* midi, QObject* parent) : QObject(parent), midi_(midi) {
    phrase_ = new Audition(midi_, this);
    QSettings st;
    QString chosen = st.value(QStringLiteral("catalog/folder")).toString();
    const QString def = defaultArchivePath();
    // Dalla 0.14.2 la predefinita è nei Documenti: il catalogo della vecchia cartella nascosta si sposta lì
    if (chosen.isEmpty() && !QFileInfo::exists(def + QStringLiteral("/catalog.idx")) &&
        QFileInfo::exists(legacyArchivePath() + QStringLiteral("/catalog.idx"))) {
        const auto moved = moveCatalogFolder(legacyArchivePath(), def);
        if (moved.destinationReady) {
            lastResult_ = moved.sourceRemoved ? tr("The sound catalogue has been moved to %1.").arg(def)
                                              : tr("The sound catalogue was copied to %1, but the old folder could not be removed (%2).")
                                                    .arg(def, moved.error);
        } else {
            lastResult_ = tr("The sound catalogue could not be moved to %1 (%2): it stays in %3.")
                              .arg(def, moved.error, legacyArchivePath());
            chosen = legacyArchivePath();
            st.setValue(QStringLiteral("catalog/folder"), chosen);
        }
    }
    const QString dir = chosen.isEmpty() ? def : chosen;
    loadAtStart(dir, def, !chosen.isEmpty());
    auditionTimer_.setSingleShot(true);
    auditionTimer_.setInterval(150);
    previewStyle_ = QSettings().value(QStringLiteral("catalog/previewStyle"), QStringLiteral("send")).toString();
    // Un altro Multi sullo strumento: le prove fatte non valgono più
    connect(midi_, &MidiController::currentPatchRead, this, [this] {
        if (!partOriginal_) return;
        const auto& cur = midi_->currentPatch();
        if (cur && cur->kind() == s90es::PatchKind::Multi && cur->data() == partOriginal_->data()) return;
        partOriginal_.reset();
        partTried_.clear();
        emit partChanged();
    });
    // Tieni questo suono: scritto in memoria, la parte lo usa
    connect(midi_, &MidiController::transferFinished, this, [this](const QString& what, const QString& err) {
        if (!pendingKeep_ || what != pendingKeep_->label) return;
        const auto k = *pendingKeep_;
        pendingKeep_.reset();
        if (!err.isEmpty()) return;
        const std::uint8_t three[3] = {63, std::uint8_t(k.userBank ? 9 : 8), std::uint8_t(k.number)};
        for (int b = 0; b < 3; ++b)
            midi_->service().parameter_change({0x37, std::uint8_t(k.part - 1), std::uint8_t(b)}, s90es::ByteView(&three[b], 1));
        AppLog::event(AppLog::Level::Info, QStringLiteral("catalog"), QStringLiteral("part.keep"),
                      {{QStringLiteral("part"), k.part}, {QStringLiteral("where"), k.label}});
        partTried_.clear();
        partOriginal_.reset();
        emit partChanged();
        emit message(tr("“%1” is now in USER%2:%3 and part %4 uses it. To keep it in the Multi, store the Multi (or save the song's setup).")
                         .arg(k.name).arg(k.userBank + 1).arg(k.number + 1, 3, 10, QLatin1Char('0')).arg(k.part));
    });
    if (previewStyle_ == QLatin1String("all")) previewStyle_ = QStringLiteral("category");  // tolta il 18/12/2026
    // Scelta di un suono: con l'anteprima accesa il suono va allo strumento e, se è una frase, suona
    connect(&auditionTimer_, &QTimer::timeout, this, [this] {
        if (previewStyle_ == QLatin1String("off")) return;
        audition(pendingAudition_, previewStyle_ != QLatin1String("send"));
    });
    rebuild();
}

CatalogController::~CatalogController() {
    cancel_ = true;
    if (worker_) {
        worker_->wait();
        delete worker_;
        worker_ = nullptr;
    }
}

QString CatalogController::archivePath() const {
    if (loading_) return QDir::cleanPath(loadingRoot_);
    return QDir::cleanPath(q(cat::utf8(cat_.root())));
}

static QString localPath(const QUrl& u) { return QDir::cleanPath(u.isLocalFile() ? u.toLocalFile() : u.toString()); }

QString CatalogController::pathOf(const QUrl& folder) const { return localPath(folder); }

QString CatalogController::folderState(const QString& folder) const {
    const QString target = QDir::cleanPath(folder), cur = archivePath();
    if (target.isEmpty()) return QStringLiteral("readonly");
    if (target == cur) return QStringLiteral("same");
    if (target.startsWith(cur + QLatin1Char('/')) || cur.startsWith(target + QLatin1Char('/'))) return QStringLiteral("nested");
    QDir d(target);
    if (d.exists(QStringLiteral("catalog.idx"))) return QStringLiteral("catalog");
    if (d.exists() && !d.entryList(QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden).isEmpty()) return QStringLiteral("other");
    // Si può scrivere? Si prova a creare la cartella (resta: è dove andrà il catalogo)
    if (!QDir().mkpath(target) || !QFileInfo(target).isWritable()) return QStringLiteral("readonly");
    return QStringLiteral("empty");
}

void CatalogController::changeArchive(const QString& folder, bool move) {
    if (busy_) return;
    const QString target = QDir::cleanPath(folder), old = archivePath();
    const QString state = folderState(folder);
    if (state == QLatin1String("same") || state == QLatin1String("nested") || state == QLatin1String("readonly")) return;
    if (move && state != QLatin1String("empty")) return;  // si sposta solo in una cartella vuota
    auto finish = [this, target, old](bool ok, const QString& error) {
        if (ok && openArchive(target)) {
            const bool isDefault = QDir::cleanPath(target) == defaultArchivePath();
            QSettings st;
            if (isDefault) st.remove(QStringLiteral("catalog/folder"));
            else st.setValue(QStringLiteral("catalog/folder"), QDir::cleanPath(target));
            lastResult_ = error.isEmpty() ? tr("The catalogue is now in %1.").arg(target) : error;
        } else {
            openArchive(old);
            lastResult_ = error.isEmpty() ? tr("The catalogue in %1 cannot be read: nothing changed.").arg(target) : error;
        }
        package_ = 0;
        loadCollections();
        emit resultChanged();
        emit message(lastResult_);
        rebuild();
    };
    if (!move) {
        finish(true, {});
        return;
    }
    // Copia in un altro thread; la vecchia cartella si svuota solo se la copia è completa
    setProgress(0, tr("Moving the catalogue to %1…").arg(target));
    runInThread([this, target, old, finish] {
        const auto moved = moveCatalogFolder(old, target, [this] { return cancel_.load(); });
        const QString error = moved.sourceRemoved ? QString()
                            : moved.destinationReady ? tr("The catalogue was copied to %1, but the old folder could not be removed (%2).")
                                                         .arg(target, moved.error)
                            : moved.error == QLatin1String("cancelled") ? tr("Moving the catalogue was cancelled; the original remains in %1.").arg(old)
                                                                         : tr("Copy failed (%1): the catalogue stays in %2.").arg(moved.error, old);
        QMetaObject::invokeMethod(this, [finish, moved, error] { finish(moved.destinationReady, error); });
    });
}

// Impronte della regola precedente: si ricalcolano rileggendo i file (pochi secondi)
void CatalogController::rekey() {
    if (!cat_.needs_rekey() || worker_) return;
    importing_ = true;
    setProgress(0, tr("Updating the sound fingerprints…"));
    auto working = cat_;
    const auto trace = AppLog::begin(QStringLiteral("catalog"), QStringLiteral("rekey"));
    runInThread([this, working = std::move(working), trace]() mutable {
        bool succeeded = false;
        bool cancelled = false;
        std::size_t skipped = 0;
        try {
            auto progress = [this](std::size_t done, std::size_t total, const std::string&) {
                QMetaObject::invokeMethod(this, [this, done, total] {
                    setProgress(total ? double(done) / double(total) : 0,
                                tr("Updating the sound fingerprints… %1 of %2 files").arg(done).arg(total));
                });
                return !cancel_.load();
            };
            skipped = working.rekey(progress);
            cancelled = cancel_.load() && working.needs_rekey();
            succeeded = !working.needs_rekey() && !cancelled;
        } catch (const std::exception&) {
            succeeded = false;
        } catch (...) {
            succeeded = false;
        }
        QMetaObject::invokeMethod(this, [this, working = std::move(working), trace, succeeded, cancelled, skipped]() mutable {
            if (succeeded) cat_ = std::move(working);
            importing_ = false;
            if (succeeded) {
                lastResult_ = tr("Sound fingerprints updated: copies of the same sound are now recognised even when they differ only in bytes that do not change the sound.");
                if (skipped) lastResult_ += QLatin1Char(' ') + tr("%n archive file(s) could not be read: their sounds keep the old fingerprint.", nullptr, int(skipped));
            } else {
                lastResult_ = cancelled ? tr("Updating sound fingerprints was cancelled.") : tr("Updating sound fingerprints failed.");
            }
            AppLog::end(trace, QStringLiteral("catalog"), QStringLiteral("rekey"), succeeded,
                        succeeded ? QString() : (cancelled ? QStringLiteral("cancelled") : QStringLiteral("catalog.rekey_failed")),
                        {{QStringLiteral("skipped_files"), qint64(skipped)}});
            emit resultChanged();
            emit message(lastResult_);
        });
    });
}

void CatalogController::useDefaultArchive(bool move) { changeArchive(defaultArchivePath(), move); }

void CatalogController::openArchiveFolder() const { QDesktopServices::openUrl(QUrl::fromLocalFile(archivePath())); }

// Librerie e totali si calcolano una volta per ricostruzione (18/12/2026): il QML rilegge la
// proprietà a ogni accesso a un elemento, e con 200 mila suoni ogni lettura costava decine di ms.
void CatalogController::refreshTotals() {
    packagesCache_ = computePackages();
    // Le versioni sostituite non contano (ARC-81)
    std::set<int> old, hidden;
    for (const auto& p : cat_.packages())
        if (!p.current()) old.insert(p.id);
    if (!old.empty())
        for (const auto& f : cat_.files())
            if (old.count(f.package)) hidden.insert(f.id);
    total_ = 0;
    std::unordered_set<std::string> k;
    k.reserve(cat_.sounds().size());
    for (const auto& s : cat_.sounds())
        if (!s.empty && !hidden.count(s.file)) {
            ++total_;
            k.insert(s.key);
        }
    distinct_ = int(k.size());
}

QVariantList CatalogController::packages() const { return importing_ ? QVariantList{} : packagesCache_; }

QVariantList CatalogController::computePackages() const {
    if (importing_) return {};
    std::map<int, int> sounds, docs;
    std::map<int, int> per_file_pkg;
    for (const auto& f : cat_.files()) {
        per_file_pkg[f.id] = f.package;
        if (f.role == cat::Role::Document) ++docs[f.package];
    }
    for (const auto& s : cat_.sounds())
        if (!s.empty) ++sounds[per_file_pkg[s.file]];
    QVariantList l;
    std::map<int, int> series;  // serie -> versioni
    for (const auto& p : cat_.packages()) ++series[p.line_id()];
    for (const auto& p : cat_.packages()) {
        const auto* from = p.derived ? cat_.package(p.derived) : nullptr;
        l << QVariantMap{{"id", p.id}, {"name", q(p.name)}, {"sounds", sounds[p.id]}, {"documents", docs[p.id]},
                         {"added", q(p.added)}, {"source", q(p.source)}, {"current", p.current()},
                         {"versions", series[p.line_id()]}, {"variantOf", from ? q(from->name) : QString()},
                         {"addedText", dateText(q(p.added))}};
    }
    return l;
}

static QString categoryLongName(int main) { return CategoryNames::longName(main); }

QVariantList CatalogController::categories() const {
    QVariantList l;
    // Prima le 16 categorie nell'ordine dello strumento, poi "senza categoria"
    for (int k = 1; k <= cat::category_count(); ++k) {
        const int i = k % cat::category_count();
        QStringList subs;
        // Sottocategorie filtrabili (bug 10a). I suoni senza sottocategoria («--») si vedono sempre con la
        // loro categoria: niente casella per loro (test UX del 10/12)
        QVariantList subList;
        for (std::uint8_t sb = 1; sb <= 3 && i; ++sb) {
            const QString nm = q(cat::category_name(std::uint8_t(i), sb)).section(QLatin1Char(':'), 1);
            subs << nm;
            const int k2 = i * 4 + sb;
            subList << QVariantMap{{"sub", sb}, {"name", nm},
                                   {"count", subCounts_.count(k2) ? subCounts_.at(k2) : 0},
                                   {"shown", !hiddenSubs_.count(k2)}};
        }
        l << QVariantMap{{"main", i}, {"code", q(cat::category_code(std::uint8_t(i)))}, {"name", categoryLongName(i)},
                         {"subs", subs.join(QStringLiteral(", "))}, {"subList", subList},
                         {"count", i < int(categoryCounts_.size()) ? categoryCounts_[std::size_t(i)] : 0},
                         {"shown", !hidden_.count(i)}};
    }
    return l;
}

void CatalogController::changed() {
    emit filterChanged();
    rebuild();
}

int CatalogController::activeFilters() const {
    return int(!search_.trimmed().isEmpty()) + int(!hidden_.empty() || !hiddenSubs_.empty()) + int(package_ != 0) + int(favorites_) + int(origin_ != 0) +
           int(minRating_ > 0) + int(withComment_) + int(collection_ >= 0);
}

void CatalogController::setOrigin(int o) {
    if (o == origin_) return;
    origin_ = o;
    changed();
}
void CatalogController::setMinRating(int r) {
    r = std::clamp(r, 0, 5);
    if (r == minRating_) return;
    minRating_ = r;
    changed();
}
void CatalogController::setWithComment(bool on) {
    if (on == withComment_) return;
    withComment_ = on;
    changed();
}
void CatalogController::setCategoryShown(int main, bool shown) {
    if (shown ? hidden_.erase(main) == 0 : !hidden_.insert(main).second) return;
    changed();
}
void CatalogController::setSubShown(int main, int sub, bool shown) {
    const int k = main * 4 + sub;
    if (shown ? hiddenSubs_.erase(k) == 0 : !hiddenSubs_.insert(k).second) return;
    if (shown) hidden_.erase(main);  // mostrare una sottocategoria mostra anche la sua categoria
    changed();
}

void CatalogController::showAllCategories() {
    if (hidden_.empty() && hiddenSubs_.empty()) return;
    hidden_.clear();
    hiddenSubs_.clear();
    changed();
}
void CatalogController::hideAllCategories() {
    for (int i = 0; i < cat::category_count(); ++i) hidden_.insert(i);
    hiddenSubs_.clear();
    changed();
}
void CatalogController::showOnlyCategory(int main) {
    hidden_.clear();
    hiddenSubs_.clear();
    for (int i = 0; i < cat::category_count(); ++i)
        if (i != main) hidden_.insert(i);
    changed();
}
void CatalogController::resetFilter(const QString& kind) {
    if (kind == QLatin1String("search")) search_.clear();
    else if (kind == QLatin1String("categories")) { hidden_.clear(); hiddenSubs_.clear(); }
    else if (kind == QLatin1String("library")) package_ = 0;
    else if (kind == QLatin1String("favorites")) favorites_ = false;
    else if (kind == QLatin1String("origin")) origin_ = 0;
    else if (kind == QLatin1String("rating")) minRating_ = 0;
    else if (kind == QLatin1String("comment")) withComment_ = false;
    else if (kind == QLatin1String("collection")) collection_ = -1;
    else return;
    changed();
}
void CatalogController::resetFilters() {
    search_.clear();
    hidden_.clear();
    hiddenSubs_.clear();
    package_ = 0;
    favorites_ = false;
    origin_ = 0;
    minRating_ = 0;
    withComment_ = false;
    collection_ = -1;
    changed();
}
void CatalogController::sortBy(const QString& key) {
    if (key != sortKey_) {
        sortKey_ = key;
        sortDesc_ = false;
    } else if (!sortDesc_) {
        sortDesc_ = true;
    } else {
        sortKey_.clear();
        sortDesc_ = false;
    }
    changed();
}

int CatalogController::totalSounds() const { return total_; }

int CatalogController::distinctSounds() const { return distinct_; }

void CatalogController::setSearch(const QString& s) {
    if (s == search_) return;
    search_ = s;
    emit filterChanged();
    rebuild();
}
void CatalogController::setPackageFilter(int p) {
    if (p == package_) return;
    package_ = p;
    emit filterChanged();
    rebuild();
}
void CatalogController::setFavoritesOnly(bool on) {
    if (on == favorites_) return;
    favorites_ = on;
    emit filterChanged();
    rebuild();
}
void CatalogController::setGroupCopies(bool on) {
    if (on == group_) return;
    group_ = on;
    emit filterChanged();
    rebuild();
}

void CatalogController::rebuild() {
    if (importing_) return;  // durante l'importazione l'indice cambia: si ricostruisce alla fine
    refreshTotals();
    const auto& sounds = cat_.sounds();
    std::map<int, const cat::FileRec*> files;
    for (const auto& f : cat_.files()) files[f.id] = &f;
    std::set<int> oldPackages, hiddenFiles;
    for (const auto& p : cat_.packages())
        if (!p.current()) oldPackages.insert(p.id);
    if (!oldPackages.empty())
        for (const auto& f : cat_.files())
            if (oldPackages.count(f.package)) hiddenFiles.insert(f.id);
    const QString needle = search_.trimmed().toCaseFolded();
    std::vector<int> rows;
    std::map<std::string, int> best;  // impronta -> riga scelta (preferenza alla copia nativa)
    std::vector<int> counts(std::size_t(cat::category_count()), 0);
    std::map<int, int> subCounts;
    std::set<std::string> counted;    // con "una riga per suono" si conta un suono una volta
    // Raccolta mostrata: solo i suoni che contiene, nel suo ordine, una riga per elemento
    std::map<int, int> inColl;        // suono -> posizione nella raccolta
    const bool coll = collection_ >= 0 && collection_ < int(colls_.size());
    if (coll) {
        const auto& items = colls_[std::size_t(collection_)].items;
        for (std::size_t k = 0; k < items.size(); ++k) {
            const int si = resolve(items[k]);
            if (si >= 0) inColl.emplace(si, int(k));
        }
    }
    const bool group = group_ && !coll;
    for (std::size_t i = 0; i < sounds.size(); ++i) {
        const auto& s = sounds[i];
        if (s.empty) continue;
        const auto* f = files[s.file];
        if (!f) continue;
        if (package_ && f->package != package_) continue;
        if (!package_ && hiddenFiles.count(s.file)) continue;  // versioni sostituite (ARC-81)
        if (coll && !inColl.count(int(i))) continue;
        const bool native = f->compat == s90es::Compatibility::NativeS90ES && !s.converted;
        if (origin_ == 1 && !native) continue;
        if (origin_ == 2 && native) continue;
        // Preferiti, stelle e commenti si leggono solo con quei filtri attivi (18/12/2026: con
        // decine di migliaia di suoni la copia dei metadati di ogni suono pesava)
        if (favorites_ || minRating_ > 0 || withComment_) {
            const auto meta = cat_.meta(s.key);
            if (favorites_ && !meta.favorite) continue;
            if (minRating_ > 0 && meta.rating < minRating_) continue;
            if (withComment_ && meta.comment.empty()) continue;
        }
        if (!needle.isEmpty()) {
            const auto* p = cat_.package(f->package);
            QString hay = q(s.name) + QLatin1Char(' ') + q(cat_.meta(s.key).comment) + QLatin1Char(' ') + (p ? q(p->name) : QString()) +
                          QLatin1Char(' ') + q(cat::category_name(s.main, s.sub));
            if (!hay.toCaseFolded().contains(needle)) continue;
        }
        // La categoria per ultima: il conteggio mostra quanti suoni comparirebbero mostrandola
        const int main = s.main < cat::category_count() ? s.main : 0;
        const int subKey = main * 4 + (s.sub <= 3 ? s.sub : 0);
        if (!group || counted.insert(s.key).second) {
            ++counts[std::size_t(main)];
            ++subCounts[subKey];
        }
        if (hidden_.count(main) || (subKey % 4 != 0 && hiddenSubs_.count(subKey))) continue;
        if (group) {
            auto it = best.find(s.key);
            if (it != best.end()) {
                const auto& cur = sounds[std::size_t(rows[std::size_t(it->second)])];
                const bool curNative = files[cur.file] && files[cur.file]->compat == s90es::Compatibility::NativeS90ES && !cur.converted;
                const bool thisNative = f->compat == s90es::Compatibility::NativeS90ES && !s.converted;
                if (!curNative && thisNative) rows[std::size_t(it->second)] = int(i);
                continue;
            }
            best[s.key] = int(rows.size());
        }
        rows.push_back(int(i));
    }
    categoryCounts_ = std::move(counts);
    subCounts_ = std::move(subCounts);
    // Predefinito: prima i nativi, poi gli adattati (ARC-22); a parità, per nome.
    // Con una colonna scelta si ordina per quella, poi per nome.
    auto nativeOf = [&](const cat::SoundRec& x) { return files[x.file]->compat == s90es::Compatibility::NativeS90ES && !x.converted; };
    // Nomi convertiti una volta sola: nell'ordinamento la conversione a ogni confronto costava secondi
    std::vector<QString> names(sounds.size());
    for (int i : rows) names[std::size_t(i)] = q(sounds[std::size_t(i)].name);
    auto nameOf = [&](const cat::SoundRec& x) -> const QString& { return names[std::size_t(&x - sounds.data())]; };
    auto nameLess = [&](const cat::SoundRec& x, const cat::SoundRec& y) { return QString::compare(nameOf(x), nameOf(y), Qt::CaseInsensitive); };
    auto libName = [&](const cat::SoundRec& x) { const auto* p = cat_.package(files[x.file]->package); return p ? q(p->name) : QString(); };
    const QString key = sortKey_;
    std::stable_sort(rows.begin(), rows.end(), [&](int a, int b) {
        const auto& sa = sounds[std::size_t(a)];
        const auto& sb = sounds[std::size_t(b)];
        int c = 0;
        if (key.isEmpty() && coll) return inColl[a] < inColl[b];
        if (key.isEmpty()) {
            const bool na = nativeOf(sa), nb = nativeOf(sb);
            if (na != nb) return na;
            return nameLess(sa, sb) < 0;
        }
        if (key == QLatin1String("name")) c = nameLess(sa, sb);
        else if (key == QLatin1String("category")) c = sa.main != sb.main ? (sa.main < sb.main ? -1 : 1) : (sa.sub != sb.sub ? (sa.sub < sb.sub ? -1 : 1) : 0);
        else if (key == QLatin1String("library")) c = QString::compare(libName(sa), libName(sb), Qt::CaseInsensitive);
        else if (key == QLatin1String("where")) c = QString::compare(q(sa.where), q(sb.where));
        else if (key == QLatin1String("copies")) c = cat_.copies(sa.key) - cat_.copies(sb.key);
        else if (key == QLatin1String("origin")) c = int(nativeOf(sb)) - int(nativeOf(sa));
        else if (key == QLatin1String("favorite")) c = int(cat_.meta(sb.key).favorite) - int(cat_.meta(sa.key).favorite);
        else if (key == QLatin1String("rating")) c = cat_.meta(sb.key).rating - cat_.meta(sa.key).rating;
        if (c != 0) return sortDesc_ ? c > 0 : c < 0;
        return nameLess(sa, sb) < 0;
    });
    // Versioni con lo stesso nome (ARC-24): sotto una riga di testa, nell'ordine scelto.
    // Riferimento: la versione nativa con più copie; le altre dicono in cosa differiscono.
    std::vector<SoundsModel::Row> out;
    shownSounds_ = int(rows.size());
    shownNames_ = 0;
    if (!group) {
        for (int i : rows) out.push_back({i});
        shownNames_ = int(rows.size());
    } else {
        std::vector<QString> keys(sounds.size());
        for (int i : rows) keys[std::size_t(i)] = names[std::size_t(i)].trimmed().toCaseFolded();
        auto nameKey = [&](int i) -> const QString& { return keys[std::size_t(i)]; };
        std::map<QString, std::vector<int>> soundsByName;
        for (int i : rows) soundsByName[nameKey(i)].push_back(i);
        std::set<QString> done;
        for (int i : rows) {
            const QString k = nameKey(i);
            if (!done.insert(k).second) continue;
            auto versions = soundsByName[k];
            std::stable_sort(versions.begin(), versions.end(), [&](int a, int b) {
                const auto& sa = sounds[std::size_t(a)];
                const auto& sb = sounds[std::size_t(b)];
                if (nativeOf(sa) != nativeOf(sb)) return nativeOf(sa);
                return cat_.copies(sa.key) > cat_.copies(sb.key);
            });
            int total = 0;
            for (int v : versions) total += cat_.copies(sounds[std::size_t(v)].key);
            const bool open = versions.size() > 1 && (expandAll_ || expanded_.count(k));
            out.push_back({versions.front(), 0, int(versions.size()), open, {}, total});
            ++shownNames_;
            if (!open) continue;
            for (std::size_t j = 0; j < versions.size(); ++j)
                out.push_back({versions[j], 1, int(versions.size()), false,
                               j == 0 ? tr("reference version") : versionDiff(versions.front(), versions[j]), 0});
        }
    }
    model_.reset(&cat_, std::move(out));
    emit catalogChanged();
}

// In cosa differisce una versione dalla versione di riferimento: aree dei parametri diversi
// ("arpeggio", "effetti", "Element 2"...). Con un solo parametro diverso, anche i valori.
QString CatalogController::versionDiff(int refSound, int otherSound) const {
    namespace pr = s90es::params;
    const auto& sounds = cat_.sounds();
    const auto& ra = sounds[std::size_t(refSound)];
    const auto& rb = sounds[std::size_t(otherSound)];
    const std::string cacheKey = ra.key + "|" + rb.key;
    if (auto it = diffCache_.find(cacheKey); it != diffCache_.end()) return it->second;
    auto a = cat_.sound_patch(ra), b = cat_.sound_patch(rb);
    QString result;
    if (!a || !b || a->kind() != b->kind()) {
        result = tr("different type");
    } else {
        QStringList areas;
        QString single;
        int changed = 0;
        for (const auto& p : pr::all()) {
            if (pr::patch_kind(p.area) != a->kind() || p.control == pr::Control::Reserved || p.control == pr::Control::Text) continue;
            const std::string_view id(p.id);
            if (id == "40700C" || id == "40700D" || id == "407034" || id == "41xx02") continue;  // categoria, manopole, gruppo: non sono suono
            if (const auto slot = pr::effect_slot(p)) {  // parametri che il tipo scelto non usa
                if (!pr::effect_param(pr::get(*a, *slot->type, 0), slot->index, slot->insertion) &&
                    !pr::effect_param(pr::get(*b, *slot->type, 0), slot->index, slot->insertion)) continue;
            }
            auto inst = pr::instances(p.area);
            if (inst.empty()) inst.push_back(0);
            for (int e : inst) {
                const int va = pr::get(*a, p, e), vb = pr::get(*b, p, e);
                if (va == vb) continue;
                if (p.per_instance) {  // Element spento in tutte e due: non conta
                    if (const auto* sw = pr::find("41xx00"); sw && pr::get(*a, *sw, e) == 0 && pr::get(*b, *sw, e) == 0) continue;
                }
                ++changed;
                const QString section = QString::fromLatin1(p.section);
                QString area;
                if (p.per_instance) area = tr("Element %1").arg(e + 1);
                else if (section.contains(QLatin1String("Arpeggiator"))) area = tr("arpeggio");
                else if (section.contains(QLatin1String("Effects")) || pr::effect_slot(p)) area = tr("effects");
                else if (section.contains(QLatin1String("Controllers"))) area = tr("controllers");
                else if (section.contains(QLatin1String("LFO"))) area = tr("LFO");
                else area = QString::fromLatin1(p.name).toLower();
                if (!areas.contains(area)) areas << area;
                single = QStringLiteral("%1 %2 → %3").arg(QString::fromLatin1(p.name), q(pr::display(p, va)), q(pr::display(p, vb)));
            }
        }
        if (changed == 0) result = tr("same sound");  // differenze solo in byte che non si sentono
        else if (changed == 1) result = single;
        else {
            if (areas.size() > 3) areas = areas.mid(0, 3) << QStringLiteral("…");
            result = areas.join(QStringLiteral(", "));
        }
    }
    diffCache_[cacheKey] = result;
    return result;
}

void CatalogController::toggleVersions(int row) {
    const auto* r = model_.rowAt(row);
    if (!r || r->versions < 2) return;
    const QString k = q(cat_.sounds()[std::size_t(r->sound)].name).trimmed().toCaseFolded();
    const bool open = expandAll_ || expanded_.count(k);
    if (expandAll_) {  // da «tutte aperte» si passa all'elenco esplicito
        expandAll_ = false;
        for (int i = 0; i < model_.rowCount(); ++i)
            if (const auto* x = model_.rowAt(i); x && x->depth == 0 && x->versions > 1)
                expanded_.insert(q(cat_.sounds()[std::size_t(x->sound)].name).trimmed().toCaseFolded());
    }
    if (open) expanded_.erase(k);
    else expanded_.insert(k);
    rebuild();
    emit filterChanged();
}

void CatalogController::expandAll(bool open) {
    expandAll_ = open;
    expanded_.clear();
    rebuild();
    emit filterChanged();
}

int CatalogController::rowOfSound(const QString& key, const QString& where) const {
    for (int i = 0; i < model_.rowCount(); ++i) {
        const auto* r = model_.rowAt(i);
        const auto& s = cat_.sounds()[std::size_t(r->sound)];
        if (q(s.key) == key && (where.isEmpty() || q(s.where) == where)) return i;
    }
    return -1;
}

void CatalogController::setBusy(bool b) {
    if (busy_ == b) return;
    busy_ = b;
    emit busyChanged();
}

// ---- Controllo del catalogo (ARC-80, 18/12/2026) ----

void CatalogController::checkIntegrity() {
    if (checking_ || loading_) return;
    checking_ = true;
    emit integrityChanged();
    auto root = cat_.root();
    auto files = cat_.files();
    auto* t = QThread::create([this, root = std::move(root), files = std::move(files)] {
        auto rep = cat::check_integrity(root, files);
        QMetaObject::invokeMethod(this, [this, rep = std::move(rep)]() mutable {
            integrity_ = std::move(rep);
            checking_ = false;
            if (!integrity_.ok() || !integrity_.strays.empty())
                AppLog::event(integrity_.ok() ? AppLog::Level::Info : AppLog::Level::Warning, QStringLiteral("catalog"),
                              QStringLiteral("integrity"),
                              {{QStringLiteral("missing"), int(integrity_.missing.size())}, {QStringLiteral("changed"), int(integrity_.changed.size())},
                               {QStringLiteral("strays"), int(integrity_.strays.size())}, {QStringLiteral("folder"), archivePath()}});
            emit integrityChanged();
        });
    });
    connect(t, &QThread::finished, t, &QObject::deleteLater);
    t->setParent(this);
    t->start();
}

QVariantMap CatalogController::integrity() const {
    auto list = [this](const std::vector<int>& ids) {
        QVariantList out;
        for (const int id : ids)
            if (const auto* f = cat_.file(id)) {
                const auto* p = cat_.package(f->package);
                out << QVariantMap{{"id", id}, {"file", q(f->archived)}, {"package", p ? q(p->name) : QString()}};
            }
        return out;
    };
    QStringList strays;
    for (const auto& s : integrity_.strays) strays << q(s);
    return {{"missing", list(integrity_.missing)}, {"changed", list(integrity_.changed)}, {"strays", strays}};
}

void CatalogController::relinkFrom(const QUrl& folder) {
    if (!folder.isLocalFile() || busy_ || importing_) return;
    const auto path = cat::from_utf8(QDir::cleanPath(folder.toLocalFile()).toStdString());
    setProgress(0, tr("Looking for the missing files…"));
    const auto trace = AppLog::begin(QStringLiteral("catalog"), QStringLiteral("relink"), {{QStringLiteral("folder"), folder.toLocalFile()}});
    recheck_ = true;
    runInThread([this, path, trace] {
        int put = 0;
        try {
            put = cat_.relink(path, [this](std::size_t done, std::size_t total, const std::string&) {
                QMetaObject::invokeMethod(this, [this, done, total] {
                    setProgress(total ? double(done) / double(total) : 0, tr("Looking for the missing files… %1 of %2").arg(done).arg(total));
                });
                return !cancel_.load();
            });
        } catch (const std::exception&) {
        }
        QMetaObject::invokeMethod(this, [this, put, trace] {
            lastResult_ = put ? tr("%n file(s) put back into the catalogue.", "", put) : tr("None of the missing files was found in that folder.");
            AppLog::end(trace, QStringLiteral("catalog"), QStringLiteral("relink"), true, QString(), {{QStringLiteral("put_back"), put}});
            setProgress(0, QString());
            emit resultChanged();
        });
    });
}

QVariantMap CatalogController::forgetMissing() {
    QVariantList ids;
    for (const int id : integrity_.missing) ids << id;
    if (ids.isEmpty()) return {};
    const auto r = consolidate(ids);  // come il consolidamento: voci nel cestino, ripristinabili
    checkIntegrity();
    return r;
}

void CatalogController::setProgress(double p, const QString& text) {
    progress_ = p;
    progressText_ = text;
    emit progressChanged();
}

template <class F>
void CatalogController::runInThread(F work) {
    if (worker_) return;
    cancel_ = false;
    setBusy(true);
    worker_ = QThread::create(std::move(work));
    worker_->setParent(this);
    connect(worker_, &QThread::finished, this, [this] {
        worker_->deleteLater();
        worker_ = nullptr;
        setBusy(false);
        rebuild();
        if (recheck_) {
            recheck_ = false;
            checkIntegrity();
        }
    });
    worker_->start();
}


void CatalogController::scanFolder(const QUrl& folder) {
    if (!folder.isLocalFile()) {
        AppLog::event(AppLog::Level::Warning, QStringLiteral("catalog"), QStringLiteral("scan.rejected"),
                      {{QStringLiteral("error_code"), QStringLiteral("catalog.local_folder_required")}});
        lastResult_ = tr("Choose a local folder to scan.");
        emit resultChanged();
        return;
    }
    const QString path = folder.toLocalFile();
    const auto trace = AppLog::begin(QStringLiteral("catalog"), QStringLiteral("scan"),
                                     {{QStringLiteral("source_path"), path}});
    proposal_.reset();
    emit proposalChanged();
    setProgress(0, tr("Reading %1…").arg(path));
    runInThread([this, path, trace] {
        std::shared_ptr<cat::Proposal> proposal;
        QString errorCode;
        try {
            auto progress = [this](std::size_t done, std::size_t total, const std::string& cur) {
                QMetaObject::invokeMethod(this, [this, done, total, c = q(cur)] {
                    setProgress(total ? double(done) / double(total) : 0, tr("%1 of %2 · %3").arg(done).arg(total).arg(c));
                });
                return !cancel_.load();
            };
            proposal = std::make_shared<cat::Proposal>(cat::scan(cat::from_utf8(path.toStdString()), progress));
        } catch (const std::exception&) {
            errorCode = QStringLiteral("catalog.scan_failed");
        } catch (...) {
            errorCode = QStringLiteral("catalog.scan_failed_unknown");
        }
        QMetaObject::invokeMethod(this, [this, proposal, trace, errorCode] {
            if (proposal) {
                proposal_ = std::make_unique<cat::Proposal>(std::move(*proposal));
                cat_.mark_known(*proposal_);
                cat_.match_versions(*proposal_);  // ARC-81: nuove versioni di librerie già nel catalogo
                // File identici nella cartella: se ne propone uno per gruppo (ARC-79)
                const auto dups = cat::source_duplicates(*proposal_);
                cat::preselect_duplicates(*proposal_);
                if (!dups.empty()) {
                    int extra = 0;
                    for (const auto& g : dups) extra += int(g.files.size()) - 1;
                    AppLog::event(AppLog::Level::Info, QStringLiteral("catalog"), QStringLiteral("scan.duplicates"),
                                  {{QStringLiteral("groups"), int(dups.size())}, {QStringLiteral("extra_copies"), extra}}, trace.id);
                }
                setProgress(1, proposal_->cancelled ? tr("Reading cancelled: the proposal covers only the files read so far.")
                               : proposal_->incomplete ? tr("Reading incomplete: %n file(s) or folder(s) could not be read (details in the log). The proposal covers only what was read.", nullptr, int(proposal_->errors.size()))
                                                       : tr("Reading finished."));
                for (const auto& e : proposal_->errors)
                    AppLog::event(AppLog::Level::Warning, QStringLiteral("catalog"), QStringLiteral("scan.unreadable"),
                                  {{QStringLiteral("detail"), q(e)}}, trace.id);
                QJsonObject fields{{QStringLiteral("file_count"), qint64(proposal_->files.size())},
                                   {QStringLiteral("package_count"), qint64(proposal_->packages.size())},
                                   {QStringLiteral("cancelled"), proposal_->cancelled},
                                   {QStringLiteral("incomplete"), proposal_->incomplete},
                                   {QStringLiteral("error_count"), qint64(proposal_->errors.size())}};
                addTimes(fields, proposal_->times);
                AppLog::end(trace, QStringLiteral("catalog"), QStringLiteral("scan"), true, {}, fields);
            } else {
                lastResult_ = tr("Folder scan failed.");
                emit resultChanged();
                AppLog::end(trace, QStringLiteral("catalog"), QStringLiteral("scan"), false, errorCode);
            }
            emit proposalChanged();
        });
    });
}

QVariantList CatalogController::proposal() const {
    QVariantList l;
    if (!proposal_) return l;
    QHash<int, int> dupCount;  // file -> quanti altri identici nella cartella
    for (const auto& g : cat::source_duplicates(*proposal_))
        for (int i : g.files) dupCount[i] = int(g.files.size()) - 1;
    for (std::size_t i = 0; i < proposal_->packages.size(); ++i) {
        const auto& pk = proposal_->packages[i];
        QVariantList files;
        int sounds = 0, soundFiles = 0, docs = 0, known = 0;
        for (std::size_t j = 0; j < proposal_->files.size(); ++j) {
            const auto& f = proposal_->files[j];
            if (f.package != int(i)) continue;
            if (f.role == cat::Role::Sounds) {
                ++soundFiles;
                sounds += f.sounds;
            }
            if (f.role == cat::Role::Document) ++docs;
            if (f.already) ++known;
            files << QVariantMap{{"index", int(j)}, {"rel", q(f.rel)}, {"role", roleName(f.role)}, {"compat", compatName(f.compat)},
                                 {"model", q(f.model)}, {"sounds", f.sounds}, {"include", f.include}, {"already", f.already},
                                 {"note", coreText(f.note)}, {"size", double(f.size)}, {"dups", dupCount.value(int(j))}};
        }
        QVariantMap m{{"index", int(i)}, {"name", q(pk.name)}, {"folder", q(pk.folder)}, {"include", pk.include},
                      {"sounds", sounds}, {"soundFiles", soundFiles}, {"documents", docs}, {"known", known}, {"files", files}};
        // ARC-81: libreria già nel catalogo di cui questa è una nuova versione
        if (const auto* b = pk.base ? cat_.package(pk.base) : nullptr) {
            QStringList missing;
            for (const auto& x : pk.missing) missing << q(x);
            m.insert({{"base", b->id}, {"baseName", q(b->name)}, {"baseAdded", dateText(q(b->added))},
                      {"mode", pk.mode == cat::VersionMode::Update ? "update" : pk.mode == cat::VersionMode::Variant ? "variant" : "new"},
                      {"variant", q(pk.variant)}, {"unchanged", pk.unchanged}, {"newFiles", pk.new_files},
                      {"changedFiles", pk.changed_files}, {"missing", missing}});
        }
        l << m;
    }
    return l;
}

QString CatalogController::proposalSummary() const {
    if (!proposal_) return {};
    int pk = 0;
    for (const auto& p : proposal_->packages) pk += p.include;
    return tr("Selected: packages %1, sound files %2 with %3 sounds, documents %4")
        .arg(pk)
        .arg(proposal_->count(cat::Role::Sounds, true))
        .arg(proposal_->sounds(true))
        .arg(proposal_->count(cat::Role::Document, true));
}

void CatalogController::setVersionMode(int i, const QString& mode, const QString& variant) {
    if (!proposal_ || i < 0 || i >= int(proposal_->packages.size())) return;
    const auto m = mode == QLatin1String("update") ? cat::VersionMode::Update
                 : mode == QLatin1String("variant") ? cat::VersionMode::Variant : cat::VersionMode::New;
    cat_.set_version_mode(*proposal_, i, m, variant.trimmed().toStdString());
    emit proposalChanged();
}

void CatalogController::setPackageIncluded(int i, bool on) {
    if (!proposal_ || i < 0 || i >= int(proposal_->packages.size())) return;
    proposal_->packages[std::size_t(i)].include = on;
    emit proposalChanged();
}

void CatalogController::setPackageName(int i, const QString& name) {
    if (!proposal_ || i < 0 || i >= int(proposal_->packages.size()) || name.trimmed().isEmpty()) return;
    proposal_->packages[std::size_t(i)].name = name.trimmed().toStdString();
    emit proposalChanged();
}

void CatalogController::setFileIncluded(int i, bool on) {
    if (!proposal_ || i < 0 || i >= int(proposal_->files.size())) return;
    proposal_->files[std::size_t(i)].include = on;
    emit proposalChanged();
}

void CatalogController::discardProposal() {
    proposal_.reset();
    emit proposalChanged();
}

void CatalogController::runImport() {
    if (!proposal_ || busy_) return;
    setProgress(0, tr("Importing…"));
    model_.reset(&cat_, {});  // l'elenco si svuota mentre l'indice cambia
    importing_ = true;
    auto working = cat_;
    cat::follow_documents(*proposal_);  // pacchetti di soli doppioni: niente documenti ripetuti (ARC-79)
    auto proposal = *proposal_;
    const auto trace = AppLog::begin(QStringLiteral("catalog"), QStringLiteral("import"),
                                     {{QStringLiteral("source_path"), q(cat::utf8(proposal.root))},
                                      {QStringLiteral("selected_file_count"), qint64(proposal.count(cat::Role::Sounds, true) + proposal.count(cat::Role::Document, true) + proposal.count(cat::Role::Midi, true) + proposal.count(cat::Role::Audio, true))}});
    runInThread([this, working = std::move(working), proposal = std::move(proposal), trace]() mutable {
        std::optional<cat::ImportResult> result;
        QString errorCode;
        try {
            auto progress = [this](std::size_t done, std::size_t total, const std::string& cur) {
                QMetaObject::invokeMethod(this, [this, done, total, c = q(cur)] {
                    setProgress(total ? double(done) / double(total) : 0, tr("%1 of %2 · %3").arg(done).arg(total).arg(c));
                });
                return !cancel_.load();
            };
            result = working.import(proposal, progress);
        } catch (const std::exception&) {
            errorCode = QStringLiteral("catalog.import_failed");
        } catch (...) {
            errorCode = QStringLiteral("catalog.import_failed_unknown");
        }
        QMetaObject::invokeMethod(this, [this, working = std::move(working), result = std::move(result), trace, errorCode]() mutable {
            importing_ = false;
            proposal_.reset();
            emit proposalChanged();
            if (result) {
                cat_ = std::move(working);
                QString t = tr("Imported %1 packages: %2 files, %3 sounds, %4 documents. Identical files skipped: %5.")
                                .arg(result->packages).arg(result->files).arg(result->sounds).arg(result->documents).arg(result->duplicates);
                // ARC-81: nuove versioni e file spariti dall'origine
                for (int id : result->versions) {
                    const auto* v = cat_.package(id);
                    if (!v) continue;
                    t += QStringLiteral("\n\n") + (v->kind == "variant" ? tr("“%1”: new variant.").arg(q(v->name))
                                                                       : tr("“%1”: new version.").arg(q(v->name)))
                         + QLatin1Char(' ') + changesText(v->changes);
                    if (!v->changes.missing.empty()) {
                        QStringList names;
                        for (const auto& x : v->changes.missing) names << q(x);
                        t += QLatin1Char(' ') + tr("%n file(s) are no longer in the source folder and are not part of this version: %1.", "",
                                                   int(names.size())).arg(names.join(QStringLiteral(", ")));
                    }
                }
                if (result->cancelled) t += QLatin1Char(' ') + tr("Import cancelled: what was copied so far is in the catalogue.");
                if (!result->errors.empty()) t += QLatin1Char(' ') + tr("Errors: %1 (first: %2).").arg(result->errors.size()).arg(coreText(result->errors.front()));
                lastResult_ = t;
                const bool succeeded = result->errors.empty();
                QJsonObject fields{{QStringLiteral("package_count"), result->packages},
                                   {QStringLiteral("file_count"), result->files},
                                   {QStringLiteral("sound_count"), result->sounds},
                                   {QStringLiteral("document_count"), result->documents},
                                   {QStringLiteral("duplicate_count"), result->duplicates},
                                   {QStringLiteral("error_count"), qint64(result->errors.size())},
                                   {QStringLiteral("cancelled"), result->cancelled}};
                addTimes(fields, result->times);
                AppLog::end(trace, QStringLiteral("catalog"), QStringLiteral("import"), succeeded,
                            succeeded ? (result->cancelled ? QStringLiteral("cancelled") : QString()) : QStringLiteral("catalog.file_errors"),
                            fields);
            } else {
                lastResult_ = tr("Import failed.");
                AppLog::end(trace, QStringLiteral("catalog"), QStringLiteral("import"), false, errorCode);
            }
            emit resultChanged();
            QElapsedTimer ui;
            ui.start();
            rebuild();
            AppLog::event(AppLog::Level::Info, QStringLiteral("catalog"), QStringLiteral("import.view"),
                          {{QStringLiteral("rebuild_ms"), qint64(ui.elapsed())}}, trace.id);
        });
    });
}

void CatalogController::cancel() { cancel_ = true; }

// ---- Versioni di una libreria (ARC-81, 18/12/2026) ----

QString CatalogController::dateText(const QString& iso) {
    const QDate d = QDate::fromString(iso, Qt::ISODate);
    return d.isValid() ? QLocale().toString(d, QLocale::ShortFormat) : iso;
}

QString CatalogController::changesText(const cat::VersionChanges& c) {
    QStringList parts;
    if (!c.added.empty()) parts << tr("%n sound(s) added", "", int(c.added.size()));
    if (!c.changed.empty()) parts << tr("%n changed", "", int(c.changed.size()));
    if (!c.removed.empty()) parts << tr("%n removed", "", int(c.removed.size()));
    if (parts.isEmpty()) return tr("Same sounds as before.");
    return parts.join(QStringLiteral(", ")) + QLatin1Char('.');
}

QVariantList CatalogController::packageVersions(int id) const {
    QVariantList out;
    auto list = [](const std::vector<std::string>& v) {
        QStringList l;
        for (const auto& x : v) l << q(x);
        return l;
    };
    std::map<int, int> sounds;
    std::map<int, int> pkgOf;
    for (const auto& f : cat_.files()) pkgOf[f.id] = f.package;
    for (const auto& s : cat_.sounds())
        if (!s.empty) ++sounds[pkgOf[s.file]];
    for (const auto* v : cat_.versions(id)) {
        out << QVariantMap{{"id", v->id}, {"name", q(v->name)}, {"kind", q(v->kind)}, {"current", v->current()},
                           {"added", dateText(q(v->added))}, {"source", q(v->source)}, {"note", q(v->note)},
                           {"sounds", sounds[v->id]}, {"summary", v->kind.empty() ? QString() : changesText(v->changes)},
                           {"addedNames", list(v->changes.added)}, {"changedNames", list(v->changes.changed)},
                           {"removedNames", list(v->changes.removed)}, {"missing", list(v->changes.missing)}};
    }
    // Varianti nate da questa serie: librerie a sé, elencate per sapere che esistono
    const auto* p = cat_.package(id);
    if (p)
        for (const auto& q2 : cat_.packages())
            if (q2.derived == p->line_id() && q2.current())
                out << QVariantMap{{"id", q2.id}, {"name", q(q2.name)}, {"kind", QStringLiteral("variantLink")},
                                   {"added", dateText(q(q2.added))}, {"current", true}, {"note", q(q2.note)}};
    return out;
}

void CatalogController::makeVersionCurrent(int id) {
    if (busy_) return;
    cat_.make_current(id);
    AppLog::event(AppLog::Level::Info, QStringLiteral("catalog"), QStringLiteral("version.made_current"), {{QStringLiteral("package_id"), id}});
    if (package_ && package_ != id) package_ = 0;
    rebuild();
}

void CatalogController::setVersionNote(int id, const QString& note) {
    const auto* p = cat_.package(id);
    if (!p || q(p->note) == note) return;
    cat_.set_note(id, note.toStdString());
    rebuild();
}

void CatalogController::removeVersion(int id) {
    if (busy_) return;
    cat_.remove_package(id);
    AppLog::event(AppLog::Level::Info, QStringLiteral("catalog"), QStringLiteral("version.removed"), {{QStringLiteral("package_id"), id}});
    if (package_ == id) package_ = 0;
    rebuild();
}

void CatalogController::removePackage(int id) {
    if (busy_) return;
    const auto trace = AppLog::begin(QStringLiteral("catalog"), QStringLiteral("remove_package"),
                                     {{QStringLiteral("package_id"), id}});
    try {
        cat_.remove_line(id);  // con le versioni precedenti (ARC-81); le varianti restano
        package_ = 0;
        rebuild();
        AppLog::end(trace, QStringLiteral("catalog"), QStringLiteral("remove_package"), true);
    } catch (const std::exception&) {
        lastResult_ = tr("The package could not be removed.");
        rebuild();
        emit resultChanged();
        emit message(lastResult_);
        AppLog::end(trace, QStringLiteral("catalog"), QStringLiteral("remove_package"), false,
                    QStringLiteral("catalog.remove_failed"));
    }
}

QVariantMap CatalogController::details(int row) const {
    if (importing_) return {};
    int i = model_.soundAt(row);
    if (i < 0) return {};
    const auto& s = cat_.sounds()[std::size_t(i)];
    const auto* f = cat_.file(s.file);
    const auto* p = f ? cat_.package(f->package) : nullptr;
    QVariantList copies;
    for (const auto& o : cat_.sounds()) {
        if (o.key != s.key || o.empty) continue;
        const auto* of = cat_.file(o.file);
        const auto* op = of ? cat_.package(of->package) : nullptr;
        if (op && !op->current() && &o != &s) continue;  // versioni sostituite (ARC-81)
        copies << QVariantMap{{"name", q(o.name)}, {"package", op ? q(op->name) : QString()},
                              {"file", of ? q(of->archived) : QString()}, {"where", q(o.where)},
                              {"native", of && of->compat == s90es::Compatibility::NativeS90ES}, {"converted", o.converted}};
        if (copies.size() >= 50) break;
    }
    const auto m = cat_.meta(s.key);
    return {{"name", q(s.name)}, {"category", q(cat::category_name(s.main, s.sub))}, {"package", p ? q(p->name) : QString()},
            {"packageId", p ? p->id : 0}, {"file", f ? q(f->archived) : QString()}, {"model", f ? q(f->model) : QString()},
            {"where", q(s.where)}, {"converted", s.converted}, {"native", f && f->compat == s90es::Compatibility::NativeS90ES},
            {"copies", copies}, {"copyCount", cat_.copies(s.key)}, {"favorite", m.favorite}, {"rating", m.rating},
            {"comment", q(m.comment)}, {"key", q(s.key)}};
}

// Altre versioni del suono: stesso nome, parametri diversi, in tutto il catalogo (bug 11).
// Per ciascuna: in cosa differisce, quante copie ha e dove si trova la prima.
QVariantList CatalogController::versionsOf(int row) const {
    QVariantList out;
    if (importing_) return out;
    const int i = model_.soundAt(row);
    if (i < 0) return out;
    const auto& sounds = cat_.sounds();
    const auto& s = sounds[std::size_t(i)];
    const QString name = q(s.name).trimmed().toCaseFolded();
    std::map<std::string, int> firstOf;  // impronta -> primo suono con quell'impronta
    for (std::size_t k = 0; k < sounds.size(); ++k) {
        const auto& o = sounds[k];
        if (o.empty || o.key == s.key || q(o.name).trimmed().toCaseFolded() != name) continue;
        if (const auto* of = cat_.file(o.file); of && cat_.package(of->package) && !cat_.package(of->package)->current()) continue;
        auto [it, fresh] = firstOf.emplace(o.key, int(k));
        if (!fresh) {  // preferenza alla copia nativa come rappresentante
            const auto* cur = cat_.file(sounds[std::size_t(it->second)].file);
            const auto* of = cat_.file(o.file);
            if (cur && of && cur->compat != s90es::Compatibility::NativeS90ES && of->compat == s90es::Compatibility::NativeS90ES)
                it->second = int(k);
        }
    }
    for (const auto& [key, k] : firstOf) {
        const auto& o = sounds[std::size_t(k)];
        const auto* of = cat_.file(o.file);
        const auto* op = of ? cat_.package(of->package) : nullptr;
        out << QVariantMap{{"key", q(key)}, {"where", q(o.where)}, {"package", op ? q(op->name) : QString()},
                           {"copies", cat_.copies(key)}, {"diff", versionDiff(i, k)}};
    }
    return out;
}

void CatalogController::setFavorite(int row, bool on) {
    int i = model_.soundAt(row);
    if (i < 0) return;
    const auto key = cat_.sounds()[std::size_t(i)].key;
    auto m = cat_.meta(key);
    if (m.favorite == on) return;
    m.favorite = on;
    cat_.set_meta(key, m);
    AppLog::event(AppLog::Level::Info, QStringLiteral("catalog"), QStringLiteral("sound.favorite_changed"),
                  {{QStringLiteral("favorite"), on}});
    model_.refreshAll();
}

void CatalogController::setRating(int row, int stars) {
    int i = model_.soundAt(row);
    if (i < 0) return;
    const auto key = cat_.sounds()[std::size_t(i)].key;
    auto m = cat_.meta(key);
    const int rating = std::clamp(stars, 0, 5);
    if (m.rating == rating) return;
    m.rating = rating;
    cat_.set_meta(key, m);
    AppLog::event(AppLog::Level::Info, QStringLiteral("catalog"), QStringLiteral("sound.rating_changed"),
                  {{QStringLiteral("rating"), rating}});
    model_.refreshAll();
}

void CatalogController::setComment(int row, const QString& text) {
    int i = model_.soundAt(row);
    if (i < 0) return;
    const auto key = cat_.sounds()[std::size_t(i)].key;
    auto m = cat_.meta(key);
    if (q(m.comment) == text) return;
    m.comment = text.toStdString();
    cat_.set_meta(key, m);
    AppLog::event(AppLog::Level::Info, QStringLiteral("catalog"), QStringLiteral("sound.comment_changed"),
                  {{QStringLiteral("comment_present"), !text.isEmpty()}});
    model_.refreshAll();
}

void CatalogController::auditionLater(int row) {
    pendingAudition_ = row;
    auditionTimer_.start();
}

void CatalogController::audition(int row, bool phrase) {
    int i = model_.soundAt(row);
    if (i < 0 || !midi_->online()) return;
    if (midi_->transferBusy()) {  // un invio è in corso: riprova appena finisce
        auditionLater(row);
        return;
    }
    const auto& s = cat_.sounds()[std::size_t(i)];
    auto v = cat_.sound_patch(s);
    if (!v) {
        emit message(tr("The sound cannot be read from the archive."));
        return;
    }
    phrase_->stop();
    QString cat;
    const auto& d = v->data();
    if (v->kind() == s90es::PatchKind::DrumKit) cat = QStringLiteral("Dr");
    else if (d.size() > 12 && d[12] > 0 && d[12] < s90es::catalog::category_count()) cat = q(s90es::catalog::category_code(d[12]));
    // Prova nella parte del Multi: il suono va alla parte scelta, lo strumento resta in MULTI
    if (partTarget_ > 0) {
        auditionPart(*v, q(s.name), cat, phrase);
        return;
    }
    // Il suono si sente solo nel modo Voice: se lo strumento è in un altro modo ci si passa prima
    // (18/12/2026); un attimo di pausa perché il cambio di modo ricarica l'edit buffer della voce.
    const QString style = previewStyle_;
    const QString name = q(s.name);
    const int tempo = arpTempoOf(*v);
    auto send = [this, v = *v, name, cat, phrase, style, tempo, key = s.key] {
        auto e = midi_->sendEditBuffer(v, name, std::function<void()>([this, cat, style, phrase, tempo, key] {
            sentKey_ = key;  // ora nell'edit buffer: cambiando anteprima basta rifare la frase
            sentCategory_ = cat;
            sentTempo_ = tempo;
            if (phrase) phrase_->play(cat, style, tempo);
        }));
        if (!e.isEmpty()) emit message(e);
    };
    sentKey_.clear();
    if (midi_->instrumentMode() != QLatin1String("VOICE")) {
        midi_->modeChange(QStringLiteral("VOICE"));
        // Dopo il cambio di modo l'app rilegge lo strumento: si manda il suono quando ha finito
        // (log del 18/12/2026: «Another transfer is in progress» e il primo suono perso)
        whenIdle(send, 250);
    } else {
        send();
    }
}

// Cambio del tipo d'anteprima (18/12/2026): la frase in corso si ferma e riparte quella nuova; se il
// suono è già nell'edit buffer non si rimanda
void CatalogController::previewAgain(int row) {
    phrase_->stop();
    if (row < 0 || !midi_->online() || previewStyle_ == QLatin1String("off")) return;
    const bool phrase = previewStyle_ != QLatin1String("send");
    const int i = model_.soundAt(row);
    if (i >= 0 && !sentKey_.empty() && cat_.sounds()[std::size_t(i)].key == sentKey_) {
        if (phrase) phrase_->play(sentCategory_, previewStyle_, sentTempo_);
        return;
    }
    audition(row, phrase);
}

void CatalogController::phraseFor(const QString& category, int delayMs) {
    phrase_->stop();
    const int gen = ++phraseGen_;
    const QString style = previewStyle_;
    if (!midi_->online() || quietPhrases_ || style == QLatin1String("off") || style == QLatin1String("send")) return;
    // Il cambio di programma e la rilettura della patch che lo segue vanno prima: da quella si sa se
    // l'arpeggio è acceso e a che tempo va (al più 4 s di attesa)
    auto tries = std::make_shared<int>(0);
    auto attempt = std::make_shared<std::function<void()>>();
    *attempt = [this, category, style, gen, tries, w = std::weak_ptr<std::function<void()>>(attempt)] {
        if (gen != phraseGen_) return;
        if (midi_->syncOutstanding() && ++*tries < 40) {
            if (auto a = w.lock()) QTimer::singleShot(100, this, [a] { (*a)(); });
            return;
        }
        if (!quietPhrases_) phrase_->play(category, style, midi_->arpTempo());
    };
    QTimer::singleShot(delayMs, this, [attempt] { (*attempt)(); });
}

void CatalogController::stopPhrase() { ++phraseGen_; phrase_->stop(); }

// ---- Prova nella parte del Multi (18/12/2026) ----
// Prova F4 sulla S90 ES: dopo EDIT PART SELECT (0A 01 00) il Bulk della voce nell'edit buffer (0F 00)
// suona sulla parte scelta, anche se prima era un drum kit; il Multi (bank/program delle parti) non
// cambia, e rimandandolo la parte torna com'era. Solo voci normali.
bool CatalogController::auditionPart(const s90es::Patch& v, const QString& name, const QString& cat, bool phrase) {
    if (v.kind() != s90es::PatchKind::NormalVoice) {
        emit message(tr("Only normal voices can be tried on a part of the Multi: a drum kit can only be chosen among those in the instrument."));
        return false;
    }
    const int part = partTarget_;
    const QString style = previewStyle_;
    const bool play = phrase && !quietPhrases_;
    auto send = [this, v, name, cat, style, play, part] {
        if (!partOriginal_) {  // il Multi edit buffer non cambia con le prove: si può prendere anche dopo
            const auto& cur = midi_->currentPatch();
            if (cur && cur->kind() == s90es::PatchKind::Multi) partOriginal_ = *cur;
        }
        midi_->service().parameter_change({0x0A, 0x01, 0x00}, s90es::Bytes{std::uint8_t(part - 1)});
        AppLog::event(AppLog::Level::Info, QStringLiteral("catalog"), QStringLiteral("part.try"),
                      {{QStringLiteral("part"), part}, {QStringLiteral("name"), name}});
        auto e = midi_->sendEditBuffer(v, tr("%1 → part %2").arg(name).arg(part), std::function<void()>([this, name, cat, style, play] {
            partTried_ = name;
            emit partChanged();
            if (play) phrase_->play(cat, style, midi_->arpTempo());  // in MULTI l'arpeggio è del Multi
        }));
        if (!e.isEmpty()) emit message(e);
    };
    // Lo strumento deve essere in MULTI: se non lo è ci si passa, e si manda quando l'app l'ha riletto
    if (midi_->instrumentMode() != QLatin1String("MULTI/SEQPLAY")) {
        midi_->modeChange(QStringLiteral("MULTI/SEQPLAY"));
        whenIdle(send, 600);
    } else {
        send();
    }
    return true;
}

// Esegue quando lo strumento non ha trasferimenti in corso (al più 4 s), dopo un primo ritardo
void CatalogController::whenIdle(std::function<void()> f, int firstDelay) {
    auto tries = std::make_shared<int>(0);
    auto attempt = std::make_shared<std::function<void()>>();
    *attempt = [this, f, tries, w = std::weak_ptr<std::function<void()>>(attempt)] {
        if (midi_->transferBusy() && ++*tries < 40) {
            if (auto a = w.lock()) QTimer::singleShot(100, this, [a] { (*a)(); });
            return;
        }
        f();
    };
    QTimer::singleShot(firstDelay, this, [attempt] { (*attempt)(); });
}

void CatalogController::setPartTarget(int part) {
    part = std::clamp(part, 0, 16);
    if (part == partTarget_) return;
    partTarget_ = part;
    // La tastiera e le frasi suonano sul canale della parte (come TRACK SELECT)
    if (part > 0) midi_->setKeyboardChannel(part);
    emit partChanged();
}

void CatalogController::revertPart() {
    if (!partOriginal_) return;
    phrase_->stop();
    auto e = midi_->sendEditBuffer(*partOriginal_, tr("Multi as before"));
    if (!e.isEmpty()) {
        emit message(e);
        return;
    }
    AppLog::event(AppLog::Level::Info, QStringLiteral("catalog"), QStringLiteral("part.revert"), {{QStringLiteral("part"), partTarget_}});
    partTried_.clear();
    partOriginal_.reset();
    emit partChanged();
}

// Tieni questo suono: si scrive in una posizione USER (l'unica scrittura, confermata) e la parte la
// usa: banco e numero con tre Parameter Change di un byte (come setPartVoice dell'editor)
void CatalogController::keepInPart(int row, int userBank, int number, bool force) {
    int i = model_.soundAt(row);
    if (i < 0 || partTarget_ <= 0) return;
    const auto& s = cat_.sounds()[std::size_t(i)];
    auto v = cat_.sound_patch(s);
    if (!v) {
        emit message(tr("The sound cannot be read from the archive."));
        return;
    }
    const QString where = QStringLiteral("USER%1:%2").arg(userBank + 1).arg(number + 1, 3, 10, QLatin1Char('0'));
    const QString label = QStringLiteral("%1 → %2").arg(q(s.name), where);
    pendingKeep_ = PendingKeep{label, partTarget_, userBank, number, q(s.name)};
    auto e = midi_->storePatch(*v, std::uint8_t(userBank ? 0x09 : 0x08), std::uint8_t(number), force, label);
    if (!e.isEmpty()) {
        pendingKeep_.reset();
        emit message(e);
    }
}

void CatalogController::setPreviewStyle(const QString& st) {
    if (st == previewStyle_) return;
    previewStyle_ = st;
    QSettings().setValue(QStringLiteral("catalog/previewStyle"), st);
    emit previewStyleChanged();
}

void CatalogController::store(int row, int userBank, int number, bool force) {
    int i = model_.soundAt(row);
    if (i < 0) return;
    const auto& s = cat_.sounds()[std::size_t(i)];
    auto v = cat_.sound_patch(s);
    if (!v) {
        emit message(tr("The sound cannot be read from the archive."));
        return;
    }
    const QString where = QStringLiteral("USER%1:%2").arg(userBank + 1).arg(number + 1, 3, 10, QLatin1Char('0'));
    auto e = midi_->storePatch(*v, std::uint8_t(userBank ? 0x09 : 0x08), std::uint8_t(number), force,
                               QStringLiteral("%1 → %2").arg(q(s.name), where));
    if (!e.isEmpty()) emit message(e);
}

QVariantList CatalogController::documents(int packageId) const {
    QVariantList l;
    for (const auto* f : cat_.documents(packageId))
        l << QVariantMap{{"name", q(cat::utf8(cat::from_utf8(f->archived).filename()))}, {"archived", q(f->archived)}};
    return l;
}

QUrl CatalogController::fileUrl(const QString& archived) const {
    const auto relative = cat::from_utf8(archived.toStdString());
    if (relative.empty() || relative.is_absolute() || relative.has_root_name() || relative.has_root_directory()) return {};
    for (const auto& part : relative)
        if (part == "..") return {};
    return QUrl::fromLocalFile(q(cat::utf8(cat_.root() / relative.lexically_normal())));
}

std::optional<s90es::Patch> CatalogController::patchAt(int row) const {
    int i = model_.soundAt(row);
    if (i < 0 || importing_) return std::nullopt;
    return cat_.sound_patch(cat_.sounds()[std::size_t(i)]);
}

// ---- Raccolte (ARC-60, ARC-61, ARC-62) ----
// File collections.json nell'archivio. Ogni elemento ricorda il file d'origine (impronta) e la
// posizione, più l'impronta del suono: se quel file esce dal catalogo si usa un'altra copia identica.

void CatalogController::loadCollections() {
    colls_.clear();
    collection_ = -1;
    QFile f(archivePath() + QStringLiteral("/collections.json"));
    if (f.open(QIODevice::ReadOnly)) {
        const auto doc = QJsonDocument::fromJson(f.readAll());
        for (const auto& cv : doc.object().value(QStringLiteral("collections")).toArray()) {
            const auto co = cv.toObject();
            Collection c;
            c.name = co.value(QStringLiteral("name")).toString();
            for (const auto& iv : co.value(QStringLiteral("items")).toArray()) {
                const auto io = iv.toObject();
                c.items.push_back({io.value(QStringLiteral("file")).toString().toStdString(), io.value(QStringLiteral("where")).toString().toStdString(),
                                   io.value(QStringLiteral("key")).toString().toStdString(), io.value(QStringLiteral("name")).toString().toStdString()});
            }
            colls_.push_back(std::move(c));
        }
    }
    emit collectionsChanged();
}

void CatalogController::saveCollections() {
    if (loading_) return;  // le raccolte del catalogo non sono ancora lette
    QJsonArray arr;
    for (const auto& c : colls_) {
        QJsonArray items;
        for (const auto& it : c.items)
            items.append(QJsonObject{{QStringLiteral("file"), q(it.file)}, {QStringLiteral("where"), q(it.where)},
                                     {QStringLiteral("key"), q(it.key)}, {QStringLiteral("name"), q(it.name)}});
        arr.append(QJsonObject{{QStringLiteral("name"), c.name}, {QStringLiteral("items"), items}});
    }
    QSaveFile f(archivePath() + QStringLiteral("/collections.json"));
    if (!f.open(QIODevice::WriteOnly) ||
        f.write(QJsonDocument(QJsonObject{{QStringLiteral("version"), 1}, {QStringLiteral("collections"), arr}}).toJson()) < 0 || !f.commit()) {
        AppLog::event(AppLog::Level::Error, QStringLiteral("catalog"), QStringLiteral("collections.save_failed"), {{QStringLiteral("error"), f.errorString()}});
        emit message(tr("The collections could not be saved: %1").arg(f.errorString()));
    }
    emit collectionsChanged();
}

int CatalogController::resolve(const CollItem& it) const {
    const auto& sounds = cat_.sounds();
    int byKey = -1;
    for (std::size_t i = 0; i < sounds.size(); ++i) {
        const auto& s = sounds[i];
        if (s.empty || s.key != it.key) continue;
        const auto* f = cat_.file(s.file);
        if (f && f->hash == it.file && s.where == it.where) return int(i);
        if (byKey < 0) byKey = int(i);
    }
    return byKey;
}

QVariantList CatalogController::collections() const {
    QVariantList l;
    for (const auto& c : colls_) {
        int missing = 0;
        for (const auto& it : c.items) missing += resolve(it) < 0;
        l << QVariantMap{{"name", c.name}, {"count", int(c.items.size())}, {"missing", missing}};
    }
    return l;
}

void CatalogController::setCollectionFilter(int c) {
    if (c < -1 || c >= int(colls_.size())) c = -1;
    if (c == collection_) return;
    collection_ = c;
    changed();
}

int CatalogController::newCollection(const QString& name) {
    QString n = name.trimmed();
    if (n.isEmpty()) n = tr("Collection %1").arg(colls_.size() + 1);
    colls_.push_back({n, {}});
    AppLog::event(AppLog::Level::Info, QStringLiteral("catalog"), QStringLiteral("collection.created"));
    saveCollections();
    return int(colls_.size()) - 1;
}

void CatalogController::renameCollection(int c, const QString& name) {
    if (c < 0 || c >= int(colls_.size()) || name.trimmed().isEmpty()) return;
    colls_[std::size_t(c)].name = name.trimmed();
    saveCollections();
}

void CatalogController::deleteCollection(int c) {
    if (c < 0 || c >= int(colls_.size())) return;
    colls_.erase(colls_.begin() + c);
    AppLog::event(AppLog::Level::Info, QStringLiteral("catalog"), QStringLiteral("collection.deleted"));
    if (collection_ == c) collection_ = -1;
    else if (collection_ > c) --collection_;
    saveCollections();
    changed();
}

QString CatalogController::addToCollection(int c, const QVariantList& rows) {
    if (c < 0 || c >= int(colls_.size()) || importing_) return {};
    auto& col = colls_[std::size_t(c)];
    std::set<std::string> have;
    for (const auto& it : col.items) have.insert(it.key);
    int added = 0, already = 0;
    for (const auto& r : rows) {
        const int i = model_.soundAt(r.toInt());
        if (i < 0) continue;
        const auto& s = cat_.sounds()[std::size_t(i)];
        if (!have.insert(s.key).second) {
            ++already;
            continue;
        }
        const auto* f = cat_.file(s.file);
        col.items.push_back({f ? f->hash : std::string(), s.where, s.key, s.name});
        ++added;
    }
    if (added) saveCollections();
    if (collection_ == c) rebuild();
    AppLog::event(AppLog::Level::Info, QStringLiteral("catalog"), QStringLiteral("collection.sounds_added"),
                  {{QStringLiteral("sound_count"), added}, {QStringLiteral("already"), already}});
    QString t = tr("%n sound(s) added to “%1”", "", added).arg(col.name);
    if (already) t += QStringLiteral(" · ") + tr("%n already there", "", already);
    emit message(t);
    return t;
}

QString CatalogController::removeFromCollection(const QVariantList& rows) {
    if (collection_ < 0 || collection_ >= int(colls_.size())) return {};
    auto& col = colls_[std::size_t(collection_)];
    std::set<std::string> keys;
    for (const auto& r : rows) {
        const int i = model_.soundAt(r.toInt());
        if (i >= 0) keys.insert(cat_.sounds()[std::size_t(i)].key);
    }
    const auto before = col.items.size();
    std::erase_if(col.items, [&](const CollItem& it) { return keys.count(it.key) > 0; });
    const int n = int(before - col.items.size());
    if (n) {
        saveCollections();
        rebuild();
    }
    const QString t = tr("%n sound(s) taken out of “%1”: the catalogue does not change", "", n).arg(col.name);
    emit message(t);
    return t;
}

void CatalogController::moveInCollection(const QVariantList& rows, int delta) {
    if (collection_ < 0 || collection_ >= int(colls_.size()) || !delta) return;
    auto& items = colls_[std::size_t(collection_)].items;
    std::set<std::string> keys;
    for (const auto& r : rows) {
        const int i = model_.soundAt(r.toInt());
        if (i >= 0) keys.insert(cat_.sounds()[std::size_t(i)].key);
    }
    auto sel = [&](std::size_t k) { return keys.count(items[k].key) > 0; };
    if (delta < 0) {
        for (std::size_t k = 1; k < items.size(); ++k)
            if (sel(k) && !sel(k - 1)) std::swap(items[k], items[k - 1]);
    } else {
        for (std::size_t k = items.size() - 1; k-- > 0;)
            if (sel(k) && !sel(k + 1)) std::swap(items[k], items[k + 1]);
    }
    saveCollections();
    rebuild();
}

QString CatalogController::originOf(int row) const {
    const int i = model_.soundAt(row);
    if (i < 0) return {};
    const auto& s = cat_.sounds()[std::size_t(i)];
    const auto* f = cat_.file(s.file);
    const auto* p = f ? cat_.package(f->package) : nullptr;
    return (p ? q(p->name) : QString()) + QStringLiteral(" · ") + q(s.where) + (f ? QStringLiteral(" · ") + QFileInfo(q(f->archived)).fileName() : QString());
}

bool CatalogController::convertedAt(int row) const {
    const int i = model_.soundAt(row);
    return i >= 0 && cat_.sounds()[std::size_t(i)].converted;
}

// ---- Consolidamento e cestino (ARC-45, 15/12/2026) ----

int CatalogController::trashDays() const { return std::clamp(QSettings().value(QStringLiteral("catalog/trashDays"), 60).toInt(), 1, 3650); }

void CatalogController::setTrashDays(int days) {
    days = std::clamp(days, 1, 3650);
    if (days == trashDays()) return;
    QSettings().setValue(QStringLiteral("catalog/trashDays"), days);
    purgeTrash();
    emit trashChanged();
}

int CatalogController::trashCount() const { return int(cat_.trash().size()); }

void CatalogController::purgeTrash() {
    const int n = cat_.purge_trash(trashDays(), QDate::currentDate().toString(Qt::ISODate).toStdString());
    if (n > 0)
        AppLog::event(AppLog::Level::Info, QStringLiteral("catalog"), QStringLiteral("trash.purged"),
                      {{QStringLiteral("batches"), n}, {QStringLiteral("days"), trashDays()}});
}

QVariantList CatalogController::redundantGroups(const QString& key) const {
    QVariantList out;
    if (importing_) return out;
    const std::string k = key.toStdString();
    for (const auto& g : cat_.redundant()) {
        if (!k.empty()) {
            const bool has = std::any_of(cat_.sounds().begin(), cat_.sounds().end(), [&](const cat::SoundRec& s) {
                return s.key == k && std::find(g.files.begin(), g.files.end(), s.file) != g.files.end();
            });
            if (!has) continue;
        }
        QVariantList files;
        QString name;
        qint64 size = 0;
        for (int id : g.files) {
            const auto* f = cat_.file(id);
            if (!f) continue;
            const auto* p = cat_.package(f->package);
            if (name.isEmpty()) name = QFileInfo(q(f->archived)).fileName();
            size = qint64(f->size);
            files << QVariantMap{{"id", id}, {"package", p ? q(p->name) : QString()}, {"path", q(f->archived)},
                                 {"original", q(f->original)}, {"keep", id == g.keep}};
        }
        out << QVariantMap{{"hash", q(g.hash)}, {"name", name}, {"size", size}, {"files", files}};
    }
    return out;
}

QVariantMap CatalogController::consolidate(const QVariantList& fileIds) {
    QVariantMap res;
    if (busy_ || importing_ || fileIds.isEmpty()) return res;
    std::vector<int> ids;
    for (const auto& v : fileIds) ids.push_back(v.toInt());
    // Di ogni gruppo deve restare almeno un file: se la scelta li prende tutti, si tiene quello proposto
    for (const auto& g : cat_.redundant())
        if (std::all_of(g.files.begin(), g.files.end(), [&](int id) { return std::find(ids.begin(), ids.end(), id) != ids.end(); }))
            std::erase(ids, g.keep);
    const auto trace = AppLog::begin(QStringLiteral("catalog"), QStringLiteral("consolidate"), {{QStringLiteral("files"), int(ids.size())}});
    try {
        const auto r = cat_.consolidate(ids, QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH:mm:ss")).toStdString());
        QStringList folders, errors;
        for (const auto& f : r.folders) folders << q(f);
        for (const auto& e : r.errors) errors << q(e);
        res = {{"files", r.files}, {"sounds", r.sounds}, {"packages", r.packages}, {"moved", r.moved},
               {"folders", folders}, {"errors", errors}, {"batch", q(r.batch)}};
        if (package_ && !cat_.package(package_)) package_ = 0;
        lastResult_ = tr("%n catalogue entry(ies) taken out, in the bin", "", r.files) +
                      (r.packages ? tr("; %n package(s) left empty removed", "", r.packages) : QString()) +
                      (folders.isEmpty() ? QString() : tr("; empty folders: %1").arg(folders.join(QStringLiteral(", ")))) + QLatin1Char('.');
        AppLog::end(trace, QStringLiteral("catalog"), QStringLiteral("consolidate"), errors.isEmpty(), errors.isEmpty() ? QString() : QStringLiteral("catalog.consolidate_partial"));
        AppLog::event(AppLog::Level::Info, QStringLiteral("catalog"), QStringLiteral("consolidate.result"),
                      {{QStringLiteral("files"), r.files}, {QStringLiteral("sounds"), r.sounds}, {QStringLiteral("packages"), r.packages},
                       {QStringLiteral("moved"), r.moved}, {QStringLiteral("folders"), int(folders.size())}, {QStringLiteral("batch"), q(r.batch)}});
    } catch (const std::exception&) {
        lastResult_ = tr("The catalogue could not be consolidated.");
        AppLog::end(trace, QStringLiteral("catalog"), QStringLiteral("consolidate"), false, QStringLiteral("catalog.consolidate_failed"));
    }
    rebuild();
    emit resultChanged();
    emit message(lastResult_);
    emit trashChanged();
    return res;
}

QVariantList CatalogController::trashBatches() const {
    QVariantList out;
    for (const auto& b : cat_.trash()) {
        const QDate d = QDate::fromString(q(b.date), Qt::ISODate);
        QStringList paths;
        for (const auto& p : b.paths) paths << q(p);
        out << QVariantMap{{"id", q(b.id)}, {"date", d.isValid() ? QLocale().toString(d, QLocale::ShortFormat) : q(b.date)},
                           {"expires", d.isValid() ? QLocale().toString(d.addDays(trashDays()), QLocale::ShortFormat) : QString()},
                           {"files", b.files}, {"sounds", b.sounds}, {"packages", b.packages}, {"moved", b.moved},
                           {"size", double(b.bytes)}, {"paths", paths}};
    }
    return out;
}

void CatalogController::restoreTrash(const QString& id) {
    if (busy_ || importing_) return;
    try {
        const auto r = cat_.restore(id.toStdString());
        if (r.errors.empty()) {
            lastResult_ = tr("%n file(s) are back in the catalogue.", "", r.files);
        } else {
            QStringList e;
            for (const auto& x : r.errors) e << q(x);
            lastResult_ = tr("Some files could not go back, because a different file is now in their place: %1. They stay in the bin.").arg(e.join(QStringLiteral(", ")));
        }
        AppLog::event(r.errors.empty() ? AppLog::Level::Info : AppLog::Level::Warning, QStringLiteral("catalog"), QStringLiteral("trash.restored"),
                      {{QStringLiteral("batch"), id}, {QStringLiteral("files"), r.files}, {QStringLiteral("errors"), int(r.errors.size())}});
    } catch (const std::exception&) {
        lastResult_ = tr("The files could not be put back.");
    }
    rebuild();
    emit resultChanged();
    emit message(lastResult_);
    emit trashChanged();
}

void CatalogController::emptyTrash() {
    if (busy_) return;
    cat_.empty_trash();
    AppLog::event(AppLog::Level::Info, QStringLiteral("catalog"), QStringLiteral("trash.emptied"), {});
    lastResult_ = tr("The catalogue bin is empty.");
    emit resultChanged();
    emit message(lastResult_);
    emit trashChanged();
}

// ---- File identici nella cartella da importare (ARC-79, 16/12/2026) ----

QVariantList CatalogController::sourceDuplicates() const {
    QVariantList out, unselected;  // prima i gruppi che si importano, poi quelli senza file scelti (MIDI, audio)
    if (!proposal_) return out;
    for (const auto& g : cat::source_duplicates(*proposal_)) {
        QVariantList files;
        bool any = false;
        for (int i : g.files) {
            const auto& f = proposal_->files[std::size_t(i)];
            const auto& pk = proposal_->packages[std::size_t(f.package)];
            files << QVariantMap{{"index", i}, {"package", q(pk.name)}, {"packageIncluded", pk.include}, {"rel", q(f.rel)},
                                 {"include", f.include}, {"keep", i == g.keep}};
            any = any || f.include;
        }
        const auto& first = proposal_->files[std::size_t(g.files.front())];
        (any ? out : unselected) << QVariantMap{{"name", QFileInfo(q(first.rel)).fileName()}, {"size", double(first.size)},
                                                {"files", files}, {"selected", any}};
    }
    return out + unselected;
}

int CatalogController::sourceDuplicateGroups() const {
    if (!proposal_) return 0;
    int n = 0;
    for (const auto& g : cat::source_duplicates(*proposal_))
        n += std::any_of(g.files.begin(), g.files.end(), [&](int i) { return proposal_->files[std::size_t(i)].include; });
    return n;
}

void CatalogController::proposeDuplicates(bool oneEach) {
    if (!proposal_) return;
    if (oneEach) {
        cat::preselect_duplicates(*proposal_);
    } else {
        for (const auto& g : cat::source_duplicates(*proposal_))
            for (int i : g.files) proposal_->files[std::size_t(i)].include = true;
    }
    emit proposalChanged();
}
