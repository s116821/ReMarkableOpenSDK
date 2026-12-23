## Why

The Reader service cannot directly call the document controller inside an editor. A Qt application can explicitly request a generic plugin when it starts. This gives an opted-in editor a place to handle the existing Reader requests without depending on fixed program addresses.

## What Changes

Build an opt-in Qt plugin for a supervised Reader session. Use the existing activation, authenticated endpoint, focused document lookup and capture APIs. Keep the previous installed profile intact.

## Capabilities

### Modified Capabilities

- `resident-native-adapter` adds an explicit Qt host for the same Reader protocol.

## Impact

The plugin is a separate development artifact. It does not install itself or change the default Rust crate, stock services, or device qualification.
