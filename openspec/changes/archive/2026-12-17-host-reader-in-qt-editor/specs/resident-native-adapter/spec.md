## ADDED Requirements

### Requirement: Explicit Reader plugin for a supervised Qt editor

The SDK SHALL provide a separately built opt-in Qt generic plugin that serves the existing Reader operations on the GUI thread. Before publishing an endpoint it SHALL verify the editor and loaded plugin identities and consume the original direct supervisor's single-use admission. A refusal SHALL leave the editor able to run without the endpoint.

#### Scenario: A supervised editor explicitly selects the Reader plugin

- **WHEN** a matching editor requests the plugin with its parent's fresh admission
- **THEN** that parent can observe the focused page, capture it, request a single insertion, check the new order and independently observe the actual selection through the authenticated channel
- **AND** an unresolved insertion cannot be repeated through another request

#### Scenario: No approved editor session

- **WHEN** the plugin has no matching editor or its admission is absent, expired, mismatched or already consumed
- **THEN** the plugin publishes no endpoint and makes no edit
- **AND** the existing installed profile and the editor's normal startup remain unchanged
