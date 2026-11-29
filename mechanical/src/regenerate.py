"""Regenerate only the enclosure, without electronics CAD."""
from pathlib import Path
import sys,argparse,json,hashlib,importlib.metadata as metadata
sys.dont_write_bytecode=True
import design as d
import roof_graphics

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output',type=Path,default=d.ROOT/'generated')
    parser.add_argument('--font-file',type=Path,help='Locally licensed Segoe UI Semibold seguisb.ttf; font binary is not distributed.')
    args=parser.parse_args()
    if args.font_file:roof_graphics.FONT=args.font_file.resolve()
    config=json.loads((d.HERE/'config/mechanical_inputs.json').read_text(encoding='utf-8'))
    if not roof_graphics.FONT.is_file():
        raise SystemExit('Required local font missing. Supply --font-file path/to/seguisb.ttf. No fallback font is used, because it would change the lid engraving.')
    actual=hashlib.sha256(roof_graphics.FONT.read_bytes()).hexdigest()
    if actual!=config['font_sha256']:
        raise SystemExit('Font version does not match the release font. Obtain the matching locally licensed font; do not silently regenerate different lettering.')
    d.OUT=args.output.resolve()
    if d.OUT in (d.ROOT,d.ROOT/'cad',d.ROOT/'print',d.HERE):raise SystemExit('Keep audited production models unchanged; choose a generated output directory.')
    for name in ('STL','STEP','CAD','checks'):(d.OUT/name).mkdir(parents=True,exist_ok=True)
    parts,rigid=d.build()
    manufacturing={name:parts[name] for name in ('base','lid','RGB_partition','KY_backing')}
    for name,key in [('power','power_button'),('KY004','KY_button')]:
        for label,offset in d.VARIANTS.items():manufacturing[key+'_'+label]=d.button(name,length_delta=offset,mark=label[0])
    manifest={}
    for name,sh in manufacturing.items():
        assert sh.is_valid and len(sh.solids())==1,name
        sh.label=name;printed=d.print_shape(name,sh)
        fine=name=='base' or 'button' in name
        stl=d.OUT/'STL'/(name+'.stl');step=d.OUT/'STEP'/(name+'.step')
        d.export_brep(sh,str(d.OUT/'CAD'/(name+'.brep')))
        d.export_stl(printed,str(stl),tolerance=.015 if fine else .025,angular_tolerance=.06 if fine else .08)
        d.export_step(sh,str(step))
        manifest[name]=dict(volume=sh.volume,assembly_bounds=d.bounds(sh),print_bounds=d.bounds(printed),
            STL_sha256=hashlib.sha256(stl.read_bytes()).hexdigest(),STEP_sha256=hashlib.sha256(step.read_bytes()).hexdigest())
    d.export_brep(rigid,str(d.OUT/'CAD/rigid_lid.brep'))
    children=[]
    for name in ('base','lid','RGB_partition','KY_backing','power_button','KY_button'):
        sh=d.closed_lid(rigid) if name=='lid' else parts[name]
        sh.label={'lid':'lid_SEATED_approximate_elastic_pose','power_button':'power_button_NOMINAL','KY_button':'KY_button_NOMINAL'}.get(name,name)
        children.append(sh)
    assembly=d.Compound(children=children);assembly.label='SIMPLE_SNAP_ENCLOSURE_ASSEMBLY'
    d.export_step(assembly,str(d.OUT/'STEP/SIMPLE_SNAP_ENCLOSURE_ASSEMBLY.step'))
    record=dict(units='mm',python=sys.version,build123d=metadata.version('build123d'),numpy=metadata.version('numpy'),
        font_sha256=actual,parts=manifest,electronics_models_required=False,
        limits='Mechanical regeneration only. Full electronics collision audit needs privately supplied reference models; they are intentionally excluded.')
    (d.OUT/'checks/regeneration_manifest.json').write_text(json.dumps(record,indent=2),encoding='utf-8')
    print('Enclosure regenerated: 10 manufacturing STL, 10 individual STEP and one six-part review assembly.',flush=True)

if __name__=='__main__':main()
