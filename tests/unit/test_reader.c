#include "itch/source.h"
#include "itch/framer.h"

#include <errno.h>
#include <inttypes.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define FIXTURE_BYTES 5996291u
#define FIXTURE_MSGS  200000u

static int failures;

static void check_num(const char *what, uint64_t got, uint64_t want)
{
    if (got != want) {
        printf("FAIL %s: got %" PRIu64 ", want %" PRIu64 "\n", what, got, want);
        failures++;
    }
}

static void check_true(const char *what, bool cond)
{
    if (!cond) {
        printf("FAIL %s\n", what);
        failures++;
    }
}

/* Creates a temporary file holding n bytes of data */
static void make_file(char *path, const void *data, size_t n)
{
    int fd = mkstemp(path);
    if (fd < 0) {
        perror("mkstemp");
        exit(2);
    }
    if (n > 0 && write(fd, data, n) != (ssize_t)n) {
        perror("write");
        exit(2);
    }
    close(fd);
}

static void test_open_errors(void)
{
    struct itch_reader r;

    errno = 0;
    check_num("cap 0 returns -1", (uint64_t)(itch_reader_open(&r, "/dev/null", 0) == -1), 1);
    check_num("cap 0 errno", (uint64_t)errno, EINVAL);

    errno = 0;
    check_num("missing returns -1", (uint64_t)(itch_reader_open(&r, "/no/such/file", 4) == -1), 1);
    check_num("missing errno", (uint64_t)errno, ENOENT);
}

static void test_empty(void)
{
    char path[] = "/tmp/itch_reader_XXXXXX";
    struct itch_reader r;

    make_file(path, "", 0);
    check_num("empty open", (uint64_t)itch_reader_open(&r, path, 4), 0);
    check_num("empty refill", itch_reader_refill(&r, 0), ITCH_REFILL_EOF);
    check_num("empty len", r.len, 0);
    itch_reader_close(&r);
    itch_reader_close(&r); /* tests free(NULL). Must be safe twice */
    unlink(path);
}

static void test_mechanics(void)
{
    char path[] = "/tmp/itch_reader_XXXXXX";
    struct itch_reader r;

    make_file(path, "0123456789", 10);
    check_num("open", (uint64_t)itch_reader_open(&r, path, 4), 0);

    check_num("1 status", itch_reader_refill(&r, 0), ITCH_REFILL_OK);
    check_true("1 bytes", r.len == 4 && memcmp(r.buf, "0123", 4) == 0);
    check_num("1 base", r.base, 0);

    check_num("2 status", itch_reader_refill(&r, 3), ITCH_REFILL_OK); /* keep "3" */
    check_true("2 bytes", r.len == 4 && memcmp(r.buf, "3456", 4) == 0);
    check_num("2 base", r.base, 3);

    check_num("3 status", itch_reader_refill(&r, 4), ITCH_REFILL_OK); /* short read */
    check_true("3 bytes", r.len == 3 && memcmp(r.buf, "789", 3) == 0);
    check_num("3 base", r.base, 7);

    check_num("4 status", itch_reader_refill(&r, 1), ITCH_REFILL_EOF); /* tail "89" left */
    check_true("4 bytes", r.len == 2 && memcmp(r.buf, "89", 2) == 0);
    check_num("4 base", r.base, 8);

    check_num("5 status", itch_reader_refill(&r, 2), ITCH_REFILL_EOF); /* all consumed */
    check_num("5 len", r.len, 0);
    check_num("5 base", r.base, 10);

    itch_reader_close(&r);
    unlink(path);
}

static void test_too_big(void)
{
    char path[] = "/tmp/itch_reader_XXXXXX";
    struct itch_reader r;

    make_file(path, "0123456789", 10);
    itch_reader_open(&r, path, 4);
    itch_reader_refill(&r, 0); /* "0123" */
    check_num("full, nothing consumed", itch_reader_refill(&r, 0), ITCH_REFILL_TOO_BIG);
    check_num("too big len", r.len, 4);
    check_num("too big base", r.base, 0);
    itch_reader_close(&r);
    unlink(path);
}

struct run {
    uint64_t msgs;
    uint64_t stop_offset; /* base + pos where framing stopped */
    size_t tail; /* unframed bytes at the stop */
    enum itch_refill_status last; /* refill result that ended the run */
};

/* Frames a whole file through a reader with buffer size cap. */
static int frame_all(const char *path, size_t cap, struct run *out)
{
    struct itch_reader r;
    if (itch_reader_open(&r, path, cap) != 0)
        return -1;

    *out = (struct run){ 0 };
    enum itch_refill_status rs = itch_reader_refill(&r, 0);

    while (rs == ITCH_REFILL_OK || rs == ITCH_REFILL_EOF) {
        struct itch_framer f;
        itch_framer_init(&f, r.buf, r.len, r.base);

        enum itch_frame_status s;
        do {
            const uint8_t *msg = NULL;
            uint16_t len = 0;
            s = itch_frame_next(&f, &msg, &len);
            if (s == ITCH_FRAME_MSG)
                out->msgs++;
        } while (s == ITCH_FRAME_MSG || s == ITCH_FRAME_UNKNOWN_TYPE || s == ITCH_FRAME_BAD_LEN);

        out->stop_offset = f.base + f.pos;
        out->tail = f.len - f.pos;
        if (s == ITCH_FRAME_ZERO_LEN || rs == ITCH_REFILL_EOF)
            break;
        rs = itch_reader_refill(&r, f.pos);
    }

    out->last = rs;
    itch_reader_close(&r);
    return 0;
}

static void test_fixture(const char *path)
{
    static const size_t good[] = { 46, 47, 52, 64, 97, 4096, (size_t)1 << 20 };
    char what[64];
    struct run run;

    for (size_t i = 0; i < sizeof good / sizeof good[0]; i++) {
        size_t cap = good[i];
        if (frame_all(path, cap, &run) != 0) {
            perror(path);
            failures++;
            return;
        }
        snprintf(what, sizeof what, "cap %zu msgs", cap);
        check_num(what, run.msgs, FIXTURE_MSGS);
        snprintf(what, sizeof what, "cap %zu ends at EOF", cap);
        check_num(what, run.last, ITCH_REFILL_EOF);
        snprintf(what, sizeof what, "cap %zu no tail", cap);
        check_num(what, run.tail, 0);
        snprintf(what, sizeof what, "cap %zu stop offset", cap);
        check_num(what, run.stop_offset, FIXTURE_BYTES);
    }

    frame_all(path, 13, &run); /* S needs 14 bytes */
    check_num("cap 13 too big", run.last, ITCH_REFILL_TOO_BIG);
    check_num("cap 13 offset", run.stop_offset, 0);
    check_num("cap 13 msgs", run.msgs, 0);

    frame_all(path, 40, &run); /* first R needs 41 bytes */
    check_num("cap 40 too big", run.last, ITCH_REFILL_TOO_BIG);
    check_num("cap 40 offset", run.stop_offset, 14);
    check_num("cap 40 msgs", run.msgs, 1);
}

int main(int argc, char **argv)
{
    if (argc != 2) {
        fprintf(stderr, "usage: %s <fixture>\n", argv[0]);
        return 2;
    }

    test_open_errors();
    test_empty();
    test_mechanics();
    test_too_big();
    test_fixture(argv[1]);

    if (failures == 0)
        printf("all reader tests passed\n");
    return failures != 0;
}
