import subprocess, sys
jobs = [
    ("KV-2 heavy tank 1940_ba8b84.glb", "kv2"),
    ("WW2 German Tiger_4e40ed.glb", "tiger"),
    ("IS2 Heavy Tank_4ecb3d.glb", "is2"),
    ("German-panzer tank_468e58.glb", "panzer"),
    ("Cruiser, Mk II (A10) British WW2 Tank_86106c.glb", "cruiser"),
    ("M4A3E8 Sherman Tank (Raw Scan)_a3763a.glb", "sherman"),
    ("KV1-E WW2 Tank_a23d2e.glb", "kv1"),
]
src = "/Users/rhamidov/Documents/Default Project/ww2_tanks_ccby/"
for f, name in jobs:
    print("==", name, flush=True)
    subprocess.run([sys.executable, "tools_tankpipe.py", src + f, "assets/models/" + name])
print("batch-done")
