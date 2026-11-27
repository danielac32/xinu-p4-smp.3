p='shell/xsh_netboot.c'
s=open(p).read()
s=s.replace('            SLEEPX;\n            continue;\n','            /* el wait final duerme hasta evento o respaldo */\n',1)
