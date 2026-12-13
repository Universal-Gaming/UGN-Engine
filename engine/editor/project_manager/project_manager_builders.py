"""Functions used to generate source files during build time"""

from pathlib import Path

import methods

# The same source projects are packaged as examples and embedded in the editor.
# Keeping an explicit inventory also prevents caches or local build output from
# becoming part of a new project.
UGN_STARTERS = {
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
    for src in source:
        path = Path(str(src))
        key = (path.parent.name, path.name)
        if key in buffers:
            raise ValueError(f"Duplicate starter resource: {path}")
        buffer = methods.get_buffer(str(path))
        buffer.decode("utf-8")
        if not buffer or b"\0" in buffer:
            raise ValueError(f"Starter resource must be nonempty UTF-8 text: {path}")
        buffers[key] = buffer

    expected = {(folder, name) for folder, names in UGN_STARTERS.values() for name in names}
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
                symbol = f"{template_id}_{name.replace('.', '_')}"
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
