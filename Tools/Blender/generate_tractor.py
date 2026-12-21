# Génère un tracteur générique « maquette » aux dimensions d'un tracteur de ~150 ch,
# avec un squelette Chaos (Root + 4 os de roue), et l'exporte en FBX pour Unreal.
#
# Lancement (sans interface) :
#   blender -b --factory-startup --python generate_tractor.py -- <dossier de sortie>
#
# Repère : X = avant, Y = gauche, Z = haut ; unités en mètres (Blender) -> centimètres dans Unreal.

import math
import os
import sys

import bpy

# ---------------------------------------------------------------------------
# Dimensions (mètres) — modifier ici puis relancer le script
# ---------------------------------------------------------------------------
WHEELBASE = 2.80            # empattement
REAR_AXLE_X = -1.20         # essieu arrière ; l'avant est à REAR_AXLE_X + WHEELBASE
TRACK = 1.95                # voie (entre centres de roues), avant et arrière
REAR_WHEEL_RADIUS = 0.95    # roues arrière de 1,90 m
REAR_WHEEL_WIDTH = 0.60
FRONT_WHEEL_RADIUS = 0.65   # roues avant de 1,30 m
FRONT_WHEEL_WIDTH = 0.48

FRONT_AXLE_X = REAR_AXLE_X + WHEELBASE

# Pièces de carrosserie : (nom, centre x, y, z, taille x, y, z)
BODY_PARTS = [
    ("Chassis",      0.45,  0.0, 0.70,   3.60, 0.80, 0.30),
    ("Capot",        1.30,  0.0, 1.15,   2.10, 0.90, 0.80),
    ("Masse_avant",  2.55,  0.0, 0.95,   0.30, 0.90, 0.60),
    ("Cabine",      -0.90,  0.0, 2.15,   1.40, 1.50, 1.60),
    ("Plancher",    -0.90,  0.0, 1.30,   1.60, 1.50, 0.15),
    ("Aile_G",      -1.20,  0.95, 2.00,  1.70, 0.65, 0.10),
    ("Aile_D",      -1.20, -0.95, 2.00,  1.70, 0.65, 0.10),
    ("Attelage",    -1.95,  0.0, 0.70,   0.30, 0.60, 0.40),
]

# Roues : (nom de l'os, x, y, rayon, largeur)
WHEELS = [
    ("Wheel_FL", FRONT_AXLE_X,  TRACK / 2, FRONT_WHEEL_RADIUS, FRONT_WHEEL_WIDTH),
    ("Wheel_FR", FRONT_AXLE_X, -TRACK / 2, FRONT_WHEEL_RADIUS, FRONT_WHEEL_WIDTH),
    ("Wheel_RL", REAR_AXLE_X,   TRACK / 2, REAR_WHEEL_RADIUS,  REAR_WHEEL_WIDTH),
    ("Wheel_RR", REAR_AXLE_X,  -TRACK / 2, REAR_WHEEL_RADIUS,  REAR_WHEEL_WIDTH),
]


def make_material(name, rgba):
    mat = bpy.data.materials.new(name)
    mat.diffuse_color = rgba
    return mat


def assign(obj, material, group_name):
    """Matériau unique + tous les sommets dans un groupe (= os qui pilote la pièce)."""
    obj.data.materials.append(material)
    group = obj.vertex_groups.new(name=group_name)
    group.add(range(len(obj.data.vertices)), 1.0, 'REPLACE')


def main():
    out_dir = sys.argv[sys.argv.index("--") + 1] if "--" in sys.argv else os.getcwd()
    os.makedirs(out_dir, exist_ok=True)

    # Scène vide
    bpy.ops.wm.read_factory_settings(use_empty=True)

    body_mat = make_material("M_Tracteur_Carrosserie", (0.15, 0.35, 0.15, 1.0))
    tyre_mat = make_material("M_Tracteur_Pneu", (0.03, 0.03, 0.03, 1.0))

    parts = []

    for name, x, y, z, sx, sy, sz in BODY_PARTS:
        bpy.ops.mesh.primitive_cube_add(size=1.0, location=(x, y, z))
        obj = bpy.context.active_object
        obj.name = name
        obj.scale = (sx, sy, sz)
        assign(obj, body_mat, "Root")
        parts.append(obj)

    for bone, x, y, radius, width in WHEELS:
        # Cylindre couché : axe le long de Y (axe de rotation de la roue)
        bpy.ops.mesh.primitive_cylinder_add(vertices=32, radius=radius, depth=width,
                                            location=(x, y, radius), rotation=(math.pi / 2, 0, 0))
        obj = bpy.context.active_object
        obj.name = "Roue_" + bone
        assign(obj, tyre_mat, bone)
        parts.append(obj)

    # Échelles et rotations appliquées aux sommets, puis une seule mesh
    bpy.ops.object.select_all(action='DESELECT')
    for obj in parts:
        obj.select_set(True)
    bpy.context.view_layer.objects.active = parts[0]
    bpy.ops.object.transform_apply(location=False, rotation=True, scale=True)
    bpy.ops.object.join()
    mesh = bpy.context.active_object
    mesh.name = "SK_TracteurGenerique"

    # Squelette : Root à l'origine (au sol, entre les essieux), un os par roue au centre de la roue.
    # Les os pointent vers +Y : l'export FBX (axe principal Y) leur donne alors une rotation nulle dans Unreal,
    # si bien que le repère de chaque os = repère du tracteur (formes physiques et roues réglées sans surprise).
    bpy.ops.object.armature_add(location=(0, 0, 0))
    armature = bpy.context.active_object
    armature.name = "Armature"
    bpy.ops.object.mode_set(mode='EDIT')
    bones = armature.data.edit_bones
    root = bones[0]
    root.name = "Root"
    root.head = (0, 0, 0)
    root.tail = (0, 0.5, 0)
    root.roll = 0.0
    for bone_name, x, y, radius, _width in WHEELS:
        bone = bones.new(bone_name)
        bone.head = (x, y, radius)
        bone.tail = (x, y + 0.3, radius)
        bone.roll = 0.0
        bone.parent = root
    bpy.ops.object.mode_set(mode='OBJECT')

    # La mesh suit le squelette via les groupes de sommets déjà nommés comme les os
    mesh.parent = armature
    modifier = mesh.modifiers.new("Armature", 'ARMATURE')
    modifier.object = armature

    # Sauvegarde de la source et export FBX pour Unreal
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(out_dir, "TracteurGenerique.blend"))

    bpy.ops.object.select_all(action='DESELECT')
    armature.select_set(True)
    mesh.select_set(True)
    fbx_path = os.path.join(out_dir, "SK_TracteurGenerique.fbx")
    bpy.ops.export_scene.fbx(
        filepath=fbx_path,
        use_selection=True,
        object_types={'ARMATURE', 'MESH'},
        add_leaf_bones=False,
        bake_anim=False,
        axis_forward='X',
        axis_up='Z',
        mesh_smooth_type='FACE',
    )

    # Contrôle : dimensions et os, pour vérification sans ouvrir Blender
    dims = mesh.dimensions
    print(f"TRACTEUR_OK dimensions L={dims.x:.2f} m l={dims.y:.2f} m h={dims.z:.2f} m")
    print("TRACTEUR_OS " + ", ".join(b.name for b in armature.data.bones))
    print("TRACTEUR_FBX " + fbx_path)


main()
