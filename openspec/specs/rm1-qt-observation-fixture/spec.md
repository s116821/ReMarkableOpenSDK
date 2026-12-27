# rm1-qt-observation-fixture Specification

## Purpose
Verify selected page identity, complete order and refusal boundaries in an owned offscreen Qt application on the first-generation ARM runtime. Stock editor and live input qualification remain separate.

## Requirements

### Requirement: Isolated observation inside an owned Qt application
The SDK research fixture SHALL bind an observation-only Qt plugin to the exact test application it builds. It SHALL retain the resident activation, artifact and authenticated peer checks and SHALL expose no production target or edit authority.

#### Scenario: Selected page and complete order
- **WHEN** the authenticated fixture requests Observe while a stable, focused full-page scene provides a matching document, page and complete order
- **THEN** the component SHALL return historical page facts through the existing wire contract using the editor order limit.

#### Scenario: Missing selection or lost ownership
- **WHEN** the view is ambiguous, missing or unfocused, or the session, directory, lease, peer or selection is lost during the read
- **THEN** the component SHALL return no successful observation and SHALL never substitute a saved page pointer.

#### Scenario: Non-observation requests
- **WHEN** the peer requests any command other than Observe
- **THEN** the component SHALL refuse before consulting the scene or dispatching an effect, leaving the fixture order and selection unchanged.

#### Scenario: Unrelated process
- **WHEN** an unrelated executable, profile, artifact or peer tries to participate
- **THEN** the component SHALL grant no access and SHALL never use the normal editor plugin as a fallback.

#### Scenario: Single observation on the target runtime
- **WHEN** the operator starts the dedicated offscreen observation mode under the target Qt runtime
- **THEN** the application SHALL issue only one Observe operation on its own synthetic pages, verify the full result and exit with a fixed status.
- **AND** it SHALL require the offscreen platform and software renderer and SHALL confer no stock editor or tablet input authority.
