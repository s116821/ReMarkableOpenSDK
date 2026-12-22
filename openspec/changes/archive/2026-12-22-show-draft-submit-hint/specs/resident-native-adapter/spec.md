## ADDED Requirements

### Requirement: Discoverable Return submission on an idle draft wait

A client MAY explicitly request a temporary shortcut hint while waiting for an ordinary draft. The selected editor SHALL arm the wait before offering the hint. It SHALL show the hint only for a matching heading with the draft immediately below it and a binding that accepts unmodified Return and a newline commit. Presentation SHALL neither edit the notebook nor intercept input, change focus or send an additional reply.

#### Scenario: A matching editor has room beside the heading

- **WHEN** the client requests the hint on a matching selected page with space for the label
- **THEN** the editor can show “Type below · Return to send” beside the heading
- **AND** typing, submission, departure or disconnect retires the hint and a valid Submit uses ordinary draft acknowledgement

#### Scenario: Another shortcut or no room

- **WHEN** the heading or shortcut does not match or the label does not fit
- **THEN** the editor omits the hint and keeps the accepted wait
- **AND** ordinary waits stay silent and progress requests retain their existing label
