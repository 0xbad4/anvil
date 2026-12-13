ld #len
jgt 1500, drop          ; longer than 1500 bytes
ret #-1
drop: ret #0
