## Why

A single editor can contain a draft above a previously transcribed question.
The existing subscription requires all history to remain unchanged, so it
cannot tell the owner that the user deliberately submitted a correction.

## What Changes

- Let the owner nominate one existing span alongside the usual draft boundary.
- Report a submitted replacement separately and leave that text in the editor.
- Keep the existing draft-only command, acknowledgement and wire bytes intact.

## Capabilities

### Modified Capabilities

- `focused-editor-draft` gains an optional alternative to inserting a draft.

## Impact

The resident client, wire codec and supervised Qt editor change together.
Consumers must pin a supporting editor before requesting this operation.
The consumer owns identity, persistence, presentation and any learning decision.
