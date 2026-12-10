; Load syscall number
ld      [0]

; Allow read (x86-64: 0)
jeq     #0, allow, check_write

check_write:
; Allow write (x86-64: 1)
jeq     #1, allow, check_exit

check_exit:
; Allow exit (x86-64: 60)
jeq     #60, allow, reject

allow:
ret     0x7fff0000

reject:
ret     0x80000000