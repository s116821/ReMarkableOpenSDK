## Context

The selected scene is the conversation. The source may still have a live
controller through the previous scene view. A document ID or a page number
alone is insufficient to identify it.

## Goals / Non-Goals

Support one explicit query on a portrait page. Never select items, erase ink,
move focus, navigate, or load pages on the caller's behalf. Keep the public
platform capability list unchanged. This query is separate from text editing.

## Decisions

- Use the existing authenticated request and reply digest. Command 15 carries
  the document ID, selected page ID, preceding page ID and one rectangle.
  Reply 18 carries a count and up to 512 whole rectangles. Numbers are
  big-endian unsigned 16-bit values. Rectangles are x, y, width, height in
  the original 1404 by 1872 portrait raster, with exclusive end coordinates.
  Never clip or drop an outlying line to make a footprint look contained.
- Join the active scene through the existing selected-view observer. Verify
  page order, wrapper, previous view and its distinct controller, page IDs
  and portrait geometry around the direct bounding-rectangle query. Return
  no geometry if this ownership changes. Do not wait for a neighbor to load.
- Keep the observation separate from any future mutation. A later edit would
  require its own live validation and saved-source readback.

## Risks / Trade-offs

The firmware can discard or reuse the preceding view. Refuse that request.
Qt declarations establish a candidate interface only. An editor fixture can
verify routing, coordinate conversion and refusal. Physical compatibility
requires a separate observation on the installed firmware.
