#!/usr/bin/env python3
"""Build the original, offline Explore City district from city/layout.json.

Only Python's standard library is used. OBJ geometry has explicit normals and
metre-scaled UVs. The engine's native OBJ/MTL and SVG importers handle the assets.
The source layout owns map coordinates, building placement and street geometry.
"""

from __future__ import annotations

import argparse
import json
import math
import random
import re
import xml.etree.ElementTree as ET
from collections import defaultdict
from pathlib import Path
from tempfile import TemporaryDirectory

from generate_starters import Function, Raw, color, ext, path, project, vector, write_graph
from generate_starters import Scene as NativeScene

SCRIPT = Path(__file__).resolve()
BUNDLED = SCRIPT.parent.name == "tools"
ROOT = SCRIPT.parent.parent if BUNDLED else SCRIPT.parent / "explore-city"


def resource_identifier(identifier):
    # Resource scene IDs permit ASCII letters, digits and underscores only.
    # Escape signed coordinates and decimal points instead of losing their sign.
    return re.sub(r"[^A-Za-z0-9_]", lambda match: f"_u{ord(match.group()):04x}_", identifier)


def sub(identifier):
    return Raw(f'SubResource("{resource_identifier(identifier)}")')


class Scene(NativeScene):
    """Keep generated scenes byte-identical on Windows and Linux."""

    def write(self, folder, filename="main.oscn"):
        super().write(folder, filename)
        target = folder / filename
        target.write_text(target.read_text(encoding="utf-8").rstrip() + "\n", encoding="utf-8", newline="\n")

    def resource(self, resource_type, identifier, **props):
        return super().resource(resource_type, resource_identifier(identifier), **props)


def write(relative, content):
    target = ROOT / relative
    target.parent.mkdir(parents=True, exist_ok=True)
    target.write_text(content, encoding="utf-8", newline="\n")


def rect(x, z, w, d):
    return Raw(f"Rect2({x}, {z}, {w}, {d})")


class Mesh:
    """Small authoring utility: material-batched, UV-mapped polygon meshes."""

    def __init__(self):
        self.vertices = []
        self.uvs = []
        self.normals = []
        self.faces = defaultdict(list)

    def polygon(self, vertices, normal, material, uv=None):
        start = len(self.vertices) + 1
        self.vertices.extend(vertices)
        self.normals.extend([normal] * len(vertices))
        self.uvs.extend(uv or [(0, 0), (1, 0), (1, 1), (0, 1)][: len(vertices)])
        self.faces[material].append(tuple(range(start, start + len(vertices))))

    def box(self, center, size, material):
        x, y, z = center
        a, b, c = [s / 2 for s in size]
        faces = [
            (
                [(x - a, y - b, z + c), (x + a, y - b, z + c), (x + a, y + b, z + c), (x - a, y + b, z + c)],
                (0, 0, 1),
                size[0],
                size[1],
            ),
            (
                [(x + a, y - b, z - c), (x - a, y - b, z - c), (x - a, y + b, z - c), (x + a, y + b, z - c)],
                (0, 0, -1),
                size[0],
                size[1],
            ),
            (
                [(x + a, y - b, z + c), (x + a, y - b, z - c), (x + a, y + b, z - c), (x + a, y + b, z + c)],
                (1, 0, 0),
                size[2],
                size[1],
            ),
            (
                [(x - a, y - b, z - c), (x - a, y - b, z + c), (x - a, y + b, z + c), (x - a, y + b, z - c)],
                (-1, 0, 0),
                size[2],
                size[1],
            ),
            (
                [(x - a, y + b, z + c), (x + a, y + b, z + c), (x + a, y + b, z - c), (x - a, y + b, z - c)],
                (0, 1, 0),
                size[0],
                size[2],
            ),
            (
                [(x - a, y - b, z - c), (x + a, y - b, z - c), (x + a, y - b, z + c), (x - a, y - b, z + c)],
                (0, -1, 0),
                size[0],
                size[2],
            ),
        ]
        for points, normal, u, v in faces:
            self.polygon(points, normal, material, [(0, 0), (u / 2, 0), (u / 2, v / 2), (0, v / 2)])

    def cylinder(self, center, radius, height, material, segments=12, top_radius=None):
        x, y, z = center
        r2 = radius if top_radius is None else top_radius
        for i in range(segments):
            a, b = i * math.tau / segments, (i + 1) * math.tau / segments
            c, s, d, t = math.cos(a), math.sin(a), math.cos(b), math.sin(b)
            self.polygon(
                [
                    (x + radius * c, y - height / 2, z + radius * s),
                    (x + r2 * c, y + height / 2, z + r2 * s),
                    (x + r2 * d, y + height / 2, z + r2 * t),
                    (x + radius * d, y - height / 2, z + radius * t),
                ],
                (math.cos((a + b) / 2), 0, math.sin((a + b) / 2)),
                material,
            )
            self.polygon(
                [
                    (x, y + height / 2, z),
                    (x + r2 * d, y + height / 2, z + r2 * t),
                    (x + r2 * c, y + height / 2, z + r2 * s),
                ],
                (0, 1, 0),
                material,
            )
            self.polygon(
                [
                    (x, y - height / 2, z),
                    (x + radius * c, y - height / 2, z + radius * s),
                    (x + radius * d, y - height / 2, z + radius * t),
                ],
                (0, -1, 0),
                material,
            )

    def ellipsoid(self, center, radii, material, segments=16, rings=10):
        """Smooth, UV-mapped canopy lobe with explicit ellipsoid normals."""

        def point(row, column):
            latitude = math.pi * row / rings
            longitude = math.tau * column / segments
            unit = (
                math.sin(latitude) * math.cos(longitude),
                math.cos(latitude),
                math.sin(latitude) * math.sin(longitude),
            )
            vertex = tuple(center[i] + radii[i] * unit[i] for i in range(3))
            normal = tuple(unit[i] / radii[i] for i in range(3))
            length = math.sqrt(sum(component * component for component in normal))
            return vertex, tuple(component / length for component in normal), (column / segments, row / rings)

        for row in range(rings):
            for column in range(segments):
                corners = [(row, column), (row, column + 1), (row + 1, column + 1), (row + 1, column)]
                if row == 0:
                    corners.pop(1)
                elif row == rings - 1:
                    corners.pop(2)
                samples = [point(r, c) for r, c in corners]
                self.polygon(
                    [sample[0] for sample in samples], samples[0][1], material, [sample[2] for sample in samples]
                )
                self.normals[-len(samples) :] = [sample[1] for sample in samples]

    def beam(self, a, b, radius, material, segments=8):
        delta = [b[i] - a[i] for i in range(3)]
        length = math.sqrt(sum(v * v for v in delta))
        direction = [v / length for v in delta]
        ref = (0, 1, 0) if abs(direction[1]) < 0.95 else (1, 0, 0)
        u = (
            direction[1] * ref[2] - direction[2] * ref[1],
            direction[2] * ref[0] - direction[0] * ref[2],
            direction[0] * ref[1] - direction[1] * ref[0],
        )
        n = math.sqrt(sum(v * v for v in u))
        u = [v / n for v in u]
        v = (
            direction[1] * u[2] - direction[2] * u[1],
            direction[2] * u[0] - direction[0] * u[2],
            direction[0] * u[1] - direction[1] * u[0],
        )
        for i in range(segments):

            def offset(p, angle):
                return tuple(p[j] + radius * (u[j] * math.cos(angle) + v[j] * math.sin(angle)) for j in range(3))

            p, q = i * math.tau / segments, (i + 1) * math.tau / segments
            self.polygon(
                [offset(a, p), offset(a, q), offset(b, q), offset(b, p)],
                tuple(u[j] * math.cos((p + q) / 2) + v[j] * math.sin((p + q) / 2) for j in range(3)),
                material,
            )

    def save(self, filename):
        lines = ["# Original UGN Explore City geometry; meters; explicit UVs and normals", "mtllib city.mtl"]
        for kind, parts in (("v", self.vertices), ("vt", self.uvs), ("vn", self.normals)):
            lines.extend(kind + " " + " ".join(f"{p:.5f}" for p in point) for point in parts)
        for material, faces in sorted(self.faces.items()):
            lines.append("usemtl " + material)
            lines.extend("f " + " ".join(f"{i}/{i}/{i}" for i in face) for face in faces)
        write("assets/meshes/" + filename + ".obj", "\n".join(lines) + "\n")


def textures():
    def create_default(relative, content):
        # Checked-in textures are editable source artwork, like layout.json.
        # Preserve optimized/customized SVGs during geometry regeneration.
        if not (ROOT / relative).exists():
            write(relative, content)

    rng = random.Random(713)
    for name, background, accents in (
        ("concrete", "#c9c3b4", ["#bcb5a6", "#d6d1c5"]),
        ("brick", "#9e6954", ["#ad7862", "#825849"]),
        ("asphalt", "#42494b", ["#555c5e", "#333a3d"]),
        ("paving", "#beb8a8", ["#aba696", "#c7c2b6"]),
    ):
        elements = [
            f'<svg xmlns="http://www.w3.org/2000/svg" width="128" height="128"><rect width="128" height="128" fill="{background}"/>'
        ]
        for _ in range(190):
            x, y = rng.randrange(128), rng.randrange(128)
            elements.append(f'<rect x="{x}" y="{y}" width="2" height="1" fill="{rng.choice(accents)}"/>')
        if name == "brick":
            for row in range(8):
                elements.append(f'<path d="M0 {row * 16}H128" stroke="#c4b4a2" stroke-width="1.2"/>')
                for col in range(5):
                    x = col * 32 + (16 if row % 2 else 0)
                    elements.append(f'<path d="M{x} {row * 16}v16" stroke="#c4b4a2" stroke-width="1"/>')
        if name == "paving":
            elements.append(
                '<path d="M0 0H128V128H0Z M64 0V128 M0 64H128" fill="none" stroke="#8b897f" stroke-width="1"/>'
            )
        elements.append("</svg>")
        create_default(f"assets/textures/{name}.svg", "\n".join(elements) + "\n")
    create_default(
        "assets/textures/roughness.svg",
        '<svg xmlns="http://www.w3.org/2000/svg" width="8" height="8"><rect width="8" height="8" fill="#d0d0d0"/></svg>\n',
    )
    create_default(
        "assets/textures/concrete_normal.svg",
        '<svg xmlns="http://www.w3.org/2000/svg" width="8" height="8"><rect width="8" height="8" fill="#8080ff"/><path d="M0 0H8 M0 4H8" stroke="#7e82ff"/></svg>\n',
    )
    materials = {
        "limestone": ((0.7, 0.69, 0.65), "concrete", 0.02),
        "brick": ((1, 1, 1), "brick", 0.02),
        "concrete": ((0.48, 0.5, 0.5), "concrete", 0.02),
        "asphalt": ((1, 1, 1), "asphalt", 0.02),
        "paving": ((1, 1, 1), "paving", 0.02),
        "glass": ((0.15, 0.3, 0.36), None, 0.72),
        "glass_light": ((0.33, 0.47, 0.5), None, 0.6),
        "frame": ((0.16, 0.2, 0.22), None, 0.75),
        "metal": ((0.42, 0.46, 0.46), None, 0.7),
        "white": ((0.65, 0.65, 0.61), None, 0.02),
        "dark": ((0.055, 0.065, 0.07), None, 0.04),
        "wood": ((0.34, 0.2, 0.11), None, 0.02),
        "leaf": ((0.08, 0.2, 0.07), None, 0.01),
        "leaf_light": ((0.15, 0.29, 0.1), None, 0.01),
        "red": ((0.53, 0.15, 0.1), None, 0.3),
        "car": ((0.16, 0.38, 0.4), None, 0.65),
        "yellow": ((0.94, 0.68, 0.18), None, 0.02),
        "signal_red": ((0.85, 0.08, 0.04), None, 0.02),
    }
    lines = ["# Original UGN materials. Imported by native Wavefront PBR parser."]
    for name, (rgb, texture, metallic) in materials.items():
        lines += ["newmtl " + name, "Kd " + " ".join(str(c) for c in rgb), f"Ks {metallic} {metallic} {metallic}"]
        if texture:
            lines += [f"map_Kd ../textures/{texture}.svg", "map_Ns ../textures/roughness.svg"]
            if texture == "concrete":
                lines.append("map_bump ../textures/concrete_normal.svg")
        lines.append("")
    write("assets/meshes/city.mtl", "\n".join(lines))


ARCHETYPES = {
    "limestone_arcade": (22, 20, 18, "limestone", False),
    "copper_lofts": (20, 18, 22, "brick", False),
    "glass_office": (24, 42, 22, "concrete", True),
    "terrace_apartments": (22, 27, 22, "limestone", False),
    "market_hall": (26, 10, 20, "brick", False),
    "civic_gallery": (28, 15, 26, "limestone", False),
}


def building_mesh(name, spec):
    width, height, depth, wall, office = spec
    mesh = Mesh()
    mesh.box((0, height / 2, 0), (width, height, depth), wall)
    mesh.box((0, 0.25, 0), (width + 0.5, 0.5, depth + 0.5), "concrete")
    mesh.box((0, height - 0.25, 0), (width + 0.7, 0.5, depth + 0.7), "white")
    # Cornice courses, a recessed roof, parapet coping and rooftop plant.
    for floor in range(1, round(height / 3.4)):
        y = floor * 3.4 + 0.1
        mesh.box((0, y, 0), (width + 0.12, 0.18, depth + 0.12), "frame" if office else "limestone")
    for z in (-depth / 2, depth / 2):
        mesh.box((0, height + 0.4, z), (width + 0.35, 0.8, 0.25), "limestone")
    for x in (-width / 2, width / 2):
        mesh.box((x, height + 0.4, 0), (0.25, 0.8, depth + 0.35), "limestone")
    mesh.box((0, height + 0.55, 0), (width * 0.5, 1.1, depth * 0.25), "metal")
    for x in (-2, 2):
        mesh.cylinder((x, height + 1.15, 0), 0.65, 0.12, "dark", 12)
    # Four street-visible facades, modeled inset glass, mullions and sills.
    for axis, span, front in ((0, width, depth / 2), (2, depth, width / 2)):
        columns = max(3, int(span / 3.2))
        for sign in (-1, 1):
            for column in range(columns):
                horizontal = -span / 2 + (column + 0.5) * span / columns
                for floor in range(max(1, int((height - 3.8) / 3.4))):
                    y = 5.1 + floor * 3.4
                    pane = "glass_light" if (column + floor) % 4 == 0 else "glass"
                    pos = (
                        (horizontal, y, sign * (front + 0.06)) if axis == 0 else (sign * (front + 0.06), y, horizontal)
                    )
                    size = (2.25, 2.15, 0.08) if axis == 0 else (0.08, 2.15, 2.25)
                    mesh.box(pos, size, pane)
                    for side in (-1, 1):
                        p = (
                            (horizontal + side * 1.18, y, sign * (front + 0.13))
                            if axis == 0
                            else (sign * (front + 0.13), y, horizontal + side * 1.18)
                        )
                        s = (0.12, 2.35, 0.2) if axis == 0 else (0.2, 2.35, 0.12)
                        mesh.box(p, s, "frame")
                    sill = (
                        (horizontal, y - 1.18, sign * (front + 0.16))
                        if axis == 0
                        else (sign * (front + 0.16), y - 1.18, horizontal)
                    )
                    mesh.box(sill, (2.6, 0.16, 0.38) if axis == 0 else (0.38, 0.16, 2.6), "white")
                    if name == "terrace_apartments" and axis == 0 and floor % 2 == 0:
                        mesh.box((horizontal, y - 1.3, sign * (front + 0.72)), (2.8, 0.18, 1.4), "concrete")
                        mesh.box((horizontal, y - 0.85, sign * (front + 1.3)), (2.8, 0.85, 0.08), "frame")
    # Shop glazing and doors on both principal elevations, with fabric awnings.
    for sign in (-1, 1):
        for x in (-width * 0.32, 0, width * 0.32):
            mesh.box((x, 1.6, sign * (depth / 2 + 0.1)), (width * 0.25, 2.7, 0.14), "glass")
            mesh.box((x, 1.6, sign * (depth / 2 + 0.22)), (0.1, 2.8, 0.12), "frame")
            mesh.box((x, 3.25, sign * (depth / 2 + 0.7)), (width * 0.29, 0.25, 1.7), "car" if office else "red")
        for x in (-width / 2, width / 2):
            mesh.box((x, 1.8, sign * (depth / 2 + 0.15)), (0.45, 3.6, 0.4), "limestone")
    mesh.save(name)


def props_meshes():
    tree = Mesh()
    tree.cylinder((0, 1.6, 0), 0.2, 3.2, "wood", 10, 0.13)
    for x, z in ((-0.85, 0.1), (0.75, -0.4), (0.3, 0.85)):
        tree.beam((0, 2.2, 0), (x, 4, z), 0.08, "wood")
    for position, size, material in (
        ((-0.7, 4.0, -0.1), (1.3, 1.5, 1.25), "leaf"),
        ((0.8, 4.3, -0.3), (1.3, 1.6, 1.25), "leaf_light"),
        ((0.25, 4.2, 0.85), (1.4, 1.4, 1.15), "leaf"),
        ((-0.1, 5.15, -0.2), (1.45, 1.35, 1.3), "leaf_light"),
    ):
        tree.ellipsoid(position, size, material)
    tree.save("street_tree")
    bench = Mesh()
    for z in (-0.2, 0, 0.2):
        bench.box((0, 0.52, z), (1.8, 0.1, 0.14), "wood")
    for y in (0.9, 1.15):
        bench.box((0, y, 0.3), (1.8, 0.15, 0.1), "wood")
    for x in (-0.65, 0.65):
        bench.box((x, 0.25, 0), (0.1, 0.5, 0.6), "frame")
        bench.box((x, 0.8, 0.28), (0.08, 0.9, 0.1), "frame")
    bench.save("bench")
    lamp = Mesh()
    lamp.cylinder((0, 0.12, 0), 0.3, 0.24, "frame")
    lamp.cylinder((0, 3.5, 0), 0.095, 7, "frame", 10, 0.065)
    lamp.box((0.8, 6.9, 0), (1.7, 0.12, 0.12), "frame")
    lamp.box((1.5, 6.8, 0), (0.8, 0.12, 0.38), "white")
    lamp.save("streetlight")
    stop = Mesh()
    for x in (-1.5, 1.5):
        stop.box((x, 1.4, 0.5), (0.08, 2.8, 0.08), "frame")
    stop.box((0, 2.85, 0), (3.5, 0.16, 1.8), "metal")
    stop.box((0, 1.4, 0.57), (3, 2.5, 0.06), "glass_light")
    stop.box((0, 0.55, 0.2), (2.5, 0.15, 0.6), "wood")
    stop.box((1.48, 1.7, -0.4), (0.08, 0.8, 0.6), "car")
    stop.save("bus_shelter")
    signal = Mesh()
    signal.cylinder((0, 2.5, 0), 0.08, 5, "frame")
    signal.box((0, 4.5, -0.12), (0.38, 1.2, 0.3), "dark")
    for y, mat in ((4.9, "signal_red"), (4.5, "yellow"), (4.1, "leaf_light")):
        signal.box((0, y, -0.29), (0.24, 0.24, 0.04), mat)
    signal.save("traffic_signal")
    bin_mesh = Mesh()
    bin_mesh.cylinder((0, 0.48, 0), 0.32, 0.95, "frame", 12)
    bin_mesh.cylinder((0, 0.96, 0), 0.36, 0.08, "metal", 12)
    bin_mesh.box((0, 0.86, -0.32), (0.28, 0.17, 0.06), "dark")
    bin_mesh.save("trash_can")


def scene_base(name="District"):
    scene = Scene()
    scene.node(name, "Entity3D")
    return scene


def mesh_node(scene, name, mesh, parent=".", position=(0, 0, 0), **props):
    identifier = "Mesh_" + mesh
    declaration = f'[ext_resource type="Mesh" path="res://assets/meshes/{mesh}.obj" id="{identifier}"]\n'
    if declaration not in scene.external:
        scene.external.append(declaration)
    hulls = {
        "street_tree": (0.44, 3.2, 0.44),
        "bench": (1.8, 1.2, 0.7),
        "streetlight": (0.26, 7, 0.26),
        "trash_can": (0.65, 1, 0.65),
        "bus_shelter": (3.5, 2.8, 1.8),
        "traffic_signal": (0.36, 5, 0.36),
    }
    if mesh in hulls:
        size = hulls[mesh]
        wrapper_props = {key: val for key, val in props.items() if key != "visibility_range_end"}
        scene.node(name, "Entity3D", parent, position=vector(*position), **wrapper_props)
        node_path = parent + "/" + name if parent != "." else name
        scene.node(
            "Mesh",
            "MeshInstance3D",
            node_path,
            mesh=ext(identifier),
            visibility_range_end=props.get("visibility_range_end", 140),
        )
        shape_id = "PropHull" + str(len(scene.resources))
        scene.resource("BoxShape3D", shape_id, size=vector(*size))
        scene.node(
            "Collision",
            "StaticBody3D",
            node_path,
            position=vector(0, size[1] / 2, 0),
            collision_layer=2,
            collision_mask=0,
        )
        scene.node("Shape", "CollisionShape3D", node_path + "/Collision", shape=sub(shape_id))
    else:
        scene.node(name, "MeshInstance3D", parent, mesh=ext(identifier), position=vector(*position), **props)


def block(scene, name, size, position, material, parent=".", collision=False):
    mesh_id = name + "Mesh" + str(len(scene.resources))
    mat_id = "Material_" + material
    if not any(f'id="{mat_id}"' in r for r in scene.resources):
        colors = {
            "paving": (0.5, 0.5, 0.48),
            "grass": (0.19, 0.3, 0.15),
            "white": (0.9, 0.87, 0.76),
            "yellow": (0.84, 0.65, 0.2),
            "asphalt": (0.55, 0.57, 0.59),
            "stone": (0.6, 0.58, 0.51),
            "dark": (0.025, 0.03, 0.035),
            "water": (0.18, 0.4, 0.44),
        }
        props = {"albedo_color": color(*colors[material]), "roughness": 0.86}
        if material in ("asphalt", "paving"):
            tid = "Texture_" + material
            scene.external_resource("Texture2D", f"assets/textures/{material}.svg", tid)
            # Metre-scaled triplanar UVs keep grain and slab joints visible on
            # both 280m terrain and smaller sidewalk meshes.
            scale = 0.5 if material == "paving" else 0.35
            props.update(
                albedo_texture=ext(tid), uv1_triplanar=True, uv1_scale=vector(scale, scale, scale), texture_filter=5
            )
        scene.resource("StandardMaterial3D", mat_id, **props)
    scene.resource("BoxMesh", mesh_id, size=vector(*size), material=sub(mat_id))
    if collision:
        scene.node(
            name,
            "StaticBody3D",
            parent,
            position=vector(*position),
            collision_layer=1 if name in ("Terrain", "Sidewalk") else 2,
            collision_mask=0,
        )
        scene.node("Mesh", "MeshInstance3D", parent + "/" + name if parent != "." else name, mesh=sub(mesh_id))
        shape_id = mesh_id + "Shape"
        scene.resource("BoxShape3D", shape_id, size=vector(*size))
        scene.node("Shape", "CollisionShape3D", parent + "/" + name if parent != "." else name, shape=sub(shape_id))
    else:
        scene.node(name, "MeshInstance3D", parent, position=vector(*position), mesh=sub(mesh_id))


def building_scenes():
    for name, (width, height, depth, _, _) in ARCHETYPES.items():
        scene = scene_base(name.title().replace("_", ""))
        mesh_node(scene, "Facade", name)
        scene.resource("BoxShape3D", "Hull", size=vector(width, height, depth))
        scene.node(
            "Structure", "StaticBody3D", ".", position=vector(0, height / 2, 0), collision_layer=2, collision_mask=0
        )
        scene.node("Shape", "CollisionShape3D", "Structure", shape=sub("Hull"))
        scene.write(ROOT / "assets/buildings", name + ".oscn")


def default_layout():
    buildings = []
    entries = [
        ("Meridian Offices", "commercial", "glass_office", 48, -68),
        ("Harbor Exchange", "commercial", "limestone_arcade", 76, -30),
        ("Copper Market", "commercial", "market_hall", 34, -28),
        ("Eastside Lofts", "commercial", "copper_lofts", 77, -70),
        ("Juniper Residences", "residential", "terrace_apartments", -75, 33),
        ("Foundry Lofts", "residential", "copper_lofts", -35, 30),
        ("West Apartments", "residential", "terrace_apartments", -73, 73),
        ("Corner Grocer", "residential", "market_hall", -31, 73),
        ("Civic Gallery", "civic", "civic_gallery", 47, 46),
        ("South Arcade", "civic", "limestone_arcade", 76, 77),
        ("Library Annex", "civic", "limestone_arcade", 30, 78),
        ("North Gate", "park", "limestone_arcade", -77, -78),
        ("Garden Tower", "park", "glass_office", -30, -78),
    ]
    for title, district, asset, x, z in entries:
        w, h, d, _, _ = ARCHETYPES[asset]
        buildings.append({
            "name": title,
            "district": district,
            "asset": asset,
            "x": x,
            "z": z,
            "width": w,
            "depth": d,
            "height": h,
        })
    return {
        "bounds": [-140, -140, 280, 280],
        "ground_height": 0,
        "street_width": 16,
        "street_centers": [-100, 0, 100],
        "buildings": buildings,
        "landmarks": [
            {"name": "Meridian Exchange", "position": [32, -68]},
            {"name": "Foundry Lofts", "position": [-15, 30]},
            {"name": "Juniper Gardens", "position": [-50, -32]},
            {"name": "Civic Plaza", "position": [40, 20]},
            {"name": "Market Street", "position": [0, -35]},
            {"name": "South Landing", "position": [0, 120]},
        ],
    }


def city(layout):
    scene = scene_base("City")
    # One collider beneath the road network. Sidewalks are intentionally 16 cm high.
    block(scene, "Terrain", (280, 0.5, 280), (0, -0.25, 0), "asphalt", collision=True)
    centers = layout["street_centers"]
    width = layout["street_width"]
    half = width / 2
    for axis in (0, 2):
        for road in centers:
            for start, end in zip([-140] + [c + half + 2 for c in centers], [c - half - 2 for c in centers] + [140]):
                if end <= start:
                    continue
                for at in range(math.ceil(start / 5) * 5, math.floor(end / 5) * 5, 5):
                    pos = [0, 0.012, 0]
                    pos[axis] = road
                    pos[2 - axis] = at
                    size = (0.16, 0.022, 2.5) if axis == 0 else (2.5, 0.022, 0.16)
                    block(scene, f"Lane_{axis}_{road}_{at}", size, tuple(pos), "yellow")
                for side in (-1, 1):
                    pos = [0, 0.012, 0]
                    pos[axis] = road + side * (half - 1.5)
                    pos[2 - axis] = (start + end) / 2
                    size = (0.12, 0.022, end - start) if axis == 0 else (end - start, 0.022, 0.12)
                    block(scene, f"Edge_{axis}_{road}_{start}_{side}", size, tuple(pos), "white")
    # Crossing markings stop short of curbs and leave the intersection center clear.
    for x in centers:
        for z in centers:
            for side in (-1, 1):
                for offset in range(-5, 6, 2):
                    block(
                        scene,
                        f"CrossX_{x}_{z}_{side}_{offset}",
                        (1, 0.025, 2.6),
                        (x + offset, 0.018, z + side * 10),
                        "white",
                    )
                    block(
                        scene,
                        f"CrossZ_{x}_{z}_{side}_{offset}",
                        (2.6, 0.025, 1),
                        (x + side * 10, 0.018, z + offset),
                        "white",
                    )
            for sx, sz in ((-1, -1), (1, 1)):
                mesh_node(
                    scene,
                    f"Signal_{x}_{z}_{sx}",
                    "traffic_signal",
                    position=(x + sx * 10, 0.16, z + sz * 12),
                    rotation=vector(0, math.pi if sx < 0 else 0, 0),
                )
    for district, (cx, cz) in {
        "park": (-50, -50),
        "commercial": (50, -50),
        "residential": (-50, 50),
        "civic": (50, 50),
    }.items():
        section = scene_base(district.title())
        block(section, "Sidewalk", (84, 0.16, 84), (cx, 0.08, cz), "paving", collision=True)
        for sign in (-1, 1):
            for axis in (0, 2):
                # Curb top must meet the sidewalk collider top at y=0.16.
                pos = [cx, 0.08, cz]
                pos[axis] += sign * 41.85
                block(
                    section,
                    f"Curb_{axis}_{sign}",
                    (0.28, 0.16, 84) if axis == 0 else (84, 0.16, 0.28),
                    tuple(pos),
                    "stone",
                )
        for b in [b for b in layout["buildings"] if b["district"] == district]:
            identifier = b["asset"]
            declaration = (
                f'[ext_resource type="Prefab" path="res://assets/buildings/{identifier}.oscn" id="{identifier}"]\n'
            )
            if declaration not in section.external:
                section.external.append(declaration)
            # Instance syntax retains editable reusable building scenes.
            section.nodes.append(
                Scene.block(
                    f'[node name="{b["name"].replace(" ", "")}" parent="." instance=ExtResource("{identifier}")]',
                    {"position": vector(b["x"], 0.16, b["z"])},
                )
            )
        for i in range(5):
            for side in (-1, 1):
                x, z = cx - 32 + i * 16, cz + side * 38
                mesh_node(section, f"Tree_{side}_{i}", "street_tree", position=(x, 0.16, z), visibility_range_end=115)
                if i % 2 == 0:
                    mesh_node(
                        section, f"Lamp_{side}_{i}", "streetlight", position=(x + 4, 0.16, z), visibility_range_end=160
                    )
        for i in range(3):
            mesh_node(section, f"Bench_{i}", "bench", position=(cx - 5 + i * 4, 0.16, cz - 38), visibility_range_end=90)
            mesh_node(
                section, f"Bin_{i}", "trash_can", position=(cx - 3 + i * 4, 0.16, cz - 38), visibility_range_end=70
            )
        if district == "park":
            block(section, "GardenLawn", (59, 0.03, 39), (-50, 0.18, -35), "grass")
            block(section, "GardenWalk", (60, 0.035, 3), (-50, 0.2, -34), "paving")
            block(section, "GardenCrossWalk", (3, 0.035, 40), (-50, 0.2, -35), "paving")
            for i, (x, z) in enumerate([(-73, -50), (-65, -19), (-30, -20), (-29, -45), (-60, -48), (-40, -19)]):
                mesh_node(
                    section,
                    f"GardenTree{i}",
                    "street_tree",
                    position=(x, 0.2, z),
                    scale=vector(1.4, 1.4, 1.4),
                    visibility_range_end=140,
                )
            for i in range(4):
                mesh_node(section, f"GardenSeat{i}", "bench", position=(-61 + i * 7, 0.2, -30), visibility_range_end=90)
        if district == "civic":
            block(section, "PlazaPoolRim", (11, 0.45, 7), (48, 0.37, 24), "stone", collision=True)
            block(section, "PlazaPoolWater", (10.2, 0.06, 6.2), (48, 0.61, 24), "water")
            for i in range(9):
                block(section, f"Bollard{i}", (0.24, 0.8, 0.24), (20 + i * 7, 0.56, 13), "dark", collision=True)
        mesh_node(
            section,
            "BusStop",
            "bus_shelter",
            position=(cx + 36, 0.16, cz),
            rotation=vector(0, math.pi / 2, 0),
            visibility_range_end=130,
        )
        section.write(ROOT / "city", district + ".oscn")
        scene.external_resource("Prefab", f"city/{district}.oscn", district)
        scene.nodes.append(f'[node name="{district.title()}" parent="." instance=ExtResource("{district}")]\n')
    scene.write(ROOT / "city", "world.oscn")
    roads = []
    x, z, w, d = layout["bounds"]
    for center in centers:
        roads.extend([rect(center - half, z, width, d), rect(x, center - half, w, width)])
    props = {
        "bounds": rect(*layout["bounds"]),
        "ground_height": layout["ground_height"],
        "roads": roads,
        "buildings": [
            rect(b["x"] - b["width"] / 2, b["z"] - b["depth"] / 2, b["width"], b["depth"]) for b in layout["buildings"]
        ],
        "landmarks": [
            {"name": landmark["name"], "position": vector(*landmark["position"])} for landmark in layout["landmarks"]
        ],
    }
    write("city/layout.ores", '[orb_resource type="ExploreCityLayout" format=3]\n\n' + Scene.block("[resource]", props))


def visual_box(scene, parent, name, size, position, material):
    block(scene, name, size, position, material, parent)


def vehicles():
    mesh = Mesh()
    mesh.box((0, 0.6, 0), (1.85, 0.65, 4.1), "car")
    mesh.box((0, 1.15, 0.2), (1.65, 0.6, 2.1), "glass")
    mesh.box((0, 1.48, 0.25), (1.7, 0.08, 1.95), "car")
    mesh.box((0, 0.74, -1.7), (1.75, 0.12, 0.7), "car")
    for sign in (-1, 1):
        mesh.box((sign * 0.58, 0.66, -2.07), (0.47, 0.18, 0.06), "white")
        mesh.box((sign * 0.65, 0.68, 2.07), (0.3, 0.17, 0.06), "signal_red")
        mesh.box((sign * 0.83, 1.1, 0.2), (0.06, 0.6, 0.12), "frame")
        mesh.box((sign * 0.81, 0.88, 0.7), (0.09, 0.06, 0.32), "metal")
        mesh.box((sign * 0.98, 1.05, -0.45), (0.25, 0.12, 0.2), "car")
    mesh.box((0, 0.43, -2.08), (1.4, 0.16, 0.06), "dark")
    mesh.save("car_body")
    heli = Mesh()
    heli.box((0, 1.6, 0), (1.6, 1.65, 2.8), "car")
    heli.box((0, 1.8, -1.35), (1.45, 1.15, 0.4), "glass")
    heli.box((0, 1.6, 2.25), (0.3, 0.35, 2.1), "car")
    heli.box((0, 2.1, 3.1), (0.15, 1.2, 0.8), "frame")
    for x in (-1, 1):
        heli.beam((x, 0.25, -1.55), (x, 0.25, 1.65), 0.07, "metal")
        heli.beam((x, 0.25, -0.7), (x * 0.65, 0.9, -0.7), 0.045, "metal")
        heli.beam((x, 0.25, 0.8), (x * 0.65, 0.9, 0.8), 0.045, "metal")
    heli.cylinder((0, 2.7, 0), 0.13, 0.65, "metal")
    heli.save("helicopter_body")
    bike = Mesh()
    rear = (0, 0.36, 0.7)
    crank = (0, 0.4, 0.1)
    head = (0, 0.98, -0.5)
    seat = (0, 0.95, 0.28)
    front = (0, 0.36, -0.7)
    for a, b in ((rear, crank), (rear, seat), (seat, crank), (seat, head), (head, crank), (head, front)):
        bike.beam(a, b, 0.035, "red")
    bike.beam((0, 0.98, -0.5), (0, 1.2, -0.55), 0.025, "metal")
    bike.beam((-0.33, 1.2, -0.57), (0.33, 1.2, -0.57), 0.03, "dark")
    bike.box((0, 1.03, 0.3), (0.27, 0.08, 0.4), "dark")
    bike.save("bicycle_frame")
    scene = scene_base("Player")
    # Replace generated root with the native controller.
    scene.nodes[0] = (
        '[node name="Player" type="ExploreCityController3D"]\nlayout = ExtResource("Layout")\ncollision_layer = 4\ncollision_mask = 3\n'
    )
    scene.external_resource("ExploreCityLayout", "city/layout.ores", "Layout")
    scene.resource("CapsuleShape3D", "ActorHull", radius=0.35, height=1.9)
    scene.node("Shape", "CollisionShape3D", ".", position=vector(0, 0.95, 0), shape=sub("ActorHull"))
    scene.node(
        "Camera",
        "Camera3D",
        ".",
        top_level=True,
        current=True,
        position=vector(0, 3.2, 6),
        rotation=vector(-0.22, 0, 0),
        fov=68.0,
        far=420.0,
    )
    for visual in ("WalkVisual", "CarVisual", "BicycleVisual", "HelicopterVisual"):
        scene.node(visual, "Entity3D", ".", visible=visual == "WalkVisual")
    for material, tint in (
        ("Jacket", (0.07, 0.15, 0.22)),
        ("Trousers", (0.045, 0.06, 0.075)),
        ("Skin", (0.48, 0.3, 0.19)),
        ("Hair", (0.035, 0.025, 0.02)),
        ("Boot", (0.02, 0.024, 0.027)),
    ):
        scene.resource("StandardMaterial3D", "Visitor" + material, albedo_color=color(*tint), roughness=0.9)

    def rounded_part(parent, name, radius, height, position, material, **props):
        identifier = "VisitorPart" + str(len(scene.resources))
        scene.resource(
            "CapsuleMesh",
            identifier,
            radius=radius,
            height=height,
            radial_segments=20,
            rings=6,
            material=sub("Visitor" + material),
        )
        scene.node(name, "MeshInstance3D", parent, mesh=sub(identifier), position=vector(*position), **props)

    # A modeled articulated visitor; replace any limb mesh without controller edits.
    for root, base_y, lean in (("WalkVisual", 0, 0), ("BicycleVisual/Rider", 0.2, -0.3)):
        if "/" in root:
            scene.node(
                "Rider", "Entity3D", "BicycleVisual", position=vector(0, base_y, 0.12), rotation=vector(lean, 0, 0)
            )
        rounded_part(root, "Torso", 0.24, 0.7, (0, 1.17, 0), "Jacket", scale=vector(1, 1, 0.68))
        rounded_part(root, "Pelvis", 0.21, 0.33, (0, 0.86, 0), "Trousers", scale=vector(1, 1, 0.7))
        scene.resource(
            "SphereMesh",
            "Head" + str(len(scene.resources)),
            radius=0.17,
            height=0.34,
            radial_segments=16,
            rings=8,
            material=sub("VisitorSkin"),
        )
        head_id = "Head" + str(len(scene.resources) - 1)
        scene.node("Head", "MeshInstance3D", root, position=vector(0, 1.65, 0), mesh=sub(head_id))
        rounded_part(root, "Hair", 0.175, 0.35, (0, 1.73, 0.025), "Hair", scale=vector(1, 0.65, 1))
        for side, x in (("Left", -0.15), ("Right", 0.15)):
            scene.node(side + "Leg", "Entity3D", root, position=vector(x, 0.85, 0))
            rounded_part(root + "/" + side + "Leg", "Limb", 0.095, 0.72, (0, -0.36, 0), "Trousers")
            rounded_part(
                root + "/" + side + "Leg",
                "Shoe",
                0.095,
                0.34,
                (0, -0.75, -0.065),
                "Boot",
                rotation=vector(math.pi / 2, 0, 0),
                scale=vector(1, 0.95, 0.7),
            )
            scene.node(side + "Arm", "Entity3D", root, position=vector(x * 1.9, 1.4, 0))
            rounded_part(root + "/" + side + "Arm", "Limb", 0.075, 0.52, (0, -0.22, 0), "Jacket")
            rounded_part(root + "/" + side + "Arm", "Hand", 0.07, 0.17, (0, -0.49, 0), "Skin")
    mesh_node(scene, "Mesh", "car_body", "CarVisual")
    mesh_node(scene, "Mesh", "bicycle_frame", "BicycleVisual")
    mesh_node(scene, "Mesh", "helicopter_body", "HelicopterVisual")
    scene.node("Rotor", "Entity3D", "HelicopterVisual", position=vector(0, 3.05, 0))
    for i in range(2):
        block(
            scene,
            f"Blade{i}",
            (7.8, 0.06, 0.18) if i == 0 else (0.18, 0.06, 7.8),
            (0, 0, 0),
            "dark",
            "HelicopterVisual/Rotor",
        )
    for group, radius, thickness, wheels in (
        (
            "CarVisual",
            0.36,
            0.22,
            [
                ("FrontLeftWheel", -0.95, -1.22),
                ("FrontRightWheel", 0.95, -1.22),
                ("RearLeftWheel", -0.95, 1.22),
                ("RearRightWheel", 0.95, 1.22),
            ],
        ),
        ("BicycleVisual", 0.35, 0.045, [("FrontWheel", 0, -0.7), ("RearWheel", 0, 0.7)]),
    ):
        for name, x, z in wheels:
            scene.node(name, "Entity3D", group, position=vector(x, radius, z))
            node_path = group + "/" + name
            identifier = f"{group}{name}Tire"
            if group == "CarVisual":
                scene.resource(
                    "CylinderMesh",
                    identifier,
                    top_radius=radius,
                    bottom_radius=radius,
                    height=thickness,
                    radial_segments=20,
                    rings=1,
                    material=sub("Material_dark"),
                )
                scene.node(
                    "Tire", "MeshInstance3D", node_path, mesh=sub(identifier), rotation=vector(0, 0, math.pi / 2)
                )
            else:
                scene.resource(
                    "TorusMesh",
                    identifier,
                    inner_radius=radius - 0.04,
                    outer_radius=radius,
                    rings=24,
                    ring_segments=8,
                    material=sub("Material_dark"),
                )
                scene.node(
                    "Tire", "MeshInstance3D", node_path, mesh=sub(identifier), rotation=vector(0, 0, math.pi / 2)
                )
                for spoke in range(6):
                    angle = spoke * math.pi / 6
                    block(scene, f"Spoke{spoke}", (0.015, 0.66, 0.012), (0, 0, 0), "white", node_path)
                    scene.nodes[-1] += f"rotation = Vector3({angle}, 0, 0)\n"
    scene.node("Pedals", "Entity3D", "BicycleVisual", position=vector(0, 0.4, 0.1))
    block(scene, "Crank", (0.34, 0.04, 0.04), (0, 0, 0), "dark", "BicycleVisual/Pedals")
    scene.write(ROOT / "actors", "player.oscn")
    # Parked cars have the same authored body and static collision footprint.
    parked = scene_base("ParkedCar")
    mesh_node(parked, "Body", "car_body")
    parked.resource("BoxShape3D", "Hull", size=vector(2.1, 1.6, 4.4))
    parked.node("Collision", "StaticBody3D", ".", position=vector(0, 0.8, 0), collision_layer=2, collision_mask=0)
    parked.node("Shape", "CollisionShape3D", "Collision", shape=sub("Hull"))
    parked.resource("StandardMaterial3D", "Tire", albedo_color=color(0.02, 0.025, 0.028), roughness=0.95)
    parked.resource(
        "CylinderMesh",
        "Wheel",
        top_radius=0.36,
        bottom_radius=0.36,
        height=0.22,
        radial_segments=20,
        rings=1,
        material=sub("Tire"),
    )
    for i, (x, z) in enumerate([(-0.95, -1.22), (0.95, -1.22), (-0.95, 1.22), (0.95, 1.22)]):
        parked.node(
            f"Wheel{i}",
            "MeshInstance3D",
            ".",
            mesh=sub("Wheel"),
            position=vector(x, 0.36, z),
            rotation=vector(0, 0, math.pi / 2),
        )
    parked.write(ROOT / "actors", "parked_car.oscn")


def main_scene():
    scene = scene_base("ExploreCity")
    scene.external_resource("Prefab", "city/world.oscn", "World")
    scene.external_resource("Prefab", "actors/player.oscn", "Player")
    scene.external_resource("Prefab", "actors/parked_car.oscn", "ParkedCar")
    scene.external_resource("GraphScript", "game.ograph", "Game")
    scene.nodes[0] += 'script = ExtResource("Game")\n'
    scene.resource(
        "ProceduralSkyMaterial",
        "SkyMaterial",
        sky_top_color=color(0.22, 0.39, 0.57),
        sky_horizon_color=color(0.73, 0.77, 0.77),
        ground_horizon_color=color(0.65, 0.68, 0.66),
    )
    scene.resource("Sky", "Sky", sky_material=sub("SkyMaterial"))
    scene.resource(
        "Environment",
        "Environment",
        background_mode=2,
        sky=sub("Sky"),
        ambient_light_source=3,
        ambient_light_color=color(0.67, 0.73, 0.8),
        ambient_light_energy=0.35,
        tonemap_mode=2,
        fog_enabled=True,
        fog_light_color=color(0.68, 0.74, 0.76),
        fog_density=0.0018,
    )
    scene.node("Environment", "WorldEnvironment", ".", environment=sub("Environment"))
    scene.node(
        "Sun",
        "DirectionalLight3D",
        ".",
        rotation=vector(-0.78, -0.55, 0),
        light_color=color(1, 0.89, 0.74),
        light_energy=0.85,
        shadow_enabled=True,
        directional_shadow_max_distance=100.0,
    )
    scene.nodes.append('[node name="City" parent="." instance=ExtResource("World")]\n')
    scene.nodes.append(
        '[node name="Player" parent="." instance=ExtResource("Player")]\nposition = Vector3(0, 0.1, -24)\n'
    )
    for i, (x, z) in enumerate([(6, -46), (6, 39), (-6, 58), (94, -35), (-94, 31), (106, 60)]):
        scene.nodes.append(
            f'[node name="ParkedCar{i}" parent="." instance=ExtResource("ParkedCar")]\nposition = Vector3({x}, 0, {z})\n'
        )
    scene.node("HUD", "CanvasLayer", ".")
    scene.node(
        "Map",
        "ExploreCityMap",
        "HUD",
        anchors_preset=15,
        anchor_right=1.0,
        anchor_bottom=1.0,
        grow_horizontal=2,
        grow_vertical=2,
        mouse_filter=1,
        controller_path=path("../../Player"),
    )
    scene.write(ROOT)
    start = Function("_start", event=True)
    ready = start.add("print", text="UGN_STARTER_READY:explore-city")
    start.then(start.entry, ready)
    if not (ROOT / "game.ograph").exists():
        write_graph(ROOT, "game.ograph", "Entity3D", [start])
        write("game.ograph", (ROOT / "game.ograph").read_text(encoding="utf-8").rstrip() + "\n")


def configuration():
    names = ("project.orblit", "export_presets.cfg")
    preserved = {name: (ROOT / name).read_bytes() for name in names if (ROOT / name).is_file()}
    if len(preserved) == len(names):
        return
    project(ROOT, "Explore City — Free Roam (High-End 3D)", three_d=True)
    write("export_presets.cfg", (ROOT / "export_presets.cfg").read_text(encoding="utf-8").rstrip() + "\n")
    config = (ROOT / "project.orblit").read_text(encoding="utf-8")
    config = config.replace(
        "A complete native graph starter for UGN Engine. See README.md.",
        "Original fictional city with native walking, driving, cycling, flight and interactive map. Development preview; visual acceptance pending.",
    )
    config = (
        config
        .replace("viewport_width=960", "viewport_width=1280")
        .replace("viewport_height=640", "viewport_height=720")
        .replace("window_width_override=960", "window_width_override=1280")
        .replace("window_height_override=640", "window_height_override=720")
    )
    config = config.replace(
        'toggle_capture={"deadzone": 0.2, "events": [Object(InputEventKey,"physical_keycode":77)]}',
        'toggle_capture={"deadzone": 0.2, "events": [Object(InputEventKey,"physical_keycode":4194308)]}',
    )
    for name, key in {
        "city_map": 77,
        "city_walk": 49,
        "city_car": 50,
        "city_bicycle": 51,
        "city_fly": 52,
        "brake": 32,
        "descend": 4194326,
    }.items():
        config += name + '={"deadzone": 0.2, "events": [Object(InputEventKey,"physical_keycode":' + str(key) + ")]}\n"
    config = config.replace(
        "[rendering]\n",
        "[rendering]\ntextures/default_filters/use_nearest_mipmap_filter=false\nlights_and_shadows/directional_shadow/size=2048\nlights_and_shadows/directional_shadow/size.mobile=1024\nscaling_spatial/scale.mobile=0.75\nanti_aliasing/quality/msaa_spatial=2\nanti_aliasing/quality/msaa_spatial.mobile=0\ntextures/default_filters/anisotropic_filtering_level=2\n",
    )
    config += "\n[input_devices]\npointing/emulate_touch_from_mouse=false\n"
    write("project.orblit", config)
    for name, content in preserved.items():
        (ROOT / name).write_bytes(content)


def documentation():
    write(
        "README.md",
        """# Explore City — Free Roam

Original native UGN project: the Meridian district, a 280 meter fictional city.
This is a development preview. Renderer screenshots, performance measurements,
Android device checks and full visual acceptance are still required. The sample
does not establish AAA fidelity merely by loading or compiling.

## Play and edit

Open project.orblit in a build containing ExploreCityController3D,
ExploreCityLayout and ExploreCityMap. Let the native OBJ and SVG import finish,
then run main.oscn. All source assets are included; no network is needed.

- WASD / arrows: move, accelerate, reverse and steer.
- Shift: run. Space: jump, brake on a vehicle, or ascend in the helicopter.
- Ctrl: descend. 1 / 2 / 3 / 4: walk / car / bicycle / helicopter.
- Hold the right mouse button and drag to look. M opens the map.
- Map: drag to pan, wheel or +/- to zoom, tap/click for a destination.
- Touch controls are supplied by the native map overlay, including camera drag.

Mode changes retain the current area and reject blocked larger vehicles. Map
teleportation checks actual ground and the active collision hull, searches a
bounded nearby area, and leaves the actor in place if no safe arrival is found.

## Resource organization

- city/layout.json: authoritative layout in meters; X/Z are map X/Y.
- city/layout.ores: generated shared map/controller coordinates.
- city/world.oscn: roads, crossings, signals and four district instances.
- city/{commercial,residential,park,civic}.oscn: independently editable sections.
- assets/buildings/: reusable authored facade scenes with collision.
- assets/meshes/: original OBJ meshes and shared city.mtl PBR material library.
- assets/textures/: original concrete, brick, paving, asphalt and surface maps.
- actors/player.oscn: four replaceable visual rigs and editable collision shape.
- actors/parked_car.oscn: environmental vehicles with static collision.
- game.ograph: editable native startup graph; gameplay is in reusable C++ nodes.
- tools/generate_city.py and tools/generate_starters.py: offline layout tools.

## Change the city

Edit city/layout.json to move, remove or add a building, change street centers
or width, or add named destinations. From your created project folder run
`python tools/generate_city.py`. This uses only Python's standard library and
updates that project's world and map together. Run it with `--check` to verify
generated resources without changing them. Your project name, input settings
and export configuration are preserved. Existing project.orblit, game.ograph
and export_presets.cfg are authored inputs and remain unchanged.

From an engine checkout you can alternatively run
`python samples/ugn-starters/generate_explore_city.py --project "PATH_TO_YOUR_PROJECT"`.
Without --project the checkout tool regenerates only the checked-in sample.
Generation replaces generated geometry and scenes, so preserve
manual scene edits first. Layout JSON and existing SVG textures remain unchanged.
World roads, footprints, map and destinations are regenerated together. Missing
texture files receive the generator's original default artwork.

Buildings use the six assets listed in ARCHETYPES in the generator. Add an asset
there to create a new reusable facade and scene; the layout width/depth/height
must match its geometry. Place buildings outside the road and sidewalk corridors.
Extra district groups require an additional section in the generator's district
table. Extend bounds and street_centers together to grow the connected world.
Do not move world sections independently without updating the authoritative
layout, or their map footprints will no longer match.

To change materials, edit the material table in the generator or edit
assets/meshes/city.mtl directly, then reimport. Geometry regeneration rebuilds
city.mtl from that table. Original SVG surface textures are editable source
inputs; regeneration preserves texture edits and optimized SVG formatting.
SVG normal/roughness maps demonstrate the native PBR
import path; they are deliberately small original surfaces, not scanned assets.
Replace a vehicle Mesh under its named visual root and retain the wheel/rotor
pivots, or adjust the controller's animation paths. Collision hulls must cover
the replacement. Select Player to tune the native movement speeds in Inspector.
WalkVisual limb pivots provide procedural walking; bicycle wheels, pedals and
lean and helicopter rotor are controlled separately. No skeletal animation is
claimed. Keep gameplay flight distinct from editor free camera.

Save scenes normally and reopen the same project. A Windows Desktop export
preset is included. Android uses the same source, a lower shadow resolution and
75% render scale. Distance limits on small props reduce work; imported OBJ meshes
request native LOD/shadow mesh generation. Instancing, streaming and baked
occlusion have not been measured or claimed. More districts need an explicit
visibility/streaming budget and device profiling.

## Validation boundaries

The generator checks source geometry and resource references. Those checks do
not establish renderer output, physics behavior, FPS, memory use, touch behavior
or standalone export. Run native import, scene loading, controller tests and the
Windows/Android preview workflows. Capture actual street, intersection, facade,
car, bicycle, flight, map and editor views before accepting visual quality.

All project artwork is original and generated locally. See ATTRIBUTION.md.
""",
    )
    write(
        "ATTRIBUTION.md",
        """# Asset provenance

All meshes, textures, city layout and character/vehicle designs in this sample
are original UGN Engine contributions, generated by generate_explore_city.py.
They use the repository MIT license. No external geographic datasets, branded
vehicle models, downloaded asset packs or browser runtime are included.

Project: Extinction's Explore the City was inspected as an interaction reference.
Its JavaScript and geographic datasets are not copied into this sample.
The native engine and its third-party import/rendering components retain their
own notices in the repository LICENSE.md and external_libs license files.
""",
    )


def validate(layout):
    x, z, w, d = layout["bounds"]
    assert w > 0 and d > 0 and layout["street_width"] >= 8
    assert all(math.isfinite(float(v)) for v in (x, z, w, d))
    for b in layout["buildings"]:
        assert b["asset"] in ARCHETYPES
        assert x <= b["x"] - b["width"] / 2 and b["x"] + b["width"] / 2 <= x + w
        assert z <= b["z"] - b["depth"] / 2 and b["z"] + b["depth"] / 2 <= z + d
        for center in layout["street_centers"]:
            assert abs(b["x"] - center) > b["width"] / 2 + layout["street_width"] / 2
            assert abs(b["z"] - center) > b["depth"] / 2 + layout["street_width"] / 2


def validate_source_references():
    """Catch absent copied dependencies and malformed source mesh indices early."""
    for filename in (ROOT / "assets/textures").glob("*.svg"):
        assert ET.parse(filename).getroot().tag == "{http://www.w3.org/2000/svg}svg", (
            f"Invalid SVG source artwork in {filename}"
        )
    for filename in ROOT.rglob("*.oscn"):
        text = filename.read_text(encoding="utf-8")
        resources = re.findall(r'\[(?:ext|sub)_resource[^\n]*id="([^"]+)"', text)
        assert len(resources) == len(set(resources)), f"Duplicate resource ID in {filename}"
        assert all(re.fullmatch(r"[A-Za-z0-9_]+", identifier) for identifier in resources), (
            f"Invalid native resource ID in {filename}"
        )
        for reference in re.findall(r'(?:ExtResource|SubResource)\("([^"]+)"\)', text):
            assert reference in resources, f"Missing resource {reference} in {filename}"
        for relative in re.findall(r'path="res://([^"]+)"', text):
            assert (ROOT / relative).is_file(), f"Missing dependency {relative} in {filename}"
    for filename in ROOT.rglob("*.mtl"):
        for line in filename.read_text(encoding="utf-8").splitlines():
            if line.startswith("map_"):
                assert (filename.parent / line.split(maxsplit=1)[1]).is_file(), f"Missing texture in {filename}"
    for filename in ROOT.rglob("*.obj"):
        counts = {"v": 0, "vt": 0, "vn": 0}
        for line in filename.read_text(encoding="utf-8").splitlines():
            parts = line.split()
            if not parts:
                continue
            if parts[0] in counts:
                counts[parts[0]] += 1
                assert all(math.isfinite(float(p)) for p in parts[1:]), f"Invalid vertex in {filename}"
            elif parts[0] == "f":
                assert len(parts) >= 4, f"Degenerate face in {filename}"
                for vertex in parts[1:]:
                    indices = vertex.split("/")
                    assert len(indices) == 3
                    assert all(0 < int(index) <= counts[kind] for index, kind in zip(indices, ("v", "vt", "vn")))


def generate():
    source = ROOT / "city/layout.json"
    if not source.exists():
        write("city/layout.json", json.dumps(default_layout(), indent=2) + "\n")
    layout = json.loads(source.read_text(encoding="utf-8"))
    validate(layout)
    (ROOT / "assets/buildings").mkdir(parents=True, exist_ok=True)
    (ROOT / "actors").mkdir(parents=True, exist_ok=True)
    textures()
    for name, spec in ARCHETYPES.items():
        building_mesh(name, spec)
    props_meshes()
    building_scenes()
    city(layout)
    vehicles()
    main_scene()
    configuration()
    documentation()
    write("tools/generate_city.py", SCRIPT.read_text(encoding="utf-8"))
    write("tools/generate_starters.py", SCRIPT.with_name("generate_starters.py").read_text(encoding="utf-8"))
    validate_source_references()
    files = [
        p
        for p in ROOT.rglob("*")
        if p.is_file()
        and "__pycache__" not in p.parts
        and not any(part.startswith(".") for part in p.relative_to(ROOT).parts)
    ]
    print(
        f"Generated {len(files)} native source assets; {sum(p.stat().st_size for p in files):,} bytes; {len(layout['buildings'])} buildings."
    )


def main():
    global ROOT
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--project", type=Path, help="Update an existing created project instead of the checkout sample"
    )
    parser.add_argument(
        "--check",
        action="store_true",
        help="Verify generated resources in a temporary directory, without changing the checkout",
    )
    args = parser.parse_args()
    if args.project is not None:
        ROOT = args.project.resolve()
        if not (ROOT / "city/layout.json").is_file():
            parser.error("--project must contain city/layout.json from an Explore City project")
    if not args.check:
        generate()
        return
    original = ROOT
    layout = (original / "city/layout.json").read_text(encoding="utf-8")
    with TemporaryDirectory(prefix="ugn-explore-city-") as scratch:
        ROOT = Path(scratch)
        write("city/layout.json", layout)
        for name in ("project.orblit", "export_presets.cfg", "game.ograph"):
            source = original / name
            if source.is_file():
                (ROOT / name).write_bytes(source.read_bytes())
        for texture in (original / "assets/textures").glob("*.svg"):
            target = ROOT / texture.relative_to(original)
            target.parent.mkdir(parents=True, exist_ok=True)
            target.write_bytes(texture.read_bytes())
        generate()
        expected = {p.relative_to(ROOT) for p in ROOT.rglob("*") if p.is_file()}
        changed = [
            str(p)
            for p in sorted(expected)
            if not (original / p).is_file() or (original / p).read_bytes() != (ROOT / p).read_bytes()
        ]
        ROOT = original
        if changed:
            raise SystemExit("Generated city assets are out of date: " + ", ".join(changed))
    print("Explore City generated source check passed.")


if __name__ == "__main__":
    main()
