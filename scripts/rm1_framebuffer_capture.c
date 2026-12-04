/* Supervised development capture via the standard Linux framebuffer API. */
#define _GNU_SOURCE
#define _FILE_OFFSET_BITS 64
#include <errno.h>
#include <fcntl.h>
#include <linux/fb.h>
#include <linux/major.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <sys/sysmacros.h>
#include <unistd.h>

#include "rm1_model.h"

enum {
    VISIBLE_WIDTH = 1404,
    VISIBLE_HEIGHT = 1872,
    RGB565_ROW_BYTES = VISIBLE_WIDTH * 2,
    RGB_ROW_BYTES = VISIBLE_WIDTH * 3,
};

struct frame_mode {
    struct fb_fix_screeninfo fixed;
    struct fb_var_screeninfo variable;
};

static int bitfield_is(struct fb_bitfield field, unsigned offset, unsigned length) {
    return field.offset == offset && field.length == length && field.msb_right == 0;
}

static int valid_mode(const struct frame_mode *mode) {
    const struct fb_fix_screeninfo *fixed = &mode->fixed;
    const struct fb_var_screeninfo *var = &mode->variable;
    if (fixed->type != FB_TYPE_PACKED_PIXELS || fixed->visual != FB_VISUAL_TRUECOLOR ||
        var->xres != VISIBLE_WIDTH || var->yres != VISIBLE_HEIGHT ||
        var->bits_per_pixel != 16 || var->grayscale || var->nonstd ||
        (var->vmode & FB_VMODE_YWRAP) ||
        !bitfield_is(var->red, 11, 5) || !bitfield_is(var->green, 5, 6) ||
        !bitfield_is(var->blue, 0, 5) || var->transp.length != 0) {
        return 0;
    }

    const uint64_t right = (uint64_t)var->xoffset + VISIBLE_WIDTH;
    const uint64_t bottom = (uint64_t)var->yoffset + VISIBLE_HEIGHT;
    if (right > var->xres_virtual || bottom > var->yres_virtual ||
        (uint64_t)var->xres_virtual * 2 > fixed->line_length) {
        return 0;
    }

    /* One past the last byte actually read, bounded by the mapped storage. */
    return (bottom - 1) * fixed->line_length + right * 2 <= fixed->smem_len;
}

static int read_mode(int fd, struct frame_mode *mode) {
    memset(mode, 0, sizeof(*mode));
    return ioctl(fd, FBIOGET_FSCREENINFO, &mode->fixed) == 0 &&
        ioctl(fd, FBIOGET_VSCREENINFO, &mode->variable) == 0 && valid_mode(mode);
}

static int same_mode(const struct frame_mode *before, const struct frame_mode *after) {
    return before->fixed.smem_start == after->fixed.smem_start &&
        before->fixed.smem_len == after->fixed.smem_len &&
        before->fixed.line_length == after->fixed.line_length &&
        before->variable.xres_virtual == after->variable.xres_virtual &&
        before->variable.yres_virtual == after->variable.yres_virtual &&
        before->variable.xoffset == after->variable.xoffset &&
        before->variable.yoffset == after->variable.yoffset &&
        before->variable.rotate == after->variable.rotate &&
        before->variable.vmode == after->variable.vmode;
}

static int read_row(int fd, off_t offset, uint8_t row[RGB565_ROW_BYTES]) {
    size_t done = 0;
    while (done < RGB565_ROW_BYTES) {
        ssize_t count = pread(fd, row + done, RGB565_ROW_BYTES - done, offset + (off_t)done);
        if (count < 0 && errno == EINTR) continue;
        if (count <= 0) return 0;
        done += (size_t)count;
    }
    return 1;
}

static void decode_row(const uint8_t source[RGB565_ROW_BYTES], uint8_t rgb[RGB_ROW_BYTES]) {
    for (size_t x = 0; x < VISIBLE_WIDTH; x++) {
        unsigned value = source[2 * x] | ((unsigned)source[2 * x + 1] << 8);
        unsigned red = value >> 11;
        unsigned green = (value >> 5) & 63;
        unsigned blue = value & 31;
        rgb[3 * x] = (uint8_t)((red << 3) | (red >> 2));
        rgb[3 * x + 1] = (uint8_t)((green << 2) | (green >> 4));
        rgb[3 * x + 2] = (uint8_t)((blue << 3) | (blue >> 2));
    }
}

static int read_visible_frame(int fd, const struct frame_mode *mode, uint8_t *rgb) {
    uint8_t row[RGB565_ROW_BYTES];
    /* valid_mode has bounded the last row against the kernel's 32-bit smem_len. */
    off_t offset = (off_t)mode->variable.yoffset * mode->fixed.line_length +
        (off_t)mode->variable.xoffset * 2;
    for (size_t y = 0; y < VISIBLE_HEIGHT; y++, offset += mode->fixed.line_length) {
        if (!read_row(fd, offset, row)) return 0;
        decode_row(row, rgb + y * RGB_ROW_BYTES);
    }
    return 1;
}

static int capture(uint8_t *rgb) {
    int fd = open("/dev/fb0", O_RDONLY | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK);
    if (fd < 0) return 0;

    struct stat info;
    struct frame_mode before, after;
    int valid = fstat(fd, &info) == 0 && S_ISCHR(info.st_mode) &&
        major(info.st_rdev) == FB_MAJOR && minor(info.st_rdev) == 0 &&
        read_mode(fd, &before) && read_visible_frame(fd, &before, rgb) &&
        read_mode(fd, &after) && same_mode(&before, &after);
    close(fd);
    return valid && rm1_model();
}

int main(int argc, char **argv) {
    (void)argv;
    alarm(5);
    if (argc != 1 || !rm1_model()) {
        fputs("Expected the reMarkable 1 hardware model\n", stderr);
        return 1;
    }

    const size_t pixel_bytes = (size_t)RGB_ROW_BYTES * VISIBLE_HEIGHT;
    uint8_t *rgb = malloc(pixel_bytes);
    if (rgb == NULL || !capture(rgb)) {
        fputs("RM1 framebuffer unavailable, changed or unsupported\n", stderr);
        free(rgb);
        return 1;
    }

    int written = printf("P6\n%d %d\n255\n", VISIBLE_WIDTH, VISIBLE_HEIGHT) > 0 &&
        fwrite(rgb, 1, pixel_bytes, stdout) == pixel_bytes && fflush(stdout) == 0;
    free(rgb);
    return written ? 0 : 1;
}
