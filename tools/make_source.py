"""Writes apps.json, the list AltStore reads. Usage: make_source.py VERSION BUILD OWNER/REPO FOLDER"""
import datetime, json, os, sys
version, build, repo, out = sys.argv[1:]
files = f"https://github.com/{repo}/releases"
app = {
    "name": "Agar", "bundleIdentifier": "lab.science.agar", "developerName": "S.C.I.E.N.C.E.",
    "subtitle": "A grid sequencer for AUM", "category": "utilities", "tintColor": "#1FA67A",
    "localizedDescription": "A sequencer for the FREEPOET Grid, as a MIDI plugin for AUM. Follows the rules of the Torso T-1.",
    "iconURL": f"{files}/latest/download/icon.png",
    "versions": [{
        "version": version, "buildVersion": build,
        "date": datetime.datetime.now(datetime.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ"),
        "localizedDescription": "Scale learning on the Keys page: five layouts, intervals, finger numbers and a circle of fifths. Every key checked against the T-1's manual. Steps above 16 now play, Style moves with every note, Range and Accent go both ways, Delay goes up to a quarter note. New: change several tracks or steps together, copy (Ctrl and Clear), endless repeats.",
        "downloadURL": f"{files}/download/v{version}/Agar.ipa",
        "size": os.path.getsize(f"{out}/Agar.ipa"), "minOSVersion": "15.0"}],
    "appPermissions": {"entitlements": [], "privacy": {}},
}
json.dump({"name": "S.C.I.E.N.C.E. lab", "website": f"https://github.com/{repo}", "apps": [app], "news": []},
          open(f"{out}/apps.json", "w"), indent=2)
