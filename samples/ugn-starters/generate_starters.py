#!/usr/bin/env python3
"""Regenerate native UGN starter projects. Standard library only.

Generated scenes use orb_scene, native entity class names and GraphScript.
No GDScript, C#, imported artwork, or external plug-ins are required.
"""

from __future__ import annotations

import json
import random
from pathlib import Path

ROOT = Path(__file__).resolve().parent


class Raw(str):
    pass


def value(obj):
    if isinstance(obj, Raw):
        return str(obj)
    if isinstance(obj, str):
        return json.dumps(obj, ensure_ascii=False)
    if isinstance(obj, bool):
        return "true" if obj else "false"
    if obj is None:
        return "null"
    if isinstance(obj, dict):
        return "{" + ", ".join(value(k) + ": " + value(v) for k, v in obj.items()) + "}"
    if isinstance(obj, (tuple, list)):
        return "[" + ", ".join(value(v) for v in obj) + "]"
    return repr(obj)


def vector(*parts):
    return Raw(f"Vector{len(parts)}(" + ", ".join(str(p) for p in parts) + ")")


def color(r, g, b, a=1):
    return Raw(f"Color({r}, {g}, {b}, {a})")


def sub(name):
    return Raw(f'SubResource("{name}")')


def ext(name):
    return Raw(f'ExtResource("{name}")')


def path(text):
    return Raw(f"EntityPath({value(text)})")


class Function:
    def __init__(self, name, arguments=(), event=False):
        self.name = name
        self.steps = []
        self.wires = []
        args = [{"name": n, "type": t} for n, t in arguments]
        self.entry = self.add("event" if event else "entry", **({"arguments": args} if args else {}))

    def add(self, kind, **parameters):
        identifier = len(self.steps) + 1
        col, row = (identifier - 1) % 4, (identifier - 1) // 4
        self.steps.append({
            "id": identifier,
            "kind": kind,
            "position": vector(40 + col * 360, 60 + row * 250),
            "parameters": parameters,
        })
        return identifier

    def wire(self, source, output, target, pin):
        self.wires.append([source, output, target, pin])

    def then(self, source, target, output=0):
        self.wire(source, output, target, 0)
        return target

    def entity(self, target_path):
        return self.add("entity_at_path", path=target_path)

    def method(self, cls, method, target=None, args=(), pure=False):
        params = {"class": cls, "method": method}
        params.update({f"argument_{i}": arg for i, arg in enumerate(args)})
        identifier = self.add("query_method" if pure else "call_method", **params)
        if target is not None:
            self.wire(target, 0, identifier, 0 if pure else 1)
        return identifier

    def call(self, function, target=None):
        identifier = self.add("call_function", function=function)
        if target is not None:
            self.wire(target, 0, identifier, 1)
        return identifier

    def get(self, variable):
        return self.add("get", name=variable)

    def property(self, cls, prop, target=None):
        identifier = self.add("get_property", **{"class": cls, "property": prop})
        if target is not None:
            self.wire(target, 0, identifier, 0)
        return identifier

    def set_property(self, cls, prop, target=None, val=None):
        params = {"class": cls, "property": prop}
        if val is not None:
            params["value"] = val
        identifier = self.add("set_property", **params)
        if target is not None:
            self.wire(target, 0, identifier, 1)
        return identifier

    def op(self, operator, left=None, right=None, a=None, b=None):
        params = {"operator": operator}
        if a is not None:
            params["a"] = a
        if b is not None:
            params["b"] = b
        identifier = self.add("operator", **params)
        if left is not None:
            self.wire(left, 0, identifier, 0)
        if right is not None:
            self.wire(right, 0, identifier, 1)
        return identifier

    def branch(self, source, condition, output=0):
        identifier = self.add("branch")
        self.then(source, identifier, output)
        self.wire(condition, 0, identifier, 1)
        return identifier

    def data(self):
        return {"name": self.name, "steps": self.steps, "wires": self.wires, "frames": []}


def write_graph(folder, filename, base, functions, variables=()):
    # Native GraphScript requires an explicit exported boolean on every variable,
    # including internal state such as score and whether a pickup was collected.
    variables = [{"exported": False, **variable} for variable in variables]
    out = [
        '[orb_resource type="GraphScript" format=3]',
        "",
        "[resource]",
        f'base_type = &"{base}"',
        "variables = " + value(list(variables)),
        "signals = []",
        "functions = [",
    ]
    for index, fn in enumerate(functions):
        data = fn.data()
        out.append('{"name": ' + value(data["name"]) + ', "steps": [')
        out.extend(value(step) + ("," if i + 1 < len(data["steps"]) else "") for i, step in enumerate(data["steps"]))
        out.append(
            '], "wires": ' + value(data["wires"]) + ', "frames": []}' + ("," if index + 1 < len(functions) else "")
        )
    out.append("]")
    (folder / filename).write_text("\n".join(out) + "\n", encoding="utf-8")


class Scene:
    def __init__(self):
        self.external = []
        self.resources = []
        self.nodes = []
        self.connections = []

    @staticmethod
    def block(header, props):
        return header + "\n" + "\n".join(f"{k} = {value(v)}" for k, v in props.items()) + "\n"

    def external_resource(self, resource_type, filename, identifier):
        self.external.append(f'[ext_resource type="{resource_type}" path="res://{filename}" id="{identifier}"]\n')

    def resource(self, resource_type, identifier, **props):
        self.resources.append(self.block(f'[sub_resource type="{resource_type}" id="{identifier}"]', props))
        return sub(identifier)

    def node(self, name, node_type, parent=None, **props):
        header = f'[node name="{name}" type="{node_type}"'
        if parent is not None:
            header += f' parent="{parent}"'
        self.nodes.append(self.block(header + "]", props))

    def connect(self, signal, source, target, method):
        self.connections.append(f'[connection signal="{signal}" from="{source}" to="{target}" method="{method}"]')

    def write(self, folder, filename="main.oscn"):
        count = 1 + len(self.external) + len(self.resources)
        content = [f"[orb_scene load_steps={count} format=3]\n"]
        content += self.external + self.resources + self.nodes + self.connections
        (folder / filename).write_text("\n".join(content) + "\n", encoding="utf-8")


def project(folder, title, three_d=False):
    folder.mkdir(parents=True, exist_ok=True)
    bindings = {
        "move_left": [65, 4194319],
        "move_right": [68, 4194321],
        "move_forward": [87, 4194320],
        "move_back": [83, 4194322],
        "restart": [82],
        "quit_game": [81] if three_d else [81, 4194305],
    }
    if three_d:
        bindings.update(jump=[32], sprint=[4194325], crouch=[67], toggle_capture=[77])
    text = f"""config_version=5

[application]
config/name={value(title)}
run/main_scene="res://main.oscn"
config/description="A complete native graph starter for UGN Engine. See README.md."

[display]
window/size/viewport_width=960
window/size/viewport_height=640
window/size/window_width_override=960
window/size/window_height_override=640
window/stretch/mode="canvas_items"

[rendering]
renderer/rendering_method="gl_compatibility"
renderer/rendering_method.mobile="gl_compatibility"
environment/defaults/default_clear_color=Color(0.018, 0.026, 0.07, 1)

[input]
"""
    for action, keys in bindings.items():
        events = [Raw('Object(InputEventKey,"physical_keycode":' + str(key) + ")") for key in keys]
        text += action + "=" + value({"deadzone": 0.2, "events": events}) + "\n"
    (folder / "project.orblit").write_text(text, encoding="utf-8")
    (folder / "export_presets.cfg").write_text(
        """[preset.0]
name="Windows Desktop"
platform="Windows Desktop"
runnable=true
advanced_options=false
dedicated_server=false
custom_features=""
export_filter="all_resources"
include_filter=""
exclude_filter=""
export_path=""
encryption_include_filters=""
encryption_exclude_filters=""
encrypt_pck=false
encrypt_directory=false

[preset.0.options]
custom_template/debug=""
custom_template/release=""
debug/export_console_wrapper=2
binary_format/architecture="x86_64"
binary_format/embed_pck=true
codesign/enable=false
application/modify_resources=false
application/export_d3d12=1
application/d3d12_agility_sdk_multiarch=false
""",
        encoding="utf-8",
    )


def game_graph(folder, slug, total, three_d=False):
    start = Function("_start", event=True)
    pointer = start.add("singleton", name="Input")
    normal_pointer = start.method("Input", "set_mouse_mode", pointer, [0])
    last = start.then(start.entry, normal_pointer)
    if three_d:
        controller = start.entity("Player/Controller")
        aim = start.method("BodyController3D", "look", controller, [vector(0, -0.25)])
        last = start.then(last, aim)
    ready = start.add("print", text="UGN_STARTER_READY:" + slug)
    start.then(last, ready)

    frame = Function("_frame", [("delta", 3)], event=True)
    sequence = frame.add("sequence", pins=4 if three_d else 2)
    frame.then(frame.entry, sequence)
    for slot, action, function in ((0, "restart", "restart"), (1, "quit_game", "quit_game")):
        read = frame.add("input_action", action=action, state="just_pressed")
        branch = frame.branch(sequence, read, slot)
        call = frame.call(function)
        frame.then(branch, call)
    if three_d:
        read = frame.add("input_action", action="toggle_capture", state="just_pressed")
        branch = frame.branch(sequence, read, 2)
        frame.then(branch, frame.call("toggle_pointer"))
        read = frame.add("input_action", action="ui_cancel", state="just_pressed")
        branch = frame.branch(sequence, read, 3)
        frame.then(branch, frame.call("release_pointer"))

    collect = Function("collect")
    already_won = collect.get("won")
    guard = collect.branch(collect.entry, already_won)
    count = collect.add("set", name="score", operator="+", value=1)
    collect.then(guard, count, 1)
    score = collect.get("score")
    # String's native constructor does not accept an integer. The utility str()
    # function does; its one argument uses the first extra pin of this vararg call.
    convert = collect.add("query_utility", function="str", pins=1)
    collect.wire(score, 0, convert, 0)
    prefix = collect.op("+", right=convert, a="SIGNALS  ")
    formatted = collect.op("+", left=prefix, b=f" / {total}")
    label = collect.entity("HUD/Score")
    update = collect.method("Label", "set_text", label)
    collect.wire(formatted, 0, update, 2)
    collect.then(count, update)
    log = collect.add("print")
    collect.wire(formatted, 0, log, 1)
    collect.then(update, log)
    check = collect.op(">=", left=score, b=total)
    done = collect.branch(log, check)
    set_won = collect.add("set", name="won", value=True)
    collect.then(done, set_won)
    panel = collect.entity("HUD/WinPanel")
    show = collect.set_property("CanvasItem", "visible", panel, True)
    collect.then(set_won, show)
    collect.then(show, collect.add("print", text="UGN_STARTER_WIN:" + slug))

    restart = Function("restart")
    stage = restart.add("stage")
    reload_scene = restart.method("Stage", "reload_current_scene", stage)
    restart.then(restart.entry, reload_scene)

    quit_game = Function("quit_game")
    device = quit_game.add("singleton", name="Input")
    release = quit_game.method("Input", "set_mouse_mode", device, [0])
    quit_game.then(quit_game.entry, release)
    stage = quit_game.add("stage")
    quit_game.then(release, quit_game.method("Stage", "quit", stage, [0]))
    functions = [start, frame, collect, restart, quit_game]

    if three_d:
        toggle = Function("toggle_pointer")
        device = toggle.add("singleton", name="Input")
        current = toggle.method("Input", "get_mouse_mode", device, pure=True)
        captured = toggle.op("==", left=current, b=2)
        choose = toggle.add("select", a=0, b=2)
        toggle.wire(captured, 0, choose, 0)
        change = toggle.method("Input", "set_mouse_mode", device)
        toggle.wire(choose, 0, change, 2)
        toggle.then(toggle.entry, change)
        release = Function("release_pointer")
        device = release.add("singleton", name="Input")
        release.then(release.entry, release.method("Input", "set_mouse_mode", device, [0]))
        step = Function("_step", [("delta", 3)], event=True)
        player = step.entity("Player")
        position = step.property("Entity3D", "position", player)
        components = step.add("decompose", type="Vector3", pins=3)
        step.wire(position, 0, components, 0)
        fallen = step.op("<", b=-6.0)
        step.wire(components, 1, fallen, 0)
        branch = step.branch(step.entry, fallen)
        reset = step.method("Entity3D", "set_position", player, [vector(0, 0.2, 10)])
        step.then(branch, reset)
        stop = step.method("CharacterBody3D", "set_velocity", player, [vector(0, 0, 0)])
        step.then(reset, stop)
        functions += [toggle, release, step]

    write_graph(
        folder,
        "game.ograph",
        "Entity3D" if three_d else "Entity2D",
        functions,
        [{"name": "score", "type": 2, "default": 0}, {"name": "won", "type": 1, "default": False}],
    )


def pickup_graph(folder, three_d=False):
    enter = Function("_on_body_entered", [("body", 24)])
    used = enter.get("collected")
    gate = enter.branch(enter.entry, used)
    mark = enter.add("set", name="collected", value=True)
    enter.then(gate, mark, 1)
    hide = enter.method("Entity3D" if three_d else "CanvasItem", "hide")
    enter.then(mark, hide)
    game = enter.entity("..")
    collect = enter.call("collect", game)
    enter.then(hide, collect)
    # Keep the hidden Area alive: the guard makes repeated overlap signals harmless,
    # and avoids changing physics monitoring while an in/out signal is locked.
    write_graph(
        folder,
        "signal.ograph",
        "Area3D" if three_d else "Area2D",
        [enter],
        [{"name": "collected", "type": 1, "default": False}],
    )


def label(scene, name, parent, text, rect, size=20, tint=None):
    x, y, w, h = rect
    props = {
        "offset_left": x,
        "offset_top": y,
        "offset_right": x + w,
        "offset_bottom": y + h,
        "mouse_filter": 2,
        "theme_override_font_sizes/font_size": size,
        "text": text,
    }
    if tint is not None:
        props["theme_override_colors/font_color"] = tint
    scene.node(name, "Label", parent, **props)


def hud(scene, title, total, instructions, objective):
    scene.node("HUD", "CanvasLayer", ".")
    scene.node(
        "Header",
        "ColorRect",
        "HUD",
        offset_right=960,
        offset_bottom=112,
        color=color(0.035, 0.045, 0.10, 0.98),
        mouse_filter=2,
    )
    label(scene, "Brand", "HUD", "U G N  /  STARTER MISSIONS", (30, 12, 450, 20), 13, color(0.49, 0.56, 0.75))
    label(scene, "Title", "HUD", title, (28, 34, 600, 42), 29, color(0.90, 0.94, 1))
    label(scene, "Objective", "HUD", objective, (30, 80, 670, 25), 17, color(0.55, 0.80, 0.94))
    label(scene, "Score", "HUD", f"SIGNALS  0 / {total}", (736, 22, 220, 32), 22, color(0.40, 0.96, 0.85))
    scene.node(
        "Restart",
        "Button",
        "HUD",
        offset_left=738,
        offset_top=64,
        offset_right=842,
        offset_bottom=98,
        text="Restart [R]",
        focus_mode=0,
    )
    scene.node(
        "Quit",
        "Button",
        "HUD",
        offset_left=852,
        offset_top=64,
        offset_right=932,
        offset_bottom=98,
        text="Quit [Q]",
        focus_mode=0,
    )
    scene.connect("pressed", "HUD/Restart", ".", "restart")
    scene.connect("pressed", "HUD/Quit", ".", "quit_game")
    scene.node(
        "Footer",
        "ColorRect",
        "HUD",
        offset_top=592,
        offset_right=960,
        offset_bottom=640,
        color=color(0.035, 0.045, 0.10, 0.98),
        mouse_filter=2,
    )
    label(scene, "Controls", "HUD", instructions, (30, 605, 900, 30), 15, color(0.68, 0.74, 0.87))
    scene.node(
        "WinPanel",
        "ColorRect",
        "HUD",
        visible=False,
        offset_left=170,
        offset_top=238,
        offset_right=790,
        offset_bottom=408,
        color=color(0.055, 0.09, 0.18, 0.97),
        mouse_filter=2,
    )
    label(scene, "Complete", "HUD/WinPanel", "MISSION COMPLETE", (34, 22, 560, 48), 36, color(0.4, 0.96, 0.85))
    label(scene, "Message", "HUD/WinPanel", "Every signal recovered. The route is yours.", (36, 78, 550, 32), 22)
    label(
        scene,
        "Again",
        "HUD/WinPanel",
        "Press R to replay, or open the graphs and make it your own.",
        (36, 121, 560, 28),
        16,
        color(0.68, 0.74, 0.87),
    )


def polygon(scene, name, parent, points, tint, position=None):
    props = {
        "polygon": Raw(
            "PackedVector2Array(" + ", ".join(str(component) for point in points for component in point) + ")"
        ),
        "color": tint,
    }
    if position is not None:
        props["position"] = vector(*position)
    scene.node(name, "Polygon2D", parent, **props)


def rect_polygon(scene, name, parent, width, height, tint):
    polygon(
        scene,
        name,
        parent,
        [(-width / 2, -height / 2), (width / 2, -height / 2), (width / 2, height / 2), (-width / 2, height / 2)],
        tint,
    )


def cosmic_collector():
    folder = ROOT / "cosmic-collector"
    project(folder, "UGN / Cosmic Collector")
    game_graph(folder, "cosmic-collector", 5)
    pickup_graph(folder)
    move = Function("_step", [("delta", 3)], event=True)
    device = move.add("singleton", name="Input")
    direction = move.method(
        "Input", "get_vector", device, ["move_left", "move_right", "move_forward", "move_back"], pure=True
    )
    speed = move.get("speed")
    velocity = move.op("*", direction, speed)
    set_velocity = move.method("CharacterBody2D", "set_velocity")
    move.wire(velocity, 0, set_velocity, 2)
    move.then(move.entry, set_velocity)
    move.then(set_velocity, move.method("CharacterBody2D", "move_and_slide"))
    write_graph(
        folder,
        "player.ograph",
        "CharacterBody2D",
        [move],
        [{"name": "speed", "type": 3, "default": 260.0, "exported": True}],
    )

    scene = Scene()
    for identifier, filename in (("1", "game.ograph"), ("2", "player.ograph"), ("3", "signal.ograph")):
        scene.external_resource("GraphScript", filename, identifier)
    scene.resource("CircleShape2D", "PlayerShape", radius=14.0)
    scene.resource("CircleShape2D", "SignalShape", radius=23.0)
    walls = [
        ("West", (24, 352), (16, 472)),
        ("East", (936, 352), (16, 472)),
        ("North", (480, 120), (928, 16)),
        ("South", (480, 584), (928, 16)),
        ("FirstWall", (320, 320), (28, 216)),
        ("SecondWall", (620, 380), (28, 244)),
        ("Crossbar", (780, 340), (160, 26)),
    ]
    for name, _, size in walls:
        scene.resource("RectangleShape2D", name + "Shape", size=vector(*size))
    scene.node("Main", "Entity2D", script=ext("1"))
    polygon(scene, "DeepSpace", ".", [(0, 0), (960, 0), (960, 640), (0, 640)], color(0.018, 0.026, 0.07))
    rng = random.Random(6201)
    for i in range(74):
        x, y = rng.randint(42, 918), rng.randint(140, 566)
        radius = 1.0 if i % 5 else 2.0
        polygon(
            scene,
            f"Star{i:02}",
            ".",
            [(-radius, 0), (0, -radius), (radius, 0), (0, radius)],
            color(0.32, 0.42, 0.65, 0.8),
            (x, y),
        )
    for name, position, size in walls:
        scene.node(name, "StaticBody2D", ".", position=vector(*position), collision_layer=1, collision_mask=2)
        scene.node("Shape", "CollisionShape2D", name, shape=sub(name + "Shape"))
        rect_polygon(scene, "Edge", name, size[0], size[1], color(0.24, 0.39, 0.65))
        rect_polygon(scene, "Face", name, size[0] - 4, size[1] - 4, color(0.07, 0.105, 0.20))
    scene.node(
        "Player",
        "CharacterBody2D",
        ".",
        position=vector(120, 220),
        motion_mode=1,
        collision_layer=2,
        collision_mask=1,
        script=ext("2"),
    )
    scene.node("Shape", "CollisionShape2D", "Player", shape=sub("PlayerShape"))
    polygon(scene, "Hull", "Player", [(0, -20), (16, 15), (0, 9), (-16, 15)], color(0.35, 0.98, 0.85))
    polygon(scene, "Cockpit", "Player", [(0, -12), (6, 6), (-6, 6)], color(0.92, 1.0, 1.0))
    positions = [(140, 500), (440, 180), (540, 500), (780, 200), (840, 500)]
    for i, position in enumerate(positions, 1):
        name = f"Signal{i}"
        scene.node(
            name, "Area2D", ".", position=vector(*position), collision_layer=0, collision_mask=2, script=ext("3")
        )
        scene.node("Shape", "CollisionShape2D", name, shape=sub("SignalShape"))
        polygon(scene, "Halo", name, [(0, -26), (26, 0), (0, 26), (-26, 0)], color(0.30, 0.19, 0.57))
        polygon(scene, "Core", name, [(0, -17), (17, 0), (0, 17), (-17, 0)], color(0.72, 0.50, 1.0))
        polygon(scene, "Spark", name, [(0, -8), (8, 0), (0, 8), (-8, 0)], color(0.96, 0.91, 1.0))
        scene.connect("body_entered", name, name, "_on_body_entered")
    hud(
        scene,
        "COSMIC COLLECTOR",
        5,
        "WASD / ARROWS  move     •     R  restart     •     Q / ESC  quit",
        "Recover five violet signals. Find a path around the station walls.",
    )
    scene.write(folder)
    validation(folder, "cosmic-collector", positions)
    write_readme(
        folder,
        "Cosmic Collector",
        "A complete top-down collection game: recover five signals in a solid-wall arena.",
        "WASD or arrows move; R restarts; Q or Escape quits. The visible Restart and Quit buttons also work.",
        "Change Player’s exported speed, move the wall parents, or duplicate a Signal and increase the goal in game.ograph.",
    )
    return {
        "id": "cosmic-collector",
        "name": "Cosmic Collector",
        "executable": "CosmicCollector.exe",
        "ready_marker": "UGN_STARTER_READY:cosmic-collector",
        "validation_scene": "res://validation.oscn",
        "validation_marker": "UGN_STARTER_VALIDATION_PASS:cosmic-collector",
    }


def validation(folder, slug, signals, three_d=False):
    test = Function("_start", event=True)
    stage = test.add("stage")
    device = test.add("singleton", name="Input")
    player = test.entity("Game/Player")
    game = test.entity("Game")
    klass = "Entity3D" if three_d else "Entity2D"
    body = "CharacterBody3D" if three_d else "CharacterBody2D"
    last = test.then(test.entry, test.add("print", text="UGN_STARTER_VALIDATION_BEGIN:" + slug))

    def flow(step):
        nonlocal last
        last = test.then(last, step)
        return step

    def wait(seconds):
        flow(test.add("wait", seconds=seconds))

    def assert_true(condition, reason):
        nonlocal last
        branch = test.branch(last, condition)
        fail = test.add("print", text="UGN_STARTER_VALIDATION_FAIL:" + slug + ":" + reason)
        test.then(branch, fail, 1)
        quit_failure = test.method("Stage", "quit", stage, [1])
        test.then(fail, quit_failure)
        # A pass marker for each asserted behavior helps locate a later failure.
        passed = test.add("print", text="UGN_STARTER_CHECK:" + slug + ":" + reason)
        test.then(branch, passed)
        last = passed

    def position_component(index):
        position = test.property(klass, "position", player)
        decompose = test.add("decompose", type="Vector3" if three_d else "Vector2", pins=3 if three_d else 2)
        test.wire(position, 0, decompose, 0)
        return decompose, index

    def compare_component(index, operator, limit):
        component, pin = position_component(index)
        result = test.op(operator, b=limit)
        test.wire(component, pin, result, 0)
        return result

    wait(0.5 if three_d else 0.10)
    flow(test.method("Input", "action_press", device, ["move_right", 1.0]))
    wait(0.35 if three_d else 0.25)
    flow(test.method("Input", "action_release", device, ["move_right"]))
    assert_true(compare_component(0, ">", 0.5 if three_d else 150.0), "movement")
    if three_d:
        grounded = test.method(body, "is_on_floor", player, pure=True)
        assert_true(grounded, "ground_collision")
    wall_start = vector(13.5, 0.1, 8) if three_d else vector(260, 320)
    flow(test.method(klass, "set_position", player, [wall_start]))
    flow(test.method(body, "set_velocity", player, [vector(0, 0, 0) if three_d else vector(0, 0)]))
    flow(test.method("Input", "action_press", device, ["move_right", 1.0]))
    wait(0.65)
    flow(test.method("Input", "action_release", device, ["move_right"]))
    assert_true(compare_component(0, "<", 14.6 if three_d else 296.0), "wall_blocks")
    assert_true(compare_component(0, ">", 13.7 if three_d else 280.0), "reached_wall")

    for index, position in enumerate(signals, 1):
        # Teleporting enters the real Area; its body_entered callback performs collection.
        flow(test.method(klass, "set_position", player, [vector(*position)]))
        flow(test.method(body, "set_velocity", player, [vector(0, 0, 0) if three_d else vector(0, 0)]))
        wait(0.16)
        score = test.method("Object", "get", game, ["score"], pure=True)
        assert_true(test.op("==", left=score, b=index), f"collect_{index}")
        if index == 1:
            # Exit and re-enter the first Area before winning. This checks the pickup's
            # own one-shot guard rather than relying on the game's final won guard.
            safe = vector(0, 0.1, 10) if three_d else vector(120, 220)
            flow(test.method(klass, "set_position", player, [safe]))
            wait(0.16)
            flow(test.method(klass, "set_position", player, [vector(*position)]))
            wait(0.16)
            score = test.method("Object", "get", game, ["score"], pure=True)
            assert_true(test.op("==", left=score, b=1), "pickup_reentry_does_not_duplicate")
    won = test.method("Object", "get", game, ["won"], pure=True)
    assert_true(won, "win_state")
    panel = test.entity("Game/HUD/WinPanel")
    shown = test.property("CanvasItem", "visible", panel)
    assert_true(shown, "win_interface")
    wait(0.20)
    score = test.method("Object", "get", game, ["score"], pure=True)
    assert_true(test.op("==", left=score, b=len(signals)), "one_collection_per_signal")
    flow(test.add("print", text="UGN_STARTER_VALIDATION_PASS:" + slug))
    flow(test.method("Stage", "quit", stage, [0]))
    write_graph(folder, "validation.ograph", "Entity", [test])
    (folder / "validation.oscn").write_text(
        """[orb_scene load_steps=3 format=3]

[ext_resource type="GraphScript" path="res://validation.ograph" id="1"]
[ext_resource type="Prefab" path="res://main.oscn" id="2"]

[node name="Validation" type="Entity"]
script = ExtResource("1")

[node name="Game" parent="." instance=ExtResource("2")]
""",
        encoding="utf-8",
    )


def orbital_course():
    folder = ROOT / "orbital-course"
    project(folder, "UGN / Orbital Course", three_d=True)
    game_graph(folder, "orbital-course", 3, three_d=True)
    pickup_graph(folder, three_d=True)
    scene = Scene()
    scene.external_resource("GraphScript", "game.ograph", "1")
    scene.external_resource("GraphScript", "signal.ograph", "2")
    for identifier, tint in (
        ("DeckMaterial", color(0.07, 0.11, 0.19)),
        ("WallMaterial", color(0.16, 0.23, 0.36)),
        ("StepMaterial", color(0.18, 0.29, 0.39)),
        ("PilotMaterial", color(0.27, 0.92, 0.81)),
    ):
        scene.resource("StandardMaterial3D", identifier, albedo_color=tint, roughness=0.85)
    scene.resource("StandardMaterial3D", "SignalMaterial", albedo_color=color(0.63, 0.35, 1.0), shading_mode=0)
    scene.resource("StandardMaterial3D", "SignalCoreMaterial", albedo_color=color(0.94, 0.84, 1.0), shading_mode=0)
    scene.resource("StandardMaterial3D", "GuideMaterial", albedo_color=color(0.19, 0.70, 0.75), shading_mode=0)
    scene.resource(
        "Environment",
        "Environment",
        background_mode=1,
        background_color=color(0.015, 0.022, 0.065),
        ambient_light_source=2,
        ambient_light_color=color(0.43, 0.56, 0.78),
        ambient_light_energy=0.75,
    )
    blocks = [
        ("Deck", (30, 1, 30), (0, -0.5, 0), "DeckMaterial"),
        ("WestRail", (0.4, 1.2, 30), (-14.8, 0.6, 0), "WallMaterial"),
        ("EastRail", (0.4, 1.2, 30), (14.8, 0.6, 0), "WallMaterial"),
        ("NorthRail", (30, 1.2, 0.4), (0, 0.6, -14.8), "WallMaterial"),
        ("SouthRail", (30, 1.2, 0.4), (0, 0.6, 14.8), "WallMaterial"),
        ("LowStep", (4, 0.5, 3), (7, 0.25, 4.5), "StepMaterial"),
        ("SignalPlatform", (6, 1, 6), (7, 0.5, 0), "StepMaterial"),
        ("Barrier", (10, 2, 0.7), (0, 1, -4), "WallMaterial"),
        ("WestObstacle", (2, 1.3, 3), (-6, 0.65, -1), "WallMaterial"),
    ]
    for name, size, _, _ in blocks:
        scene.resource("BoxMesh", name + "Mesh", size=vector(*size))
        scene.resource("BoxShape3D", name + "Shape", size=vector(*size))
    scene.resource("CapsuleShape3D", "PilotShape", radius=0.35, height=1.8)
    scene.resource("CapsuleMesh", "PilotMesh", radius=0.35, height=1.8, radial_segments=16, rings=4)
    scene.resource("BoxShape3D", "SignalShape", size=vector(2.8, 3.0, 2.8))
    scene.resource("CylinderMesh", "SignalRing", top_radius=1.2, bottom_radius=1.2, height=0.08, radial_segments=24)
    scene.resource("SphereMesh", "SignalCore", radius=0.36, height=0.72, radial_segments=16, rings=8)
    scene.resource("CylinderMesh", "SignalColumn", top_radius=0.055, bottom_radius=0.055, height=1.7, radial_segments=8)
    scene.resource("BoxMesh", "GridLineX", size=vector(27.5, 0.025, 0.035))
    scene.resource("BoxMesh", "GridLineZ", size=vector(0.035, 0.025, 27.5))
    scene.resource("SphereMesh", "StarMesh", radius=0.04, height=0.08, radial_segments=4, rings=2)

    scene.node("Main", "Entity3D", script=ext("1"))
    scene.node("Space", "WorldEnvironment", ".", environment=sub("Environment"))
    scene.node(
        "Sun",
        "DirectionalLight3D",
        ".",
        rotation=vector(-0.85, -0.52, 0),
        light_color=color(0.68, 0.80, 1.0),
        light_energy=1.25,
        shadow_enabled=False,
    )
    for name, _, position, material in blocks:
        scene.node(name, "StaticBody3D", ".", position=vector(*position), collision_layer=1, collision_mask=2)
        scene.node("Mesh", "MeshInstance3D", name, mesh=sub(name + "Mesh"), material_override=sub(material))
        scene.node("Shape", "CollisionShape3D", name, shape=sub(name + "Shape"))
    for i, coordinate in enumerate(range(-12, 13, 3)):
        scene.node(
            f"GridX{i}",
            "MeshInstance3D",
            ".",
            position=vector(0, 0.015, coordinate),
            mesh=sub("GridLineX"),
            material_override=sub("GuideMaterial"),
        )
        scene.node(
            f"GridZ{i}",
            "MeshInstance3D",
            ".",
            position=vector(coordinate, 0.015, 0),
            mesh=sub("GridLineZ"),
            material_override=sub("GuideMaterial"),
        )
    rng = random.Random(6202)
    for i in range(36):
        scene.node(
            f"Star{i:02}",
            "MeshInstance3D",
            ".",
            position=vector(rng.uniform(-38, 38), rng.uniform(6, 28), rng.uniform(-45, -20)),
            mesh=sub("StarMesh"),
            material_override=sub("SignalCoreMaterial"),
        )
    scene.node("Player", "CharacterBody3D", ".", position=vector(0, 0.2, 10), collision_layer=2, collision_mask=1)
    scene.node("Shape", "CollisionShape3D", "Player", position=vector(0, 0.9, 0), shape=sub("PilotShape"))
    scene.node(
        "Mesh",
        "MeshInstance3D",
        "Player",
        position=vector(0, 0.9, 0),
        mesh=sub("PilotMesh"),
        material_override=sub("PilotMaterial"),
    )
    scene.node("Boom", "CameraBoom3D", "Player", length=6.0, shoulder_offset=vector(0.45, 0.15), collision_mask=1)
    scene.node("Camera", "Camera3D", "Player/Boom", current=True, fov=70.0)
    scene.node(
        "Controller",
        "ThirdPersonController3D",
        "Player",
        boom=path("../Boom"),
        walk_speed=5.0,
        sprint_scale=1.7,
        jump_speed=7.0,
    )
    scene.node("Input", "DeviceSampler", "Player", controller=path("../Controller"))
    positions = [(-7, 0.1, 4), (7, 1.1, 0), (0, 0.1, -10)]
    for index, position in enumerate(positions, 1):
        name = f"Signal{index}"
        scene.node(
            name, "Area3D", ".", position=vector(*position), collision_layer=0, collision_mask=2, script=ext("2")
        )
        scene.node("Shape", "CollisionShape3D", name, position=vector(0, 1.1, 0), shape=sub("SignalShape"))
        scene.node("Ring", "MeshInstance3D", name, mesh=sub("SignalRing"), material_override=sub("SignalMaterial"))
        scene.node(
            "Column",
            "MeshInstance3D",
            name,
            position=vector(0, 0.9, 0),
            mesh=sub("SignalColumn"),
            material_override=sub("SignalMaterial"),
        )
        scene.node(
            "Core",
            "MeshInstance3D",
            name,
            position=vector(0, 1.8, 0),
            mesh=sub("SignalCore"),
            material_override=sub("SignalCoreMaterial"),
        )
        scene.connect("body_entered", name, name, "_on_body_entered")
    hud(
        scene,
        "ORBITAL COURSE",
        3,
        "WASD / ARROWS move   •   SPACE jump   •   SHIFT sprint   •   M mouse look   •   ESC release   •   R reset",
        "Reach three violet beacons. Jump the step and explore beyond the barrier.",
    )
    scene.write(folder)
    validation(folder, "orbital-course", positions, three_d=True)
    write_readme(
        folder,
        "Orbital Course",
        "A third-person orbital station course with solid terrain, a jumpable platform, three beacon triggers, and a completion display.",
        "WASD or arrows move; Space jumps; Shift sprints; C crouches; M toggles captured mouse look; Escape releases the pointer; R restarts; Q quits. The Restart and Quit buttons work when the pointer is visible. If you jump off the deck, falling below the course returns you to the starting point.",
        "Select Player/Controller to tune Walk Speed, Jump Speed, or Sprint Scale. Move complete block parents so their meshes and collision shapes stay together. The graph includes pointer capture/release and fall recovery. Add beacons by duplicating an entire Signal and adjusting the goal in game.ograph.",
    )
    return {
        "id": "orbital-course",
        "name": "Orbital Course",
        "executable": "OrbitalCourse.exe",
        "ready_marker": "UGN_STARTER_READY:orbital-course",
        "validation_scene": "res://validation.oscn",
        "validation_marker": "UGN_STARTER_VALIDATION_PASS:orbital-course",
    }


def write_readme(folder, title, description, controls, editing):
    (folder / "README.md").write_text(
        f"""# UGN / {title}

{description}

## Open and play

Import this folder’s `project.orblit` in the UGN project manager, open the project, and run with F5. The project contains its main scene, native graph scripts, input actions, original procedural visuals, a working score/win display, and Restart/Quit controls. No asset download or third-party plug-in is required.

{controls}

## Make it your own

{editing}

`game.ograph` owns score, completion, restart and quit. `signal.ograph` reacts to the actual Area body-entered signal, marks each pickup once, hides it, and calls the game’s collect function. Scene connections are saved in `main.oscn`. Graphs open in Logic/Visual. Preserve the Event/Entry steps when experimenting: the preview’s native Add Function workflow does not yet create them for you.

The `.ograph` files are native text resources, not JSON, GDScript, or C#. The scene uses native UGN class names and `[orb_scene]` serialization. All visuals are built from standard engine geometry and UI controls; no imported image/font assets are required.

## Validation

The normal game emits `UGN_STARTER_READY:{folder.name}` after startup. This is a startup marker, not an assertion that the game was fully tested.

The separate `validation.oscn` instantiates the real game, presses/releases a movement action, checks movement and wall collision, enters each real pickup Area, checks score, checks the win flag and visible win interface, and verifies no duplicate score while remaining in the last Area. It emits `UGN_STARTER_VALIDATION_PASS:{folder.name}` and quits with exit code 0 only after these checks. Failed assertions print `UGN_STARTER_VALIDATION_FAIL:{folder.name}:<check>` and quit with code 1. A graph compile/runtime error can prevent completion, so automation must require the PASS marker as well as a successful process exit.

Example commands after building a compatible UGN editor (replace the executable path):

```powershell
& "C:\\UGN\\UGN-Engine.console.exe" --headless --path . --editor --import
& "C:\\UGN\\UGN-Engine.console.exe" --headless --path . --fixed-fps 60 --quit-after 600 res://validation.oscn
```

The files were source-reviewed while authored. Successful import, runtime, and standalone results must be established by CI or local execution; the presence of this validation scene alone does not establish a pass.

## Export

`export_presets.cfg` supplies a Windows Desktop x86_64 preset with embedded project data and console wrappers in both Debug and Release. Matching UGN export templates remain a prerequisite. Export to a folder outside the editable project, keep the complete output, and test the exported game from that output folder with no editor project beside it.

## Source and regeneration

These are original UGN starter examples. Their native format and APIs were checked against UGN source revision `a00a19449b67e1b9934b499bae549589005a8489`; later builds must validate compatibility. The repository’s license applies. Regenerate from `samples/ugn-starters/generate_starters.py` only when deliberately replacing edits to generated fixtures.
""",
        encoding="utf-8",
    )


def main():
    starters = [cosmic_collector(), orbital_course()]
    manifest = ROOT / "starters.json"
    if manifest.exists():
        existing = json.loads(manifest.read_text(encoding="utf-8"))
        advanced_ids = {"neon-district", "afterlight-district"}
        starters.extend(starter for starter in existing if starter["id"] in advanced_ids)
    manifest.write_text(json.dumps(starters, indent=2) + "\n", encoding="utf-8")
    print("Generated: " + ", ".join(starter["id"] for starter in starters))


if __name__ == "__main__":
    main()
