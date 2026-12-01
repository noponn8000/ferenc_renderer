#include "mesh.h"

#include <utils/array.h>

void FM_FreeMesh(Mesh mesh) {
    arr_free(mesh.tris);
    arr_free(mesh.tri_normals);
    arr_free(mesh.tri_uvs);

    if (mesh.texture != NULL) {
        free(mesh.texture);
    }
}
