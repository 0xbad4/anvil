ldh [12]
jne 0x800, drop
ldb [23]
jne 6, drop
ldxb 4*([14]&0xf)
ldb [x+27]              ; tcp flags: 14 + x + 13
jset 0x02, accept, drop ; the SYN bit
accept: ret #-1
drop: ret #0
