## ADDED Requirements

### Requirement: Inspect neighboring page ink without changing the selection

The opt-in resident adapter SHALL accept a bounded read-only query naming
the document, selected page, immediately preceding page and one source
rectangle. It SHALL return only complete line bounds reported by that
preceding page's controller during the same guarded observation. It SHALL
NOT select, erase, navigate, change focus or grant authority to edit.

#### Scenario: Previous page still present

- **WHEN** the active scene and the requested previous page agree with the same document and order before and after the query
- **THEN** the client receives zero or more whole rectangles in the original portrait raster
- **AND** a line that crosses the query boundary retains its full reported bounds

#### Scenario: Missing, changed or unsupported neighbor

- **WHEN** the preceding scene is missing, another page is selected, the controller is reused, the geometry is unsupported or the result exceeds its bound
- **THEN** the operation returns no usable observation and changes neither page

#### Scenario: Invalid frame

- **WHEN** an identity is missing, the pages match, a rectangle is empty or outside the raster, the result exceeds 512 lines or the reply does not correspond to the request
- **THEN** the client or endpoint refuses the frame without admitting a mutation
