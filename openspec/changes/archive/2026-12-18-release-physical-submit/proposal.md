## Why

A physical Submit can reach the application while its key is still down. A fresh request can then reject its own shortcut as unrelated input, leaving the question unanswered.

## What Changes

- Consume a valid physical shortcut on press and publish once on the matching release while the original edit is current.
- Keep committed input-method actions and keys without a native scan code available without a physical release.

## Capabilities

### Modified Capabilities

- `focused-editor-draft` — identify the release that completes a physical submission.

## Impact

Changes the focused Qt listener and its existing hosted editor scenario. The wire encoding, configured shortcut, acknowledgement and installed profile are unchanged. Consumers must use the matching editor build.
