/* link.ld - the native 8-bit games; __init__.py writes the rooms for them into rooms.ld. */
program_memory = 0x02015ADC;
state = 0x0203D500;                                         /* struct State of runtime.c; docs/CODE_MAP.md, "Work memory" */
state_stack = state;                                        /* its first word: the stack pointer of run_native */
INCLUDE rooms.ld
