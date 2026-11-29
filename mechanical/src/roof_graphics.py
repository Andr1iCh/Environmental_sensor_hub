"""Engraved lettering and an original four-direction light-sensor glyph.

Use the installed Segoe UI Semibold static outlines. IBM Plex Sans is absent;
the installed variable Bahnschrift outlines fail CAD validity for N/M. No
downloaded font or Ajax artwork is used.
"""
from pathlib import Path
import hashlib
from build123d import Text, Pos, Part, Compound, Circle, SlotOverall, Rot, offset, extrude, scale

FONT=Path('C:/Windows/Fonts/seguisb.ttf')
DEPTH=.4
GRAPHIC_SHIFT_X=-6.6

def bb(sh):
    b=sh.bounding_box();return dict(min=list(b.min),max=list(b.max),size=list(b.size))

def text_line(label,size,baseline_y,center_x=89.25,stroke_offset=.10,tracking=.2,width_scale=1.):
    raw=Text(label,size,font='Segoe UI',font_path=str(FONT))
    pieces=[]
    # All characters are uppercase and have one face each, including counters.
    # Tracking keeps the plastic lands between engraved glyphs printable.
    for i,face in enumerate(sorted(raw.faces(),key=lambda f:f.bounding_box().min.X)):
        face=offset(face,amount=stroke_offset)
        pieces.append(Pos(i*tracking,0,0)*face)
    shape=scale(Compound(pieces),by=(width_scale,1,1));b=shape.bounding_box()
    shape=Pos(center_x-(b.min.X+b.max.X)/2,baseline_y-b.min.Y,0)*shape
    assert shape.is_valid
    return shape,dict(text=label,font_size=size,tracking=tracking,width_scale=width_scale,outline_expansion=stroke_offset,bounds=bb(shape),glyph_count=len(pieces))

def graphics(roof_z=32.2,shift_x=GRAPHIC_SHIFT_X):
    headline,hmeta=text_line('SENSOR HUB',7.4,68.2,width_scale=.9)
    subtitle,smeta=text_line('ENVIRONMENTAL',4.2,78.0)
    # Ring and four broad, round-ended rays: a light sampling cell, not a logo.
    cx=59.7;cy=(68.2+smeta['bounds']['max'][1])/2
    icon=Pos(cx,cy)*(Circle(1.8)-Circle(1.0))
    for angle in (0,90,180,270):
        icon=icon+Pos(cx,cy)*Rot(Z=angle)*Pos(3.5,0)*SlotOverall(1.8,.8)
    icon=Compound(icon.faces())
    shapes={name:Pos(shift_x,0,0)*sh for name,sh in {'headline':headline,'subtitle':subtitle,'sensor_symbol':icon}.items()}
    hmeta['bounds']=bb(shapes['headline']);smeta['bounds']=bb(shapes['subtitle'])
    cutters={name:Pos(0,0,roof_z-DEPTH)*extrude(sh,amount=DEPTH+.1) for name,sh in shapes.items()}
    assert all(sh.is_valid for sh in cutters.values())
    test_i=Text('I',4.2,font='Segoe UI',font_path=str(FONT));stem=offset(test_i,amount=.1).bounding_box().size.X
    meta=dict(font='Segoe UI Semibold / installed static font',font_file=str(FONT),font_sha256=hashlib.sha256(FONT.read_bytes()).hexdigest(),
        depth=DEPTH,remaining_roof=2.4-DEPTH,shift_x=shift_x,headline=hmeta,subtitle=smeta,symbol=dict(description='four-direction light-sensor cell',stroke=.8,bounds=bb(shapes['sensor_symbol'])),
        subtitle_I_stem_width=stem,layout_bounds=bb(Compound(list(shapes.values()))))
    return cutters,shapes,meta
