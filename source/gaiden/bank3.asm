; Phantasy Star Gaiden options, bank 3 (slot 1, 4000h-7FFFh), called through the game's far call 0329h.
; All option logic sits behind this jump table, so that a later native conversion can replace it entry by entry.
        org 6EC0h
MAGIC:  equ 0A7h
CACHE:  equ 0DFF0h              ; magic, money, experience, enemies, encounters, check: unused bytes above the stack
REC:    equ 08FE0h              ; in the 4 KiB of save memory that the collection keeps; the game itself uses 8100h-83B1h
DMG:    equ 0C84Ah
        jp enc                  ; 6EC0 carry = random battle on this step
        jp mst                  ; 6EC3 DE = money paid
        jp exp                  ; 6EC6 DE = experience of one hero, scaled; Z = nothing to pay
        jp hurt                 ; 6EC9 damage about to be shown and taken by one enemy
        jp hit1                 ; 6ECC the same for one hero
        jp hit3                 ; 6ECF the same for up to three heroes
        jp fix                  ; 6ED2 A = the fixed 65 points of an attack on both enemies, scaled
        jp ui                   ; 6ED5 options window
        jp start                ; 6ED8 START in the field
        jp offer                ; 6EDB New Game Plus on offer
        jp ending               ; 6EDE the last pictures begin

; ---- values: RAM copy, checked at every use; read from save memory when it is not there (after a start)
load:   push bc
        push de
        push hl
        ld hl,CACHE
        ld a,(hl)
        cp MAGIC
        jr nz,reload
        inc hl
        ld b,4
        call sum
        cp (hl)
        jr nz,reload
        ld hl,CACHE+1
        call limits
        jr nc,lok
reload: ld hl,0
        push hl
        push hl
        push hl
        push hl
        push hl
        add hl,sp
        ex de,hl
        ld hl,REC
        ld bc,9
        ld a,8
        di
        ld (0FFFCh),a
        ldir
        xor a
        ld (0FFFCh),a
        ei
        ld hl,0
        add hl,sp
        push hl
        ld b,8
        call sum
        cp (hl)
        pop hl
        jr nz,rdef              ; damaged or never written
        ld de,HEAD
        ld b,4
rcmp:   ld a,(de)
        cp (hl)
        jr nz,rdef
        inc de
        inc hl
        djnz rcmp
        push hl
        call limits
        pop hl
        jr nc,rset
rdef:   ld hl,DEFLT
rset:   ld de,CACHE+1
        ld bc,4
        ldir
        call seal
        pop hl
        pop hl
        pop hl
        pop hl
        pop hl
lok:    pop hl
        pop de
        pop bc
        ret
        defs 06F57h-$,0         ; preserve the existing native entry addresses
seal:   ld hl,CACHE             ; make the RAM copy valid
        ld (hl),MAGIC
        inc hl
        ld b,4
        call sum
        ld (hl),a
        ret
sum:    ld c,5Ah                ; k = k*31 + byte, as in the other option records; HL ends after the last byte
sum1:   ld a,c
        rrca
        rrca
        rrca
        and 0E0h
        sub c
        add a,(hl)
        ld c,a
        inc hl
        djnz sum1
        ld a,c
        ret
HEAD:   defb "GGO",1
DEFLT:  defb 1,1,1,5            ; x1, x1, Original, 100%
LIMIT:  defb 5,5,4,8

; ---- random battles.  Game Gear: battle if R < rate (15 of 128 outside, 0 in towns).  Here three more bits are added,
; so that every setting is a whole number of 1024ths: 15 rates x 0,1,2,4,6,8,12,16 eighths.  At 100% the added bits cannot matter.
enc:    ld a,(0C52Dh)
        or a
        ret nz                  ; carry is clear
        push de
        push hl
        call load
        ld a,r
        and 7Fh
        ld l,a
        ld h,0
        add hl,hl
        add hl,hl
        add hl,hl
        ld a,(0C007h)
        ld e,a
        ld a,r
        xor e
        and 7
        or l
        ld e,a
        ld d,h                  ; DE = 0..1023
        ld a,(CACHE+4)
        ld hl,EIGHTH
        add a,l
        ld l,a
        jr nc,enc1
        inc h
enc1:   ld b,(hl)
        ld hl,0
        ld a,(0C340h)
        ld c,a
        inc b
        jr enc3
enc2:   ld a,c
        add a,l
        ld l,a
        jr nc,enc3
        inc h
enc3:   djnz enc2
        ld a,e
        sub l
        ld a,d
        sbc a,h                 ; carry: DE < rate x eighths
        pop hl
        pop de
        ret
EIGHTH: defb 0,1,2,4,6,8,12,16

; ---- rewards: once, at the moment they are paid
mst:    call load
        ld de,(0C83Eh)
        ld a,(CACHE+1)
        jr scale
exp:    call load
        ld a,(CACHE+2)
        call scale
        ld a,d
        or e
        ret
scale:  or a
        jr nz,sc1
        srl d                   ; x0.5, halves count up
        rr e
        ret nc
        inc de
        ret
sc1:    dec a
        ret z
        push hl
        push bc
        ld b,a
        ld h,d
        ld l,e
sc2:    add hl,de
        jr c,sc3
        djnz sc2
        jr sc4
sc3:    ld hl,0FFFFh
sc4:    ex de,hl
        pop bc
        pop hl
        ret

; ---- difficulty.  Hit points and attack are single bytes in the game (up to 250 and 220): the scaling is done on the damage.
; enemies' hit points x0.75/1/1.5/2 = damage taken x4/3, 1, 2/3, 1/2; enemies' attack x0.75/1/1.5/2
hurt:   push hl
        ld hl,THURT
        jr one
hit1:   push hl
        ld hl,THIT
one:    push af
        push bc
        push de
        call pick
        ld hl,DMG
        call part
        jr out
hit3:   push hl
        ld hl,THIT
        push af
        push bc
        push de
        call pick
        ld hl,DMG
        call part
        inc hl
        call part
        inc hl
        call part
out:    pop de
        pop bc
        pop af
        pop hl
        ret
fix:    push hl
        push bc
        push de
        ld hl,THURT
        call pick
        ld a,65
        call prop
        pop de
        pop bc
        pop hl
        ret
pick:   call load               ; HL = table -> B = times, C = divided by
        ld a,(CACHE+3)
        add a,a
        add a,l
        ld l,a
        jr nc,pick1
        inc h
pick1:  ld b,(hl)
        inc hl
        ld c,(hl)
        ret
part:   ld a,(hl)
        or a
        ret z
        call prop
        ld (hl),a
        ret
prop:   push hl                 ; A = A x B / C, nearest, 1 to 255
        push bc
        ld e,a
        ld d,0
        ld hl,0
prop1:  add hl,de
        djnz prop1
        ld a,c
        srl a
        ld e,a
        add hl,de
        ld e,c                  ; HL / C
        ld bc,0
prop2:  or a
        sbc hl,de
        jr c,prop3
        inc bc
        jr prop2
prop3:  ld a,b
        or a
        ld a,c
        jr z,prop4
        ld a,255
prop4:  or a
        jr nz,prop5
        inc a
prop5:  pop bc
        pop hl
        ret
THURT:  defb 4,3, 1,1, 2,3, 1,2
THIT:   defb 3,4, 1,1, 3,2, 2,1

; ---- the window: frame, underline and letters are the game's own
        include "lists.asm"
        include "options_window.asm"

; HL points at four option indices. Carry means an invalid index.
limits: ld de,LIMIT
        ld b,4
rlim:   ld a,(de)
        dec a
        cp (hl)
        ret c
        inc de
        inc hl
        djnz rlim
        ret
