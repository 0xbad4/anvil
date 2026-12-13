ld [4]
jne 0xc000003e, kill
ld [0]
jne 1, allow             ; not write: allow
ld [20]                  ; args[0], high 32 bits
jne 0, deny
ld [16]                  ; args[0], low 32 bits: the descriptor
jeq 1, allow             ; write to descriptor 1 only
deny: ret #327681
allow: ret #2147418112
kill: ret #2147483648
