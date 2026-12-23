# Read an RM1 framebuffer during a supervised test

`scripts/rm1_framebuffer_capture.c` reads the visible portion of `/dev/fb0`
on a reMarkable 1. The [measured display layout](https://github.com/s116821/ReMarkableOpenSDK/blob/0e2b41de22302caa11e3ecd7dde6af5eae59793a/openspec/changes/qualify-rm1-logical-navigation/profile-evidence-matrix.md#physical-rm1-display-read)
is 1404 × 1872 RGB565. The helper obtains the current stride, offsets and
allocation from the [Linux framebuffer API](https://docs.kernel.org/fb/api.html).
It requires the same valid layout on either side of the read and writes an
RGB PPM image to stdout in framebuffer row order.

Compile for the device using the matching RM1 SDK. For a host check, compile
both files with `cc -std=c11 -Wall -Wextra -Werror -pedantic` and run the
test executable built from `scripts/rm1_framebuffer_capture_test.c`.
The test uses a local file with row padding and nonzero offsets, and checks
rejection of an incomplete final row and unsupported layouts.

On authorized hardware, verify the enrolled USB SSH identity before staging the
exact reviewed helper in a private temporary directory. Show only the backed-up
test page before taking each capture. Collect stdout to a private temporary file
on the host with an outer deadline. Accept it only after a successful exit and
a complete PPM decode at 1404 × 1872. Remove the staged helper when the test ends.

This captures framebuffer memory. Record the independently observed page
landmark, physical orientation and page order as separate evidence. Matching
before/after geometry does not establish an atomic image or a settled e-paper
panel. The image supplies no native page identity or permission to issue input.

## Physical result on firmware 3.29.1.0

On December 4, 2026, the [v0.7.0 helper](https://github.com/s116821/ReMarkableOpenSDK/blob/v0.7.0/scripts/rm1_framebuffer_capture.c)
captured a two-page PDF in the stock reader on an RM1. The operator reported
the shape and corner on the tablet before each capture.

| Manual action | Shape seen on the tablet and in the captured image | Captured page counter |
| --- | --- | --- |
| Open page 1 | Circle at upper left | 1 / 2 |
| Turn forward once | Square at lower right | 2 / 2 |
| Turn back once | Circle at upper left | 1 / 2 |

All three captures decoded as upright 1404 × 1872 portrait images. The first
and last had identical RGB pixels across the entire frame. Each capture began
after the operator saw the page. SDK-issued navigation, native page identity
and panel refresh timing still need separate verification.

## Supervised SDK button trial

On an authorized, idle RM1 with the backed-up two-page PDF, request input
selection with `cargo run --quiet --example rm1_page_button -- next` or
`previous`. Compile `scripts/rm1_page_button.c` with the matching vendor SDK.
Its argument is the Linux key code from the planner. The executor accepts
only left/right and tests the RM1 GPIO input descriptor and idle key state.
It attempts one press and release. A short write triggers release-only
recovery and an uncertain result.

Pin the exact tablet, firmware, helper hashes, fixture PDF and saved page
table before the run. Use the framebuffer read to identify the current
fixture page and check the expected in-document neighbor. Recheck the
same source frame and fixture immediately before issuing input. Stop
after a refusal, partial transfer or uncertain outcome. A successful
write only records submission. Verify the fresh destination separately
with the capture helper, including the visible page marker. Keep physical
screen settlement and native page identity separate from these captures.

The Linux 5.4 [event-device implementation](https://github.com/torvalds/linux/blob/v5.4/drivers/input/evdev.c)
accepts writes of complete input events. The vendor's
[RM1 device tree](https://github.com/reMarkable/linux/blob/d54fe67bf86e918468b936f97a2ec39f4f87a3d9/arch/arm/boot/dts/zero-gravitas-factory.dts#L82-L104)
assigns the two page keys. The ordinary `Platform::navigate` capability still
requires a native source guard and completion evidence.

### SDK-planned turns on the physical RM1

On December 6, 2026, the shared SDK input planner and one-pulse Linux helper
exercised the backed-up two-page PDF on firmware 3.29.1.0. The source matched
the previously observed full-frame circle before sending input. The recorded
PDF and its two saved page IDs and redirects stayed unchanged.

| SDK request | One submitted key | Captured destination |
| --- | --- | --- |
| Next | Right (106) | Lower-right square, 2 / 2 |
| Previous | Left (105) | Upper-left circle, 1 / 2 |

Two fresh framebuffer reads matched the corresponding full-frame manual
reference at each destination. The final pixels matched the original circle.
The temporary tablet directory was removed. This verifies the SDK-planned
button path and framebuffer evidence on the tested firmware. Native current
page identity, physical panel settlement and production Reader admission
remain open.

In a second run on the same firmware, the stock USB endpoint `GET /documents/`
reported `CurrentPage` as 0, 1 and 0 for the test PDF. Fresh framebuffer
captures matched pages 1, 2 and 1. The stock `LastOpen` setting named the PDF
before and after each sample. This verifies a zero-based position for a known
open document. Identifying which notebook is on screen requires separate evidence.

### Two-page ink notebook on firmware 3.29.1.0

On 23 December 2026, a supervised stock USB trial used two synthetic editable
strokes on blank portrait pages. Page 1 contained an upper-left circle and
page 2 a lower-right square. The stock importer assigned new document, page
and author IDs. Both ink files survived byte for byte in the same order.
The supervisor backed up the imported notebook and used the **assigned**
IDs for all subsequent checks.

Five individually checked touchscreen contacts opened the selected PDF page,
closed the PDF, opened the new notebook, displayed its grid after both turns
and returned to the current page. The [Gen1 placement](https://github.com/canselcik/libremarkable/blob/d9125f136ed34926c2528c34722aa3494611d644/src/device/mod.rs)
predicted the observed portrait controls with both touch axes reversed.
This is evidence for those controls only. The SDK selected the GPIO buttons
for the two page turns. No touch gesture served as a fallback.

The supervisor checked the stock selection, page order, source frame and
expected neighbor before each turn. The [planner](../examples/rm1_page_button.rs)
and [one-pulse helper](../scripts/rm1_page_button.c) were unchanged from
v0.22.0. Each key was submitted once. Two fresh framebuffer reads and
bracketing metadata reads were recorded at each destination. No independent
observer watched the physical panel during this trial.

| Observed view | USB index | Stored page and revision | Circle overlap | Square overlap |
| --- | ---: | --- | ---: | ---: |
| First open | 0 | Page 1, `1:1` | 0.945 | 0.000 |
| Next, right key 106 | 1 | Page 2, `1:2` | 0.000 | 0.999 |
| Previous, left key 105 | 0 | Page 1, `1:3` | 0.945 | 0.000 |
| Page overview | 0 | Page 1, `1:3` | 0.002 | 0.000 |
| Current page reopened | 0 | Page 1, `1:3` | 0.945 | 0.000 |

Overlap is intersection over union of dark pixels against each page of
the stock PDF export at 1404 × 1872. The comparison used grayscale below 96
within columns 112–1291 and rows 248–1623 to exclude the toolbar and counter.
The two ink pages are deliberately distinct. These scores cannot establish
identity on arbitrary documents.

Three observations limit what a reader can infer.

- **Import sets a marker.** The unopened notebook already had the first
  page's UUID, revision `1:1` and index 0. Opening it initially left the
  saved table and metadata unchanged, including `lastOpened` equal to `"0"`.
- **A real visit survives overview.** The return to page 1, the grid and
  the reopened page had identical `LastOpen`, USB position, metadata and
  content bytes. The grid showed two thumbnails. A matching UUID and
  revision cannot establish that the full page is on screen.
- **Repeated frames can precede a later change.** After each button press,
  two identical early reads still included the page counter. It disappeared
  later, changing 854 pixels after Next and 809 after Previous. The later
  circle matched the first circle across the whole frame. Neither a repeated
  pair nor a match inside the crop proves physical display completion.

The final stock export preserved both assigned page IDs, order and ink.
The original PDF bytes and order were unchanged. Closing the PDF saved
tool preferences in its content sidecar. The trial did not activate a
native adapter, exercise landscape or qualify the older firmware target.
