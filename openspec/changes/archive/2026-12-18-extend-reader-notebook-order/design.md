## Context

The original adapter proof used 16 original pages and space for one insertion. The supervised editor uses public Qt methods and variable-size page lists. Fixed native-record readers remain separate.

## Goals / Non-Goals

Support longer notebooks through the current editor without scanning page content or changing treatment of a failed insertion. Keep the older adapter and its bounded native structures unchanged.

## Decisions

Use 256 originals as the working limit for this preview. Reserve one extra position so post-insertion order, revisit and capture agree. Two orders of 257 binary UUIDs require 8,224 bytes, within the existing 64 KiB control allowance. Validate the entire order, uniqueness, inverse mapping and source selection. The editor opts into the larger bound locally. Neither a wire request nor a larger order grants additional native permissions.

## Risks / Trade-offs

A full order costs more lookups. Preserve existing deadlines and stop on drift. Hosted checks establish representation and modeled behavior. The largest practical notebook on physical hardware remains a separate measurement.

## Verification

[Editor and transport checks](https://github.com/s116821/ReMarkableOpenSDK/pull/97#issuecomment-7844771961) exercised full-order insertion, refusal, observation, reconciliation and capture. On the RM2, verify one hold in the middle of a long notebook opens the new page before the model request. Repeat from the same source and confirm the conversation is reused, all original pages remain in order and the existing deadline is met.
