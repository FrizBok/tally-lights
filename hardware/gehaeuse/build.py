#!/usr/bin/env python3
"""Exportiert alle Druckteile als STL, je Gerät eine 3MF-Druckplatte und die
Vorschaubilder. Braucht OpenSCAD (2021.01 oder neuer), xvfb-run für die Bilder
und: pip install trimesh networkx

    python3 build.py            # alles
    python3 build.py --no-png   # ohne Bilder
    python3 build.py --check    # nur Kollisionsprüfung Module gegen Gehäuse
"""
import os
import subprocess
import sys

import trimesh

HERE = os.path.dirname(os.path.abspath(__file__))
STL = os.path.join(HERE, "stl")
IMG = os.path.join(HERE, "img")

PARTS = {
    "tally-a.scad": [
        ("body", "tally-a-gehaeuse"),
        ("lid", "tally-a-deckel"),
        ("diffusor", "tally-a-diffusor"),
        ("knob", "tally-a-tasterknopf"),
    ],
    "station.scad": [
        ("tray", "station-wanne"),
        ("hood", "station-haube"),
        ("front", "station-blende"),
        ("ear10", "station-rackohr-10zoll-rechts"),
        ("ear10l", "station-rackohr-10zoll-links"),
        ("ear19", "station-rackohr-19zoll-rechts"),
        ("ear19l", "station-rackohr-19zoll-links"),
        ("ear19x2", "station-rackohr-19zoll-doppel-rechts"),
        ("ear19x2l", "station-rackohr-19zoll-doppel-links"),
        ("joiner19x2", "station-verbinder-19zoll-doppel"),
    ],
}
PLATES = {   # 3MF-Druckplatte (passt auf 180 x 180); Stationsteile einzeln drucken
    "tally-a": ["tally-a-gehaeuse", "tally-a-deckel", "tally-a-tasterknopf"],
}
N_MODULES = {"tally-a.scad": 17, "station.scad": 14}
# erwartete Berührungen (Modul sitzt auf Stiften / im Einsatz)
EXPECTED = {("tally-a.scad", 7): "OLED auf den Stiften", ("tally-a.scad", 11): "1/4\"-Einsatz im Loch"}

VIEWS = [
    ("tally-a.scad", "tally-a-vorne.png", ["-D", 'PART="assembly"', "--camera=0,0,0,62,0,325,230"]),
    ("tally-a.scad", "tally-a-hinten.png", ["-D", 'PART="assembly"', "--camera=0,0,0,62,0,215,230"]),
    ("tally-a.scad", "tally-a-explosion.png", ["-D", 'PART="assembly"', "-D", "EXPLODE=22", "--camera=0,0,0,58,0,215,300"]),
    ("tally-a.scad", "tally-a-offen.png", ["-D", 'PART="open"', "--camera=0,0,0,40,0,200,230"]),
    ("tally-a.scad", "tally-a-rechts.png", ["-D", 'PART="assembly"', "--camera=0,0,0,80,0,90,200"]),
    ("tally-a.scad", "tally-a-unten.png", ["-D", 'PART="body"', "--camera=0,0,0,210,0,20,200"]),
    ("tally-a.scad", "tally-a-links.png", ["-D", 'PART="assembly"', "--camera=0,0,0,80,0,270,200"]),
    ("station.scad", "station-vorne.png", ["-D", 'PART="assembly"', "--camera=0,0,0,65,0,20,420"]),
    ("station.scad", "station-explosion.png", ["-D", 'PART="assembly"', "-D", "EXPLODE=34", "--camera=0,0,0,55,0,25,480"]),
    ("station.scad", "station-hinten.png", ["-D", 'PART="assembly"', "--camera=0,0,0,62,0,200,420"]),
    ("station.scad", "station-offen.png", ["-D", 'PART="open"', "--camera=0,0,0,50,0,20,420"]),
    ("station.scad", "station-rack-10zoll.png", ["-D", 'PART="rack10"', "--camera=0,0,0,70,0,25,520"]),
]


def scad(src, args, out, allow_empty=False):
    cmd = ["openscad", *args, "-o", out, os.path.join(HERE, src)]
    r = subprocess.run(cmd, capture_output=True, text=True)
    empty = "top level object is empty" in r.stderr
    if (r.returncode != 0 or "ERROR" in r.stderr) and not (allow_empty and empty):
        sys.exit(f"OpenSCAD-Fehler bei {out}:\n{r.stderr}")
    return r.stderr


def export_parts():
    os.makedirs(STL, exist_ok=True)
    meshes = {}
    for src, parts in PARTS.items():
        for part, name in parts:
            out = os.path.join(STL, name + ".stl")
            scad(src, ["-D", f'PART="{part}"'], out)
            m = trimesh.load(out)
            m.merge_vertices()
            ok = m.is_watertight and len(m.split(only_watertight=False)) == 1
            print(f"{name:38s} {m.extents.round(1)}  {'ok' if ok else 'NICHT DICHT'}")
            if not ok:
                sys.exit(1)
            m.export(out)
            meshes[name] = m
    for plate, names in PLATES.items():
        scene = trimesh.Scene()
        x = 0.0
        for n in names:
            m = meshes[n].copy()
            m.apply_translation([x - m.bounds[0][0], -m.bounds[0][1], -m.bounds[0][2]])
            x += m.extents[0] + 8
            scene.add_geometry(m, node_name=n, geom_name=n)
        scene.export(os.path.join(STL, plate + ".3mf"))
        print(f"{plate}.3mf: {', '.join(names)}")


def check():
    bad = 0
    for src, n in N_MODULES.items():
        for i in range(n):
            err = scad(src, ["-D", 'PART="check"', "-D", f"CHK={i}"], f"/tmp/check_{i}.stl", allow_empty=True)
            if "empty" in err.lower():
                continue
            m = trimesh.load(f"/tmp/check_{i}.stl")
            vol = abs(m.volume) if len(m.faces) else 0.0
            note = EXPECTED.get((src, i))
            if vol < 0.01 or note:
                print(f"{src} Modul {i}: Berührung ({note or 'nur Fläche'})")
                continue
            bad += 1
            print(f"{src} Modul {i}: KOLLISION {vol:.1f} mm³ bei {m.bounds.round(1).tolist()}")
    print("Kollisionsprüfung:", "ok" if bad == 0 else f"{bad} Kollisionen")
    return bad == 0


def renders():
    os.makedirs(IMG, exist_ok=True)
    for src, name, args in VIEWS:
        out = os.path.join(IMG, name)
        subprocess.run(["xvfb-run", "-a", "-s", "-screen 0 1600x1200x24", "openscad", *args,
                        "--imgsize=1600,1100", "--projection=p", "--autocenter", "--viewall",
                        "--colorscheme=Tomorrow", "-o", out, os.path.join(HERE, src)],
                       check=True, capture_output=True)
        print("Bild", name)


SECTIONS = [  # Datei, Schnitt-X, Teile/Module mit Farbe und Beschriftung
    ("tally-a.scad", "tally-a-schnitt.png", 46.9, "Tally A: Längsschnitt durch den Taster (X = 46,9)", [
        ('PART="body"', "#3b3f45", "Gehäuse"), ('PART="lid_in_place"', "#5a606a", "Deckel"),
        ('PART="diffusor_in_place"', "#f0c8c8", "Diffusor"),
        *[(f'PART="mod"; MOD={i}', c, n) for i, c, n in [
            (0, "#2b2e33", "LiPo"), (1, "#1f7a3e", "Lochraster"), (4, "#2850a0", "Ladeplatine"),
            (6, "#3a7a50", "Boost"), (7, "#2a4fa8", "OLED"), (9, "#e0262f", "Lichtleiste"),
            (12, "#d9a441", "Antenne"), (11, "#c8a24a", "1/4\"-Einsatz"), (10, "#8e44ad", "Taster"),
            (13, "#dddddd", "Knopf")]]]),
    ("tally-a.scad", "tally-a-schnitt-schalter.png", 68, "Tally A: Schnitt durch den Ein/Aus-Schalter (X = 68)", [
        ('PART="body"', "#3b3f45", "Gehäuse"), ('PART="lid_in_place"', "#5a606a", "Deckel"),
        ('PART="diffusor_in_place"', "#f0c8c8", "Diffusor"),
        *[(f'PART="mod"; MOD={i}', c, n) for i, c, n in [
            (0, "#2b2e33", "LiPo"), (1, "#1f7a3e", "Lochraster"), (4, "#2850a0", "Ladeplatine"),
            (6, "#3a7a50", "Boost"), (14, "#c8ccd2", "Schiebeschalter"), (15, "#222222", "Schiebeknopf")]]]),
    ("tally-a.scad", "tally-a-schnitt-xiao.png", 16.4, "Tally A: Schnitt durch XIAO und USB-C links (X = 16,4)", [
        ('PART="body"', "#3b3f45", "Gehäuse"), ('PART="lid_in_place"', "#5a606a", "Deckel"),
        ('PART="diffusor_in_place"', "#f0c8c8", "Diffusor"),
        *[(f'PART="mod"; MOD={i}', c, n) for i, c, n in [
            (0, "#2b2e33", "LiPo"), (1, "#1f7a3e", "Lochraster"), (2, "#c9ccd0", "XIAO"),
            (7, "#2a4fa8", "OLED"), (9, "#e0262f", "Lichtleiste"), (12, "#d9a441", "Antenne")]]]),
    ("station.scad", "station-schnitt.png", 118, "Station: Schnitt durch den Drehgeber (X = 118)", [
        ('PART="tray"', "#2b2e33", "Wanne"), ('PART="hood_in_place"', "#4a4f57", "Haube"),
        ('PART="front_in_place"', "#1d2024", "Blende"),
        *[(f'PART="mod"; MOD={i}', c, n) for i, c, n in [
            (0, "#111111", "Display"), (1, "#c8a96a", "Bedienplatine"), (2, "#666666", "Drehgeber"),
            (3, "#999999", "Gewindehals"), (4, "#333333", "Knopf"), (6, "#1d6b3a", "Olimex"),
            (7, "#bbbbbb", "RJ45"), (8, "#33aa33", "PoE-Teil")]]]),
]


def sections():
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt
    from matplotlib.patches import Polygon as P
    for src, name, x, title, items in SECTIONS:
        fig, ax = plt.subplots(figsize=(10, 6.2) if "station" in src else (8, 7.5), dpi=160)
        handles = []
        for defs, color, label in items:
            out = "/tmp/sec.stl"
            err = scad(src, ["-D", defs.split(";")[0]] + (["-D", defs.split(";")[1].strip()] if ";" in defs else []), out, allow_empty=True)
            if "empty" in err.lower():
                continue
            m = trimesh.load(out)
            sec = m.section(plane_origin=[x, 0, 0], plane_normal=[1, 0, 0])
            if sec is None:
                continue
            pl, _ = sec.to_2D(to_2D=[[0, 1, 0, 0], [0, 0, 1, 0], [1, 0, 0, -x], [0, 0, 0, 1]])
            for poly in pl.polygons_full:
                ax.add_patch(P(list(poly.exterior.coords), closed=True, fc=color, ec="#111", lw=0.4))
                for hole in poly.interiors:
                    ax.add_patch(P(list(hole.coords), closed=True, fc="white", ec="#111", lw=0.4))
            handles.append(plt.Rectangle((0, 0), 1, 1, fc=color, ec="#111", label=label))
        ax.set_aspect("equal"); ax.autoscale_view(); ax.margins(0.04)
        ax.set_xlabel("Y in mm (vorne → hinten)"); ax.set_ylabel("Z in mm"); ax.set_title(title, fontsize=11)
        ax.grid(alpha=0.25)
        ax.legend(handles=handles, loc="upper left", bbox_to_anchor=(1.01, 1), fontsize=8, frameon=False)
        fig.tight_layout(); fig.savefig(os.path.join(IMG, name)); plt.close(fig)
        print("Bild", name)


if __name__ == "__main__":
    if "--check" in sys.argv:
        sys.exit(0 if check() else 1)
    export_parts()
    if not check():
        sys.exit(1)
    if "--no-png" not in sys.argv:
        renders()
        sections()
