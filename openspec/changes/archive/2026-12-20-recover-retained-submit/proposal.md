## Why

After a user changes focus before an acknowledgement, the editor preserves the saved draft but rejects every subsequent question at that position for the lifetime of the editor.

## What Changes

- Let the owner resume listening for a different draft after confirmed preservation.
- Consume repeats of the retained text without changing the field. Keep uncertain edits blocked.

## Capabilities

### Modified Capabilities

- `focused-editor-draft` — distinguish a preserved draft from an uncertain mutation during recovery.

## Impact

The Qt editor plugin and its hosted exercise change. The wire format and shortcut configuration stay the same.
