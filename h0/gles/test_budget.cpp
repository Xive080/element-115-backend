#include "gl_budget.h"
#include <assert.h>
int main() {
    g9b::Budget b; b.abortOnLimit = false;
    assert(b.Add(1, 10u << 20, "vb ok") == 0);
    assert(b.Add(1, 65u << 20, "vb enorme") == 1);          // rechazado: no suma
    assert(b.total == (10u << 20));
    for (int i = 0; i < 8; ++i) assert(b.Add(0, 60u << 20, "tex") == 0 || b.total > b.limit);
    assert(b.Add(2, 60u << 20, "rt") == 0); assert(b.Add(2, 60u << 20, "rt2") == 2);                 // supera 600 MB
    b.Report("fin"); puts("OK"); return 0;
}
