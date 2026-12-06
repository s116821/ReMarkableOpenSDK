/* One supervised page-button pulse for the reviewed RM1 PDF trial. */
#define _GNU_SOURCE
#include <fcntl.h>
#include <linux/input.h>
#include <linux/major.h>
#include <stdio.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <sys/sysmacros.h>
#include <unistd.h>

#include "rm1_model.h"

enum { REFUSED = 2, UNCERTAIN = 3, KEY_BYTES = KEY_MAX / 8 + 1 };

_Static_assert(KEY_LEFT == 105 && KEY_RIGHT == 106, "SDK Linux page key codes");

static int page_code(const char *choice) {
    if (strcmp(choice, "105") == 0) return KEY_LEFT;
    if (strcmp(choice, "106") == 0) return KEY_RIGHT;
    return 0;
}

static int bit_set(const unsigned char bits[KEY_BYTES], unsigned bit) {
    return (bits[bit / 8] >> (bit % 8)) & 1;
}

static int idle(int fd) {
    unsigned char state[KEY_BYTES] = {0};
    static const unsigned char clear[KEY_BYTES];
    return ioctl(fd, EVIOCGKEY(sizeof state), state) >= 0 &&
        memcmp(state, clear, sizeof state) == 0;
}

static int admitted(int fd) {
    char name[64] = {0};
    unsigned char keys[KEY_BYTES] = {0};
    struct stat info;
    return fstat(fd, &info) == 0 && S_ISCHR(info.st_mode) &&
        major(info.st_rdev) == INPUT_MAJOR && minor(info.st_rdev) == 65 &&
        ioctl(fd, EVIOCGNAME(sizeof name), name) > 0 &&
        strncmp(name, "gpio-keys", sizeof name) == 0 &&
        ioctl(fd, EVIOCGBIT(EV_KEY, sizeof keys), keys) > 0 &&
        bit_set(keys, KEY_LEFT) && bit_set(keys, KEY_RIGHT) && idle(fd);
}

static int pulse(
    int fd,
    unsigned short code,
    ssize_t (*send_events)(int, const void *, size_t)
) {
    const struct input_event events[] = {
        {.type = EV_KEY, .code = code, .value = 1},
        {.type = EV_SYN, .code = SYN_REPORT},
        {.type = EV_KEY, .code = code},
        {.type = EV_SYN, .code = SYN_REPORT},
    };
    if (send_events(fd, events, sizeof events) == (ssize_t)sizeof events) return 0;

    /* A partial kernel write may have delivered the press. Release once and
       report uncertainty without making another press. */
    (void)send_events(fd, &events[2], sizeof events / 2);
    return UNCERTAIN;
}

int main(int argc, char **argv) {
    int code = argc == 2 ? page_code(argv[1]) : 0;
    if (code == 0 || !rm1_model()) {
        fputs("RM1 page-button input refused before dispatch\n", stderr);
        return REFUSED;
    }

    int fd = open("/dev/input/event1", O_WRONLY | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK);
    if (fd < 0 || !admitted(fd) || !rm1_model()) {
        if (fd >= 0) close(fd);
        fputs("RM1 GPIO page buttons unavailable or in use\n", stderr);
        return REFUSED;
    }

    int result = pulse(fd, (unsigned short)code, write);
    if (!idle(fd)) result = UNCERTAIN;
    close(fd);
    if (result == 0) {
        puts("button-submitted");
    } else {
        fputs("RM1 page-button delivery uncertain\n", stderr);
    }
    return result;
}
