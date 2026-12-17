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
