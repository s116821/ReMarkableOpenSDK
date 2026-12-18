## Context

A guard opened between key press and release can see a held key or its release. The editor already identifies a valid action in the focused field.

## Decisions

- When Qt supplies a physical scan code, remember the accepted press inside that field. Consume repeats. Recheck the same edit on release before publishing. Drop the pending action on an edit or focus loss.
- Preserve committed input and synthetic shortcut semantics. Do not add a delay, a global input hook or exemptions to the application's input guard.

## Risks

The hosted editor can exercise Qt event ordering. The actual scan code and input-method events reported by a particular keyboard still require a device check.
