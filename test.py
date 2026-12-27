"""Use only Chimera's 12 December runner. Usage: python test.py [frames] [state frame]."""
from pathlib import Path
import subprocess, sys, tempfile, hashlib
from zipfile import ZipFile

root=Path(__file__).resolve().parent
host=Path(r'H:\EMULADORES\chimera Nightly 2026-12-12 (414da0c9)')
assert '414da0c9bec8a994f3ed41e0c2044f04c3d8afdb' in (host/'BUILD.txt').read_text()
runner=host/'bin/chimera-run.exe'
game=Path(r'E:\ISO\TAiTO Type X\Gouketsuji Ichizoku - Senzo Kuyou for NESiCAxLive (2012).zip')
with ZipFile(game) as z:
    assert hashlib.sha256(z.read('game.exe')).hexdigest()=='fd7d43359c421bfdcdb229981596a2ae85d83c579b4059876f667d374f611f03'
core=root/'build/typex2-recomp-goketsuj.chimeraCore'
n=int(sys.argv[1]) if len(sys.argv)>1 else 300
state=int(sys.argv[2]) if len(sys.argv)>2 else None
work=Path(tempfile.mkdtemp(dir=core.parent,prefix='run-'))
print(work,flush=True)
project=work/'test.chimeraProject'
movie=work/'movie.txt'
def frame(i):
    b=list('.'*13)
    if 20<=i%180<24:b[12]='C'
    if 65<=i%180<69:b[0]='S'
    if 125<=i%180<129:b[6]='1'
    return '|.|'+''.join(b)+'|.............|.'+'|\n'
movie.write_text(''.join(map(frame,range(n))))
def run(*args):
    subprocess.run([runner,*args],cwd=work,timeout=180,check=True)
run('--new-project',project,core,'--file',f'game={game}','--movie',movie)
base=['--project',project,core,'--files',game.parent,'--gpu','--draw-every-frame']
opts=[]
if state is not None:
    assert 0<state<n-1
    opts+=['--settle-probe-state','--settle-probe',f'{state},{min(12,n-state)}']
for i in sorted({0,n//2,n-1}):
    opts+=['--screenshot',f'{i}={i}.tga']
run(*base,'--frames',str(n),*opts)
