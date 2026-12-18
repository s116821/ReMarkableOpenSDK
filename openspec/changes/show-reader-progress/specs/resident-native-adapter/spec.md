## ADDED Requirements

### Requirement: Temporary progress beside the selected heading

The supervised Qt editor SHALL accept a pending label only for a matching active document and page with an unambiguous visible text editor and room beside its heading. The operation SHALL NOT change text, caret, focus, ink, undo history or selection. The protocol SHALL reject invalid identities and mismatched replies.

#### Scenario: A client waits for an answer

- **WHEN** the client requests progress on the selected page with room beside the heading
- **THEN** the editor attaches one noninteractive Working… label to that field and acknowledges the attachment
- **AND** no editable text or document operation is issued

#### Scenario: The display owner changes

- **WHEN** the field changes, the selected view is lost, another request starts or the connection closes
- **THEN** the label disappears without modifying the page or returning on a later visit

#### Scenario: No safe heading is visible

- **WHEN** the selected page differs, the editor is ambiguous or the header cannot fit the label
- **THEN** the plugin refuses the display and leaves the document untouched
