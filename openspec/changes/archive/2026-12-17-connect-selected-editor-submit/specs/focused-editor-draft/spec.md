## ADDED Requirements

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
