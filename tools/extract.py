#!/usr/bin/env python3
"""
extract.py  -  asset extractor for LAND.SAV (PDP-11 / RT-11 .SAV, Electronika-class machine with a
640x288 1bpp memory-mapped display at 176640/176642).

Usage:  python3 extract.py LAND.SAV OUTDIR

Writes:
  OUTDIR/assets/levels/levelNN.txt     11 levels in PLAY order (50x16 tiles each)
  OUTDIR/assets/sprites/<name>.png     every sprite (4x zoom)   + sprites_sheet.png
  OUTDIR/assets/intro_640x288.png      exact title screen as rendered by the original code
  OUTDIR/assets/intro_cga_640x200.png  same, OR-downscaled to CGA height
  OUTDIR/assets/sprites.json           sprite catalogue (address, size, mode)
  OUTDIR/src/assets.c, assets.h        C data (sprites in CGA bit order: MSB = leftmost pixel)
"""
import sys, os, json
here=os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0,here)
from PIL import Image

sav=open(sys.argv[1],'rb').read()
out=sys.argv[2]
for d in ('assets/levels','assets/sprites','src'): os.makedirs(os.path.join(out,d),exist_ok=True)

# ---------------------------------------------------------------- levels
LEVEL_BASE=0x15c8; LW=50; LH=16; NLEV=11
levels_file=[sav[LEVEL_BASE+i*LW*LH:LEVEL_BASE+(i+1)*LW*LH] for i in range(NLEV)]
# the game starts at the LAST level in memory (ptr=0o32410) and walks downwards
levels_play=list(reversed(levels_file))
for n,l in enumerate(levels_play):
    with open(os.path.join(out,'assets/levels/level%02d.txt'%(n+1)),'w') as f:
        for r in range(LH): f.write(l[r*LW:(r+1)*LW].decode('latin1')+'\n')

# ---------------------------------------------------------------- sprites
o=lambda s:int(s,8)
SP=[]   # name, addr, w(bytes), h(rows), mode
def add(name,addr,w,h,mode): SP.append((name,o(addr),w,h,mode))
add('tile_wall',   '37030',1,16,'opaque')   # '#'
add('tile_brick',  '42201',1,16,'opaque')   # 'M'
for i,a in enumerate(('37050','37070','37110','37130')): add('tile_lava%d'%i,a,1,16,'opaque')  # '{|}~'
add('tile_ladder_l','37310',1,16,'opaque')  # '['
add('tile_ladder_r','37330',1,16,'opaque')  # ']'
add('tile_gold',   '42221',1,16,'opaque')   # 'H'
add('tile_dirt',   '41541',1,16,'opaque')   # '-'  (diggable)
for i,a in zip((4,3,2,1),('41641','41621','41601','41561')): add('tile_regrow%d'%i,a,1,16,'opaque')
add('tile_door_l', '41661',1,16,'opaque')   # '('
add('tile_door_r', '41701',1,16,'opaque')   # ')'
add('beam',        '41721',1,16,'overlay')
add('logo_brick',  '37350',1,10,'opaque')
for d in range(10): add('digit%d'%d,'%o'%(o('36330')+0o20*d),1,16,'opaque')
add('plr_stand',   '41101',2,16,'overlay')
add('plr_idle1',   '41201',2,16,'overlay')
add('plr_idle3',   '41141',2,16,'overlay')
add('plr_climb0',  '40741',2,16,'overlay')
add('plr_climb1',  '41041',2,16,'overlay')
for i,a in enumerate(('40141','40041','37741','37641','37541')): add('plr_left%d'%i,a,2,16,'overlay')
for i,a in enumerate(('40641','40541','40441','40341','40241')): add('plr_right%d'%i,a,2,16,'overlay')
for i,a in enumerate(('41241','41301','41341')): add('plr_digr%d'%i,a,2,16,'overlay')
for i,a in enumerate(('41401','41441','41501')): add('plr_digl%d'%i,a,2,16,'overlay')
add('enm_climb0',  '40701',2,16,'overlay')
add('enm_climb1',  '41001',2,16,'overlay')
for i,a in enumerate(('40101','40001','37701','37601','37501')): add('enm_left%d'%i,a,2,16,'overlay')
for i,a in enumerate(('40601','40501','40401','40301','40201')): add('enm_right%d'%i,a,2,16,'overlay')
for i,a in enumerate(('37150','37210','37250')): add('boom%d'%i,a,2,16,'opaque')
add('txt_press',   '35550',4,16,'opaque')
add('txt_key',     '35650',4,16,'opaque')
add('txt_score',   '35750',4,16,'opaque')
add('txt_colon',   '36050',2,16,'opaque')
add('txt_attem',   '36110',4,16,'opaque')
add('txt_pts',     '36210',5,16,'opaque')
add('txt_your',    '41741',4,16,'opaque')
add('txt_rang',    '42041',4,16,'opaque')
add('txt_e',       '42141',2,16,'opaque')

def bits(addr,w,h):
    """rows of ints, one per scanline; PDP video: bit0 = leftmost pixel; sprite bit 1 = lit pixel"""
    rows=[]
    for r in range(h):
        row=[]
        for b in range(w):
            v=sav[addr+r*w+b]
            row+= [(v>>k)&1 for k in range(8)]
        rows.append(row)
    return rows
def rev8(v): return int('{:08b}'.format(v)[::-1],2)

cat=[]
imgs=[]
for name,a,w,h,mode in SP:
    px=bits(a,w,h)
    im=Image.new('1',(w*8,h)); p=im.load()
    for y in range(h):
        for x in range(w*8): p[x,y]=1 if px[y][x] else 0
    im.resize((w*8*4,h*4),Image.NEAREST).save(os.path.join(out,'assets/sprites/%s.png'%name))
    imgs.append((name,im)); cat.append(dict(name=name,addr=oct(a),w_bytes=w,h=h,mode=mode))
json.dump(cat,open(os.path.join(out,'assets/sprites.json'),'w'),indent=1)
# contact sheet
cols=8; cw=4*8*4+8; chh=16*4+8
rowsn=(len(imgs)+cols-1)//cols
sheet=Image.new('L',(cols*(40*4+8),rowsn*chh),40)
for i,(n,im) in enumerate(imgs):
    z=im.convert('L').resize((im.width*4,im.height*4),Image.NEAREST)
    sheet.paste(z,((i%cols)*(40*4+8)+4,(i//cols)*chh+4))
sheet.save(os.path.join(out,'assets/sprites_sheet.png'))

# ---------------------------------------------------------------- intro image via emulator
from emu11 import M
m=M(); m.run(20_000_000,stop_pc=0o1416)       # title fully drawn, waiting for key
fb=m.fb()
def to_img(fb):
    im=Image.new('1',(640,len(fb))); p=im.load()
    for y,row in enumerate(fb):
        for xb,v in enumerate(row):
            for b in range(8): p[xb*8+b,y]=1 if not (v>>b)&1 else 0   # fb bit 0 == lit
    return im
intro=to_img(fb); intro.save(os.path.join(out,'assets/intro_640x288.png'))
# OR-downscale 288 -> 200 rows (keeps thin lines)
src=intro.load(); dst=Image.new('1',(640,200)); dp=dst.load()
for y in range(200):
    y0=y*288//200; y1=max(y0+1,(y+1)*288//200)
    for x in range(640):
        dp[x,y]=1 if any(src[x,yy] for yy in range(y0,y1)) else 0
dst.save(os.path.join(out,'assets/intro_cga_640x200.png'))
# logo letter glyphs (8x16, MSB = left), from the data the title code walks
LETTER_ADDR=[o(x) for x in ('37361','37401','37421','37441','37461')]
letters=[list(sav[a:a+16]) for a in LETTER_ADDR]

# ---------------------------------------------------------------- C output
H=open(os.path.join(out,'src/assets.h'),'w'); C=open(os.path.join(out,'src/assets.c'),'w')
H.write('/* generated by tools/extract.py - do not edit */\n#ifndef ASSETS_H\n#define ASSETS_H\n')
H.write('#define NUM_LEVELS %d\n#define LEVEL_W %d\n#define LEVEL_H %d\n'%(NLEV,LW,LH))
H.write('extern const unsigned char level_data[NUM_LEVELS][LEVEL_W*LEVEL_H];\n')
H.write('extern const unsigned char logo_glyph[5][16];\n')
C.write('/* generated by tools/extract.py - do not edit */\n#include "assets.h"\n')
C.write('const unsigned char level_data[NUM_LEVELS][LEVEL_W*LEVEL_H]={\n')
for n,l in enumerate(levels_play):
    C.write('/* level %d */{\n'%(n+1))
    for r in range(LH):
        C.write('  '+','.join('%d'%b for b in l[r*LW:(r+1)*LW])+',\n')
    C.write('},\n')
C.write('};\n')
C.write('const unsigned char logo_glyph[5][16]={\n')
for g in letters: C.write('  {'+','.join('0x%02X'%b for b in g)+'},\n')
C.write('};\n')
for name,a,w,h,mode in SP:
    data=[rev8(sav[a+i]) for i in range(w*h)]       # convert to MSB-left
    H.write('#define SPR_%s_W %d\n#define SPR_%s_H %d\nextern const unsigned char spr_%s[%d];\n'%(name.upper(),w,name.upper(),h,name,w*h))
    C.write('const unsigned char spr_%s[%d]={%s};\n'%(name,w*h,','.join('0x%02X'%b for b in data)))
H.write('#endif\n')
print('extracted %d sprites, %d levels'%(len(SP),NLEV))
