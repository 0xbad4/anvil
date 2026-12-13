ldb [12]
st m[0]                 ; remember the first byte
ldb [13]
ldx m[0]
jeq x, same             ; compares a with x
ret #0
same: ret #-1
