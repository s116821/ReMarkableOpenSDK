## Why

A reply can finish after the reader changes notebooks. The saved scene identifies the
earlier question, but it cannot tell a client whether the open editor has newer edits.
Typing into the foreground could put the reply on the wrong page.

## What Changes

- Add a conditional plain-text insertion to the supervised Qt editor protocol.
- Match the document, page and full live text around the insertion before editing.
- Report a confirmed editor change separately from refusal and unknown completion.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `focused-editor-draft` gains a conditional insertion on the selected page.

## Impact

Affects the opt-in resident client and Qt editor. The application remains responsible
for choosing a destination, claiming an unwritten answer and verifying its saved result.
