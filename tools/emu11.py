import sys
D=open('/mnt/user-data/uploads/LAND.SAV','rb').read()
class M:
    def __init__(s):
        s.m=bytearray(65536); s.m[:len(D)]=D
        s.r=[0]*8; s.r[7]=0o512; s.r[6]=0o1000
        s.N=s.Z=s.V=s.C=0
        s.vram=bytearray(0x10000); s.vaddr=0
        s.keys=[]; s.halted=False; s.steps=0
        s.on_kbd_poll=None
        s.vwrites=0; s.kbuf=0; s.kready=False
    # memory access
    def rb(s,a):
        a&=0xffff
        if a>=0o160000: return s.io_r(a,1)
        return s.m[a]
    def rw(s,a):
        a&=0xffff
        if a>=0o160000: return s.io_r(a,2)
        return s.m[a]|(s.m[a+1]<<8)
    def wb(s,a,v):
        a&=0xffff; v&=0xff
        if a>=0o160000: return s.io_w(a,v,1)
        s.m[a]=v
    def ww(s,a,v):
        a&=0xffff; v&=0xffff
        if a>=0o160000: return s.io_w(a,v,2)
        s.m[a]=v&255; s.m[a+1]=v>>8
    def io_r(s,a,n):
        if a==0o177560:
            if not s.kready and s.keys:
                s.kbuf=s.keys.pop(0); s.kready=True
            return 0o200 if s.kready else 0
        if a==0o177562:
            if not s.kready and s.keys:
                s.kbuf=s.keys.pop(0)
            s.kready=False
            return s.kbuf
        if a==0o177564: return 0o200
        if a in (0o176674,): return 0o200
        if a==0o176640: return s.vaddr
        if a==0o176642: return s.vram[s.vaddr&0xffff]
        return 0
    def io_w(s,a,v,n):
        if a==0o176640: s.vaddr=v&0xffff
        elif a==0o176642:
            s.vram[s.vaddr&0xffff]=v&0xff; s.vwrites+=1
        elif a==0o177566:
            if v==0o14: s.vram=bytearray(0x10000)   # form feed clears (assumption)
    # operand
    def ea(s,mode,reg,n):
        r=s.r
        if mode==0: return ('r',reg)
        if mode==1: return ('m',r[reg])
        if mode==2:
            a=r[reg]; inc=2 if (n==2 or reg>=6) else 1; r[reg]=(a+inc)&0xffff; return ('m',a)
        if mode==3:
            a=r[reg]; r[reg]=(a+2)&0xffff; return ('m',s.rw(a))
        if mode==4:
            inc=2 if (n==2 or reg>=6) else 1; r[reg]=(r[reg]-inc)&0xffff; return ('m',r[reg])
        if mode==5:
            r[reg]=(r[reg]-2)&0xffff; return ('m',s.rw(r[reg]))
        if mode==6:
            x=s.rw(r[7]); r[7]=(r[7]+2)&0xffff; return ('m',(r[reg]+x)&0xffff)
        if mode==7:
            x=s.rw(r[7]); r[7]=(r[7]+2)&0xffff; return ('m',s.rw((r[reg]+x)&0xffff))
    def get(s,e,n):
        if e[0]=='r': return s.r[e[1]]&(0xff if n==1 else 0xffff)
        return s.rb(e[1]) if n==1 else s.rw(e[1])
    def put(s,e,v,n):
        if e[0]=='r':
            if n==1: s.r[e[1]]=(s.r[e[1]]&0xff00)|(v&0xff)
            else: s.r[e[1]]=v&0xffff
        else:
            if n==1: s.wb(e[1],v)
            else: s.ww(e[1],v)
    def putmov(s,e,v,n):
        if e[0]=='r' and n==1: s.r[e[1]]=(v&0xff)|(0xff00 if v&0x80 else 0)
        else: s.put(e,v,n)
    def nz(s,v,n):
        m=0x80 if n==1 else 0x8000; mk=0xff if n==1 else 0xffff
        s.N=1 if v&m else 0; s.Z=1 if (v&mk)==0 else 0
    def step(s):
        r=s.r; pc=r[7]; w=s.rw(pc); r[7]=(pc+2)&0xffff; s.steps+=1
        op=w>>12; b=1 if w&0x8000 else 0; n=1 if b else 2
        if op in (1,2,3,4,5) or (op in (9,10,11,12,13)):
            sm=(w>>9)&7; sr=(w>>6)&7; dm=(w>>3)&7; dr=w&7
            base=op&7
            se=s.ea(sm,sr,n); sv=s.get(se,n)
            if base==1:
                de=s.ea(dm,dr,n); s.putmov(de,sv,n); s.nz(sv,n); s.V=0; return
            de=s.ea(dm,dr,n); dv=s.get(de,n)
            mk=0xff if n==1 else 0xffff; sg=0x80 if n==1 else 0x8000
            if base==2:
                res=(sv-dv)&mk; s.nz(res,n); s.C=1 if sv<dv else 0
                s.V=1 if ((sv^dv)&sg) and ((sv^res)&sg) else 0
            elif base==3: s.nz(sv&dv,n); s.V=0
            elif base==4: v=dv&~sv&mk; s.put(de,v,n); s.nz(v,n); s.V=0
            elif base==5: v=(dv|sv)&mk; s.put(de,v,n); s.nz(v,n); s.V=0
        elif op==6 or op==14:
            sm=(w>>9)&7; sr=(w>>6)&7; dm=(w>>3)&7; dr=w&7
            se=s.ea(sm,sr,2); sv=s.get(se,2); de=s.ea(dm,dr,2); dv=s.get(de,2)
            if op==6:
                res=sv+dv; s.C=1 if res>0xffff else 0; res&=0xffff
                s.V=1 if (not((sv^dv)&0x8000)) and ((sv^res)&0x8000) else 0
            else:
                res=(dv-sv)&0xffff; s.C=1 if dv<sv else 0
                s.V=1 if ((sv^dv)&0x8000) and ((dv^res)&0x8000) else 0
            s.put(de,res,2); s.nz(res,2)
        elif (w&0o177000)==0o004000:
            reg=(w>>6)&7; e=s.ea((w>>3)&7,w&7,2); tgt=e[1] if e[0]=='m' else 0
            r[6]=(r[6]-2)&0xffff; s.ww(r[6],r[reg]); r[reg]=r[7]; r[7]=tgt
        elif (w&0o177000)==0o077000:
            reg=(w>>6)&7; r[reg]=(r[reg]-1)&0xffff
            if r[reg]: r[7]=(r[7]-2*(w&63))&0xffff
        elif (w&0o177000)==0o070000:
            reg=(w>>6)&7; e=s.ea((w>>3)&7,w&7,2); sv=s.get(e,2); a=r[reg]
            a=a-65536 if a&0x8000 else a; sv=sv-65536 if sv&0x8000 else sv; p=a*sv&0xffffffff
            if reg&1==0: r[reg]=(p>>16)&0xffff; r[reg|1]=p&0xffff
            else: r[reg]=p&0xffff
            s.N=1 if p&0x80000000 else 0; s.Z=1 if p==0 else 0; s.C=0
        elif (w&0o177000)==0o072000:
            reg=(w>>6)&7; e=s.ea((w>>3)&7,w&7,2); sh=s.get(e,2)&63; v=r[reg]
            if sh&32: sh=64-sh; s.C=(v>>(sh-1))&1; v=(v>>sh) | ((0xffff<<(16-sh))&0xffff if v&0x8000 else 0)
            elif sh: s.C=(v>>(16-sh))&1; v=(v<<sh)&0xffff
            r[reg]=v; s.nz(v,2)
        elif (w&0o177700)==0o000100:
            e=s.ea((w>>3)&7,w&7,2); r[7]=e[1]
        elif (w&0o177770)==0o000200:
            reg=w&7; r[7]=r[reg]; r[reg]=s.rw(r[6]); r[6]=(r[6]+2)&0xffff
        elif (w&0o177700)==0o000300:
            e=s.ea((w>>3)&7,w&7,2); v=s.get(e,2); v=((v&255)<<8)|(v>>8); s.put(e,v,2); s.N=1 if v&0x80 else 0; s.Z=1 if (v&255)==0 else 0; s.C=s.V=0
        elif (w&0o077700)>=0o005000 and (w&0o077700)<=0o006700 and ((w&0o077700)>>6) in range(0o50,0o70):
            k=(w&0o077700)>>6; e=s.ea((w>>3)&7,w&7,n); v=s.get(e,n)
            mk=0xff if n==1 else 0xffff; sg=0x80 if n==1 else 0x8000
            if k==0o50: res=0; s.V=0
            elif k==0o51: res=(~v)&mk; s.C=1; s.V=0
            elif k==0o52: res=(v+1)&mk; s.V=1 if v==sg-1 else 0
            elif k==0o53: res=(v-1)&mk; s.V=1 if v==sg else 0
            elif k==0o54: res=(-v)&mk; s.V=1 if res==sg else 0; s.C=0 if res==0 else 1
            elif k==0o55: res=(v+s.C)&mk; s.V=1 if (v==sg-1 and s.C) else 0; s.C=1 if (v==mk and s.C) else 0
            elif k==0o56: res=(v-s.C)&mk; s.V=1 if (v==sg and s.C) else 0; s.C=1 if (v==0 and s.C) else 0
            elif k==0o57: res=v; s.V=0; s.C=0
            elif k==0o60: res=(v>>1)|(s.C*sg); s.C=v&1; res&=mk; s.V=s.N^s.C if False else 0
            elif k==0o61: c=1 if v&sg else 0; res=((v<<1)|s.C)&mk; s.C=c
            elif k==0o62: c=v&1; res=(v>>1)|(v&sg); s.C=c
            elif k==0o63: c=1 if v&sg else 0; res=(v<<1)&mk; s.C=c
            elif k==0o67: res=mk if s.N else 0
            else: raise Exception('sgl %o'%k)
            if k not in (0o57,): s.put(e,res,n)
            s.nz(res,n)
            if k in (0o60,0o61,0o62,0o63): s.V=s.N^s.C
        elif (w&0o177400) in (0o000400,0o001000,0o001400,0o002000,0o002400,0o003000,0o003400,0o100000,0o100400,0o101000,0o101400,0o102000,0o102400,0o103000,0o103400):
            c=w&0o177400; off=w&255; off=off-256 if off>127 else off
            N,Z,V,C=s.N,s.Z,s.V,s.C
            t={0o000400:1,0o001000:not Z,0o001400:Z,0o002000:not(N^V),0o002400:N^V,0o003000:not(Z or (N^V)),0o003400:Z or (N^V),
               0o100000:not N,0o100400:N,0o101000:not(C or Z),0o101400:C or Z,0o102000:not V,0o102400:V,0o103000:not C,0o103400:C}[c]
            if t: r[7]=(r[7]+2*off)&0xffff
        elif w==0o000240: pass
        elif w in (0o000241,0o000242,0o000244,0o000250,0o000257,0o000261,0o000262,0o000264,0o000270,0o000277):
            set_=bool(w&0o20)
            if w&1: s.C=int(set_)
            if w&2: s.V=int(set_)
            if w&4: s.Z=int(set_)
            if w&8: s.N=int(set_)
        elif (w&0o177400)==0o104000:
            if (w&255)==0o350: s.halted=True
            else: raise Exception('emt %o at %o'%(w&255,pc))
        elif w==0: s.halted=True
        else: raise Exception('unimpl %06o at %06o'%(w,pc))
    def run(s,maxsteps,stop_pc=None,pcs=None):
        n=0
        while not s.halted and n<maxsteps:
            if stop_pc is not None and s.r[7]==stop_pc: return 'stop'
            s.step(); n+=1
        return 'done'
    def fb(s):
        # 640x288 bitmap from vram: addr = 0o100017 + y*80 + x/8
        base=0o100017
        rows=[]
        for y in range(288):
            row=[]
            for xb in range(80):
                row.append(s.vram[(base+y*80+xb)&0xffff])
            rows.append(row)
        return rows
def save_png(rows,fn,scale=1,invert=False,lsb_first=True):
    from PIL import Image
    h=len(rows); w=len(rows[0])*8
    im=Image.new('1',(w,h))
    px=im.load()
    for y,row in enumerate(rows):
        for xb,v in enumerate(row):
            for b in range(8):
                bit=(v>>b)&1 if lsb_first else (v>>(7-b))&1
                px[xb*8+b,y]=0 if (bit^invert) else 1
    if scale!=1: im=im.resize((w*scale,h*scale))
    im.save(fn)
if __name__=='__main__':
    m=M()
    r=m.run(3_000_000,stop_pc=0o1566)
    print(r,oct(m.r[7]),m.steps,m.vwrites)
    save_png(m.fb(),'/home/claude/title.png',invert=False)
