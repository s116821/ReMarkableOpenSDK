#pragma once
// Experimental public-accessor diagnostic. Never an action or lifetime lease.
#include <QElapsedTimer>
#include <QEvent>
#include <QGuiApplication>
#include <QMetaMethod>
#include <QMetaProperty>
#include <QPointer>
#include <QQmlContext>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQmlExpression>
#include <QQuickItem>
#include <QQuickWindow>
#include <QRegularExpression>
#include <QScopeGuard>
#include <QSet>
#include <QThread>
#include <QVariant>
#include <functional>

namespace reader_selected {
// Cooperative research cap, not a preemptive timeout or UI responsiveness SLA.
inline constexpr int MaxObservationMs = 20000;
struct Observation {
    QString refusal;
    QString documentId, pageId;
    int pageIndex = -1, pageCount = -1;
    int status = -1, pageStatus = -1;
    bool observed = false, mapCoherent = false;
    bool loading = true, pageError = true, documentError = true, awaitingTiles = true, pendingTiles = true, working = true;
    // A sampled status conjunction only: not a render fence or an action gate.
    bool ready = false;
    // Optional source relationship only; never a mutation or ownership lease.
    bool creationJoinObserved = false;
    // Even an accepted snapshot establishes none of these authorities.
    bool nativeAuthority = false, renderAuthority = false, durableAuthority = false;
    // Only a fixed stage label. A refusal still carries no document or page.
    const char *refusalStage = "prepare";
};

// Synchronous research hook only. Borrowed objects, the actual native QVariant
// and its permission function must not escape this call. An action can change
// notifications after dispatch, so its Observation is explicitly BEFORE action.
using ValidatedWorkerAction = std::function<void(QObject *, const QVariant &, QObject *,
    const Observation &, const std::function<bool()> &)>;
using ValidatedSourceAction = std::function<void(QObject *, QObject *, QObject *, const QVariant &,
    const Observation &, const std::function<bool()> &)>;

// A return visit need not have keyboard focus. Expose the unique editor
// only inside the guarded sample of the selected page.
struct SelectedEditor {
    QQuickItem *field, *reader, *device, *scene;
};
using ValidatedEditorAction = std::function<void(SelectedEditor, const Observation &,
    const std::function<bool()> &)>;
// A prefetched previous scene may be hidden. Its controller is borrowed
// for a synchronous query only. Discard the result if the sample fails.
using ValidatedPreviousAction = std::function<void(QObject *, const QString &,
    const Observation &, const std::function<bool()> &)>;

namespace detail {
inline constexpr char CreationControllerClass[] = "xofm::libs::library::DocumentController";
inline constexpr char CreationLibraryClass[] = "xofm::libs::library::Library";
inline constexpr char LibraryFacadeClass[] = "xofm::libs::library::qml::LibraryFacade";
class Epoch final : public QObject {
    Q_OBJECT
public:
    quint64 value = 0;
    bool eventFilter(QObject *, QEvent *) override { ++value; return false; }
public slots:
    void changed() { ++value; }
};
struct Entry { bool busy = false, reentered = false; };
inline thread_local Entry entry;
struct EntryScope {
    EntryScope() { entry.busy = true; entry.reentered = false; }
    ~EntryScope() { entry.busy = false; }
};

class Sample {
    QPointer<QGuiApplication> app;
    QPointer<QQuickWindow> window;
    QPointer<QQuickItem> root;
    QPointer<QQmlEngine> engine;
    QPointer<QQmlContext> lexicalSeed;
    QPointer<QObject> creationController;
    bool joinRequested;
    ValidatedWorkerAction workerAction;
    ValidatedSourceAction sourceAction;
    QElapsedTimer timer;
    int budget;
    const std::function<bool()> &permit;
    Epoch epoch;
    QList<QPointer<QObject>> retained;
    // A separate bounded discovery census; these objects do not consume the
    // smaller relationship-object budget merely because they are direct children.
    QList<QPointer<QObject>> discoveryGuards;
    QSet<QPair<QObject *, int>> watched;
    quint64 baseline = 0;
    QString failure;

    bool no(const char *reason) { if (failure.isEmpty()) failure = QString::fromLatin1(reason); return false; }
    bool retain(QObject *p) {
        QPointer<QObject> pin = p;
        if (!pin || pin->thread() != QThread::currentThread()) return no("object-thread-or-lifetime");
        // The property and signal watches for one item usually follow its first pin.
        if (retained.lastIndexOf(pin) >= 0) return true;
        if (retained.size() >= 640) return no("object-cap");
        retained.append(p);
        QObject::connect(p, &QObject::destroyed, &epoch, &Epoch::changed, Qt::DirectConnection);
        return pin ? true : no("object-thread-or-lifetime");
    }
    bool live(bool consultPermit = true) {
        if (!app || QCoreApplication::closingDown() || QThread::currentThread() != app->thread() ||
            !window || !root || !engine || window->thread() != app->thread() || engine->thread() != app->thread())
            return no("context-thread-or-lifetime");
        if (entry.reentered) return no("sample-reentered");
        if (epoch.value != baseline) return no("generation-changed");
        if (timer.elapsed() >= budget) return no("deadline");
        if (consultPermit && (!permit || !permit())) return no("canceled");
        if (!app || !window || !root || !engine || entry.reentered || epoch.value != baseline)
            return no("generation-changed");
        const auto *guiThread = app->thread();
        for (const auto &p : retained) {
            const auto *pinned = p.data();
            if (!pinned || pinned->thread() != guiThread) return no("object-thread-or-lifetime");
        }
        if (timer.elapsed() >= budget) return no("deadline");
        if (window->contentItem() != root || !window->isVisible() || !window->isActive() ||
            QGuiApplication::focusWindow() != window || qmlEngine(window) != engine)
            return no("window-or-engine-changed");
        return true;
    }
    bool signal(QObject *p, const char *signature) {
        QPointer<QObject> pin = p;
        if (!retain(pin) || !live() || !pin) return false;
        p = pin.data();
        const int i = p->metaObject()->indexOfSignal(signature);
        if (i < 0) return no("notification-missing");
        const QPair<QObject *, int> key(p, i);
        if (watched.contains(key)) return true;
        const int slot = epoch.metaObject()->indexOfSlot("changed()");
        if (!QObject::connect(p, p->metaObject()->method(i), &epoch, epoch.metaObject()->method(slot), Qt::DirectConnection))
            return no("notification-connect");
        watched.insert(key);
        return live();
    }
    bool watch(QObject *p, const char *name) {
        QPointer<QObject> pin = p;
        if (!retain(pin) || !live() || !pin) return false;
        p = pin.data();
        const QMetaObject *m = p->metaObject();
        if (m->propertyCount() > 512) return no("property-cap");
        const int i = m->indexOfProperty(name);
        if (i < 0) return no("property-missing");
        const QMetaProperty property = m->property(i);
        if (!property.isReadable()) return no("property-unreadable");
        if (property.isConstant()) return live();
        if (!property.hasNotifySignal()) return no("notification-missing");
        return signal(p, property.notifySignal().methodSignature().constData());
    }
    bool watchMany(QObject *p, std::initializer_list<const char *> names) {
        QPointer<QObject> pin = p;
        for (const char *name : names) if (!pin || !watch(pin, name)) return false;
        return true;
    }
    bool guardDiscovery(QObject *p) {
        QPointer<QObject> pin = p;
        if (!pin || pin->thread() != QThread::currentThread()) return no("object-thread-or-lifetime");
        if (discoveryGuards.size() >= 512 * 64) return no("discovery-guard-cap");
        discoveryGuards.append(pin);
        // Install before consulting permit: a callback can otherwise rename or
        // delete a previously scanned direct child without delivering an event.
        if (!QObject::connect(pin, &QObject::destroyed, &epoch, &Epoch::changed, Qt::DirectConnection) || !pin ||
            !QObject::connect(pin, &QObject::objectNameChanged, &epoch, &Epoch::changed, Qt::DirectConnection))
            return no("notification-connect");
        return live();
    }
    QVariant value(QObject *p, const char *name) {
        QPointer<QObject> pin = p;
        if (!retain(pin) || !live() || !pin) return {};
        p = pin.data();
        const int i = p->metaObject()->indexOfProperty(name);
        if (i < 0) { no("property-missing"); return {}; }
        const QVariant v = p->metaObject()->property(i).read(p);
        // A QVariant holds a bare QObject pointer. Pin a nonnull result before
        // post-read permit callbacks; null prefetched neighbors remain valid.
        // This assumes an accessor returns a live pointer, not corrupt storage.
        if (v.metaType().flags().testFlag(QMetaType::PointerToQObject)) {
            QPointer<QObject> returned = v.value<QObject *>();
            if (returned && !retain(returned)) return {};
        }
        if (!live() || !v.isValid()) { no("property-read"); return {}; }
        return v;
    }
    QObject *object(QObject *p, const char *name) {
        const QVariant v = value(p, name);
        if (!failure.isEmpty()) return nullptr;
        if (!v.metaType().flags().testFlag(QMetaType::PointerToQObject)) { no("object-type"); return nullptr; }
        QObject *result = v.value<QObject *>();
        if (!retain(result) || !live()) return nullptr;
        // Native wrappers may have external QObject ownership and no QML context.
        // A different associated engine is refused; absence grants no ownership.
        QQmlEngine *associated = qmlEngine(result);
        if (associated && associated != engine) { no("foreign-engine"); return nullptr; }
        return live() ? result : nullptr;
    }
    bool string(QObject *p, const char *name, QString &out) {
        const QVariant v = value(p, name);
        if (v.metaType().id() != QMetaType::QString) return no("string-type");
        out = v.toString(); return failure.isEmpty() && live();
    }
    bool integer(QObject *p, const char *name, int &out) {
        const QVariant v = value(p, name);
        if (v.metaType().id() != QMetaType::Int) return no("integer-type");
        out = v.toInt(); return failure.isEmpty() && live();
    }
    bool boolean(QObject *p, const char *name, bool &out) {
        const QVariant v = value(p, name);
        if (v.metaType().id() != QMetaType::Bool) return no("boolean-type");
        out = v.toBool(); return failure.isEmpty() && live();
    }
    bool enumeration(QObject *p, const char *name, const char *key, int &out, int &wanted) {
        QPointer<QObject> pin = p;
        if (!retain(pin) || !live() || !pin) return false;
        p = pin.data();
        const int i = p->metaObject()->indexOfProperty(name);
        if (i < 0) return no("enum-missing");
        const QMetaProperty property = p->metaObject()->property(i);
        const QMetaEnum e = property.enumerator();
        bool found = false; wanted = e.keyToValue(key, &found);
        if (!property.isEnumType() || !found) return no("enum-key-missing");
        const QVariant v = value(p, name);
        bool ok = false; out = v.toInt(&ok);
        return ok && live() ? true : no("enum-value");
    }
    QQmlContext *scope(QObject *owner, QObject *seed, QObject *expectedDevice) {
        QPointer<QObject> ownerPin = owner, seedPin = seed, devicePin = expectedDevice;
        if (!retain(ownerPin) || !retain(seedPin) || !retain(devicePin) || !live()) return nullptr;
        if (seedPin->parent() != ownerPin || qmlEngine(seedPin) != engine) {
            no("foreign-helper-context"); return nullptr;
        }
        // A composite root can expose its caller's creation context. Its direct
        // in-component helper exposes the Reader's internal lexical namespace.
        // Only bounded parent ascent is allowed, with both exact scoped ids.
        QPointer<QQmlContext> c = qmlContext(seedPin);
        lexicalSeed = c;
        for (int depth = 0; c && depth < 16; ++depth) {
            if (!retain(c) || !live() || !c->isValid() || c->engine() != engine) return nullptr;
            if (c->objectForName(QStringLiteral("root")) == ownerPin) {
                if (c->objectForName(QStringLiteral("sceneView")) != devicePin) {
                    no("lexical-device-mismatch"); return nullptr;
                }
                return live() ? c.data() : nullptr;
            }
            if (!live()) return nullptr;
            c = c->parentContext();
        }
        no("lexical-root-missing"); return nullptr;
    }
    bool visual(QQuickItem *p, bool consultPermit = true) {
        QPointer<QQuickItem> pin = p;
        if (!retain(pin) || !live(consultPermit) || !pin) return false;
        p = pin.data();
        return p->thread() == app->thread() && p->window() == window && p->isVisible() && p->isEnabled() && live(consultPermit);
    }
    bool id(QObject *document, QString &out) {
        if (!live()) return false;
        // Fixed expression only; neither caller input nor source text is evaluated.
        // A canonical textual key is not proof of backing-Document identity.
        QQmlExpression expression(engine->rootContext(), document, QStringLiteral("String(id)"));
        const QVariant v = expression.evaluate();
        if (!live() || expression.hasError() || v.metaType().id() != QMetaType::QString) return no("document-id-conversion");
        out = v.toString();
        static const QRegularExpression uuid(QStringLiteral("^[0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12}$"));
        return uuid.match(out).hasMatch() && out != QStringLiteral("00000000-0000-0000-0000-000000000000")
            ? true : no("document-id-format");
    }
    bool nativeClass(QObject *p, const char *name) {
        QPointer<QObject> pin = p;
        if (!retain(pin) || !live()) return false;
        QQmlEngine *associated = qmlEngine(pin);
        if (associated && associated != engine) return no("foreign-engine");
        const QMetaObject *m = pin->metaObject();
        for (int depth = 0; m && depth < 16; ++depth, m = m->superClass())
            if (qstrcmp(m->className(), name) == 0) return live();
        return no("creation-type");
    }
    QObject *lookup(QObject *library, const char *owner, QObject *document) {
        QPointer<QObject> lib = library, doc = document;
        if (!nativeClass(lib, owner) || !live() || !doc) return nullptr;
        // Preserve the native metatype and its owned QVariant storage. Neither
        // a QString conversion nor a reconstructed entry::Id layout is needed.
        const QVariant nativeId = value(doc, "id");
        if (!failure.isEmpty() || !nativeId.isValid() || nativeId.metaType().flags().testFlag(QMetaType::IsPointer) || !live()) return nullptr;
        QMetaMethod method;
        int matches = 0;
        const QMetaObject *m = lib->metaObject();
        if (m->methodCount() > 512) { no("method-cap"); return nullptr; }
        for (int i = 0; i < m->methodCount(); ++i) {
            const QMetaMethod candidate = m->method(i);
            if (candidate.name() != "entryForId") continue;
            ++matches;
            method = candidate;
        }
        if (matches != 1 || !method.isValid() || method.access() != QMetaMethod::Public ||
            (method.methodType() != QMetaMethod::Method && method.methodType() != QMetaMethod::Slot) ||
            qstrcmp(method.enclosingMetaObject()->className(), owner) != 0 ||
            method.parameterCount() != 1 || method.parameterMetaType(0) != nativeId.metaType() ||
            !method.returnMetaType().flags().testFlag(QMetaType::PointerToQObject)) {
            no("creation-lookup-method"); return nullptr;
        }
        const QMetaType resultType = method.returnMetaType();
        const QByteArray argumentName = method.parameterTypes().first();
        const char *resultName = method.typeName();
        QVariant result(resultType);
        if (argumentName.isEmpty() || !resultName || !*resultName || !result.isValid() || !live() || !lib || !doc) return nullptr;
        const bool called = method.invoke(lib, Qt::DirectConnection,
            QGenericReturnArgument(resultName, result.data()),
            QGenericArgument(argumentName.constData(), nativeId.constData()));
        // The lookup may allocate/cache a wrapper. Guard its returned pointer
        // before any post-call callback; do not change QObject/QML ownership.
        QPointer<QObject> returned = called ? result.value<QObject *>() : nullptr;
        if (!called || !returned) { no("creation-lookup-refused"); return nullptr; }
        if (!retain(returned) || !live()) return nullptr;
        QQmlEngine *associated = qmlEngine(returned);
        if (associated && associated != engine) { no("foreign-engine"); return nullptr; }
        return live() ? returned.data() : nullptr;
    }
public:
    Sample(QQuickWindow *w, const std::function<bool()> &permission, int ms,
           QObject *creation = nullptr, bool join = false, ValidatedWorkerAction action = {}, ValidatedSourceAction source = {})
        : creationController(creation), joinRequested(join), workerAction(std::move(action)), sourceAction(std::move(source)), budget(ms), permit(permission) {
        timer.start();
        app = qobject_cast<QGuiApplication *>(QCoreApplication::instance());
        if (!app || QThread::currentThread() != app->thread() || !w || w->thread() != app->thread()) {
            no("application-thread"); return;
        }
        window = w; root = w->contentItem(); engine = qmlEngine(w);
        if (ms < 1 || ms > MaxObservationMs) no("budget-invalid");
        // Any nested event delivery invalidates this cooperative sample. Never
        // suppress the event or pump an event loop to obtain a better result.
        app->installEventFilter(&epoch);
    }
    Observation run(QQuickItem *editor = nullptr, QObject *facade = nullptr,
                    const ValidatedEditorAction &editorAction = {},
                    const ValidatedPreviousAction &previousAction = {}) {
        const QPointer<QObject> libraryFacade(facade);
        QPointer<QQuickItem> field(editor);
        Observation r;
        const char *stage = "window";
        const auto refuse = [&] {
            Observation f;
            f.refusalStage = stage;
            f.refusal = failure.isEmpty() ? QStringLiteral("relationship-refused") : failure;
            return f;
        };
        if (!failure.isEmpty() || !live() || !retain(window) || !retain(root) || !retain(engine)) return refuse();
        if (!signal(app, "focusWindowChanged(QWindow*)") || !signal(window, "activeChanged()") ||
            !signal(window, "visibleChanged(bool)")) return refuse();
        stage = "library";
        QPointer<QObject> creationLibrary, entries;
        const char *entryOwner = CreationLibraryClass;
        if (joinRequested) {
            if (!nativeClass(creationController, CreationControllerClass) ||
                !watchMany(creationController, {"library"})) return refuse();
            creationLibrary = object(creationController, "library");
            if (!creationLibrary || !nativeClass(creationLibrary, CreationLibraryClass) || !creationLibrary)
                return refuse();
            // On 3.29 the controller exposes the backing store. Its QML
            // facade owns readiness and resolves the selected entry wrapper.
            entries = creationLibrary;
            if (creationLibrary->metaObject()->indexOfProperty("isReady") < 0) {
                stage = "library-facade";
                if (!libraryFacade || !nativeClass(libraryFacade, LibraryFacadeClass)) {
                    no("library-facade-missing"); return refuse();
                }
                entries = libraryFacade;
                entryOwner = LibraryFacadeClass;
            }
            bool ready = false;
            if (!watchMany(entries, {"isReady"}) || !boolean(entries, "isReady", ready) || !ready) {
                no("creation-library-unready"); return refuse();
            }
        }
        // Search every effectively visible and enabled visual branch within its
        // bounds. A valid selected chain requires both states. Retain/watch an
        // excluded boundary before pruning, so later reveal/enable (even ABA)
        // invalidates the census. Nonvisual service/model subtrees cannot hold
        // a valid direct helper of an eligible visual Reader root.
        stage = "discovery";
        struct Node { QPointer<QQuickItem> p; int depth; };
        QList<Node> nodes{{root.data(), 0}};
        // Keep the ordered, guarded nodes for traversal. Addresses are only
        // membership keys for this sample and are never dereferenced.
        QSet<QQuickItem *> seen{root.data()};
        QList<QPointer<QObject>> helpers, containers;
        for (qsizetype n = 0; n < nodes.size(); ++n) {
            QPointer<QQuickItem> p = nodes[n].p;
            if (!live() || !p || !retain(p)) return refuse();
            if (!signal(p, "childrenChanged()") || !watchMany(p, {"objectName", "visible", "enabled"})) return refuse();
            const bool eligible = p->isVisible() && p->isEnabled();
            if (!live()) return refuse();
            if (!eligible) continue;
            const QString name = p->objectName();
            if (!live()) return refuse();
            if (name == QStringLiteral("SceneViewsRoot")) containers.append(QPointer<QObject>(p.data()));
            QList<QPointer<QObject>> direct;
            for (QObject *child : p->children()) direct.append(child);
            if (direct.size() > 64) { no("direct-child-cap"); return refuse(); }
            for (const auto &candidate : direct) {
                if (!guardDiscovery(candidate)) return refuse();
                if (candidate->objectName() == QStringLiteral("DocumentView.ToolSettings")) {
                    if (!retain(candidate) || !live()) return refuse();
                    helpers.append(candidate);
                }
            }
            QList<QPointer<QQuickItem>> children;
            for (QQuickItem *child : p->childItems()) children.append(child);
            if (!live()) return refuse();
            if (children.size() > 64) { no("visual-child-cap"); return refuse(); }
            for (const auto &child : children) {
                if (seen.contains(child.data())) continue;
                if (nodes.size() >= 512) { no("visual-node-cap"); return refuse(); }
                if (nodes[n].depth >= 32) { no("visual-depth-cap"); return refuse(); }
                seen.insert(child.data());
                nodes.append({child, nodes[n].depth + 1});
            }
        }
        if (helpers.size() != 1 || containers.size() != 1) { no("anchor-ambiguity"); return refuse(); }
        stage = "visual-owners";
        QPointer<QObject> helper = helpers.first();
        QPointer<QQuickItem> container = qobject_cast<QQuickItem *>(containers.first().data());
        QPointer<QQuickItem> reader = helper ? qobject_cast<QQuickItem *>(helper->parent()) : nullptr;
        QPointer<QQuickItem> device = container ? container->parentItem() : nullptr;
        if (!reader || !device || device->parentItem() != reader || !visual(reader) || !visual(device) || !visual(container)) return refuse();
        QPointer<QQmlContext> lexical = scope(reader, helper, device);
        if (!lexical || lexical->objectForName(QStringLiteral("sceneView")) != device || !live()) {
            no("lexical-device-mismatch"); return refuse();
        }
        stage = "reader-properties";
        if (!watchMany(reader, {"document", "currentPage", "currentPageId", "sceneController"}) ||
            !watchMany(helper, {"document"}) ||
            !watchMany(device, {"document", "sceneView", "nextSceneView", "previousSceneView", "page", "pageId", "controller", "status", "pageStatus", "isLoading", "pageError"})) return refuse();
        stage = "scene";
        QPointer<QObject> document = object(reader, "document");
        QPointer<QObject> controller = object(reader, "sceneController");
        QPointer<QQuickItem> current = qobject_cast<QQuickItem *>(object(device, "sceneView"));
        if (!document || !controller || !current || current->parentItem() != container || !visual(current)) return refuse();
        bool nativeScene = false;
        const QMetaObject *sceneMeta = current->metaObject();
        for (int depth = 0; sceneMeta && depth < 16; ++depth, sceneMeta = sceneMeta->superClass())
            if (qstrcmp(sceneMeta->className(), "SceneView") == 0) { nativeScene = true; break; }
        if (!nativeScene || !live()) { no("native-scene-type"); return refuse(); }
        stage = "scene-properties";
        const QList<QPointer<QQuickItem>> visualOwners{reader, device, container, current};
        for (const auto &item : visualOwners)
            if (!item || !watchMany(item, {"parent", "visible", "enabled"}) || !signal(item, "windowChanged(QQuickWindow*)")) return refuse();
        if (!watchMany(document, {"id", "pageCount", "loadError"}) || !signal(document, "pageMapChanged()") ||
            !watchMany(controller, {"pageId", "working"}) ||
            !watchMany(current, {"document", "controller", "pageId", "status", "pageStatus", "awaitingInitialTileSet", "tileManager"})) return refuse();
        QPointer<QObject> tiles = object(current, "tileManager");
        if (!tiles || !watchMany(tiles, {"pendingTiles"})) return refuse();
        const auto owners = [&](bool consultPermit = true) {
            return live(consultPermit) && helper && reader && device && container && current && document && controller && tiles && lexical &&
                helper->parent() == reader && qmlContext(helper) == lexicalSeed && qmlEngine(helper) == engine &&
                device->parentItem() == reader && container->parentItem() == device &&
                current->parentItem() == container && lexical->isValid() && lexical->engine() == engine &&
                lexical->objectForName(QStringLiteral("root")) == reader && lexical->objectForName(QStringLiteral("sceneView")) == device &&
                visual(reader, consultPermit) && visual(device, consultPermit) && visual(container, consultPermit) && visual(current, consultPermit);
        };
        const auto relationship = [&] {
            if (!owners()) return false;
            if (object(reader, "document") != document || object(helper, "document") != document || object(device, "document") != document ||
                object(current, "document") != document || object(reader, "sceneController") != controller ||
                object(device, "controller") != controller || object(current, "controller") != controller ||
                object(device, "sceneView") != current || object(current, "tileManager") != tiles) return false;
            // Null neighbors are valid. Read their typed values without retaining a null.
            for (const char *name : {"nextSceneView", "previousSceneView"}) {
                const QVariant neighbor = value(device, name);
                if (!neighbor.metaType().flags().testFlag(QMetaType::PointerToQObject) || neighbor.value<QObject *>() == current) return false;
            }
            return owners();
        };
        stage = "scene-links";
        if (!relationship()) return refuse();
        stage = "page-identity";
        QString deviceId, nativeId, controllerId;
        int devicePage = -1;
        if (!id(document, r.documentId) || !string(reader, "currentPageId", r.pageId) ||
            !string(device, "pageId", deviceId) || !string(current, "pageId", nativeId) || !string(controller, "pageId", controllerId) ||
            !integer(reader, "currentPage", r.pageIndex) || !integer(device, "page", devicePage) || !integer(document, "pageCount", r.pageCount)) return refuse();
        if (r.pageId.isEmpty() || r.pageId != deviceId || r.pageId != nativeId || r.pageId != controllerId ||
            r.pageIndex != devicePage || r.pageIndex < 0 || r.pageIndex >= r.pageCount) return refuse();
        QString mapped; int roundtrip = -1;
        if (!live() || !QMetaObject::invokeMethod(document, "idForPage", Qt::DirectConnection,
                Q_RETURN_ARG(QString, mapped), Q_ARG(int, r.pageIndex)) || !live() ||
            !QMetaObject::invokeMethod(document, "pageForId", Qt::DirectConnection,
                Q_RETURN_ARG(int, roundtrip), Q_ARG(QString, r.pageId)) || !live() || mapped != r.pageId || roundtrip != r.pageIndex) {
            no("page-map-refused"); return refuse();
        }
        stage = "page-status";
        int active = -1, pageReady = -1, facadeStatus = -1, facadePageStatus = -1;
        if (!enumeration(current, "status", "Active", r.status, active) || !enumeration(current, "pageStatus", "Ready", r.pageStatus, pageReady) ||
            !boolean(device, "isLoading", r.loading) || !boolean(device, "pageError", r.pageError) ||
            !boolean(document, "loadError", r.documentError) ||
            !integer(device, "status", facadeStatus) || !integer(device, "pageStatus", facadePageStatus) ||
            !boolean(current, "awaitingInitialTileSet", r.awaitingTiles) || !boolean(tiles, "pendingTiles", r.pendingTiles) ||
            !boolean(controller, "working", r.working)) return refuse();
        if (facadeStatus != r.status || facadePageStatus != r.pageStatus) return refuse();
        stage = "library-lookup";
        if (joinRequested) {
            if (!relationship() || !creationController || !creationLibrary ||
                object(creationController, "library") != creationLibrary || !live()) return refuse();
            if (lookup(entries, entryOwner, document) != document) {
                no("creation-wrapper-inconclusive"); return refuse();
            }
            bool ready = false;
            if (!creationController || !creationLibrary || !live() ||
                object(creationController, "library") != creationLibrary ||
                !entries || !boolean(entries, "isReady", ready) || !ready || !relationship()) return refuse();
            mapped.clear(); roundtrip = -1;
            if (!live() || !QMetaObject::invokeMethod(document, "idForPage", Qt::DirectConnection,
                    Q_RETURN_ARG(QString, mapped), Q_ARG(int, r.pageIndex)) || !live() ||
                !QMetaObject::invokeMethod(document, "pageForId", Qt::DirectConnection,
                    Q_RETURN_ARG(int, roundtrip), Q_ARG(QString, r.pageId)) || !live() ||
                mapped != r.pageId || roundtrip != r.pageIndex) {
                no("page-map-refused"); return refuse();
            }
            r.creationJoinObserved = true;
        }
        stage = "identity-recheck";
        QString finalId, finalPage;
        if (!id(document, finalId) || !string(reader, "currentPageId", finalPage) || finalId != r.documentId || finalPage != r.pageId ||
            !relationship() || !owners(false) || !live(false)) return refuse();
        r.observed = true; r.mapCoherent = true;
        r.ready = !r.loading && !r.pageError && !r.documentError && r.status == active && r.pageStatus == pageReady &&
            !r.awaitingTiles && !r.pendingTiles && !r.working;
        stage = "ready";
        if (previousAction) {
            stage = "previous-scene";
            if (workerAction || sourceAction || editorAction || editor || !r.creationJoinObserved ||
                !r.ready || r.pageIndex < 1 || !live()) return refuse();
            QPointer<QQuickItem> previous = qobject_cast<QQuickItem *>(object(device, "previousSceneView"));
            if (!previous || previous == current || !nativeClass(previous, "SceneView") ||
                !watchMany(previous, {"parent", "document", "controller", "pageId", "pageStatus"})) return refuse();
            QPointer<QObject> neighbor = object(previous, "controller");
            if (!neighbor || neighbor == controller ||
                !watchMany(neighbor, {"pageId", "defaultPortraitBounds"})) return refuse();
            const int index = r.pageIndex - 1;
            QString previousId;
            if (!string(previous, "pageId", previousId) || previousId.isEmpty() || previousId == r.pageId)
                return refuse();
            const auto sameNeighbor = [&] {
                QString viewId, controllerPage, mappedPage;
                int status = -1, ready = -1, inverse = -1;
                return relationship() && previous && neighbor && previous->parentItem() == container &&
                    object(device, "previousSceneView") == previous && object(previous, "document") == document &&
                    object(previous, "controller") == neighbor && string(previous, "pageId", viewId) &&
                    viewId == previousId && string(neighbor, "pageId", controllerPage) &&
                    viewId == controllerPage && enumeration(previous, "pageStatus", "Ready", status, ready) &&
                    status == ready && live() && QMetaObject::invokeMethod(document, "idForPage", Qt::DirectConnection,
                        Q_RETURN_ARG(QString, mappedPage), Q_ARG(int, index)) && live() && mappedPage == viewId &&
                    QMetaObject::invokeMethod(document, "pageForId", Qt::DirectConnection,
                        Q_RETURN_ARG(int, inverse), Q_ARG(QString, viewId)) && live() && inverse == index;
            };
            if (!sameNeighbor()) return refuse();
            try {
                previousAction(neighbor, previousId, r, [&] { return live(); });
            } catch (...) { no("previous-query-exception"); return refuse(); }
            if (!sameNeighbor()) return refuse();
        }
        if (workerAction || sourceAction || editorAction) {
            if ((workerAction && sourceAction) || (editorAction && (workerAction || sourceAction || editor))) {
                no("source-action-ambiguity"); return refuse();
            }
            if (!joinRequested || !r.creationJoinObserved || !r.ready || !controller || !creationController || !live()) {
                no("worker-source-unready"); return refuse();
            }
            QPointer<QObject> worker;
            if (workerAction) {
                const QMetaObject *meta = controller->metaObject();
                const int index = meta->indexOfProperty("worker");
                if (index < 0 || !meta->property(index).isConstant()) { no("worker-property-contract"); return refuse(); }
                worker = object(controller, "worker");
                if (!worker || !nativeClass(worker, "DocumentWorker") || !live()) return refuse();
            }
            const QVariant actualId = value(document, "id");
            QString checkedId;
            if (!actualId.isValid() || actualId.metaType().flags().testFlag(QMetaType::IsPointer) ||
                !id(document, checkedId) || checkedId != r.documentId || !relationship() || !live()) return refuse();
            if (editorAction) {
                // Reuse the bounded, watched visual census. Do not walk a fresh
                // subtree after proving which page is selected.
                for (const auto &node : nodes) {
                    auto *item = node.p.data();
                    if (!item || !current || !item->inherits("QQuickTextEdit") ||
                        !current->isAncestorOf(item) || !item->isVisible() || !item->isEnabled()) continue;
                    if (field) { no("editor-ambiguous"); return refuse(); }
                    field = item;
                }
            }
            const auto ownsField = [&] {
                if (!editor && !editorAction) return true;
                return field && current && window && current->isAncestorOf(field) &&
                    field->window() == window && field->isVisible() && field->isEnabled() &&
                    (editorAction || (window->activeFocusItem() == field && QGuiApplication::focusObject() == field));
            };
            if (!ownsField()) { no("editor-outside-scene"); return refuse(); }
            const std::function<bool()> guarded = [&] { return live() && ownsField(); };
            try {
                if (workerAction) workerAction(creationController, actualId, worker, r, guarded);
                else if (editorAction) editorAction({field, reader, device, current}, r, guarded);
                else sourceAction(reader, document, creationController, actualId, r, guarded);
            }
            catch (...) { Observation failed; failed.refusal = workerAction ? QStringLiteral("worker-action-exception") : QStringLiteral("source-action-exception"); return failed; }
            // Intentional native submission can change working/queue state or
            // destroy its old owners. Do not inspect that epoch or pointers here.
        }
        return r;
    }
};
} // namespace detail

inline Observation observe(QQuickWindow *window, const std::function<bool()> &permit = [] { return true; }, int budgetMs = 1000) {
    if (detail::entry.busy) { detail::entry.reentered = true; Observation r; r.refusal = QStringLiteral("sample-reentered"); return r; }
    detail::EntryScope scope;
    return detail::Sample(window, permit, budgetMs).run();
}

// The caller resolves the existing controller on this engine's GUI thread before
// entering the sample. No pointer escapes the call; no singleton is resolved here.
inline Observation observeWithCreationController(QQuickWindow *window, QObject *controller,
        const std::function<bool()> &permit = [] { return true; }, int budgetMs = 1000,
        ValidatedWorkerAction action = {}, ValidatedSourceAction source = {}) {
    if (detail::entry.busy) { detail::entry.reentered = true; Observation r; r.refusal = QStringLiteral("sample-reentered"); return r; }
    detail::EntryScope scope;
    return detail::Sample(window, permit, budgetMs, controller, true, std::move(action), std::move(source)).run();
}

// Explicit stateful preparation on the already admitted engine. Resolving an
// imported singleton may initialize it; this never creates a separate engine.
inline Observation observeCreationJoin(QQuickWindow *window,
        const std::function<bool()> &permit = [] { return true; }, int budgetMs = 1000,
        ValidatedWorkerAction action = {}, ValidatedSourceAction source = {}, QQuickItem *editor = nullptr,
        const ValidatedEditorAction &editorAction = {},
        const ValidatedPreviousAction &previousAction = {}) {
    const QPointer<QQuickItem> field(editor);
    const auto refuse = [](const char *reason) { Observation r; r.refusal = QString::fromLatin1(reason); return r; };
    if (detail::entry.busy) { detail::entry.reentered = true; return refuse("sample-reentered"); }
    detail::EntryScope scope;
    if (budgetMs < 1 || budgetMs > MaxObservationMs) return refuse("budget-invalid");
    QElapsedTimer elapsed; elapsed.start();
    QPointer<QGuiApplication> app = qobject_cast<QGuiApplication *>(QCoreApplication::instance());
    if (!app || QThread::currentThread() != app->thread() || !window || window->thread() != app->thread())
        return refuse("application-thread");
    QPointer<QQuickWindow> w = window;
    QPointer<QQuickItem> root = window->contentItem();
    QPointer<QQmlEngine> engine = qmlEngine(window);
    const auto contextLive = [&] {
        return app && w && root && engine && !QCoreApplication::closingDown() &&
            !detail::entry.reentered && elapsed.elapsed() < budgetMs &&
            w->thread() == app->thread() && engine->thread() == app->thread() &&
            w->contentItem() == root && qmlEngine(w) == engine &&
            w->isActive() && w->isVisible() && QGuiApplication::focusWindow() == w;
    };
    const auto allowed = [&] { return contextLive() && permit && permit() && contextLive(); };
    if (!allowed()) return refuse("creation-preparation-refused");
    QPointer<QObject> controller, facade;
    const Observation result = [&]() -> Observation {
        QQmlComponent component(engine);
        component.setData(QByteArrayLiteral("import QtQml\nimport xofm.libs.library as LibraryApi\n"
            "QtObject { readonly property QtObject observedController: LibraryApi.DocumentController\n"
            "  readonly property QtObject observedFacade: typeof LibraryApi.Library === 'undefined' ? null : LibraryApi.Library }"),
            QUrl::fromLocalFile(QStringLiteral("/__reader_creation_join_fixed_helper__.qml")));
        if (!allowed()) return refuse("creation-preparation-refused");
        if (component.status() != QQmlComponent::Ready)
            return refuse(component.status() == QQmlComponent::Loading ? "creation-import-loading" : "creation-import-refused");
        QPointer<QObject> helper = component.create(engine->rootContext());
        const auto cleanup = qScopeGuard([&] { delete helper.data(); });
        if (!helper || !allowed() || !helper || qmlEngine(helper) != engine) return refuse("creation-preparation-refused");
        const QVariant value = helper->property("observedController");
        controller = value.metaType().flags().testFlag(QMetaType::PointerToQObject)
            ? value.value<QObject *>() : nullptr;
        if (!controller || !allowed() || !helper) return refuse("creation-preparation-refused");
        facade = helper->property("observedFacade").value<QObject *>();
        delete helper.data(); // Remove the owned binding before notification guards.
        if (!controller || !allowed()) return refuse("creation-preparation-refused");
        const int remaining = budgetMs - int(elapsed.elapsed());
        if (remaining <= 0) return refuse("deadline");
        if (editor && !field) return refuse("editor-destroyed");
        return detail::Sample(w, permit, remaining, controller, true, std::move(action), std::move(source))
            .run(field, facade, editorAction, previousAction);
    }();
    // Include component/helper unwind in this mode's original cooperative cap.
    if (elapsed.elapsed() >= budgetMs) {
        auto late = refuse("deadline");
        late.refusalStage = result.observed ? "unwind" : result.refusalStage;
        return late;
    }
    if (result.observed && (!controller || !contextLive())) return refuse("creation-preparation-refused");
    return result;
}
} // namespace reader_selected
