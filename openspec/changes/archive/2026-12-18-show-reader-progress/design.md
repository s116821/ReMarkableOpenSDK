## Context

Only the supervised Qt editor has the selected-scene join and the client connection needed to own a temporary indication.

## Goals / Non-Goals

Show a fixed, noninteractive status beside a visible heading. Exclude arbitrary message content, animation, timers, typing, focus changes and persisted edits.

## Decisions

Wire v4 command 16 carries the document and page IDs. Reply 19 acknowledges attachment only. The plugin uses the existing selected editor join and anchors a transparent painted item to that field. If the text or geometry is unsuitable it refuses. The caller remains responsible for choosing a conversation page.

The label belongs to the current connection. Its next request or disconnect retires the visual. Invalidation of the selected view or text also retires it, without reattaching on return. No automatic retries or additional polling.

The optional client helper makes one authenticated nonblocking write on an already open connection. It leaves the response pending until the caller closes that connection. A slow editor cannot hold up the answer while the client waits for a display receipt. The regular request API remains available for clients that need an acknowledgement.

## Risks / Trade-offs

The header can be off screen. Omitting feedback in that case preserves content. Hosted Qt evidence cannot qualify the physical display.
