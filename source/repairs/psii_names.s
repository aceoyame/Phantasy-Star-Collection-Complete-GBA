@ PSII NAMES: the texts in which the people introduce themselves.  The routine at 0872DDC4 looks a text up in a table when it is
@ complete, compares the words that have to go, and puts the others in their place.
@ ip = how many letters the text is shorter than with a hero of four letters.  Only 0 (and in some texts -1) was accepted, so
@ with a hero named NAT, Rudo, Hugh and Shir kept their English names.  A name has one to four letters.
 .syntax unified
 .arm
 .section .length,"ax"
 add r0,ip,#1
 cmp r0,#4                   @ -1 to 3
 bhi next_text
 nop
 nop
