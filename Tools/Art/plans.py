"""
Four of the five libraries the host can choose from (IVMaps.h; the first one, L_Library, is in layout.py), in metres; x right, y down, like the minimap. Drawn first in Figma.
A line is a wall or a row of tall shelves with gaps in it: D doorway, B book cart to push over, W window to climb through.
python plans.py [abcd] checks them: everything reachable, distances, room for six computers. props.py models the walls, build_maps.py builds the maps.
"""
import heapq, json, math
from itertools import combinations
WID={'D':2.2,'B':2.2,'W':2.4}
class Plan:
    def __init__(s,key,name): s.key,s.name=key,name; s.rects=[]; s.marks=[]; s.labels=[]; s.runs=[]
    def line(s,vert,fixed,a,b,gaps=(),kind='shelf'):
        s.runs.append((vert,fixed,a,b,sorted(gaps),kind))
        t={'wall':.2,'shelf':.6}[kind]/2; cur=a
        for p,k in sorted(gaps)+[(None,None)]:
            end=b if p is None else p-WID[k]/2
            if end-cur>.05: s.rects.append((fixed-t,cur,fixed+t,end,kind) if vert else (cur,fixed-t,end,fixed+t,kind))
            if p is not None:
                if k!='D': s.marks.append([k,fixed if vert else p,p if vert else fixed,int(vert)])
                cur=p+WID[k]/2
    def h(s,y,a,b,g=(),kind='shelf'): s.line(0,y,a,b,g,kind)
    def v(s,x,a,b,g=(),kind='shelf'): s.line(1,x,a,b,g,kind)
    def solid(s,x0,y0,x1,y1): s.rects.append((x0,y0,x1,y1,'solid'))
    def mod(s,cx,cy,lines,turn=0,fx=1,fy=1):
        for vert,f,a,b,g in lines:
            sf,sa=(fx,fy) if vert else (fy,fx)
            f2=f*sf; pts=sorted((a*sa,b*sa)); g2=[(p*sa,k) for p,k in g]; vv=vert
            if turn: vv=1-vert          # transpose
            of,oa=(cx,cy) if vv else (cy,cx)
            s.line(vv,of+f2,oa+pts[0],oa+pts[1],[(oa+p,k) for p,k in g2])
ONE_ONE=[(0,-3,-4,4,[(0,'W')]),(1,-4,-3,3,[]),(0,3,-4,4,[(0,'B')]),(1,4,-3,0,[])]
DOUBLE11=[(1,-3,-3.2,3.2,[(1.7,'D')]),(1,3,-3.2,3.2,[(-1.7,'D')]),(0,0,-3,3,[(0,'W')]),(0,-3.2,-3,3,[(0,'B')]),(0,3.2,-3,3,[(0,'B')])]
SHED=[(0,-2.5,-5,5,[(-2.6,'W')]),(0,2.5,-5,5,[(2.6,'W')]),(1,0,-2.5,2.5,[(0,'B')])]
TWALL=[(0,0,-4,4,[(-2,'W')]),(1,.6,0,4,[])]
SB=[(0,0,-2.7,2.7,[(0,'B')])]
COURT=[(0,-3.6,-4.5,4.5,[(0,'B')]),(1,-4.5,-3.6,3.6,[(0,'B')]),(1,4.5,-3.6,3.6,[(0,'B')]),(0,3.6,-4.5,-1.6,[]),(0,3.6,1.6,4.5,[])]

def plan_a():
    p=Plan('A','中央大厅')
    p.h(15,22,38,[(30,'B')],'wall'); p.h(30,22,38,[(30,'D')],'wall')
    p.v(22,15,30,[(18.5,'W'),(26.5,'D')],'wall'); p.v(38,15,30,[(18.5,'D'),(26.5,'W')],'wall')
    p.h(22.5,25,35,[(30,'B')])
    p.mod(11,8.5,DOUBLE11); p.mod(49,8.5,ONE_ONE)
    p.mod(49,37,SHED); p.mod(9,21.5,TWALL,turn=1)
    for y,g in ((32.5,8),(35.8,13),(39.1,8)): p.h(y,4,17,[(g,'B')])
    p.mod(47,20.5,SB); p.mod(53.5,23.5,SB,turn=1); p.mod(46.5,26.8,SB)
    p.mod(30,7.5,SB); p.mod(30,37.5,TWALL,fx=-1)
    p.pcs=[(11,2.6),(49,8.5),(30,19),(15.6,24),(56.7,21),(5,42.3),(24,41.5),(41,40.5),(24.5,10)]
    p.chairs=[(16.8,4.5),(43.3,4.5),(34.5,27.5),(5,28),(41.5,31.5),(20.5,37),(55.5,31.5)]
    p.vents=[(3,14.5),(57,14.5),(33,42)]
    p.teacher=(27.5,27); p.students=[(3,4),(57,4),(57.3,42)]
    p.doors=[('正门',30,0,0),('侧门',30,45,0)]
    p.labels=[('两板一窗',11,13.2),('一板一窗',49,13),('中央大厅',26,17),('T 墙短窗',11.5,16.3),('书架排',10.5,30.8),('一板两窗',49,41.2),('三板区',49.8,18.7),('T 墙短窗',30,35.6)]
    return p
def plan_b():
    p=Plan('B','书街')
    # block 1: reading house
    p.h(6,6,18,[(9,'W')],'wall'); p.h(13,6,18,[(15,'B')],'wall'); p.v(6,6,13,[],'wall'); p.v(18,6,13,[(9.5,'D')],'wall')
    p.solid(24,6,28.9,13); p.solid(31.1,6,36,13); p.marks.append(['B',30,9.5,0])
    p.mod(48,9.5,SHED)
    p.mod(12,22.5,COURT)
    p.mod(30,22.5,DOUBLE11,turn=1)
    p.solid(42,18.5,54,21.2); p.solid(42,23.6,54,26.5); p.marks.append(['W',48,22.4,1])
    p.solid(6,32,10.9,39); p.solid(13.1,32,18,39); p.marks.append(['B',12,35.5,0])
    # block 8: hall
    p.h(32,24,36,[(33,'W')],'wall'); p.h(39,24,36,[(27,'W')],'wall'); p.v(24,32,39,[(35.5,'B')],'wall'); p.v(36,32,39,[(35.5,'D')],'wall')
    p.mod(48,35.5,ONE_ONE,fx=-1)
    p.mod(21,16,SB); p.mod(39,16.5,SB,turn=1); p.mod(39,29,SB); p.mod(21,29.2,SB,turn=1); p.mod(3,36,SB,turn=1)
    p.pcs=[(8,8.8),(33.5,3),(48,3.4),(12,22.5),(38,23.4),(56.8,22.5),(4,41.5),(30,35.5),(48,35.5)]
    p.chairs=[(21,8),(54.5,15.2),(3,17),(24.5,17.3),(56.8,29.5),(14.5,42),(41,41.8)]
    p.vents=[(39.5,8),(3,29.5),(39,36)]
    p.teacher=(30,16.3); p.students=[(3,3.5),(57,4),(56.5,42)]
    p.doors=[('正门',21,0,0),('侧门',39,45,0)]
    p.labels=[('阅览室',12,8.5),('巷子长板',30,4.8),('一板两窗',48,13.4),('四合院',12,28),('两板一窗',30,27),('书库长窗',48,17.3),('巷子长板',12,30.8),('放映厅',33.5,37.5),('一板一窗',48,40.2)]
    return p
def plan_c():
    p=Plan('C','长走廊')
    w='wall'
    p.h(20,0,60,[(4,'B'),(11,'W'),(19,'D'),(26,'W'),(34,'B'),(42,'D'),(49,'W'),(56,'B')],w)
    p.h(25,0,60,[(6,'D'),(16,'W'),(25,'B'),(34,'D'),(44,'W'),(54,'D')],w)
    p.v(15,0,20,[(5,'D'),(14,'W')],w); p.v(30,0,20,[(10,'B'),(17,'D')],w); p.v(45,0,20,[(6,'W'),(15,'D')],w)
    p.v(12,25,45,[(30,'D'),(40,'W')],w); p.v(30,25,45,[(29,'D'),(40,'B')],w); p.v(48,25,45,[(30,'W'),(40,'D')],w)
    p.v(30,20,25,[(22.5,'B')],w)
    for y,g in ((5,20),(9,25),(13,20)): p.h(y,17.5,27.5,[(g,'B')] if y!=9 else [])
    p.mod(21,35,DOUBLE11); p.mod(39,35.5,ONE_ONE,fy=-1)
    p.mod(37.5,6.5,SB); p.mod(38,13,SB,turn=1)
    p.mod(7.3,10,SB); p.mod(52.3,10.5,SB,turn=1); p.mod(6,35,TWALL,fx=-1); p.mod(54,34.5,TWALL)
    p.pcs=[(3,14),(28.4,3),(42.7,3),(56.5,10),(13.2,22.5),(50,22.5),(4,41.5),(26.3,42.7),(39,35.5)]
    p.chairs=[(9,5),(25,17),(41,16.5),(56,14.5),(14.8,33),(56.8,39.5),(45,29)]
    p.vents=[(12.8,17.5),(57.5,2.5),(33,42.5)]
    p.teacher=(27,22.5); p.students=[(3,3),(57,5.5),(3,28)]
    p.doors=[('正门',7.5,0,0),('侧门',54,45,0)]
    p.labels=[('前台',7.5,8),('书架排',22.5,3),('短板区',34.5,9.5),('档案室',55.5,7.5),('长走廊',20.5,22.5),('两板一窗',21,30.3),('一板一窗',39,40.4),('T 墙短窗',6,33.4),('T 墙短窗',54,32.9)]
    return p

def plan_d():
    p=Plan('D','九宫格'); w='wall'
    p.v(20,0,45,[(4,'W'),(11,'D'),(18.5,'D'),(26.5,'B'),(35,'D')],w)
    p.v(40,0,45,[(3,'D'),(11.5,'B'),(18,'D'),(26,'W'),(33,'D'),(41.5,'B')],w)
    p.h(15,0,60,[(5,'B'),(15,'D'),(24,'W'),(31,'D'),(55,'D')],w)
    p.h(30,0,60,[(4,'D'),(14,'W'),(25,'B'),(36,'D'),(46,'W'),(55,'D')],w)
    p.h(5,4,16,[(7,'B')]); p.h(10,4,16,[(13,'B')])
    p.mod(30,7.5,SB); p.mod(50,7.5,ONE_ONE); p.mod(10,21.5,TWALL,fx=-1); p.mod(30,22.5,DOUBLE11)
    p.mod(47.5,20,SB); p.mod(53.5,24.3,SB,turn=1); p.mod(10,37.5,SHED); p.mod(30,36.5,TWALL); p.mod(50,37.5,COURT)
    p.pcs=[(10,2.3),(25.5,3),(50,7.5),(6,26),(36.5,23.5),(57,20),(9,42.6),(34.5,42),(50,37.5)]
    p.chairs=[(3,12.5),(36.5,11),(57,12.5),(16.5,26.5),(43.5,27),(17,42.6),(57.3,34)]
    p.vents=[(36,3),(3,18),(3,42.3)]
    p.teacher=(24.3,20); p.students=[(3,3),(57,3),(57.3,42.3)]
    p.doors=[('正门',30,0,0),('侧门',30,45,0)]
    return p

PLANS={'A':plan_a,'B':plan_b,'C':plan_c,'D':plan_d}

G=.25; NX,NY=240,180; R=.4
def grid(p,closed):
    rs=[r[:4] for r in p.rects]
    for i in closed:
        k,x,y,v=p.marks[i][:4]; a=WID[k]/2; t=.25
        rs.append((x-t,y-a,x+t,y+a) if v else (x-a,y-t,x+a,y+t))
    b=bytearray(NX*NY)
    for j in range(NY):
        for i in range(NX):
            x,y=(i+.5)*G,(j+.5)*G
            if x<R or y<R or x>60-R or y>45-R: b[j*NX+i]=1
    for x0,y0,x1,y1 in rs:
        for j in range(max(0,int((y0-R)/G)),min(NY,int((y1+R)/G)+1)):
            for i in range(max(0,int((x0-R)/G)),min(NX,int((x1+R)/G)+1)):
                x,y=(i+.5)*G,(j+.5)*G
                if x0-R<x<x1+R and y0-R<y<y1+R: b[j*NX+i]=1
    return b
def cell(q): return min(NY-1,int(q[1]/G))*NX+min(NX-1,int(q[0]/G))
def flood(b,srcs,goal=None):
    d={}; h=[]
    for q in srcs:
        c=cell(q)
        if not b[c]: h.append((0,c)); d[c]=0
    heapq.heapify(h)
    N=[(dx+dy*NX,1.414 if dx and dy else 1,dx,dy*NX) for dx in(-1,0,1) for dy in(-1,0,1) if dx or dy]
    while h:
        w,c=heapq.heappop(h)
        if w>d[c]: continue
        if c==goal: return w*G
        for o,k,ox,oy in N:
            n=c+o
            if not b[n] and not b[c+ox] and not b[c+oy] and w+k<d.get(n,1e9): d[n]=w+k; heapq.heappush(h,(w+k,n))
    return None if goal is not None else d
def check(p):
    print('=====',p.key,p.name); W=[i for i,m in enumerate(p.marks) if m[0]=='W']; B=[i for i,m in enumerate(p.marks) if m[0]=='B']
    base=grid(p,W)
    for i,m in enumerate(p.marks):
        k,x,y,v=m[:4]; o=1.1
        a,c=((x-o,y),(x+o,y)) if v else ((x,y-o),(x,y+o))
        g=grid(p,W+([i] if k=='B' else []))
        bad=[q for q in (a,c) if g[cell(q)]]
        dist=flood(g,[a],cell(c)) if not bad else None
        m.append(round(dist,1) if dist else None)
    print('B',[ (m[1],m[2],m[4]) for m in p.marks if m[0]=='B']); print('W',[ (m[1],m[2],m[4]) for m in p.marks if m[0]=='W'])
    pts={'pc':p.pcs,'chair':p.chairs,'vent':p.vents,'T':[p.teacher],'S':p.students,'door':[(d[1],max(.8,min(44.2,d[2]))) for d in p.doors]}
    reach=flood(base,[p.teacher]); shut=flood(grid(p,W+B),[p.teacher])
    for n,l in pts.items():
        for i,q in enumerate(l):
            clear=min([math.hypot(max(r[0]-q[0],0,q[0]-r[2]),max(r[1]-q[1],0,q[1]-r[3])) for r in p.rects])
            near=min([math.dist(q,o) for n2,l2 in pts.items() for j,o in enumerate(l2) if (n2,j)!=(n,i)]+[math.dist(q,m[1:3]) for m in p.marks])
            f=[]
            if cell(q) not in reach: f.append('UNREACHABLE')
            if clear<.9: f.append(f'close to wall {clear:.1f}')
            if near<2.2: f.append(f'near other {near:.1f}')
            if f: print('  !',n,i+1,q,f)
    free=[c for c in range(NX*NY) if not base[c]]
    print('unreachable cells',sum(c not in reach for c in free),'| cut off when all boards are down',sum(c not in shut for c in free)*G*G,'m2')
    def spots(kinds): return [((x+s*.0+(s*1.1 if v else 0)),(y+(0 if v else s*1.1))) for k,x,y,v,*_ in p.marks if k in kinds for s in(-1,1)]
    e=flood(base,spots('BW')); c=flood(base,p.chairs)
    print('farthest from board/window %.1f m, from chair %.1f m'%(max(e.values())*G,max(c.values())*G))
    print('teacher->students',[round(reach[cell(s)]*G,1) for s in p.students],'doors apart',round(math.dist(p.doors[0][1:3],p.doors[1][1:3]),1))
    pos=lambda c:(round(c%NX*G,1),round(c//NX*G,1))
    for nm,dd in(('esc',e),('chair',c)):
        l=sorted(dd,key=lambda q:-dd[q]); out=[]
        for q in l:
            if dd[q]*G<(12 if nm=='esc' else 20) or len(out)>5: break
            if all(math.dist(pos(q),o[0])>5 for o in out): out.append((pos(q),round(dd[q]*G,1)))
        print('  far',nm,out)
    for dd in(14,): print('6-pc combos at',dd,sum(all(math.dist(a,b)>=dd for a,b in combinations(s,2)) for s in combinations(p.pcs,6)),[(p.pcs.index(a)+1,p.pcs.index(b)+1,round(math.dist(a,b),1)) for a,b in combinations(p.pcs,2) if math.dist(a,b)<dd])


# ------------------------------------------------------------------ what the builders need, in centimetres
def outer(p):
    """The four outside walls as (vertical, fixed, start, end, exits, side the room is on, windows)."""
    out=[]
    for vert,fixed,end,side in ((0,0,60,1),(0,45,60,-1),(1,0,45,1),(1,60,45,-1)):
        exits=[] if vert else [d[1] for d in p.doors if d[2]==fixed]
        met=[r[1] for r in p.runs if r[5]=='wall' and r[0]!=vert and r[2]<=fixed<=r[3]]
        n=round(end/5); spots=[(i+.5)*end/n for i in range(n)]
        out.append((vert,fixed*100,0,end*100,[e*100 for e in exits],side,[w*100 for w in spots if all(abs(w-e)>3.2 for e in exits) and all(abs(w-m)>1.5 for m in met)]))
    return out


def shelves(p):
    """Rows of shelves without overlapping corners: across keeps the corner, up-down stops at it."""
    across=[list(r[:4]) for r in p.rects if r[4]=='shelf' and r[2]-r[0]>r[3]-r[1]]
    down=[list(r[:4]) for r in p.rects if r[4]=='shelf' and r[2]-r[0]<=r[3]-r[1]]
    for v in down:
        for h in across:
            if v[0]<h[2]-.01 and h[0]<v[2]-.01 and v[1]<h[3]-.01 and h[1]<v[3]-.01:
                if h[0]>v[0]-.01 and h[0]<v[2]: h[0]=v[0]
                if h[2]<v[2]+.01 and h[2]>v[0]: h[2]=v[2]
                if h[1]<=v[1]<h[3]: v[1]=h[3]
                elif h[1]<v[3]<=h[3]: v[3]=h[1]
    return [[c*100 for c in r] for r in across+down if min(r[2]-r[0],r[3]-r[1])>.05]


if __name__=='__main__':
    import sys
    for k,f in PLANS.items():
        if len(sys.argv)<2 or k.lower() in sys.argv[1].lower(): check(f())
