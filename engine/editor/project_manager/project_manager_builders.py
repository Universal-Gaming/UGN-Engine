"""Functions used to generate source files during build time"""

import re
from pathlib import Path

import methods

# The same source projects are packaged as examples and embedded in the editor.
# Keeping an explicit inventory also prevents caches or local build output from
# becoming part of a new project.
UGN_STARTERS = {
    "explore_city": (
        "explore-city",
        (
            "project.orblit",
            "main.oscn",
            "game.ograph",
            "export_presets.cfg",
            "README.md",
            "ATTRIBUTION.md",
            "actors/parked_car.oscn",
            "actors/player.oscn",
            "assets/buildings/civic_gallery.oscn",
            "assets/buildings/copper_lofts.oscn",
            "assets/buildings/glass_office.oscn",
            "assets/buildings/limestone_arcade.oscn",
            "assets/buildings/market_hall.oscn",
            "assets/buildings/terrace_apartments.oscn",
            "assets/meshes/bench.obj",
            "assets/meshes/bicycle_frame.obj",
            "assets/meshes/bus_shelter.obj",
            "assets/meshes/car_body.obj",
            "assets/meshes/city.mtl",
            "assets/meshes/civic_gallery.obj",
            "assets/meshes/copper_lofts.obj",
            "assets/meshes/glass_office.obj",
            "assets/meshes/helicopter_body.obj",
            "assets/meshes/limestone_arcade.obj",
            "assets/meshes/market_hall.obj",
            "assets/meshes/streetlight.obj",
            "assets/meshes/street_tree.obj",
            "assets/meshes/terrace_apartments.obj",
            "assets/meshes/traffic_signal.obj",
            "assets/meshes/trash_can.obj",
            "assets/textures/asphalt.svg",
            "assets/textures/brick.svg",
            "assets/textures/concrete.svg",
            "assets/textures/concrete_normal.svg",
            "assets/textures/paving.svg",
            "assets/textures/roughness.svg",
            "city/civic.oscn",
            "city/commercial.oscn",
            "city/layout.json",
            "city/layout.ores",
            "city/park.oscn",
            "city/residential.oscn",
            "city/world.oscn",
            "tools/generate_city.py",
            "tools/generate_starters.py",
        ),
    ),
    "cosmic_collector": (
        "cosmic-collector",
        (
            "project.orblit",
            "main.oscn",
            "player.ograph",
            "game.ograph",
            "signal.ograph",
            "export_presets.cfg",
            "README.md",
            "validation.oscn",
            "validation.ograph",
        ),
    ),
    "orbital_course": (
        "orbital-course",
        (
            "project.orblit",
            "main.oscn",
            "game.ograph",
            "signal.ograph",
            "export_presets.cfg",
            "README.md",
            "validation.oscn",
            "validation.ograph",
        ),
    ),
    "neon_district": (
        "neon-district",
        (
            "project.orblit",
            "main.oscn",
            "player.ograph",
            "game.ograph",
            "signal.ograph",
            "export_presets.cfg",
            "README.md",
            "validation.oscn",
            "validation.ograph",
        ),
    ),
    "afterlight_district": (
        "afterlight-district",
        (
            "project.orblit",
            "main.oscn",
            "game.ograph",
            "signal.ograph",
            "export_presets.cfg",
            "README.md",
            "validation.oscn",
            "validation.ograph",
        ),
    ),
}
UGN_STARTER_SOURCES = [
    f"#samples/ugn-starters/{folder}/{name}" for folder, names in UGN_STARTERS.values() for name in names
]


def make_ugn_starter_templates(target, source, env):
    """Embed complete, editable starter projects without a runtime file lookup."""
    buffers = {}
    starter_root = Path(__file__).resolve().parents[3] / "samples" / "ugn-starters"
    for src in source:
        path = Path(str(src))
        relative = path.resolve().relative_to(starter_root)
        key = (relative.parts[0], relative.relative_to(relative.parts[0]).as_posix())
        if key in buffers:
            raise ValueError(f"Duplicate starter resource: {path}")
        buffer = methods.get_buffer(str(path))
        buffer.decode("utf-8")
        if not buffer or b"\0" in buffer:
            raise ValueError(f"Starter resource must be nonempty UTF-8 text: {path}")
        buffers[key] = buffer

    expected = {(folder, name) for folder, names in UGN_STARTERS.values() for name in names}
    for folder, name in expected:
        if Path(name).is_absolute() or ".." in Path(name).parts or "\\" in name:
            raise ValueError(f"Unsafe starter resource path: {folder}/{name}")
    if buffers.keys() != expected:
        raise ValueError("Starter resource inventory does not match UGN_STARTERS")

    with methods.generated_wrapper(str(target[0])) as file:
        file.write("""\
namespace UgnStarterTemplates {

struct File {
	const char *name;
	const unsigned char *data;
	int size;
};

struct Entry {
	const unsigned char *project;
	int project_size;
	const File *files;
	int file_count;
};

""")
        for template_id, (folder, names) in UGN_STARTERS.items():
            symbols = {}
            for name in names:
                symbol = f"{template_id}_{re.sub(r'[^a-zA-Z0-9_]', '_', name)}"
                if symbol in symbols.values():
                    raise ValueError(f"Duplicate starter resource symbol: {folder}/{name}")
                symbols[name] = symbol
                buffer = buffers[(folder, name)]
                file.write(f"""\
inline constexpr unsigned char {symbol}[] = {{
	{methods.format_buffer(buffer, 1)}
}};

""")
            file.write(f"inline constexpr File {template_id}_files[] = {{\n")
            for name in names:
                if name == "project.orblit":
                    continue
                file.write(f'\t{{ "{name}", {symbols[name]}, {len(buffers[(folder, name)])} }},\n')
            file.write("};\n\n")
            file.write(f"""\
inline constexpr Entry {template_id} = {{
	{symbols["project.orblit"]}, {len(buffers[(folder, "project.orblit")])},
	{template_id}_files, {len(names) - 1}
}};

""")
        file.write("} //namespace UgnStarterTemplates\n")


def make_launcher_art(target, source, env):
    buffer = methods.get_buffer(str(source[0]))
    with methods.generated_wrapper(str(target[0])) as file:
        file.write(f"""\
inline constexpr const unsigned char launcher_art_jpg[] = {{
	{methods.format_buffer(buffer, 1)}
}};
""")
