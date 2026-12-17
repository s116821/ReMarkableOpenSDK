## Context

An insertion result describes the page that was added. A separate observation determines whether the editor selected it. Buddy already journals the requested UUID, checks the order and navigates once if needed.

## Decisions

- Use Qt's public generic plugin factory and a single explicit application launch request. Give the plugin its own key. Do not depend on a fixed executable layout, install hooks or replace a system plugin.
- Bind the development build to its editor and profile. Require the existing single-use admission from the supervising parent and match the loaded plugin. Publish the local socket only after admission. A rejected plugin leaves the application running.
- Reuse the authenticated Reader channel for observation, source capture, insertion, reconciliation and visual checks. Keep an unresolved edit from starting a second edit. The supervising client remains responsible for durable journaling.
- Keep the previous installed profile separate. A package and a test on the intended device are still required before enabling support.

## Rollback

An ordinary app start without the explicit plugin request loads no Reader endpoint. Building the plugin changes neither the installed service nor system settings.
