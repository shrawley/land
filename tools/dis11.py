import struct,sys
D=open('/mnt/user-data/uploads/LAND.SAV','rb').read()
def W(a): return D[a]|(D[a+1]<<8) if a+1<len(D) else 0
REG=['r0','r1','r2','r3','r4','r5','sp','pc']
def ea(mode,reg,pc,ext):
    # returns (text,newpc); ext = list fetcher
    r=REG[reg]
    if mode==0: return r,pc
    if mode==1: return '(%s)'%r,pc
    if mode==2:
        if reg==7: v=W(pc); return '#%o'%v,pc+2
        return '(%s)+'%r,pc
    if mode==3:
        if reg==7: v=W(pc); return '@#%o'%v,pc+2
        return '@(%s)+'%r,pc
    if mode==4: return '-(%s)'%r,pc
    if mode==5: return '@-(%s)'%r,pc
    if mode==6:
        v=W(pc); 
        if reg==7: return '%o'%((pc+2+v)&0xffff),pc+2
        s=v-65536 if v>=32768 else v
        return '%s(%s)'%(('-%o'%-s) if s<0 else '%o'%s,r),pc+2
    if mode==7:
        v=W(pc)
        if reg==7: return '@%o'%((pc+2+v)&0xffff),pc+2
        s=v-65536 if v>=32768 else v
        return '@%s(%s)'%(('-%o'%-s) if s<0 else '%o'%s,r),pc+2
dbl={1:'mov',2:'cmp',3:'bit',4:'bic',5:'bis',6:'add'}
dblb={1:'movb',2:'cmpb',3:'bitb',4:'bicb',5:'bisb',6:'sub'}
sgl={0o50:'clr',0o51:'com',0o52:'inc',0o53:'dec',0o54:'neg',0o55:'adc',0o56:'sbc',0o57:'tst',0o60:'ror',0o61:'rol',0o62:'asr',0o63:'asl',0o64:'mark',0o65:'mfpi',0o66:'mtpi',0o67:'sxt'}
br={0o000400:'br',0o001000:'bne',0o001400:'beq',0o002000:'bge',0o002400:'blt',0o003000:'bgt',0o003400:'ble',0o100000:'bpl',0o100400:'bmi',0o101000:'bhi',0o101400:'blos',0o102000:'bvc',0o102400:'bvs',0o103000:'bcc',0o103400:'bcs'}
def dis(pc):
    w=W(pc); s=pc; pc+=2
    op=w>>12
    if op in (1,2,3,4,5,6) or op in (0o11,0o12,0o13,0o14,0o15,0o16):
        t=dbl[op] if op<7 else dblb[op&7]
        if op==0o16: t='sub'
        a,pc=ea((w>>9)&7,(w>>6)&7,pc,0); b,pc=ea((w>>3)&7,w&7,pc,0)
        return '%s %s,%s'%(t,a,b),pc
    top=w>>6
    if (w&0o177000)==0o004000:
        b,pc=ea((w>>3)&7,w&7,pc,0); return 'jsr %s,%s'%(REG[(w>>6)&7],b),pc
    if (w&0o177000) in (0o070000,0o071000,0o072000,0o073000,0o074000,0o077000):
        n={0o070000:'mul',0o071000:'div',0o072000:'ash',0o073000:'ashc',0o074000:'xor'}.get(w&0o177000)
        if (w&0o177000)==0o077000:
            off=w&63; return 'sob %s,%o'%(REG[(w>>6)&7],(pc-2*off)&0xffff),pc
        b,pc=ea((w>>3)&7,w&7,pc,0); return '%s %s,%s'%(n,b,REG[(w>>6)&7]) if n!='xor' else 'xor %s,%s'%(REG[(w>>6)&7],b),pc
    if (w&0o177700)==0o000100: b,pc=ea((w>>3)&7,w&7,pc,0); return 'jmp '+b,pc
    if (w&0o177700)==0o000300: b,pc=ea((w>>3)&7,w&7,pc,0); return 'swab '+b,pc
    if (w&0o177700)>=0o005000 and (w&0o177700)<=0o006700 :
        k=(w&0o177700)>>6
        if k in sgl: b,pc=ea((w>>3)&7,w&7,pc,0); return sgl[k]+' '+b,pc
    if (w&0o177700)>=0o105000 and (w&0o177700)<=0o106700:
        k=((w&0o177700)>>6)&0o77|0o0
        k=(w&0o77700)>>6
        if k in sgl and sgl[k] not in ('mark','sxt','mfpi','mtpi'): b,pc=ea((w>>3)&7,w&7,pc,0); return sgl[k]+'b '+b,pc
    hi=w>>8
    if (w&0o100377)==w or True:
        k=(w>>8)<<0
        for code,name in br.items():
            if (w&0o177400)==code:
                off=w&255; off=off-256 if off>127 else off
                return '%s %o'%(name,(pc+2*off)&0xffff),pc
    sp={0:'halt',1:'wait',2:'rti',3:'bpt',4:'iot',5:'reset',6:'rtt',0o240:'nop',0o241:'clc',0o242:'clv',0o244:'clz',0o250:'cln',0o257:'ccc',0o261:'sec',0o262:'sev',0o264:'sez',0o270:'sen',0o277:'scc'}
    if w in sp: return sp[w],pc
    if (w&0o177770)==0o000200: return 'rts '+REG[w&7],pc
    if (w&0o177400)==0o104000: return 'emt %o'%(w&255),pc
    if (w&0o177400)==0o104400: return 'trap %o'%(w&255),pc
    return '.word %o'%w,pc
if __name__=='__main__':
    a=int(sys.argv[1],8); b=int(sys.argv[2],8)
    pc=a
    while pc<b:
        t,n=dis(pc)
        print('%06o: %-24s %s'%(pc,' '.join('%06o'%W(x) for x in range(pc,n,2)),t))
        pc=n
