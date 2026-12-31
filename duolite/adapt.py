# SPDX-License-Identifier: GPL-3.0-or-later
"""Duo Lite: retain 2wist's libretro renderer and route menu commands via its CPU queue."""
from pathlib import Path
import sys
p=Path(sys.argv[1])/'pcsx2-libretro/Main.cpp'
s=p.read_text()
if 'retro_duolite_control' not in s:
    k='s_base_settings->SetBoolValue("InputSources", "SDL", false);'
    assert s.count(k)==1
    s=s.replace(k,k+'\n\t\ts_base_settings->SetBoolValue("EmuCore/Speedhacks", "iopThreadDeferSif", true);')
    s+="""
// 0 = resume, 1 = pause, 2 = turbo, 3 = normal
extern "C" RETRO_API bool retro_duolite_control(unsigned command)
{
    if (command > 3 || !VMManager::HasValidVM()) return false;
    bool ok = false;
    GLLibretro::SetPacing(false);
    Host::RunOnCPUThread([&] {
        if (!VMManager::HasValidVM()) return;
        if (command < 2) VMManager::SetPaused(command == 1);
        else VMManager::SetLimiterMode(command == 2 ? LimiterModeType::Turbo : LimiterModeType::Nominal);
        ok = true;
    }, true);
    if (GLLibretro::Active) GLLibretro::SetPacing(true);
    return ok;
}
"""
    p.write_text(s)
s=p.read_text()
if 'retro_duolite_set_present' not in s:
    tag='RETRO_API void retro_run(void)'
    assert s.count(tag)==1
    # The GS surface is shared with the foreground context. Keep the upstream GPU
    # fence, then rotate/scale it directly to the borrowed portrait framebuffer.
    s=s.replace(tag,'''using DuoPresent = void (*)(unsigned, unsigned, unsigned);
static DuoPresent s_duo_present = nullptr;
extern "C" RETRO_API void retro_duolite_set_present(DuoPresent cb) { s_duo_present = cb; }

'''+tag)
    i=s.index('if (s_gl_present_fbo == 0)',s.index(tag))
    j=s.index('last_gl_width = frame.width;',i)
    s=s[:i]+'''if (s_duo_present)
                s_duo_present(frame.texture, frame.width, frame.height);
            else
            {
            '''+s[i:j]+''' }
            '''+s[j:]
    p.write_text(s)
