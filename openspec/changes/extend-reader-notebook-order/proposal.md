## Why

An ordinary 18-page notebook is rejected before the editor can capture a question. Inserting after a page in a 17-page notebook also fails even though the protocol has room for every identifier.

## What Changes

- Let the supervised Qt editor handle 256 originals and one newly inserted page.
- Apply the same observation bound to capture and readback. Keep the legacy native adapters and historical wire revisions within their current limits.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `resident-native-adapter` covers the supervised editor's order and capture capacity.

## Impact

The Qt plugin and its matching client need to ship together. Existing message layouts, image and frame budgets, deadlines and device eligibility remain unchanged.
