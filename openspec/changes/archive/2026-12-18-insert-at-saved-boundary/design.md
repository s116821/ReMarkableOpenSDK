## Context

Page selection and a persisted scene digest cannot establish the current text of an
editor. The existing draft acknowledgement can remove a submitted edit, but it
cannot place a later reply.

## Goals / Non-Goals

Support one insertion on the currently selected page without taking focus,
synthesizing keys, editing notebook files or navigating. Keep conversation
and retry policy in the consumer.

## Decisions

Use an additional v4 request (12) carrying document and page IDs, UTF-8 text before
and after the insertion, and the new text. Limit all three strings together to
60,000 bytes and the insertion to 16,384 bytes. Require a nonempty prefix and a
nonblank insertion. Exclude these strings from debug output. Existing frame
encodings stay unchanged. Consumers must pin a supporting peer.

Require the normal pre-dispatch mutation journal. Resolve a unique editable text
field in the selected scene on the GUI thread. Compare its complete plain text,
including unsaved edits, against the supplied boundary. Refuse active composition
or a selection. Use the editor's own insertion method, then check the page and
exact post-edit text again. Return TextInserted (15) for a confirmed edit.
An uncertain effect needs reconciliation. Only a separate readback can prove a save.

## Risks / Trade-offs

An absent or ambiguous editor, stale source, or unsupported text format leaves the
answer pending. The consumer owns deduplication across connections. The endpoint
must never retry a mutation on its own. A host test does not establish that the
tablet exposes a compatible field.
