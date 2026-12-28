#include "ra_v1_view.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static unsigned long long ns(void)
{
    struct timespec t;
    assert(clock_gettime(CLOCK_MONOTONIC, &t) == 0);
    return (unsigned long long)t.tv_sec * 1000000000 + t.tv_nsec;
}

int main(int argc, char **argv)
{
    assert(argc == 6);
    int expected = atoi(argv[3]);
    unsigned long long start = ns();
    struct ra_v1_view view;
    bool ok = ra_v1_view_open(argv[1], argv[2], &view);
    if (expected == -2) assert(!ok);
    else {
        assert(ok && view.count == (unsigned)atoi(argv[4]));
        assert(view.known == (expected >= 0));
        if (expected >= 0) assert(view.unlocked == (unsigned)expected);
        if (!strcmp(argv[5], "badges")) {
            assert(view.items[0].badge && view.items[0].description);
            assert(strcmp(view.items[0].title, view.items[0].id));
        } else if (!strcmp(argv[5], "missing-badge")) {
            assert(!view.items[0].badge && view.items[0].description);
            assert(!strncmp(view.items[0].id, "first-light-", 12));
            assert(!strcmp(view.items[0].title, "First light"));
        } else if (!strcmp(argv[5], "fallback")) {
            assert(!view.items[0].badge && !view.items[0].description);
            assert(!strcmp(view.items[0].title, view.items[0].id));
        }
        unsigned points = 0, unlocked = 0;
        for (unsigned i = 0; i < view.count; ++i) {
            points += view.items[i].points;
            unlocked += view.items[i].unlocked;
        }
        printf("gallery unlocked=%u count=%u points=%u known=%d diagnostic=%d\n",
               unlocked, view.count, points, view.known, view.diagnostic);
        ra_v1_view_close(&view);
    }
    printf("view prepare %llu ns\n", ns() - start);
    printf("verified totals diagnostic=%d ordinary=%d\n",
           ra_v1_view_total(argv[1], true), ra_v1_view_total(argv[1], false));
    return 0;
}
