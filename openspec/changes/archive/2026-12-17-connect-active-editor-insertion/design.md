## Context

The existing page insertion job needs a live Qt view. A separate process cannot supply pointers into the editor.

## Decisions

- Use the editor’s focused window and existing QML engine. Reuse the SDK’s selected-view lookup for the document controller. Resolve it again for the post-insertion read.
- Accept only an incoming authenticated request and the host’s live permission. Keep the caller’s original journal, deadline and operation. Do not initiate another mutation on loss of a reply.
- Use the same page order reader for Observe and Reconcile. An insertion receipt names the inserted page. A separate observation identifies the actual selection.

## Limits

Only the editor can host this code. A Qt integration check cannot establish that a particular tablet firmware has loaded the host.
