"""Writes apps.json, the list AltStore reads. Usage: make_source.py VERSION BUILD OWNER/REPO FOLDER"""
import datetime, json, os, sys
version, build, repo, out = sys.argv[1:]
files = f"https://github.com/{repo}/releases"
app = {
    "name": "Petri", "bundleIdentifier": "lab.science.agar", "developerName": "S.C.I.E.N.C.E.",
    "subtitle": "Push buttons, make sound", "category": "utilities", "tintColor": "#8C3A1F",
    "localizedDescription": "New: Petri can make sound. A second plugin, Petri with sounds, is an instrument: load it in an AUM audio channel and it plays its tracks itself. It still sends their notes to your synths, and it starts with the song of your last Petri. The Sound key (row 7, key 8) chooses between 22 sounds and sets them. If your instrument has pads with lights, the Pads key on the Channel page shows the scale on them. The layouts start with One position now; Five notes is gone. Close AUM completely after updating.",
    "iconURL": f"{files}/latest/download/icon.png",
    "versions": [{
        "version": version, "buildVersion": build,
        "date": datetime.datetime.now(datetime.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ"),
        "localizedDescription": "New: Petri can make sound. A second plugin, Petri with sounds, is an instrument: load it in an AUM audio channel and it plays its tracks itself. It still sends their notes to your synths, and it starts with the song of your last Petri. The Sound key (row 7, key 8) chooses between 22 sounds and sets them. If your instrument has pads with lights, the Pads key on the Channel page shows the scale on them. The layouts start with One position now; Five notes is gone. Close AUM completely after updating.",
        "downloadURL": f"{files}/download/v{version}/Agar.ipa",
        "size": os.path.getsize(f"{out}/Agar.ipa"), "minOSVersion": "15.0"}],
    "appPermissions": {"entitlements": [], "privacy": {}},
}
json.dump({"name": "S.C.I.E.N.C.E. lab", "website": f"https://github.com/{repo}", "apps": [app], "news": []},
          open(f"{out}/apps.json", "w"), indent=2)
