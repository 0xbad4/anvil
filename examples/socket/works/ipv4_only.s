ldh [12]                ; ethertype
jne 0x800, drop         ; not IPv4: drop
ret #-1                 ; keep the whole packet
drop: ret #0
