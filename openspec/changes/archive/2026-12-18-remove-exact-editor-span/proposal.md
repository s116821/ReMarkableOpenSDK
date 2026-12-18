## Why

A client can add a completed exchange but cannot undo it without relying on a
caret or the user's native undo stack. Either can target unrelated work.

## What Changes

- Pair selected text insertion with a bounded operation that removes the exact supplied span.
- Check the complete live field and return a distinct acknowledgement after observing the result.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `focused-editor-draft` gains exact span removal on the selected page.

## Impact

The resident protocol, Rust client and supervised Qt editor change together.
Only the consumer can decide whether an exchange is eligible for undo.
