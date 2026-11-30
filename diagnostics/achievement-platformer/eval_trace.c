/* Test adapter for the pinned rcheevos runtime, linked on the host only. */
#include "rc_runtime.h"
#include <assert.h>
#include <stdint.h>

static rc_runtime_t runtime;
static unsigned emitted;

static uint32_t peek(uint32_t address, uint32_t bytes, void *memory)
{
    const uint8_t *ram = memory;
    assert(address < 2048 && bytes <= 4 && bytes <= 2048 - address);
    uint32_t value = 0;
    for (uint32_t i = 0; i < bytes; ++i) value |= (uint32_t)ram[address + i] << (8 * i);
    return value;
}

static void event(const rc_runtime_event_t *ev)
{
    if (ev->type == RC_RUNTIME_EVENT_ACHIEVEMENT_TRIGGERED) {
        assert(ev->id >= 1 && ev->id <= 6);
        emitted |= 1u << (ev->id - 1);
    }
}

void evaluator_init(void) { emitted = 0; rc_runtime_init(&runtime); }
int evaluator_add(unsigned id, const char *condition)
{ return rc_runtime_activate_achievement(&runtime, id, condition, 0, 0); }
unsigned evaluator_tick(const uint8_t *memory)
{
    rc_runtime_do_frame(&runtime, event, peek, (void *)memory, 0);
    return emitted;
}
void evaluator_close(void) { rc_runtime_destroy(&runtime); }
