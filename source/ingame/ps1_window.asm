; Phantasy Star I, extra bank 7Eh (slot 2).  Only the window loop is Z80; contents and rules are in ps1_menu.c.
; Writing 60h-6Fh to FFFFh calls the C part (hooks_8bit.s) and leaves this bank in place.
        org 8000h
PAGE:   equ 0DEA0h
RES:    equ 0DEA2h
BUF:    equ 0DCF0h
KEEP:   equ 0DB3Eh              ; the game keeps the screen behind its own Options window here
AT:     equ 7B96h               ; same place and size as that window: 21 x 10
SIZE:   equ 0A2Ah
svc:    macro zz
        di
        ld a,zz
        ld (0FFFFh),a
        ld a,7Eh
        ld (0FFFFh),a
        ei
        endm
        ld a,b
        cp 3
        jr z,mapwin
        jp nc,more
        dec a
        jr z,offer
; Options in the menu.  A = 1: the game's own Options follow
options: svc 65h
        ld a,(RES)
        or a
        ld a,1
        ret z
        ld a,2
        call win
        cp 2
        ld a,1
        ret z
        ld a,(RES)
        cp 3
        jr nz,back
leave:  ld a,0FFh               ; closes the menu, too
        ld (0C2D8h),a
back:   ld a,0FFh
        ret
mapwin: ld a,1
        jp win
offer:  ld a,1
        call win
        jr leave
win:    ld (PAGE),a
        xor a
        ld (0DEA3h),a           ; first row, nothing said, no key held
        ld (0DEA9h),a
        ld (0DEABh),a
        ld a,3Fh
        ld (0DEAAh),a
        ld hl,KEEP
        ld de,AT
        ld bc,SIZE
        call 3BCAh
draw:   svc 61h
        ld hl,BUF
        ld de,AT
        ld bc,SIZE
        call 3D4h
wait:   ld a,8
        call 56h
        svc 62h
        ld a,(RES)
        or a
        jr z,wait
        inc a
        jr z,draw
        ld hl,KEEP
        ld de,AT
        ld bc,SIZE
        call 3D4h
        ld a,(RES)
        ret

; With Script: Generations the menu has one more row, Talk, and its window is a line longer.  4: the menu has opened, 5: it was drawn
; again, 6: it has closed, 7: Talk was chosen.
LAST2:  equ 7A02h               ; the last two lines of the window: Talk, and the edge
BELOW:  equ 7A42h               ; here the window of the game had ended
KEPT:   equ 0DEBDh              ; 1: LINE has what was there
LINE:   equ 0DEC0h
more:   ld c,a
        cp 7
        jr z,talk
        cp 4
        jr nz,again
        xor a
        ld (KEPT),a
again:  push bc
        ld a,c
        cp 6
        jr z,gone
        svc 69h                 ; how many rows, and the two lines
        ld a,(RES)
        or a
        jr z,gone
        ld hl,KEPT
        ld a,(hl)
        or a
        jr nz,draw2
        inc (hl)
        ld hl,LINE
        ld de,BELOW
        ld bc,112h
        call 3BCAh
draw2:  ld hl,BUF
        ld de,LAST2
        ld bc,212h
        call 3D4h
        jr done
gone:   ld hl,KEPT
        ld a,(hl)
        ld (hl),0
        or a
        jr z,done
        ld hl,LINE
        ld de,BELOW
        ld bc,112h
        call 3D4h
done:   pop bc
        ld a,c
        cp 4
        ret nz
        ld a,(0C3C3h)           ; PEND in ps1_hooks.asm: a scene or an offer has opened the menu
        dec a
        ret nz
        jp offer
talk:   svc 6Ah
        ld a,2
        call win
        cp 3
        ret nz
        jp leave
