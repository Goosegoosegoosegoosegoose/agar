"""Writes apps.json, the list AltStore reads. Usage: make_source.py VERSION BUILD OWNER/REPO FOLDER"""
import datetime, json, os, sys
version, build, repo, out = sys.argv[1:]
files = f"https://github.com/{repo}/releases"
app = {
    "name": "Petri", "bundleIdentifier": "lab.science.agar", "developerName": "S.C.I.E.N.C.E.",
    "subtitle": "Push buttons, make sound", "category": "utilities", "tintColor": "#8C3A1F",
    "localizedDescription": "New: the iPad shows only the page that is open on the grid, with a name above every group of keys and one panel that says what it is set to. Tap a parameter to open its page, hold it to see all 7 tracks. Help: press the yellow key in the bottom row, or ? in the window, and then any key to read what it does. Biblion is next to Euclid now, and Petri is the third mode key. The paper that Pulses comes from is in Learn, with its rhythms to play. Pulses names a rhythm when it is a known one. Close AUM completely after updating.",
    "iconURL": f"{files}/latest/download/icon.png",
    "versions": [{
        "version": version, "buildVersion": build,
        "date": datetime.datetime.now(datetime.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ"),
        "localizedDescription": "New: the iPad shows only the page that is open on the grid, with a name above every group of keys and one panel that says what it is set to. Tap a parameter to open its page, hold it to see all 7 tracks. Help: press the yellow key in the bottom row, or ? in the window, and then any key to read what it does. Biblion is next to Euclid now, and Petri is the third mode key. The paper that Pulses comes from is in Learn, with its rhythms to play. Pulses names a rhythm when it is a known one. Close AUM completely after updating.",
        "downloadURL": f"{files}/download/v{version}/Agar.ipa",
        "size": os.path.getsize(f"{out}/Agar.ipa"), "minOSVersion": "15.0"}],
    "appPermissions": {"entitlements": [], "privacy": {}},
}
json.dump({"name": "S.C.I.E.N.C.E. lab", "website": f"https://github.com/{repo}", "apps": [app], "news": []},
          open(f"{out}/apps.json", "w"), indent=2)
