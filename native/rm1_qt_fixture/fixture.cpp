// Owned Qt application and its supervisor. No tablet data or editing API.
#include "../resident/activation.h"
#include <QDir>
#include <QElapsedTimer>
#include <QGuiApplication>
#include <QProcess>
#include <QSocketNotifier>
#include <QTemporaryDir>
#include <cstdio>

namespace entry {
struct Id {
    QString text;
    bool operator==(const Id &other) const { return text == other.text; }
    bool operator!=(const Id &other) const { return !(*this == other); }
};
}
Q_DECLARE_METATYPE(entry::Id)

static QString syntheticId(int n) {
    return QStringLiteral("10000000-0000-4000-8000-%1").arg(n, 12, 10, QLatin1Char('0'));
}
constexpr int PageCount = 20, Selected = 17;

// The order sampler checks these native Qt declaring classes and metatypes.
// Supply just the read surface, without the mutation fixture's controller.
class QmlEntryWrapper : public QObject {
    Q_OBJECT
};
class QmlDocumentWrapper final : public QmlEntryWrapper {
    Q_OBJECT
    Q_PROPERTY(entry::Id id READ id CONSTANT)
    Q_PROPERTY(int pageCount READ pageCount NOTIFY pageCountChanged)
    Q_PROPERTY(bool loadError READ loadError CONSTANT)
public:
    QStringList pages;
    mutable int reads = 0;
    QmlDocumentWrapper() {
        for (int i = 1; i <= PageCount; ++i) pages.append(syntheticId(i));
    }
    entry::Id id() const { ++reads; return {syntheticId(100)}; }
    int pageCount() const { ++reads; return int(pages.size()); }
    bool loadError() const { ++reads; return false; }
    Q_INVOKABLE QString idForPage(int index) const { ++reads; return pages.value(index); }
    Q_INVOKABLE int pageForId(QString page) const { ++reads; return int(pages.indexOf(page)); }
signals:
    void pageCountChanged();
    void pageMapChanged();
};

namespace xofm::libs::library {
class DocumentController final : public QObject {
    Q_OBJECT
    Q_PROPERTY(QObject *library READ library CONSTANT)
    QObject *store_;
public:
    explicit DocumentController(QObject *store) : store_(store) {}
    QObject *library() const { return store_; }
};
}

// Reuse only the owned QML view and the separate library facade.
#define READER_SELECTED_VIEW_WITH_CREATION_WITNESS
#include "reader_selected_view_fixture.cpp"
#include "fixture.moc"

namespace {
using namespace remarkable::resident;

void signalReady() {
    std::puts("ready");
    std::fflush(stdout);
}

int child(QGuiApplication &app) {
    registerSelectedViewFixture();
    qRegisterMetaType<entry::Id>("entry::Id");
    QMetaType::registerConverter<entry::Id, QString>([](const entry::Id &id) { return id.text; });
    Library library;
    DocumentController controller(&library);
    SelectedViewFixture<QmlDocumentWrapper> view;
    const auto original = view.document.pages;
    library.facade.result = &view.document;
    view.engine.rootContext()->setContextProperty("externalFacade", &library.facade);
    view.engine.rootContext()->setContextProperty("externalCreation", &controller);
    view.controller.setPageId(original.at(Selected));
    require(view.reader->setProperty("currentPage", Selected), "set owned selection");
    QElapsedTimer timer;
    timer.start();
    while (QGuiApplication::focusWindow() != &view.window || !view.window.isActive()) {
        require(timer.elapsed() < 4000, "owned view did not gain focus");
        QCoreApplication::processEvents(QEventLoop::AllEvents, 5);
    }

    int reads = 0;
    QSocketNotifier control(STDIN_FILENO, QSocketNotifier::Read);
    QObject::connect(&control, &QSocketNotifier::activated, &app, [&] {
        char action = 0;
        require(::read(STDIN_FILENO, &action, 1) == 1, "supervisor control");
        switch (action) {
        case 'B':
            reads = view.document.reads;
            view.current->pageRead = [] { require(false, "unsupported command inspected scene"); };
            break;
        case 'E':
            require(view.document.reads == reads, "unsupported command inspected document");
            view.current->pageRead = {};
            break;
        case 'H':
            // Lose the visible Reader inside a property read. Its saved ID,
            // current page and order deliberately remain available.
            view.current->pageRead = [&view] { view.reader->setVisible(false); };
            break;
        case 'R':
            require(!view.reader->isVisible(), "Reader was not hidden during observation");
            view.reader->setVisible(true);
            break;
        case 'Q':
            require(view.document.pages == original && view.controller.pageId() == original.at(Selected) &&
                    view.reader->property("currentPage").toInt() == Selected, "selection or order changed");
            app.quit();
            return;
        default: require(false, "unknown fixture control");
        }
        signalReady();
    });
    signalReady();
    return app.exec();
}

QByteArray digest(const QString &path) {
    QFile file(path);
    QCryptographicHash hash(QCryptographicHash::Sha256);
    require(file.open(QIODevice::ReadOnly) && hash.addData(&file), "hash fixture artifact");
    return hash.result();
}

Frame exchange(QLocalSocket &peer, const Frame &request) {
    const auto bytes = encode(request);
    require(!bytes.isEmpty() && decode(bytes.mid(4)).has_value(), "valid fixture request");
    require(peer.write(bytes) == bytes.size(), "send fixture request");
    Decoder decoder;
    QElapsedTimer deadline;
    deadline.start();
    for (;;) {
        const auto remaining = 6000 - deadline.elapsed();
        require(remaining > 0 && (peer.bytesAvailable() || peer.waitForReadyRead(int(remaining))),
                "bounded fixture response");
        const auto input = peer.readAll();
        const auto result = decoder.feed(input);
        require(!result.error && result.consumed == input.size(), "one valid fixture response");
        if (!result.frame) continue;
        const auto &reply = *result.frame;
        require(reply.runtime == request.runtime && reply.client == request.client &&
                reply.operation == request.operation && reply.sequence == request.sequence,
                "response identity");
        if (request.message == 0)
            require(reply.message == 1 && validId(reply.server), "authenticated ready");
        else
            require(reply.message == 3 && reply.server == request.server &&
                    reply.requestDigest == fingerprint(request), "correlated response");
        return reply;
    }
}

enum class Trial { Mismatch, Hosted, ObserveOnce };

void run(const QString &root, Trial trial) {
    const bool mismatch = trial == Trial::Mismatch;
    QTemporaryDir directory(QDir::tempPath() + QStringLiteral("/buddy-observe-XXXXXX"));
    require(directory.isValid(), "private admission directory");
    const auto executable = QCoreApplication::applicationFilePath();
    auto hashes = digest(root + "/profile.json") + digest(executable) +
                  digest(root + "/generic/libbuddyobserve.so");
    if (mismatch) hashes[0] = char(hashes.at(0) ^ 1);
    const auto boot = bootIdentity();
    const auto nonce = QUuid::createUuid().toRfc4122();
    detail::Writer admission;
    admission.bytes = "RSDKACT1" + hashes + boot + nonce;
    admission.number<quint32>(::geteuid());
    admission.number<quint32>(::getpid());
    admission.number<quint64>(processStart(::getpid()));
    admission.number<quint64>(bootMilliseconds() + 30000);
    admission.number<quint32>(5000);
    admission.number<quint32>(0);
    QFile file(directory.filePath("admission.bin"));
    require(admission.bytes.size() == 168 && file.open(QIODevice::WriteOnly | QIODevice::NewOnly) &&
            file.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner) &&
            file.write(admission.bytes) == 168 && file.flush(), "one-use admission");
    file.close();

    QProcess process;
    process.setProcessChannelMode(QProcess::ForwardedErrorChannel);
    process.start(executable, {"--child", "-plugin", "buddyobserve:" + directory.path()});
    require(process.waitForStarted(5000), "launch owned child");
    const auto control = [&](char action) {
        if (action) require(process.write(&action, 1) == 1, "send fixture control");
        require((process.canReadLine() || process.waitForReadyRead(8000)) &&
                process.readLine() == "ready\n", "fixture did not acknowledge control");
    };
    control(0);
    const auto path = directory.filePath("sdk.sock");
    require(QFile::exists(directory.filePath("admission.consumed")) == !mismatch &&
            QFile::exists(path) == !mismatch, "profile binding and endpoint publication");
    if (!mismatch) {
        detail::Writer identity;
        identity.bytes = hashes + boot;
        identity.number<quint32>(quint32(process.processId()));
        identity.number<quint64>(processStart(process.processId()));
        identity.bytes += nonce;
        QLocalSocket peer;
        peer.connectToServer(path);
        require(peer.state() == QLocalSocket::ConnectedState || peer.waitForConnected(5000),
                "connect to admitted observer");
        Frame hello;
        hello.runtime = identity.bytes;
        hello.client = QUuid::createUuid().toRfc4122();
        hello.server = QByteArray(16, 0);
        hello.operation = QUuid::createUuid().toRfc4122();
        const auto ready = exchange(peer, hello);
        Facts expected;
        expected.document = QUuid(syntheticId(100)).toRfc4122();
        for (int i = 1; i <= PageCount; ++i) expected.order.push_back(QUuid(syntheticId(i)).toRfc4122());
        expected.page = expected.order.at(Selected);
        quint64 sequence = 0;
        const auto call = [&](quint8 kind) {
            auto request = ready;
            request.message = 2;
            request.sequence = ++sequence;
            request.operation = QUuid::createUuid().toRfc4122();
            request.kind = kind;
            // Each wire command serializes only its own fields.
            request.facts = expected;
            request.target = kind <= 2 ? QUuid(syntheticId(101)).toRfc4122() :
                expected.order.at(kind == 15 ? Selected - 1 : Selected + 1);
            request.draft.id = QUuid::createUuid().toRfc4122();
            request.draft.before = "Title\n";
            request.draft.after = " end";
            request.draft.commit = "\n";
            request.draft.text = "fixture";
            request.draft.replaceStart = 1;
            request.draft.replaceEnd = 4;
            request.inkRegion = {1, 1, 10, 10};
            return exchange(peer, request);
        };
        const auto stable = [&] {
            const auto reply = call(0);
            require(reply.kind == 0 && reply.facts.document == expected.document &&
                    reply.facts.page == expected.page && reply.facts.order == expected.order,
                    "selected page and complete editor order");
        };
        stable();
        if (trial == Trial::Hosted) {
            control('B');
            // Commands 7 through 9 are outside this build's protocol features.
            for (int kind : {1, 2, 3, 4, 5, 6, 10, 11, 12, 13, 14, 15, 16, 17, 18}) {
                const auto reply = call(quint8(kind));
                require(reply.kind == 3 && reply.rejection == 0, "non-observe command admitted");
            }
            control('E');
            stable();
            control('H');
            for (int i = 0; i < 2; ++i) {
                const auto reply = call(0);
                require(reply.kind == 3 && reply.rejection == 3, "lost or hidden scene supplied facts");
            }
            control('R');
            stable();
        }
    }
    require(process.write("Q", 1) == 1 && process.waitForFinished(5000) &&
            process.exitStatus() == QProcess::NormalExit && process.exitCode() == 0,
            "child finished with its original selection");
}
}

int main(int argc, char **argv) {
    // Never open a window on the tablet's panel. Check the command line
    // before Qt can consume a platform override or extra plugin arguments.
    const bool childArgs = argc == 4 && QByteArray(argv[1]) == "--child" &&
        QByteArray(argv[2]) == "-plugin" && QByteArray(argv[3]).startsWith("buddyobserve:/");
    const bool once = argc == 3 && QByteArray(argv[1]) == "--observe-once";
    require(childArgs || ((argc == 2 || once) && QByteArray(argv[argc - 1]).startsWith('/')),
            "fixture [--observe-once] ABSOLUTE_OUTPUT_DIRECTORY");
    require(qgetenv("QT_QPA_PLATFORM") == "offscreen" && qgetenv("QT_QUICK_BACKEND") == "software",
            "offscreen software rendering required");
    QGuiApplication app(argc, argv);
    require(QGuiApplication::platformName() == "offscreen", "unexpected fixture platform");
    const auto args = app.arguments();
    if (childArgs) return child(app);
    if (once) {
        run(args.last(), Trial::ObserveOnce);
        std::puts("observed synthetic page 18 of 20, complete order verified");
        return 0;
    }
    run(args.at(1), Trial::Mismatch);
    run(args.at(1), Trial::Hosted);
    std::puts("PASS hosted RM1 Qt observation fixture: identity, full order, command isolation, selection loss");
}
