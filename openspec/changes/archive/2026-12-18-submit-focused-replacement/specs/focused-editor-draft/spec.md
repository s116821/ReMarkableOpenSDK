## ADDED Requirements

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
