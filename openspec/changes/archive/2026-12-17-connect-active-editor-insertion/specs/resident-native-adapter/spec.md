## ADDED Requirements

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
