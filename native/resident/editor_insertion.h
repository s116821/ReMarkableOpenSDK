#pragma once
// For an editor host that already owns its Qt objects and can authorize an
// edit. The host serializes requests and keeps the original journal and lease.
#include "endpoint.h"
#include "../rm2_3_28_0_172/reader_source_capture.h"
#include "../rm2_3_28_0_172/window_visual_capture.h"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <unistd.h>

namespace remarkable::resident {
// GUI thread only, after publishing the refusal. Use only SDK labels here.
// Limit the supervised editor log even if a client keeps requesting a read.
inline void reportEditorRefusal(const char *stage, const char *selection = "-", const char *order = "-",
                                int budget = 0, int remaining = 0) noexcept {
    static unsigned reports = 0;
    if (reports >= 64) return;
    ++reports;
    char line[256];
    const int count = std::snprintf(line, sizeof line,
        "Buddy editor refused: stage=%s selection=%s order=%s budget_ms=%d remaining_ms=%d\n",
        stage, selection, order, budget, remaining);
    if (count > 0 && count < int(sizeof line)) {
        const auto ignored = ::write(STDERR_FILENO, line, size_t(count));
        (void)ignored;
    }
}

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

    // Keep an unconfirmed edit across client disconnects. An observation
    // can establish presence, but cannot authorize a second submission.
    bool unresolved() const { return unresolved_; }

    // One job per authenticated request. True means the handler owns the
    // reply, not that the edit succeeded. The host retains its journal and
    // supplies fresh permission for this specific operation.
    bool handleActive(Endpoint &endpoint, Endpoint::Lease lease, Permit permit) {
        if (!begin(endpoint, lease)) return false;
        const QPointer<Endpoint> peer(&endpoint);
        const auto reject = [peer, lease](quint8 reason) {
            Frame reply;
            reply.kind = 3;
            reply.rejection = reason;
            if (peer) peer->finish(lease, std::move(reply));
            return true;
        };
        const auto &frame = lease->request();
        if (frame.message != 2 || (frame.kind > 2 && frame.kind != 5 && frame.kind != 6)) return reject(0);

        // Resolve the controller on the focused window's own engine for
        // each read. Do not carry a borrowed document through the callback.
        const QPointer<QQuickWindow> window(qobject_cast<QQuickWindow *>(QGuiApplication::focusWindow()));
        const QPointer<QQmlEngine> engine = window ? qmlEngine(window) : nullptr;
        if (!window || !engine || !permit) {
            const char *stage = !window ? "focus-window" : !engine ? "qml-engine" : "permission";
            reject(3);
            reportEditorRefusal(stage);
            return true;
        }
        // The host's permission check may itself replace the active view.
        permit = [window, engine, allowed = std::move(permit)] {
            return allowed() && window && engine && !QCoreApplication::closingDown() &&
                   QGuiApplication::focusWindow() == window && window->isActive() &&
                   window->isVisible() && qmlEngine(window) == engine;
        };
        if (frame.kind == 5 || frame.kind == 6) {
            const int ms = remainingMs(lease->deadline());
            const Permit live = [peer, lease, permit] {
                return peer && lease->active() && permit() && peer && lease->active();
            };
            if (ms < 1 || !live()) return reject(3);
            using namespace rm2_3_28_0_172;
            auto reply = frame.kind == 5
                ? captureReply(captureSource<reader_order::Profile::Editor>(window, frame.facts, live, ms))
                : captureVisual(window, live, ms);
            if (peer && peer->admits(lease)) peer->finish(lease, std::move(reply));
            return true;
        }
        const View view{engine, [window, engine](const Permit &allowed, int ms, const Action &action) {
            if (!window || !engine || qmlEngine(window) != engine) return reader_selected::Observation{};
            return reader_selected::observeCreationJoin(window, allowed, ms, {}, action);
        }};
        if (frame.kind == 1) {
            if (!insert(view, endpoint, lease, std::move(permit), reader_order::Profile::Editor)) return reject(3);
            return true;
        }

        const QPointer<EditorInsertion> self(this);
        const Permit live = [self, peer, lease, permit = std::move(permit)] {
            return self && peer && lease->active() && permit() && self && peer && lease->active();
        };
        rm2_3_28_0_172::OrderObservation order;
        const int budget = remainingMs(lease->deadline());
        const auto sample = view.read(live, budget,
            [&](QObject *, QObject *document, QObject *, const QVariant &id,
                const reader_selected::Observation &selected, const Permit &guard) {
                order = rm2_3_28_0_172::observeOrder(engine, document, id, selected, guard,
                                                     reader_order::Profile::Editor);
            });
        // observeOrder checks permission under the selection guard. Calling
        // host code after that guard expires could change the selected page.
        if (!sample.observed || !sample.creationJoinObserved || !order.observed ||
            !self || !peer || !peer->admits(lease)) {
            // Local diagnostics only. Both observers supply fixed refusal codes.
            // Keep the wire rejection and never log page data or object identities.
            const char *stage = !sample.observed ? sample.refusalStage :
                !sample.creationJoinObserved ? "document-join" : !order.observed ? "order" : "lease";
            const int remaining = remainingMs(lease->deadline());
            reject(3);
            reportEditorRefusal(stage, sample.refusal.isEmpty() ? "-" : qPrintable(sample.refusal),
                                order.refusal.isEmpty() ? "-" : qPrintable(order.refusal), budget, remaining);
            return true;
        }
        peer->finish(lease, rm2_3_28_0_172::observationReply(frame, std::move(order.facts)));
        return true;
    }

    // One instance per admitted InsertAfter. False means no dispatch. Once
    // started, loss of completion has the same unknown outcome as a lost reply.
    bool submit(View view, Endpoint &endpoint, Endpoint::Lease lease, Permit permit) {
        if (!begin(endpoint, lease)) return false;
        return insert(std::move(view), endpoint, std::move(lease), std::move(permit));
    }

private:
    bool started_ = false;
    bool unresolved_ = false;

    bool begin(Endpoint &endpoint, const Endpoint::Lease &lease) {
        if (!endpoint.admits(lease)) return false;
        auto *app = qobject_cast<QGuiApplication *>(QCoreApplication::instance());
        if (!app || QThread::currentThread() != app->thread() || thread() != app->thread() ||
            started_ || QCoreApplication::closingDown()) return false;
        started_ = true;
        return true;
    }

    static int remainingMs(Clock::time_point deadline) {
        const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(deadline - Clock::now());
        return int(std::clamp<qint64>(ms.count(), 0, reader_selected::MaxObservationMs));
    }

    bool insert(View view, Endpoint &endpoint, Endpoint::Lease lease, Permit permit,
                reader_order::Profile profile = reader_order::Profile::Legacy) {
        using Witness = reader_joined_creation::Witness;
        const auto &frame = lease->request();
        const QPointer<Endpoint> peer(&endpoint);
        if (!view.engine || !view.read || !permit || frame.message != 2 ||
            frame.kind != 1 || !validId(frame.operation) || !validId(frame.target) ||
            frame.facts.order.size() > std::size_t(reader_order::originalLimit(profile)) || !validFacts(frame.facts)) return false;

        const auto uuid = [](const Id &id) { return QUuid::fromRfc4122(id).toString(QUuid::WithoutBraces); };
        reader_joined_creation::Request request;
        request.profile = profile;
        request.documentId = uuid(frame.facts.document);
        request.sourcePageId = uuid(frame.facts.page);
        request.targetPageId = uuid(frame.target);
        for (const auto &id : frame.facts.order) request.expectedPages.append(uuid(id));
        request.sourceIndex = request.expectedPages.indexOf(request.sourcePageId);
        if (!request.valid()) return false;

        const QPointer<Witness> witness = new Witness(this);
        const auto remaining = [deadline = lease->deadline()] { return remainingMs(deadline); };
        const Permit live = [witness, engine = view.engine, peer, lease, permit = std::move(permit)] {
            return witness && engine && peer && lease->active() && permit() &&
                   witness && engine && peer && lease->active() && !QCoreApplication::closingDown();
        };
        if (!live() || !witness->prepare(view.engine) || !live()) return false;

        connect(witness, &Witness::finished, witness,
            [self = QPointer<EditorInsertion>(this), witness, view, request, remaining, live, peer, lease] {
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
                const bool known = reply.kind != 4;
                const bool sent = witness && peer && peer->finish(lease, std::move(reply));
                if (self && (!result.attempted || (known && sent))) self->unresolved_ = false;
            }, Qt::SingleShotConnection);

        bool submitted = false;
        const auto before = view.read(live, remaining(),
            [&](QObject *, QObject *document, QObject *controller, const QVariant &id,
                const reader_selected::Observation &source, const Permit &guard) {
                if (submitted || !live()) return;
                submitted = true;
                unresolved_ = true;
                // A document getter can run host code before the final call.
                // Check the original peer after that code returns, even if Qt
                // has not delivered a disconnect event yet.
                const Permit authorized = [&] {
                    return live() && guard && guard() && witness && peer && peer->admits(lease);
                };
                witness->submit(controller, document, id, source, request, authorized, remaining());
            });
        if (witness && submitted && !before.observed) witness->cancel(QStringLiteral("source-lost"));
        return submitted;
    }
};
} // namespace remarkable::resident
