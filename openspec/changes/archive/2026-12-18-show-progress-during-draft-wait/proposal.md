## Why

The editor accepts one request at a time. Showing temporary progress as a second request would retire an active draft listener before the user could interrupt an answer.

## What Changes

- Allow clients to request the temporary heading label as part of the wait for the next draft.
- Keep one final reply, the existing Submit action and the current acknowledgement rules.

## Capabilities

### Modified Capabilities

- `resident-native-adapter` gains an optional display hint on a draft wait.

## Impact

The Rust client and supervised Qt editor must agree on the new request. Clients with older editors continue to send ordinary waits. This change makes no firmware qualification claim.
