ld [4]                   ; seccomp_data.arch
jne 0xc000003e, kill     ; not x86_64: kill
ld [0]                   ; seccomp_data.nr, the syscall number
jeq 0, allow             ; read
jeq 1, allow             ; write
jeq 60, allow            ; exit
jeq 231, allow           ; exit_group
ret #327681              ; anything else: ERRNO | EPERM
allow: ret #2147418112   ; ALLOW
kill: ret #2147483648    ; KILL_PROCESS
