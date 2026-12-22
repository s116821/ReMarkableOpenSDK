# Resident native adapter components

The SDK's Rust `native-adapter` feature and `native/resident` implement a bounded
request protocol and Linux/Qt endpoint. The default adapter build admits
read-only requests. A separately admitted Buddy development package installed
on RM2 firmware `3.28.0.172` inserted and wrote one adjacent note page in a
five-page annotated PDF. It preserved the original PDF and all five existing
pages. [SDK integration](https://github.com/s116821/ReMarkableOpenSDK/pull/31) · [Buddy integration](https://github.com/s116821/ReMarkableBuddies/pull/60)

## RM2 firmware comparison

### Qualify the next firmware update

Use an authorized development RM2 and a disposable notebook. Keep the last
qualified SDK and signed app release available, confirm that stock works on its
own, and agree how to stop the feature and recover stock UI access before testing.

1. **Record what changed.** Record the model, exact firmware and OS image
   versions, kernel, stock UI build identity, Qt Core and libc versions or
   digests, and stock service unit/drop-in. Compare with the last qualified
   profile. The [3.29.2.1 library checksums](#comparing-the-rm2-linux-libraries)
   identify unchanged runtime libraries in one pass. Record the SDK revision and
   signed consumer package for each result. Check the published toolchain
   against the image version.
   [reMarkable SDK downloads](https://developer.remarkable.com/links)
2. **Reuse the checks whose inputs still match.** Compare the app's required
   imports when its binary or libraries change. If touch handling changes,
   check device identity, axes and orientation. If the saved format changes,
   render the same ink sample. For a changed selection or capture interface,
   check open, turn and close against the screen and compare the captured ink
   with the visible page. A firmware version change alone does not require
   repeating every component test.

   If the tablet updates mid-test, keep the last firmware and signed Buddy
   package that passed the full workflow as the working baseline. Compare the
   new build with the partially tested build too. For each result you reuse,
   keep its original firmware and evidence link. Once the new package is ready,
   resume at the first unverified step on the tablet. The intermediate firmware
   can stay marked partially tested.

3. **Requalify the pinned parts.** Confirm the exact model/firmware profile and
   supported operations, the startup admission for the new adapter build, and the
   matching signed consumer package and Vellum OS dependency. After stock cold
   boot, verify normal startup and readiness for that package. A matching service
   file, Qt version string, or complete ELF import check is insufficient for
   reuse of the old page adapter. [SDK build and admission contract](../../native/rm2_3_28_0_172/BUILD.md)
4. **Verify insertion between two existing pages first.** Follow the
   [installed Buddy test](https://github.com/s116821/ReMarkableBuddiesDocs/blob/42a7826da3d84e8e69b964c1d898dfd54859b2ac/.agents/skills/reader-buddy-testing/SKILL.md).
   Start with a handwritten question on A and ordinary notes on B. One
   lower-right hold on A must produce `[A, new, B]` with both original pages
   and their ink intact. Check the new page ID against the saved order and
   verify that page is open before the first model request. The answer must
   appear there. Repeat from A and verify reuse of the same ID with no extra
   page. Test last-page append separately.

   Record the first failed step so the next developer can resume there. For continuity
   across an upgrade, create the disposable conversation on the previous firmware
   and retain its Buddy data. Add a user edit to the conversation. After the
   update, submit a follow-up and verify that it appears once on the same page
   with both the earlier exchange and the edit intact.
   If admission or any required physical check fails, keep that
   feature disabled for this profile. Stop on uncertain page changes and
   reconcile the original request before any retry. Use the package's supported
   stop or rollback path to return to stock operation. Restore an older adapter
   only on its matching qualified firmware.

For a stock-only page check, use the documented controls and witness the screen
before and after. Compare the saved order with the existing
[page-observation example](../../README.md#comparing-saved-notebook-pages) and
record the original ink digest separately. The SDK's
[protocol regression suite](../../README.md#resident-adapter-integration) can run
off-device. Neither check substitutes for installed feature acceptance.

### Worked example · 3.28.0.172 to 3.29.2.1

| Check | Result |
| --- | --- |
| Existing neighbor | On 3.29.2.1 a witnessed forward turn in a two-page notebook updated its saved page UUID. The pointer persisted after exit to **My files**. The SDK's [Next contract](../../src/navigation.rs) requires an existing adjacent target. |
| Stock last-page creation | On December 9, two stock swipes from a one-page notebook on 3.29.2.1 left page 2 visibly open. The saved order added exactly one adjacent UUID. The saved selection and index agreed, the original ink digest matched, and the new Blank page had a regular 424-byte scene. In an off-tablet check, Buddy recognized the original saved scene as ink, refused it as a blank destination, and accepted the adjacent saved scene as blank. [Buddy scene parser](https://github.com/s116821/ReMarkableBuddies/blob/fb9b7c47b006c86a3939f5c4a8dafb60b80377dd/src/device/native_text.rs#L372-L385) |
| Middle insertion | The signed 3.28.0.172 Buddy trial inserted and wrote one adjacent note page in an annotated PDF, preserving the five original pages. The new firmware has no qualified SDK middle-insertion result. |
| Early 3.29.2.1 previews | The 3.28 package refused this firmware before transfer. The signed [pre1 preview](https://github.com/s116821/ReMarkableBuddies/actions/runs/48610307073) started successfully. On [pre3](https://github.com/s116821/ReMarkableBuddies/actions/runs/48965885312), the service received the hold on page 1 and stopped at the unbound neighbor before navigation or a model call. The [updated Buddy logic](https://github.com/s116821/ReMarkableBuddies/pull/527) recognizes the new order when supplied. The [stock swipe](https://github.com/s116821/ReMarkableBuddies/blob/50e2e3c38081c23f87910f8ca412b0ce5a7038ff/src/device/stock_notebook.rs#L219-L231) can only append at the end. The later [Qt plugin](#development-plugin-for-an-opted-in-editor) uses the document controller. |
| Native append on 3.29.2.1 | A lower-right hold in a one-page notebook created and selected page 2 before the model request. The source ink stayed intact. [Hardware result and remaining checks](#native-append-on-32921) |

#### Native append on 3.29.2.1

On December 19, 2026, a signed Buddy development package
(`0.83.0_pre13-r0`, [build inputs](https://github.com/s116821/ReMarkableBuddies/tree/cdff7418d84254397648a5f706119be08a150823),
[CI build](https://github.com/s116821/ReMarkableBuddies/actions/runs/50380336351))
used [SDK v0.21.1](https://github.com/s116821/ReMarkableOpenSDK/releases/tag/v0.21.1)
and its matching Qt editor plugin on an RM2. The first hold canceled during
capture. The next hold completed source observation and capture, then
`InsertAfter` added one page. Buddy confirmed the new selection before
calling the model. The original ink digest matched. Handwriting recognition
failed, and the user saw the error on the new page.

After an update, locate the first failed step in the same request:

| Last result | What to check next |
| --- | --- |
| `Observe` failed | Check the [Qt object that owns the property](#editor-compatibility) before changing insertion code. |
| `InsertAfter` succeeded | Check the new UUID in the page order and read the selection independently. |
| The intended page opened and the model request started | Check the recognized question, visible answer and saved exchange separately. |

Middle insertion, page reuse, successful question answering, PDF insertion
and automatic recovery remain unverified on 3.29.2.1.

#### Consumer checks

The 3.29 port exposed two checks in Buddy’s own code.

- **Stock turns the page, but Buddy stops before the turn.** The early preview
  checked the previous firmware a second time in its page-output handler. The
  combined preview checks the installed package’s approved model, firmware and
  runtime there. Recovery keeps its own firmware and kernel requirements.
  [Output policy fix](https://github.com/s116821/ReMarkableBuddies/pull/405) ·
  [Recovery policy check](https://github.com/s116821/ReMarkableBuddies/blob/fb9b7c47b006c86a3939f5c4a8dafb60b80377dd/src/workflow/resident_supervisor/recovery/tests.rs#L675-L685)
- **New conversations work, but an existing one will not reopen.** An early
  preview compared the current adapter against the one that created the saved
  binding. The notebook and page IDs identify the conversation across updates.
  Verify the running adapter, the selected page and its current contents before
  appending a reply. [Conversation page requirements](https://github.com/s116821/ReMarkableBuddiesDocs/blob/main/openspec/specs/reader-answer-pages/spec.md#requirement-blank-and-existing-answer-page-classification)

### Editor compatibility

The December 17 comparison found a change in how the editor loads. The
[3.28 adapter](../../native/rm2_3_28_0_172/reader_native_worker_bridge.h)
requires an `ET_EXEC` executable and assumes fixed locations. The 3.29 editor
is a position-independent executable. It fails that requirement even though
the static check matched all 357 required strong imports to their providers.

The page creation call itself still has the same declaration. Both editors'
Qt metadata describe the following methods used by the
[3.28 SDK](../../native/rm2_3_28_0_172/reader_joined_creation_witness.h).

| Qt class | Matching declaration |
| --- | --- |
| `xofm::libs::library::DocumentController` | `bool addPageWithTemplateAndPageSize(entry::Id documentId, int insertIndex, QString templateName, QSizeF explicitPaperSize, QJSValue callback, QString pageUuid)` |
| `QmlDocumentWrapper` | `QString templateForPage(int page)`, `QString idForPage(int page)`, `int pageForId(QString id)` |

On 3.29.2.1, a real hold reached the editor but returned
`stage=library selection=property-missing` before reading the page. Check the
**declaring class** for each Qt member on the next firmware update.
`DocumentController.library` exposes the backing `xofm::libs::library::Library`.
Its Qt table has a `readyChanged` signal but no `isReady` property.
`xofm::libs::library::qml::LibraryFacade` declares both the Boolean
`isReady` property and `entryForId(entry::Id)`. The editor adapter checks the
facade on the focused window's engine and requires the returned wrapper to
match the selected document object. A matching ID alone is insufficient.
The [facade correction](https://github.com/s116821/ReMarkableOpenSDK/pull/91)
preceded the successful [native append](#native-append-on-32921).

On the next update, match the editor hashes to the builds under comparison.
Check the ELF type and PIE flag separately from the Qt method records.
Compare the declaring class, return type and ordered parameter types and
names. The last argument matters because the SDK supplies the new page UUID
along with the insertion index immediately after the source.

Verify controller access and UUID acceptance on each changed editor build
with the [middle insertion test](#qualify-the-next-firmware-update).

#### Using the document controller from a Qt host

In the editor’s GUI-thread endpoint handler, call
[`EditorInsertion::handleActive(endpoint, lease, permit)`](../../native/resident/editor_insertion.h)
with the original authenticated request and a live permission check for that
operation. The SDK locates the focused Qt Quick window and resolves the
document controller on that window’s QML engine. It repeats the lookup after
the controller callback. Hosts that already own both objects can still pass
`View::fromWindow(window, controller)` to `submit` for insertion.

Keep one job alive per request until completion. The host serializes edits,
journals the operation and requested UUID before dispatch, and retains any
uncertain outcome across reconnects. A true return from `handleActive`
means the handler took responsibility for the reply. Check the reply itself.

- `InsertAfter` confirms the requested UUID and the complete page order.
- `Observe` reads the selected page independently. If page A is still selected
  after inserting C between A and B, the order is A, C, B and the selection is A.
  Confirm selection of C before writing there.
- `Reconcile` reads the current order and target presence without creating
  another page. Presence alone cannot settle an uncertain operation.

The separate Buddy service cannot use the editor’s Qt objects directly.
The editor must host the endpoint. The signed 3.28 package and enabled
firmware profiles are unchanged.

#### Development plugin for an opted-in editor

[Qt's generic plugin interface](https://doc.qt.io/qt-6/qgenericplugin.html)
lets an application explicitly request an additional plugin at startup through
[QGuiApplication](https://doc.qt.io/qt-6/qguiapplication.html#QGuiApplication).
The [Reader plugin](../../native/qt_editor/plugin.cpp) uses the key
`buddyeditor`. Its specification is the absolute path of the supervising
parent's private, single-use admission directory. The parent must verify the
approved package, editor, device and firmware before starting the application.
The plugin checks the executing image, its own library, the Qt version and the
parent's admission before publishing the local socket. A failed admission
leaves the application running without a Reader endpoint.

Use the RM2 Qt 6.10.3 SDK on Linux. Set `QT_PROBE_SDK_ENV` to its environment
setup file and `BUDDY_EDITOR_OUTPUT` to a fresh output directory. Run
`sh native/qt_editor/build.sh` from the repository root. The build emits
`remarkable-open-sdk-rm2-3.29.2.1-qt-editor.tar.gz` with
`generic/libbuddyeditor.so`, `profile.json`, `SHA256SUMS` and the SDK license.
The archive is a development input for a signed consumer package. The hosted
check builds a separate plugin bound to its own Qt application.

The authenticated parent can request source capture, a visual check,
observation, insertion and reconciliation. A lost or indeterminate edit
prevents a second insertion while reads remain available. The parent still
owns the durable operation journal and verification of actual selection.

A normal application start without the plugin request creates no endpoint.
This build changes no startup configuration. An early signed preview on
3.29.2.1 received a hold, but its first `Observe` returned `UnknownIdentity`
before any insertion request.

If this happens after an update, check the supervised editor's `stderr.log`
for `Buddy editor` at the time of the hold. For up to 64 refusals per process, the plugin records the failing
stage, selection and order refusal codes, and the observation budget remaining
in milliseconds. An empty code (`-`) means that observer supplied no reason.
A refusal at this step tells us nothing about whether the insertion method
itself works. Check the stage before changing that method or retrying a write.

#### Receiving an explicit editor submission

Use a matching editor plugin and client. Pin the plugin artifact before opting
in. Older protocol v4 builds share the handshake but lack the draft commands.
Consumers matching every command or reply must handle the new variants.

Call `start_wait_for_draft` with the selected document and page IDs, text before
and after the insertion, and an explicit key combination or input-method commit.
There is no default shortcut. The connection waits for one action on the
focused field in the selected scene. Ordinary edits and saves send nothing.
Monitor socket readiness alongside other input with `draft_ready` and call
`finish_wait_for_draft` with a fresh read deadline. Drop the client to cancel.

Retain the submitted text durably before acknowledging its draft ID on that
connection with `AcknowledgeDraft` and `retained: true`. Use the normal mutation
journal. A negative receipt preserves the text. `DraftCleared` confirms the
in-memory edit only. Check the saved page separately. After a retained
`DraftPreserved`, verify the saved request and the current page and history
before starting a new draft wait. The editor consumes a repeat of that text
and keeps listening for a different question. Only the new draft's receipt
can clear it. A removal with an unknown outcome still blocks the boundary.

To accept an edit to an earlier question as well, pin an editor with
`WaitForDraftOrReplacement` support. Call `start_wait_for_draft_or_replacement`
with that same binding and a half-open UTF-8 byte range into `after`. For
`Q: café\nA: 4`, pass `3..8` to identify just `café`. Select the range from
the known turn, including its revision, before starting the wait. The range
must start after at least one byte and cover nonblank text.

Finish the wait as usual. Handle `DraftSubmitted` as above. For
`ReplacementSubmitted`, the field already contains the edit. Keep its
submission ID, revision and text with the original turn. Do not acknowledge
it for removal. Only the explicit shortcut at the end of the replacement
submits it, and the rest of the field must match. A returned replacement
does not prove a disk save or authorize using the text for training.

The hosted check uses a Qt Quick TextEdit and test shortcuts. It does not
establish the field type or either keyboard's behavior on a physical tablet.

#### Inserting saved text when the user returns

Pin a plugin with `Command::InsertText` support. Send a journaled `TextInsertion`
with the selected page IDs, the exact plain text on both sides of the insertion
and the text to add. The prefix must be nonempty. The new text must be nonblank
and at most 16,384 UTF-8 bytes, with 60,000 bytes across all three strings.

The plugin checks the selected scene and live text, including unsaved edits.
It leaves focus alone and refuses a selection or active input composition.
`TextInserted` confirms the resulting text in the live editor. Verify the saved
page separately before marking the answer delivered. Reconcile an uncertain
outcome against that page before considering a new edit.

#### Removing an owned span

Use `Command::RemoveText` only with a plugin that supports it. Pass a `TextSpan`
with the same byte limits as insertion. Supply the exact text to remove and all
the text on either side, including any draft. The editor never searches for
the first occurrence or uses the current caret. It verifies the selected page
and the entire live text before removing that range.

Establish edit authority in the client for the current visit. A text match alone
cannot grant it. Journal the edit before sending it. `TextRemoved` confirms the
live result. Check the saved page before committing history, and reconcile any
unknown outcome without replay. A verified undo can be reversed by inserting
the same span at the unchanged boundary.

#### Showing the Return shortcut

With a matching editor, call `Client::start_wait_for_draft_with_hint` to
offer **Type below · Return to send** beside the selected heading. The
binding must accept plain Return and a newline commit. Set `before` to the
title and its newline and start `after` with the newline below the input.
The editor offers the hint only for a writable, empty input with matching
history. It never saves the hint or adds it to the draft. A focus change,
edit, page change or disconnect can remove it. A missing hint does not
prevent Submit.

Use the ordinary wait for a silent subscription or an older editor. Use
the progress wait instead while generating a reply.

#### Showing progress beside a heading

If a matching editor should also listen for the next Submit, use
`Client::start_wait_for_draft_with_progress` in place of the ordinary draft
wait. The editor arms the listener before offering **Working…**. The
connection carries just the draft or refusal, with the usual acknowledgement
for a submitted draft. A narrow field can omit the label and still accept
Submit. On an editor without this command, use the ordinary draft wait.

For display alone, call `Client::try_show_pending` on the
existing editor connection. This makes one nonblocking write and leaves
the response unread. Success means the request was queued. Reserve the
connection for this label until it closes. Use only a page already identified by the
application as its conversation destination. The request carries the
document and page IDs. The supervised editor verifies the selected field
and checks for room beside its first line before showing **Working…**.

Clients that need a receipt can instead submit `Command::ShowPending(page)`
through the ordinary request API. `Reply::PendingShown` acknowledges
attachment of the label. It does not
confirm a physical screen refresh. No text, cursor movement, undo step or
ink is added. A change to the page, field text or connection removes the
label. The next request on the same connection also removes it. Release
the connection when the wait ends, including on failure or cancellation.
The existing 30-second idle timeout can also close the connection during
a long model request. Reconnect before delivering the answer. Visibility
and space beside the heading are checked at attachment.

Use matching protocol v4 builds with command 16 and reply 19. Older
plugins can refuse or disconnect. A missing label should never prevent
the answer. The hosted editor exercises this lifecycle. Check legibility
and timing separately on the target display.

#### Inspecting ink on the previous page

Send `Command::InspectPreviousInk` (command 15, protocol v4) explicitly to a
matching supervised editor plugin. Supply the document and selected page UUIDs,
the immediately preceding page UUID, and a query rectangle. The previous page
must belong to the same document and already be cached in the editor's
`Ready` state. Its view may be hidden. The query runs only on request and
leaves ink, focus, selection and page order unchanged.

The rectangle uses a 1404 × 1872 portrait raster with a top-left origin and
exclusive right and bottom edges. The adapter assumes the declared
`defaultPortraitBounds` has the same size and translates by its origin.
`Reply::PreviousInk` (reply 18, protocol v4) returns 0 to 512 complete
intersecting line bounds in that raster. A line crossing the query edge retains
its full bounds. Invalid identities, empty or out-of-raster rectangles,
unrelated bounds, excess results, or a changed editor binding invalidate the
observation. Bounds describe the query result at the time of observation and
confer no edit authority.

Firmware 3.29.2.1 declares
`SceneController::getLineBoundingRectsToBeSelected(QRect) -> QList<QRect>`.
That declaration leaves the assumed coordinate mapping, applicability to
handwriting, completeness of returned bounds and runtime behavior unverified.

### Firmware and library measurements

The November 25, 2026 readback compared the running stock UI on an RM2 with the
previous [SDK profile](../../native/rm2_3_28_0_172/profile.json) and the
[Buddy preview's install policy](https://github.com/s116821/ReMarkableBuddies/blob/df6275605ed5ad3effe44d5b5bed92a2c84744e8/cicd/deploy/rm2-resident/policy.json).
Library hashes on the new build came from the files loaded by that same running
process.

| Measurement | 3.28.0.172 | 3.29.2.1 |
| --- | --- | --- |
| Kernel release | `5.4.70-v1.6.3-rm11x` | `5.4.70-v1.6.4-rm11x` |
| Stock UI executable (`xochitl`) | 22,046,100 bytes | 23,551,528 bytes |
| Stock UI ELF type and flags | ARM32 `ET_EXEC`, no PIE flag | ARM32 `ET_DYN`, `DF_1_PIE` |
| Stock UI SHA-256 | `071d85beef3ef2d4cc0e11002140b27b82a2cc04a2ed740a5669f591069b77df` | `dec257e07b443685a612a058119a88ede6dcba5365b81e265180785851ada6cc` |
| Sync companion (`rm-sync`) | 3,409,308 bytes | 3,828,696 bytes |
| Sync companion SHA-256 | `1caf6493cce2132af89a9377679c19005bef1c5b0e658f704f95b4fdbd07138c` | `9a21998b536a979ca0a9a8060bfc6e63c4999a7a61889f462bb9f1449bc27d3d` |
| Qt Core version | `6.10.3` | `6.10.3` (loaded filename) |
| Qt Core SHA-256 | `43b0e210d64e59b534490d78c4c82cc1d2958999b0969aa0f77e11a082704e5d` | `8ccfa91dce01fc1e215cde624fca22afb3c6903f673676e17d73af27b5869181` |
| libc SHA-256 | `8d741a0db9727c97faebfd17e7f8409183c382241ff3d4c9b55a52e98d8dd832` | `6ca83a4beba7de5230f99e5ffd2570447ee66205e3540b32999606601af5142c` |

The 3.29 sync companion matched the running process on December 17. Its
service unit and drop-in still match the previous policy. Compare the
executable independently before reusing a paired startup and recovery profile.

The stock `xochitl.service` unit and its `xochitl-service-override.conf` drop-in
both matched the previous policy byte for byte. The signed Buddy preview
`0.79.0_pre10-r0` requires `3.28.0.172`, so installation stopped before transfer.
See [saved page state](#saved-page-state-and-live-selection) for stock behavior
and [native append](#native-append-on-32921) for the later installed test.

The six ARM Linux libraries in Buddy’s 3.28 baseline all changed on 3.29.2.1.
A December 4 comparison of the tablet’s libraries against Buddy v0.79.5
found the expected ARM hard-float loader at `/lib/ld-linux-armhf.so.3`,
all 196 required dynamic symbols and all 21 required symbol-version entries.
On this firmware, libc supplies the 39 pthread imports and one libdl import.
[Buddy v0.79.5 release manifest](https://github.com/s116821/ReMarkableBuddies/releases/download/v0.79.5/provenance.json) · [3.28 runtime baseline](https://github.com/s116821/ReMarkableBuddies/blob/f0b1d5a30d6b3cb92749243385ee35de40720001/cicd/release/rm2-runtime-baseline.json)

A separate December 8 static ELF check examined the page-creation library from
the signed Buddy preview `0.79.0_pre10-r0`. On RM2 firmware `3.29.2.1`, all 10
required shared libraries were present under their expected names and supplied
all 357 strong imports and 22 required symbol-version entries. This establishes
static link coverage only. The later [native append](#native-append-on-32921)
used a different adapter.
[SDK insertion and selection contract](../../src/native_adapter.rs)

On December 4, the tablet's `os-release` reported firmware `IMG_VERSION=3.29.2.1`
and Codex Linux `VERSION_ID=6.0.113`. On that date the latest published RM2
toolchain was for image `6.0.112` and firmware `3.29.1.0`.
[reMarkable SDK downloads](https://developer.remarkable.com/links)

Record portrait or landscape orientation with each physical result when
comparing gesture behavior. reMarkable changed automatic rotation in its
[3.29 release notes](https://support.remarkable.com/articles/Knowledge/Software-Release-3-29).

### Comparing the RM2 Linux libraries

In a POSIX shell at the root of the SDK checkout, set `RM2_HOST` to the
existing trusted SSH alias for your development RM2. This checks the six
files in place.

```sh
git show HEAD:docs/native/rm2-3.29.2.1-libraries.sha256 |
  ssh -o StrictHostKeyChecking=yes "$RM2_HOST" 'cd /lib && sha256sum -c -'
```

The [checksum file](rm2-3.29.2.1-libraries.sha256) records the six libraries
measured on 3.29.2.1. For each changed provider, check the candidate's required
symbols and versions against its exports. Include libc when checking forwarded
pthread and libdl imports. If a file is missing, resolve its path first.
For unchanged libraries and loader, check only imports added since the
previously verified build. In Buddy's release `provenance.json`, the ARMv7
entry under `artifacts["armv7-unknown-linux-gnueabihf"]` lists imports by
provider in `elf`. Its `runtime.firmware_baseline` and `runtime.baseline_sha256`
identify the baseline the build checked. The v0.81.7 build used `3.28.0.172`.
The 3.29.2.1 result below comes from the tablet measurements.

For example, Buddy v0.81.7 and v0.79.5 require the same 196 strong imports
and 21 provider-version entries, with the same interpreter, ELF class, machine
and ARM flags. The earlier tablet measurements cover dynamic linking for both
stable executables on 3.29.2.1.
Page selection, capture of fresh ink and the visible answer have their own
[installed Buddy check](#qualify-the-next-firmware-update).
[Buddy v0.81.7 release manifest](https://github.com/s116821/ReMarkableBuddies/releases/download/v0.81.7/provenance.json)

### Installing a compatible preview after an OS update

On the updated RM2, Vellum 0.3.2 still recorded `remarkable-os=3.28.0.172-r0`.
The installed Buddy preview was pinned to its package checksum and required that
exact OS package. Vellum blocks a new install while its saved OS differs from
the running firmware. Even `upgrade --simulate` can rewrite the local OS
package and repository index. [Vellum install guard](https://github.com/vellum-dev/vellum-cli/blob/cd3bc9978ec2d037bd5671d17e1043d212f15b9f/src/main.rs#L54-L61) · [Upgrade sequence](https://github.com/vellum-dev/vellum-cli/blob/cd3bc9978ec2d037bd5671d17e1043d212f15b9f/src/commands/upgrade.rs#L48-L143)

In an offline ARMv7 rehearsal with a signed sample app, an ordinary upgrade
kept the old checksum pin and failed even when a compatible successor was
available. Naming the app, passing its trusted signed APKv3 index for that
transaction and using `--available` upgraded the app and virtual OS together.
The device-model package and configured repository list stayed intact. Vellum
replaced the app's checksum pin with its package name. With only the older app
available, the solver refused the change. The sample exercised installation of
a text file. For a real install, review the proposed package changes against
the tablet's current inventory and use a Buddy build qualified for its firmware.

### Touchscreen on 3.29.2.1

On December 4, 2026, the stock RM2 identified `/dev/input/event2` as
`pt_mt`. It was the only input device advertising both multitouch position
axes (`ABS_MT_POSITION_X` and `ABS_MT_POSITION_Y`). It also advertised
direct input, multitouch slots and contact tracking IDs. This matches the
[device Buddy opens for gestures](https://github.com/s116821/ReMarkableBuddies/blob/8651afb3e11bab6d515f1b3b7c08d9497350d785/src/device/input_observer.rs#L234)
on this boot.

The controller reported 1,404 × 1,872 through its read-only `sysinfo` attribute.
The live multitouch device tree reported
`parade,flags = 0`. With that configuration, reMarkable’s published driver
uses the controller dimensions without swapping axes or applying the virtual-key
override. On December 6, `EVIOCGABS` on `pt_mt` returned inclusive ranges of
0–1,403 for `ABS_MT_POSITION_X` and 0–1,871 for `ABS_MT_POSITION_Y`. These
ranges match Buddy’s input scale. Both axes reported zero resolution, so the
driver supplies no units-per-millimeter value.
[Controller report](https://github.com/reMarkable/linux/blob/d54fe67bf86e918468b936f97a2ec39f4f87a3d9/drivers/input/touchscreen/pt_core.c#L12525)
· [Input axis setup](https://github.com/reMarkable/linux/blob/d54fe67bf86e918468b936f97a2ec39f4f87a3d9/drivers/input/touchscreen/pt_mt_common.c#L793)

The udev record for `pt_mt` classified it as a touchscreen. It contained no
calibration matrix or multitouch X/Y range overrides. The stock UI service and
its drop-in declared no Qt touch transform or input backend. The installed
[Buddy trial](#native-append-on-32921) received the lower-right hold.

### Standard framebuffer on 3.29.2.1

On December 3, 2026, a stock RM2 running 3.29.2.1 exposed `/dev/fb0` and
`/sys/class/graphics/fb0` with the `mxsfb` driver. `fbset -s` reported a
260 × 1408 mode, a 260 × 23936 virtual buffer and 32 bits per pixel. The
measurement recorded mode geometry only.

The Linux porting discussion documents the same mode. The virtual height
of 23936 rows holds 17 frames of 1408 rows for sending e-paper panel drive
waveforms through the LCD controller. Separately, a 2020 rmkit report
described identical checksums from direct `/dev/fb0` reads across devices
and screen states.
[RM2 display transport](https://lkml.indiana.edu/hypermail/linux/kernel/2108.1/07563.html)
· [Mode and frame count](https://lkml.rescloud.iu.edu/2110.2/05718.html)
· [Older readback report](https://rmkit.dev/news/rm2-status/)

If a later RM2 firmware reports the same `mxsfb` mode, stop the `/dev/fb0`
capture check after reading the mode. Live notebook capture still requires
a supported application-level interface and verification against the visible
page.

For comparison, a physical RM1 on 3.28.0.172 returned a 1404 × 1872 frame
with a 2816-byte row stride and RGB565 pixels. These samples cover two
different tablet models. [RM1 display measurement](https://github.com/s116821/ReMarkableOpenSDK/blob/0e2b41de22302caa11e3ecd7dde6af5eae59793a/openspec/changes/qualify-rm1-logical-navigation/profile-evidence-matrix.md#physical-rm1-display-read)

The RM2 running 3.29.2.1 was also checked for standard Linux interfaces that
could supply a live notebook image or expose its page controls. No standard
Wayland, X11 or user-session D-Bus socket names matched in `/proc/net/unix` or
at the paths checked. The desktop portal service descriptor and DRM display or writeback
connectors were also absent from the locations checked. The system D-Bus
responded, but neither the accessibility bus nor the AT-SPI registry was running
or activatable there.

On a later build, check which of these interfaces the running stock UI exposes
before selecting a capture or control backend. The saved-ink check below can
still verify whether a previously written question survived the update.

### Saved page state and live selection

On November 30, 2026, a person confirmed three successive screens on an RM2
running `3.29.2.1`. After each confirmation, a read-only observer sampled the
stock UI's `LastOpen` setting and the same test notebook's saved
`cPages.lastOpened.value`. All three samples came from one boot. The two page
IDs stayed in their original order.

| Visible screen | `LastOpen` | `cPages.lastOpened.value` |
| --- | --- | --- |
| Notebook open on page 1 | Test notebook ID | Page 1 ID |
| Page 2 after one forward turn | Same notebook ID | Page 2 ID |
| **My files** after closing the notebook | Empty | Page 2 ID |

The page pointer followed the observed turn and persisted after closing. A
saved page ID by itself can therefore refer to a closed notebook. Earlier
checks found an empty `LastOpen` on two reads and, separately, a saved page 1
in this notebook. The screen state was unknown during those earlier checks.

On December 10, the same firmware reported identical `LastOpen`, saved page ID,
index, page order and visit revision as a reader switched from page 1 to the
two thumbnails in **Page overview** and back to page 1 in the editor.
The original ink digest also matched throughout. On future firmware, repeat
this comparison before using any of these fields to identify the active editor.

On the next firmware, include a witnessed **My files** reading before opening
the test notebook. For the last-page check, reMarkable documents a swipe
followed by a tap on **+**, or **Add page** in the toolbar. Record the control
actually used and compare the same notebook's saved page order and original ink
after the new page is visibly selected.
[reMarkable page controls](https://support.remarkable.com/s/getting-started/step-3)

The existing [Buddy saved-page renderer](https://github.com/s116821/ReMarkableBuddies/blob/dc1d02883cc4138dfce052a61058a1ba1b0320dc/src/retrieval/notebook/saved_render.rs)
also read a one-page handwritten notebook from this RM2 on December 3. Its
saved scene matched the November 25 digest. The 1404 × 1872 render contained
all 28 strokes, and visual inspection confirmed the circled expression, the
separate question and the arrow connecting them. For future firmware updates,
reuse the renderer to check saved ink independently of the gesture-time screen
capture. The [installed trial](#native-append-on-32921) completed that capture.
The accuracy of the captured image still needs a visual comparison.

## Source provenance

The native profile, selected-Reader join, insertion predicate, conditional hook
and worker/QML witnesses were imported from SDK research revision
[`05af65656e07c939349c9a10419ba94cd8b7457e`](https://github.com/s116821/ReMarkableOpenSDK/tree/05af65656e07c939349c9a10419ba94cd8b7457e/tools).
`upstream-source.json` records the SHA-256 of each original Git blob. These are
baseline source hashes, not hashes of later adaptations or a compiled adapter.
The imported post-order fixture adds an explicit `return 0` so its owned models
can be reused under a renamed test entry point. The predicate test runner now
resolves this directory and requires a caller-selected output directory. The native
profile now pins exact owner-control table prefixes and provides a private
non-last-only release gate. Core registration/cancel/snapshot now use opaque
request tokens; the Coordinator retains and passes its original token. The owned
ARM hook fixture is imported with baseline provenance and adapted to these APIs.
The resident executor and authenticated dispatcher now connect these adapted
mechanisms. No proprietary firmware binary or extracted asset is included.

## Current integration

`order_observation.h` adapts the measured public-metaobject order reader to
requests without an already known insertion order. It runs inside the original
selected-Reader callback, retains its guard, verifies document identity and both
page mappings, and reads the bounded order twice. It returns historical wire
facts only. Two matching passes do not establish an atomic snapshot, revision,
input epoch, durable insertion receipt or permission to write.

The current bound is 17 observed pages, matching the handoff's 16-original-plus-
one observation envelope. This is an integration bound, not a claim that ordinary
documents are limited to that size. Broader document support must be implemented
and qualified before product capability advertisement.

`ReadOnlyBackend` requires facilities produced by the exact native profile loader
and connects the actual selected-Reader join to Observe/Reconcile. Reconciliation
reports target presence only within the original document. No borrowed pointer,
native QVariant or guard escapes the synchronous callback. `ReadOnlyBackend`
refuses mutations. `MutationBackend` separately connects InsertAfter to the
resident executor with the original request identity and absolute deadline.

The bootstrap source binds independently checked profile/artifact hashes,
one-use supervisor admission and endpoint lifetime; its actual native activation
and recovery remain unqualified. See [build/admission contract](../../native/rm2_3_28_0_172/BUILD.md).
The executor connects exact Task completion, GUI callback disarm, private Core
retirement, attribution cleanup and non-last owner consumption. The bootstrap
still disables mutation admission; source integration does not qualify a resident
lifecycle. Do not install this source as an automatic boot payload or use a
diagnostic one-shot fallback as product behavior.

Matching worker completion and zero active adapter hook stacks do not establish
safe last-owner destruction. The exact native Worker disposal can synchronously
wait on its worker thread when called on GUI; Document destruction has additional
command-six waits. The handoff leaves the complete GUI dependencies unresolved.
The successful historical release was one measured sequence, not a general
teardown guarantee. Reusable registration must also bind cancellation, snapshots
and retirement to the original generation, and establish that the original
once-submitted Task cannot enter again. Logical request expiry cannot substitute
for any of these physical lifetime facts.

The new non-last primitive refuses a last reference and bounds compare/exchange
contention to eight attempts. Its private profile gate validates exact control
identity and does not call native disposal. The resident executor invokes it only
after its staged physical-retirement predicates succeed.
The typed slot consumes each local reference exactly once and preserves
refused/partial/unknown ownership. Its physical-retirement method is private to
the resident executor; native quiescence remains separately unqualified.
Retaining a last owner can still exhaust the single mutation slot; normal native
capacity is not established by this primitive.

`resident_worker_slot.h` replaces the ordinary-release fallback for its own
acquisition path. It captures native outputs directly into process-retained
storage, admits only fully returned pairs and binds every operation to opaque
state identity. The resident executor owns a single slot for admitted requests.
The Coordinator now requires this slot for acquisition and probe submission,
retains its opaque token even when a native callout deletes the facade, and
binds Core registration to the stable slot. It no longer creates a per-request
Bridge/Prepared fallback. The executor performs the explicit physical-cleanup
sequence, retaining uncertain state and refusing later admissions. The endpoint
routes authenticated mutation commands to this pipeline, but the bootstrap's
native mutation gate remains disabled.

Core now pins a shared registration record at outer entry and binds cancel,
snapshot and private retirement to its opaque original token. A short registry
mutex protects registration lookup/removal; no native dispatch or record-carrier
destruction occurs under it. Cancel/snapshot also take that mutex; the inner-hook
implementation itself is unchanged and does not acquire it. Retirement rejects
active outer frames, but independently proving no future Task invocation remains
the executor's responsibility. An empty stack count is not that proof.

Attribution creation also uses the original slot token. Its private cleanup
clears the exact profile's dispatch addresses and frees adapter-only readers
before any owner reference is consumed. Failed attribution or uncertain native
submission quarantines all later slot admissions. Owned pipeline tests establish
the modeled ordering; actual native reusable capacity remains unqualified.

The Linux Rust client authenticates the endpoint's kernel peer and process start
identity through a retained activation-directory descriptor. It binds the socket
inode and scope, uses one absolute deadline, requires durable mutation reservation
before writing and retains ambiguous original requests without replay. The caller
must supply Supervisor-verified artifacts and runtime identity; echoed hashes do
not provide that verification. Consumer integration is tracked separately.

## Owned verification

The resident read-only route now accepts revision-3 `CaptureSource` requests.
`reader_source_capture.h` composes the imported identity capture with complete
order samples inside both guarded source callbacks. Partial PNG encoding stays
private; final owner loss, cancellation or reentry prevents publication. The
producer retains its lifetime guard through byte extraction and digest checking.
The supervised Qt editor and its matching revision 4 client accept up to
256 original pages for insertion. Observation, capture and reconciliation
allow 257 so the result can be reopened. A further insert is refused before
dispatch. The fixed-layout adapters and revision 3 capture messages retain
the 17-page capture limit. A larger order still has to meet the existing
deadline on the tablet.

`HistoricalCapture` carries the bounded PNG, two historical source samples,
dimensions, DPR, digest and named procedure. The Rust constructor fully decodes
the PNG under memory limits. It does not construct `PageObservation` or a write
lease. Protocol 1/2 journal decoding retains original bytes; live transport uses
revision 3 and keeps ordinary controls at 64 KiB. Only capture replies receive
the 1 MiB PNG plus 64 KiB payload allowance. Queued output preserves the request
deadline. Profile discovery and mutation enablement remain unchanged.

An owned Qt window now exercises the actual grab/encoder, modeled Reader joins,
real full-order reader, production reply mapping, authenticated socket and Rust
consumer together. Pixel-by-pixel comparison checks the received PNG; changing
the final order returns a refusal after encoding. This is fixture evidence, not
an actual tablet Reader capture or installed Buddy workflow.

The order-reader fixture reuses the original Qt document models and exercises
1–17 pages, malformed selections, duplicate/reordered IDs, inverse-map faults,
permit loss at every getter, reentrancy, wrapper deletion and foreign engines.
Host sanitizer and ARM/QEMU results are distinct from actual Reader evidence.
The backend has owned endpoint-to-executor and Coordinator-to-retirement coverage,
including real Qt callback delivery with modeled native callouts. The Rust client
also interoperates with the owned Qt endpoint. Actual bootstrap activation,
native dispatch, repeated mutation and product acceptance remain open in the
[active integration change](../../openspec/changes/integrate-resident-native-adapter/tasks.md).

## Optional composer diagnostics

The [composer document observer](composer-document-diagnostics.md) records bounded
Qt revision notifications from a caller-established live document. It is separate
from the installed Reader bundle and supplies no composer lease or native activation.
