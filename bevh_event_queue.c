#include "bevh_event_queue.h"

#include <stdint.h>

/* Callback pairing is validated once by init; immutable while in use. */
static bevh_critical_state_t bevh_event_queue_lock(bevh_event_queue_t *q) {
#if BEVH_ENABLE_CRITICAL
#if BEVH_ALLOW_NULL_CRITICAL
    if(q->critical.enter == NULL) {
        return 0u;
    }
#endif
    return bevh_critical_enter(&q->critical);
#else
    BEVH_UNUSED(q);
    return 0u;
#endif
}
static void bevh_event_queue_unlock(bevh_event_queue_t *q, bevh_critical_state_t state) {
#if BEVH_ENABLE_CRITICAL
#if BEVH_ALLOW_NULL_CRITICAL
    if(q->critical.exit == NULL) {
        return;
    }
#endif
    bevh_critical_exit(&q->critical, state);
#else
    BEVH_UNUSED(q);
    BEVH_UNUSED(state);
#endif
}
static void bevh_event_queue_reset_indexes(bevh_event_queue_t *q) {
    q->head = 0u;
    q->tail = 0u;
    q->count = 0u;
}
bevh_status_t bevh_event_queue_init(bevh_event_queue_t *q,
                                    bevh_event_t *buffer,
                                    bevh_count_t capacity,
                                    const bevh_critical_t *critical)
{
    if((q == NULL) || (buffer == NULL)) {
        return BEVH_ERR_NULL;
    }

    if((capacity == 0u) || ((capacity & (capacity - 1u)) != 0u)) {
        return BEVH_ERR_INVALID_ARG;
    }

#if BEVH_ENABLE_CRITICAL
#if BEVH_ALLOW_NULL_CRITICAL
    if(critical != NULL) {
        if((critical->enter == NULL) || (critical->exit == NULL)) {
            return BEVH_ERR_INVALID_CONFIG;
        }

        q->critical = *critical;
    } else {
        q->critical.enter = NULL;
        q->critical.exit = NULL;
        q->critical.user = NULL;
    }
#else
    if(critical == NULL) {
        return BEVH_ERR_NULL;
    }

    if((critical->enter == NULL) || (critical->exit == NULL)) {
        return BEVH_ERR_INVALID_CONFIG;
    }

    q->critical = *critical;
#endif
#else
    BEVH_UNUSED(critical);
    q->critical.enter = NULL;
    q->critical.exit = NULL;
    q->critical.user = NULL;
#endif

    q->buffer = buffer;
    q->capacity = capacity;
    q->mask = (bevh_count_t)(capacity - 1u);

    bevh_event_queue_reset_indexes(q);
    q->overflow_count = 0u;
    q->max_used = 0u;

    return BEVH_OK;
}
bool bevh_event_queue_is_empty(const bevh_event_queue_t *q) {
    return ((q == NULL) || (q->count == 0U));
}
bool bevh_event_queue_is_full(const bevh_event_queue_t *q) {
    return (q != NULL) && (q->count == q->capacity);
}
void bevh_event_queue_clear(bevh_event_queue_t *q) {
    if(q == NULL) {
        return;
    }

    bevh_critical_state_t state = bevh_event_queue_lock(q);

    bevh_event_queue_reset_indexes(q);

    bevh_event_queue_unlock(q, state);
}
bevh_count_t bevh_event_queue_count(const bevh_event_queue_t *q) {
    if(q == NULL) {
        return 0U;
    }

    return q->count;
}
bevh_count_t bevh_event_queue_capacity(const bevh_event_queue_t *q) {
    if(q == NULL) {
        return 0U;
    }

    return q->capacity;
}
uint32_t bevh_event_queue_overflow_count(const bevh_event_queue_t *q) {
    if(q == NULL) {
        return 0U;
    }

    return q->overflow_count;
}
bevh_count_t bevh_event_queue_max_used(const bevh_event_queue_t *q) {
    if(q == NULL) {
        return 0U;
    }

    return q->max_used;
}
static bevh_status_t bevh_event_queue_push_common(bevh_event_queue_t *q, const bevh_event_t *event) {
    bevh_critical_state_t state = bevh_event_queue_lock(q);

    if(q->count == q->capacity) {
        if(q->overflow_count < UINT32_MAX) {
            q->overflow_count++;
        }
        bevh_event_queue_unlock(q, state);
        return BEVH_ERR_FULL;
    }

    q->buffer[q->head] = *event;
    q->head = (bevh_count_t)((q->head + 1u) & q->mask);
    q->count++;

    if(q->count > q->max_used) {
        q->max_used = q->count;
    }

    bevh_event_queue_unlock(q, state);

    return BEVH_OK;
}
bevh_status_t bevh_event_push(bevh_event_queue_t *q, const bevh_event_t *event) {
    if((q == NULL) || (event == NULL)) {
        return BEVH_ERR_NULL;
    }

    return bevh_event_queue_push_common(q, event);
}
bevh_status_t bevh_event_push_isr(bevh_event_queue_t *q, const bevh_event_t *event) {
    return bevh_event_push(q, event);
}
bevh_status_t bevh_event_pop(bevh_event_queue_t *q, bevh_event_t *event) {
    if((q == NULL) || (event == NULL)) {
        return BEVH_ERR_NULL;
    }

    bevh_critical_state_t state = bevh_event_queue_lock(q);

    if(q->count == 0U) {
        bevh_event_queue_unlock(q, state);
        return BEVH_ERR_EMPTY;
    }

    *event = q->buffer[q->tail];
    q->tail = (bevh_count_t)((q->tail + 1u) & q->mask);
    q->count--;

    bevh_event_queue_unlock(q, state);

    return BEVH_OK;
}
