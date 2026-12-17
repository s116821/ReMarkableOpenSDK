// Explicit Qt generic plugin for a single supervised Reader session.
#include <QGenericPlugin>
#include "../resident/activation.h"
#include "../resident/editor_insertion.h"
#include "../resident/loaded_artifact.h"
#include "binding.h"

namespace remarkable::resident {
namespace {
class EditorSession final : public QObject {
    std::unique_ptr<Activation> admission_;
    Endpoint endpoint_;
    std::unique_ptr<EditorInsertion> edit_;

    void dispatch(Endpoint::Lease lease) {
        const auto reject = [&](quint8 reason, const char *stage) {
            std::fprintf(stderr, "Buddy editor refused: %s\n", stage);
            Frame reply;
            reply.kind = 3;
            reply.rejection = reason;
            endpoint_.finish(lease, std::move(reply));
        };
        if (!admission_->directoryCurrent()) return reject(3, "session-directory");
        if (!endpoint_.admits(lease)) return reject(3, "peer");
        const auto allowed = [host = QPointer<EditorSession>(this)] {
            return host && !QCoreApplication::closingDown();
        };
        if (lease->request().kind == 1) {
            if (edit_ && edit_->unresolved()) return reject(4, "unresolved-edit");
            edit_ = std::make_unique<EditorInsertion>();
            if (!edit_->handleActive(endpoint_, lease, allowed)) reject(3, "request-start");
        } else {
            EditorInsertion read;
            if (!read.handleActive(endpoint_, lease, allowed)) reject(3, "request-start");
        }
    }

public:
    explicit EditorSession(std::unique_ptr<Activation> admission)
        : admission_(std::move(admission)), endpoint_(admission_->config(),
            [this](Endpoint::Lease lease) { dispatch(std::move(lease)); }) {}
    bool start() { return admission_->directoryCurrent() && endpoint_.start(); }
};

void pluginIdentity() {}
} // namespace

class ReaderEditorPlugin final : public QGenericPlugin {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID QGenericPluginFactoryInterface_iid FILE "keys.json")
    bool claimed_ = false;

public:
    QObject *create(const QString &key, const QString &directory) override {
        if (claimed_ || key != QStringLiteral("buddyeditor") || !directory.startsWith('/') ||
            !qGuiApp || QThread::currentThread() != qGuiApp->thread() ||
            qstrcmp(qVersion(), QT_VERSION_STR) != 0) return nullptr;
        // The build binds the editor separately from the supervisor's request.
        // Read the running executable once, never on the gesture path.
        QFile executable(QStringLiteral("/proc/self/exe"));
        QCryptographicHash hash(QCryptographicHash::Sha256);
        if (!executable.open(QIODevice::ReadOnly) || !hash.addData(&executable) ||
            hash.result().toHex() != binding::editor) return nullptr;
        ArtifactDigests expected{QByteArray::fromHex(binding::profile), hash.result(),
            loadedArtifactDigest(reinterpret_cast<const void *>(&pluginIdentity))};
        auto admission = Activation::claim(directory, expected);
        if (!admission) return nullptr;
        claimed_ = true;
        auto session = std::make_unique<EditorSession>(std::move(admission));
        if (!session->start()) return nullptr;
        return session.release(); // Qt owns the returned generic plugin instance.
    }
};
} // namespace remarkable::resident

#include "plugin.moc"
