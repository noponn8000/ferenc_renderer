#include "mesh.h"

#include <utils/pbm_reader.h>
#include <utils/array.h>

static void FM_FreeMesh(Mesh mesh) {
    arr_free(mesh.tris);
    arr_free(mesh.tri_normals);
    arr_free(mesh.tri_uvs);
}

