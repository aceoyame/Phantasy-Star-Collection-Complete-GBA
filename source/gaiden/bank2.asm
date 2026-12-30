; bank 2 (slot 1): short calls from the battle code into bank 3
        org 7F3Fh
        jp mst
        jp exp
        jp hurt
        jp hit1
        jp hit3
        jp fixa
        jp fixb
        jp showa
        jp showb
        jp join
mst:    push hl
        ld hl,6EC3h
        call 329h
        pop hl
        ret
exp:    push hl
        ld hl,6EC6h
        call 329h
        pop hl
        ret nz
        pop hl                  ; nothing to pay: leave the routine that called, as RET Z did
        ret
hurt:   push hl
        ld hl,6EC9h
        jr away
hit1:   push hl
        ld hl,6ECCh
away:   call 329h
        pop hl
        jp 723Ah
hit3:   push hl
        ld hl,6ECFh
        call 329h
        pop hl
        ld a,(0C84Ah)
        ret
fixa:   call fixed
        ld (0C84Ah),a
        ret
fixb:   call fixed
        ld (0C84Bh),a
        ret
fixed:  push hl
        ld hl,6ED2h
        call 329h
        pop hl
        ret
showa:  ld hl,(0C84Ah)
        ld h,0
        ret
showb:  ld hl,(0C84Bh)
        ld h,0
        ret
join:   push bc                 ; 66DEh: a hero is being set up (IX)
        ld a,(0FFFFh)
        ld b,a
        ld a,67h
        ld (0FFFFh),a
        ld a,b
        ld (0FFFFh),a
        pop bc
        ld a,(ix+0)
        ret
