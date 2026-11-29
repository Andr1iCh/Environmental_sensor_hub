"""Check the approved files, or a newly generated export against the release reference."""
from pathlib import Path
import sys,argparse,json,hashlib
import numpy as np
from build123d import import_step

HERE=Path(__file__).resolve().parent
ROOT=HERE.parent
def sha(path):
    data=path.read_bytes()
    if path.suffix=='.step':
        data=data.replace(b'\r\n',b'\n')
    return hashlib.sha256(data).hexdigest()

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--generated',type=Path)
    args=parser.parse_args()
    record=json.loads((HERE/'REFERENCE.json').read_text(encoding='utf-8'))
    stls=args.generated/'STL' if args.generated else ROOT/'print/stl'
    steps=args.generated/'STEP' if args.generated else ROOT/'cad'
    names={row['name'] for row in record['parts']}
    assert {p.stem for p in stls.glob('*.stl')}==names,'Expected exactly the ten STL files'
    for row in record['parts']:
        name=row['name'];path=stls/(name+'.stl')
        assert sha(path)==row['STL_sha256'],name+' differs from the reference'
        raw=path.read_bytes();n=int.from_bytes(raw[80:84],'little');assert len(raw)==84+50*n
        data=np.frombuffer(raw[84:],dtype=np.dtype([('normal','<f4',(3,)),('vertices','<f4',(3,3)),('attr','<u2')]))
        vertices=data['vertices'].reshape(-1,3);assert np.isfinite(vertices).all()
        assert abs(float(vertices[:,2].min()))<1e-5
        _,index=np.unique(np.round(vertices,5),axis=0,return_inverse=True);triangles=index.reshape(-1,3)
        edges=np.sort(np.concatenate([triangles[:,[0,1]],triangles[:,[1,2]],triangles[:,[2,0]]]),axis=1)
        _,count=np.unique(edges,axis=0,return_counts=True);assert np.all(count==2)
        step=import_step(str(steps/(name+'.step')))
        assert step.is_valid and len(step.solids())==1
        assert abs(step.volume-row['volume'])<1e-4
        bb=step.bounding_box()
        assert max(abs(float(list(getattr(bb,k))[i])-row['assembly_bounds'][k][i]) for k in ('min','max') for i in range(3))<1e-5
        if not args.generated:assert sha(steps/(name+'.step'))==row['STEP_sha256']
        print(name+': approved STL hash, closed mesh, Z0, valid STEP bounds/volume PASS',flush=True)
    assembly=steps/record['mechanical_assembly']['filename']
    sh=import_step(str(assembly))
    assert len(sh.children)==6 and {p.label for p in sh.children}==set(record['mechanical_assembly']['printed_parts'])
    assert all(p.is_valid and len(p.solids())==1 for p in sh.children)
    if not args.generated:assert sha(assembly)==record['mechanical_assembly']['sha256']
    print('PASS: all ten manufacturing parts and the six-part mechanical STEP assembly. No physical qualification is implied.')

if __name__=='__main__':
    sys.stdout.reconfigure(encoding='utf-8');main()
