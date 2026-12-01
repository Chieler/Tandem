#include <json-c/json.h>
#include <stdio.h>
#include <sys/resource.h>

int main(void) {
    struct rusage before, after;
    if (getrusage(RUSAGE_SELF, &before) != 0) {
        perror("getrusage");
        return 1;
    }

    for (int i = 0; i < 100000; i++) {
        struct json_object *container = json_tokener_parse("{\"items\":[1]}");
        if (!container || json_object_put(container) != 1) {
            fputs("could not parse and release a JSON container\n", stderr);
            return 1;
        }
    }

    if (getrusage(RUSAGE_SELF, &after) != 0) {
        perror("getrusage");
        return 1;
    }
    long growth_kib = after.ru_maxrss - before.ru_maxrss;
#ifdef __APPLE__
    growth_kib /= 1024;
#endif
    printf("json-c non-empty container release: peak RSS grew %ld KiB\n", growth_kib);
    return growth_kib > 32 * 1024;
}
