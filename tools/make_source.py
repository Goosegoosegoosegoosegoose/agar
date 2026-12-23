"""Writes apps.json, the list AltStore reads. Usage: make_source.py VERSION BUILD OWNER/REPO FOLDER"""
import datetime, json, os, sys
version, build, repo, out = sys.argv[1:]
files = f"https://github.com/{repo}/releases"
app = {
    "name": "Petri", "bundleIdentifier": "lab.science.agar", "developerName": "S.C.I.E.N.C.E.",
    "subtitle": "Push buttons, make sound", "category": "utilities", "tintColor": "#8C3A1F",
    "localizedDescription": "A sequencer you play on a grid of lit keys. It runs in AUM as a MIDI plugin. Make patterns, draw notes, and learn the scale while you play.",
    "iconURL": f"{files}/latest/download/icon.png",
    "versions": [{
        "version": version, "buildVersion": build,
        "date": datetime.datetime.now(datetime.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ"),
        "localizedDescription": "The name is Petri now, with a Greek look in Papyrus and Night. New: Biblion, a piano roll on the grid and on the screen. New: Learn, with 50 short theory pages and four practice games. For your own heading font, hold the word Petri in the window.",
        "downloadURL": f"{files}/download/v{version}/Agar.ipa",
        "size": os.path.getsize(f"{out}/Agar.ipa"), "minOSVersion": "15.0"}],
    "appPermissions": {"entitlements": [], "privacy": {}},
}
json.dump({"name": "S.C.I.E.N.C.E. lab", "website": f"https://github.com/{repo}", "apps": [app], "news": []},
          open(f"{out}/apps.json", "w"), indent=2)
