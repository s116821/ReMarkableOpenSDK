## Why

An editor client waiting for an answer needs to show activity without writing and later deleting temporary text. A document edit can move the caret, change the saved transcript or create an undo step.

## What Changes

- Add a connection-scoped pending label beside the first line of the selected editor.
- Bind the label to an admitted page and retire it on changes to the page, field, request or connection.
- Keep existing commands and their wire encodings unchanged.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `resident-native-adapter` adds an optional visual operation.

## Impact

The Rust client and supervised Qt editor plugin gain an additive operation. It grants no document authority. Earlier adapters do not gain a new capability.
