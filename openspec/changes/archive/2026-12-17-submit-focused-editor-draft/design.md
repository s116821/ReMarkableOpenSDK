## Context

A conversation may contain a new draft above older text. The application knows
the insertion point and the original text. Qt Quick owns edits, composition and
the caret. A save notification cannot distinguish Submit from ordinary editing.

## Goals / Non-Goals

Read the committed insertion at a known position on an explicit input event.
Keep the remainder under editor control and preserve later edits. Selecting
the product shortcut, discovering a stock text field, and transporting a request
between processes are outside this adapter.

## Decisions

Attach only to a caller-selected TextEdit on its GUI thread. Require the
owner to validate the page and visit at capture and acknowledgement. Match a
configured key combination or exact input-method commit. Check the active
selection, editor composition and read-only state before consuming the event.
Use Qt UTF-16 positions and a document revision. Confirm the unmodified prefix
and suffix against the caller's baseline. Delegate removal to TextEdit so the
editor owns the edit. Consume the matching acknowledgement before calling the
editor to prevent a repeated effect.

## Risks / Trade-offs

The tablet may use a different host than a Qt Quick TextEdit or deliver
different keyboard events. A successful hosted check is limited to Qt Quick.
An unconfirmed removal requires reconciliation by the owner.
