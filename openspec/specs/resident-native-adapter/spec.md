# resident-native-adapter Specification

## Purpose
Define how the SDK connects to a supervised editor, verifies the selected page and its order, captures a source and requests an adjacent page within the active adapter's limits.
## Requirements
### Requirement: Resident protocol correspondence
The SDK SHALL bound and version every resident control frame, bind it to the
expected runtime and connection incarnation, and correlate each response with
the complete immutable request. Peer authentication SHALL be independently
established; echoed fingerprints alone SHALL NOT authenticate the endpoint.

#### Scenario: Duplicate, stale or foreign reply
- **WHEN** a reply has an old sequence, mismatched operation/request digest or runtime/connection identity
- **THEN** it cannot complete the current request or authorize native work

#### Scenario: Incomplete or oversized frame
- **WHEN** the peer disconnects mid-frame or declares a payload exceeding the fixed bound
- **THEN** the frame is never accepted and the decoder closes without resynchronizing

#### Scenario: Unknown mutation after dispatch
- **WHEN** a mutation loses its connection or receives an indeterminate reply
- **THEN** the original operation/digest remains indeterminate across repeated cleanup, the connection is retired and no automatic mutation replay is permitted

#### Scenario: Request expires during native execution
- **WHEN** an admitted mutation reaches the native executor or completes after its original endpoint deadline or connection retirement
- **THEN** the executor retains that immutable deadline, its permit cannot authorize further guarded actions, and late completion cannot publish a response on another request

#### Scenario: Client authenticates the resident process
- **WHEN** a Linux client connects through the supervisor's retained activation-directory descriptor
- **THEN** it verifies directory/socket ownership and permissions, the socket inode, kernel peer UID/PID, current boot and process start ticks against independently supplied expectations before sending Hello or request bytes

#### Scenario: Journal failure or partial transport loss
- **WHEN** a client prepares a mutation
- **THEN** its exact operation, source, target and frame digest are offered to durable journaling before pending admission or transport write; journal failure sends no mutation bytes, and failure after admission retains the original indeterminate identity without replay

#### Scenario: Slow peer drips partial bytes
- **WHEN** a peer makes partial transport progress
- **THEN** the caller's absolute deadline is not extended by that progress

### Requirement: Caller progress during resident transport
The transport SHALL offer caller-thread progress checks during handshake and
request IO using bounded poll slices and the original absolute deadline. A
failed check SHALL retire the connection. Progress SHALL be checked after
durable journaling before pending admission and after reply authentication before
completion. Synchronous callbacks SHALL NOT renew the deadline. Socket retirement
SHALL NOT be interpreted as native physical cancellation or safe replay.

#### Scenario: Cancellation after reservation before dispatch
- **WHEN** caller progress fails after journaling but before pending admission
- **THEN** no request bytes are sent and a new effect is known not dispatched

#### Scenario: Cancellation during a dispatched effect
- **WHEN** progress fails while awaiting or finally admitting an insertion or selection reply
- **THEN** the original operation and digest remain indeterminate without replay, including when complete reply bytes have arrived

#### Scenario: Stalled endpoint or slow progress callback
- **WHEN** a peer stalls or a synchronous progress callback consumes the remaining time
- **THEN** bounded wait slices continue caller servicing while time remains and the original deadline prevents subsequent IO or successful completion

### Requirement: Explicit historical native facts
Native identity/order samples lacking revision or input-epoch producers SHALL
remain explicit historical facts. They SHALL NOT construct operational guards,
durable receipts or advertised native support. The native executor SHALL enforce
its qualified preconditions again at the actual insertion boundary.

#### Scenario: Mutation observed without persistence evidence
- **WHEN** a native executor reports an attributed insertion and exact permitted after-order
- **THEN** the result remains historical insertion evidence, not durable commit, current target selection or writing authority

#### Scenario: Result exceeds bounded representation
- **WHEN** an insertion's resulting complete order cannot fit the protocol bound
- **THEN** the request is rejected before dispatch

### Requirement: Historical native source capture
The resident SDK SHALL return owned image bytes and explicit historical source
evidence from the measured guarded native capture procedure. It SHALL verify the
expected document, selected page and complete order inside both validated source
callbacks, retaining the same live Reader/document/controller and capture context.
Intermediate image bytes SHALL remain private until the final join, original
request admission and deadline checks succeed. This evidence SHALL NOT fabricate
content revisions, input epochs, atomicity, physical freshness, persistence or
continuing capture/write authority. Capture SHALL preserve unresolved effects.

#### Scenario: Final join fails after image encoding
- **WHEN** image encoding succeeds but the second join loses the original objects or expected full order
- **THEN** the request refuses and no intermediate PNG is published as successful capture evidence

#### Scenario: Capture exceeds ordinary control frame size
- **WHEN** a valid bounded PNG needs more than the ordinary 64 KiB frame allowance
- **THEN** only the current capture reply may use its explicit 1 MiB PNG and 1 MiB plus 64 KiB frame payload bounds, excluding the four-byte length prefix, while ordinary control and historical revision 1/2 payload bounds remain unchanged

#### Scenario: Capture delivery loses admission
- **WHEN** cancellation, connection loss or the original absolute deadline interrupts capture publication, transfer or final admission
- **THEN** the image cannot complete successfully, earlier unresolved insertion/selection evidence remains unchanged, and no deadline renewal or effect replay follows

#### Scenario: Capture protocol upgrades historical consumers
- **WHEN** the live protocol advances to support capture
- **THEN** canonical historical revision 1 and 2 frames retain their original tag grammar, bytes, digests and correlation, without becoming valid live requests

### Requirement: Visual-only window evidence
The resident SDK SHALL provide a separately correlated visual-only window capture
without ReaderFacts or page/write authority. It SHALL retain the original GUI
objects, request admission and absolute deadline through private encoding and
publication, with sticky refusal and a shared source/visual reentrancy guard.
The consumer SHALL fully validate the bounded PNG before exposing immutable
historical visual evidence. Only source/visual image replies may exceed the
ordinary control-frame bound. Visual evidence SHALL NOT settle uncertain effects.

#### Scenario: Library screen lacks Reader facts
- **WHEN** an admitted visual request captures an owned window without an open Reader page
- **THEN** it may return bounded image evidence without inventing page identity or allowing source capture or writing

#### Scenario: Nested capture or lost context
- **WHEN** capture reenters, loses an original object, expires, or loses admission before publication
- **THEN** it refuses even if the condition later recovers, and no partial image is published

#### Scenario: Visual protocol upgrade preserves history
- **WHEN** live transport advances to revision 4
- **THEN** historical revisions 1, 2 and 3 retain exact bytes, grammar, digests and correlation; old revisions reject visual tags and remain invalid live requests

### Requirement: Fresh conditional adjacent target selection
Native target selection SHALL be a separately correlated effectful request when
a separately qualified profile enables it. The installed RM2 insertion
profile SHALL leave this native selection route disabled. An enabled route SHALL
revalidate exact document, current page and complete order in a fresh actual Reader
join. It SHALL invoke no navigation when already on the target, otherwise at most
one qualified adjacent transition. A fresh post-transition join SHALL establish
the same actual objects, intended selected page and unchanged order before success.
Uncertain effects SHALL retain original operation/target identity without replay.
Historical selection SHALL NOT grant capture, writing or persistence authority.

#### Scenario: Target already selected
- **WHEN** a fresh joined observation matches the requested target and complete expected order
- **THEN** selection reports that historical observation without navigation

#### Scenario: Adjacent target needs one transition
- **WHEN** the actual source and complete order match and the target is its immediate successor
- **THEN** at most one transition is admitted, and success requires a separate fresh target join afterward under the original deadline

#### Scenario: Selection becomes uncertain
- **WHEN** the connection, deadline, original object identity or expected order is lost after selection admission
- **THEN** the original selection remains uncertain and neither navigation nor insertion is retried automatically; attempted uncertain selection retains the shared process effect gate across connections and conversations until separately admitted recovery or qualified settlement, while read-only requests remain available

#### Scenario: Reconcile an uncertain selection
- **WHEN** the caller requests read-only reconciliation
- **THEN** its payload preserves the original selection source, present target and order without fabricating insertion facts, and reported presence/current selection does not clear effect quarantine

### Requirement: Preserve historical journal wire identity
Historical journal inspection SHALL retain exact canonical original bytes and
their digest across supported wire revisions, independently of strict current
transport decoding. Unsupported or malformed history SHALL refuse without
rewriting or discarding evidence. History SHALL NOT authorize effect replay.

#### Scenario: Consumer upgrades from protocol revision 1 to 2
- **WHEN** a consumer loads a canonical revision 1 insertion request and response
- **THEN** it validates their original bytes, digest and same-revision correlation without re-encoding as revision 2 or clearing unresolved reservations; the live endpoint still rejects revision 1

#### Scenario: New tags appear under an old revision
- **WHEN** historical input uses selection tags under revision 1 or an unknown revision
- **THEN** inspection refuses the input without changing stored evidence

### Requirement: One-use native activation admission
The native bootstrap SHALL independently verify its exact profile and artifact
correspondence before exposing an endpoint. It SHALL consume a fresh bounded
supervisor admission bound to the current boot and parent process incarnation,
retain consumption evidence, and pin the admitted directory through startup.
Encoding admission SHALL NOT itself launch a process or advertise capability.

#### Scenario: Expired, mismatched or previously consumed admission
- **WHEN** launch admission has expired, identifies different artifacts or a different supervisor, or was already consumed
- **THEN** the bootstrap refuses it without accepting a socket request or clearing its consumption evidence for retry

#### Scenario: Directory replaced after admission
- **WHEN** the admission directory is replaced before endpoint startup
- **THEN** the replacement cannot become the admitted endpoint directory

#### Scenario: Payload environment inherited by a child
- **WHEN** the admitted adapter completes pre-main initialization
- **THEN** it removes preload, eager-binding and activation-directory environment variables while keeping existing hooks and mappings resident

### Requirement: Resident lifetime and bounded retirement
Logical request retirement SHALL end that request's publication authority without
unloading the adapter or routinely restarting xochitl. Native owner reclamation
SHALL require separate physical callback-completion evidence and bounded capacity.

#### Scenario: Late completion after cancellation
- **WHEN** a retired native request completes after the caller has canceled
- **THEN** its late delivery cannot authorize another request or erase mutation ambiguity

#### Scenario: Repeated insertions on an admitted installed profile
- **WHEN** an installed Reader insertion profile receives a fresh request after the previous request has completed and its native owners have been reclaimed
- **THEN** the executor can admit the fresh request in the same process subject to its ordinary identity, deadline and capacity checks
- **AND** an outstanding or unreconciled request still prevents admission to the occupied executor

### Requirement: Unsupported until qualified
Capability discovery SHALL remain observational and SHALL NOT activate the native
runtime. Unknown model/firmware/profile combinations and unimplemented integration
boundaries SHALL remain unsupported, independently of passing host protocol tests.

#### Scenario: Protocol feature enabled without native executor
- **WHEN** a consumer enables the native-adapter protocol feature alone
- **THEN** UnqualifiedPlatform continues to report unsupported native operations and the default dependency-free build remains available

### Requirement: Reproducible installed Reader bundle
The RM2 installed Reader adapter bundle SHALL bind its exact native library and
profile to a tablet-tested digest pair. The build SHALL validate the pinned Dobby
source archive, reconstruct the required compatibility edits, and verify the
resulting library and profile before packaging. The bundle SHALL include both
licenses and a checksum list, and remain separate from the Rust crate.

#### Scenario: Rebuild for the admitted RM2 firmware
- **WHEN** the pinned source inputs and the matching RM2 SDK are used to rebuild the bundle
- **THEN** packaging succeeds only if both native artifacts match the approved digests

#### Scenario: A changed source or native artifact is supplied
- **WHEN** the upstream source archive, compiled library or profile does not match its pinned digest
- **THEN** the build refuses to emit an installed Reader bundle

### Requirement: Resolve an admitted request in the active Qt editor

An editor host SHALL resolve the focused window and its current document controller on the GUI thread under the active request and host permission. It SHALL use the existing document order and insertion checks and report the selected page independently of the insertion result.

#### Scenario: The new page is adjacent while the original is still selected

- **WHEN** the controller inserts the requested page between two existing pages and the current selection stays on the original
- **THEN** the insertion reply identifies the new page and the verified order
- **AND** a fresh observation identifies the original as selected
- **AND** reconciliation reports target presence without issuing another insertion

#### Scenario: The editor cannot accept the request

- **WHEN** the host has no matching active view, live permission or authenticated request
- **THEN** the adapter cannot submit a page creation
- **AND** loss of the expected result after submission cannot be reported as a successful insertion

### Requirement: Explicit Reader plugin for a supervised Qt editor

The SDK SHALL provide a separately built opt-in Qt generic plugin that serves the existing Reader operations on the GUI thread. Before publishing an endpoint it SHALL verify the editor and loaded plugin identities and consume the original direct supervisor's single-use admission. A refusal SHALL leave the editor able to run without the endpoint.

#### Scenario: A supervised editor explicitly selects the Reader plugin

- **WHEN** a matching editor requests the plugin with its parent's fresh admission
- **THEN** that parent can observe the focused page, capture it, request a single insertion, check the new order and independently observe the actual selection through the authenticated channel
- **AND** an unresolved insertion cannot be repeated through another request

#### Scenario: No approved editor session

- **WHEN** the plugin has no matching editor or its admission is absent, expired, mismatched or already consumed
- **THEN** the plugin publishes no endpoint and makes no edit
- **AND** the existing installed profile and the editor's normal startup remain unchanged

### Requirement: Inspect neighboring page ink without changing the selection

The opt-in resident adapter SHALL accept a bounded read-only query naming
the document, selected page, immediately preceding page and one source
rectangle. It SHALL return only complete line bounds reported by that
preceding page's controller during the same guarded observation. It SHALL
NOT select, erase, navigate, change focus or grant authority to edit.

#### Scenario: Previous page still present

- **WHEN** the active scene and the requested previous page agree with the same document and order before and after the query
- **THEN** the client receives zero or more whole rectangles in the original portrait raster
- **AND** a line that crosses the query boundary retains its full reported bounds

#### Scenario: Missing, changed or unsupported neighbor

- **WHEN** the preceding scene is missing, another page is selected, the controller is reused, the geometry is unsupported or the result exceeds its bound
- **THEN** the operation returns no usable observation and changes neither page

#### Scenario: Invalid frame

- **WHEN** an identity is missing, the pages match, a rectangle is empty or outside the raster, the result exceeds 512 lines or the reply does not correspond to the request
- **THEN** the client or endpoint refuses the frame without admitting a mutation

### Requirement: Temporary progress beside the selected heading

The supervised Qt editor SHALL accept a pending label only for a matching active document and page with an unambiguous visible text editor and room beside its heading. The operation SHALL NOT change text, caret, focus, ink, undo history or selection. The protocol SHALL reject invalid identities and mismatched replies.

#### Scenario: A client waits for an answer

- **WHEN** the client requests progress on the selected page with room beside the heading
- **THEN** the editor attaches one noninteractive Working… label to that field and acknowledges the attachment
- **AND** no editable text or document operation is issued

#### Scenario: The display owner changes

- **WHEN** the field changes, the selected view is lost, another request starts or the connection closes
- **THEN** the label disappears without modifying the page or returning on a later visit

#### Scenario: The editor is slow to respond

- **WHEN** a client offers the label through the nonblocking operation
- **THEN** it attempts one write without waiting for a reply, reports only submission and retires the connection on a partial or failed send
- **AND** closing the display connection adds no document mutation to reconcile

#### Scenario: No safe heading is visible

- **WHEN** the selected page differs, the editor is ambiguous or the header cannot fit the label
- **THEN** the plugin refuses the display and leaves the document untouched

### Requirement: Supervised editor notebook capacity

The supervised Qt editor SHALL accept up to 256 original pages for insertion and represent up to 257 pages for selection observation, reconciliation and source capture. It SHALL maintain complete ordered identities, existing deadlines, frame bounds and refusal on inconsistent evidence. Older native record readers and pre-v4 messages SHALL retain their prior limits.

#### Scenario: Insert within a longer notebook

- **WHEN** the supervised editor admits an insertion into a notebook of 17 through 256 pages
- **THEN** the edit can proceed with the full original order and succeeds only with one new target immediately after the source and every original still in order

#### Scenario: Revisit the enlarged order

- **WHEN** the editor observes or captures the selected page after insertion into a 256-page notebook
- **THEN** the matching client can read all 257 page IDs and reject any mismatched capture

#### Scenario: No room to insert

- **WHEN** another insertion is requested with 257 existing pages
- **THEN** refuse before calling the editor mutation

### Requirement: Pending feedback during a draft wait

A client with a matching supervised editor MAY request temporary heading feedback on a draft subscription. The editor SHALL preserve the ordinary draft binding, explicit action, single correlated reply and acknowledgement semantics. It SHALL arm the accepted wait before attempting presentation. The optional label SHALL NOT change document content or consume input.

#### Scenario: Submit while a reply is pending

- **WHEN** an opted-in draft wait targets the selected conversation and there is room beside the heading
- **THEN** the editor can show one temporary label while listening on the same connection
- **AND** the next valid Submit yields the ordinary draft reply without an intermediate status reply

#### Scenario: Feedback cannot be shown or the wait ends

- **WHEN** the editor cannot fit the label or the visual guard expires
- **THEN** the display is omitted or removed without canceling a valid listener
- **AND** the label retires on submission, refusal or loss of the owning connection or page

#### Scenario: Ordinary draft wait

- **WHEN** a client requests a plain draft wait
- **THEN** the editor listens without requesting a progress label

### Requirement: Discoverable Return submission on an idle draft wait

A client MAY explicitly request a temporary shortcut hint while waiting for an ordinary draft. The selected editor SHALL arm the wait before offering the hint. It SHALL show the hint only for an unchanged, writable page with an empty input immediately below the heading and a binding that accepts unmodified Return and a newline commit. Presentation SHALL neither edit the notebook nor intercept input, change focus or send an additional reply.

#### Scenario: A matching editor has room beside the heading

- **WHEN** the client requests the hint on a matching selected page with space for the label
- **THEN** the editor can show “Type below · Return to send” beside the heading
- **AND** typing, submission, departure or disconnect retires the hint and a valid Submit uses ordinary draft acknowledgement

#### Scenario: Another shortcut or no room

- **WHEN** the transcript or shortcut does not match, the input is occupied or read-only, or the label does not fit
- **THEN** the editor omits the hint and keeps the accepted wait
- **AND** ordinary waits stay silent and progress requests retain their existing label
