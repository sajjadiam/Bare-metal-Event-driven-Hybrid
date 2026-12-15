# BEVH 0.3.0 — Bare-metal Event-driven Hybrid

C11 cooperative event queue, dispatcher and software timer manager. Caller-owned storage, no heap, no HAL or RTOS dependency.

## Lifecycle and migration from 0.2.0

- Call init and check BEVH_OK before any operation on a non-null context. Zero initialization is optional.
- Init validates configuration and resets state. Reinitialization is destructive and permitted only with all producers, consumers and callbacks quiescent. Failed init can partially change state; retry before use.
- Remove any access to the four initialized fields. Legacy lifecycle status values are reserved for numeric compatibility, no longer returned. Rebuild all users: public layout/ABI changes, including queue member ordering. Use designated initializers.
- Buffers must be correctly aligned, non-overlapping and valid for the context lifetime. Do not copy a live context or mutate its internal members. Timer manager requires a successfully initialized queue.
- Queue copies event values; the data pointer is borrowed and its pointee lifetime remains the caller's responsibility. Handler event pointers are valid only during the callback.
- Enable producer interrupts after successful initialization and subscription setup. Use paired critical callbacks that save and restore the previous interrupt mask, with suitable compiler barriers; do not blindly enable interrupts on exit. NMI/HardFault producers are not protected by PRIMASK.
- Dispatcher and timer operations are cooperative, not concurrently callable or reentrant unless externally serialized. Do not mutate subscriptions from handlers during dispatch. Default dispatch budget is four; zero explicitly selects unbounded drain. Default timer catch-up is off.
- For Motor Controller: keep PWM, protection and ADC deadlines in hardware/ISR paths, not BEVH callbacks. Use BEVH for supervisory work.

See BEVH_Codex_Spec.md, tests/target/README.md and GitHub Actions for specification and verification. ARM object size is not a linked firmware Flash measurement.
