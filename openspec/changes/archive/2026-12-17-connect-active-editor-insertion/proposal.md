## Why

An editor that owns a Qt Quick window can already identify its current document. Insertion still requires the caller to supply a separate controller, and its receipt alone cannot say which page is visible.

## What Changes

Let the authenticated editor endpoint resolve the active window and document controller on its own GUI thread for a single admitted operation. Support a fresh selection read and reconciliation independently of insertion.

## Capabilities

### Modified Capabilities

- `resident-native-adapter` covers active editor requests and observation of the selected page after insertion.

## Impact

This extends the Qt host interface. It does not install an editor extension, change a firmware profile or start a service.
