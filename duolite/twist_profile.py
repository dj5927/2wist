# SPDX-License-Identifier: GPL-3.0-or-later
"""Duo Lite PS2 engine choice. Both UI entry points and the runner use these keys."""
import hashlib,json,os
from pathlib import Path
import sa26 as sa
ENGINE='ps2_engine'
DEFAULT='armsx2'
OPTIONS=[
 (ENGINE,'기본 에뮬레이터','Emulator','화면',('armsx2','2wist'),('ARMSX2','2wist')),
 ('half_drawing','반쪽 그리기','Half drawing','화면',('automatic','off','always'),('자동','끄기','항상')),
 ('pixel_method','새 픽셀 처리','New pixel method','화면',('enabled','disabled'),('켜기','끄기')),
 ('upscale','내부 해상도','Internal resolution','화면',('1x','2x','3x','4x'),()),
 ('aspect_ratio','화면 비율','Aspect ratio','화면',('Auto 4:3/3:2','4:3','16:9','Stretch'),('자동','4:3','16:9','화면 채우기')),
 ('show_fps','FPS 표시','Show FPS','화면',('disabled','enabled'),('끄기','켜기')),
 ('blending_accuracy','블렌딩 정확도','Blending accuracy','화면',('Basic','Minimum','Medium','High','Full','Maximum'),('기본','최소','중간','높음','전체','최대')),
 ('game_speed','게임별 속도 보정','Per-game speed','성능',('enabled','disabled'),('켜기','끄기')),
 ('ee_cycle_rate','EE 사이클 속도','EE cycle rate','성능',('100%','50%','60%','75%','130%','180%','300%'),()),
 ('ee_cycle_skip','EE 사이클 스킵','EE cycle skip','성능',('disabled','mild','moderate','maximum'),('끄기','약하게','보통','최대')),
 ('iop_thread','IOP 스레드','IOP thread','성능',('on','auto','off'),('켜기','자동','끄기')),
 ('vu1_thread','VU1 스레드','VU1 thread','성능',('auto','on','off'),('자동','켜기','끄기')),
 ('fast_boot','빠른 부팅','Fast boot','시스템',('enabled','disabled'),('켜기','끄기')),
 ('widescreen_patches','와이드스크린 패치','Widescreen patches','시스템',('disabled','enabled'),('끄기','켜기')),
 ('no_interlacing_patches','인터레이스 제거','No interlacing','시스템',('disabled','enabled'),('끄기','켜기'))]
def key(k):return k if k==ENGINE else 'twist_'+k
VALUES={key(r[0]):r[4] for r in OPTIONS}
def ident(rom):
    p=Path(rom)
    if '..' in p.parts or not p.is_absolute():raise ValueError('invalid game')
    for prefix in ('/data/roms/ps2','/run/sd2/roms/ps2'):
        if p.is_relative_to(prefix):p=p.relative_to(prefix);break
    return hashlib.sha256(os.fsencode(p)).hexdigest()
def file(d,rom):
    return d/'ps2-engine'/('games/'+ident(rom)+'.json' if rom else 'defaults.json')
def read(d,rom=None):
    path=sa.guard(file(d,rom))
    if not path.exists():return {}
    try:
        if path.stat().st_size>32768:raise ValueError('profile too large')
        raw=json.loads(path.read_bytes())
        if not isinstance(raw,dict):return {}
        return {k:v for k,v in raw.items() if k in VALUES and v in VALUES[k]}
    except (UnicodeError,ValueError):return {}
def selected(d,rom):
    return {**{k:vs[0] for k,vs in VALUES.items()},**read(d),**(read(d,rom) if rom else {})}
def panel(d,ko,rom,edits='',hint='',session=None):
    defaults=read(d)
    override=read(d,rom) if rom else defaults
    rows=[]
    for name,kr,en,cat,vs,labels in OPTIONS:
        k=key(name)
        glob=defaults.get(k,vs[0])
        pairs=list(zip(vs,labels if labels and (ko or k==ENGINE) else vs))
        if rom:pairs.insert(0,(None,('전역 · ' if ko else 'Global · ')+dict(pairs)[glob]))
        title=(kr if ko else en)
        if k==ENGINE:
            if rom:title='에뮬레이터' if ko else 'Emulator'
        else:title='2wist · '+title
        helptext=('다음 실행부터 적용됩니다. 메모리카드와 스테이트는 에뮬별로 분리됩니다.' if ko else 'Next launch. Each engine uses its own memory cards and states.') if k==ENGINE else ('2wist 전용 설정입니다. 다음 실행부터 적용됩니다.' if ko else '2wist only. Applies on next launch.')
        rows.append(dict(key=k,label=title,category=cat,values=pairs,current=override.get(k,None if rom else vs[0]),base=vs[0],help=helptext))
    # Allow the engine to be set before a CHD/CSO has a native disc ID.
    try:arm=sa.native(d,'ps2',ko,'',rom,hint,session)
    except sa.NoID:arm=[]
    allrows=rows+arm
    if not edits:return allrows
    delta=sa.edits_for(edits,allrows)
    native=[]
    for item in edits.rstrip(',').split(','):
        i,j=map(int,item.split('='))
        if i>=len(rows):native.append(f'{i-len(rows)}={j}')
    if native:sa.native(d,'ps2',ko,','.join(native),rom,hint,session)
    if set(delta)&VALUES.keys():
        dst=file(d,rom)
        for k in set(delta)&VALUES.keys():
            v=delta[k]
            if v is None or (not rom and v==VALUES[k][0]):override.pop(k,None)
            else:override[k]=v
        if override:sa.atomic(dst,json.dumps(override,sort_keys=True)+'\n')
        elif sa.guard(dst).exists():dst.unlink()
    return panel(d,ko,rom,'',hint,session)
