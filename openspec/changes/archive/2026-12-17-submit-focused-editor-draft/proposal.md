## Why

Saving a page does not express an intent to send a message. The editor owns the
live text and may have received more input by the time a consumer saves it.

## What Changes

- Accept an explicit shortcut on one bound, focused Qt Quick text field.
- Give the owner an exact draft and operation ID. Remove the submitted range
  only after a matching retention acknowledgement while that edit is current.
- Exercise a real Qt Quick TextEdit in the existing hosted editor check.

## Capabilities

### New Capabilities

- `focused-editor-draft` captures a deliberate Submit and acknowledges a conditional edit.

### Modified Capabilities

None.

## Impact

This is an opt-in C++ editor adapter. It changes no default keyboard behavior,
resident wire format, device profile, or installed package. The application
still owns binding the page and visit, choosing a shortcut, persistently
retaining the request, and confirming delivery on hardware.
