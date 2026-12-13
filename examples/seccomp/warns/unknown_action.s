ld [0]
jeq 39, deny             ; getpid
ret #2147418112
deny: ret #65536         ; 0x00010000 is not an action
