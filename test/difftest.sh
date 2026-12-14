#!/bin/bash
# usage: bash difftest.sh keys.txt   - compares original (PDP-11 emulator) vs C port, state per frame
cd "$(dirname "$0")"
T=/tmp/dt_$(basename $1 .txt)
gcc -DLAND_TRACE -O1 -o $T.exe host_main.c ../src/gfx_host.c ../src/assets.c || exit 1
python3 emu_trace.py $1 > $T.emu
$T.exe $1 > $T.c
python3 - $T.emu $T.c <<'P'
import sys,re
a=open(sys.argv[1]).read().split('\n'); b=open(sys.argv[2]).read().split('\n')
for i,(x,y) in enumerate(zip(a,b)):
    if x!=y:
        print('DIFF at frame',i); print(' orig',x); print(' port',y)
        for j in range(max(0,i-3),i): print(' prev',a[j])
        break
else: print('IDENTICAL over',min(len(a),len(b)),'frames')
t=[l for l in b if l.startswith('T')]
g=lambda k:[int(re.search(r' '+k+r'=(-?\d+)',l).group(1)) for l in t]
print(' score max',max(g('score')),'lives',min(g('lives')),max(g('lives')),'levels',sorted(set(g('lev'))),'dig frames',sum(1 for d in g('dx') if d))
P
