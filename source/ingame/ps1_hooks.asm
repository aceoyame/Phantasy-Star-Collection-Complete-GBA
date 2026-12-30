; Phantasy Star I, short pieces in unused bytes (0FFh) of banks 0 and 1.  Each block: "@ address length"
PEND:   equ 0C3C3h
;@ 7FB5 43
        org 7FB5h
keyh:   ld a,(PEND)             ; field, 0C91h: buttons
        or a
        jr nz,k1
        ld a,(0C204h)
        ret
k1:     dec a
        ld a,10h                ; an offer opens the menu by itself
        ret z
        ld a,(0FFFFh)
        push af
        ld a,66h
        ld (0FFFFh),a
        pop af
        ld (0FFFFh),a
        xor a
        ret
svc:    ld b,a
        ld a,(0FFFFh)
        push af
        ld a,b
        ld (0FFFFh),a
        pop af
        ld (0FFFFh),a
        ret
;@ 7F30 20
        org 7F30h
far:    ld a,(0FFFFh)           ; B = what; A comes back
        push af
        ld a,7Eh
        ld (0FFFFh),a
        call 8000h
        ld b,a
        pop af
        ld (0FFFFh),a
        ld a,b
        ret
;@ 45A9 27
        org 45A9h
t3:     call 3041h              ; menu is open
        ld a,(PEND)
        dec a
        ret nz
        ld b,1
        jp 7F30h
t6:     ld a,1                  ; staff roll begins: the story is finished
        ld (0C2F5h),a
        ld a,64h
        jp 7FD2h
;@ 64A8 26
        org 64A8h
t4:     ld b,2                  ; "Options" in the menu
        call 7F30h
        dec a
        ret nz
        ld a,1Eh
        ld (0FFFFh),a
        jp 995Bh
t1:     ld hl,0C202h            ; new game, prologue is over
        ld (hl),8
        ld a,60h
        jp 7FD2h
;@ 5DEC 23
        org 5DECh
t5:     push iy                 ; someone joins at level 1
        pop hl
        ld a,l
        ld (0DEA1h),a
        ld (iy+5),1
        ld a,63h
        jp 7FD2h
;@ 7FB5 29 GENERATIONS
        org 7FB5h
        push bc                 ; field, 0C91h: once a frame; what counts as pressed is in DEACh afterwards
        ld a,66h
        call 7FD2h
        ld a,(0DEB0h)
        or a
        jr z,nomap
        push de
        push hl
        ld b,3
        call 7F30h
        pop hl
        pop de
nomap:  pop bc
        ld a,(0DEACh)
        ret
;@ 48DF 18
        org 48DFh
        push af                 ; 3982h: the game begins with the text whose entry in the table is HL
        ld (0DEB5h),hl
        push bc
        ld a,67h
        call 7FD2h
        pop bc
        ld a,1Eh
        jp 3985h
;@ 3FC7 11
        org 3FC7h
        push hl                 ; 3915h: the next letter of a text; from the packed script, or from gen_ps1.c (0DEB3h = 0)
        ld a,(0DEB3h)
        or a
        jp nz,3918h
        jr 3FEBh
;@ 3FEB 21
        org 3FEBh
        ld a,(0FFFFh)           ; banks 0 and 1Eh are here now, not bank 1
        ld h,a
        ld a,68h
        ld (0FFFFh),a
        ld a,h
        ld (0FFFFh),a
        pop hl
        ld a,(0DEB4h)
        ret
;@ 45A9 13 GENERATIONS
        org 45A9h
        call 3041h              ; the menu is open
        ld b,4                  ; ps1_window.asm: one more row, Talk; and the offer
        jp 7F30h
        ld b,5                  ; 45B1h: the menu was drawn again
        jp 7F30h
;@ 59BD 13 GENERATIONS
        org 59BDh
        cp 6                    ; a row of the menu was chosen
        ld b,7
        jp z,7F30h
        ld hl,33B8h
        jp 112h
;@ 6976 8 GENERATIONS
        org 6976h
        call 3818h              ; the menu closes
        ld b,6
        jp 7F30h
