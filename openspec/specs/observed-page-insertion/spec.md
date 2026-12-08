# observed-page-insertion Specification

## Purpose
Identify the single new neighbor of a known page from two saved notebook orders.

## Requirements
### Requirement: Identify one adjacent insertion from observed page order
The SDK SHALL identify a newly added page when two observations of the same document differ only by one previously absent ID immediately after the original page. Comparison SHALL reject ambiguous IDs and treat recorded selection independently of insertion.

#### Scenario: A new page in the middle or at the end
- **WHEN** the original page and all existing page IDs retain their relative order, and exactly one new ID appears immediately after the original page
- **THEN** the comparison identifies that ID in the original document regardless of whether the saved selection is still on the original page, on the new page, or elsewhere.

#### Scenario: Another change
- **WHEN** only the selection changes, the document changes, IDs repeat, or a page is added elsewhere, removed, reordered or replaced
- **THEN** the comparison reports no matching insertion.

#### Scenario: A reply to an attributed insertion
- **WHEN** the resident client receives an insertion reply for a previously requested target
- **THEN** it requires the exact requested ID and document as well as the expected page-order change.
