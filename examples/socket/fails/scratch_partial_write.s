ld #1
jeq 1, skip
st m[0]                 ; only written when the jump is not taken
skip: ld m[0]
ret a
