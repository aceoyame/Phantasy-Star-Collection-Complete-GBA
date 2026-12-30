; bank 1 (slot 1): keys of the field.  Z on return = a window was open, nothing else to do on this pass
        org 7CC0h           ; 7CB6h is the end mark of the title line "Patch (C)CTC/Magic", 7CB7h-7CBFh stay free
        ld a,(0DFF8h)           ; New Game Plus on offer
        dec a
        ld hl,6EDBh
        jr z,open
        ld a,(0C074h)
        bit 5,a
        jr z,menu
        bit 7,a
        ret nz
        ld hl,6ED8h             ; options window, then the game's own way out of a small window
open:   call 329h
        call 6527h
        xor a
        ret
menu:   call 649Eh
        xor a
        ret
; Capture the selected SRAM transfer end before invoking the host service.
SLOT_END: equ 0DFF6h
loaded: ld (SLOT_END),hl
        ld a,6Ch
        call svc
        ld hl,0C4F9h
        ret
saved:  ld (SLOT_END),de
        xor a
        ld (0FFFCh),a
        ld a,6Bh
svc:    push bc                 ; number for hooks_8bit.s, bank of slot 2 kept
        ld b,a
        ld a,(0FFFFh)
        ld c,a
        ld a,b
        ld (0FFFFh),a
        ld a,c
        ld (0FFFFh),a
        pop bc
        ret
