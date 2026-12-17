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
text from an attempted edit whose outcome is unknown. A retained but uncleared draft SHALL require
reconciliation by its owner before a new submission.

#### Scenario: The owner retains the request

- **WHEN** the retention acknowledgement matches the pending operation and unchanged draft
- **THEN** the editor removes only that insertion and the owner can verify focus and the restored text

#### Scenario: A different edit or visit intervenes

- **WHEN** the user changes the draft or leaves the bound visit before acknowledgement
- **THEN** the adapter preserves the text and a duplicate acknowledgement cannot cause a later removal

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
