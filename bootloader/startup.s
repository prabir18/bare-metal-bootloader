
.syntax unified
.cpu cortex-m3
.thumb

// ARM cortex-m vector table
.section .isr_vector, "a", %progbits

.word _estack
.word Reset_Handler
.word Default_Handler   // NMI
.word Default_Handler   // HardFault
.word Default_Handler   // MemManage
.word Default_Handler   // BusFault
.word Default_Handler   // UsageFault
.word 0
.word 0
.word 0
.word 0
.word Default_Handler   // SVCall
.word Default_Handler   // Debug Monitor
.word 0
.word Default_Handler   // PendSV
.word Default_Handler   // SysTick

/* Reset handler */
.section .text.Reset_Handler, "ax", %progbits
.global Reset_Handler
.thumb_func

Reset_Handler:
    // copy .data from firmware image to RAM (rom to ram)
    ldr r0, =_sidata
    ldr r1, =_sdata
    ldr r2, =_edata

copy_data:
    cmp r1, r2
    bcs zero_bss
    ldr r3, [r0], #4
    str r3, [r1], #4
    b copy_data

zero_bss:
    // clear uninitialized variables
    ldr r1, =_sbss
    ldr r2, =_ebss
    movs r3, #0

clear_bss:
    cmp r1, r2
    bcs start_main
    str r3, [r1], #4
    b clear_bss

start_main:
    bl main

hang:
    b hang

.global Default_Handler
.thumb_func
Default_Handler:
    b Default_Handler
