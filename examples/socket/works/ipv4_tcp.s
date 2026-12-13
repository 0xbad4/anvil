ldh [12]
jne 0x800, drop
ldb [23]                ; ip protocol
jne 6, drop             ; not TCP: drop
ret #-1
drop: ret #0
