## 1. Deliver the editor component

- [x] 1.1 Connect Qt's plugin entry point to the admitted Reader session and reuse the existing document handlers.
- [x] 1.2 Build the ARMv7 plugin for the measured development editor with its profile and checksums.

## 2. Verify the integration

- [x] 2.1 Exercise explicit Qt plugin startup and the Reader protocol using the existing hosted checks.
- [x] 2.2 Document the delivery boundary and verify the previous installed profile remains unchanged.

[Hosted Qt startup and Reader protocol](https://github.com/s116821/ReMarkableOpenSDK/actions/runs/50070447025/job/154364439038)
passed with the owned editor. The ARMv7 development archive reproduced as
`8c6d100355722f433c9e81d1c9cc577808ab6d7a275ee04264deba39639690ee`.
This verifies packaging and the owned editor scenario. Device activation is still unverified.
