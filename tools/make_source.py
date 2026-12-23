"""Writes apps.json, the list AltStore reads. Usage: make_source.py VERSION BUILD OWNER/REPO FOLDER"""
import datetime, json, os, sys
version, build, repo, out = sys.argv[1:]
files = f"https://github.com/{repo}/releases"
app = {
    "name": "Petri", "bundleIdentifier": "lab.science.agar", "developerName": "S.C.I.E.N.C.E.",
    "subtitle": "Push buttons, make sound", "category": "utilities", "tintColor": "#8C3A1F",
    "localizedDescription": "New: Help. Press the yellow key in the bottom row, or ? in the window. It shows what every key of the page does; press any key to read about it. Biblion is now next to Euclid, and Petri is the third mode key. Bank gave its place to Help: the banks are in row 2 of Patterns. The Scale page says which notes a scale moved. Close AUM completely after updating.",
    "iconURL": f"{files}/latest/download/icon.png",
    "versions": [{
        "version": version, "buildVersion": build,
        "date": datetime.datetime.now(datetime.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ"),
        "localizedDescription": "New: Help. Press the yellow key in the bottom row, or ? in the window. It shows what every key of the page does; press any key to read about it. Biblion is now next to Euclid, and Petri is the third mode key. Bank gave its place to Help: the banks are in row 2 of Patterns. The Scale page says which notes a scale moved. Close AUM completely after updating.",
        "downloadURL": f"{files}/download/v{version}/Agar.ipa",
        "size": os.path.getsize(f"{out}/Agar.ipa"), "minOSVersion": "15.0"}],
    "appPermissions": {"entitlements": [], "privacy": {}},
}
json.dump({"name": "S.C.I.E.N.C.E. lab", "website": f"https://github.com/{repo}", "apps": [app], "news": []},
          open(f"{out}/apps.json", "w"), indent=2)
