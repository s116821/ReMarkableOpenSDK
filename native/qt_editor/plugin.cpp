// Explicit Qt generic plugin for a single supervised Reader session.
#include <QFontMetricsF>
#include <QGenericPlugin>
#include <QHash>
#include <QPainter>
#include <QQuickPaintedItem>
#include <QRect>
#include <QSet>
#include <chrono>
#include <cmath>
#include <memory>
#include <optional>
#include <utility>
#include "../resident/activation.h"
#include "../resident/editor_insertion.h"
#include "../resident/loaded_artifact.h"
#include "binding.h"
#include "focused_submission.h"

namespace remarkable::resident {
namespace {
QString utf8(const QByteArray &bytes) {
    QStringDecoder decode(QStringDecoder::Utf8, QStringDecoder::Flag::ConvertInitialBom);
    return decode(bytes);
}

// Owned by one authenticated connection. No field is queried for draft text
// until the configured action reaches the selected scene.
class SelectedDraft final : public QObject, public std::enable_shared_from_this<SelectedDraft> {
    Q_OBJECT
    QPointer<Endpoint> endpoint_;
    Endpoint::Lease wait_, ack_;
    QPointer<QQuickWindow> window_;
    QPointer<QQuickItem> field_;
    std::shared_ptr<FocusedSubmission> listener_;
    Id issued_;
    QByteArray preservedDigest_;
    bool expired_ = false;

    bool live() const {
        return !expired_ && endpoint_ && window_ && window_->isActive() && window_->isVisible() &&
            QGuiApplication::focusWindow() == window_ &&
            (ack_ ? endpoint_->admits(ack_) && endpoint_->sameConnection(wait_)
                  : endpoint_->waitingFor(wait_));
    }
    void onSelected(QPointer<QQuickItem> item, const FocusedSubmission::Action &action) {
        if (!item || item != field_ || !live()) return;
        // Removing a visual child can itself change the selected scene.
        emit endPresentation();
        if (!item || item != field_ || !live()) return;
        const auto sample = reader_selected::observeCreationJoin(window_, [this] { return live(); },
            reader_selected::MaxObservationMs, {},
            [&](QObject *, QObject *, QObject *, const QVariant &,
                const reader_selected::Observation &page, const std::function<bool()> &guard) {
                if (matches(page) && guard() && field_ == item) action(guard);
            }, item);
        if (!sample.observed) reportEditorRefusal("draft-scene");
    }
    bool matches(const reader_selected::Observation &sample) const {
        const auto &facts = wait_->request().facts;
        return QUuid(sample.documentId).toRfc4122() == facts.document &&
               QUuid(sample.pageId).toRfc4122() == facts.page;
    }
    void focusChanged() {
        if (expired_ || !endpoint_ || !issued_.isEmpty() || !window_ || !endpoint_->waitingFor(wait_)) return;
        const auto keep = shared_from_this();
        listener_.reset();
        field_ = window_->activeFocusItem();
        if (!field_ || field_->metaObject()->indexOfProperty("textDocument") < 0) return;
        const QPointer<QQuickItem> item = field_;
        const auto &config = wait_->request().draft;
        const auto key = config.key ? QKeyCombination::fromCombined(int(config.key)) : QKeyCombination{};
        FocusedSubmission::Binding binding{utf8(config.before), utf8(config.after), key, utf8(config.commit),
            [this, item] { return item && field_ == item && live(); }};
        binding.preservedDigest = preservedDigest_;
        if (wait_->request().kind == 14) {
            binding.replacement = FocusedSubmission::Replacement{
                utf8(config.after.left(config.replaceStart)),
                utf8(config.after.mid(config.replaceStart, config.replaceEnd - config.replaceStart)),
                utf8(config.after.mid(config.replaceEnd))};
        }
        auto publish = [this](FocusedSubmission::Draft draft) {
            Frame result;
            result.kind = draft.replacement ? 17 : 12;
            result.draft.id = draft.operation.toRfc4122();
            result.draft.revision = quint32(draft.revision);
            result.draft.text = draft.text.toUtf8();
            if (draft.replacement) expired_ = true;
            else {
                issued_ = result.draft.id;
                preservedDigest_ = FocusedSubmission::draftDigest(result.draft.text);
            }
            if (!endpoint_->submitDraft(wait_, std::move(result))) expired_ = true;
        };
        auto scoped = [owner = weak_from_this(), item](const FocusedSubmission::Action &action) {
            if (auto self = owner.lock()) {
                const auto fieldLease = self->listener_;
                self->onSelected(item, action);
            }
        };
        onSelected(item, [&](const FocusedSubmission::Guard &) {
            // TextEdit can create its textDocument wrapper on first access. That
            // changes Qt's event generation. Attaching the filter grants no edit
            // authority. Capture and clear each join the selected scene afresh.
            auto candidate = std::make_shared<FocusedSubmission>(*item, std::move(binding),
                                                                 std::move(publish), std::move(scoped));
            if (item && field_ == item && live() && window_->activeFocusItem() == item)
                listener_ = std::move(candidate);
        });
    }

signals:
    void endPresentation();

private slots:
    void expire() {
        if (expired_) return;
        expired_ = true;
        if (endpoint_ && endpoint_->waitingFor(wait_)) {
            const auto keep = shared_from_this();
            emit endPresentation();
            if (!endpoint_ || !endpoint_->waitingFor(wait_)) return;
            Frame refusal;
            refusal.kind = 3;
            refusal.rejection = 3;
            endpoint_->submitDraft(wait_, std::move(refusal));
        }
    }

public:
    SelectedDraft(Endpoint &endpoint, Endpoint::Lease lease, QObject *parent, QByteArray preservedDigest)
        : endpoint_(&endpoint), wait_(std::move(lease)),
          window_(qobject_cast<QQuickWindow *>(QGuiApplication::focusWindow())),
          preservedDigest_(std::move(preservedDigest)) {
        connect(parent, &QObject::destroyed, this, &SelectedDraft::expire);
    }

    bool start() {
        if (!window_) return false;
        bool bound = false;
        const auto sample = reader_selected::observeCreationJoin(window_, [this] {
            return !expired_ && endpoint_ && endpoint_->admits(wait_);
        }, reader_selected::MaxObservationMs, {},
        [&](QObject *reader, QObject *doc, QObject *, const QVariant &,
            const reader_selected::Observation &page, const std::function<bool()> &guard) {
            if (!matches(page) || !guard()) return;
            const auto slot = metaObject()->method(metaObject()->indexOfSlot("expire()"));
            for (const char *name : {"document", "currentPageId"}) {
                const auto *meta = reader->metaObject();
                const auto property = meta->property(meta->indexOfProperty(name));
                if (!property.hasNotifySignal() ||
                    !connect(reader, property.notifySignal(), this, slot, Qt::DirectConnection)) return;
            }
            connect(reader, &QObject::destroyed, this, &SelectedDraft::expire);
            connect(doc, &QObject::destroyed, this, &SelectedDraft::expire);
            bound = guard();
        });
        if (!bound || !sample.observed || !window_ || expired_ || !endpoint_->waitForDraft(wait_)) return false;
        connect(window_, &QObject::destroyed, this, &SelectedDraft::expire);
        connect(window_, &QQuickWindow::activeFocusItemChanged, this, &SelectedDraft::focusChanged);
        focusChanged();
        qInfo("Buddy editor accepted the page subscription (field %s)", listener_ ? "attached" : "pending");
        return true;
    }
    const Frame &subscription() const { return wait_->request(); }
    bool pending() const {
        return endpoint_ && endpoint_->sameConnection(wait_) && (!expired_ || !issued_.isEmpty());
    }
    bool owns(const Endpoint::Lease &lease) const {
        return endpoint_->sameConnection(wait_) && validId(issued_) && lease->request().draft.id == issued_;
    }
    const QByteArray &issuedDigest() const { return preservedDigest_; }
    FocusedSubmission::Result acknowledge(const Endpoint::Lease &lease) {
        ack_ = lease;
        const auto id = QUuid::fromRfc4122(issued_);
        issued_.clear();
        using Result = FocusedSubmission::Result;
        auto outcome = listener_ ? listener_->acknowledge(id, lease->request().draft.retained)
                                 : Result::Preserved;
        if (outcome == Result::Cleared) {
            // Removing text can legitimately invalidate the pre-edit epoch.
            // Verify ownership again with a fresh sample after it unwinds.
            outcome = Result::Unknown;
            onSelected(field_, [&](const FocusedSubmission::Guard &guard) {
                if (guard()) outcome = Result::Cleared;
            });
        }
        expired_ = true;
        Frame reply;
        reply.kind = outcome == FocusedSubmission::Result::Cleared ? 14 :
                     outcome == FocusedSubmission::Result::Preserved ? 13 : 4;
        if (endpoint_) endpoint_->finish(lease, std::move(reply));
        return outcome;
    }
};

bool matchesText(const QPointer<QQuickItem> &field, const QString &expected) {
    if (!field || field->property("readOnly") != QVariant(false)) return false;
    if (!field || field->property("inputMethodComposing") != QVariant(false)) return false;
    bool valid = false;
    const int format = field->property("textFormat").toInt(&valid);
    if (!field || !valid || format != Qt::PlainText) return false;
    const auto start = field->property("selectionStart");
    if (!field || !start.isValid() || start != field->property("selectionEnd")) return false;
    return field && field->property("text").toString() == expected;
}

// The request uses raster coordinates. Only accept a unit-scale, integral
// translation from that raster to the previous controller's portrait bounds.
std::optional<std::vector<InkRect>> previousInk(QQuickWindow *window, const Frame &request,
                                                const std::function<bool()> &live) {
    std::optional<std::vector<InkRect>> result;
    const auto sample = reader_selected::observeCreationJoin(window, live,
        reader_selected::MaxObservationMs, {}, {}, nullptr, {},
        [&](QObject *controller, const QString &previousId, const reader_selected::Observation &page,
            const std::function<bool()> &guard) {
            QPointer<QObject> source(controller);
            if (QUuid(page.documentId).toRfc4122() != request.facts.document ||
                QUuid(page.pageId).toRfc4122() != request.facts.page ||
                QUuid(previousId).toRfc4122() != request.target || !guard() || !source) return;
            const auto geometry = source->property("defaultPortraitBounds");
            if (!guard() || !source || geometry.metaType().id() != QMetaType::QRectF) return;
            const QRectF bounds = geometry.toRectF();
            if (bounds.width() != 1404 || bounds.height() != 1872 ||
                !std::isfinite(bounds.x()) || !std::isfinite(bounds.y()) ||
                std::abs(bounds.x()) > 1404 || std::abs(bounds.y()) > 1872 ||
                std::trunc(bounds.x()) != bounds.x() || std::trunc(bounds.y()) != bounds.y()) return;
            const QPoint origin = bounds.topLeft().toPoint();
            const QRect portrait(origin, QSize(1404, 1872));
            const auto &box = request.inkRegion;
            const QRect area = QRect(box.x, box.y, box.width, box.height).translated(origin);
            QList<QRect> lines;
            if (!QMetaObject::invokeMethod(source.data(), "getLineBoundingRectsToBeSelected", Qt::DirectConnection,
                    Q_RETURN_ARG(QList<QRect>, lines), Q_ARG(QRect, area)) ||
                !guard() || !source || lines.size() > qsizetype(MaxInkLines) ||
                source->property("defaultPortraitBounds") != geometry || !guard()) return;
            std::vector<InkRect> checked;
            checked.reserve(std::size_t(lines.size()));
            for (const auto &line : std::as_const(lines)) {
                if (!line.isValid() || !portrait.contains(line) || !area.intersects(line)) return;
                // Keep the whole footprint, including any part outside the query.
                const auto raster = line.translated(-origin);
                checked.push_back({quint16(raster.x()), quint16(raster.y()),
                                   quint16(raster.width()), quint16(raster.height())});
            }
            result = std::move(checked);
        });
    if (!sample.observed || !live()) return std::nullopt;
    return result;
}

// Render beside the first line without entering the editor's text or undo stack.
// No input filter, focus request, clipboard operation or animation is needed.
class PendingLabel final : public QQuickPaintedItem {
    Q_OBJECT
    QFont font_;
    QString label_ = QStringLiteral("Working\u2026");

    bool watch(QObject *object, const char *name) {
        const auto *meta = object->metaObject();
        const auto property = meta->property(meta->indexOfProperty(name));
        if (!property.isValid()) return false;
        if (property.isConstant()) return true;
        return property.hasNotifySignal() && connect(object, property.notifySignal(), this,
            metaObject()->method(metaObject()->indexOfSlot("retire()")));
    }

public slots:
    void retire() {
        if (retired_) return;
        retired_ = true;
        const QPointer<PendingLabel> label(this);
        setVisible(false);
        // The next request may inspect the same scene before deferred deletion.
        if (label) label->setParentItem(nullptr);
        if (label) label->deleteLater();
    }

public:
    void paint(QPainter *painter) override {
        painter->setFont(font_);
        painter->setPen(Qt::black);
        painter->drawText(boundingRect(), Qt::AlignCenter, label_);
    }

    bool prepare(const reader_selected::SelectedEditor &selected, QQuickWindow *window,
                 QObject *peer, const std::function<bool()> &guard, const char *&stage,
                 const DraftPayload *hint) {
        auto *field = selected.field;
        stage = "pending-heading";
        bool valid = false;
        if (field->property("textFormat").toInt(&valid) != Qt::PlainText || !valid || !guard()) return false;
        QString text;
        if (hint) {
            // Only advertise an empty, writable composer. Skip the text read when
            // the input contains a draft or the stored transcript has changed size.
            if (hint->key != quint32(Qt::Key_Return) || hint->commit != "\n" ||
                !hint->after.startsWith('\n') || field->property("readOnly") != QVariant(false) ||
                !guard() || field->property("inputMethodComposing") != QVariant(false) || !guard())
                return false;
            const auto prefix = utf8(hint->before);
            const auto suffix = utf8(hint->after);
            if (prefix.size() < 2 || prefix.size() > 129 ||
                prefix.indexOf(QLatin1Char('\n')) != prefix.size() - 1 ||
                field->property("length").toInt(&valid) != prefix.size() + suffix.size() ||
                !valid || !guard()) return false;
            text = field->property("text").toString();
            if (!guard() || text != prefix + suffix) return false;
            label_ = QStringLiteral("Type below \u00b7 Return to send");
        } else {
            text = field->property("text").toString();
        }
        const auto end = text.indexOf(QLatin1Char('\n'));
        if (end < 1 || end > 128 || text.left(end).trimmed().isEmpty() || !guard()) return false;
        const auto position = [&](int offset, QRectF &rect) {
            return QMetaObject::invokeMethod(field, "positionToRectangle", Qt::DirectConnection,
                Q_RETURN_ARG(QRectF, rect), Q_ARG(int, offset)) && guard();
        };
        stage = "pending-line";
        QRectF first, last;
        if (!position(0, first) || !position(int(end), last) || first.y() != last.y() ||
            !(last.x() > first.x()) || !(last.height() >= 8 && last.height() <= 256)) return false;
        font_ = field->property("font").value<QFont>();
        if (!guard()) return false;
        font_.setPixelSize(qRound(last.height() * 0.72));
        const QFontMetricsF metrics(font_);
        const QRectF slot(last.right() + last.height(), last.y(),
                          std::ceil(metrics.horizontalAdvance(label_)) + 4, last.height());
        stage = "pending-space";
        const QRectF viewport(QPointF{}, window->size());
        // TextEdit's boundingRect ends at the painted text. The free space
        // beside the heading is inside its layout, outside that ink bound.
        const QRectF layout(0, 0, field->width(), field->height());
        if (!layout.contains(slot) || !viewport.contains(field->mapRectToScene(slot)) ||
            !guard()) return false;
        for (auto *ancestor = field->parentItem(); ancestor; ancestor = ancestor->parentItem())
            if (ancestor->clip() && !ancestor->boundingRect().contains(field->mapRectToItem(ancestor, slot)))
                return false;
        stage = "pending-lifetime";
        for (auto *item : {selected.reader, selected.device, selected.scene, field}) {
            connect(item, &QObject::destroyed, this, &PendingLabel::retire);
            connect(item, &QQuickItem::visibleChanged, this, &PendingLabel::retire);
            connect(item, &QQuickItem::enabledChanged, this, &PendingLabel::retire);
            connect(item, &QQuickItem::parentChanged, this, &PendingLabel::retire);
            connect(item, &QQuickItem::windowChanged, this, &PendingLabel::retire);
        }
        if (!watch(selected.reader, "currentPageId") || !watch(selected.reader, "document") ||
            !watch(selected.device, "sceneView") || !watch(selected.scene, "pageId") ||
            !watch(field, "text") || !watch(field, "font")) return false;
        if (hint && (!watch(field, "readOnly") || !watch(field, "inputMethodComposing"))) return false;
        connect(field, &QQuickItem::widthChanged, this, &PendingLabel::retire);
        connect(window, &QWindow::activeChanged, this, &PendingLabel::retire);
        connect(window, &QWindow::widthChanged, this, &PendingLabel::retire);
        connect(window, &QWindow::heightChanged, this, &PendingLabel::retire);
        connect(peer, &QObject::destroyed, this, &PendingLabel::retire);
        if (auto *socket = qobject_cast<QLocalSocket *>(peer))
            connect(socket, &QLocalSocket::disconnected, this, &PendingLabel::retire);
        setObjectName(hint ? QStringLiteral("readerSubmitHint") : QStringLiteral("readerPendingLabel"));
        setAcceptedMouseButtons(Qt::NoButton);
        setAcceptTouchEvents(false);
        setPosition(slot.topLeft());
        setSize(slot.size());
        return guard();
    }

private:
    bool retired_ = false;
};

class EditorSession final : public QObject {
    std::unique_ptr<Activation> admission_;
    Endpoint endpoint_;
    std::unique_ptr<EditorInsertion> edit_;
    std::shared_ptr<SelectedDraft> draft_;
    QPointer<PendingLabel> pendingLabel_;

    void retirePending() {
        auto label = std::exchange(pendingLabel_, nullptr);
        if (label) label->retire();
    }

    bool showPending(const Endpoint::Lease &lease, const char *&stage) {
        const QPointer<EditorSession> self(this);
        const QPointer<QQuickWindow> window = qobject_cast<QQuickWindow *>(QGuiApplication::focusWindow());
        const QPointer<QObject> peer = endpoint_.connectionOwner(lease);
        const auto &request = lease->request();
        const bool waiting = request.kind == 17 || request.kind == 18;
        const auto live = [&] {
            return self && window && peer &&
                std::chrono::steady_clock::now() < lease->deadline() &&
                (waiting ? self->endpoint_.waitingFor(lease) : self->endpoint_.admits(lease));
        };
        if (!live()) return false;
        const auto &target = lease->request().facts;
        const auto sample = reader_selected::observeCreationJoin(window, live,
            reader_selected::MaxObservationMs, {}, {}, nullptr,
            [&](reader_selected::SelectedEditor selected, const reader_selected::Observation &page,
                const std::function<bool()> &guard) {
                if (QUuid(page.documentId).toRfc4122() != target.document ||
                    QUuid(page.pageId).toRfc4122() != target.page || !guard()) return;
                auto label = std::make_unique<PendingLabel>();
                if (!label->prepare(selected, window, peer, guard, stage,
                                    request.kind == 18 ? &request.draft : nullptr)) return;
                stage = "pending-attach";
                // Parenting changes the observed scene. Do it only after the final guard.
                QPointer<QQuickItem> field(selected.field);
                pendingLabel_ = label.release();
                pendingLabel_->setParent(peer);
                if (self && field && pendingLabel_) pendingLabel_->setParentItem(field);
            });
        return sample.observed && live() && pendingLabel_ && pendingLabel_->isVisible();
    }
    // A different transcript is not evidence that a prior edit was reconciled.
    QSet<QByteArray> unresolvedDrafts_;
    QHash<QByteArray, QByteArray> preservedDrafts_;
    static QByteArray boundary(const Frame &frame) {
        return QCryptographicHash::hash(frame.facts.document + frame.facts.page + frame.draft.before +
                                        '\0' + frame.draft.after, QCryptographicHash::Sha256);
    }

    void editText(const Endpoint::Lease &lease) {
        const auto &request = lease->request();
        const auto &draft = request.draft;
        const QString before = utf8(draft.before);
        const QString after = utf8(draft.after);
        const QString text = utf8(draft.text);
        const bool remove = request.kind == 13;
        const QString withSpan = before + text + after;
        const QString withoutSpan = before + after;
        QPointer<QQuickWindow> window = qobject_cast<QQuickWindow *>(QGuiApplication::focusWindow());
        QPointer<EditorSession> self(this);
        const auto live = [&] {
            return self && window && self->endpoint_.admits(lease);
        };
        QPointer<QQuickItem> edited;
        bool attempted = false;
        const auto visit = [&](bool verify) {
            bool matched = false;
            const auto result = reader_selected::observeCreationJoin(window, live,
                reader_selected::MaxObservationMs, {}, {}, nullptr,
                [&](reader_selected::SelectedEditor selected, const reader_selected::Observation &page,
                    const std::function<bool()> &guard) {
                    if (QUuid(page.documentId).toRfc4122() != request.facts.document ||
                        QUuid(page.pageId).toRfc4122() != request.facts.page || !guard()) return;
                    const QPointer<QQuickItem> field(selected.field);
                    if (verify) {
                        matched = field == edited && matchesText(field, remove ? withoutSpan : withSpan) && guard();
                        return;
                    }
                    if (!matchesText(field, remove ? withSpan : withoutSpan) || !guard() || !field) return;
                    edited = field;
                    attempted = true;
                    const int start = int(before.size());
                    if (remove) {
                        matched = QMetaObject::invokeMethod(field, "remove", Qt::DirectConnection,
                            Q_ARG(int, start), Q_ARG(int, start + int(text.size())));
                    } else {
                        matched = QMetaObject::invokeMethod(field, "insert", Qt::DirectConnection,
                            Q_ARG(int, start), Q_ARG(QString, text));
                    }
                });
            return matched && result.observed;
        };
        // An edit invalidates the original sample. Verify through a new join.
        const bool confirmed = live() && visit(false) && live() && visit(true);
        if (!self) return;
        Frame reply;
        if (confirmed) reply.kind = remove ? 16 : 15;
        else if (attempted) {
            unresolvedDrafts_.insert(boundary(request));
            reply.kind = 4;
        } else {
            reply.kind = 3;
            reply.rejection = 2;
        }
        endpoint_.finish(lease, std::move(reply));
    }

    void dispatch(Endpoint::Lease lease) {
        retirePending();
        const auto reject = [&](quint8 reason, const char *stage) {
            Frame reply;
            reply.kind = 3;
            reply.rejection = reason;
            endpoint_.finish(lease, std::move(reply));
            reportEditorRefusal(stage);
        };
        if (!admission_->directoryCurrent()) return reject(3, "session-directory");
        if (!endpoint_.admits(lease)) return reject(3, "peer");
        const auto allowed = [host = QPointer<EditorSession>(this)] {
            return host && !QCoreApplication::closingDown();
        };
        if (lease->request().kind == 16) {
            QPointer<EditorSession> self(this);
            const char *stage = "pending-selection";
            const bool shown = showPending(lease, stage);
            if (!self) return;
            if (!shown) reportEditorRefusal(stage);
            Frame reply;
            reply.kind = shown ? 19 : 3;
            if (!shown) reply.rejection = 3;
            if ((!endpoint_.finish(lease, std::move(reply)) || !shown) && self && pendingLabel_)
                pendingLabel_->retire();
        } else if (lease->request().kind == 15) {
            // Like Observe, this query neither consumes nor settles a prior edit.
            QPointer<EditorSession> self(this);
            QPointer<QQuickWindow> window = qobject_cast<QQuickWindow *>(QGuiApplication::focusWindow());
            auto lines = previousInk(window, lease->request(), [&] {
                return self && window && self->endpoint_.admits(lease);
            });
            if (!self) return;
            if (!lines) return reject(3, "previous-ink");
            Frame reply;
            reply.kind = 18;
            reply.inkLines = std::move(*lines);
            endpoint_.finish(lease, std::move(reply));
        } else if (lease->request().kind == 10 || lease->request().kind == 12 ||
            lease->request().kind == 13 || lease->request().kind == 14 ||
            lease->request().kind == 17 || lease->request().kind == 18) {
            if (edit_ && edit_->unresolved()) return reject(4, "unresolved-edit");
            auto *owner = endpoint_.connectionOwner(lease);
            if (!owner || (draft_ && draft_->pending())) return reject(4, "pending-draft");
            const auto &request = lease->request();
            const auto key = boundary(request);
            const auto preserved = preservedDrafts_.value(key);
            if (unresolvedDrafts_.contains(key) ||
                (!preserved.isEmpty() && request.kind != 10 && request.kind != 17 && request.kind != 18))
                return reject(4, "retained-draft");
            if (request.kind == 12 || request.kind == 13) return editText(lease);
            QPointer<EditorSession> self(this);
            auto binding = std::make_shared<SelectedDraft>(endpoint_, lease, owner, preserved);
            if (!binding->start()) return reject(3, "draft-page");
            if (!self) return;
            draft_ = std::move(binding);
            if (request.kind == 17 || request.kind == 18) {
                connect(draft_.get(), &SelectedDraft::endPresentation, this, &EditorSession::retirePending);
                const char *stage = "pending-selection";
                bool shown = false;
                // Presentation is optional after the listener owns the request.
                try { shown = showPending(lease, stage); }
                catch (...) { stage = "pending-exception"; }
                if (self && !shown) {
                    self->retirePending();
                    if (request.kind == 17) reportEditorRefusal(stage);
                }
            }
        } else if (lease->request().kind == 11) {
            if (!draft_ || !draft_->owns(lease)) return reject(3, "draft-operation");
            const auto binding = std::move(draft_);
            QPointer<EditorSession> self(this);
            const auto result = binding->acknowledge(lease);
            if (!self || !lease->request().draft.retained) return;
            const auto key = boundary(binding->subscription());
            if (result == FocusedSubmission::Result::Unknown) unresolvedDrafts_.insert(key);
            else if (result == FocusedSubmission::Result::Preserved)
                preservedDrafts_.insert(key, binding->issuedDigest());
            else preservedDrafts_.remove(key);
        } else if (lease->request().kind == 1) {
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
