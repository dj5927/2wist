# SPDX-License-Identifier: GPL-3.0-or-later
"""Create an additive launcher overlay from the exact Duo Lite parent tree."""
from pathlib import Path as P
import sys,re,shutil,os
dst,stock,bld,src=map(P,sys.argv[1:])
z=P(__file__).resolve().parent
exe=dst/'usr/libexec/banana'
exe.mkdir(exist_ok=True,parents=True)
lib=dst/'usr/lib/banana/2wist'
lib.mkdir(exist_ok=True,parents=True)
def put(p,text,mode=0o644):
    p.write_text(text);p.chmod(mode)
def once(s,k,v):
    if s.count(k)!=1:raise ValueError('base mismatch: '+k)
    return s.replace(k,v)
def original(name):return (stock/'usr/libexec/banana'/name).read_text()
s=original('run-owner-armsx2')
k='    verify()\n    icd='
s=once(s,k,'''    from twist_profile import selected, ENGINE
    profile86=selected(DATA/'banana',rom)
    if profile86[ENGINE]=='2wist':
        from twist_runner import run
        return run(sys.modules[__name__],rom,bios,lease,profile86)
    verify()
    icd=''')
put(exe/'run-owner-armsx2',s,0o755)
s=original('sa26.py')
k="        rows=native(d,s,ko,edits,rom,hint,rom if mode=='live' else None)"
s=once(s,k,"""        if s=='ps2':
            import twist_profile
            rows=twist_profile.panel(d,ko,rom,edits,hint,rom if mode=='live' else None)
        else:
    """+k)
put(exe/'sa26.py',s,0o644)
s=original('sa-settings-duo37.py')
s=once(s,'    return dict(ok=True,name=name,core=s,options=rows',"""    if s=='ps2':
        name='PlayStation 2'
    return dict(ok=True,name=name,core=s,options=rows""")
put(exe/'sa-settings-duo37.py',s,0o755)
for f in ['twist_profile.py','twist_runner.py']:put(exe/f,(z/f).read_text())
vals=dict(re.findall(r"^export (ARMSX2_[A-Z0-9_]+)='([^']*)'$",(z.parent/'device/app/switches.env').read_text(),re.M))
assert len(vals)>70
vals.update(ARMSX2_EE_CPUS='0xf0',ARMSX2_VSYNC_CLOCK='60')
put(lib/'core.env',''.join(f'{k}={v}\n' for k,v in vals.items()))
for n,v in [('2wist','2wist'),('armsx2_libretro.so','2wist_libretro.so')]:
    shutil.copyfile(bld/v,lib/n);(lib/n).chmod(0o755)
shutil.copytree(src/'bin/resources',lib/'resources',dirs_exist_ok=True)
shutil.copyfile(src.parents[1]/'core/patches.zip',lib/'resources/patches.zip')
for name in ['LICENSE','THIRD_PARTY.md']:
    shutil.copyfile(z.parent/name,lib/name)
for f in lib.rglob('*'):
    assert not f.is_symlink()
    if f.is_file() and f.name not in ('armsx2_libretro.so','2wist'):f.chmod(0o644)
print('TWIST_OVERLAY',len(vals),sum(f.is_file() for f in dst.rglob('*')))
