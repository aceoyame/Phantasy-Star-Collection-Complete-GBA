ui:     ld a,(0C4F6h)           ; as the game does for its own menu
        ld (0C475h),a
        ld a,28h
        ld (0C4F6h),a
        call load
        call 207Fh
        defb 78h,0,6Fh,0        ; menu sound, frame tiles
        ld a,5                  ; blue, as the game's menu
        ld bc,140Ah             ; 20 x 10
        ld de,0004h
        call 2638h
        ld hl,190h              ; letters into the scratch tiles of the menu text
        ld de,GLYPH
        ld b,GLYPHE-GLYPH
ui1:    push de
        push hl
        ld a,(de)
        ld l,a
        ld h,0
        add hl,hl
        add hl,hl
        add hl,hl
        ld de,8000h
        add hl,de
        ex de,hl
        pop hl
        ld a,15
        ld (0FFFFh),a
        ld a,31h
        ld (0C028h),a
        call 37Ch               ; HL = tile, next tile on return
        pop de
        inc de
        djnz ui1
        ld b,4
ui2:    ld a,b
        dec a
        push bc
        call label
        call value
        pop bc
        djnz ui2
        ld c,0                  ; C = row
ui3:    call mark
ui4:    call 2489h
        call 2481h
        bit 4,a
        ret z
        bit 7,a
        ret z
        bit 0,a
        jr z,up
        bit 1,a
        jr z,down
        bit 2,a
        jr z,less
        bit 3,a
        jr z,more
        bit 5,a
        jr nz,ui4
more:   call slot               ; HL = value, E = number of choices
        ld a,(hl)
        inc a
        cp e
        jr c,store
        xor a
        jr store
less:   call slot
        ld a,(hl)
        or a
        jr nz,less1
        ld a,e
less1:  dec a
store:  ld (hl),a
        push bc
        call seal
        call save
        pop bc
        push bc
        ld a,c
        call value
        call 207Fh
        defb 78h,1,0
        pop bc
        jr ui4
up:     call unmark
        ld a,c
        dec a
        jr upd
down:   call unmark
        ld a,c
        inc a
upd:    and 3
        ld c,a
        call 207Fh
        defb 78h,0,0
        jr ui3

slot:   ld b,0
        ld hl,LIMIT
        add hl,bc
        ld e,(hl)
        ld hl,CACHE+1
        add hl,bc
        ret
save:   ld hl,0                 ; the record is built on the stack and copied in one piece, once per key press
        push hl
        push hl
        push hl
        push hl
        push hl
        add hl,sp
        push hl
        ex de,hl
        ld hl,HEAD
        ld bc,4
        ldir
        ld hl,CACHE+1
        ld bc,4
        ldir
        pop hl
        push hl
        ld b,8
        call sum
        ld (hl),a
        pop hl
        ld de,REC
        ld bc,9
        ld a,8
        di
        ld (0FFFCh),a
        ldir
        xor a
        ld (0FFFCh),a
        ei
        pop hl
        pop hl
        pop hl
        pop hl
        pop hl
        ret

mark:   ld hl,272Bh
        jr line
unmark: ld hl,2742h
line:   push bc
        ld a,c
        add a,a
        add a,6
        ld e,a
        ld d,1
        ld b,18
        call jphl
        pop bc
        ret
jphl:   jp (hl)

label:  push af                 ; A = row
        ld hl,LABELS
        call nth
        ld d,1
        call rowy
        call text
        pop af
        ret
value:  push af                 ; A = row
        ld c,a
        call slot
        ld b,(hl)               ; choice
        ld a,c
        add a,a
        add a,c
        ld hl,VALUES
        add a,l
        ld l,a
        jr nc,val1
        inc h
val1:   ld d,(hl)               ; column
        inc hl
        ld a,(hl)
        inc hl
        ld h,(hl)
        ld l,a
        ld a,b
        call nth
        ld a,c
        call rowy
        call text
        pop af
        ret
rowy:   add a,a
        add a,5
        ld e,a
        ret
nth:    push af                 ; HL = text number A of the list at HL (each ends with FFh)
        or a
        jr z,nth3
        push bc
        ld b,a
nth1:   ld a,(hl)
        inc hl
        inc a
        jr nz,nth1
        djnz nth1
        pop bc
nth3:   pop af
        ret
text:   ld a,(hl)               ; letters as scratch tile numbers, at D,E
        inc hl
        cp 0FFh
        ret z
        push bc
        push hl
        add a,90h
        ld c,a
        call 04B9h
        di
        call 2379h
        ld a,c
        out (0BEh),a
        bit 0,(hl)
        bit 0,(hl)
        ld a,19h                ; tile 1xxh, sprite colours, in front of the sprites
        out (0BEh),a
        ei
        inc d
        pop hl
        pop bc
        jr text
        include "text.asm"
