/* Lifecycle and execution-contract regression, portable C11. */
#include "bevh.h"
#include <assert.h>
#include <stdio.h>

typedef struct {
    uint32_t mask;
    uint32_t entries;
    uint32_t exits;
} irq_t;
static bevh_critical_state_t enter(void *user) {
    irq_t *irq = user;
    uint32_t previous = irq->mask;
    irq->mask = 1u;
    irq->entries++;
    return previous;
}
static void leave(bevh_critical_state_t previous, void *user) {
    irq_t *irq = user;
    assert(irq->mask == 1u);
    assert(previous <= 1u);
    irq->mask = previous;
    irq->exits++;
}
static bevh_event_t event(bevh_param_t value) {
    return (bevh_event_t){.id=BEVH_EVENT_USER_BASE, .param=value};
}
static void queue_test(void) {
    bevh_event_queue_t q;
    bevh_event_t slots[4], out, e = event(0u);
    irq_t irq = {0};
    bevh_critical_t critical = {enter, leave, &irq};
    assert(bevh_event_queue_init(&q, slots, 0u, &critical) == BEVH_ERR_INVALID_ARG);
    assert(bevh_event_queue_init(&q, slots, 3u, &critical) == BEVH_ERR_INVALID_ARG);
#if BEVH_ENABLE_CRITICAL
    bevh_critical_t incomplete = {enter, NULL, &irq};
    assert(bevh_event_queue_init(&q, slots, 4u, &incomplete) == BEVH_ERR_INVALID_CONFIG);
#if BEVH_ALLOW_NULL_CRITICAL
    assert(bevh_event_queue_init(&q, slots, 4u, NULL) == BEVH_OK);
    assert(bevh_event_push(&q, &e) == BEVH_OK);
    assert(bevh_event_pop(&q, &out) == BEVH_OK);
#else
    assert(bevh_event_queue_init(&q, slots, 4u, NULL) == BEVH_ERR_NULL);
#endif
#endif
    assert(bevh_event_queue_init(&q, slots, 4u, &critical) == BEVH_OK);
    for (uint32_t i=0u; i<128u; i++) {
        e = event(i);
        irq.mask = i & 1u;
        assert(bevh_event_push_isr(&q, &e) == BEVH_OK);
        assert(irq.mask == (i & 1u));
        e.param = UINT32_MAX;
        assert(bevh_event_pop(&q, &out) == BEVH_OK);
        assert(out.param == i);
        assert(irq.mask == (i & 1u));
    }
    assert(bevh_event_queue_init(&q, slots, 1u, &critical) == BEVH_OK);
    irq.mask = 1u;
    assert(bevh_event_push(&q, &e) == BEVH_OK);
    assert(bevh_event_push_isr(&q, &e) == BEVH_ERR_FULL);
    assert(bevh_event_queue_is_full(&q));
    assert(bevh_event_queue_overflow_count(&q) == 1u);
    assert(bevh_event_pop(&q, &out) == BEVH_OK);
    assert(bevh_event_pop(&q, &out) == BEVH_ERR_EMPTY);
    bevh_event_queue_clear(&q);
    assert(irq.mask == 1u);
    assert(irq.entries == irq.exits);
#if BEVH_ENABLE_CRITICAL
    assert(irq.entries > 0u);
#else
    assert(irq.entries == 0u);
#endif
    static bevh_event_t large[32768];
    assert(bevh_event_queue_init(&q, large, 32768u, &critical) == BEVH_OK);
    for (uint32_t i=0u;i<32768u;i++) {
        e.param=i;
        assert(bevh_event_push(&q,&e)==BEVH_OK);
    }
    assert(bevh_event_queue_is_full(&q));
    for (uint32_t i=0u;i<32768u;i++) {
        assert(bevh_event_pop(&q,&out)==BEVH_OK);
        assert(out.param==i);
    }
    assert(bevh_event_queue_is_empty(&q));
}
static void handler(const bevh_event_t *e, void *user) {
    uint32_t *calls = user;
    assert(e->id == BEVH_EVENT_USER_BASE);
    (*calls)++;
}
#if BEVH_RUN_MAX_EVENTS_PER_CALL > 0u
static void repost(const bevh_event_t *e, void *user) {
    assert(bevh_post(user, e) == BEVH_OK);
}
#endif
static void core_test(void) {
    bevh_t a, b;
    bevh_event_t ea[4], eb[4], e=event(7u), out;
    bevh_handler_entry_t ha[2], hb[2];
    bevh_timer_t ta[2], tb[2];
    irq_t ia={0}, ib={0};
    bevh_config_runtime_t ca={.event_buffer=ea,.handler_buffer=ha,.timer_buffer=ta,
        .critical={enter,leave,&ia},.event_capacity=4u,.handler_capacity=2u,.timer_capacity=2u};
    bevh_config_runtime_t cb={.event_buffer=eb,.handler_buffer=hb,.timer_buffer=tb,
        .critical={enter,leave,&ib},.event_capacity=4u,.handler_capacity=2u,.timer_capacity=2u};
    uint32_t calls=0u;
    assert(bevh_init(&a,&ca)==BEVH_OK);
    assert(bevh_init(&b,&cb)==BEVH_OK);
    assert(bevh_post(NULL,&e)==BEVH_ERR_NULL);
    assert(bevh_post(&a,NULL)==BEVH_ERR_NULL);
    assert(bevh_subscribe(&a,e.id,handler,&calls)==BEVH_OK);
    assert(bevh_subscribe(&a,e.id,handler,&calls)==BEVH_ERR_BUSY);
    const bevh_handler_entry_t bad[]={
        {.handler=handler,.user=&calls,.event_id=e.id,.used=true},
        {.handler=handler,.user=&calls,.event_id=e.id,.used=true}
    };
    assert(bevh_subscribe_table(&a,bad,2u)==BEVH_ERR_BUSY);
    assert(bevh_dispatcher_count(&a.dispatcher)==1u);
    assert(bevh_post_isr(&a,&e)==BEVH_OK);
    assert(bevh_run_once(&b)==BEVH_ERR_EMPTY);
    assert(bevh_run_once(&a)==BEVH_OK && calls==1u);
    assert(bevh_post(&b,&e)==BEVH_OK);
#if BEVH_DISPATCH_MISSING_HANDLER_IS_ERROR
    assert(bevh_run_once(&b)==BEVH_ERR_NOT_FOUND);
#else
    assert(bevh_run_once(&b)==BEVH_OK);
#endif
    assert(bevh_unsubscribe(&a,e.id,handler,&calls)==BEVH_OK);
#if BEVH_RUN_MAX_EVENTS_PER_CALL > 0u
    assert(bevh_subscribe(&a,e.id,repost,&a)==BEVH_OK);
    assert(bevh_post(&a,&e)==BEVH_OK);
    bevh_count_t processed=0u;
    assert(bevh_run(&a,&processed)==BEVH_OK);
    assert(processed==BEVH_RUN_MAX_EVENTS_PER_CALL);
    assert(bevh_event_queue_count(&a.queue)==1u);
#endif
    assert(bevh_init(&a,&ca)==BEVH_OK);
    assert(bevh_event_queue_is_empty(&a.queue));
    assert(bevh_dispatcher_count(&a.dispatcher)==0u);
    bevh_timer_config_t timer={.delay_ticks=1u,.timer_id=1u,.event_id=e.id,.periodic=true};
    assert(bevh_start_timer(&a,&timer)==BEVH_OK);
    bevh_tick(&a,UINT32_MAX);
#if BEVH_TIMER_ENABLE_CATCHUP
    const uint32_t posts = BEVH_TIMER_MAX_CATCHUP_EVENTS < 4u ? BEVH_TIMER_MAX_CATCHUP_EVENTS : 4u;
#else
    const uint32_t posts = 1u;
#endif
    assert(bevh_event_queue_count(&a.queue)==posts);
    assert(ta[0].missed_count==UINT32_MAX-posts);
    assert(bevh_timer_remaining(&a.timer_mgr,1u)==1u);
    bevh_event_queue_clear(&a.queue);
    assert(bevh_stop_timer(&a,1u)==BEVH_OK);
    assert(!bevh_timer_is_active(&a.timer_mgr,1u));
    assert(bevh_restart_timer(&a,1u)==BEVH_OK);
    assert(bevh_timer_is_active(&a.timer_mgr,1u));
    for (uint32_t i=0u;i<4u;i++) assert(bevh_post(&a,&e)==BEVH_OK);
    bevh_tick(&a,1u);
    assert(ta[0].missed_count==1u);
    assert(bevh_event_queue_overflow_count(&a.queue)==1u);
    assert(bevh_event_pop(&a.queue,&out)==BEVH_OK);
    assert(bevh_init(&a,&ca)==BEVH_OK);
    assert(!bevh_timer_is_active(&a.timer_mgr,1u));
    timer.delay_ticks=0u;
    assert(bevh_start_timer(&a,&timer)==BEVH_ERR_INVALID_ARG);
    timer.periodic=false;
#if BEVH_TIMER_ALLOW_ZERO_DELAY
    assert(bevh_start_timer(&a,&timer)==BEVH_OK);
    bevh_tick(&a,1u);
    assert(bevh_event_pop(&a.queue,&out)==BEVH_OK);
#else
    assert(bevh_start_timer(&a,&timer)==BEVH_ERR_INVALID_ARG);
#endif
}
int main(void) {
    queue_test();
    core_test();
    puts("PASS lifecycle regression");
    return 0;
}
