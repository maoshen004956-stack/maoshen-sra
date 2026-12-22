#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-only
"""Build the four additional FreePats instruments from pinned CC0 sources."""
import re
import shutil
import sys
from pathlib import Path
import numpy as np
import soundfile as sf

src, out = map(Path, sys.argv[1:])
credits = out/'Credits'
sources = [('Jazz','EGuitarFSBS-jazz *',4,.34), ('Nylon','SpanishClassicalGuitar-*',1,.48),
           ('Drive','EGuitarFSBS-dist2 *',2,.26), ('Distortion','EGuitarFSBS-dist1 *',2,.23)]
for name,pattern,variants,release in sources:
    p, = src.glob(pattern)
    (out/name).mkdir(exist_ok=True)
    for f in p.iterdir():
        if f.stem.lower() in ('readme','license','cc0'):
            shutil.copyfile(f,credits/(name+'-'+f.name))
    text = next(p.glob('*.sfz')).read_text()
    lines = [f'<global> ampeg_release={release} amp_veltrack=88 loop_mode=no_loop']
    groups = text.split('<region>')[1:] if name=='Nylon' else text.split('<group>')[1:]
    coverage = np.zeros((128,128),dtype=int)
    for group in groups:
        files = re.findall(r'sample=(\S+)',group)[:variants]
        limits = dict(re.findall(r'\b(key|lokey|hikey|pitch_keycenter|lovel|hivel)=(\d+)',group))
        keys = ' '.join(f'{k}={v}' for k,v in limits.items())
        assert files and keys
        lo,hi = (int(limits.get('key') or limits[k]) for k in ('lokey','hikey'))
        coverage[lo:hi+1,int(limits.get('lovel',1)):int(limits.get('hivel',127))+1]+=1
        lines.append(f'<group> {keys} seq_length={len(files)}')
        for pos,f in enumerate(files,1):
            srcfile = p/f
            leaf = srcfile.name.replace('#','s')
            with sf.SoundFile(srcfile) as snd:
                rate = snd.samplerate
                x = snd.read(8*rate, dtype='float32', always_2d=True)
            # Keep the pick transient. Trim only excess silence and fade cropped tails.
            attack = np.argmax(np.max(abs(x[:rate//12]),axis=1)>.005)
            x = x[max(0,attack-rate//500):]
            n = min(rate//2,len(x)//6)
            x[-n:] *= np.linspace(1,0,n)[:,None]
            sf.write(out/name/leaf,x,rate,subtype='PCM_16')
            lines.append(f'<region> seq_position={pos} sample={name}/{leaf}')
    a,b=(29,88) if name=='Nylon' else (35,86)
    assert np.all(coverage[a:b+1,1:]==1),name
    (out/(name+'.sfz')).write_text('\n'.join(lines)+'\n')
    print(name,len(groups),len(lines)-len(groups)-1)
(credits/'Guitars.txt').write_text("""FreePats guitar samples, CC0 1.0. Adapted for MaoJam with
shortened tails, attack trimming, 16-bit FLAC and round-robin mappings.
FSBS Jazz Bridge 2026-08-07
https://freepats.zenvoid.org/ElectricGuitar/clean-electric-guitar.html#FSBS_Jazz
FSBS Distorted #1 and #2, 2022-09-11
https://freepats.zenvoid.org/ElectricGuitar/distorted-electric-guitar.html
Spanish Classical Guitar by Roberto / FreePats, 2019-06-18
https://freepats.zenvoid.org/Guitar/acoustic-guitar.html
https://creativecommons.org/publicdomain/zero/1.0/
""")
