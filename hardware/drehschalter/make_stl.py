"""Skalenring 1-16 und Drehknopf für den Hex-Drehschalter ECE ERD216RSZ.

Erzeugt skala-ring.stl, skala-schrift.stl, skala-zweifarbig.3mf und knopf.stl.
Maße oben ändern, dann: python3 make_stl.py
Braucht: pip install numpy shapely trimesh manifold3d matplotlib networkx lxml

Die Skala wird mit der Sichtseite nach UNTEN gedruckt (Schrift 0,4 mm tief
eingelassen). Zweifarbig mit Mehrfarbdrucker: skala-zweifarbig.3mf laden,
sie enthält Ring und Schrift als zwei Körper. Ohne Mehrfarbdrucker:
skala-ring.stl dunkel drucken und die eingelassene Schrift mit weißem
Lackstift ausfüllen, überstehende Farbe abwischen.
"""
import math
import numpy as np
import shapely.affinity as sa
from shapely.geometry import Polygon, Point, box
from shapely.ops import unary_union
import trimesh
from matplotlib.textpath import TextPath
from matplotlib.font_manager import FontProperties

RING_INNEN, RING_AUSSEN, RING_DICKE = 13.4, 21.6, 1.2   # Tasche in der Wand: 22,0 x 1,2
SCHRIFT_H, SCHRIFT_TIEFE = 1.9, 0.4                      # Ziffernhöhe; unter 1,8 mm kaum lesbar
RAND = 0.35                                              # Abstand Ziffer zum Außenrand
RICHTUNG = 1            # 1: Zahlen steigen im Uhrzeigersinn (von hinten gesehen), -1: gegen
NUR_UNGERADE = False    # True: nur 1, 3, ... 15 beschriften, Striche für alle
ACHSE_D, ACHSE_SPIEL, KNOPF_D, KNOPF_H, SCHLITZ = 6.0, -0.1, 11.0, 4.0, 0.8
FONT = FontProperties(family="DejaVu Sans", weight="bold")


def glyph(text, size):
    """Text als shapely-Fläche, Ziffernhöhe = size, zentriert."""
    tp = TextPath((0, 0), text, size=1.0, prop=FONT)
    polys = []
    for verts in tp.to_polygons(closed_only=True):
        if len(verts) >= 3:
            polys.append(Polygon(verts).buffer(0))
    # even-odd: outer contours minus holes
    shape = None
    for p in sorted(polys, key=lambda q: -q.area):
        if shape is None:
            shape = p
        elif shape.contains(p):
            shape = shape.difference(p)
        else:
            shape = shape.union(p)
    minx, miny, maxx, maxy = shape.bounds
    k = size / (maxy - miny)
    shape = sa.scale(shape, k, k, origin=(0, 0))
    minx, miny, maxx, maxy = shape.bounds
    return sa.translate(shape, -(minx + maxx) / 2, -(miny + maxy) / 2)


def ring2d():
    return Point(0, 0).buffer(RING_AUSSEN / 2, 256).difference(Point(0, 0).buffer(RING_INNEN / 2, 256))


def marks2d(richtung=RICHTUNG, nur_ungerade=NUR_UNGERADE):
    parts = []
    for i in range(16):
        a = math.radians(90 + richtung * i * 22.5)  # von der Sichtseite aus im Uhrzeigersinn
        n = i + 1
        g = sa.scale(glyph(str(n), SCHRIFT_H), -1, 1, origin=(0, 0))  # Sichtseite liegt unten
        minx, miny, maxx, maxy = g.bounds
        ext = (maxx - minx) / 2 * abs(math.cos(a)) + (maxy - miny) / 2 * abs(math.sin(a))
        r = RING_AUSSEN / 2 - RAND - ext
        if not nur_ungerade or n % 2 == 1:
            parts.append(sa.translate(g, r * math.cos(a), r * math.sin(a)))
        r0 = RING_INNEN / 2 + 0.15
        r1 = min(r0 + (1.0 if i % 4 == 0 else 0.6), r - ext - 0.25)
        if r1 > r0 + 0.2:
            parts.append(sa.rotate(box(r0, -0.2, r1, 0.2), math.degrees(a), origin=(0, 0)))
    return unary_union(parts).intersection(ring2d())


def extrude(shape, h, z0=0.0):
    geoms = getattr(shape, "geoms", [shape])
    meshes = [trimesh.creation.extrude_polygon(g, h) for g in geoms if g.area > 1e-4]
    m = trimesh.util.concatenate(meshes)
    m.apply_translation([0, 0, z0])
    return m


def skala():
    marks = marks2d()
    schrift = extrude(marks, SCHRIFT_TIEFE)
    ring = trimesh.boolean.union([extrude(ring2d().difference(marks), SCHRIFT_TIEFE),
                                  extrude(ring2d(), RING_DICKE - SCHRIFT_TIEFE, SCHRIFT_TIEFE)],
                                 engine="manifold")
    return ring, schrift


def knopf():
    outer = trimesh.creation.cylinder(radius=KNOPF_D / 2, height=KNOPF_H, sections=128)
    outer.apply_translation([0, 0, KNOPF_H / 2])
    bore_h = KNOPF_H - 0.8
    bore = trimesh.creation.cylinder(radius=(ACHSE_D + ACHSE_SPIEL) / 2, height=bore_h + 0.02, sections=96)
    bore.apply_translation([0, 0, bore_h / 2 - 0.01])
    cuts = [bore]
    slit = trimesh.creation.box([SCHLITZ, KNOPF_D, KNOPF_H - 1.6])
    slit.apply_translation([0, -KNOPF_D / 2, (KNOPF_H - 1.6) / 2 - 0.01])
    cuts.append(slit)
    notch = trimesh.creation.box([1.0, 3.3, 1.0])
    notch.apply_translation([0, KNOPF_D / 2 - 3.2 + 1.65, KNOPF_H - 0.1])
    cuts.append(notch)
    return trimesh.boolean.difference([outer] + cuts, engine="manifold")


if __name__ == "__main__":
    ring, schrift = skala()
    ring.export("skala-ring.stl")
    schrift.export("skala-schrift.stl")
    scene = trimesh.Scene()
    ring.visual.face_colors = [40, 40, 40, 255]
    schrift.visual.face_colors = [255, 255, 255, 255]
    scene.add_geometry(ring, node_name="Ring (dunkel)")
    scene.add_geometry(schrift, node_name="Schrift (hell)")
    scene.export("skala-zweifarbig.3mf")
    k = knopf()
    k.export("knopf.stl")
    for name, m in [("ring", ring), ("schrift", schrift), ("knopf", k)]:
        print(name, "watertight" if m.is_watertight else "NOT watertight", np.round(m.extents, 2))
