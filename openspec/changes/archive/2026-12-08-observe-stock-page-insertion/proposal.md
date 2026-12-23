## Why

When the stock editor creates a page, the application observing the notebook may not know the new page ID in advance. A before-and-after check must distinguish a single insertion after the original page from a page turn or an unrelated edit.

## What Changes

Add a shared comparison of ordered page IDs and a read-only example for comparing saved observations. Use the same comparison to check an existing insertion reply against the caller’s requested target.

## Capabilities

### New Capabilities

- `observed-page-insertion`: Identify the new adjacent page from two observations of one notebook.

### Modified Capabilities

None.

## Impact

Adds an SDK function and a developer example. Existing wire frames and firmware qualification keep their present semantics.
