/*
 * Copyright (C) 2015, Nils Moehrle
 * TU Darmstadt - Graphics, Capture and Massively Parallel Computing
 * All rights reserved.
 *
 * This software may be modified and distributed under the terms
 * of the BSD 3-Clause license. See the LICENSE.txt file for details.
 */

#include <iomanip>
#include <fstream>
#include <cstring>
#include <cerrno>
#include <algorithm>
#include <limits>
#include <utility>
#include <vector>

#include <mve/mesh.h>
#include <util/exception.h>
#include <util/file_system.h>

#include "obj_model.h"

#define OBJ_INDEX_OFFSET 1

void
ObjModel::save(ObjModel const & model, std::string const & prefix) {
    model.save_to_files(prefix);
}

void
ObjModel::save_to_files(std::string const & prefix) const {
    material_lib.save_to_files(prefix);

    std::string name = util::fs::basename(prefix);
    std::ofstream out((prefix + ".obj").c_str());
    if (!out.good())
        throw util::FileException(prefix + ".obj", std::strerror(errno));

    out << "mtllib " << name << ".mtl" << '\n';

    out << std::fixed << std::setprecision(6);
    for (std::size_t i = 0; i < vertices.size(); ++i) {
        out << "v " << vertices[i][0] << " "
            << vertices[i][1] << " "
            << vertices[i][2] << '\n';
    }

    for (std::size_t i = 0; i < texcoords.size(); ++i) {
        out << "vt " << texcoords[i][0] << " "
            << 1.0f - texcoords[i][1] << '\n';
    }

    for (std::size_t i = 0; i < normals.size(); ++i) {
        out << "vn " << normals[i][0] << " "
            << normals[i][1] << " "
            << normals[i][2] << '\n';
    }

    // Emit faces in original input-mesh order rather than grouped by atlas
    // (material). The chalkbag pipeline relies on face indices being stable
    // across the texturing round-trip; the previous atlas-grouped emission
    // reordered faces and broke per-face index lookups downstream. We still
    // emit one `usemtl` directive whenever the material changes between
    // consecutive faces, so each face references the correct atlas texture.
    //
    // Build a flat index of (group_idx, face_in_group_idx), sorted by the
    // original input-mesh face id stamped into each Face during
    // build_model().
    std::vector<std::pair<std::size_t, std::size_t>> face_refs;
    std::size_t total_faces = 0;
    for (std::size_t i = 0; i < groups.size(); ++i) {
        total_faces += groups[i].faces.size();
    }
    face_refs.reserve(total_faces);
    for (std::size_t i = 0; i < groups.size(); ++i) {
        for (std::size_t j = 0; j < groups[i].faces.size(); ++j) {
            face_refs.emplace_back(i, j);
        }
    }
    std::sort(face_refs.begin(), face_refs.end(),
        [&](std::pair<std::size_t, std::size_t> const & a,
            std::pair<std::size_t, std::size_t> const & b) {
            return groups[a.first].faces[a.second].original_face_id
                 < groups[b.first].faces[b.second].original_face_id;
        });

    std::size_t last_group_idx = std::numeric_limits<std::size_t>::max();
    for (auto const & ref : face_refs) {
        std::size_t const gi = ref.first;
        std::size_t const fi = ref.second;
        if (gi != last_group_idx) {
            out << "usemtl " << groups[gi].material_name << '\n';
            last_group_idx = gi;
        }
        Face const & face = groups[gi].faces[fi];
        out << "f";
        for (std::size_t k = 0; k < 3; ++k) {
            out << " " << face.vertex_ids[k]  + OBJ_INDEX_OFFSET
                << "/" << face.texcoord_ids[k]  + OBJ_INDEX_OFFSET
                << "/" << face.normal_ids[k]  + OBJ_INDEX_OFFSET;
        }
        out << '\n';
    }
    out.close();
}
