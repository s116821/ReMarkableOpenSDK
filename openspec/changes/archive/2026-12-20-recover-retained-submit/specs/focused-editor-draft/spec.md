## MODIFIED Requirements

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
