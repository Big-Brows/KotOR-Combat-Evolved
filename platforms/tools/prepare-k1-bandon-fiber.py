"""Build local Fiber Armor outfit and stance assets from the owned K1 models."""
import copy
from hashlib import sha256
from pathlib import Path
import runpy
import subprocess

from mathutils import Quaternion, Vector

TOOLS = Path(__file__).resolve().parent
wearables = runpy.run_path(str(TOOLS / "prepare-k1-wearable-rigs.py"))
ROOT = wearables["ROOT"]
OUT = ROOT / "platforms/out/armor-rigs/bandon-fiber"
rig = wearables["load"]("bandon_fiber_rig", TOOLS / "prepare-k1-native-npc-rigs.py")
owned = runpy.run_path(str(ROOT / "platforms/out/k1-engage-prototype/dark-jedi/inspect-owned.py"))
nodes, worlds = rig.nodes, rig.worlds


def extract(name, destination):
    for ext, kind in ((".mdl", 2002), (".mdx", 3008)):
        (destination / (name + ext)).write_bytes(owned["resource"](name, kind))
    return rig.MdlReader(str(destination / (name + ".mdl"))).load()


def mesh_subset(mesh, indices):
    part = copy.copy(mesh)
    part.children = []
    vertices = sorted({vertex for i in indices for vertex in mesh.facelist.vertices[i]})
    remap = {vertex: index for index, vertex in enumerate(vertices)}
    for attr in ("verts", "normals", "uv1", "uv2", "tangents", "bitangents",
                 "tangentspacenormals", "weights", "constraints"):
        values = getattr(mesh, attr)
        setattr(part, attr, [copy.deepcopy(values[i]) for i in vertices] if values else [])
    part.facelist = copy.copy(mesh.facelist)
    for attr in ("vertices", "uv", "materials", "normals"):
        values = getattr(mesh.facelist, attr)
        selected = [copy.deepcopy(values[i]) for i in indices] if values else []
        if attr in ("vertices", "uv"):
            selected = [[remap[vertex] for vertex in face] for face in selected]
        setattr(part.facelist, attr, selected)
    return part


def is_hand_face(mesh, face, hand_bones):
    return sum(weight for vertex in face for bone, weight in mesh.weights[vertex]
               if bone.lower() in hand_bones) >= 1.5


def attach_native_animations(model, donor, source_dir):
    # Bake the animation chain by joint name. The hybrid's node indices differ
    # from the native supermodel after adding the new hand meshes.
    clips = {}
    source = donor
    while source:
        joints = {node.name.lower(): node for node in nodes(source.root_node)}
        for clip in source.animations:
            clips.setdefault(clip.name.lower(), (clip, joints))
        inherited = source.supermodel.lower()
        source = extract(inherited, source_dir) if inherited and inherited != "null" else None
    for clip, joints in clips.values():
        tracks = {track.name.lower(): track for track in nodes(clip.root_node)}
        animation = rig.Animation(clip.name)
        animation.length, animation.transtime = clip.length, clip.transtime
        animation.animroot = model.root_node.name
        animation.events = copy.deepcopy(clip.events)

        def transfer(node, parent=None):
            result = rig.AnimationNode(node.name)
            result.node_number, result.parent = node.node_number, parent
            key = node.name.lower()
            if parent is None:
                key = clip.root_node.name.lower()
            original = joints.get(key)
            track = tracks.get(key)
            if original and track:
                result.keyframes = copy.deepcopy(track.keyframes)
                adjustment = Quaternion(node.orientation) @ Quaternion(original.orientation).inverted()
                for frame in result.keyframes.get("orientation", []):
                    rotation = (adjustment @ Quaternion((frame[4], *frame[1:4]))).normalized()
                    frame[1:5] = [rotation.x, rotation.y, rotation.z, rotation.w]
            result.children = [transfer(child, result) for child in node.children]
            result.animated = bool(result.keyframes) or any(child.animated for child in result.children)
            return result

        animation.root_node = transfer(model.root_node)
        model.animations.append(animation)
    assert {"pause1", "walk", "run", "b5a1", "b7a1"} <= set(clips)


def assemble(bandon, donor, animation_donor, name, path):
    model = copy.deepcopy(bandon)
    model.name = name
    model.animations = []
    model.supermodel = "NULL"
    body_nodes = {n.name.lower(): n for n in nodes(model.root_node)}
    body_frames = worlds(model)
    donor_nodes = {n.name.lower(): n for n in nodes(donor.root_node)}
    donor_frames = worlds(donor)
    for part in body_nodes.values():
        if getattr(part, "bitmap", "").lower() == "n_sithappren02_h":
            part.render = 0
            part.shadow = 0
    for side in ("l", "r"):
        glove = body_nodes["arm" + side]
        source = donor_nodes.get(side + "arm") or donor_nodes["arm" + side]
        body_hand = body_nodes[side + "hand_g"]
        donor_hand = donor_nodes[side + "hand_g"]
        hand_bones = {n.name.lower() for n in nodes(body_hand)}
        finger_bones = {bone for bone in hand_bones if "fngr" in bone or "thumb" in bone}
        sleeve_faces = [i for i, face in enumerate(glove.facelist.vertices)
                        if not is_hand_face(glove, face, hand_bones)
                        and not any(bone.lower() in finger_bones and weight > 0
                                    for vertex in face for bone, weight in glove.weights[vertex])]
        hand_faces = [i for i, face in enumerate(source.facelist.vertices)
                      if is_hand_face(source, face, hand_bones)]
        assert sleeve_faces and len(sleeve_faces) < len(glove.facelist.vertices) and hand_faces
        sleeve = mesh_subset(glove, sleeve_faces)
        hand = mesh_subset(source, hand_faces)
        hand.name = "FiberHand" + side.upper()
        hand.bitmap = source.bitmap[:-2] + "02"
        hand.parent = model.root_node
        hand.position, hand.orientation = list(glove.position), list(glove.orientation)
        pose = (body_frames[glove.name].inverted() @ body_frames[body_hand.name]
                @ donor_frames[donor_hand.name].inverted() @ donor_frames[source.name])
        offset = Vector((0, .010, .02))
        inward = body_frames[body_hand.name].translation.x - body_frames[body_nodes["pelvis_g"].name].translation.x
        offset.x = -.02 if inward > 0 else .02
        mesh_offset = body_frames[glove.name].inverted().to_3x3() @ offset
        hand.verts = [list(pose @ Vector(vertex) + mesh_offset) for vertex in hand.verts]
        joint_offset = body_frames[body_hand.parent.name].inverted().to_3x3() @ offset
        body_hand.position = list(Vector(body_hand.position) + joint_offset)
        rotation = pose.to_quaternion()
        hand.normals = [list(rotation @ Vector(normal)) for normal in hand.normals]
        hand.facelist.normals = [list(rotation @ Vector(normal)) for normal in hand.facelist.normals]
        hand.weights = [[[body_nodes[bone.lower()].name, weight] for bone, weight in weights if weight > 0]
                        for weights in hand.weights]
        model.root_node.children.remove(glove)
        model.root_node.children.extend((sleeve, hand))
    rig.partition(model)
    frames = worlds(model)
    for index, part in enumerate(nodes(model.root_node)):
        part.node_number = part.export_order = index
        part.from_root = frames[part.name].copy()
        if getattr(part, "facelist", None):
            part.facelist.normals = [list((Vector(part.verts[b])-Vector(part.verts[a])).cross(
                Vector(part.verts[c])-Vector(part.verts[a])).normalized())
                for a, b, c in part.facelist.vertices]
    attach_native_animations(model, animation_donor, path.parent)
    rig.MdlWriter(str(path), model, False, False, False).save()
    rebuilt = rig.MdlReader(str(path)).load()
    assert rig.maximum_skin_bind_error(rebuilt) < .00002
    assert len(rebuilt.animations) == len(model.animations)
    print("FIBER_ARMOR_BODY_PASS", name, len(rebuilt.animations), flush=True)


if __name__ == "__main__":
    subprocess.run(["git", "-C", str(ROOT), "check-ignore", "--quiet", str(OUT / "assets")], check=True)
    source = OUT / "native"
    source.mkdir(parents=True, exist_ok=True)
    bandon = extract("n_darthband", source)
    models = {"k1fiber_m": ("pmbim", "pmbam"), "k1fiber_f": ("pfbim", "pfbam")}
    for name, (donor, animation_donor) in models.items():
        assemble(bandon, extract(donor, source), extract(animation_donor, source),
                 name, source / (name + ".mdl"))
    source_hashes = {name + ext: sha256((source / (name + ext)).read_bytes()).hexdigest()
                     for name in models for ext in (".mdl", ".mdx")}
    rig.OUT = OUT
    rig.main({"bodies": sorted(models), "source_dir": str(source), "donors": wearables["STYLES"],
              "prefix": "k1b", "identity": "bandon-fiber/", "table": "k1fiberrigs",
              "source_hashes": source_hashes})

