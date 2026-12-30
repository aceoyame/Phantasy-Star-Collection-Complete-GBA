/* startup.c - the parts of devkitPro's C library that the start code of a DS program asks for, for an ordinary newlib. */
#include <nds.h>
#include <string.h>

bool __dsimode;
char *fake_heap_start, *fake_heap_end;

/* argv as the loader left it: one zero after each word */
void build_argv(struct __argv *arguments)
{
    static char *words[17];
    int count = 0;

    for (int at = 0; at < arguments->length && count < 16; at += strlen(arguments->commandLine + at) + 1)
        words[count++] = arguments->commandLine + at;
    words[count] = 0;
    arguments->argc = count;
    arguments->argv = words;
}

void initSystem(void)
{
    for (int i = 0; i < 4; i++) {
        DMA_CR(i) = 0;
        TIMER_CR(i) = 0;
    }
    dmaFillWords(0, (void *)0x04000000, 0x56);
    dmaFillWords(0, (void *)0x04001008, 0x56);
    VRAM_E_CR = VRAM_F_CR = VRAM_G_CR = VRAM_H_CR = VRAM_I_CR = 0;
}

void _exit(int code)
{
    (void)code;
    for (;;)
        ;
}

void *_sbrk(int more) { (void)more; return (void *)-1; }
