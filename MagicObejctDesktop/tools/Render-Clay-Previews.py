"""Render the Clay gallery thumbnails in Blender. Pass the source header and output folder after --."""
import bpy
import math
import re
import sys
from pathlib import Path
from mathutils import Vector

header, output = (Path(p) for p in sys.argv[sys.argv.index("--")+1:])
output.mkdir(parents=True, exist_ok=True)
styles = re.findall(r'ClayPreset\{L"[^"]+",0x([a-f0-9]+),([.\d]+),([.\d]+)(,true)?\}', header.read_text(encoding="utf-8"))
assert len(styles) == 18
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.render.engine = "CYCLES"
scene.cycles.samples = 24
scene.cycles.use_denoising = True
scene.cycles.adaptive_threshold = .045
scene.cycles.max_bounces = 5
scene.render.threads_mode = "FIXED"
scene.render.threads = 6
scene.render.resolution_x = scene.render.resolution_y = 192
scene.render.resolution_percentage = 100
scene.render.image_settings.file_format = "PNG"
scene.render.image_settings.color_mode = "RGB"
scene.view_settings.view_transform = "AgX"
scene.view_settings.exposure = .48

def aim(obj, at):
    obj.rotation_euler = (Vector(at) - obj.location).to_track_quat("-Z", "Y").to_euler()

def material(name):
    mat = bpy.data.materials.new(name)
    mat.use_nodes = True
    return mat, mat.node_tree.nodes.get("Principled BSDF")

def tint(channel):
    return channel/12.92 if channel <= .04045 else ((channel+.055)/1.055)**2.4

world = bpy.data.worlds.new("Studio ambient")
scene.world = world
world.use_nodes = True
ambient = world.node_tree.nodes.get("Background")
ambient.inputs["Color"].default_value = (.24, .29, .38, 1)
ambient.inputs["Strength"].default_value = .26
bpy.ops.mesh.primitive_plane_add(size=200)
floor_mat, floor = material("Charcoal studio")
floor.inputs["Base Color"].default_value = (.043, .058, .081, 1)
floor.inputs["Roughness"].default_value = .34
bpy.context.object.data.materials.append(floor_mat)

bpy.ops.mesh.primitive_uv_sphere_add(segments=96, ring_count=64, radius=1, location=(0,0,1.025))
sphere=bpy.context.object
for polygon in sphere.data.polygons:
    polygon.use_smooth = True
surface, shader = material("Clay preset")
sphere.data.materials.append(surface)

bpy.ops.object.camera_add(location=(0,-7.5,2.78))
camera = bpy.context.object
camera.data.type = "ORTHO"
camera.data.ortho_scale = 2.56
aim(camera, (0,0,1.04))
scene.camera = camera

def softbox(name, location, size, power, color):
    light = bpy.data.lights.new(name, "AREA")
    light.shape = "RECTANGLE"
    light.size,light.size_y=size
    light.energy=power
    light.color=color
    obj=bpy.data.objects.new(name, light)
    scene.collection.objects.link(obj)
    obj.location=location
    aim(obj,(0,0,1))

softbox("Key",(-3.6,-3.7,5.4),(3.9,2.6),625,(1,.90,.79))
softbox("Right strip",(3.2,-1.8,2.8),(1.05,3.4),300,(.76,.88,1))
softbox("Rim",(1.1,3.9,4.4),(4.2,1.7),790,(.70,.84,1))
softbox("Front bounce",(-.7,-5.2,1.1),(3.5,2.7),82,(.90,.96,1))

for index,(hex_color,gloss,metal,iridescent) in enumerate(styles):
    base=tuple(tint(int(hex_color[i:i+2],16)/255) for i in (0,2,4))
    gloss,metal=float(gloss),float(metal)
    shader.inputs["Base Color"].default_value=(*base,1)
    shader.inputs["Roughness"].default_value=max(.095,.67-.57*gloss)
    shader.inputs["Metallic"].default_value=metal
    shader.inputs["Coat Weight"].default_value=.14+.26*gloss
    shader.inputs["Coat Roughness"].default_value=max(.085,.58-.52*gloss)
    if iridescent:
        nodes=surface.node_tree.nodes
        facing=nodes.new("ShaderNodeLayerWeight")
        ramp=nodes.new("ShaderNodeValToRGB")
        ramp.color_ramp.elements[0].position=.01
        ramp.color_ramp.elements[0].color=(.10,.52,.49,1)
        ramp.color_ramp.elements[1].position=1
        ramp.color_ramp.elements[1].color=(.53,.09,.47,1)
        for t,color in [(.26,(.14,.42,.80,1)),(.49,(.57,.24,.78,1)),(.72,(.69,.46,.18,1))]:
            ramp.color_ramp.elements.new(t).color=color
        surface.node_tree.links.new(facing.outputs["Facing"],ramp.inputs["Fac"])
        surface.node_tree.links.new(ramp.outputs["Color"],shader.inputs["Base Color"])
        thin=shader.inputs.get("Thin Film Thickness")
        if thin is not None:
            thin.default_value=420
    scene.render.filepath=str(output/f"clay-{index:02}.png")
    bpy.ops.render.render(write_still=True)
