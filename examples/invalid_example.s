; This example intentionally fails and demonstrates diagnostic output.
; "hammer" is not a valid classic BPF mnemonic.
hammer #1

; This line is valid, but the program will stop at the parser error.
ret #0
