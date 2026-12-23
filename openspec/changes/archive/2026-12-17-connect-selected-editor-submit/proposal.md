## Why

The focused editor can recognize an intentional submission, but the application
cannot yet receive it through the resident connection or confirm retention.

## What Changes

- Let the authenticated client listen for a single submission on an identified page.
- Check the active scene and the exact surrounding text before delivering a draft.
- Route the retention decision back to the editor that issued it.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `focused-editor-draft` adds selected page ownership and the resident exchange.

## Impact

The opt-in Qt editor and Rust native adapter gain additive revision 4 messages.
Ordinary Reader requests keep their current encoding and deadlines. The calling
application owns shortcut selection, durable retention and saved-page readback.
