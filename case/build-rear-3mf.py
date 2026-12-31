"""Package the aligned OpenSCAD STL exports as one two-part 3MF object."""
from pathlib import Path
import argparse
import xml.etree.ElementTree as ET
from zipfile import ZIP_DEFLATED, ZipFile


parser = argparse.ArgumentParser()
parser.add_argument("--directory", type=Path, default=Path(__file__).resolve().parent)
ROOT = parser.parse_args().directory.resolve()
CORE = "http://schemas.microsoft.com/3dmanufacturing/core/2015/02"
REL = "http://schemas.openxmlformats.org/package/2006/relationships"
CONTENT = "http://schemas.openxmlformats.org/package/2006/content-types"
ET.register_namespace("", CORE)


def element(parent, tag, **attributes):
    return ET.SubElement(parent, f"{{{CORE}}}{tag}", attributes)


def mesh_object(resources, object_id, name, material, path):
    obj = element(resources, "object", id=str(object_id), name=name, type="model",
                  pid="3", pindex=str(material))
    mesh = element(obj, "mesh")
    vertices = element(mesh, "vertices")
    triangles = element(mesh, "triangles")
    indices = {}
    face = []
    with path.open(encoding="ascii") as source:
        for line in source:
            fields = line.split()
            if not fields or fields[0] != "vertex":
                continue
            if len(fields) != 4:
                raise ValueError(f"Invalid STL vertex in {path}")
            coords = tuple(fields[1:])
            if coords not in indices:
                indices[coords] = len(indices)
                element(vertices, "vertex", x=coords[0], y=coords[1], z=coords[2])
            face.append(indices[coords])
            if len(face) == 3:
                element(triangles, "triangle", v1=str(face[0]), v2=str(face[1]), v3=str(face[2]))
                face.clear()
    if face or not indices or len(triangles) == 0:
        raise ValueError(f"Incomplete or empty STL: {path}")


model = ET.Element(f"{{{CORE}}}model", {"unit": "millimeter"})
resources = element(model, "resources")
materials = element(resources, "basematerials", id="3")
element(materials, "base", name="Case", displaycolor="#596776FF")
element(materials, "base", name="Logo", displaycolor="#E2BD00FF")
mesh_object(resources, 1, "Rear shell", 0, ROOT / "rear.stl")
mesh_object(resources, 2, "Logo inlay", 1, ROOT / "logo.stl")
combined = element(resources, "object", id="4", name="Rear with logo", type="model")
components = element(combined, "components")
element(components, "component", objectid="1")
element(components, "component", objectid="2")
build = element(model, "build")
element(build, "item", objectid="4")

types = ET.Element(f"{{{CONTENT}}}Types")
ET.SubElement(types, f"{{{CONTENT}}}Default", Extension="rels",
              ContentType="application/vnd.openxmlformats-package.relationships+xml")
ET.SubElement(types, f"{{{CONTENT}}}Default", Extension="model",
              ContentType="application/vnd.ms-package.3dmanufacturing-3dmodel+xml")
relationships = ET.Element(f"{{{REL}}}Relationships")
ET.SubElement(relationships, f"{{{REL}}}Relationship", Id="rel0",
              Type="http://schemas.microsoft.com/3dmanufacturing/2013/01/3dmodel",
              Target="/3D/3dmodel.model")

with ZipFile(ROOT / "rear-u1.3mf", "w", ZIP_DEFLATED) as archive:
    for name, tree in (("[Content_Types].xml", types), ("_rels/.rels", relationships),
                       ("3D/3dmodel.model", model)):
        archive.writestr(name, ET.tostring(tree, encoding="utf-8", xml_declaration=True))
