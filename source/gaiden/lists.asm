; lists whose contents come from gaiden_menu.c (New Game Plus, tools).  60h-6Fh in FFFFh calls it; while 69h stays there, slot 2
; shows its page: rows, letters, 48 letter codes, 18 letter numbers for each row
KEY:    equ 0DFF9h
RES:    equ 0DFFAh
PAGE:   equ 0DFFBh              ; page on entry, row afterwards
start:  ld a,6Ah
        ld (0FFFFh),a           ; anything besides the options to show?
        ld a,(RES)
        or a
        jp z,ui
        ld a,2
        call list
        cp 2
        ret nz
        ld a,(0C475h)           ; as if the list had never been open
        ld (0C4F6h),a
        jp ui
offer:  ld a,1
        call list
        xor a
        ld (0DFF8h),a
        ret
ending: ld a,6Dh
        ld (0FFFFh),a
        jp 6A43h
list:   ld (PAGE),a
        ld a,(0C4F6h)
        ld (0C475h),a
        ld a,28h
        ld (0C4F6h),a
        ld a,6Eh                ; first row
        ld (0FFFFh),a
frame:  call 207Fh
        defb 78h,0,6Fh,0
        ld a,68h                ; page as it is now
        ld (0FFFFh),a
        ld a,69h
        ld (0FFFFh),a
        ld a,(8000h)
        add a,a
        add a,2
        ld c,a                  ; height
        ld b,20
        ld de,4                 ; where the options window stands, too
        ld a,5
        call 2638h
draw:   ld a,68h
        ld (0FFFFh),a
        ld a,69h
        ld (0FFFFh),a
        ld a,(8001h)
        ld b,a
        ld de,8002h
        ld hl,190h
lett:   push de
        push hl
        ld a,69h
        ld (0FFFFh),a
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
        push bc
        call 37Ch
        pop bc
        pop de
        inc de
        djnz lett
        ld a,69h
        ld (0FFFFh),a
        ld a,(8000h)
        ld b,a
        ld hl,8032h
        ld e,5
lrow:   push bc
        ld d,1
        ld b,18
lcell:  push bc
        push hl
        ld a,(hl)
        add a,90h
        ld c,a
        call 04B9h
        di
        call 2379h
        ld a,c
        out (0BEh),a
        bit 0,(hl)
        bit 0,(hl)
        ld a,19h
        out (0BEh),a
        ei
        pop hl
        pop bc
        inc hl
        inc d
        djnz lcell
        inc e
        inc e
        pop bc
        djnz lrow
        ld hl,272Bh
        call lmark
lkey:   call 2489h
        call 2481h
        ld (KEY),a
        ld hl,2742h
        call lmark
        ld a,62h
        ld (0FFFFh),a
        ld a,(RES)
        or a
        jp z,draw
        inc a
        jp z,frame
        dec a
        ret
lmark:  ld a,(PAGE)             ; the line below the letters
        add a,a
        add a,6
        ld e,a
        ld d,1
        ld b,18
        jp (hl)
