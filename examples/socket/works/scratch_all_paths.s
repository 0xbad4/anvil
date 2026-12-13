ld #1
jeq 1, then, else
then: st m[0]
jmp join
else: st m[0]
join: ld m[0]
ret a
