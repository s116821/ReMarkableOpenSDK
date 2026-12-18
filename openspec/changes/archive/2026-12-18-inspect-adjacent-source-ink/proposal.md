## Why

When a reader opens a conversation immediately after its source page, the
handwritten question belongs to the preceding page. The client has a region
from the original portrait image. It needs to know which ink bounds the
editor associates with that area without returning to the source page or
changing anyone's work.

## What Changes

- Accept an explicit, read-only request for ink bounds on the immediately
  preceding page in the same document.
- Report complete rectangles, including lines extending past the requested
  region. Refuse unavailable or inconsistent observations without editing,
  selecting, or changing pages.

## Capabilities

### Modified Capabilities

- `resident-native-adapter`: inspect neighboring ink in the supervised Qt editor.

## Impact

Two new message kinds extend the existing opt-in client and Qt plugin.
Older peers reject unknown kinds. The result is a historical observation.
It cannot authorize erasure or prove that every reported stroke is a question.
