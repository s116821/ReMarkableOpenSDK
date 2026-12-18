## ADDED Requirements

### Requirement: Deliver a physical Submit on its matching key release

For a configured shortcut carrying a native scan code, the focused editor SHALL consume a valid press and publish the draft once on its matching release. The focused field, visit and edit SHALL still be current. Committed input-method actions and shortcut events without a native scan code SHALL retain their existing behavior.

#### Scenario: A physical key is held

- **WHEN** the user presses the configured physical shortcut and holds it through repeated key events
- **THEN** the SDK SHALL neither insert the shortcut nor deliver the draft while the key is held
- **AND** the matching non-repeat release SHALL deliver the unchanged draft once

#### Scenario: The editor changes during the press

- **WHEN** the text, focus or selected visit changes before the matching release
- **THEN** the SDK SHALL preserve the text and SHALL NOT publish the earlier action
