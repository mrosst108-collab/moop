#include <string.h>
#include "actor.h"

bool moop_surface_host(MoopSurface *surface, const char *name, MoopHandler fn)
{
    if (surface->hosted == surface->capacity)
        return false;
    surface->messages[surface->hosted++] =
        (MoopMessage){ .name = name, .fn = fn };
    return true;
}

MoopHandler moop_surface_find(const MoopSurface *surface, const char *name)
{
    for (size_t i = 0; i < surface->hosted; i++)
        if (strcmp(surface->messages[i].name, name) == 0)
            return surface->messages[i].fn;
    return NULL;
}

void moop_actor_init(MoopActor *actor,
                     bool *cells_a, bool *marks_a, size_t len_a,
                     bool *cells_b, bool *marks_b, size_t len_b,
                     MoopMessage *table, size_t capacity)
{
    moop_core_init(&actor->core, cells_a, marks_a, len_a,
                   cells_b, marks_b, len_b);
    actor->surface = (MoopSurface){ .messages = table, .capacity = capacity };
}

bool moop_actor_send(MoopActor *actor, const char *name, bool *reply)
{
    /* Local lookup only: a miss is a miss. No parent chain exists. */
    MoopHandler fn = moop_surface_find(&actor->surface, name);
    if (fn == NULL)
        return false;
    *reply = fn(&actor->core);
    return true;
}
