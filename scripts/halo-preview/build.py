"""Generate an offline wall preview. Usage: python scripts/halo-preview/build.py assembly-v08.glb out.html"""
import base64
import io
import json
import struct
import subprocess
import sys
import tempfile
from pathlib import Path
from PIL import Image

here = Path(__file__).resolve().parent
repo = here.parents[1]
cad, output = map(Path, sys.argv[1:])
with cad.open('rb') as f:
    f.seek(12)
    length, kind = struct.unpack('<II', f.read(8))
    model = json.loads(f.read(length))
bounds = {}
for n in model['nodes']:
    if n['name'] not in ('halo strip top-a', 'aluminium frame', 'bumper 1'):
        continue
    a = model['meshes'][n['mesh']]['primitives'][0]['attributes']['POSITION']
    bounds[n['name']] = [model['accessors'][a][k] for k in ('min','max')]
lo, hi = bounds['halo strip top-a']
geometry = dict(radius=(lo[1]+hi[1])/2, gap=bounds['bumper 1'][1][2]-(lo[2]+hi[2])/2,
                edge=bounds['aluminium frame'][1][0], tilt=30, pitch=1000/30)
scenes = []
with tempfile.TemporaryDirectory() as tmp:
    exe = Path(tmp)/'zones'
    subprocess.run(['c++','-std=c++23','-O2','-I',repo/'shared/matrix/include',here/'zones.cpp','-o',exe],check=True)
    for name in ['audio_marina_sunset','shader_scenic_tidal_aquarium','koi_pond','season_forest_path','audio_campfire','plasma_waves']:
        gif = Image.open(repo/'scene_previews'/(name+'.gif'))
        frames = []
        # The preview generator alternates 60 and 70 ms frames. Replay at 15 Hz.
        for i in range(min(45,gif.n_frames)):
            gif.seek(i)
            frames.append(gif.convert('RGB').resize((128,128)))
        raw = subprocess.run([exe],input=b''.join(f.tobytes() for f in frames),capture_output=True,check=True).stdout
        assert len(raw) == 96*len(frames)
        strip = Image.new('RGB',(128*len(frames),128))
        for i, frame in enumerate(frames):
            strip.paste(frame,(128*i,0))
        data = io.BytesIO()
        strip.save(data,format='PNG')
        by_mode = [[raw[i:i+48] for i in range(offset,len(raw),96)] for offset in (0,48)]
        def sat(mode):
            colors=[f[i:i+3] for f in mode for i in range(0,48,3)]
            return round(100*sum(max(c)-min(c) for c in colors)/max(1,sum(max(c) for c in colors)),1)
        print(name, list(map(sat,by_mode)))
        scenes.append(dict(name=name.replace('shader_scenic_','').replace('audio_','').replace('_',' ').title(),
                           img=base64.b64encode(data.getvalue()).decode(), zones=list(raw)))
output.write_text((here/'index.html').read_text().replace('SCENE_DATA',json.dumps(scenes)).replace('CAD_DATA',json.dumps(geometry)))
