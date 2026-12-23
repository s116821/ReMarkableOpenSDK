## Context

The application already supplies the complete field split at the insertion
point. The editable question lies within the suffix. Two parallel subscriptions
would race for the same action.

## Goals / Non-Goals

Accept a single explicit action at exactly one of two locations. Do not
select a question by text search, infer an action from typing, or decide
whether an application should save or learn from a correction.

## Decisions

Add an opt-in v4 request (14) with the ordinary draft binding followed by
a half-open byte range (two big-endian u16 offsets) into its UTF-8 suffix.
Require nonempty unchanged text before the span within the suffix, a nonblank
original span and valid UTF-8 boundaries. This uses the original complete
text once and fits in the current frame. The Qt adapter converts the segments
to QString before comparing the caret position.

The usual top insertion still receives reply 12 and requires acknowledgement
to clear it. A changed span with an exact prefix, suffix and caret receives
reply 17 with a fresh submission ID, field revision and replacement text.
It completes the wait without an outstanding removal offer. The replacement
is already where the user put it. It grants no clearance, mutation or proof
of disk persistence. The request digest binds both alternatives to the page
and supplied original. A new wait requires a new explicit action.

## Risks / Trade-offs

Older v4 builds reject unknown kinds. Pin matching editor artifacts and keep
ordinary waits unchanged for older peers. The application must reconcile a
lost response with the live text and never resubmit it automatically.
