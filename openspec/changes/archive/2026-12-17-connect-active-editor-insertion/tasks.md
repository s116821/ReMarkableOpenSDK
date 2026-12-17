## 1. Active editor

- [x] 1.1 Resolve the focused Qt view and current document controller under the original lease.
- [x] 1.2 Handle authenticated insertion, selection observation and reconciliation without inferring navigation.

## 2. Verification

- [x] 2.1 Exercise the existing endpoint with a focused Qt document and verify the selected page separately from the inserted page.
- [x] 2.2 Check refusal and ambiguity handling, document how an editor uses the interface and state the limits of the evidence.

[Hosted SDK checks](https://github.com/s116821/ReMarkableOpenSDK/actions/runs/50058889124/job/154324298263) used the authenticated endpoint with a focused Qt test document. The controller inserted the requested page once. Observation reported the still-selected original, and reconciliation found the new page without a second edit. The physical editor connection and tablet insertion remain unverified.
