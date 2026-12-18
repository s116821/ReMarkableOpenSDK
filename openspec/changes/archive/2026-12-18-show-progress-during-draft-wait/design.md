## Context

A draft subscription owns its connection until the next explicit action or refusal. The existing standalone progress request consumes that same request slot.

## Decisions

Use a distinct protocol v4 request, kind 17, with the exact ordinary draft binding. One request digest covers both purposes. No progress acknowledgement precedes the draft. Older clients and ordinary waits retain their encoding. A consumer must know its editor supports this request before opting in.

Arm the listener first. While that wait still owns the connection, offer the existing noninteractive label on a matching selected editor. Missing space or an unavailable presentation cannot disable Submit. Retire the label on a terminal draft result or loss of its existing visual or connection owner. Do not change text, input focus or deadlines.

## Verification

Use the paired Rust and Qt fixtures to exercise the wire contract, a real editor action, refusal of the visual hint and cleanup. A physical tablet remains a separate consumer check.
