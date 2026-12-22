#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-only
"""Prepare the fixed Studio bank from the four extracted FreePats archives."""
import re
import shutil
import sys
from pathlib import Path
import numpy as np
import soundfile as sf

src, out = map(Path, sys.argv[1:])
out.mkdir(exist_ok=True, parents=True)
legal = out/'Credits'
legal.mkdir(exist_ok=True)

def source(pattern, name):
    path, = src.glob(pattern)
    for f in path.iterdir():
        if f.name.startswith(('README','LICENSE')):
            shutil.copyfile(f, legal/(name+'-'+f.name))
    return path

def crop(f, target, seconds):
    audio, rate = sf.read(f, frames=int(seconds*44100), dtype='float32')
    assert rate == 44100 and len(audio)
    length = min(len(audio)//5, rate//2)
    audio[-length:] *= np.linspace(1, 0, length).reshape((-1,)+(1,)*(audio.ndim-1))
    target.parent.mkdir(parents=True, exist_ok=True)
    sf.write(target, audio, rate, subtype='PCM_16')

def save(name, lines):
    (out/(name+'.sfz')).write_text('\n'.join(lines)+'\n')

# Keep the original waveform, tuning and stereo image. Use six dynamic layers.
p = source('SalamanderGrandPianoV3*', 'Piano')
lines = ['<global> amp_veltrack=65 ampeg_release=0.47']
for line in (p/'SalamanderGrandPianoV3.sfz').read_text().splitlines():
    if "C4v" in line and "pitch_keycenter" not in line: line += " pitch_keycenter=60"
    m = re.search(r'sample=\S+\\([^ ]+v(\d+)\.wav) lokey=(\d+) hikey=(\d+).*pitch_keycenter=(\d+)',line)
    if not m: continue
    f,v,lo,hi,k = m.groups()
    velocity = {3:(1,43),7:(44,60),9:(61,76),11:(77,92),13:(93,111),16:(112,127)}
    if int(v) not in velocity: continue
    a,b = velocity[int(v)]
    path = 'Piano/'+f[:-4]+'.flac'
    crop(p/'44.1khz16bit'/f,out/path,9)
    lines.append(f'<region> lokey={lo} hikey={hi} pitch_keycenter={k} lovel={a} hivel={b} sample={path}')
assert len(lines)==181, len(lines)
save('Piano',lines)

for name,pattern,release in [('Bass','FingerBassYR*',0.14),('Guitar','EGuitarFSBS-clean bridge small*',0.29)]:
    p = source(pattern,name)
    text = next(p.glob('*.sfz')).read_text()
    lines = [f'<global> ampeg_release={release} amp_veltrack=76']
    for region in text.split('<region>')[1:]:
        f = re.search(r'sample=(.*)',region)[1].strip()
        path = name+'/'+Path(f).name.replace('#','s')
        crop(p/f,out/path,10)
        keys = ' '.join(re.findall(r'(?:lo|hi)?key=\d+|pitch_keycenter=\d+',region))
        keys = keys.replace('lokey=26','lokey=23').replace('hikey=45','hikey=55')
        lines.append(f'<region> {keys} sample={path}')
    save(name,lines)

p = source('MuldjordKit*','Drums')
lines = ['<global> loop_mode=one_shot amp_veltrack=22']
# Original FreePats uses keys 48-66. Preserve the kit's dynamic ranges,
# interleave three real hits per layer and choke the open hi-hat on close.
for group in next(p.glob('*.sfz')).read_text().split('<group>')[1:]:
    key = int(re.search(r'key=(\d+)',group)[1])
    if key in (56,57,65,66): continue
    vel = re.search(r'lovel=\d+ hivel=\d+',group)[0] if key != 55 else "lovel=0 hivel=127"
    files = re.findall(r'sample=(\S+)',group)[:3]
    extra = {52:'group=1 off_by=1 off_time=0.04 volume=-3',53:'group=1 off_by=1 off_time=0.05 volume=-5'}.get(key,'')
    lines.append(f'<group> key={key} {vel} seq_length={len(files)} {extra}')
    for i,f in enumerate(files,1):
        path = 'Drums/'+Path(f).parent.name+'-'+Path(f).name
        crop(p/f,out/path,3 if key<=52 or key>=61 else 5)
        lines.append(f'<region> seq_position={i} sample={path}')
save('Drums',lines)
(legal/'Attribution.txt').write_text("""MaoJam Studio (edited envelopes, dynamics, mapping, shortened FLAC samples)
MuldjordKit, Lars Muldjord / FreePats stereo version by Roberto, CC BY 4.0
https://freepats.zenvoid.org/Percussion/acoustic-drum-kit.html
https://creativecommons.org/licenses/by/4.0/
Salamander Grand Piano V3 by Alexander Holm, CC BY 3.0
https://freepats.zenvoid.org/Piano/acoustic-grand-piano.html
https://creativecommons.org/licenses/by/3.0/
Finger Bass YR, Andrea Biasior / FreePats, CC0
https://freepats.zenvoid.org/ElectricGuitar/clean-electric-bass.html
FSBS Clean Bridge Small, FreePats, CC0
https://freepats.zenvoid.org/ElectricGuitar/clean-electric-guitar.html
https://creativecommons.org/publicdomain/zero/1.0/
sfizz https://github.com/sfztools/sfizz (BSD-2-Clause). See accompanying notices.
""")
