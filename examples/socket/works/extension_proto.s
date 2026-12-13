ld #proto
jne 0x800, drop
ret #-1
drop: ret #0
