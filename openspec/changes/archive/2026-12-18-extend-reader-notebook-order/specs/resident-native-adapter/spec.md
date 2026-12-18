## ADDED Requirements

### Requirement: Supervised editor notebook capacity

The supervised Qt editor SHALL accept up to 256 original pages for insertion and represent up to 257 pages for selection observation, reconciliation and source capture. It SHALL maintain complete ordered identities, existing deadlines, frame bounds and refusal on inconsistent evidence. Older native record readers and pre-v4 messages SHALL retain their prior limits.

#### Scenario: Insert within a longer notebook

- **WHEN** the supervised editor admits an insertion into a notebook of 17 through 256 pages
- **THEN** the edit can proceed with the full original order and succeeds only with one new target immediately after the source and every original still in order

#### Scenario: Revisit the enlarged order

- **WHEN** the editor observes or captures the selected page after insertion into a 256-page notebook
- **THEN** the matching client can read all 257 page IDs and reject any mismatched capture

#### Scenario: No room to insert

- **WHEN** another insertion is requested with 257 existing pages
- **THEN** refuse before calling the editor mutation
