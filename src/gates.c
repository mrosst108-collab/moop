#include "gates.h"

void moop_not(bool *a)
{
    *a = !*a;
}

bool moop_cnot(const bool *c, bool *target)
{
    if (c == target)
        return false;
    *target ^= *c;
    return true;
}

bool moop_ccnot(const bool *c1, const bool *c2, bool *target)
{
    if (c1 == target || c2 == target)
        return false;
    *target ^= (*c1 && *c2);
    return true;
}

void moop_swap(bool *a, bool *b)
{
    bool tmp = *a;
    *a = *b;
    *b = tmp;
}
