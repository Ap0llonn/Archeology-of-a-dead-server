"""Build everything in /Game/Features/MainMenu (editor closed), then run place_ue.py for the map:

    UnrealEditor-Cmd <project>.uproject -run=pythonscript \
        -script=SourceArt/MainMenu/import_ue.py -EnablePlugins=PythonScriptPlugin

Blueprints are only built when missing: delete one in the editor to have it rebuilt.
"""
import os

import unreal
from editor_toolset.toolsets.blueprint import BlueprintTools as BT

SRC = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "SourceArt/MainMenu")
DST = "/Game/Features/MainMenu"
tools = unreal.AssetToolsHelpers.get_asset_tools()
mel, eal = unreal.MaterialEditingLibrary, unreal.EditorAssetLibrary
P = unreal.MaterialProperty
UMG = unreal.get_default_object(unreal.UMGToolSet)


def exists(name):
    return eal.does_asset_exist(f"{DST}/{name}")


# ------------------------------------------------------------------ music
t = unreal.AssetImportTask()
t.filename, t.destination_path, t.destination_name = os.path.join(SRC, "S_MenuMusic.wav"), DST, "S_MenuMusic"
t.automated = t.replace_existing = True
t.save = False
tools.import_asset_tasks([t])
wave = unreal.load_asset(f"{DST}/S_MenuMusic")
wave.set_editor_property("looping", True)
eal.save_loaded_asset(wave)


# -------------------------------------------------------------- materials
def material(name, ui=False):
    m = unreal.load_asset(f"{DST}/{name}") if exists(name) else tools.create_asset(name, DST, unreal.Material, unreal.MaterialFactoryNew())
    mel.delete_all_material_expressions(m)
    if ui:
        m.set_editor_property("material_domain", unreal.MaterialDomain.MD_UI)
        m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    return m


def expr(m, cls, y, **props):
    e = mel.create_material_expression(m, getattr(unreal, "MaterialExpression" + cls), -700, y)
    for k, v in props.items():
        e.set_editor_property(k, v)
    return e


def custom(m, code, inputs, out=unreal.CustomMaterialOutputType.CMOT_FLOAT1):
    e = expr(m, "Custom", 0, code=code, output_type=out)
    pins = []
    for n in inputs:
        c = unreal.CustomInput()
        c.set_editor_property("input_name", n)
        pins.append(c)
    e.set_editor_property("inputs", pins)
    for k, (n, (src, pin)) in enumerate(inputs.items()):
        mel.connect_material_expressions(src, pin, e, n)
    return e


def done(m):
    mel.recompile_material(m)
    eal.save_loaded_asset(m)


F3 = unreal.CustomMaterialOutputType.CMOT_FLOAT3
for name, rgb in (("M_Menu_LED_Green", "0.05,1,0.15"), ("M_Menu_LED_Amber", "1,0.42,0.02")):
    m = material(name)              # each LED blinks on its own, from its position
    e = custom(m, f"""float3 c = floor(Pos / 2.0);
float h = frac(sin(dot(c, float3(12.9898, 78.233, 37.719))) * 43758.5453);
float busy = step(0.55, h);
float on = lerp(1.0, step(0.45, frac(T * (1.0 + 5.0 * frac(h * 17.0)) + h * 9.0)), busy);
return float3({rgb}) * (0.04 + 0.96 * on) * 160.0;""",
               {"Pos": (expr(m, "WorldPosition", 100), ""), "T": (expr(m, "Time", 200), "")}, F3)
    mel.connect_material_property(e, "", P.MP_EMISSIVE_COLOR)
    done(m)

m = material("M_Menu_Tube")         # custom primitive data 0 = how lit the tube is
lit = expr(m, "ScalarParameter", 0, parameter_name="Lit", default_value=1.0, use_custom_primitive_data=True, primitive_data_index=0)
e = custom(m, "return float3(0.86, 0.95, 1.0) * (0.3 + 150.0 * Lit);", {"Lit": (lit, "")}, F3)
mel.connect_material_property(e, "", P.MP_EMISSIVE_COLOR)
done(m)

m = material("M_Menu_Floor")        # 60 cm raised-floor tiles
pos = expr(m, "WorldPosition", 100)
line = "float2 g = abs(frac(Pos.xy / 60.0) - 0.5) * 60.0; float l = smoothstep(29.4, 29.7, max(g.x, g.y)); "
hsh = "float h = frac(sin(dot(floor(Pos.xy / 60.0), float2(12.9898, 78.233))) * 43758.5453); "
mel.connect_material_property(custom(m, line + hsh + "return lerp(0.055 + 0.02 * h, 0.008, l) * float3(0.95, 1.0, 1.06);", {"Pos": (pos, "")}, F3), "", P.MP_BASE_COLOR)
mel.connect_material_property(custom(m, line + hsh + "return lerp(0.30 + 0.08 * h, 0.8, l);", {"Pos": (pos, "")}), "", P.MP_ROUGHNESS)
done(m)

m = material("M_Menu_Shade", ui=True)   # dark on the left, behind the buttons
uv = expr(m, "TextureCoordinate", 100)
mel.connect_material_property(expr(m, "Constant3Vector", 0, constant=unreal.LinearColor(.002, .003, .004, 1)), "", P.MP_EMISSIVE_COLOR)
mel.connect_material_property(custom(m, "return 0.94 * smoothstep(0.0, 0.75, 1.0 - UV.x);", {"UV": (uv, "")}), "", P.MP_OPACITY)
done(m)


# ------------------------------------------------------- blueprint helpers
def pin(node, name, out=False):
    info = BT._get_node_info(node)
    for p in (info.output_pins if out else info.input_pins):
        if str(p.name).lower() == name.lower():
            return p.pin_id
    raise RuntimeError(f"no pin {name} on {node.get_name()}: {[str(p.name) for p in (*info.input_pins, *info.output_pins)]}")


class Graph:
    def __init__(self, bp, clear=True):
        self.g = BT.get_graph(bp, "EventGraph")
        self.ed = unreal.BlueprintGraphEditor.get_graph_editor(self.g)
        self.x = 0
        if clear:
            for n in BT.find_nodes(self.g):
                BT.delete_node(n)

    def node(self, type_id, y=0, cls=None, **values):
        n = BT.create_node(self.g, type_id, unreal.IntPoint(self.x, y), cls) if cls else BT.create_node(self.g, type_id, unreal.IntPoint(self.x, y))
        self.x += 260
        for k, v in values.items():
            self.set(n, k, v)
        return n

    def set(self, n, k, v):
        if isinstance(v, tuple):
            BT.connect_pins(pin(v[0], v[1], True), pin(n, k))
        else:
            BT.set_pin_value(pin(n, k), v)

    def var(self, name, y=300):
        n = self.ed.add_get_member_variable_node(name)
        n.set_node_pos(unreal.IntPoint(self.x, y))
        return (n, name)

    def chain(self, *nodes):
        for a, b in zip(nodes, nodes[1:]):
            BT.connect_pins(pin(a, "then", True), pin(b, "execute"))


# ------------------------------------------------------------- menu widget
if not exists("WBP_MainMenu"):
    wbp = UMG.call_method("CreateWidgetBlueprint", (DST, "WBP_MainMenu", unreal.UserWidget.static_class()))

    def add(cls, name, parent=None):
        i = UMG.call_method("AddWidget", (wbp, cls.static_class(), name, parent, -1))
        return i.get_editor_property("widget"), i.get_editor_property("slot")

    def linear(h, a=1.0):
        def c(x):
            x = int(x, 16) / 255
            return x / 12.92 if x <= .04045 else ((x + .055) / 1.055) ** 2.4
        return unreal.LinearColor(c(h[0:2]), c(h[2:4]), c(h[4:6]), a)

    def slate(h, a=1.0):
        s = unreal.SlateColor()
        s.set_editor_property("specified_color", linear(h, a))
        s.set_editor_property("color_use_rule", unreal.SlateColorStylingMode.USE_COLOR_SPECIFIED)
        return s

    def font(size, spacing):
        f = unreal.SlateFontInfo()
        f.set_editor_property("font_object", unreal.load_asset("/Engine/EngineFonts/DroidSansMono"))
        f.set_editor_property("size", size)
        f.set_editor_property("letter_spacing", spacing)
        return f

    def text(parent, name, words, size, spacing, color=None):
        w, s = add(unreal.TextBlock, name, parent)
        w.set_editor_property("text", unreal.Text(words))
        w.set_editor_property("font", font(size, spacing))
        if color:
            w.set_editor_property("color_and_opacity", slate(color))
        else:                                   # take the button's colour, so it changes on hover
            c = unreal.SlateColor()
            c.set_editor_property("color_use_rule", unreal.SlateColorStylingMode.USE_COLOR_FOREGROUND)
            w.set_editor_property("color_and_opacity", c)
        return w, s

    def brush(h=None, a=1.0):
        b = unreal.SlateBrush()
        b.set_editor_property("draw_as", unreal.SlateBrushDrawType.IMAGE if h else unreal.SlateBrushDrawType.NO_DRAW_TYPE)
        if h:
            b.set_editor_property("tint_color", slate(h, a))
        return b

    root, _ = add(unreal.CanvasPanel, "Root")
    shade, s = add(unreal.Image, "Shade", root)
    b = unreal.SlateBrush()
    b.set_editor_property("resource_object", unreal.load_asset(f"{DST}/M_Menu_Shade"))
    shade.set_editor_property("brush", b)
    shade.set_editor_property("visibility", unreal.SlateVisibility.HIT_TEST_INVISIBLE)
    s.set_anchors(unreal.Anchors(unreal.Vector2D(0, 0), unreal.Vector2D(.62, 1)))
    s.set_offsets(unreal.Margin(0, 0, 0, 0))

    col, s = add(unreal.VerticalBox, "Menu", root)
    s.set_anchors(unreal.Anchors(unreal.Vector2D(0, .5), unreal.Vector2D(0, .5)))
    s.set_alignment(unreal.Vector2D(0, .5))
    s.set_position(unreal.Vector2D(120, 0))
    s.set_auto_size(True)

    text(col, "TitleSmall", "DEMO - ARCHEOLOGY OF", 20, 260, "9aa3ad")
    _, s = text(col, "TitleBig", "A DEAD SERVER", 46, 60, "f2f4f6")
    s.set_padding(unreal.Margin(0, 4, 0, 56))

    click = unreal.load_asset("/Game/Sounds/Computer/S_MouseClick")

    def button(parent, name, label):
        box, s = add(unreal.SizeBox, "Box_" + name, parent)
        box.set_width_override(340)
        box.set_height_override(56)
        s.set_horizontal_alignment(unreal.HorizontalAlignment.H_ALIGN_LEFT)
        s.set_padding(unreal.Margin(-18, 0, 0, 6))      # text lines up with the title
        btn, _ = add(unreal.Button, "Button_" + name, box)
        st = btn.get_editor_property("widget_style")
        st.set_editor_property("normal", brush())
        st.set_editor_property("hovered", brush("ffffff", .08))
        st.set_editor_property("pressed", brush("ffffff", .14))
        st.set_editor_property("normal_foreground", slate("e6e9ec"))
        st.set_editor_property("hovered_foreground", slate("ff9a3c"))
        st.set_editor_property("pressed_foreground", slate("ff9a3c"))
        st.set_editor_property("normal_padding", unreal.Margin(0, 0, 0, 0))
        st.set_editor_property("pressed_padding", unreal.Margin(0, 0, 0, 0))
        snd = unreal.SlateSound()
        snd.set_editor_property("resource_object", click)
        st.set_editor_property("pressed_slate_sound", snd)
        btn.set_editor_property("widget_style", st)
        UMG.call_method("ToggleWidgetAsVariable", (wbp, btn, True))
        _, s = text(btn, "Label_" + name, label, 20, 40)
        s.set_padding(unreal.Margin(18, 0, 0, 0))
        s.set_horizontal_alignment(unreal.HorizontalAlignment.H_ALIGN_LEFT)
        s.set_vertical_alignment(unreal.VerticalAlignment.V_ALIGN_CENTER)

    for name, label in (("NewGame", "New Game"), ("Continue", "Continue"), ("Options", "Options"),
                        ("HowToPlay", "How to Play"), ("Quit", "Quit")):
        button(col, name, label)

    # How to Play: covers the menu until Back is clicked
    page, s = add(unreal.CanvasPanel, "HowToPlay", root)
    s.set_anchors(unreal.Anchors(unreal.Vector2D(0, 0), unreal.Vector2D(1, 1)))
    s.set_offsets(unreal.Margin(0, 0, 0, 0))
    page.set_editor_property("visibility", unreal.SlateVisibility.COLLAPSED)
    dim, s = add(unreal.Image, "Dim", page)
    dim.set_editor_property("brush", brush("040608", .88))
    s.set_anchors(unreal.Anchors(unreal.Vector2D(0, 0), unreal.Vector2D(1, 1)))
    s.set_offsets(unreal.Margin(0, 0, 0, 0))
    body, s = add(unreal.VerticalBox, "HowToBody", page)
    s.set_anchors(unreal.Anchors(unreal.Vector2D(0, .5), unreal.Vector2D(0, .5)))
    s.set_alignment(unreal.Vector2D(0, .5))
    s.set_position(unreal.Vector2D(120, 0))
    s.set_auto_size(True)
    _, s = text(body, "HowToTitle", "HOW TO PLAY", 46, 60, "f2f4f6")
    s.set_padding(unreal.Margin(0, 0, 0, 40))
    columns, _ = add(unreal.HorizontalBox, "HowToColumns", body)

    def column(name, title, rows, key_width, text_width):
        c, s = add(unreal.VerticalBox, name, columns)
        s.set_padding(unreal.Margin(0, 0, 90, 44))
        _, s = text(c, name + "Title", title, 16, 260, "9aa3ad")
        s.set_padding(unreal.Margin(0, 0, 0, 18))
        for k, (key, what) in enumerate(rows):
            row, s = add(unreal.HorizontalBox, f"{name}Row{k}", c)
            s.set_padding(unreal.Margin(0, 0, 0, 18))
            for n, words, width, color in (("Key", key, key_width, "ff9a3c"), ("Text", what, text_width, "e6e9ec")):
                b, _ = add(unreal.SizeBox, f"{name}{n}Box{k}", row)
                b.set_width_override(width)
                w, _ = text(b, f"{name}{n}{k}", words, 18, 20, color)
                w.set_editor_property("auto_wrap_text", True)

    column("Keys", "CONTROLS", (
        ("W A S D", "Move (arrow keys work too)"),
        ("Mouse", "Look around, or turn the item in your hand"),
        ("E", "Use things and pick up items"),
        ("R", "Put away the item in your hand"),
        ("Tab", "Open or close your inventory"),
        ("Esc", "Leave a computer or terminal")), 150, 440)
    column("Tips", "YOUR SHIFT", (
        ("1", "It's your first shift at BCL IT. Start with your email and follow the objective on screen."),
        ("2", "Search the office. Drawers and sticky notes can hold keys, cards and passwords."),
        ("3", "Emails and the internal wiki are your clues, and they teach you terminal commands."),
        ("4", "At the terminal, type a command or click one in your Command Notebook."),
        ("5", "When a server goes down, keep an eye on the clock.")), 50, 620)
    button(body, "Back", "Back")
    for w in (col, page):
        UMG.call_method("ToggleWidgetAsVariable", (wbp, w, True))
    BT.compile_blueprint(wbp)

    CLICKS = ("NewGame", "Options", "HowToPlay", "Back", "Quit")       # Continue is not wired yet
    for name in CLICKS:
        UMG.call_method("BindToEventProperty", (wbp, "OnClicked", "Button_" + name, unreal.Button.static_class()))
    G = Graph(wbp, clear=False)
    ev = {}
    for n in BT.find_nodes(G.g):
        tid = str(BT._get_node_info(n).type_id)
        if "OnClicked" in tid:
            ev[next(c for c in CLICKS if f"Button_{c})" in tid)] = n
        else:
            BT.delete_node(n)
    G.x = 350
    pc = G.node("Game|GetPlayerController", 200)
    mode = G.node("Input|SetInputModeGameOnly", 0, PlayerController=(pc, "ReturnValue"))
    cur = G.node("Class|PlayerController|SetShowMouseCursor", 0, bShowMouseCursor="false")
    BT.connect_pins(pin(pc, "ReturnValue", True), pin(cur, "self"))
    go = G.node("Game|OpenLevel(byObjectReference)", 0, Level="/Game/Maps/MainOffice.MainOffice")
    G.chain(ev["NewGame"], mode, cur, go)
    G.x = 350
    quit_ = G.node("Game|QuitGame", 500)
    G.chain(ev["Quit"], quit_)
    G.x = 350
    G.chain(ev["Options"], G.node("SettingsMenu|OpenSettingsMenu", 1600))     # C++ USettingsWidget
    for y, name, hide, reveal in ((800, "HowToPlay", "Menu", "HowToPlay"), (1200, "Back", "HowToPlay", "Menu")):
        G.x = 350
        steps = [ev[name]]
        for widget, vis in ((hide, "Collapsed"), (reveal, "SelfHitTestInvisible")):
            n = G.node("Widget|SetVisibility", y, unreal.Widget.static_class(), InVisibility=vis)
            G.set(n, "self", G.var(widget, y + 150))
            steps.append(n)
        G.chain(*steps)
    BT.compile_blueprint(wbp, True)
    eal.save_loaded_asset(wbp)
    unreal.log_warning("MK " + BT.read_graph_dsl(G.g).replace("\n", " / "))

# ------------------------------------------------ controller and game mode
if not exists("BP_MainMenuController"):
    bp = BT.create(DST, "BP_MainMenuController", unreal.PlayerController.static_class())
    G = Graph(bp)
    begin = G.node("AddEvent|EventBeginPlay")
    me = G.node("Variables|Getareferencetoself", 300)
    mk = G.node("UserInterface|CreateWidget", 0, Class=f"{DST}/WBP_MainMenu.WBP_MainMenu_C")
    BT.connect_pins(pin(me, "self", True), pin(mk, "OwningPlayer"))
    show = G.node("UserInterface|Viewport|AddtoViewport", 0)
    G.set(show, "self", (mk, "ReturnValue"))
    mode = G.node("Input|SetInputModeUIOnly", 0, PlayerController=(me, "self"))
    cur = G.node("Variables|MouseInterface|SetShowMouseCursor", 0, bShowMouseCursor="true")
    G.chain(begin, mk, show, mode, cur)
    BT.compile_blueprint(bp, True)
    eal.save_loaded_asset(bp)
    unreal.log_warning("MK " + BT.read_graph_dsl(G.g).replace("\n", " / "))

if not exists("BP_MainMenuGameMode"):
    bp = BT.create(DST, "BP_MainMenuGameMode", unreal.GameModeBase.static_class())
    cdo = BT.get_default_object(bp)
    cdo.set_editor_property("player_controller_class", eal.load_blueprint_class(f"{DST}/BP_MainMenuController"))
    cdo.set_editor_property("default_pawn_class", None)
    cdo.set_editor_property("hud_class", None)
    BT.compile_blueprint(bp, True)
    eal.save_loaded_asset(bp)

# -------------------------------------------------------- flickering light
if not exists("BP_FlickerLight"):
    bp = BT.create(DST, "BP_FlickerLight", unreal.Actor.static_class())
    sds = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
    lib = unreal.SubobjectDataBlueprintFunctionLibrary

    def sub(parent, cls, name):
        h, _ = sds.add_new_subobject(unreal.AddNewSubobjectParams(parent_handle=parent, new_class=cls, blueprint_context=bp))
        sds.rename_subobject(h, unreal.Text(name))
        return lib.get_object(lib.get_data(h))

    root = sds.k2_gather_subobject_data_for_blueprint(bp)[0]
    fix = sub(root, unreal.StaticMeshComponent, "Fixture")
    fix.set_editor_property("static_mesh", unreal.load_asset("/Game/World/Architecture/SM_Office_FluorescentLight"))
    fix.set_editor_property("relative_location", unreal.Vector(-50, 50, 0))     # centre the 1 m tile on the actor
    fix.set_editor_property("cast_shadow", False)
    tube = unreal.load_asset(f"{DST}/M_Menu_Tube")
    fix.set_material(2, tube)
    lamp = sub(root, unreal.RectLightComponent, "Lamp")
    lamp.set_editor_property("relative_location", unreal.Vector(0, 0, -6))
    lamp.set_editor_property("relative_rotation", unreal.Rotator(roll=0, pitch=-90, yaw=0))
    lamp.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
    lamp.set_editor_property("intensity_units", unreal.LightUnits.LUMENS)
    lamp.set_editor_property("source_width", 70.0)
    lamp.set_editor_property("source_height", 70.0)
    lamp.set_editor_property("attenuation_radius", 900.0)
    lamp.set_editor_property("use_temperature", True)
    lamp.set_editor_property("temperature", 7500.0)
    lamp.set_editor_property("volumetric_scattering_intensity", 1.0)
    for n in ("Lumens", "Seed", "Calm", "Low"):
        BT.add_variable(bp, n, "float")
        unreal.BlueprintEditorLibrary.set_blueprint_variable_instance_editable(bp, n, True)
    BT.compile_blueprint(bp)

    # Every tick: when the slow noise is above Calm, the fast noise drops the lamp to Low.
    G = Graph(bp)
    tick = G.node("AddEvent|EventTick")
    now = G.node("Utilities|Time|GetGameTimeinSeconds", 300)
    slow_t = G.node("Utilities|Operators|Add", 300)
    G.set(slow_t, "A", (now, "ReturnValue"))
    G.set(slow_t, "B", G.var("Seed", 450))
    fast_t = G.node("Utilities|Operators|Multiply", 600)
    G.set(fast_t, "A", (slow_t, "ReturnValue"))
    BT.set_pin_value(pin(fast_t, "B"), "8.7")
    slow_s = G.node("Utilities|Operators|Multiply", 300)
    G.set(slow_s, "A", (slow_t, "ReturnValue"))
    BT.set_pin_value(pin(slow_s, "B"), "0.43")
    slow = G.node("Math|Random|PerlinNoise1D", 300, Value=(slow_s, "ReturnValue"))
    fast = G.node("Math|Random|PerlinNoise1D", 600, Value=(fast_t, "ReturnValue"))
    c1 = G.node("Utilities|Operators|Greater(>)", 300)
    G.set(c1, "A", (slow, "ReturnValue"))
    G.set(c1, "B", G.var("Calm", 450))
    c2 = G.node("Utilities|Operators|Greater(>)", 600)
    G.set(c2, "A", (fast, "ReturnValue"))
    BT.set_pin_value(pin(c2, "B"), "0.0")
    both = G.node("Math|Boolean|ANDBoolean", 300, A=(c1, "ReturnValue"), B=(c2, "ReturnValue"))
    level = G.node("Math|Float|SelectFloat", 300, B="1.0", bPickA=(both, "ReturnValue"))
    G.set(level, "A", G.var("Low", 450))
    out = G.node("Utilities|Operators|Multiply", 300)
    G.set(out, "A", (level, "ReturnValue"))
    G.set(out, "B", G.var("Lumens", 450))
    si = G.node("Rendering|Components|Light|SetIntensity", 0)
    G.set(si, "self", G.var("Lamp", 150))
    G.set(si, "NewIntensity", (out, "ReturnValue"))
    lit = G.node("Rendering|Material|SetCustomPrimitiveDataFloat", 0, DataIndex="0")
    G.set(lit, "self", G.var("Fixture", 150))
    G.set(lit, "Value", (level, "ReturnValue"))
    G.chain(tick, si, lit)
    BT.compile_blueprint(bp, True)
    cdo = BT.get_default_object(bp)
    for k, v in (("Lumens", 3000.0), ("Seed", 0.0), ("Calm", 0.1), ("Low", 0.06)):
        cdo.set_editor_property(k, v)
    BT.compile_blueprint(bp, True)
    eal.save_loaded_asset(bp)
    unreal.log_warning("MK " + BT.read_graph_dsl(G.g).replace("\n", " / "))
unreal.log_warning("MK done")
