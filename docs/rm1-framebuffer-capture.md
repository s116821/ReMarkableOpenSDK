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
