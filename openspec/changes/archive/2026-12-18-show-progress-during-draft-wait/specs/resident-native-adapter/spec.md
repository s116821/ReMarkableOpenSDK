## ADDED Requirements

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
