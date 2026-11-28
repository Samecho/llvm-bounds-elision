#include <inttypes.h>
#include <signal.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

extern uint64_t scan(const uint32_t *data, uint64_t len, bool tight);
extern uint64_t barely_short(const uint32_t *data, uint64_t len);

static uint32_t random_word(void) {
    static uint32_t state = 89013;
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    return state;
}

static int check(uint32_t *data) {
    unsigned traps = 0;
    for (unsigned row = 0; row < 400; ++row) {
        uint64_t sum = 0;
        for (unsigned i = 0; i < 16384; ++i) {
            data[i] = random_word();
        }
        for (unsigned i = 1; i < 8192; i += 2) {
            sum += data[i];
        }
        bool tight = row % 2 == 0;
        uint64_t guard = tight ? 8192 : 16384;
        uint64_t len = guard - 4 + random_word() % 9;
        if (scan(data, len, tight) != (len >= guard ? sum : UINT64_MAX)) {
            fprintf(stderr, "unexpected result at length %" PRIu64 "\n", len);
            return 1;
        }
        len = 8189 + random_word() % 6;
        if (len != 8191) {
            if (barely_short(data, len) != (len < 8191 ? UINT64_MAX : sum))
                return 1;
            continue;
        }
        pid_t child = fork();
        if (child == -1)
            return 1;
        if (child == 0) {
            barely_short(data, len);
            _exit(0);
        }
        int status;
        if (waitpid(child, &status, 0) != child || !WIFSIGNALED(status) || WTERMSIG(status) != SIGILL)
            return 1;
        traps++;
    }
    printf("%u\n", traps);
    return traps == 0;
}

static uint64_t nanoseconds(void) {
    struct timespec t;
    if (clock_gettime(CLOCK_MONOTONIC, &t) != 0)
        abort();
    return (uint64_t)t.tv_sec * UINT64_C(1000000000) + t.tv_nsec;
}

static void measure(uint32_t *data) {
    for (unsigned i = 0; i < 16384; ++i)
        data[i] = random_word();
    uint64_t sum = 0;
    for (unsigned i = 0; i < 1000; ++i)
        sum += scan(data, 16384, false);
    uint64_t start = nanoseconds();
    for (unsigned i = 0; i < 120000; ++i)
        sum += scan(data, 16384, false);
    double ns = (nanoseconds() - start) / 120000.0;
    printf("%.3f %" PRIu64 "\n", ns, sum);
}

int main(int argc, char **argv) {
    static uint32_t data[16384];
    if (argc != 2)
        return 2;
    if (!strcmp(argv[1], "check"))
        return check(data);
    if (!strcmp(argv[1], "bench")) {
        measure(data);
        return 0;
    }
    return 2;
}
