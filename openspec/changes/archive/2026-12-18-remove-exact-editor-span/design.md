## Context

A draft acknowledgement removes submitted input. It does not own delivered
output. Undo must leave the draft, heading and earlier exchanges alone.

## Goals / Non-Goals

Support an exact inverse of insertion on the selected field. The SDK does not
choose the exchange, search for matching words or interpret history gestures.

## Decisions

Reuse the bounded three strings and page identity of InsertText. Add request
13 and response 16 to revision 4. A plugin lacking the operation will refuse
the request. Match the full field before invoking Qt remove once, using UTF-16
positions derived from the verified strings. Reacquire the same selected field
and compare the concatenated prefix and suffix before reporting TextRemoved.

## Risks / Trade-offs

A text match cannot establish ownership across visits. The consumer must prove
the original operation and current visit, journal the intent and verify the save.
If an editor disappears after invocation, reconciliation takes precedence over retry.
