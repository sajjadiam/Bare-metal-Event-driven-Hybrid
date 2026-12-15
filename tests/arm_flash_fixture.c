/* Link-only ARM fixture: not a bootable image. */
#include "bevh.h"
/* Freestanding link fixture only: GCC may lower aggregate initialization
 * to memset even under -ffreestanding. Volatile prevents loop recognition. */
void *memset(void *dst, int value, size_t count) {
    volatile unsigned char *p = dst;
    while (count != 0u) {
        *p++ = (unsigned char)value;
        count--;
    }
    return dst;
}
static bevh_t ctx;
static bevh_event_t events[32];
static bevh_handler_entry_t handlers[16];
static bevh_timer_t timers[16];
static volatile uint32_t sink;
static bevh_critical_state_t enter(void *user) {
    uint32_t old;
    (void)user;
    __asm__ volatile ("mrs %0, primask\n cpsid i" : "=r"(old) :: "memory");
    return old;
}
static void leave(bevh_critical_state_t old, void *user) {
    (void)user;
    __asm__ volatile ("msr primask, %0" :: "r"(old) : "memory");
}
static void handler(const bevh_event_t *e, void *user) {
    (void)user;
    sink += e->param;
}
void fixture_entry(void) {
    const bevh_config_runtime_t cfg={.event_buffer=events,.handler_buffer=handlers,
        .timer_buffer=timers,.critical={enter,leave,NULL},.event_capacity=32u,
        .handler_capacity=16u,.timer_capacity=16u};
    const bevh_event_t e={.id=BEVH_EVENT_USER_BASE,.param=1u};
    const bevh_timer_config_t timer={.delay_ticks=10u,.timer_id=1u,
        .event_id=BEVH_EVENT_USER_BASE,.periodic=true};
    if(bevh_init(&ctx,&cfg)!=BEVH_OK) return;
    sink += (uint32_t)bevh_subscribe(&ctx,e.id,handler,NULL);
    sink += (uint32_t)bevh_start_timer(&ctx,&timer);
    sink += (uint32_t)bevh_post(&ctx,&e);
    sink += (uint32_t)bevh_post_isr(&ctx,&e);
    bevh_tick(&ctx,1u);
    sink += (uint32_t)bevh_run_once(&ctx);
    sink += (uint32_t)bevh_run(&ctx,NULL);
}
