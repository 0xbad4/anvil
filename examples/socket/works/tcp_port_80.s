ldh [12]
jne 0x800, drop
ldb [23]
jne 6, drop
ldxb 4*([14]&0xf)       ; x = ip header length in bytes
ldh [x+16]              ; tcp destination port: 14 + x + 2
jne 80, drop
ret #-1
drop: ret #0
