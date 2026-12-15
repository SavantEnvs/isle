// Fuzzes the shape readers in LEGO1/lego/sources/shape: LegoMesh::Read (colour, texture and
// material names), then LegoSphere, LegoBox and LegoVertex::Read on the bytes that follow, the
// order in which a part's LOD data carries them. Input is read through isle's LegoFile.
#include "legofile_input.h"
#include "shape/legobox.h"
#include "shape/legomesh.h"
#include "shape/legosphere.h"
#include "shape/legovertex.h"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
	LegoFile file;
	if (!IsleOpenInput(file, data, size)) {
		return 0;
	}
	LegoMesh mesh;
	if (mesh.Read(&file) != SUCCESS) {
		return 0;
	}
	LegoSphere sphere;
	if (sphere.Read(&file) != SUCCESS) {
		return 0;
	}
	LegoBox box;
	if (box.Read(&file) != SUCCESS) {
		return 0;
	}
	LegoVertex vertex;
	vertex.Read(&file);
	return 0;
}
