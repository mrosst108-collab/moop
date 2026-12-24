#ifndef MOOP_ACTOR_H
#define MOOP_ACTOR_H

#include <stdbool.h>
#include <stddef.h>
#include "tapeloop.h"

/* Actors are moop's bridging construct between the layers.
 *
 * An actor's body IS a reversible core: it inherits reversibility and
 * homoiconicity constitutionally — from the substrate, not from other
 * actors. Actors are non-hereditary: message lookup is strictly local,
 * and a miss never delegates, because there is no parent to delegate to.
 * The `<-` operator has no meaning for actors.
 *
 * What an actor hosts is the irreversible, user-facing surface: named
 * messages. Sending is a user-layer act — replies are plain values,
 * consumed into the forgetful world. Handlers may act on the body only
 * through reversible operations (gates, steps) and observation; hosting
 * and un-hosting are themselves irreversible, user-layer acts. This
 * generalizes the MAYBE bridge: reversible effect inside, irreversible
 * observation outside. */

/* A handler is given the receiver's body and nothing else, so it cannot
 * reach the surface it is hosted on, or any lineage. */
typedef bool (*MoopHandler)(MoopCore *body);

typedef struct {
    const char *name;
    MoopHandler fn;
} MoopMessage;

/* The hosted surface, the same for actors and protos (proto.h). What
 * differs is only how a miss is treated: an actor stops, a proto asks
 * its parent. */
typedef struct {
    MoopMessage *messages; /* caller-owned */
    size_t hosted;
    size_t capacity;
} MoopSurface;

/* Host a message. Returns false if the table is full. */
bool moop_surface_host(MoopSurface *surface, const char *name, MoopHandler fn);

/* The handler hosted here under `name`, or NULL. */
MoopHandler moop_surface_find(const MoopSurface *surface, const char *name);

typedef struct {
    MoopCore core;       /* the body: reversible, homoiconic */
    MoopSurface surface;
} MoopActor;

void moop_actor_init(MoopActor *actor,
                     bool *cells_a, bool *marks_a, size_t len_a,
                     bool *cells_b, bool *marks_b, size_t len_b,
                     MoopMessage *table, size_t capacity);

/* Send a message. Strictly local lookup (non-hereditary): returns false
 * if the actor does not host `name`; otherwise calls the handler and
 * stores its reply in *reply. */
bool moop_actor_send(MoopActor *actor, const char *name, bool *reply);

#endif
