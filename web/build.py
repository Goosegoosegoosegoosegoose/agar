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
def letters(path):  # the same font, only packed smaller
    f = TTFont(f"{root}/{path}.ttf"); f.flavor = "woff2"; b = io.BytesIO(); f.save(b); return b.getvalue()
def songs():  # songs/1 First light 100.txt
    all = []
    for path in sorted(glob.glob(f"{web}/songs/*.txt")):
        _, name, tempo = re.fullmatch(r"(\d+) (.+) (\d+)\.txt", os.path.basename(path)).groups()
        all.append({"name": name, "tempo": int(tempo), "text": open(path).read()})
    return all

if __name__ == "__main__":
    out, version = sys.argv[1:3]; site = sys.argv[3] if len(sys.argv) > 3 else ""
    script = "\n".join(open(f"{web}/{f}").read() for f in ("pen.js", "sound.js", "petri.js")).replace("@VERSION@", version)
    script = f'const CORE = "{b64(core())}";\nconst SONGS = {json.dumps(songs())};\n' + script
    page = open(f"{web}/page.html").read().replace("@GREEK@", b64(letters("web/fonts/GFSNeohellenicBold"))).replace("@PLAIN@", b64(letters("web/fonts/GFSNeohellenic"))).replace("@SITE@", site).replace("@SCRIPT@", script.replace("</script", "<\\/script"))
    assert not re.search(r"@[A-Z]+@", re.sub(r'"[A-Za-z0-9+/=]{1000,}"', "", page)), "a gap was not filled"
    open(out, "w").write(page)
    print(out, len(page) // 1024, "KB")
