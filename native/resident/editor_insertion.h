#pragma once
// For an editor host that already owns its Qt objects and can authorize an
// edit. The host serializes requests and keeps the original journal and lease.
#include "endpoint.h"
#include "../rm2_3_28_0_172/reader_insertion_post_order.h"
#include <algorithm>
#include <chrono>

namespace remarkable::resident {
class EditorInsertion final : public QObject {
public:
    using Clock = std::chrono::steady_clock;
    using Permit = std::function<bool()>;
    using Action = reader_selected::ValidatedSourceAction;
    // Supply the current document only inside the synchronous action. The
    // second read must resolve the selection again, after the callback.
    using Read = std::function<reader_selected::Observation(const Permit &, int, const Action &)>;
    struct View {
        QPointer<QQmlEngine> engine;
        Read read;

        static View fromWindow(QQuickWindow *window, QObject *controller) {
            const QPointer<QQuickWindow> view(window);
            const QPointer<QObject> owner(controller);
            const QPointer<QQmlEngine> context = window ? qmlEngine(window) : nullptr;
            return {context,
                [view, owner, context](const Permit &allowed, int ms, const Action &action) {
                    if (!view || !owner || !context || qmlEngine(view) != context) return reader_selected::Observation{};
                    return reader_selected::observeWithCreationController(view, owner, allowed, ms, {}, action);
                }};
        }
    };
    explicit EditorInsertion(QObject *parent = nullptr) : QObject(parent) {}

    // One instance per admitted InsertAfter. False means no dispatch. Once
    // started, loss of completion has the same unknown outcome as a lost reply.
    bool submit(View view, Endpoint &endpoint, Endpoint::Lease lease, Permit permit) {
        using Witness = reader_joined_creation::Witness;
        if (!endpoint.admits(lease)) return false;
        const auto &frame = lease->request();
        const auto deadline = lease->deadline();
        const QPointer<Endpoint> peer(&endpoint);
        auto *app = qobject_cast<QGuiApplication *>(QCoreApplication::instance());
        if (!app || QThread::currentThread() != app->thread() || thread() != app->thread() ||
            started_ || !view.engine || !view.read || !permit || frame.message != 2 ||
            frame.kind != 1 || !validId(frame.operation) || !validId(frame.target) ||
            frame.facts.order.size() > 16 || !validFacts(frame.facts)) return false;

        const auto uuid = [](const Id &id) { return QUuid::fromRfc4122(id).toString(QUuid::WithoutBraces); };
        reader_joined_creation::Request request;
        request.documentId = uuid(frame.facts.document);
        request.sourcePageId = uuid(frame.facts.page);
        request.targetPageId = uuid(frame.target);
        for (const auto &id : frame.facts.order) request.expectedPages.append(uuid(id));
        request.sourceIndex = request.expectedPages.indexOf(request.sourcePageId);
        if (!request.valid()) return false;

        started_ = true;
        const QPointer<Witness> witness = new Witness(this);
        const auto remaining = [deadline] {
            const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(deadline - Clock::now());
            return int(std::clamp<qint64>(ms.count(), 0, reader_selected::MaxObservationMs));
        };
        const Permit live = [witness, engine = view.engine, peer, lease, permit = std::move(permit)] {
            return witness && engine && peer && lease->active() && permit() &&
                   witness && engine && peer && lease->active() && !QCoreApplication::closingDown();
        };
        if (!live() || !witness->prepare(view.engine) || !live()) return false;

        connect(witness, &Witness::finished, witness,
            [witness, view, request, remaining, live, peer, lease] {
                const auto result = witness->snapshot();
                Frame reply;
                reply.kind = 4; // An attempted edit without matching evidence is indeterminate.
                if (!result.attempted) {
                    reply.kind = 3;
                    reply.rejection = 2;
                } else if (result.returnKnown && result.accepted && result.callbackCount == 1 &&
                           !result.unknown && !result.canceled && result.refusal.isEmpty() && live()) {
                    reader_insertion_post_order::Result order;
                    const auto sample = view.read(live, remaining(),
                        [&](QObject *, QObject *document, QObject *, const QVariant &id,
                            const reader_selected::Observation &selected, const Permit &guard) {
                            order = reader_insertion_post_order::observe(view.engine, document, id, request, selected, guard);
                        });
                    if (sample.observed && order.observed && live()) {
                        // InsertAfter identifies the inserted page. The caller still
                        // has to observe selection before navigating or writing.
                        reply.kind = 1;
                        reply.target = QUuid(request.targetPageId).toRfc4122();
                        reply.facts.document = QUuid(request.documentId).toRfc4122();
                        reply.facts.page = reply.target;
                        for (const auto &id : order.ids) reply.facts.order.push_back(QUuid(id).toRfc4122());
                    }
                }
                if (witness && peer) peer->finish(lease, std::move(reply));
            }, Qt::SingleShotConnection);

        bool submitted = false;
        const auto before = view.read(live, remaining(),
            [&](QObject *, QObject *document, QObject *controller, const QVariant &id,
                const reader_selected::Observation &source, const Permit &guard) {
                if (submitted || !live()) return;
                submitted = true;
                // A document getter can run host code before the final call.
                // Check the original peer after that code returns, even if Qt
                // has not delivered a disconnect event yet.
                const Permit authorized = [&] {
                    return guard && guard() && live() && peer->admits(lease);
                };
                witness->submit(controller, document, id, source, request, authorized, remaining());
            });
        if (witness && submitted && !before.observed) witness->cancel(QStringLiteral("source-lost"));
        return submitted;
    }

private:
    bool started_ = false;
};
} // namespace remarkable::resident
