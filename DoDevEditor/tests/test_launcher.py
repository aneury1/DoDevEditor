import os, pathlib, shutil, subprocess, sys, tempfile, time
with tempfile.TemporaryDirectory() as td:
    p = pathlib.Path(td)
    exe = p/'DoDevEditorV2'
    shutil.copy2(sys.argv[1], exe)
    gui = p/'DoDevEditorV2-gui'
    # The fixture records session, cwd and exact argv, then stays alive.
    gui.write_text('#!/bin/sh\nps -o sid= -p $$ > "$1.sid"\nprintf "%s\\n%s\\n" "$PWD" "$2" > "$1"\nsleep 2\nexit 7\n')
    gui.chmod(0o755)
    marker = p/'marker'
    start = time.monotonic()
    r = subprocess.run([exe, marker, 'argument with spaces'], cwd=p, capture_output=True, timeout=5)
    assert r.returncode == 0, r.stderr
    assert time.monotonic()-start < 1.5, 'launcher waited for GUI fixture'
    deadline = time.monotonic()+3
    while not marker.exists() and time.monotonic()<deadline: time.sleep(.02)
    assert marker.read_text().splitlines() == [str(p), 'argument with spaces']
    assert int((p/'marker.sid').read_text()) != os.getsid(0)
    result = subprocess.run([exe, '--wait', marker, 'foreground'], cwd=p, timeout=5)
    assert result.returncode == 7
    gui.unlink()
    assert subprocess.run([exe], capture_output=True).returncode != 0
print('Detached launch, session separation, argument forwarding, foreground mode and missing executable passed')
