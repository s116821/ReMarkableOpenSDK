## Why

An empty line under a conversation heading gives no indication that it accepts a question or which key sends it. Saving instructions in the notebook would leave them visible even when the shortcut is off.

## What Changes

- Offer a transient hint beside the heading on an explicitly requested Return subscription.
- Reuse the selected editor's existing presentation and ordinary draft acknowledgement.

## Capabilities

### Modified Capabilities

- `resident-native-adapter`: allow an idle draft wait to advertise its configured action.

## Impact

The optional resident adapter and matching Qt editor gain one request kind. Existing waiters and stored notebooks do not change.
