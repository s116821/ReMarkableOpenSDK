## Context

A changed focus can prevent removal before the editor makes any edit. A failed post-edit check has a different outcome because the field may have changed.

## Goals / Non-Goals

Allow a fresh question after confirmed preservation without automatically retrying a submission or an edit. The client still owns durable reconciliation and disk verification.

## Decisions

Keep a digest of the preserved insertion under the existing document, page and text boundary. Compare it only at explicit Submit. Leave the listener armed for a different draft and require its own retention receipt. Refuse unrelated edits and keep the existing barrier for uncertain mutations.

## Risks / Trade-offs

An intentional exact repeat cannot be distinguished from replay at that same boundary. The client retains its own replay checks across editor restarts.
