## ADDED Requirements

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
