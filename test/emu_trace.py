#!/usr/bin/env python3
"""Run the ORIGINAL game in the PDP-11 emulator with the same key script, print the same state lines."""
import sys, os
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../tools'))
import emu11
from emu11 import M
SAV = sys.argv[2] if len(sys.argv)>2 else '/mnt/user-data/uploads/LAND.SAV'
emu11.D = open(SAV,'rb').read()
keys=[int(x) for x in open(sys.argv[1]).read().split()]
m=M()
m.run(20_000_000,stop_pc=0o1416); m.keys.append(ord('3'))
m.run(5_000_000,stop_pc=0o1566); m.run(100,stop_pc=0o5730); m.keys.append(ord(' '))
spos=0
def sb(a): return m.m[a]
def sw(a):
    v=m.m[a]|(m.m[a+1]<<8); return v-65536 if v&0x8000 else v
def uw(a): return m.m[a]|(m.m[a+1]<<8)
def line():
    h=sum(m.m[0o34050+i]*(i+1) for i in range(800))&0xffffffff
    lev=(0o32410-uw(0o12600))//800
    def e(i):
        o=2*i
        return '%d,%d,%d,%d,%d'%(sw(0o12632+o),(sw(0o12642+o)-32)//16,sw(0o12652+o),sw(0o12662+o),sw(0o12622+o))
    return ('T lev=%d px=%d row=%d idx=%d lives=%d score=%d gold=%d lk=%d mc=%d dx=%d an=%d et=%d e0=%s e1=%s map=%d'
      %(lev,sw(0o12556),(sw(0o12560)-32)//16,sw(0o12562),sw(0o42246),uw(0o42250),sw(0o12620),sb(0o12674),uw(0o12676),sw(0o12602),sw(0o12554),uw(0o12706),e(0),e(1),h))
m.steps=0
guard=0
while not m.halted:
    pc=m.r[7]
    if pc==0o2054: print(line())
    if pc in (0o2100,0o5136):
        if spos>=len(keys): break
        k=keys[spos]; spos+=1
        m.keys=[k] if k>=0 else []; m.kready=False
    m.step()
    guard+=1
    if guard>400_000_000: break
