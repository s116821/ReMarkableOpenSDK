// Real authenticated local endpoint + dispatcher, owned executor boundary.
#include "mutation_backend.h"
#include "../resident/activation.h"
#include "../resident/editor_insertion.h"
#include "../qt_editor/focused_submission.h"
#define READER_JOINED_CREATION_OWNED_CLASSES_ONLY
#include "reader_joined_creation_witness_fixture.cpp"
#define READER_SELECTED_VIEW_WITH_CREATION_WITNESS
#include "reader_selected_view_fixture.cpp"
#include <QTemporaryDir>
#include <QElapsedTimer>
#include <QFile>
#include <QProcess>
#include <QQuickPaintedItem>
#include <QSocketNotifier>
#include <cstdio>
using namespace remarkable;
using namespace remarkable::rm2_3_28_0_172;
namespace {
unsigned checks=0;
void check(bool v,const char*why){++checks;if(!v)qFatal("backend %u: %s",checks,why);}
void pump(int ms=5){QElapsedTimer t;t.start();do{QCoreApplication::processEvents(QEventLoop::AllEvents,1);QThread::msleep(1);}while(t.elapsed()<ms);}
template<class F>void until(F predicate, const char *why = "bounded delivery", int timeout = 2000){
    QElapsedTimer timer;timer.start();
    while(!predicate()){
        if(timer.elapsed()>=timeout)qFatal("%s",why);
        pump();
    }
}
resident::EndpointConfig endpointConfig(const QString &directory){
    resident::EndpointConfig c;c.directory=directory;c.peerUid=::geteuid();c.peerPid=::getpid();c.peerStart=resident::processStart(c.peerPid);c.operationBudgetMs=300;
    resident::detail::Writer w;w.bytes=QByteArray(32,1)+QByteArray(32,2)+QByteArray(32,3)+resident::bootIdentity();
    w.number<quint32>(quint32(c.peerPid));w.number<quint64>(c.peerStart);w.bytes+=QByteArray(16,4);c.runtime=w.bytes;return c;
}
resident::Frame receive(QLocalSocket &socket, int timeout = 2000){resident::Decoder decoder;std::optional<resident::Frame> frame;
    until([&]{if(socket.bytesAvailable()){auto r=decoder.feed(socket.read(resident::MaxFrame+4));check(!r.error,"valid response");if(r.frame)frame=r.frame;}return bool(frame);},"bounded response delivery",timeout);return *frame;
}
resident::Frame request(){
    resident::Frame r;r.message=2;r.kind=1;r.operation=QByteArray(16,7);r.facts.document=QByteArray(16,8);
    r.facts.order={QByteArray(16,9),QByteArray(16,10),QByteArray(16,11)};r.facts.page=r.facts.order[1];r.target=QByteArray(16,12);return r;
}
reader_insertion_entry::Result good(const reader_insertion_entry::Config &config){
    reader_insertion_entry::Result r;r.finished=r.observed=r.postOrder.observed=true;
    r.postOrder.ids=config.request.expectedPages;r.postOrder.ids.insert(config.request.sourceIndex+1,config.request.targetPageId);return r;
}

using EditorView = SelectedViewFixture<QmlDocumentWrapper>;
void prepareEditor(EditorView &view, Library &library, xofm::libs::library::DocumentController &controller,
                   const reader_insertion_entry::Config &config, bool wrongTarget = false) {
    auto &doc = view.document;
    doc.key.text = config.request.documentId;
    doc.pages = config.request.expectedPages;
    view.controller.setPageId(config.request.sourcePageId);
    check(view.reader->setProperty("currentPage", config.request.sourceIndex), "select source in QML");
    controller.setLibrary(&library);
    library.facade.result = &doc;
    view.engine.rootContext()->setContextProperty("externalFacade", &library.facade);
    view.engine.rootContext()->setContextProperty("externalCreation", &controller);
    until([&] { return QGuiApplication::focusWindow() == &view.window && view.window.isActive(); });
    controller.onCall = [&view, &controller, &config, wrongTarget] {
        check(controller.lastId == view.document.key &&
              controller.index == config.request.sourceIndex + 1 &&
              controller.target == config.request.targetPageId, "requested middle position and ID");
        view.document.pages.insert(controller.index, wrongTarget ?
            QUuid::fromRfc4122(QByteArray(16, 13)).toString(QUuid::WithoutBraces) : controller.target);
        emit view.document.pageCountChanged();
        emit view.document.pageMapChanged();
    };
}

void focusedEditor() {
    using Editor = resident::FocusedSubmission;
    QQmlEngine engine;
    QQmlComponent component(&engine);
    component.setData("import QtQuick\nTextEdit { width: 300; height: 220; textFormat: TextEdit.PlainText }", QUrl());
    if (component.isError()) qFatal("%s", qPrintable(component.errorString()));
    QQuickWindow window;
    std::unique_ptr<QObject> owner(component.create());
    auto *field = qobject_cast<QQuickItem *>(owner.get());
    check(field, "create Qt Quick TextEdit");
    field->setParentItem(window.contentItem());
    window.show();
    window.requestActivate();
    field->forceActiveFocus();
    until([&] { return QGuiApplication::focusObject() == field; }, "text field focus");

    const QString before = QStringLiteral("Title\n\n"), after = QStringLiteral("Q: 24 / 6\nA: 4");
    const QString draft = QStringLiteral(" double\u00a0that \U0001F642\n");
    field->setProperty("text", before + after);
    field->setProperty("cursorPosition", int(before.size()));
    int calls = 0;
    bool current = true;
    Editor::Draft last;
    Editor editor(*field, {before, after, QKeyCombination(Qt::ControlModifier, Qt::Key_Return),
                           QStringLiteral("\n"), [&] { return current; }},
                  [&](Editor::Draft d) { ++calls; last = std::move(d); });
    const auto commit = [&](const QString &text) {
        QInputMethodEvent event;
        event.setCommitString(text);
        QCoreApplication::sendEvent(field, &event);
    };
    const auto key = [&] {
        QKeyEvent event(QEvent::KeyPress, Qt::Key_Return, Qt::ControlModifier);
        QCoreApplication::sendEvent(&window, &event);
    };
    const auto value = [&] { return field->property("text").toString(); };
    commit(draft);
    check(!calls, "ordinary text does not submit");
    key();
    const auto first = last.operation;
    key();
    check(calls == 1 && !first.isNull() && last.text == draft, "one exact keyboard draft above history");
    check(editor.acknowledge(QUuid::createUuid(), true) == Editor::Result::Preserved,
          "a foreign acknowledgement cannot consume the operation");
    check(editor.acknowledge(first, true) == Editor::Result::Cleared && value() == before + after,
          "Qt removes only the retained insertion and restores the caret");
    commit("again");
    commit("\n");
    check(calls == 2 && last.text == "again" && last.operation != first, "explicit input method submit");
    check(editor.acknowledge(last.operation, false) == Editor::Result::Preserved &&
          value() == before + "again" + after, "cancel leaves the draft available");
    current = false;
    key();
    check(calls == 2, "expired visit cannot submit");
    current = true;
    field->setProperty("text", before + "again" + after);
    field->setProperty("cursorPosition", int(before.size() + 5));
    key();
    commit("!");
    check(calls == 3 && editor.acknowledge(last.operation, true) == Editor::Result::Preserved &&
          value() == before + "again!" + after, "preserve intervening typing");
    check(editor.acknowledge(last.operation, true) == Editor::Result::Preserved &&
          value() == before + "again!" + after, "late duplicate cannot remove text");
    key();
    check(calls == 3, "a retained but uncleared draft requires reconciliation");

    // Offer either the ordinary top draft or the caller-selected question.
    const QString leading = QStringLiteral("Q: ");
    const QString original = QStringLiteral("24 / 6");
    const QString trailing = QStringLiteral("\nA: 4");
    const QString corrected = QStringLiteral("36 / 6 \U0001F642");
    int edits = 0;
    Editor::Draft selected;
    Editor both(*field, {before, after, {}, QStringLiteral("\n"), [&] { return current; },
                        Editor::Replacement{leading, original, trailing}},
                [&](Editor::Draft d) { ++edits; selected = std::move(d); });
    const auto submit = [&](const QString &text, qsizetype caret) {
        field->setProperty("text", text);
        field->setProperty("cursorPosition", int(caret));
        QInputMethodEvent event;
        event.setCommitString(QStringLiteral("\n"));
        QCoreApplication::sendEvent(field, &event);
    };
    submit(before + after, before.size() + leading.size() + original.size());
    check(edits == 0, "an unchanged nominated span is not a replacement");
    submit(before + "new" + leading + corrected + trailing,
           before.size() + 3 + leading.size() + corrected.size());
    check(edits == 0 && value().contains("new" + leading + corrected),
          "mixed edits are preserved without a submission");
    submit(before + "new" + after, before.size() + 3);
    check(edits == 1 && !selected.replacement && selected.text == "new",
          "the extended subscription still submits an ordinary top draft");
    check(both.acknowledge(selected.operation, true) == Editor::Result::Cleared &&
          value() == before + after, "the top draft still uses the ordinary clear");
    const auto changed = before + leading + corrected + trailing;
    submit(changed, before.size() + leading.size() + corrected.size());
    check(edits == 2 && selected.replacement && selected.text == corrected && value() == changed,
          "a replacement submits the exact span without changing the editor");
    check(both.acknowledge(selected.operation, true) == Editor::Result::Preserved &&
          value() == changed, "a replacement identity cannot authorize clearance");
    submit(changed, before.size() + leading.size() + corrected.size());
    check(edits == 2, "a replacement finishes the subscription");

    int physicalSubmits = 0;
    Editor::Draft physicalDraft;
    Editor physicalEditor(*field, {before, after, QKeyCombination(Qt::Key_Return),
                                   {}, [&] { return current; }},
                          [&](Editor::Draft d) { ++physicalSubmits; physicalDraft = std::move(d); });
    const auto physicalKey = [&](QEvent::Type type, quint32 scan, bool repeat = false) {
        QKeyEvent event(type, Qt::Key_Return, Qt::NoModifier, scan, 0, 0,
                        QStringLiteral("\r"), repeat);
        QCoreApplication::sendEvent(&window, &event);
    };
    const auto positionDraft = [&](const QString &text) {
        field->setProperty("text", before + text + after);
        field->setProperty("cursorPosition", int(before.size() + text.size()));
    };
    constexpr quint32 returnScan = 28, otherScan = 96;
    positionDraft(draft);
    // TextEdit.text can normalize the non-breaking space. Compare the
    // display to itself and the published draft to the exact input below.
    const auto displayed = value();
    physicalKey(QEvent::KeyPress, returnScan);
    physicalKey(QEvent::KeyRelease, returnScan, true);
    physicalKey(QEvent::KeyPress, returnScan, true);
    check(!physicalSubmits, "holding and repeating a physical Submit sends nothing");
    check(value() == displayed, "holding and repeating a physical Submit leaves the field intact");
    physicalKey(QEvent::KeyRelease, otherScan);
    check(!physicalSubmits && value() == displayed,
          "another physical key release cannot publish a draft");
    physicalKey(QEvent::KeyRelease, returnScan);
    physicalKey(QEvent::KeyRelease, returnScan);
    check(physicalSubmits == 1 && physicalDraft.text == draft && value() == displayed,
          "matching physical release publishes the exact draft once");
    check(physicalEditor.acknowledge(physicalDraft.operation, true) == Editor::Result::Cleared &&
          value() == before + after, "the physical submission uses the ordinary clear");

    positionDraft(QStringLiteral("before edit"));
    physicalKey(QEvent::KeyPress, returnScan);
    commit(QStringLiteral("!"));
    physicalKey(QEvent::KeyRelease, returnScan);
    check(physicalSubmits == 1 && value() == before + "before edit!" + after,
          "an intervening edit invalidates the pending physical release");
    physicalKey(QEvent::KeyPress, returnScan);
    check(physicalSubmits == 1, "a new physical press still waits for release");
    physicalKey(QEvent::KeyRelease, returnScan);
    check(physicalSubmits == 2 && physicalDraft.text == "before edit!" &&
          value() == before + "before edit!" + after, "a new physical gesture submits the current edit");
}

int hostedEditorChild(QGuiApplication &app, const reader_insertion_entry::Config &config) {
    Library library;
    xofm::libs::library::DocumentController controller;
    HostedInkControllerFixture previousController;
    EditorView view;
    view.window.resize(100, 100);
    prepareEditor(view, library, controller, config);
    auto *previous = qobject_cast<SceneView *>(view.device->property("previousSceneView").value<QObject *>());
    check(previous && config.request.sourceIndex > 0, "hosted editor has a preceding scene");
    const auto previousPage = config.request.expectedPages[config.request.sourceIndex - 1];
    previous->setPageId(previousPage);
    previousController.setPageId(previousPage);
    previous->setController(&previousController);
    QQmlComponent fieldComponent(&view.engine);
    fieldComponent.setData("import QtQuick\nTextEdit { width: 100; height: 100; textFormat: TextEdit.PlainText }", QUrl());
    if (fieldComponent.isError()) qFatal("%s", qPrintable(fieldComponent.errorString()));
    std::unique_ptr<QObject> owner(fieldComponent.create());
    auto *field = qobject_cast<QQuickItem *>(owner.get());
    check(field, "create a text field in the selected scene");
    field->setParentItem(view.current);
    const QString baseline = QStringLiteral("Title\n\nA: 4");
    field->setProperty("text", baseline);
    field->setProperty("cursorPosition", 7);
    field->forceActiveFocus();
    until([&] { return QGuiApplication::focusObject() == field; }, "hosted field focus");

    int inkQueries = 0;
    previousController.query = [&](QRect region) -> QList<QRect> {
        check(region == QRect(-602, 200, 30, 40), "query uses preceding controller portrait coordinates");
        check(QGuiApplication::focusObject() == field, "ink query preserves editor focus");
        switch (++inkQueries) {
        case 1: return {{-607, 210, 20, 12}};
        case 2: return {{-550, 210, 20, 12}};
        case 3: return {{-703, 210, 120, 12}};
        case 4:
            previousController.setPageId(config.request.targetPageId);
            return {{-607, 210, 20, 12}};
        default:
            qFatal("unexpected previous page ink query");
        }
    };

    const QString replacementText = QStringLiteral("Title\n\nQ: triple that\nA: 8\n\nA: 4");
    const QString heading = QStringLiteral("ReMarkableBuddies\n\n");
    const QString history = QStringLiteral("Q: triple that\nA: 8\n\nA: 4");
    const QString headedText = heading + history;
    QString expectedText = headedText;
    int expectedCaret = 7;
    const auto checkHeadedEditor = [&] {
        check(field->property("text").toString() == expectedText &&
              field->property("cursorPosition").toInt() == expectedCaret &&
              QGuiApplication::focusObject() == field, "pending label preserves editor text, caret and focus");
    };
    const auto pendingLabels = [&] {
        QList<QQuickItem *> matching;
        for (auto *item : field->childItems()) {
            if (item->objectName() == QStringLiteral("readerPendingLabel") ||
                item->objectName() == QStringLiteral("readerSubmitHint"))
                matching.append(item);
        }
        return matching;
    };
    QSocketNotifier input(STDIN_FILENO, QSocketNotifier::Read);
    QObject::connect(&input, &QSocketNotifier::activated, &app, [&] {
        char byte;
        const auto count = ::read(STDIN_FILENO, &byte, 1);
        if (count == 0) { app.quit(); return; }
        if (count == 1 && byte == 'B') {
            field->setFocus(false);
            check(QGuiApplication::focusObject() != field, "return without a focused text field");
            std::puts("field-unfocused");
            std::fflush(stdout);
            return;
        }
        if (count == 1 && byte == 'F') {
            field->forceActiveFocus();
            check(QGuiApplication::focusObject() == field, "focus the replacement editor");
            std::puts("field-refocused");
            std::fflush(stdout);
            return;
        }
        if (count == 1 && byte == 'R') {
            field->setProperty("text", replacementText);
            field->setProperty("cursorPosition", int(QStringLiteral("Title\n\nQ: triple that").size()));
            QKeyEvent send(QEvent::KeyPress, Qt::Key_Return, Qt::ControlModifier);
            QCoreApplication::sendEvent(&view.window, &send);
            check(field->property("text").toString() == replacementText, "replacement leaves all text in place");
            return;
        }
        if (count == 1 && byte == 'P') {
            check(field->property("text").toString() == replacementText,
                  "replacement and failed clearance preserved the existing history");
            view.window.resize(640, 100);
            for (QQuickItem *item = field; item && item != view.window.contentItem(); item = item->parentItem()) {
                item->setWidth(640);
                item->setHeight(100);
            }
            field->setProperty("text", headedText);
            field->setProperty("cursorPosition", 7);
            checkHeadedEditor();
            std::puts("pending-heading-ready");
            std::fflush(stdout);
            return;
        }
        if (count == 1 && byte == 'E') {
            expectedText = headedText;
            expectedText.back() = QLatin1Char('5');
            field->setProperty("text", expectedText);
            field->setProperty("cursorPosition", expectedCaret);
            checkHeadedEditor();
            std::puts("changed-history");
            std::fflush(stdout);
            return;
        }
        if (count == 1 && (byte == 'V' || byte == 'H')) {
            const auto labels = pendingLabels();
            check(labels.size() == 1, "the selected editor has one pending label");
            auto *label = qobject_cast<QQuickPaintedItem *>(labels.front());
            check(labels.front()->objectName() == (byte == 'H' ? QStringLiteral("readerSubmitHint") :
                  QStringLiteral("readerPendingLabel")), "only the requested label is shown");
            check(label && label->isVisible() && label->width() > 0 && label->height() > 0 &&
                  label->acceptedMouseButtons() == Qt::NoButton && !label->activeFocusOnTab(),
                  "the pending label is a visible, noninteractive painted item");
            checkHeadedEditor();
            std::puts("pending-label-visible");
            std::fflush(stdout);
            return;
        }
        if (count == 1 && (byte == 'W' || byte == 'X' || byte == 'Y' || byte == 'I')) {
            if (byte == 'Y' || byte == 'I') checkHeadedEditor();
            else check(field->property("text").toString() == headedText, "preceding draft was cleared");
            field->setWidth(byte == 'X' ? 1 : 640);
            const QString draft = byte == 'Y' ? QStringLiteral("different question") : QStringLiteral("next question");
            const int split = int(heading.size()) - (byte == 'I' ? 1 : 0);
            expectedText = headedText;
            expectedText.insert(split, draft);
            expectedCaret = split + int(draft.size());
            field->setProperty("text", expectedText);
            field->setProperty("cursorPosition", expectedCaret);
            std::puts("pending-draft-ready");
            std::fflush(stdout);
            return;
        }
        if (count == 1 && (byte == 'T' || byte == 'U')) {
            checkHeadedEditor();
            QKeyEvent send(QEvent::KeyPress, Qt::Key_Return, byte == 'U' ? Qt::NoModifier : Qt::ControlModifier);
            QCoreApplication::sendEvent(&view.window, &send);
            checkHeadedEditor();
            check(pendingLabels().isEmpty(), "Submit retires the label without editing the field");
            std::puts("pending-draft-submitted");
            std::fflush(stdout);
            return;
        }
        if (count == 1 && (byte == 'C' || byte == 'J')) {
            expectedText = headedText;
            expectedCaret = int(heading.size()) - (byte == 'J' ? 1 : 0);
            field->setWidth(640);
            checkHeadedEditor();
            std::puts("pending-draft-cleared");
            std::fflush(stdout);
            return;
        }
        if (count == 1 && (byte == 'N' || byte == 'D' || byte == 'L')) {
            if (byte == 'L') {
                view.current->setPageId(previousPage);
                view.current->setPageId(config.request.sourcePageId);
            }
            if (byte == 'D') {
                until([&] { return pendingLabels().isEmpty(); }, "disconnect detaches pending label");
            }
            check(pendingLabels().isEmpty(), "no pending label remains on the selected editor");
            checkHeadedEditor();
            std::puts("pending-label-absent");
            std::fflush(stdout);
            return;
        }
        check(count == 1 && byte == 'S', "parent requests one user action after the listener is ready");
        QInputMethodEvent text;
        text.setCommitString(QStringLiteral("double that"));
        QCoreApplication::sendEvent(field, &text);
        QKeyEvent send(QEvent::KeyPress, Qt::Key_Return, Qt::ControlModifier);
        check(field->property("text").toString() == "Title\n\ndouble thatA: 4", "typed above history");
        QCoreApplication::sendEvent(&view.window, &send);
        check(field->property("text").toString() == "Title\n\ndouble thatA: 4", "listener consumed shortcut");
        std::puts("action-delivered");
        std::fflush(stdout);
    });
    std::puts("editor-ready");
    std::fflush(stdout);
    const int status = app.exec();
    check(field->property("text").toString() == headedText, "showing progress leaves no document text");
    auto order = config.request.expectedPages;
    order.insert(config.request.sourceIndex + 1, config.request.targetPageId);
    check(controller.calls == 1 && view.document.pages == order, "exactly one editor insertion");
    check(inkQueries == 4 && view.current->pageId() == config.request.sourcePageId &&
          previous->pageId() == previousPage, "ink requests leave both scenes on their original pages");
    return status;
}

QByteArray fileDigest(const QString &path) {
    QFile file(path);
    QCryptographicHash hash(QCryptographicHash::Sha256);
    check(file.open(QIODevice::ReadOnly) && hash.addData(&file), "hash hosted editor artifact");
    return hash.result();
}

void hostedEditor(const QString &root, const resident::Frame &original, int sourceIndex) {
    QTemporaryDir directory(QStringLiteral("/tmp/buddy-editor-test-XXXXXX"));
    check(directory.isValid(), "owned editor admission directory");
    const auto executable = QCoreApplication::applicationFilePath();
    const auto hashes = fileDigest(root + "/profile.json") + fileDigest(executable) +
        fileDigest(root + "/generic/libbuddyeditor.so");
    const auto boot = resident::bootIdentity();
    const QByteArray admissionId(16, 7);
    const auto parentStart = resident::processStart(::getpid());
    check(boot.size() == 16 && parentStart > 0 && resident::bootMilliseconds() > 0, "current host identity");
    resident::detail::Writer admission;
    admission.bytes = "RSDKACT1" + hashes + boot + admissionId;
    admission.number<quint32>(::geteuid());
    admission.number<quint32>(::getpid());
    admission.number<quint64>(parentStart);
    admission.number<quint64>(resident::bootMilliseconds() + 30000);
    admission.number<quint32>(5000);
    admission.number<quint32>(0);
    QFile file(directory.filePath("admission.bin"));
    check(admission.bytes.size() == 168 && file.open(QIODevice::WriteOnly | QIODevice::NewOnly) &&
          file.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner) &&
          file.write(admission.bytes) == 168 && file.flush(), "write one-use editor admission");
    file.close();

    QProcess editor;
    editor.setProcessChannelMode(QProcess::MergedChannels);
    editor.start(executable, {"--hosted-editor-child", "-plugin", "buddyeditor:" + directory.path()});
    check(editor.waitForStarted(5000), "start owned Qt editor fixture");
    const auto pid = editor.processId();
    QByteArray output;
    const auto socketPath = directory.filePath("sdk.sock");
    const auto socketName = QFile::encodeName(socketPath);
    until([&] {
        output += editor.readAllStandardOutput();
        if (editor.state() == QProcess::NotRunning) qFatal("editor startup: %s", output.constData());
        struct stat status{};
        return output.contains("editor-ready\n") &&
            ::lstat(socketName.constData(), &status) == 0 && S_ISSOCK(status.st_mode);
    }, "editor initializes and publishes its admitted socket", 8000);
    check(QFile::exists(directory.filePath("admission.consumed")), "editor consumed its one-use admission");

    resident::detail::Writer identity;
    identity.bytes = hashes + boot;
    const auto childStart = resident::processStart(pid);
    check(pid > 1 && childStart > 0, "current editor identity");
    identity.number<quint32>(quint32(pid));
    identity.number<quint64>(childStart);
    identity.bytes += admissionId;
    QLocalSocket peer;
    peer.connectToServer(socketPath);
    until([&] { return peer.state() == QLocalSocket::ConnectedState; });
    resident::Frame hello;
    hello.runtime = identity.bytes;
    hello.client = QByteArray(16, 5);
    hello.server = QByteArray(16, 0);
    hello.operation = QByteArray(16, 6);
    check(peer.write(resident::encode(hello)) > 0, "send hosted editor hello");
    const auto ready = receive(peer);
    check(ready.message == 1 && ready.runtime == hello.runtime && ready.client == hello.client &&
          ready.operation == hello.operation && resident::validId(ready.server), "authenticated editor ready");

    auto exchange = [&](quint8 kind, quint64 sequence) {
        auto call = original;
        call.kind = kind;
        call.sequence = sequence;
        call.runtime = ready.runtime;
        call.client = ready.client;
        call.server = ready.server;
        if (kind == 0) {
            call.operation = QByteArray(16, char(20 + sequence));
            call.target.clear();
            call.facts = {};
        } else if (kind == 5) {
            call.operation = QByteArray(16, char(20 + sequence));
            call.target.clear();
        }
        check(peer.write(resident::encode(call)) > 0, "send hosted editor request");
        const auto reply = receive(peer, 6000);
        check(reply.message == 3 && reply.requestDigest == resident::fingerprint(call) && reply.operation == call.operation &&
              reply.sequence == call.sequence && reply.runtime == call.runtime && reply.client == call.client &&
              reply.server == call.server, "hosted editor reply matches its request");
        return reply;
    };
    const auto before = exchange(0, 1);
    check(before.kind == 0 && sameFacts(before.facts, original.facts), "observe original editor selection and order");
    const auto captured = exchange(5, 2);
    check(captured.kind == 7 && sameFacts(captured.facts, original.facts) &&
          resident::validCapture(captured.facts, captured.capture), "capture the original editor selection");
    auto expected = original.facts;
    expected.order.insert(expected.order.begin() + sourceIndex + 1, original.target);
    const auto inserted = exchange(1, 3);
    check(inserted.kind == 1 && inserted.target == original.target &&
          inserted.facts.document == expected.document && inserted.facts.order == expected.order,
          "Qt plugin inserts the exact middle page");
    const auto selected = exchange(0, 4);
    check(selected.kind == 0 && sameFacts(selected.facts, expected), "editor observes source selection after insertion");
    const auto reconciled = exchange(2, 5);
    check(reconciled.kind == 2 && reconciled.targetPresent && sameFacts(reconciled.facts, expected),
          "editor reconciles the exact insertion");
    auto wait = hello;
    wait.message = 2;
    wait.kind = 10;
    wait.server = ready.server;
    wait.facts.document = original.facts.document;
    wait.facts.page = original.target;
    wait.draft.before = "Title\n\n";
    wait.draft.after = "A: 4";
    wait.draft.key = QKeyCombination(Qt::ControlModifier, Qt::Key_Return).toCombined();
    wait.sequence = 6;
    wait.operation = QByteArray(16, 40);
    check(peer.write(resident::encode(wait)) > 0 && receive(peer).kind == 3,
          "the neighbor cannot claim submission on the source page");
    wait.facts.page = original.facts.page;
    wait.sequence = 7;
    wait.operation = QByteArray(16, 41);
    check(peer.write(resident::encode(wait)) > 0, "wait for the selected page");
    until([&] {
        output += editor.readAllStandardOutput();
        if (editor.state() == QProcess::NotRunning || peer.bytesAvailable())
            qFatal("editor did not arm: %s", output.constData());
        if (output.contains("field pending")) qFatal("missing field: %s", output.constData());
        return output.contains("Buddy editor accepted the page subscription (field attached)");
    }, "wait for selected page subscription", 5000);
    check(editor.write("S", 1) == 1, "send one test action");
    until([&] {
        output += editor.readAllStandardOutput();
        if (editor.state() == QProcess::NotRunning || peer.state() != QLocalSocket::ConnectedState ||
            (output.contains("action-delivered") && output.contains("draft-scene")))
            qFatal("editor action: %s", output.constData());
        return bool(peer.bytesAvailable());
    }, "editor received action but no draft arrived", 6000);
    const auto submitted = receive(peer);
    check(submitted.kind == 12 && submitted.draft.text == "double that" &&
          resident::validId(submitted.draft.id) && submitted.requestDigest == resident::fingerprint(wait),
          "selected editor delivers one correlated draft");
    auto ack = wait;
    ack.kind = 11;
    ack.draft = {};
    ack.draft.retained = true;
    ack.draft.id = QByteArray(16, 42);
    ack.operation = QByteArray(16, 43);
    ack.sequence = 8;
    check(peer.write(resident::encode(ack)) > 0 && receive(peer).kind == 3, "reject unrelated receipt");
    ack.draft.id = submitted.draft.id;
    ack.operation = QByteArray(16, 44);
    ack.sequence = 9;
    check(peer.write(resident::encode(ack)) > 0, "acknowledge the retained edit");
    const auto cleared = receive(peer);
    check(cleared.kind == 14 && cleared.requestDigest == resident::fingerprint(ack), "same editor cleared");
    ack.operation = QByteArray(16, 45);
    ack.sequence = 10;
    check(peer.write(resident::encode(ack)) > 0 && receive(peer).kind == 3, "cannot repeat the removal");
    check(editor.write("B", 1) == 1, "leave the editor unfocused");
    until([&] {
        output += editor.readAllStandardOutput();
        return output.contains("field-unfocused");
    }, "wait for focus to leave the field", 5000);
    auto placement = wait;
    placement.kind = 12;
    placement.draft.text = "Q: double that\nA: 8\n\n";
    const auto place = [&](int index) {
        placement.sequence = index;
        placement.operation = QByteArray(16, 45 + index);
        check(peer.write(resident::encode(placement)) > 0, "send boundary edit");
        const auto result = receive(peer);
        check(result.requestDigest == resident::fingerprint(placement), "correlated boundary edit");
        return result.kind;
    };
    placement.facts.page = original.target;
    check(place(11) == 3, "never insert into another page");
    placement.facts.page = original.facts.page;
    placement.draft.after = "different history";
    check(place(12) == 3, "preserve an incompatible live edit");
    placement.draft.after = "A: 4";
    check(place(13) == 15, "insert text at the selected boundary");
    check(place(14) == 3, "the original boundary is no longer current");
    placement.kind = 13;
    const auto turn = placement.draft.text;
    placement.draft.text.replace("A: 8", "A: 9");
    check(place(15) == 3, "never remove a changed exchange");
    placement.draft.text = turn;
    check(place(16) == 16, "remove just the inserted turn");
    check(place(17) == 3, "never remove it twice");
    placement.kind = 12;
    placement.draft.text = QByteArray::fromHex("f09f9982") + turn;
    check(place(18) == 15, "insert a turn containing a supplementary character");
    placement.kind = 13;
    check(place(19) == 16, "remove a UTF-16 span without cutting into older text");
    placement.kind = 12;
    placement.draft.text = turn;
    check(place(20) == 15, "restore the original exchange at the same boundary");

    check(editor.write("F", 1) == 1, "refocus the field for a replacement");
    until([&] {
        output += editor.readAllStandardOutput();
        return output.contains("field-refocused");
    }, "wait for the replacement field to regain focus", 5000);
    output.clear();
    wait.kind = 14;
    wait.sequence = 21;
    wait.operation = QByteArray(16, 67);
    wait.draft.after = "Q: double that\nA: 8\n\nA: 4";
    wait.draft.replaceStart = 3;
    wait.draft.replaceEnd = 14;
    check(peer.write(resident::encode(wait)) > 0, "offer the top draft and the exact question span");
    until([&] {
        output += editor.readAllStandardOutput();
        return output.contains("Buddy editor accepted the page subscription (field attached)");
    }, "wait for the replacement subscription", 5000);
    check(editor.write("R", 1) == 1, "submit a correction in the selected field");
    const auto replacement = receive(peer);
    check(replacement.kind == 17 && replacement.draft.text == "triple that" &&
          resident::validId(replacement.draft.id) &&
          replacement.requestDigest == resident::fingerprint(wait),
          "replacement submission is read-only and correlated");
    ack.sequence = 22;
    ack.operation = replacement.draft.id;
    ack.draft.id = replacement.draft.id;
    check(peer.write(resident::encode(ack)) > 0 && receive(peer).kind == 3,
          "the replacement cannot be acknowledged for removal");

    auto ink = hello;
    ink.message = 2;
    ink.kind = 15;
    ink.server = ready.server;
    ink.facts.document = original.facts.document;
    ink.facts.page = original.facts.page;
    ink.inkRegion = {100, 200, 30, 40};
    ink.sequence = 22;
    const auto inspectInk = [&](const QByteArray &page) {
        ink.target = page;
        ++ink.sequence;
        ink.operation = QByteArray(16, char(50 + ink.sequence));
        check(peer.write(resident::encode(ink)) > 0, "send preceding page ink query");
        const auto reply = receive(peer);
        check(reply.requestDigest == resident::fingerprint(ink) && reply.sequence == ink.sequence &&
              reply.operation == ink.operation, "ink reply matches its request");
        return reply;
    };
    check(inspectInk(original.target).kind == 3, "deny a page other than the immediate predecessor");
    const auto precedingPage = original.facts.order[sourceIndex - 1];
    const auto crossing = inspectInk(precedingPage);
    check(crossing.kind == 18 && crossing.inkLines.size() == 1 && crossing.inkLines[0].x == 95 &&
          crossing.inkLines[0].y == 210 && crossing.inkLines[0].width == 20 &&
          crossing.inkLines[0].height == 12, "return the whole crossing rectangle in portrait coordinates");
    check(inspectInk(precedingPage).kind == 3, "deny a line outside the queried region");
    check(inspectInk(precedingPage).kind == 3, "deny an intersecting line outside the portrait page");
    check(inspectInk(precedingPage).kind == 3, "deny when the preceding controller changes page during the query");

    const auto inspectEditor = [&](char command, const char *marker) {
        output.clear();
        check(editor.write(&command, 1) == 1, "inspect the pending label in the hosted editor");
        until([&] {
            output += editor.readAllStandardOutput();
            if (editor.state() == QProcess::NotRunning) qFatal("pending label: %s", output.constData());
            return output.contains(marker);
        }, "hosted editor reports pending label state", 5000);
    };
    inspectEditor('P', "pending-heading-ready\n");

    const auto showPending = [&](const QByteArray &page, quint64 sequence) {
        auto call = hello;
        call.message = 2;
        call.kind = 16;
        call.server = ready.server;
        call.facts.document = original.facts.document;
        call.facts.page = page;
        call.sequence = sequence;
        call.operation = QByteArray(16, char(50 + sequence));
        check(peer.write(resident::encode(call)) > 0, "request pending feedback without a text payload");
        const auto reply = receive(peer);
        check(reply.message == 3 && reply.requestDigest == resident::fingerprint(call) &&
              reply.sequence == sequence && reply.operation == call.operation &&
              reply.runtime == call.runtime && reply.client == call.client && reply.server == call.server,
              "pending reply matches the document and page request");
        if (page == original.facts.page && reply.kind != 19) {
            editor.waitForReadyRead(100);
            qWarning("hosted editor: %s", editor.readAllStandardOutput().constData());
        }
        return reply.kind;
    };
    check(showPending(original.target, 28) == 3, "refuse pending feedback for a different page");
    inspectEditor('N', "pending-label-absent\n");
    check(showPending(original.facts.page, 29) == 19, "attach pending feedback on the selected page");
    inspectEditor('V', "pending-label-visible\n");
    const auto observed = exchange(0, 30);
    check(observed.kind == 0 && sameFacts(observed.facts, expected), "the next request preserves page selection");
    inspectEditor('N', "pending-label-absent\n");
    check(showPending(original.facts.page, 31) == 19, "attach pending feedback for another request");
    inspectEditor('L', "pending-label-absent\n");
    check(showPending(original.facts.page, 32) == 19, "a return visit needs an explicit request");
    inspectEditor('V', "pending-label-visible\n");

    auto pendingWait = wait;
    pendingWait.kind = 17;
    pendingWait.draft = {};
    pendingWait.draft.before = "ReMarkableBuddies\n\n";
    pendingWait.draft.after = "Q: triple that\nA: 8\n\nA: 4";
    pendingWait.draft.key = QKeyCombination(Qt::ControlModifier, Qt::Key_Return).toCombined();
    pendingWait.sequence = 32;
    const auto armPendingWait = [&] {
        ++pendingWait.sequence;
        pendingWait.operation = QByteArray(16, char(50 + pendingWait.sequence));
        output.clear();
        check(peer.write(resident::encode(pendingWait)) > 0, "send a draft wait with progress");
        until([&] {
            output += editor.readAllStandardOutput();
            if (editor.state() == QProcess::NotRunning || peer.bytesAvailable() ||
                peer.state() != QLocalSocket::ConnectedState)
                qFatal("progress wait gave a reply before Submit: %s", output.constData());
            return output.contains("Buddy editor accepted the page subscription (field attached)");
        }, "arm the pending draft wait", 5000);
    };
    const auto acknowledgeDraft = [&](const resident::Frame &draft) {
        auto receipt = ack;
        receipt.sequence = ++pendingWait.sequence;
        receipt.operation = QByteArray(16, char(50 + receipt.sequence));
        receipt.draft.id = draft.draft.id;
        check(peer.write(resident::encode(receipt)) > 0, "send retained draft receipt");
        const auto reply = receive(peer);
        check(reply.requestDigest == resident::fingerprint(receipt), "receipt matches the draft");
        return reply.kind;
    };
    for (const bool roomy : {true, false}) {
        inspectEditor(roomy ? 'W' : 'X', "pending-draft-ready\n");
        armPendingWait();
        inspectEditor(roomy ? 'V' : 'N', roomy ? "pending-label-visible\n" : "pending-label-absent\n");
        check(!peer.bytesAvailable(), "presentation issues no intermediate response");
        inspectEditor('T', "pending-draft-submitted\n");
        const auto draft = receive(peer);
        check(draft.kind == 12 && draft.sequence == pendingWait.sequence &&
              draft.operation == pendingWait.operation && draft.draft.text == "next question" &&
              resident::validId(draft.draft.id) && draft.requestDigest == resident::fingerprint(pendingWait),
              "Submit yields one correlated draft regardless of presentation");
        check(acknowledgeDraft(draft) == 14, "progress wait preserves the usual acknowledgement");
        inspectEditor('C', "pending-draft-cleared\n");
    }
    // Lose focus between Submit and durable retention. No removal was attempted.
    inspectEditor('W', "pending-draft-ready\n");
    armPendingWait();
    inspectEditor('T', "pending-draft-submitted\n");
    const auto retained = receive(peer);
    check(retained.kind == 12 && retained.draft.text == "next question", "first draft arrived");
    inspectEditor('B', "field-unfocused\n");
    check(acknowledgeDraft(retained) == 13, "lost focus preserves the retained question");
    inspectEditor('F', "field-refocused\n");
    pendingWait.kind = 10;
    armPendingWait();
    inspectEditor('N', "pending-label-absent\n");
    inspectEditor('T', "pending-draft-submitted\n");
    inspectEditor('Y', "pending-draft-ready\n");
    inspectEditor('T', "pending-draft-submitted\n");
    const auto fresh = receive(peer);
    check(fresh.kind == 12 && fresh.draft.text == "different question" &&
          fresh.draft.id != retained.draft.id && fresh.requestDigest == resident::fingerprint(pendingWait),
          "repeat consumed and only the new question delivered");
    check(acknowledgeDraft(retained) == 3, "old receipt cannot clear the new question");
    check(acknowledgeDraft(fresh) == 14, "fresh receipt clears only the new question");
    inspectEditor('C', "pending-draft-cleared\n");
    // Match the product's title, empty composer line and first saved exchange.
    pendingWait.kind = 18;
    pendingWait.draft.before = "ReMarkableBuddies\n";
    pendingWait.draft.after.prepend('\n');
    pendingWait.draft.commit = "\n";
    enum class HintCase { ModifiedKey, ChangedHistory, Ready };
    for (const auto scenario : {HintCase::ModifiedKey, HintCase::ChangedHistory, HintCase::Ready}) {
        if (scenario == HintCase::ChangedHistory) inspectEditor('E', "changed-history\n");
        const bool plainReturn = scenario != HintCase::ModifiedKey;
        const bool show = scenario == HintCase::Ready;
        pendingWait.draft.key = QKeyCombination(plainReturn ? Qt::NoModifier : Qt::ControlModifier,
                                                Qt::Key_Return).toCombined();
        armPendingWait();
        inspectEditor(show ? 'H' : 'N', show ? "pending-label-visible\n" : "pending-label-absent\n");
        check(!peer.bytesAvailable(), "a shortcut hint does not send a status reply");
        inspectEditor('I', "pending-draft-ready\n");
        inspectEditor('N', "pending-label-absent\n");
        inspectEditor(plainReturn ? 'U' : 'T', "pending-draft-submitted\n");
        const auto question = receive(peer);
        check(question.kind == 12 && question.draft.text == "next question" &&
              question.requestDigest == resident::fingerprint(pendingWait),
              "only the draft submitted with its configured shortcut");
        check(acknowledgeDraft(question) == 14, "the same receipt clears the top input");
        inspectEditor('J', "pending-draft-cleared\n");
    }
    pendingWait.kind = 17;
    armPendingWait();
    inspectEditor('V', "pending-label-visible\n");
    peer.disconnectFromServer();
    inspectEditor('D', "pending-label-absent\n");
    editor.closeWriteChannel();
    check(editor.waitForFinished(5000) && editor.exitStatus() == QProcess::NormalExit &&
          editor.exitCode() == 0, "owned editor exits after reversible edits");
    struct stat leftover{};
    check(::lstat(socketName.constData(), &leftover) != 0 && errno == ENOENT, "editor retired its socket");
}
}
int main(int argc,char **argv){
    QGuiApplication app(argc,argv);
    if (app.arguments().contains("--focused-editor")) {
        focusedEditor();
        std::printf("focused editor: %u checks PASS\n", checks);
        return 0;
    }
    registerSelectedViewFixture();
    qRegisterMetaType<entry::Id>("entry::Id");
    QMetaType::registerConverter<entry::Id, QString>([](const entry::Id &id) { return id.text; });
    const auto original=request();const auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(1);
    const auto config=mutationConfig(original,deadline);check(bool(config),"valid historical config");
    const auto args = app.arguments();
    if (args.contains("--hosted-editor-child")) return hostedEditorChild(app, *config);
    const bool hosted = args.size() == 3 && args[1] == "--hosted-editor-plugin";
    QQmlEngine engine; QQuickWindow window;
    QQmlEngine::setContextForObject(&window,engine.rootContext());window.show();window.requestActivate();pump();
    check(config->absoluteDeadline==deadline&&config->wantConditionalForward&&!config->wantTargetAcquisition&&config->request.sourceIndex==1,"original deadline and exact source");
    check(mutationReply(original,good(*config)).kind==1,"exact observed after-order");
    for(unsigned mode=0;mode<9;++mode){auto r=good(*config);
        if(mode==0)r.unknown=true;
        if(mode==1)r.reconciliationRequired=true;
        if(mode==2)r.canceled=true;
        if(mode==3)r.postOrder.observed=false;
        if(mode==4)r.postOrder.ids.swapItemsAt(0,1);
        if(mode==5)r.postOrder.ids.removeLast();
        if(mode==6)r.finished=false;
        if(mode==7)r.refusal=QStringLiteral("late-proof-refused");
        if(mode==8)r.postOrder.ids[1]=r.postOrder.ids[0];
        check(mutationReply(original,r).kind==4,"bad evidence never success or safe retry");
    }
    reader_insertion_entry::Result refusal;refusal.finished=true;
    check(mutationReply(original,refusal).kind==3&&mutationReply(original,refusal).rejection==2,"known executor refusal");
    refusal.creation.attempted=true;check(mutationReply(original,refusal).kind==4,"attempt cannot become safe retry");
    refusal.creation.attempted=false;refusal.core.forwardCommitted=true;check(mutationReply(original,refusal).kind==4,"committed forward cannot become safe retry");
    for(unsigned mode=0;mode<5;++mode){auto r=original;
        if(mode==0)r.operation={};
        if(mode==1)r.target=r.facts.page;
        if(mode==2)r.facts.page=QByteArray(16,99);
        if(mode==3)r.kind=2;
        if(mode==4){r.facts.order.clear();for(int i=1;i<=17;++i)r.facts.order.push_back(QByteArray(16,char(i)));r.facts.page=r.facts.order[0];r.target=QByteArray(16,80);}
        check(!mutationConfig(r,deadline),"invalid or unsupported request refuses conversion");
    }
    for(const QByteArray mode:{"normal","unknown","before-dispatch","executor-refusal","capacity","deadline","disconnect","destroy","selection-disabled","editor","editor-long","editor-full","editor-other-id","editor-no-permission","editor-unready"}){
        if (hosted && mode == "editor") continue;
        QTemporaryDir directory;check(directory.isValid(),"owned directory");auto c=endpointConfig(directory.path());
        unsigned starts=0;reader_insertion_entry::Config frozen;QByteArray nonce;reader_insertion_entry::Permit permit;
        reader_worker_native::ResidentMutation::Completion complete;
        auto *backend=new MutationBackend([&](QQuickWindow*w,reader_insertion_entry::Config cfg,QByteArray n,reader_insertion_entry::Permit p,auto done){
            ++starts;check(w==&window&&p(),"fresh window and live lease");frozen=std::move(cfg);nonce=std::move(n);permit=std::move(p);complete=std::move(done);return mode!="before-dispatch";
        },[&]{return mode=="capacity";});
        QPointer<MutationBackend> guarded(backend);std::chrono::steady_clock::time_point leaseDeadline;
        std::unique_ptr<EditorView> view;
        Library library;
        xofm::libs::library::DocumentController controller;
        std::unique_ptr<resident::EditorInsertion> job;
        const bool editor = mode.startsWith("editor");
        auto editorConfig = *config;
        auto call = original;
        if (mode == "editor-long" || mode == "editor-full") {
            auto &request = editorConfig.request;
            const int count = mode == "editor-long" ? 256 : 257;
            request.expectedPages.clear();
            call.facts.order.clear();
            for (int i = 1; i <= count; ++i) {
                const auto id = QStringLiteral("20000000-0000-0000-0000-%1").arg(i, 12, 10, QLatin1Char('0'));
                request.expectedPages.append(id);
                call.facts.order.push_back(QUuid(id).toRfc4122());
            }
            request.sourceIndex = count / 2;
            request.sourcePageId = request.expectedPages[request.sourceIndex];
            call.facts.page = call.facts.order[request.sourceIndex];
        }
        if (editor) {
            view = std::make_unique<EditorView>();
            prepareEditor(*view, library, controller, editorConfig, mode == "editor-other-id");
            library.facade.ready = mode != "editor-unready";
        }
        resident::Endpoint server(c,[&](auto lease){
            leaseDeadline=lease->deadline();
            if (!editor) { if(guarded)guarded->submit(std::move(lease)); return; }
            job = std::make_unique<resident::EditorInsertion>();
            const auto allowed = [&mode] { return mode != "editor-no-permission"; };
            check(job->handleActive(server, lease, allowed), "active editor request handled");
            check(!job->handleActive(server, lease, allowed), "no repeated dispatch");
        });
        check(backend->attach(&server)&&server.start(),"endpoint attached and admitted");QLocalSocket peer;
        peer.connectToServer(c.directory+"/sdk.sock");until([&]{return peer.state()==QLocalSocket::ConnectedState;});
        resident::Frame hello;hello.runtime=c.runtime;hello.client=QByteArray(16,5);hello.server=QByteArray(16,0);hello.operation=QByteArray(16,6);
        check(peer.write(resident::encode(hello))>0,"hello sent");const auto ready=receive(peer);
        call.runtime=ready.runtime;call.client=ready.client;call.server=ready.server;call.sequence=1;
        if(mode=="selection-disabled"){call.kind=3;call.target=call.facts.order[2];}
        check(peer.write(resident::encode(call))>0,"mutation sent");
        if (editor) {
            const auto reply = receive(peer);
            const int expectedCalls = mode == "editor-no-permission" || mode == "editor-unready" || mode == "editor-full" ? 0 : 1;
            check(controller.calls == expectedCalls && !starts, "controller dispatch follows host permission");
            check(reply.requestDigest == resident::fingerprint(call) && reply.operation == call.operation &&
                  reply.sequence == call.sequence, "response on the same editor request");
            auto expected = call.facts.order;
            expected.insert(expected.begin() + editorConfig.request.sourceIndex + 1, call.target);
            if (mode == "editor" || mode == "editor-long") {
                check(reply.kind == 1 && reply.target == call.target && reply.facts.document == call.facts.document &&
                      reply.facts.order == expected, "middle insertion preserves the original pages");
                auto followup = [&](quint8 kind, quint64 sequence) {
                    auto query = call;
                    query.kind = kind;
                    query.sequence = sequence;
                    if (kind == 0) {
                        query.operation = QByteArray(16, 14);
                        query.target.clear();
                        query.facts = {};
                    }
                    check(peer.write(resident::encode(query)) > 0, "follow-up sent");
                    const auto sample = receive(peer);
                    check(sample.requestDigest == resident::fingerprint(query) && sample.operation == query.operation &&
                          sample.sequence == query.sequence, "follow-up matches its original request");
                    return sample;
                };
                const auto observed = followup(0, 2);
                check(observed.kind == 0 && observed.facts.document == call.facts.document &&
                      observed.facts.page == call.facts.page && observed.facts.order == expected,
                      "fresh Observe identifies the original selection in the updated order");
                const auto reconciled = followup(2, 3);
                check(reconciled.kind == 2 && reconciled.targetPresent && reconciled.facts.document == call.facts.document &&
                      reconciled.facts.order == expected && controller.calls == 1,
                      "Reconcile finds the target without submitting again");
            } else if (mode == "editor-other-id") {
                check(reply.kind == 4 && job->unresolved(), "other inserted ID keeps the edit unsettled");
            } else {
                check(reply.kind == 3 && view->document.pages == editorConfig.request.expectedPages,
                      "a refused insert leaves the document unchanged");
            }
        } else if(mode=="selection-disabled"){
            const auto reply=receive(peer);check(reply.kind==3&&reply.rejection==0&&!starts,"unqualified selection is unsupported without insertion dispatch");
            check(reply.requestDigest==resident::fingerprint(call)&&reply.operation==call.operation,"disabled selection retains exact request correlation");
        }else if(mode=="capacity"){
            const auto reply=receive(peer);check(reply.kind==3&&reply.rejection==4&&!starts,"busy refuses before executor");
        }else {
            until([&]{return starts==1;});check(nonce==call.operation.toHex()&&frozen.absoluteDeadline==leaseDeadline,"exact nonce and immutable deadline");
            check(frozen.request.documentId==config->request.documentId&&frozen.request.expectedPages==config->request.expectedPages&&frozen.request.targetPageId==config->request.targetPageId,"original historical facts retained");
            if(mode=="deadline"||mode=="disconnect"||mode=="destroy"){
                if(mode=="deadline")pump(350);
                if(mode=="disconnect"){peer.abort();pump();}
                if(mode=="destroy"){delete backend;backend=nullptr;}
                check(!permit(),"lost scope revokes action authority");complete(good(frozen));pump();check(!peer.bytesAvailable(),"late completion not published");
            }else {
                if(mode!="before-dispatch"){
                    auto r=good(frozen);if(mode=="unknown")r.unknown=true;
                    if(mode=="executor-refusal"){r={};r.finished=true;}
                    complete(r);
                }
                const auto reply=receive(peer);check(reply.requestDigest==resident::fingerprint(call)&&reply.operation==call.operation&&reply.sequence==call.sequence,"response exact request correlation");
                if(mode=="normal")check(reply.kind==1&&reply.target==call.target&&reply.facts.order.size()==4,"observed reply");
                if(mode=="unknown")check(reply.kind==4,"uncertain reply");
                if(mode=="before-dispatch")check(reply.kind==3&&reply.rejection==1,"not consumed reply");
                if(mode=="executor-refusal")check(reply.kind==3&&reply.rejection==2,"executor pre-mutation reply");
                check(!permit(),"publication consumes lease");
            }
        }
        delete backend;complete={};permit={};
    }
    if (hosted) hostedEditor(args[2], original, config->request.sourceIndex);
    std::printf("resident mutation backend: %u checks PASS\n",checks);
}
