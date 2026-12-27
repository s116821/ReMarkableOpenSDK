// Opt-in observation for the SDK's own Qt fixture. No tablet profile.
#include <QGenericPlugin>
#include <algorithm>
#include <chrono>
#include <memory>
#include <utility>
#include "../resident/activation.h"
#include "../resident/loaded_artifact.h"
#include "../rm2_3_28_0_172/order_observation.h"
#include "binding.h"

namespace remarkable::resident {
namespace {
class ObservationSession final : public QObject {
    std::unique_ptr<Activation> admission_;
    Endpoint endpoint_;

    void dispatch(Endpoint::Lease lease) {
        const QPointer<ObservationSession> self(this);
        const auto admitted = [self, lease] {
            return self && self->admission_->directoryCurrent() && self->endpoint_.admits(lease);
        };
        const auto reject = [&](quint8 reason) {
            if (!admitted()) return;
            Frame reply;
            reply.kind = 3;
            reply.rejection = reason;
            self->endpoint_.finish(lease, std::move(reply));
        };
        if (!admitted()) return;
        // Reject every other operation before even resolving the focused scene.
        if (lease->request().message != 2 || lease->request().kind != 0) return reject(0);

        const QPointer<QQuickWindow> window = qobject_cast<QQuickWindow *>(QGuiApplication::focusWindow());
        const QPointer<QQmlEngine> engine = window ? qmlEngine(window) : nullptr;
        const auto live = [self, lease, window, engine] {
            return self && lease->active() && window && engine && !QCoreApplication::closingDown() &&
                   QGuiApplication::focusWindow() == window && window->isActive() && window->isVisible() &&
                   qmlEngine(window) == engine && self->admission_->directoryCurrent();
        };
        if (!live()) return reject(3);
        const auto remaining = std::chrono::duration_cast<std::chrono::milliseconds>(
            lease->deadline() - std::chrono::steady_clock::now());
        if (remaining.count() < 1) return reject(3);
        const int budget = int(std::min<qint64>(remaining.count(), reader_selected::MaxObservationMs));
        rm2_3_28_0_172::OrderObservation order;
        // Read the complete order inside the selected scene's notification guard.
        // Only the copied facts survive this synchronous callback.
        const auto sample = reader_selected::observeCreationJoin(window, live, budget, {},
            [&](QObject *, QObject *document, QObject *, const QVariant &id,
                const reader_selected::Observation &selected, const std::function<bool()> &guard) {
                order = rm2_3_28_0_172::observeOrder(engine, document, id, selected, guard,
                                                     reader_order::Profile::Editor);
            });
        if (!admitted()) return;
        if (!sample.observed || !sample.creationJoinObserved || !order.observed || !live()) return reject(3);
        self->endpoint_.finish(lease,
            rm2_3_28_0_172::observationReply(lease->request(), std::move(order.facts)));
    }

public:
    explicit ObservationSession(std::unique_ptr<Activation> admission)
        : admission_(std::move(admission)), endpoint_(admission_->config(),
            [this](Endpoint::Lease lease) { dispatch(std::move(lease)); }) {}

    bool start() { return admission_->directoryCurrent() && endpoint_.start(); }
};

void observationIdentity() {}
} // namespace

class ObservationPlugin final : public QGenericPlugin {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID QGenericPluginFactoryInterface_iid FILE "keys.json")
    bool claimed_ = false;

public:
    QObject *create(const QString &key, const QString &directory) override {
        if (claimed_ || key != QStringLiteral("buddyobserve") || !directory.startsWith('/') ||
            !qGuiApp || QThread::currentThread() != qGuiApp->thread() || QCoreApplication::closingDown() ||
            qstrcmp(qVersion(), QT_VERSION_STR) != 0) return nullptr;
        QFile executable(QStringLiteral("/proc/self/exe"));
        QCryptographicHash hash(QCryptographicHash::Sha256);
        if (!executable.open(QIODevice::ReadOnly) || !hash.addData(&executable) ||
            hash.result().toHex() != binding::editor) return nullptr;
        const ArtifactDigests expected{QByteArray::fromHex(binding::profile), hash.result(),
            loadedArtifactDigest(reinterpret_cast<const void *>(&observationIdentity))};
        auto admission = Activation::claim(directory, expected);
        if (!admission) return nullptr;
        claimed_ = true;
        auto session = std::make_unique<ObservationSession>(std::move(admission));
        if (!session->start()) return nullptr;
        return session.release(); // Qt owns the generic plugin instance.
    }
};
} // namespace remarkable::resident

#include "plugin.moc"
