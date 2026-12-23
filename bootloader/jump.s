.syntax unified
.cpu cortex-m3
.thumb

.section .text
.global jump_to_application
.type jump_to_application, %function
.thumb_func

jump_to_application:
    /* Disable interrupts */
    cpsid i

    /* Read application initial stack pointer */
    ldr r1, [r0]

    /* Read application reset handler */
    ldr r2, [r0, #4]

    /* Relocate the vector table */
    ldr r3, =0xE000ED08
    str r0, [r3]

    dsb
    isb

    /* replace main stack pointer */
    msr msp, r1

    /* Transfer execution */
    bx r2
