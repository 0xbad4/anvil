; Check Ethernet type: IPv4
ldh     [12]
jeq     #0x0800, check_tcp, reject

check_tcp:
; Check IP protocol: TCP
ldb     [23]
jeq     #6, check_port, reject

check_port:
; Check TCP destination port: 80
ldh     [36]
jeq     #80, accept, reject

accept:
ret     #0xffffffff

reject:
ret     #0