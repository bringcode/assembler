#include "assembler.h"
#include <string.h>

uint32_t reg_number(const char *name) {
    static const char *const aliases[] = {
        "zero","ra","sp","gp","tp","t0","t1","t2","s0","s1","a0","a1","a2","a3","a4","a5",
        "a6","a7","s2","s3","s4","s5","s6","s7","s8","s9","s10","s11","t3","t4","t5","t6"
    };
    if (strcmp(name, "fp") == 0) return 8;
    if (name[0] == 'x' && name[1] >= '0' && name[1] <= '9') {
        unsigned n = (unsigned)(name[1] - '0');
        if (!name[2]) return n;
        if (n && name[2] >= '0' && name[2] <= '9' && !name[3]) {
            n = n * 10 + (unsigned)(name[2] - '0');
            if (n < 32) return n;
        }
    }
    for (unsigned i = 0; i < 32; ++i)
        if (strcmp(name, aliases[i]) == 0) return i;
    fail("unknown register '%s'", name);
}
