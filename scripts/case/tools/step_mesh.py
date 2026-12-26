"""In-memory tessellation for mesh-based print checks."""

import cadquery as cq
import trimesh


def load_step_mesh(path: str) -> trimesh.Trimesh:
    """Mesh all STEP parts and weld the duplicated vertices at CAD face seams."""
    model = cq.importers.importStep(path)
    shape = cq.Compound.makeCompound(model.vals())
    vertices, faces = shape.tessellate(0.01, 0.1)
    mesh = trimesh.Trimesh([v.toTuple() for v in vertices], faces, process=False)
    mesh.merge_vertices(digits_vertex=4)
    mesh.update_faces(mesh.nondegenerate_faces(height=1e-6))
    mesh.remove_unreferenced_vertices()
    trimesh.repair.fix_normals(mesh)
    return mesh
