# focused-editor-draft Specification

## Purpose
Capture an explicit follow-up in a bound Qt Quick editor and preserve later edits
while the request is saved.
## Requirements
### Requirement: Submit the focused draft once

The SDK SHALL recognize only an explicitly configured action on an authorized,
focused Qt Quick text editor. It SHALL supply the exact committed insertion,
its edit revision and a fresh operation ID. It SHALL preserve ordinary input,
selection, preedit and text outside the owned insertion.

#### Scenario: A user submits text above existing conversation history

- **WHEN** the configured key or committed input action reaches the bound editor with the caret after the new text
- **THEN** the owner receives the inserted text once, excluding the action and existing history

#### Scenario: A user types normally or composes text

- **WHEN** an ordinary editing event occurs or the field has a selection or unfinished composition
- **THEN** the adapter leaves the event to the editor without issuing a submission

### Requirement: Acknowledge only the retained edit

The SDK SHALL require acknowledgement of that operation and a current field,
visit, focus and edit before requesting removal. It SHALL distinguish preserved
text from an attempted edit whose outcome is unknown. After confirmed
preservation the owner SHALL reconcile its retained request before listening
again. At that boundary the SDK SHALL consume a repeat of the retained draft
without issuing another operation and SHALL accept a different explicit draft.
An uncertain mutation SHALL continue to block that boundary.

#### Scenario: The owner retains the request

- **WHEN** the retention acknowledgement matches the pending operation and unchanged draft
- **THEN** the editor removes only that insertion and the owner can verify focus and the restored text

#### Scenario: A different edit or visit intervenes

- **WHEN** the user changes the draft or leaves the bound visit before acknowledgement
- **THEN** the adapter preserves the text and a duplicate acknowledgement cannot cause a later removal

#### Scenario: A preserved draft is followed by another question

- **WHEN** the owner resumes listening at the same page and text boundary after confirmed preservation
- **THEN** submitting the unchanged draft leaves the text intact and the listener ready
- **AND** explicitly submitting different text issues a fresh identity whose acknowledgement can clear only that new draft

#### Scenario: A removal was attempted but cannot be verified

- **WHEN** the owner requests another wait at the affected boundary
- **THEN** the editor refuses the wait without assuming the earlier removal succeeded or repeating it

### Requirement: Receive a submission from the selected page

An authenticated client SHALL be able to wait for one explicit action using
a document and page identity, an expected insertion boundary and a shortcut.
The editor SHALL restrict input to a focused field in that selected scene.
Waiting for user input SHALL NOT extend authorization for a native edit.

#### Scenario: A deliberate action reaches the client

- **WHEN** an authorized editor receives a matching action on the expected page
- **THEN** the original request receives the exact draft, editor revision and unique draft identity
- **AND** the application can service its other input while awaiting the action

#### Scenario: The user switches pages

- **WHEN** the selected visit changes before the retention acknowledgement
- **THEN** a late acknowledgement cannot clear text on either page

### Requirement: Return retention on the same connection

The SDK SHALL accept acknowledgement only for the issued draft on its original
connection. A retained acknowledgement SHALL use the existing mutation journal
boundary. Canceling SHALL preserve the draft. An uncertain edit SHALL remain
distinct from confirmed clearance in the editor.

#### Scenario: The retained edit is current

- **WHEN** the client durably retains the draft and acknowledges its ID while the editor remains current
- **THEN** the editor confirms removal of the exact insertion, without implying a completed disk save

#### Scenario: Acknowledgement has the wrong identity

- **WHEN** a different connection or draft identity requests removal
- **THEN** no text is changed

### Requirement: Insert plain text at a verified boundary on the selected page

The supervised editor SHALL accept an authenticated, journaled insertion only
for the selected document and page, an unambiguous editable field, and the
complete expected text before and after the proposed insertion. It SHALL preserve
the surrounding text and SHALL NOT change focus or navigate. Confirmation SHALL
mean the exact edit was observed in the live editor, with disk persistence
verified separately by the consumer.

#### Scenario: The original question is still present

- **WHEN** a client supplies the selected page and the exact live boundary of an unchanged question
- **THEN** the editor inserts the supplied plain text once and confirms the exact result

#### Scenario: The selected page or live contents changed

- **WHEN** the document or page differs, an unsaved edit changes the boundary, or the user has a selection or ongoing composition
- **THEN** the editor refuses before changing the field

#### Scenario: Completion cannot be verified

- **WHEN** the editor has attempted insertion but the result or selected scene cannot be verified
- **THEN** the client treats the effect as uncertain and does not repeat it automatically

### Requirement: Remove an exact plain-text span from the selected editor

The supervised editor SHALL remove only a nonblank span supplied with a nonempty
prefix and the complete suffix on the selected document and page. It SHALL match
the full live field, preserve the surrounding text, and leave focus and navigation
alone. The caller owns permission to remove the span and verification of its save.

#### Scenario: Undo an owned insertion

- **WHEN** an authenticated client requests removal and the entire selected plain-text field equals the prefix, span and suffix
- **THEN** the editor removes the supplied span once and confirms the exact prefix and suffix in the same field

#### Scenario: Stale text, selection or destination

- **WHEN** any supplied text or page differs, the matching field is ambiguous or busy, or a draft is pending
- **THEN** the editor declines the edit without removing text

#### Scenario: The result cannot be observed

- **WHEN** the editor attempts removal but cannot confirm the result
- **THEN** the outcome is uncertain and the client must reconcile it without automatic replay

### Requirement: Submit a replacement in a known field

The SDK SHALL let clients offer one nonblank span in the exact saved suffix as an
alternative to a new draft. The SDK SHALL accept an explicit configured action
only in the selected focused editor with an unambiguous edit, no selection or
composition, the caret at the end of the submitted text and unchanged text
outside that edit. An existing draft-only subscription SHALL retain its
original behavior and encoding.

#### Scenario: Submit a correction

- **WHEN** the user replaces the nominated span with different nonblank text and invokes the shortcut
- **THEN** the client receives a distinct replacement result with a fresh identity, exact text and editor revision bound to the original request
- **AND** the editor preserves the entire field and offers no draft removal for that identity

#### Scenario: Submit a new draft instead

- **WHEN** the user inserts a draft at the original boundary and leaves the complete suffix intact
- **THEN** the ordinary draft submission and conditional acknowledgement rules apply

#### Scenario: Skip an invalid or ambiguous edit

- **WHEN** the span is invalid, the nominated text is unchanged, both locations have edits, or the field or visit no longer matches
- **THEN** the SDK does not issue a replacement submission or remove text

### Requirement: Deliver a physical Submit on its matching key release

For a configured shortcut carrying a native scan code, the focused editor SHALL consume a valid press and publish the draft once on its matching release. The focused field, visit and edit SHALL still be current. Committed input-method actions and shortcut events without a native scan code SHALL retain their existing behavior.

#### Scenario: A physical key is held

- **WHEN** the user presses the configured physical shortcut and holds it through repeated key events
- **THEN** the SDK SHALL neither insert the shortcut nor deliver the draft while the key is held
- **AND** the matching non-repeat release SHALL deliver the unchanged draft once

#### Scenario: The editor changes during the press

- **WHEN** the text, focus or selected visit changes before the matching release
- **THEN** the SDK SHALL preserve the text and SHALL NOT publish the earlier action
