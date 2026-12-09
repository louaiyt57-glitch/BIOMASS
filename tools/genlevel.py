import numpy as np, json, random
P='/home/claude/biomass_plan_v7/'
t=np.load(P+'plan7_tiles.npy').astype(np.uint8); d=json.load(open(P+'level_plan_v7.json'))
H,W=t.shape
t[t==3]=1
R={r['id']:r for r in d['rooms']}
ids=[r['id'] for r in d['rooms']]
def zone(y1): return 0 if y1<32 else 1 if y1<64 else 2 if y1<97 else 3
H_,S_,HV,DR,SP,EX,MU,EY,CO,EL,BA=range(11)
rnd=random.Random(7)
spawns=[]
def ground(room,kind,n,pad=3):
    r=R[room]
    for i in range(n):
        x=rnd.randint(r['x0']+pad,r['x1']-pad); spawns.append((kind,x,r['y1']+1,0,ids.index(room)))
def fly(room,kind,n,up=70):
    r=R[room]
    for i in range(n):
        x=rnd.randint(r['x0']+4,r['x1']-4); spawns.append((kind,x,r['y1']+1,up+rnd.randint(0,30),ids.index(room)))
mix={0:[(H_,.5),(S_,.3)],1:[(S_,.3),(HV,.15),(SP,.15)],2:[(EX,.4),(H_,.2)],3:[(HV,.2),(SP,.2),(EX,.25)]}
for r in d['rooms']:
    rid,ty=r['id'],r['type']; z=zone(r['y1']); w=r['x1']-r['x0']+1
    if ty=='S': ground(rid,H_,3)
    elif ty=='T':
        n=max(4,w//8)
        for k,f in mix[z]:
            ground(rid,k,max(1,round(n*f)))
        if z in(0,2): fly(rid,DR if z==0 else EY,max(1,w//30),80)
        ground(rid,BA,2)
    elif ty=='M': ground(rid,H_ if z<2 else EX,2,2)
    elif ty=='H': ground(rid,S_,2); ground(rid,H_,2); fly(rid,DR,1,80)
    elif ty=='C':
        n=max(6,w//7)
        ground(rid,S_,n//2); ground(rid,HV if z>0 else H_,max(1,n//4)); ground(rid,SP if z>0 else S_,n//4)
        fly(rid,DR if z<2 else EY,2,80); ground(rid,BA,3)
    elif ty=='V': ground(rid,S_ if z<2 else EX,2,2); fly(rid,DR if z<2 else EY,2,60)
    elif ty=='B':
        boss={'B1':EL,'B2':MU,'B3':CO}[rid]; up=90 if rid=='B3' else 0
        cx=(r['x0']+r['x1'])//2
        spawns.append((boss,cx+ (r['x1']-r['x0'])//5,r['y1']+1,up,ids.index(rid)))
        pass  # غرفة الزعيم: الزعيم وحده
    elif ty=='D': ground(rid,HV,2,2); ground(rid,BA,2,2)
# barrels near secret plugs
for rid in ('T1','T2','T5','V1','T6','V2'): ground(rid,BA,1)
# rle
flat=t.flatten(); runs=[]; i=0
while i<len(flat):
    j=i
    while j<len(flat) and flat[j]==flat[i] and j-i<16383: j+=1
    runs.append(((j-i)<<2)|int(flat[i])); i=j
# door -> sealed room
sealed=[]
for ri,rid in enumerate(ids):
    if R[rid]['type'] in 'CB': sealed.append(ri)
doors=[]
for (x,y0,y1,k) in d['doors']:
    sr=-1
    for ri in sealed:
        r=R[ids[ri]]
        if (x==r['x1']+1 or x==r['x0']-1) and y0>=r['y0'] and y1<=r['y1']: sr=ri
    doors.append((x,y0,y1,sr))
# exit shafts of boss rooms: sealed until boss dead
shafts=[]
for (a,b,c,e,k) in d['shafts']:
    if k=='zone':
        for rid in ('B1','B2'):
            r=R[rid]
            if r['x0']<=c and e<=r['x1'] and r['y1']+1==a: shafts.append((c,e,a,ids.index(rid)))
print('doors sealed',sum(1 for x in doors if x[3]>=0),'shaft seals',shafts,'spawns',len(spawns),'runs',len(runs))
o=open('/home/claude/biomass_v7/src/level.h','w')
o.write('// مولَّد آلياً من خطة المستوى v7 (tools/genlevel.py) - لا تعدّل يدوياً\n#pragma once\n#include <cstdint>\nnamespace bm {\n')
o.write('struct RoomDef { char type; int x0, y0, x1, y1, zone; };\nstruct DoorDef { int x, y0, y1, room; };\nstruct ShaftSeal { int x0, x1, y, room; };\nstruct SpawnDef { int kind, x, y, up, room; };\n')
o.write('static const RoomDef ROOMS[]={'+','.join("{'%s',%d,%d,%d,%d,%d}"%(R[i]['type'],R[i]['x0'],R[i]['y0'],R[i]['x1'],R[i]['y1'],zone(R[i]['y1'])) for i in ids)+'};\n')
o.write('static const char* const ROOM_ID[]={'+','.join('"%s"'%i for i in ids)+'};\nconstexpr int NROOMS=%d;\n'%len(ids))
o.write('static const DoorDef DOORS[]={'+','.join('{%d,%d,%d,%d}'%x for x in doors)+'};\nconstexpr int NDOORS=%d;\n'%len(doors))
o.write('static const ShaftSeal SEALS[]={'+','.join('{%d,%d,%d,%d}'%x for x in shafts)+'};\nconstexpr int NSEALS=%d;\n'%len(shafts))
o.write('static const SpawnDef SPAWNS[]={'+','.join('{%d,%d,%d,%d,%d}'%x for x in spawns)+'};\nconstexpr int NSPAWNS=%d;\n'%len(spawns))
o.write('static const uint16_t LEVEL_RLE[]={\n'+','.join(map(str,runs))+'};\nconstexpr int NRLE=%d;\n}\n'%len(runs))
