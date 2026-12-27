## Context

A stock saved source and even a matching screenshot cannot identify the active view in general. A Qt application can opt into a generic plugin at startup. This is a separate experiment from the historical pre-main adapter in `qualify-rm1-logical-navigation`. That adapter still requires independent provider and lifecycle evidence and has no production profile.

## Decisions

Build a private plugin with key `buddyobserve` and bind its profile to the exact test executable produced by the same build. Use the existing single-use activation directory, loaded-artifact check and authenticated endpoint. Allow no environment override for the executable digest. Never put the library into system plugin directories or the editor package. Only an owned fixture with deliberately synthetic pages participates.

Accept only an Observe request under a live lease. On the Qt GUI thread take the focused, visible and active window, its engine, the selected-view join and a complete order in a single permitted observation. Use the existing editor order budget. Recheck ownership across callbacks and refuse on uncertainty. Return only protocol facts. Do not include insertion, a creation bridge, capture, draft listening, worker acquisition or page controls in the component.

## Risks and limits

An owned Qt fixture cannot demonstrate availability of the same relationships on a stock tablet, reliable physical screen refresh or authorization for an effect. The hosted build and an ARM compilation remain separate from any future supervised native activation. Deleting the private output directory retires the fixture.
