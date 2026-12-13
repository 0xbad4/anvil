ld [4]
jne 0xc000003e, kill
ld [0]
jeq 59, deny             ; execve
jeq 322, deny            ; execveat
jeq 101, deny            ; ptrace
ret #2147418112          ; everything else: ALLOW
deny: ret #327681        ; ERRNO | EPERM
kill: ret #2147483648    ; KILL_PROCESS
