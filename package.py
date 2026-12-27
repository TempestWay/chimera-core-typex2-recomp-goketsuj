import json, subprocess, zipfile
from pathlib import Path

name = 'typex2-recomp-goketsuj'
revision = subprocess.check_output(['git','rev-parse','HEAD'],text=True).strip()
labels = 'Start Service Up Down Left Right B1 B2 B3 B4 B5 B6 Coin'.split()
keys = 'Enter Backspace Up Down Left Right Z X C A S D 5'.split()
buttons = [f'P{p} {label}' for p in (1,2) for label in labels]+['Test']
controller = 'Type X JVS'
config = dict(coreName='chimera-core-'+name, kind='game', systemId='GOKETSUJ',
    systemNames={'GOKETSUJ':'Gouketsuji Ichizoku Matsuri Senzo Kuyou'},
    author='PabloVSouza (typex2-recomp), TempestWay (Chimera)',
    url='https://github.com/TempestWay/chimera-core-'+name,
    version='0.10.7-'+revision[:8],runsOn=['windows-x86_64'],
    romFile='rom', deterministic=False, memoryLayoutMiB=[128,4,8,4,6144],
    video=dict(drawEveryFrame=True,width=1920,height=1080,
        vsyncNumerator=60,vsyncDenominator=1,getBgra='GetVideoBgra'),
    audio=dict(samplesPerFrame=800,channels=2,rate=48000,get='GetAudio'),
    input=dict(name=controller,buttons=buttons,axes=[],
        mnemonics=dict(zip(labels+['Test'],'SsUDLR123456CT'))),
    settings=[dict(name='renderer',display='setting.renderer',type='enum',
        options=['opengl-hw'],default='opengl-hw')],firmware=[])
files = {'waterbox.config':config,
    'file_slots.json':dict(slots=[dict(id='game',title='slot.game',min=1,max=1,formats=['zip'])]),
    'languages/en.json':dict(texts={'slot.game':'Gouketsuji NESiCAxLive (2012) ZIP','setting.renderer':'Renderer'}),
    'default_keybinds.json':{'AllTrollers':{controller:dict(zip(buttons,keys))}},
    'build.json':dict(commit=revision,upstream='v0.10.7',guestKit='d675069680e060c1307453bc2833b99f3006594e')}
with zipfile.ZipFile('build/'+name+'.chimeraCore','w') as out:
    def add(path,data):
        out.writestr(zipfile.ZipInfo(path),data,compress_type=zipfile.ZIP_DEFLATED)
    for path,data in files.items():
        add(path,json.dumps(data,indent=2))
    add('core.wbx',Path('build/core.wbx').read_bytes())
    add('ipa/copyright',Path('build/ipa/usr/share/doc/fonts-ipafont-gothic/copyright').read_bytes())
    for directory in ('upstream','kit','zlib'):
        for pattern in ('LICENSE*','NOTICE*','THIRD-PARTY*'):
            for file in Path(directory).glob(pattern):
                if file.is_file():
                    add(str(file),file.read_bytes())
