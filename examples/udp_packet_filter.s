; Load IP protocol field
ldb     [23]

; UDP = 17
jeq     #17, accept, reject

accept:
ret     0xffffffff

reject:
ret     #0