"""Independent support-conscious enclosure, mm; original electronics are read only.

Run python src/regenerate.py from the mechanical directory.
The earlier enclosure generators are deliberately not imported.
"""
from pathlib import Path
import sys, json, hashlib, math
import numpy as np
from build123d import (Box, Cylinder, Align, Pos, Rot, Plane, Polygon,
    RectangleRounded, SlotOverall, extrude, Part, Compound, import_brep,
    export_brep, export_stl, export_step, loft, Color)

HERE=Path(__file__).resolve().parent
ROOT=HERE.parent
OUT=ROOT/'generated'
VARIANTS={'SHORT':-.15,'NOMINAL':0.,'LONG':.15}
_inputs=json.loads((HERE/'config/mechanical_inputs.json').read_text(encoding='utf-8'))
DATA={'nodes':{int(k):v for k,v in _inputs['nodes'].items()}}
P=dict(x0=-8.,x1=122.,y0=-12.,y1=94.,wall=2.4,bottom=-8.,floor=-5.6,
       seam=29.6,roof0=29.8,roof1=32.2,radius=7.,pilot=1.9,
       snap_L=42.,snap_t=1.6,snap_h=8.,snap_gap=5.4,
       hook_projection=3.2,hook_z=27.2,catch_z=27.8)
STATIONS=[(3.,-8.8,1),(71.,-8.8,1),(3.,90.8,-1),(118.8,44.,2)]
KY_MOUNT_Z_OFFSET=-1.2

def one(sh):return sh if hasattr(sh,'wrapped') else Part(sh)
def box(x0,x1,y0,y1,z0,z1):
    assert x1>x0 and y1>y0 and z1>z0,(x0,x1,y0,y1,z0,z1)
    return Pos(x0,y0,z0)*Box(x1-x0,y1-y0,z1-z0,align=(Align.MIN,)*3)
def cyl(x,y,z0,z1,d):return Pos(x,y,z0)*Cylinder(d/2,z1-z0,align=(Align.CENTER,Align.CENTER,Align.MIN))
def ycyl(x,z,y0,y1,d):return Pos(x,y0,z)*extrude(Plane.XZ*__import__('build123d').Circle(d/2),amount=y1-y0,dir=(0,1,0))
def rounded(x0,x1,y0,y1,r,z0,z1):return Pos((x0+x1)/2,(y0+y1)/2,z0)*extrude(RectangleRounded(x1-x0,y1-y0,r),amount=z1-z0)
def slot(x0,x1,y,w,z0,z1):return Pos((x0+x1)/2,y,z0)*extrude(SlotOverall(x1-x0,w),amount=z1-z0)
def yz(x0,x1,pts):return Pos(x0,0,0)*extrude(Plane.YZ*Polygon(*pts,align=None),amount=x1-x0,dir=(1,0,0))
def tapered(x0,x1,y0,y1,z0,z1,ix=0.,iy=0.):
    a=Pos((x0+x1)/2,(y0+y1)/2,z0)*__import__('build123d').Rectangle(x1-x0-2*ix,y1-y0-2*iy)
    b=Pos((x0+x1)/2,(y0+y1)/2,z1)*__import__('build123d').Rectangle(x1-x0,y1-y0)
    return loft([a,b],ruled=True)
def bounds(sh):
    b=sh.bounding_box();return {k:[float(v) for v in getattr(b,k)] for k in ('min','max','size')}
def local(sh,st):
    x,y,s=st
    if s==2:return Pos(x,y,0)*Rot(Z=90)*sh
    return Pos(x,y,0)*(sh if s==1 else sh.mirror(Plane.XZ))
def station_point(st,u,v,z):
    x,y,s=st
    return (x-v,y+u,z) if s==2 else (x+u,y+s*v,z)
def dump(name,data): (OUT/'checks'/name).write_text(json.dumps(data,indent=2,ensure_ascii=False),encoding='utf-8')

def holes():
    return [dict(board=name,x=c['axis_position'][0],y=c['axis_position'][1],z=-t)
        for name,i,t in (('carrier',16,1.6),('pi',1537,1.5))
        for c in DATA['nodes'][i]['cylinders_source'] if abs(c['radius']-1.35)<1e-6]

def ky_mount_axes():
    for cylinder in DATA['nodes'][84]['cylinders_source']:
        if abs(cylinder['radius']-1.25)<1e-6:
            x,_,z=cylinder['axis_position']
            yield x,z+KY_MOUNT_Z_OFFSET

def ky_backing():
    # Single KY load-bearing card, 2.4 mm lower web, 4 mm upper web.
    bracket=box(-3.5,46.5,72.00028,76.00028,9.,29.2)
    bracket=one(bracket-box(1.,40.,71.9,73.60028,8.9,15.2))
    for x,z in ky_mount_axes():
        bracket=one(bracket-ycyl(x,z,71.5,76.1,P['pilot']))
    return bracket


def snap(st,delta=0.):
    """In-plane roof leaf. Hook end follows cubic beam screening shape.

    Shape is the linear cantilever solution with a point load 2 mm before the
    free end; it is linear beyond the contact position.
    """
    L=P['snap_L'];a=L-2
    def shift(x):
        if x<=a:return delta*x*x*(3*a-x)/(2*a**3)
        return delta*(1+3*(x-a)/(2*a))
    xs=np.linspace(0,L,49)
    pts=[(x,shift(x)) for x in xs]+[(x,shift(x)+P['snap_t']) for x in reversed(xs)]
    beam=Pos(0,0,P['roof1']-P['snap_h'])*extrude(Polygon(*pts,align=None),amount=P['snap_h'])
    sec=[]
    for x in (L-4,L-2,L):
        d=shift(x)
        # Double 45-degree cam: printable roof-down; no vertical release shoulder.
        peak=P['hook_z'];proj=P['hook_projection']
        poly=[(d,P['roof1']),(d+P['snap_t'],P['roof1']),(d+P['snap_t'],peak-proj),
              (d,peak-proj),(d-proj,peak),(d,peak+proj)]
        sec.append(Pos(x,0,0)*(Plane.YZ*Polygon(*poly,align=None)))
    return local(one(beam+loft(sec,ruled=True)),st)

def button_specs(name):
    if name=='power':return dict(x=103.,z=1.73,y0=-12.,s=1,root=(59.,65.,-8.6,-2.6),beam=(65.,99.8,-6.8),contact_x=97.64,tip=-.942571,travel=.75,head_inner=1.4,gap=.45)
    return dict(x=16.390676,z=13.499533,y0=94.,s=-1,root=(52.,58.,85.4,91.0),beam=(19.590676,52.,87.8),contact_x=16.390676,tip=82.45028,travel=.95,head_inner=1.2,gap=.45)

def button_head(b,delta=0.):
    """Crowned head, 0.55 mm proud; existing case shoulder is the hard stop.

    Crown is in XY so its entire underside prints flat; small Z edge rounds
    are only 0.2 mm. No separate cap, guide or hardware is introduced.
    """
    from build123d import Edge,Wire,Face
    x,z,wall,s=b['x'],b['z'],b['y0'],b['s'];dy=s*delta;z0=z-1.2;half=3.8
    arc=Edge.make_three_point_arc((x-half,wall-s*.05+dy,z0),(x,wall-s*.55+dy,z0),(x+half,wall-s*.05+dy,z0))
    back=wall+s*b['head_inner']+dy
    wire=Wire([arc,Edge.make_line(arc.end_point(),(x+half,back,z0)),Edge.make_line((x+half,back,z0),(x-half,back,z0)),Edge.make_line((x-half,back,z0),arc.start_point())])
    sh=extrude(Face(wire),amount=2.4,dir=(0,0,1))
    es=[e for e in sh.edges() if abs(e.length-2.4)<1e-5]
    sh=sh.fillet(.45,es)
    sh=sh.fillet(.2,[e for e in sh.edges() if e.bounding_box().size.Z<1e-6])
    assert sh.is_valid and len(sh.solids())==1
    return sh

def button(name,delta=0.,length_delta=0.,mark=None):
    b=button_specs(name);s=b['s'];z=b['z'];z0=z-1.2;z1=z+1.2
    xa,xb,by=b['beam'];rx0,rx1,ry0,ry1=b['root'];root=box(rx0,rx1,ry0,ry1,z0,z1)
    # R4: two press-side datum pads touch the existing pocket at the nominal
    # root location. One opposite pad limits outward float to 0.10 mm instead
    # of the original 0.70 mm total. No new base/lid feature or screw.
    for px in (rx0+.4,rx1-1.6):
        ya,yb=(ry1-.02,ry1+.35) if s==1 else (ry0-.35,ry0+.02)
        root=one(root+box(px,px+1.2,ya,yb,z0,z1))
    ya,yb=(ry0-.25,ry0+.02) if s==1 else (ry1-.02,ry1+.25)
    root=one(root+box((rx0+rx1)/2-.6,(rx0+rx1)/2+.6,ya,yb,z0,z1))
    # Small lateral pads also reduce root side play from +/-0.35 to +/-0.10.
    # Place them below the beam exit, against intact pocket sidewalls.
    for px0,px1 in ((rx0-.25,rx0+.02),(rx1-.02,rx1+.25)):
        root=one(root+box(px0,px1,ry0+.2,ry0+1.4,z0,z1))
    # A replaceable 1.2 mm planar cantilever, root held by a top-entry socket.
    pts=[]
    for f in np.linspace(0,1,41):
        x=(xa+(xb-xa)*f) if s==1 else (xb-(xb-xa)*f)
        pts.append((x,by+s*delta*f*f*(3-f)/2))
    pts += [(x,y+1.2) for x,y in reversed(pts)]
    beam=Pos(0,0,z0)*extrude(Polygon(*pts,align=None),amount=2.4,dir=(0,0,1))
    dy=s*delta;cx=b['contact_x'];x=b['x'];wall=b['y0']
    head=button_head(b,delta)
    b['tip']+=s*length_delta
    # Neck, crossbar, and tip share one flat print face. The power tip remains
    # above the PCB edge and overlaps the centre of the real actuator disk.
    if s==1:
        body=box(x-1,x+1,wall+1.35+dy,by+1.2+dy,z0,z1)
        bar=box(cx-.8,x+1,by+dy,by+1.2+dy,z0,z1)
        tip=box(cx-.8,cx+.8,by+dy,b['tip']+dy,z0,z1)
    else:
        body=box(x-1,x+1,by+dy,wall-b['head_inner']+.05+dy,z0,z1)
        # Secondary contact leaf: the switch is not trapped behind an entirely
        # rigid pusher after the external key reaches its mechanical stop.
        bar=box(x-1,x+7.6,by+dy,by+1.2+dy,z0,z1)
        tip=box(cx-.8,cx+.8,b['tip']+dy,85.1+dy,z0,z1)
        tip+=box(cx-.01,cx+6.2,83.9+dy,85.1+dy,z0,z1)
        tip+=box(cx+6.,cx+7.6,83.9+dy,89.+dy,z0,z1)
    sh=one(root+beam+head+body+bar+tip)
    if mark:
        # Printable 0.6 mm strokes, 0.2 mm deep, only in the rigid socket root.
        x0=(rx0+rx1)/2-1.3;y0=(ry0+ry1)/2-1.5
        if mark=='S':
            rects=[(0,2.6,0,.6),(0,2.6,1.2,1.8),(0,2.6,2.4,3),(0,.6,1.2,3),(2,2.6,0,1.8)]
        elif mark=='L':rects=[(0,.6,0,3),(0,2.6,0,.6)]
        else:rects=[(0,.6,0,3),(2,2.6,0,3)]
        for xa,xb,ya,yb in rects:sh=one(sh-box(x0+xa,x0+xb,y0+ya,y0+yb,z1-.2,z1+.1))
        if mark=='N':
            cut=Pos(x0,y0,z1-.2)*extrude(Polygon((0,3),(.6,3),(2.6,0),(2,0),align=None),amount=.3,dir=(0,0,1))
            sh=one(sh-cut)
    return sh

def build():
    p=P;print('Build independent base',flush=True)
    base=one(rounded(p['x0'],p['x1'],p['y0'],p['y1'],7,p['bottom'],p['seam'])-
        rounded(-5.6,119.6,-9.6,91.6,4.6,p['floor'],40))
    # M2x6 screws into accessible, broad printed pilots. No nuts/inserts.
    for h in holes():
        x,y,z=h['x'],h['y'],h['z']
        base=one(base+cyl(x,y,p['floor']-.01,z,7.2))
        base=one(base-cyl(x,y,-6.6,z+.1,p['pilot'])-cyl(x,y,z-.45,z+.1,2.2))
    # Ports: completely top-open in the base. Aprons grow from the lid roof.
    # microSD does not require a top-open front wall: every Pi component is
    # already inside Y>=-0.493, whereas this wall ends at Y=-9.6. Retain that
    # wall in the base, with a compact circular arch and open-bottom finger bay.
    sd_access=one(box(76.,100.,-14.,7.,-9.,-3.1)+ycyl(88.,-8.,-14.,-9.4,24.))
    portcuts=[box(58.,117.8,89.9,96.,-3.2,35),box(118.8,124.,3.,51.,-2.8,35),sd_access]
    for sh in portcuts:base=one(base-sh)
    # Integral Pi/sensor divider: top-open cable channel, no threading.
    div=box(49.,51.4,-9.6,91.6,p['floor'],29.2)-box(48.8,51.6,15.,50.,7.,35.)
    div=one(div-box(48.8,51.6,87.4,89.4,12.1,35.))
    base=one(base+div)
    # Separate sensor inlet/exhaust slots with short, self-supporting gables.
    for cy in (23.5,27.5,41.,45.,49.):
        cut=yz(-9.,-5.3,[(cy-1,5),(cy+1,5),(cy+1,16),(cy,17.8),(cy-1,16)])
        base=one(base-cut)
    for y in (14.,22.,30.,38.,46.,54.,62.):
        base=one(base-slot(68.,106.,y,2.,-9.,-5.3))
    # Light partition slides vertically in two channels, onto a floor seat.
    # It reaches from floor to lid, so light cannot bypass under the Carrier.
    for xa,xb,left in ((-5.6,-.4,True),(42.,49.1,False)):
        guide=box(xa,xb,52.4,58.0,p['floor']-.01,26.8)
        if left:guide=guide-box(-4.1,-.3,53.8,56.6,-1.2,34.)
        else:guide=guide-box(41.9,47.1,53.8,56.6,-1.2,34.)
        base=one(base+guide)
    # KY backing slides after the Carrier assembly; rails lie outside PCB XY.
    for xa,xb,left in ((-5.6,-.1,True),(41.,49.1,False)):
        guide=box(xa,xb,70.8,78.2,p['floor']-.01,24.8)
        cut=box(-4.1,.1,71.8,76.5,9.,35.) if left else box(40.9,47.1,71.8,76.5,9.,35.)
        base=one(base+guide-cut)
    # Four catch windows: 6 mm bridges, no captive support cavities.
    for st in STATIONS:
        x,y,s=st
        base=one(base-local(box(p['snap_L']-5,p['snap_L']+1,-4.,-.79,25.5,p['catch_z']),st))
    # Button sockets and two simple head stops. The top-open wall slots allow
    # insertion of the complete module, with no guide caps or button screws.
    lid_ret=[];button_aprons=[]
    for name in ('power','KY004'):
        b=button_specs(name);x,z,s=b['x'],b['z'],b['s'];xa,xb,ya,yb=b['root'];z0=z-1.2
        frame=box(xa-1.6,xb+1.6,ya-1.6,yb+1.6,p['floor']-.01,14. if name=='power' else 22.)
        frame=one(frame-box(xa-.35,xb+.35,ya-.35,yb+.35,z0,35))
        # Open the beam-facing socket side only at working height.
        if name=='power':frame=one(frame-box(xb-.1,xb+1.7,-7.2,-4.6,z0-.15,35.))
        else:frame=one(frame-box(xa-1.7,xa+.1,87.4,89.4,z0-.15,35.))
        base=one(base+frame)
        yout=b['y0'];stop=yout+s*2.15
        lo,hi=sorted((yout-s,stop))
        base=one(base-box(x-4.4,x+4.4,lo,hi,z0-.4,35))
        lo,hi=sorted((stop-s*.05,yout+s*4.0))
        base=one(base-box(x-1.45,x+1.45,lo,hi,z0-.4,35))
        # Roof-grown plug has 0.4 mm clearance around the head opening.
        lo,hi=sorted((yout,yout+s*1.8))
        button_aprons.append(tapered(x-4.,x+4.,lo,hi,z+1.6,p['roof0']+.02,ix=1.4))
        lid_ret.append(tapered(xa+.3,xb-.3,ya+.3,yb-.3,z+1.6,p['roof0']+.02,ix=1.6,iy=1.6))
        lo2,hi2=sorted((yout-s,yout+s*3.2))
        base=one(base-box(x-4.4,x+4.4,lo2,hi2,z+1.6,35.))
    for sh in portcuts:base=one(base-sh)
    # Generous fingertip purchase at two opposite lid corners, recessed in base.
    base=one(base-rounded(-2.,17.,-12.5,-10.8,.5,26.8,30.))
    base=one(base-rounded(27.,37.,92.8,94.5,.5,26.8,30.))
    # Tool access through the otherwise closed sensor rear wall. Each gable is
    # open to a normal D4 shaft and prints at 45 degrees, without a flat roof.
    for c in DATA['nodes'][84]['cylinders_source']:
        if abs(c['radius']-1.25)<1e-6:
            x,_,z=c['axis_position'];poly=Polygon((x-2.6,z-2.6),(x+2.6,z-2.6),(x+2.6,z+2.0),(x,z+6.6),(x-2.6,z+2.0),align=None)
            cut=Pos(0,91.3,0)*extrude(Plane.XZ*poly,amount=3.,dir=(0,1,0));base=one(base-cut)
    # The KY button-apron opening and screw gables left two sub-nozzle
    # webs which first appeared in mid-air around Z20.6. Join their voids up
    # to the gable apex, then return to the key aperture with 45-degree edges.
    ky=button_specs('KY004');left=ky['x']-4.4;right=ky['x']+4.4
    zlo=ky['z']+1.6;za=23.4
    for screw_x,edge in ((10.180297,left),(22.601055,right)):
        pts=[(edge,zlo),(screw_x,zlo),(screw_x,za),(edge,za+abs(screw_x-edge))]
        relief=Pos(0,91.3,0)*extrude(Plane.XZ*Polygon(*pts,align=None),amount=3.,dir=(0,1,0))
        base=one(base-relief)
    for h in holes():base=one(base-cyl(h['x'],h['y'],26.5,33.,12.6))
    print('Build single-plane lid and planar integral springs',flush=True)
    rigid=rounded(p['x0'],p['x1'],p['y0'],p['y1'],7,p['roof0'],p['roof1'])
    for st in STATIONS:
        # Roof U-slot, open through all roof layers: no hidden support gap.
        rigid=one(rigid-local(box(0.,p['snap_L']+.8,-.8,p['snap_t']+p['snap_gap'],23.,34.),st))
    # Broad open optical aperture, no deep light tube or glazing.
    rigid=one(rigid-rounded(3.5,40.5,-.4,29.,1.2,28.,34.))
    for y in (41.,46.):rigid=one(rigid-slot(-2.,12.,y,2.,28.,34.))
    for y in (23.,28.,33.,38.,43.,48.,53.,58.):rigid=one(rigid-slot(67.,106.,y,2.,28.,34.))
    rigid=one(rigid-cyl(8.198257,64.932646,28,34,7.6))
    # Lid aprons complete the flush exterior above the ports. Inverted print
    # builds each apron vertically from the flat roof, without bridges.
    # Upper stacked USB-A ports also need clearance for a moulded plug
    # boot. 20.0 gives 1.34 mm over an 18x12 envelope centred at Z12.66.
    rear_apron=one(tapered(58.4,117.4,91.6,94.,17.6,p['roof0']+.02,ix=1.4)-box(58.3,117.5,91.5,94.1,17.5,20.))
    aprons=[rear_apron,
            tapered(119.6,122.,3.4,50.6,7.0,p['roof0']+.02,iy=1.8)]
    for sh in aprons+button_aprons+lid_ret:rigid=one(rigid+sh)
    # Short separated guides limit skew without a full skirt that can jam.
    guides=[box(-5.15,-3.55,4.,18.,26.4,p['roof0']+.02),
            box(-5.15,-3.55,60.,69.,26.4,p['roof0']+.02),
            box(117.55,119.15,-3.,1.,26.4,p['roof0']+.02),
            box(53.,57.,89.55,91.15,26.4,p['roof0']+.02),
            box(54.,58.,-9.15,-7.55,26.4,p['roof0']+.02)]
    for sh in guides:rigid=one(rigid+sh)
    # Positive seating datum: four small pads bridge the deliberate 0.2 mm
    # cosmetic seam. The cam preload can therefore pull onto a real hard seat.
    for xa,xb,ya,yb in ((-7.,-5.8,34.,38.),(120.,121.2,68.,72.),(54.,58.,-11.2,-10.),(53.,56.,92.1,93.2)):
        rigid=one(rigid+box(xa,xb,ya,yb,p['seam'],p['roof0']+.02))
    # Opaque divider cap overlaps the removable plate top, a light labyrinth.
    for yy in (52.0,57.2):rigid=one(rigid+box(-3.3,46.3,yy,yy+1.2,27.6,p['roof0']+.02))
    from roof_graphics import graphics
    graphic_cuts,_,graphic_meta=graphics(p['roof1'])
    for cut in graphic_cuts.values():rigid=one(rigid-cut)
    dump('roof_graphics.json',graphic_meta)
    rigid=one(rigid & rounded(p['x0'],p['x1'],p['y0'],p['y1'],7,-10.,34.))
    # Add a small planar root extension, then round the two in-plane roots.
    springs=[]
    for st in STATIONS:
        root=local(box(-5.,0.,0.,p['snap_t']+p['snap_gap'],p['roof1']-p['snap_h'],p['roof1']),st)
        rigid=one(rigid+root)
        springs.append(snap(st,0.))
    lid=one(rigid.fuse(*springs))
    # Concave root fillets in the XY bending plane; do not rely on Z flexure.
    edges=[]
    for e in lid.edges():
        c=e.center()
        if abs(e.length-p['snap_h'])<1e-5:
            if any(abs(c.X-station_point(st,0,p['snap_t'],0)[0])<.02 and abs(c.Y-station_point(st,0,p['snap_t'],0)[1])<.02 for st in STATIONS):edges.append(e)
    assert len(edges)==4,('Four full-height in-plane root fillets required',len(edges))
    if edges:
        try:lid=one(lid.fillet(.8,edges))
        except Exception as exc:print('Root fillet failed',exc,flush=True);raise
    # A continuous panel only below the PCB; a bridge over PCB top has clearance.
    plate=box(-3.5,46.5,54.2,56.2,-1.2,29.2)
    # No PCB crossing: partition is above its top, floor labyrinth below board
    # is an independent integral rib, avoiding a slot cut through the PCB.
    plate=one(plate-box(-.4,40.45,53.9,56.5,-1.3,.45))
    base=one(base+box(-5.6,49.1,54.2,56.2,p['floor']-.01,-2.05))
    parts=dict(base=one(base),lid=lid,RGB_partition=plate,KY_backing=ky_backing(),
               power_button=button('power',mark='N'),KY_button=button('KY004',mark='N'))
    for name,sh in parts.items():
        print(name,'solids',len(sh.solids()),'valid',sh.is_valid,flush=True)
        assert sh.is_valid and len(sh.solids())==1,(name,len(sh.solids()))
        sh.label=name
    return parts,rigid

def hardware():
    out={}
    for i,h in enumerate(holes()):
        # Head seats at PCB top Z0, 6 mm under-head length; analytic shank is
        # checked against pilot allowance rather than misreported as collision.
        sh=one(cyl(h['x'],h['y'],-6.,0.,2.)+cyl(h['x'],h['y'],0.,1.6,3.8))
        out[f'M2x6_{h["board"]}_{i}']=sh
    for i,(x,z) in enumerate(ky_mount_axes()):
        out[f'M2x6_KY_{i}']=one(ycyl(x,z,71.60028,77.60028,2.)+ycyl(x,z,77.60028,79.20028,3.8))
    return out

def print_shape(name,sh):
    if name=='lid':sh=Rot(X=180)*sh
    elif name in ('RGB_partition','KY_backing'):sh=Rot(X=-90)*sh
    b=bounds(sh);return Pos(*[-v for v in b['min']])*sh

def load():
    parts={p.stem:import_brep(str(p)) for p in (OUT/'CAD').glob('*.brep') if p.stem!='rigid_lid'}
    return parts,import_brep(str(OUT/'CAD/rigid_lid.brep'))

def closed_lid(rigid):
    sh=one(rigid.fuse(*[snap(st,1.98) for st in STATIONS]))
    es=[]
    for e in sh.edges():
        c=e.center()
        if abs(e.length-P['snap_h'])<1e-5 and any(abs(c.X-station_point(st,0,P['snap_t'],0)[0])<.02 and abs(c.Y-station_point(st,0,P['snap_t'],0)[1])<.02 for st in STATIONS):es.append(e)
    assert len(es)==4,('Four seated root fillets required',len(es))
    if es:sh=one(sh.fillet(.8,es))
    sh.label='lid_seated_approximate_elastic_pose_STL_is_stress_free'
    return sh


