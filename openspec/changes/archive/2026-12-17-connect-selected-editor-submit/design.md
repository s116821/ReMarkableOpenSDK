## Context

A person may spend any amount of time typing. A live mutation lease cannot span
that interval, and repeatedly requesting editor snapshots would inspect ordinary
typing. The authenticated resident socket already identifies the application.

## Goals / Non-Goals

Carry a deliberate action from the selected editor and return the decision to that
editor. Leave the product's shortcuts and conversation storage to its caller.

## Decisions

Use one request and one response for an explicit listening operation. Release
the bounded setup lease while awaiting input. Preserve the original correlation
and peer and start the normal bounded output window when the user submits.
Closing the client cancels the wait. No periodic query or extra socket is needed.

The caller supplies the expected page, shortcut and text before and after the
owned insertion. Check the active scene on Submit and acknowledgement. A new
page visit invalidates the old binding. A retained acknowledgement is a journaled
mutation. Its result describes the in-memory edit. Consumers must check the
saved page separately and reconcile uncertainty without replaying the edit.

## Risks / Trade-offs

Older endpoints reject the additional commands. Both ends must support them.
The hosted Qt editor establishes the exchange and selected field behavior.
Actual tablet field exposure and physical keyboard behavior require device evidence.
