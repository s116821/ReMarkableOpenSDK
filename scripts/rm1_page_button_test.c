#define main rm1_page_button_main
#include "rm1_page_button.c"
#undef main
#include <assert.h>

static unsigned calls;
static unsigned short expected;
static int partial;

static ssize_t record_events(int fd, const void *data, size_t bytes) {
    assert(fd == 42);
    const struct input_event *events = data;
    ++calls;
    if (calls == 1) {
        assert(bytes == 4 * sizeof *events);
        assert(events[0].type == EV_KEY && events[0].code == expected &&
            events[0].value == 1);
        assert(events[1].type == EV_SYN && events[1].code == SYN_REPORT);
        assert(events[2].type == EV_KEY && events[2].code == expected &&
            events[2].value == 0);
        assert(events[3].type == EV_SYN && events[3].code == SYN_REPORT);
        return partial ? (ssize_t)sizeof *events : (ssize_t)bytes;
    }
    assert(calls == 2 && partial);
    assert(bytes == 2 * sizeof *events);
    assert(events[0].type == EV_KEY && events[0].code == expected && events[0].value == 0);
    assert(events[1].type == EV_SYN && events[1].code == SYN_REPORT);
    return (ssize_t)bytes;
}

int main(void) {
    assert(page_code("105") == KEY_LEFT && page_code("106") == KEY_RIGHT);
    assert(page_code("116") == 0 && page_code("106 ") == 0);
    for (int code = KEY_LEFT; code <= KEY_RIGHT; ++code) {
        expected = (unsigned short)code;
        calls = 0;
        partial = 0;
        assert(pulse(42, expected, record_events) == 0 && calls == 1);
        calls = 0;
        partial = 1;
        assert(pulse(42, expected, record_events) == UNCERTAIN && calls == 2);
    }
    return 0;
}
