# SPDX-License-Identifier: GPL-3.0-or-later
"""Supervise one game on the upper lease. Do not start the RG DS DRM master or its updater."""
import os,stat,signal,select,subprocess,tempfile,time,shutil,re
from pathlib import Path
from twist_profile import ident,ENGINE
ROOT=Path('/usr/lib/banana/2wist')

def prepare(work,data,rom,selected,bios,clean):
    pc=work/'system/pcsx2'
    (pc/'bios').mkdir(parents=True)
    # The emulator can update BIOS sidecars. Only use a private working copy.
    images=sorted((p for p in bios.iterdir() if not p.is_symlink() and p.is_file() and
                   p.suffix.lower() in ('.bin','.bios','.rom') and p.stat().st_size in (4194304,8388608)),
                  key=lambda p:p.name.lower())
    if not images:raise ValueError('PS2 BIOS missing in /data/bios/ps2')
    for p in images[:8]:shutil.copyfile(p,pc/'bios'/p.name)
    cards=clean(data,'saves/ps2/2wist/memcards')
    states=clean(data,'states/ps2/2wist/'+ident(rom))
    cache=clean(data,'banana/2wist/cache')
    for k,v in [('memcards',cards),('cache',cache),('resources',ROOT/'resources')]:
        (pc/k).symlink_to(v,target_is_directory=True)
    options={'armsx2_renderer':'OpenGL',**{'armsx2_'+k[6:]:v for k,v in selected.items() if k.startswith('twist_')}}
    (work/'options').write_text(''.join(f'{k}={v}\n' for k,v in options.items()))
    return states,cache
def run(owner,rom,bios,lease,settings):
    if settings[ENGINE]!='2wist':raise ValueError('wrong PS2 engine')
    for name in ('2wist','armsx2_libretro.so','core.env'):
        p=ROOT/name
        if not owner.immutable(p) or p.resolve()!=p:raise ValueError('invalid 2wist installation')
    fifo=os.open(owner.FIFO,os.O_RDWR|os.O_NONBLOCK|os.O_CLOEXEC|os.O_NOFOLLOW)
    if not stat.S_ISFIFO(os.fstat(fifo).st_mode):raise ValueError('PS2 command channel missing')
    status=Path(os.environ.get('BANANA_EASY_STATUS_FILE',''))
    if status!=Path('/run/banana/mkxp-status-'+str(os.getpid())):raise ValueError('invalid PS2 panel session')
    logs=owner.clean_dir(owner.DATA,'banana/logs')
    fd=os.open(logs/'2wist.log',os.O_WRONLY|os.O_CLOEXEC|os.O_NOFOLLOW|os.O_CREAT|os.O_TRUNC,0o600)
    stop=False
    def halt(*_):
        nonlocal stop
        stop=True
    for sig in (signal.SIGINT,signal.SIGTERM,signal.SIGHUP):signal.signal(sig,halt)
    with tempfile.TemporaryDirectory(prefix='ps2-2wist-',dir='/run/banana') as tmp,os.fdopen(fd,'wb',buffering=0) as log:
        def note(text):log.write((text+'\n').encode('utf-8','replace'))
        work=Path(tmp)
        bridge=owner.OwnerBridge(work,status,note)
        bridge.report('starting','2wist')
        proc=None
        try:
            states,cache=prepare(work,owner.DATA,rom,settings,bios,owner.clean_dir)
            env={k:v for k,v in os.environ.items() if k.startswith('PIPEWIRE_') or k in
                 ('PATH','ALSA_CONFIG_PATH','BANANA_DRM_LEASE_FD','BANANA_TOP','BANANA_TOP_ROTATION','BANANA_BOTTOM')}
            env.update(BANANA_OWNER_GPU_SA_LEASE='duolite-gles-v1',SDL_VIDEO_DRIVER='kmsdrm',SDL_VIDEODRIVER='kmsdrm',
                LD_LIBRARY_PATH=str(ROOT)+':'+str(owner.R),SDL_AUDIO_DRIVER='alsa',SDL_AUDIODRIVER='alsa',
                SDL_GAMECONTROLLERCONFIG_FILE='/usr/share/banana/portmaster/gamecontrollerdb-duolite.txt',
                SDL_AUDIO_DEVICE_SAMPLE_FRAMES='1024',HOME=tmp,TMPDIR=tmp,XDG_CONFIG_HOME=tmp,XDG_CACHE_HOME=tmp,
                XDG_RUNTIME_DIR=tmp,LANG='C.UTF-8',MESA_SHADER_CACHE_DIR=str(cache),MESA_DISK_CACHE_DATABASE='1')
            for line in (ROOT/'core.env').read_text().splitlines():
                if not re.fullmatch(r'ARMSX2_[A-Z0-9_]+=[-0-9a-zA-Z,./_]+',line):raise ValueError('core setting invalid')
                name,_,value=line.partition('=')
                env[name]=value
            note('Duo Lite PS2 2wist 0.1.6 | '+(work/'options').read_text().replace('\n',' '))
            proc=subprocess.Popen([ROOT/'2wist',work,work/'system',states,rom],cwd=work,env=env,
                       pass_fds=(lease,),stdin=subprocess.DEVNULL,stdout=log,stderr=subprocess.STDOUT)
            deadline=time.monotonic()+65
            buf=b''
            while not stop and proc.poll() is None:
                if bridge.admitted:bridge.poll()
                elif bridge.running():
                    bridge.report('running','2wist')
                    note('2wist upper display ready')
                elif time.monotonic()>deadline:raise RuntimeError('2wist boot timeout')
                if select.select([fifo],[],[],.025)[0]:
                    try:buf+=os.read(fifo,4096)
                    except BlockingIOError:continue
                    parts=buf.split(b'\n');buf=parts.pop()[-4096:]
                    for line in parts:
                        if line.strip()==b'QUIT':stop=True;break
                        if line.strip():bridge.command(line.strip())
            if not stop and (not bridge.admitted or proc.returncode):
                raise RuntimeError('2wist exited (%s)'%proc.returncode)
        except Exception as ex:
            note('2wist: '+str(ex))
            bridge.report('failed','2wist · /data/banana/logs/2wist.log')
            raise
        finally:
            if proc and proc.poll() is None:
                proc.terminate()
                try:proc.wait(timeout=15)
                except subprocess.TimeoutExpired:
                    note('2wist shutdown timeout');proc.kill();proc.wait()
            os.close(fifo)
        note('2wist child exit %s'%proc.returncode)
        return 0 if proc.returncode==0 or (stop and not bridge.admitted) else 1
