#pragma once

#include <QCryptographicHash>
#include <QGuiApplication>
#include <QInputMethodEvent>
#include <QKeyEvent>
#include <QPointer>
#include <QQuickItem>
#include <QQuickTextDocument>
#include <QQuickWindow>
#include <QTextDocument>
#include <QUuid>
#include <functional>
#include <optional>
#include <utility>

namespace remarkable::resident {

// One GUI-thread binding per authorized visit. The application supplies the
// text around the insertion, the shortcut and the visit check. No global filter.
class FocusedSubmission final : public QObject {
public:
    struct Replacement {
        QString leading, original, trailing;
    };
    struct Binding {
        QString before, after;
        QKeyCombination key;
        QString commit;
        std::function<bool()> current;
        // Text in the suffix before, within and after the nominated span.
        std::optional<Replacement> replacement = std::nullopt;
        QByteArray preservedDigest = {};
    };
    struct Draft {
        QUuid operation;
        QString text;
        int revision;
        bool replacement = false;
    };
    enum class Result { Preserved, Cleared, Unknown };
    static QByteArray draftDigest(const QByteArray &text) {
        return QCryptographicHash::hash(text, QCryptographicHash::Sha256);
    }
    using Submit = std::function<void(Draft)>;
    using Guard = std::function<bool()>;
    using Action = std::function<void(const Guard &)>;
    // Invoke the action synchronously while the host owns the selected scene.
    using Scope = std::function<void(const Action &)>;

    FocusedSubmission(QQuickItem &field, Binding binding, Submit submit, Scope scope = {})
        : field_(&field), document_(document(&field)), binding_(std::move(binding)),
          submit_(std::move(submit)), scope_(std::move(scope)) {
        if (!field_ || !document_ || !binding_.current || !submit_) return;
        connect(document_, &QTextDocument::contentsChanged, this, [this] { stale_ = true; });
        connect(&field, &QQuickItem::activeFocusChanged, this, [this] { stale_ = true; });
        field.installEventFilter(this);
    }

    // Called on the GUI thread after durable retention or cancellation.
    Result acknowledge(const QUuid &operation, bool retained) {
        if (!pending_ || pending_->operation != operation) return Result::Preserved;
        const auto draft = std::exchange(pending_, std::nullopt).value();
        if (!retained) return Result::Preserved;
        // A retained but uncleared draft must be reconciled by the owner. Never
        // mint a second operation for it, even after focus returns.
        retained_ = true;
        Result result = Result::Preserved;
        within([&](const Guard &guard) { result = clear(draft, guard); });
        return result;
    }

private:
    void within(const Action &action) {
        const auto scope = scope_;
        if (scope) scope(action);
        else action(binding_.current);
    }
    Result clear(const Draft &draft, const Guard &guard) {
        if (!ready() || stale_ || document_->revision() != draft.revision ||
            insertion() != draft.text || !guard()) return Result::Preserved;

        const int start = int(binding_.before.size());
        const int end = start + int(draft.text.size());
        // Let TextEdit own the edit, its undo stack and cursor updates.
        QPointer<FocusedSubmission> self(this);
        const bool invoked = QMetaObject::invokeMethod(field_, "remove", Qt::DirectConnection,
                                                       Q_ARG(int, start), Q_ARG(int, end));
        if (!invoked) return Result::Preserved;
        if (!self || !ready() || !caretAt(start) || plainText() != binding_.before + binding_.after)
            return Result::Unknown;
        retained_ = false;
        return Result::Cleared;
    }

private:
    static QTextDocument *document(QQuickItem *field) {
        const QPointer<QQuickItem> alive(field);
        auto *wrapper = field->property("textDocument").value<QQuickTextDocument *>();
        return alive && wrapper ? wrapper->textDocument() : nullptr;
    }

    bool ready() const {
        return binding_.current() && field_ && document_ && field_->isEnabled() &&
            field_->isVisible() && field_->window() && field_->window()->isActive() &&
            field_->window()->activeFocusItem() == field_ && QGuiApplication::focusObject() == field_ &&
            document(field_) == document_ && field_->property("readOnly") == QVariant(false) &&
            field_->property("inputMethodComposing") == QVariant(false);
    }

    bool caretAt(int pos) const {
        return field_->property("cursorPosition") == QVariant(pos) &&
            field_->property("selectionStart") == QVariant(pos) &&
            field_->property("selectionEnd") == QVariant(pos);
    }

    QString plainText() const {
        // Keep non-breaking spaces and UTF-16 offsets intact.
        return document_->toRawText().replace(QChar::ParagraphSeparator, QChar('\n'));
    }

    QString editedText(const QString &before, const QString &after) const {
        const auto size = document_->characterCount() - 1 - before.size() - after.size();
        if (size <= 0 || size > 4096 || !caretAt(int(before.size() + size))) return {};
        const QString text = plainText();
        if (!text.startsWith(before) || !text.endsWith(after)) return {};
        return text.mid(before.size(), size);
    }

    QString insertion() const {
        return editedText(binding_.before, binding_.after);
    }

    static bool validText(const QString &text) {
        return !text.trimmed().isEmpty() && !text.contains(QChar::Null) &&
            text.isValidUtf16() && text.toUtf8().size() <= 4096;
    }

    bool matches(const QEvent &event) const {
        if (event.type() == QEvent::KeyPress) {
            const auto &key = static_cast<const QKeyEvent &>(event);
            return binding_.key.key() != Qt::Key_unknown && key.keyCombination() == binding_.key;
        }
        if (event.type() != QEvent::InputMethod || binding_.commit.isEmpty()) return false;
        const auto &ime = static_cast<const QInputMethodEvent &>(event);
        return ime.preeditString().isEmpty() && ime.attributes().isEmpty() &&
            ime.replacementStart() == 0 && ime.replacementLength() == 0 &&
            ime.commitString() == binding_.commit;
    }

    bool eventFilter(QObject *, QEvent *event) override {
        if (retained_ || replacementSent_) return false;
        if (heldScan_ && (event->type() == QEvent::KeyRelease || event->type() == QEvent::KeyPress)) {
            const auto &key = *static_cast<QKeyEvent *>(event);
            if (key.nativeScanCode() == heldScan_ && key.key() == int(binding_.key.key())) {
                if (key.isAutoRepeat()) return true;
                if (event->type() == QEvent::KeyRelease) {
                    heldScan_ = 0;
                    if (!stale_) within([&](const Guard &guard) { capture(event, guard); });
                    return true;
                }
            }
        }
        if (!matches(*event)) return false;
        if (pending_) return !stale_ && ready();
        // A new explicit action can supersede a lost release.
        heldScan_ = 0;
        bool consumed = false;
        within([&](const Guard &guard) { consumed = capture(event, guard); });
        return consumed;
    }
    bool capture(QEvent *event, const Guard &guard) {
        if (!ready()) return false;
        if (event->type() == QEvent::KeyPress && static_cast<QKeyEvent *>(event)->isAutoRepeat())
            return false;
        const int revision = document_->revision();
        const auto text = insertion();
        QString replacement;
        if (const auto &span = binding_.replacement) {
            replacement = editedText(binding_.before + span->leading, span->trailing);
            if (replacement == span->original) replacement.clear();
        }
        const bool top = validText(text);
        const bool replaced = validText(replacement);
        if (top == replaced || !guard() || !document_ || document_->revision() != revision) return false;
        stale_ = false;
        // A request guard opened on physical key-down would see its own
        // shortcut as new activity. Recheck the edit and visit on release.
        if (event->type() == QEvent::KeyPress) {
            const auto scan = static_cast<QKeyEvent *>(event)->nativeScanCode();
            if (scan) {
                heldScan_ = scan;
                event->accept();
                return true;
            }
        }
        // Consume the shortcut without inserting a newline or ending the wait.
        if (top && !binding_.preservedDigest.isEmpty() &&
            draftDigest(text.toUtf8()) == binding_.preservedDigest) {
            event->accept();
            return true;
        }
        const Draft draft{QUuid::createUuid(), replaced ? replacement : text, revision, replaced};
        if (replaced) replacementSent_ = true;
        else pending_ = draft;
        event->accept();
        const auto publish = submit_;
        publish(draft);
        return true;
    }

    QPointer<QQuickItem> field_;
    QPointer<QTextDocument> document_;
    Binding binding_;
    Submit submit_;
    Scope scope_;
    std::optional<Draft> pending_;
    quint32 heldScan_ = 0;
    bool stale_ = false, retained_ = false, replacementSent_ = false;
};
} // namespace remarkable::resident
