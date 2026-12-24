"""Builds Petri in the browser: one HTML file with the core, the letters and the songs in it.
Usage: build.py OUT.html VERSION [SITE]. Needs: pip install ziglang fonttools brotli"""
import base64, glob, io, json, os, re, subprocess, sys, tempfile
from fontTools.ttLib import TTFont

web = os.path.dirname(os.path.abspath(__file__)); root = os.path.dirname(web)
b64 = lambda b: base64.b64encode(b).decode()
def core():
    out = os.path.join(tempfile.mkdtemp(), "petri.wasm")
    subprocess.check_call([sys.executable, "-m", "ziglang", "cc", "-target", "wasm32-wasi", "-mexec-model=reactor", "-std=gnu11", "-O2", "-s", "-DAGAR_LETTER=.43", "-o", out,
                           *sorted(glob.glob(f"{root}/core/*.c")), f"{web}/petri.c", "-Wl,-z,stack-size=4194304"])
    return open(out, "rb").read()
def voices():  # the sound models, a second WebAssembly file that runs beside the page
    out = os.path.join(tempfile.mkdtemp(), "voices.wasm")
    files = [f for f in glob.glob(f"{root}/dsp/**/*.cc", recursive=True)]
    subprocess.check_call([sys.executable, "-m", "ziglang", "c++", "-target", "wasm32-wasi", "-mexec-model=reactor", "-std=gnu++11", "-O3", "-ffast-math", "-s", "-w", "-fno-exceptions", "-fno-rtti",
                           "-DTEST", f"-I{root}/dsp", "-o", out, *sorted(files), "-Wl,-z,stack-size=65536", "-Wl,--gc-sections"])  # TEST: plain C++ in place of ARM instructions
    return open(out, "rb").read()
def letters(path):  # the same font, only packed smaller
    f = TTFont(f"{root}/{path}.ttf"); f.flavor = "woff2"; b = io.BytesIO(); f.save(b); return b.getvalue()
def songs():  # songs/1 First light 100.txt
    all = []
    for path in sorted(glob.glob(f"{web}/songs/*.txt")):
        _, name, tempo = re.fullmatch(r"(\d+) (.+) (\d+)\.txt", os.path.basename(path)).groups()
        all.append({"name": name, "tempo": int(tempo), "text": open(path).read()})
    return all

if __name__ == "__main__":
    if sys.argv[1] == "--voices": open(sys.argv[2], "wb").write(voices()); sys.exit()  # only the sound models, for voices.test.mjs
    out, version = sys.argv[1:3]; site = sys.argv[3] if len(sys.argv) > 3 else ""
    script = "\n".join(open(f"{web}/{f}").read() for f in ("pen.js", "voices.js", "sound.js", "petri.js")).replace("@VERSION@", version)
    script = f'const CORE = "{b64(core())}";\nconst VOICES = "{b64(voices())}";\nconst SONGS = {json.dumps(songs())};\n' + script
    page = open(f"{web}/page.html").read().replace("@GREEK@", b64(letters("web/fonts/GFSNeohellenicBold"))).replace("@PLAIN@", b64(letters("web/fonts/GFSNeohellenic"))).replace("@SITE@", site).replace("@LICENSE@", open(f"{root}/dsp/LICENSE").read()).replace("@SCRIPT@", script.replace("</script", "<\\/script"))
    assert not re.search(r"@[A-Z]+@", re.sub(r'"[A-Za-z0-9+/=]{1000,}"', "", page)), "a gap was not filled"
    open(out, "w").write(page)
    print(out, len(page) // 1024, "KB")
