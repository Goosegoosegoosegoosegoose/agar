"""Writes apps.json, the list AltStore reads. Usage: make_source.py VERSION BUILD OWNER/REPO FOLDER"""
import datetime, json, os, sys
version, build, repo, out = sys.argv[1:]
files = f"https://github.com/{repo}/releases"
app = {
    "name": "Petri", "bundleIdentifier": "lab.science.agar", "developerName": "S.C.I.E.N.C.E.",
    "subtitle": "Push buttons, make sound", "category": "utilities", "tintColor": "#8C3A1F",
    "localizedDescription": "New: another Root takes the whole track to the new key, chords, melody and drawn notes. Before, only the notes that didn't fit moved. The same root always gives the same notes, so you can try keys and come back. With several tracks chosen they all change key together; leave drum tracks out. A round can have a key of its own: choose the round on the Cycles page, then a root on the Scale page. Close AUM completely after updating.",
    "iconURL": f"{files}/latest/download/icon.png",
    "versions": [{
        "version": version, "buildVersion": build,
        "date": datetime.datetime.now(datetime.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ"),
        "localizedDescription": "New: another Root takes the whole track to the new key, chords, melody and drawn notes. Before, only the notes that didn't fit moved. The same root always gives the same notes, so you can try keys and come back. With several tracks chosen they all change key together; leave drum tracks out. A round can have a key of its own: choose the round on the Cycles page, then a root on the Scale page. Close AUM completely after updating.",
        "downloadURL": f"{files}/download/v{version}/Agar.ipa",
        "size": os.path.getsize(f"{out}/Agar.ipa"), "minOSVersion": "15.0"}],
    "appPermissions": {"entitlements": [], "privacy": {}},
}
json.dump({"name": "S.C.I.E.N.C.E. lab", "website": f"https://github.com/{repo}", "apps": [app], "news": []},
          open(f"{out}/apps.json", "w"), indent=2)
