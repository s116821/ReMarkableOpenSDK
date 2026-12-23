#ifndef REMARKABLE_OPEN_SDK_RM1_MODEL_H
#define REMARKABLE_OPEN_SDK_RM1_MODEL_H

#include <fcntl.h>
#include <string.h>
#include <unistd.h>

static inline int rm1_model(void) {
    static const char expected[] = "reMarkable 1.0\n";
    char value[sizeof(expected)];
    int fd = open("/sys/devices/soc0/machine", O_RDONLY | O_CLOEXEC | O_NOFOLLOW);
    if (fd < 0) return 0;
    ssize_t n = read(fd, value, sizeof(value));
    close(fd);
    return n == (ssize_t)(sizeof(expected) - 1) &&
        memcmp(value, expected, sizeof(expected) - 1) == 0;
}

#endif
