#define main capture_program_main
#include "rm1_framebuffer_capture.c"
#undef main
#include <assert.h>

static struct frame_mode sample_mode(void) {
    return (struct frame_mode){
        .fixed = {
            .type = FB_TYPE_PACKED_PIXELS,
            .visual = FB_VISUAL_TRUECOLOR,
            .line_length = 2816,
            .smem_len = 2816 * 3840,
        },
        .variable = {
            .xres = VISIBLE_WIDTH,
            .yres = VISIBLE_HEIGHT,
            .xres_virtual = 1408,
            .yres_virtual = 3840,
            .bits_per_pixel = 16,
            .red = {11, 5, 0},
            .green = {5, 6, 0},
            .blue = {0, 5, 0},
        },
    };
}

static void check_layout(void) {
    const struct frame_mode original = sample_mode();
    assert(valid_mode(&original));

    struct frame_mode changed = original;
    changed.variable.xoffset = 4;
    changed.variable.yoffset = 1968;
    assert(valid_mode(&changed));
    assert(!same_mode(&changed, &original));
    changed.variable.xoffset++;
    assert(!valid_mode(&changed));
    changed = original;
    changed.variable.yoffset = UINT32_MAX;
    assert(!valid_mode(&changed));
    changed = original;
    changed.fixed.line_length = RGB565_ROW_BYTES;
    assert(!valid_mode(&changed));
    changed = original;
    changed.fixed.smem_len = 2816 * (VISIBLE_HEIGHT - 1) + RGB565_ROW_BYTES;
    assert(valid_mode(&changed));
    changed.fixed.smem_len--;
    assert(!valid_mode(&changed));

    changed = original;
    changed.variable.green.msb_right = 1;
    assert(!valid_mode(&changed));
    changed = original;
    changed.fixed.visual = FB_VISUAL_DIRECTCOLOR;
    assert(!valid_mode(&changed));
    changed = original;
    changed.variable.vmode = FB_VMODE_YWRAP;
    assert(!valid_mode(&changed));
    changed = original;
    changed.variable.rotate = FB_ROTATE_UD;
    assert(valid_mode(&changed));
    assert(!same_mode(&changed, &original));
    assert(same_mode(&original, &original));
}

static void check_visible_rows(void) {
    struct frame_mode mode = sample_mode();
    mode.variable.xoffset = 2;
    mode.variable.yoffset = 1;
    assert(valid_mode(&mode));

    FILE *file = tmpfile();
    assert(file);
    int fd = fileno(file);
    off_t first = mode.fixed.line_length + 4;
    off_t second = first + mode.fixed.line_length;
    off_t last = first + (VISIBLE_HEIGHT - 1) * mode.fixed.line_length;
    off_t end = last + RGB565_ROW_BYTES;
    assert(ftruncate(fd, end) == 0);

    const uint8_t red[] = {0x00, 0xf8};
    const uint8_t green[] = {0xe0, 0x07};
    const uint8_t blue[] = {0x1f, 0x00};
    const uint8_t white[] = {0xff, 0xff};
    assert(pwrite(fd, red, sizeof(red), first) == sizeof(red));
    assert(pwrite(fd, white, sizeof(white), first - 2) == sizeof(white));
    assert(pwrite(fd, blue, sizeof(blue), first + RGB565_ROW_BYTES) == sizeof(blue));
    assert(pwrite(fd, green, sizeof(green), second) == sizeof(green));
    assert(pwrite(fd, white, sizeof(white), end - 2) == sizeof(white));

    size_t pixel_bytes = (size_t)RGB_ROW_BYTES * VISIBLE_HEIGHT;
    uint8_t *rgb = malloc(pixel_bytes);
    assert(rgb);
    assert(read_visible_frame(fd, &mode, rgb));
    assert(memcmp(rgb, (uint8_t[]){255, 0, 0, 0, 0, 0}, 6) == 0);
    assert(memcmp(rgb + RGB_ROW_BYTES, (uint8_t[]){0, 255, 0}, 3) == 0);
    assert(memcmp(rgb + pixel_bytes - 3, (uint8_t[]){255, 255, 255}, 3) == 0);
    assert(ftruncate(fd, end - 1) == 0);
    assert(!read_visible_frame(fd, &mode, rgb));
    free(rgb);
    assert(fclose(file) == 0);
}

int main(void) {
    check_layout();
    check_visible_rows();
    return 0;
}
