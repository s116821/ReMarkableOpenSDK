## ADDED Requirements

### Requirement: Remove an exact plain-text span from the selected editor

The supervised editor SHALL remove only a nonblank span supplied with a nonempty
prefix and the complete suffix on the selected document and page. It SHALL match
the full live field, preserve the surrounding text, and leave focus and navigation
alone. The caller owns permission to remove the span and verification of its save.

#### Scenario: Undo an owned insertion

- **WHEN** an authenticated client requests removal and the entire selected plain-text field equals the prefix, span and suffix
- **THEN** the editor removes the supplied span once and confirms the exact prefix and suffix in the same field

#### Scenario: Stale text, selection or destination

- **WHEN** any supplied text or page differs, the matching field is ambiguous or busy, or a draft is pending
- **THEN** the editor declines the edit without removing text

#### Scenario: The result cannot be observed

- **WHEN** the editor attempts removal but cannot confirm the result
- **THEN** the outcome is uncertain and the client must reconcile it without automatic replay
