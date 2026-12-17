#pragma once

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
    struct Binding {
        QString before, after;
        QKeyCombination key;
        QString commit;
        std::function<bool()> current;
    };
    struct Draft {
        QUuid operation;
        QString text;
        int revision;
    };
    enum class Result { Preserved, Cleared, Unknown };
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
        if (!self || !ready() || !caretAt(start) || plainText() != binding_.before + binding_.after || !guard())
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

    QString insertion() const {
        const auto size = document_->characterCount() - 1 - binding_.before.size() - binding_.after.size();
        if (size <= 0 || size > 4096 || !caretAt(int(binding_.before.size() + size))) return {};
        const QString text = plainText();
        if (!text.startsWith(binding_.before) || !text.endsWith(binding_.after)) return {};
        return text.mid(binding_.before.size(), size);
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
        if (retained_ || !matches(*event)) return false;
        if (pending_) return !stale_ && ready();
        bool consumed = false;
        within([&](const Guard &guard) { consumed = capture(event, guard); });
        return consumed;
    }
    bool capture(QEvent *event, const Guard &guard) {
        if (!ready()) return false;
        if (event->type() == QEvent::KeyPress && static_cast<QKeyEvent *>(event)->isAutoRepeat())
            return false;
        const auto text = insertion();
        if (text.trimmed().isEmpty() || text.contains(QChar::Null) || !text.isValidUtf16() ||
            text.toUtf8().size() > 4096 || !guard()) return false;
        stale_ = false;
        pending_ = Draft{QUuid::createUuid(), text, document_->revision()};
        event->accept();
        const auto publish = submit_;
        publish(*pending_);
        return true;
    }

    QPointer<QQuickItem> field_;
    QPointer<QTextDocument> document_;
    Binding binding_;
    Submit submit_;
    Scope scope_;
    std::optional<Draft> pending_;
    bool stale_ = false, retained_ = false;
};
} // namespace remarkable::resident
