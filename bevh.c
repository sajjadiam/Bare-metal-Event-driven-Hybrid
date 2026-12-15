#include "bevh.h"
static bevh_status_t bevh_process_one(bevh_t *ctx) {
    bevh_event_t event;
    bevh_status_t status;

    status = bevh_event_pop(&ctx->queue, &event);
    if(status != BEVH_OK) {
        return status;
    }

    return bevh_dispatcher_dispatch(&ctx->dispatcher, &event);
}
bevh_status_t bevh_init(bevh_t *ctx, const bevh_config_runtime_t *cfg) {
    if((ctx == NULL) || (cfg == NULL)) {
        return BEVH_ERR_NULL;
    }

    bevh_status_t status = bevh_event_queue_init(&ctx->queue, cfg->event_buffer, cfg->event_capacity, &cfg->critical);
    if(status != BEVH_OK) {
        return status;
    }

    status = bevh_dispatcher_init(&ctx->dispatcher, cfg->handler_buffer, cfg->handler_capacity);
    if(status != BEVH_OK) {
        return status;
    }

    status = bevh_timer_mgr_init(&ctx->timer_mgr, cfg->timer_buffer, cfg->timer_capacity, &ctx->queue);
    if(status != BEVH_OK) {
        return status;
    }

    return BEVH_OK;
}
bevh_status_t bevh_post(bevh_t *ctx, const bevh_event_t *event) {
    if(ctx == NULL) {
        return BEVH_ERR_NULL;
    }

    return bevh_event_push(&ctx->queue, event);
}
bevh_status_t bevh_post_isr(bevh_t *ctx, const bevh_event_t *event) {
    if(ctx == NULL) {
        return BEVH_ERR_NULL;
    }

    return bevh_event_push_isr(&ctx->queue, event);
}
bevh_status_t bevh_subscribe(bevh_t *ctx, bevh_event_id_t event_id, bevh_event_handler_t handler, void *user) {
    if(ctx == NULL) {
        return BEVH_ERR_NULL;
    }

    return bevh_dispatcher_subscribe(&ctx->dispatcher, event_id, handler, user);
}
bevh_status_t bevh_subscribe_table(bevh_t *ctx, const bevh_handler_entry_t *table, bevh_count_t count) {
    if(ctx == NULL) {
        return BEVH_ERR_NULL;
    }

    return bevh_dispatcher_subscribe_table(&ctx->dispatcher, table, count);
}
bevh_status_t bevh_unsubscribe(bevh_t *ctx, bevh_event_id_t event_id, bevh_event_handler_t handler, void *user) {
    if(ctx == NULL) {
        return BEVH_ERR_NULL;
    }

    return bevh_dispatcher_unsubscribe(&ctx->dispatcher, event_id, handler, user);
}
bevh_status_t bevh_start_timer(bevh_t *ctx, const bevh_timer_config_t *cfg) {
    if(ctx == NULL) {
        return BEVH_ERR_NULL;
    }

    return bevh_timer_start(&ctx->timer_mgr, cfg);
}
bevh_status_t bevh_stop_timer(bevh_t *ctx, bevh_timer_id_t timer_id) {
    if(ctx == NULL) {
        return BEVH_ERR_NULL;
    }

    return bevh_timer_stop(&ctx->timer_mgr, timer_id);
}
bevh_status_t bevh_restart_timer(bevh_t *ctx, bevh_timer_id_t timer_id) {
    if(ctx == NULL) {
        return BEVH_ERR_NULL;
    }

    return bevh_timer_restart(&ctx->timer_mgr, timer_id);
}
void bevh_tick(bevh_t *ctx, bevh_tick_t elapsed_ticks) {
    if(ctx == NULL) {
        return;
    }

    bevh_timer_tick(&ctx->timer_mgr, elapsed_ticks);
}
bevh_status_t bevh_run_once(bevh_t *ctx) {
    if(ctx == NULL) {
        return BEVH_ERR_NULL;
    }

    return bevh_process_one(ctx);
}
bevh_status_t bevh_run(bevh_t *ctx, bevh_count_t *processed_count) {
    bevh_count_t processed = 0u;
    bevh_status_t status;

    if(processed_count != NULL) {
        *processed_count = 0u;
    }

    if(ctx == NULL) {
        return BEVH_ERR_NULL;
    }

#if BEVH_RUN_MAX_EVENTS_PER_CALL == 0u
    status = bevh_process_one(ctx);
    while(status == BEVH_OK) {
        processed++;
        status = bevh_process_one(ctx);
    }

    if(status == BEVH_ERR_EMPTY) {
        status = BEVH_OK;
    }
#else
    status = BEVH_OK;
    while(processed < BEVH_RUN_MAX_EVENTS_PER_CALL) {
        status = bevh_process_one(ctx);
        if(status == BEVH_OK) {
            processed++;
        } else if(status == BEVH_ERR_EMPTY) {
            status = BEVH_OK;
            break;
        } else {
            break;
        }
    }
#endif

    if(processed_count != NULL) {
        *processed_count = processed;
    }

    return status;
}
