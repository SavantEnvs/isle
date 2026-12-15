// Known-answer self-test for the isle data-file readers the fuzz targets exercise.
// isle ships no unit tests, so this is the functional oracle mayhem/test.sh runs: each case
// encodes a small file in the on-disk (little-endian, 32-bit) format, parses it with the upstream
// reader and asserts the decoded values; the texture and modeldb cases also round-trip through the
// upstream writers. Prints one "PASS <name>" / "FAIL <name>: why" line per case.
//
//   isle_selftest              run all cases
//   isle_selftest --emit DIR   also write each encoded file to DIR (used to make the seed corpora)
#include "anim/legoanim.h"
#include "flic.h"
#include "misc/legoimage.h"
#include "misc/legostorage.h"
#include "misc/legotexture.h"
#include "modeldb/modeldb.h"
#include "mxdsaction.h"
#include "mxdsfile.h"
#include "mxdsmultiaction.h"
#include "mxdsobject.h"
#include "shape/legobox.h"
#include "shape/legomesh.h"
#include "shape/legosphere.h"
#include "shape/legovertex.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <unistd.h>
#include <vector>

static int g_failed = 0, g_passed = 0;
static const char* g_emit = NULL;
static std::string g_tmp;
static std::vector<std::string> g_created;

struct Bytes {
	std::vector<uint8_t> b;
	Bytes& u8(uint8_t v)
	{
		b.push_back(v);
		return *this;
	}
	Bytes& u16(uint16_t v)
	{
		u8(v & 0xff);
		return u8(v >> 8);
	}
	Bytes& u32(uint32_t v)
	{
		u16(v & 0xffff);
		return u16(v >> 16);
	}
	Bytes& f32(float v)
	{
		uint32_t u;
		memcpy(&u, &v, 4);
		return u32(u);
	}
	Bytes& str(const char* s, size_t n)
	{
		b.insert(b.end(), s, s + n);
		return *this;
	}
};

static void Report(const char* name, bool ok, const char* why)
{
	if (ok) {
		printf("PASS %s\n", name);
		g_passed++;
	}
	else {
		printf("FAIL %s: %s\n", name, why);
		g_failed++;
	}
}

#define CHECK(name, cond)                                                                                         \
	do {                                                                                                         \
		if (!(cond)) {                                                                                           \
			Report(name, false, #cond);                                                                          \
			return;                                                                                              \
		}                                                                                                        \
	} while (0)

static std::string TmpPath(const char* name)
{
	std::string path = g_tmp + "/" + name;
	g_created.push_back(path);
	return path;
}

static std::string WriteTmp(const char* name, const Bytes& data, uint8_t selector, bool withSelector)
{
	std::string path = TmpPath(name);
	FILE* f = fopen(path.c_str(), "wb");
	fwrite(data.b.data(), 1, data.b.size(), f);
	fclose(f);
	if (g_emit) {
		std::string seed = std::string(g_emit) + "/" + name;
		FILE* s = fopen(seed.c_str(), "wb");
		if (withSelector) {
			fputc(selector, s);
		}
		fwrite(data.b.data(), 1, data.b.size(), s);
		fclose(s);
	}
	return path;
}

static Bytes ModelDbBytes()
{
	Bytes d;
	d.u32(1);                // numWorlds
	d.u32(4).str("ACT1", 4); // world name (not NUL-terminated on disk)
	d.u32(2);                // numParts
	d.u32(7).str("bike01\0", 7).u32(100).u32(200);
	d.u32(6).str("Wheel\0", 6).u32(300).u32(400);
	d.u32(1); // numModels
	d.u32(7).str("pizza1\0", 7).u32(0x1234).u32(0x5678);
	d.u32(14).str("LegoPresenter\0", 14);
	for (int i = 0; i < 9; i++) {
		d.f32(0.5f * (i + 1));
	}
	d.u8(1);
	return d;
}

static void TestModelDb()
{
	const char* n = "modeldb_read";
	std::string path = WriteTmp("world.wdb", ModelDbBytes(), 0, false);
	FILE* f = fopen(path.c_str(), "rb");
	ModelDbWorld* worlds = NULL;
	MxS32 num = 0;
	CHECK(n, ReadModelDbWorlds(f, worlds, num) == SUCCESS);
	fclose(f);
	CHECK(n, num == 1 && memcmp(worlds[0].m_worldName, "ACT1", 4) == 0);
	CHECK(n, worlds[0].m_partlist->GetNumElements() == 2);
	ModelDbPartListCursor cursor(worlds[0].m_partlist);
	ModelDbPart* part;
	CHECK(n, cursor.Next(part) && strcmp(part->m_roiName.GetData(), "bike01") == 0);
	CHECK(n, part->m_partDataLength == 100 && part->m_partDataOffset == 200);
	CHECK(n, cursor.Next(part) && strcmp(part->m_roiName.GetData(), "Wheel") == 0 && part->m_partDataOffset == 400);
	ModelDbModel& m = worlds[0].m_modarr[0];
	CHECK(n, worlds[0].m_numModels == 1 && strcmp(m.m_modelName, "pizza1") == 0);
	CHECK(n, m.m_modelDataLength == 0x1234 && m.m_modelDataOffset == 0x5678);
	CHECK(n, strcmp(m.m_presenterName, "LegoPresenter") == 0);
	CHECK(n, m.m_location[0] == 0.5f && m.m_direction[1] == 2.5f && m.m_up[2] == 4.5f && m.m_visible == 1);

	// Round trip: the upstream writers must reproduce the same records.
	std::string out = TmpPath("rt.bin");
	FILE* w = fopen(out.c_str(), "wb");
	CHECK(n, part->Write(w) == SUCCESS && m.Write(w) == SUCCESS);
	fclose(w);
	w = fopen(out.c_str(), "rb");
	ModelDbPart p2;
	ModelDbModel m2;
	CHECK(n, p2.Read(w) == SUCCESS && m2.Read(w) == SUCCESS);
	fclose(w);
	CHECK(n, strcmp(p2.m_roiName.GetData(), "Wheel") == 0 && p2.m_partDataLength == 300);
	CHECK(n, strcmp(m2.m_presenterName, "LegoPresenter") == 0 && m2.m_up[0] == 3.5f);
	m2.Free();
	FreeModelDbWorlds(worlds, num);
	CHECK(n, worlds == NULL);
	Report(n, true, "");
}

static void TestModelDbTruncated()
{
	const char* n = "modeldb_truncated";
	Bytes d = ModelDbBytes();
	d.b.resize(d.b.size() - 10);
	std::string path = WriteTmp("world_trunc.wdb", d, 0, false);
	FILE* f = fopen(path.c_str(), "rb");
	ModelDbWorld* worlds = NULL;
	MxS32 num = 0;
	CHECK(n, ReadModelDbWorlds(f, worlds, num) == FAILURE);
	CHECK(n, worlds == NULL && num == 0);
	fclose(f);
	Report(n, true, "");
}

// Root + one child node tree, as LegoTree::Read expects it.
static Bytes AnimTreeBytes()
{
	Bytes d;
	d.u32(4).str("ROOT", 4);
	d.u16(1).u32(0 | (1u << 24)).f32(1.0f).f32(2.0f).f32(3.0f); // translation key
	d.u16(1).u32(500).f32(1.0f).f32(0.0f).f32(0.0f).f32(0.0f);  // rotation key
	d.u16(0);                                                     // scale keys
	d.u16(1).u32(250).u8(1);                                      // morph key
	d.u32(1);                                                     // children
	d.u32(5).str("Child", 5);
	d.u16(0).u16(0).u16(1).u32(10).f32(2.0f).f32(2.0f).f32(2.0f).u16(0);
	d.u32(0);
	return d;
}

static void TestAnim()
{
	const char* n = "anim_read";
	Bytes d;
	d.u32(2); // actors
	d.u32(6).str("pepper", 6).u32(2);
	d.u32(4).str("mama", 4).u32(3);
	d.u32(1000); // duration
	Bytes tree = AnimTreeBytes();
	d.b.insert(d.b.end(), tree.b.begin(), tree.b.end());
	std::string path = WriteTmp("anim.ani", d, 0, true);
	LegoFile file;
	CHECK(n, file.Open(path.c_str(), LegoFile::c_read) == SUCCESS);
	LegoAnim anim;
	CHECK(n, anim.Read(&file, 0) == SUCCESS);
	CHECK(n, anim.GetNumActors() == 2 && anim.GetDuration() == 1000);
	CHECK(n, strcmp(anim.GetActorName(0), "pepper") == 0 && anim.GetActorType(0) == 2);
	CHECK(n, strcmp(anim.GetActorName(1), "mama") == 0 && anim.GetActorType(1) == 3);
	LegoTreeNode* root = anim.GetRoot();
	LegoAnimNodeData* data = (LegoAnimNodeData*) root->GetData();
	CHECK(n, strcasecmp(data->GetName(), "root") == 0);
	CHECK(n, data->GetNumTranslationKeys() == 1 && data->GetNumRotationKeys() == 1);
	CHECK(n, root->GetNumChildren() == 1);
	LegoAnimNodeData* child = (LegoAnimNodeData*) root->GetChild(0)->GetData();
	CHECK(n, strcasecmp(child->GetName(), "child") == 0);
	CHECK(n, child->GetNumTranslationKeys() == 0 && child->GetNumRotationKeys() == 0);
	Report(n, true, "");
}

static void TestAnimScene()
{
	const char* n = "anim_read_scene";
	Bytes d;
	d.u32(0).u32(40);                     // no actors, duration 40
	d.u16(1).u32(5).f32(1).f32(1).f32(1); // camera translation keys
	d.u16(1).u32(6).f32(0).f32(0).f32(1); // target keys
	d.u16(0);                             // rotation keys
	Bytes tree = AnimTreeBytes();
	d.b.insert(d.b.end(), tree.b.begin(), tree.b.end());
	std::string path = WriteTmp("anim_scene.ani", d, 1, true);
	LegoFile file;
	CHECK(n, file.Open(path.c_str(), LegoFile::c_read) == SUCCESS);
	LegoAnim anim;
	CHECK(n, anim.Read(&file, 1) == SUCCESS);
	CHECK(n, anim.GetNumActors() == 0 && anim.GetDuration() == 40 && anim.GetCamAnim() != NULL);
	CHECK(n, anim.GetRoot()->GetNumChildren() == 1);
	Report(n, true, "");
}

static void TestTexture(bool square)
{
	const char* n = square ? "texture_square" : "texture_read";
	Bytes d;
	d.u32(4).u32(2).u32(2); // 4x2, 2 palette entries
	d.u8(255).u8(0).u8(0).u8(0).u8(0).u8(255);
	for (int i = 0; i < 8; i++) {
		d.u8(i & 1);
	}
	std::string path = WriteTmp(square ? "texture_sq.tex" : "texture.tex", d, square, true);
	LegoFile file;
	CHECK(n, file.Open(path.c_str(), LegoFile::c_read) == SUCCESS);
	LegoTexture tex;
	CHECK(n, tex.Read(&file, square) == SUCCESS);
	LegoImage* img = tex.GetImage();
	CHECK(n, img->GetCount() == 2);
	CHECK(n, img->GetPaletteEntry(0).GetRed() == 255 && img->GetPaletteEntry(1).GetBlue() == 255);
	if (square) {
		CHECK(n, img->GetWidth() == 4 && img->GetHeight() == 4);
		CHECK(n, img->GetBits()[0] == 0 && img->GetBits()[1] == 1 && img->GetBits()[4] == 0 && img->GetBits()[5] == 1);
	}
	else {
		CHECK(n, img->GetWidth() == 4 && img->GetHeight() == 2 && img->GetBits()[3] == 1 && img->GetBits()[6] == 0);
	}
	// Round trip through LegoTexture::Write.
	std::string out = TmpPath(square ? "tex_rt_sq.bin" : "tex_rt.bin");
	{
		LegoFile w;
		CHECK(n, w.Open(out.c_str(), LegoFile::c_write) == SUCCESS && tex.Write(&w) == SUCCESS);
	}
	LegoFile r;
	CHECK(n, r.Open(out.c_str(), LegoFile::c_read) == SUCCESS);
	LegoTexture t2;
	CHECK(n, t2.Read(&r, 0) == SUCCESS);
	CHECK(n, t2.GetImage()->GetWidth() == img->GetWidth() && t2.GetImage()->GetHeight() == img->GetHeight());
	CHECK(n, memcmp(t2.GetImage()->GetBits(), img->GetBits(), img->GetWidth() * img->GetHeight()) == 0);
	Report(n, true, "");
}

static void TestMesh()
{
	const char* n = "mesh_read";
	Bytes d;
	d.u8(10).u8(20).u8(30).f32(0.75f).u8(2).u8(1).u8(0).u8(1);
	d.u32(9).str("BRICK.GIF", 9);
	d.u32(3).str("Red", 3);
	d.f32(1).f32(2).f32(3).f32(9);                  // sphere
	d.f32(-1).f32(-2).f32(-3).f32(1).f32(2).f32(3); // box
	d.f32(7).f32(8).f32(9);                         // vertex
	std::string path = WriteTmp("mesh.bin", d, 0, false);
	LegoFile file;
	CHECK(n, file.Open(path.c_str(), LegoFile::c_read) == SUCCESS);
	LegoMesh mesh;
	CHECK(n, mesh.Read(&file) == SUCCESS);
	CHECK(n, mesh.GetColor().GetRed() == 10 && mesh.GetColor().GetBlue() == 30 && mesh.GetAlpha() == 0.75f);
	CHECK(n, mesh.GetShading() == 2 && mesh.GetMaterialFlag() == 1 && mesh.GetUseAlias() == 1);
	CHECK(n, mesh.GetTextureName() != NULL && strcmp(mesh.GetTextureName(), "brick.gif") == 0);
	CHECK(n, mesh.GetMaterialName() != NULL && strcasecmp(mesh.GetMaterialName(), "red") == 0);
	LegoSphere sphere;
	LegoBox box;
	LegoVertex vertex;
	CHECK(n, sphere.Read(&file) == SUCCESS && sphere.GetRadius() == 9.0f && sphere.GetCenter().GetY() == 2.0f);
	CHECK(n, box.Read(&file) == SUCCESS && box.GetDX() == 2.0f && box.GetDZ() == 6.0f);
	CHECK(n, vertex.Read(&file) == SUCCESS && vertex.GetZ() == 9.0f);
	Report(n, true, "");
}

// FLIC header (4x2, 8bpp) + one frame chunk holding the given subchunks.
static Bytes FlicBytes(const Bytes& subchunks, uint16_t numChunks)
{
	Bytes d;
	d.u32(128).u16(0xaf12).u16(1).u16(4).u16(2).u16(8).u16(3).u32(70); // FLIC_HEADER
	d.u32(16 + subchunks.b.size()).u16(0xf1fa).u16(numChunks).u16(0).u16(0).u16(0).u16(0);
	d.b.insert(d.b.end(), subchunks.b.begin(), subchunks.b.end());
	return d;
}

static void DecodeFlic(const Bytes& d, BITMAPINFOHEADER* hdr, BYTE* pixels, BYTE* decodedColorMap)
{
	FLIC_HEADER header;
	memcpy(&header, d.b.data(), sizeof(header));
	hdr->biSize = sizeof(BITMAPINFOHEADER);
	hdr->biWidth = header.width;
	hdr->biHeight = header.height;
	std::vector<uint8_t> frame(d.b.begin() + sizeof(FLIC_HEADER), d.b.end());
	DecodeFLCFrame(hdr, pixels, &header, (FLIC_FRAME*) frame.data(), decodedColorMap);
}

static void TestFlic(bool brun)
{
	const char* n = brun ? "flic_brun" : "flic_color_copy";
	Bytes sub;
	if (brun) {
		sub.u32(6 + 2 + 3 + 5).u16(15);      // BRUN
		sub.u8(1).u8(4).u8(9);                // line 1 (bottom-up): run of four 9s
		sub.u8(1).u8(0xfc).u8(1).u8(2).u8(3).u8(4); // line 0: literal 1,2,3,4
	}
	else {
		sub.u32(6 + 2 + 2 + 6).u16(4);        // COLOR256: 1 packet, skip 0, 2 colours
		sub.u16(1).u8(0).u8(2).u8(10).u8(20).u8(30).u8(40).u8(50).u8(60);
		sub.u32(6 + 8).u16(16);               // COPY
		for (int i = 1; i <= 8; i++) {
			sub.u8(i);
		}
	}
	Bytes d = FlicBytes(sub, brun ? 1 : 2);
	WriteTmp(brun ? "frame_brun.flc" : "frame_copy.flc", d, 0, false);
	struct {
		BITMAPINFOHEADER hdr;
		RGBQUAD palette[256];
	} info;
	memset(&info, 0, sizeof(info));
	BYTE pixels[8];
	memset(pixels, 0xee, sizeof(pixels));
	BYTE decoded = 0xff;
	DecodeFlic(d, &info.hdr, pixels, &decoded);
	if (brun) {
		static const BYTE want[8] = {1, 2, 3, 4, 9, 9, 9, 9};
		CHECK(n, decoded == 0);
		CHECK(n, memcmp(pixels, want, 8) == 0);
	}
	else {
		static const BYTE want[8] = {5, 6, 7, 8, 1, 2, 3, 4};
		CHECK(n, decoded == 1);
		CHECK(n, info.palette[0].rgbRed == 10 && info.palette[0].rgbGreen == 20 && info.palette[0].rgbBlue == 30);
		CHECK(n, info.palette[1].rgbRed == 40 && info.palette[1].rgbBlue == 60 && info.palette[2].rgbRed == 0);
		CHECK(n, memcmp(pixels, want, 8) == 0);
	}
	Report(n, true, "");
}

// One MxDSAction record as an 'MxOb' chunk payload carries it (after the 16-bit type).
static void ActionBody(Bytes& d, const char* name, uint32_t id, int32_t duration)
{
	d.str("Lego\0", 5).u32(0).str(name, strlen(name) + 1).u32(id); // MxDSObject
	d.u32(0x10).u32(100).u32(duration).u32(3);                     // flags, start, duration, loops
	for (int i = 0; i < 9; i++) {
		uint64_t u;
		double v = i + 1;
		memcpy(&u, &v, 8);
		d.u32(u & 0xffffffff).u32(u >> 32);
	}
	d.u16(4).str("x=1\0", 4); // extra data
}

static void TestDSObject(bool serial)
{
	const char* n = serial ? "dsobject_serial" : "dsobject_action";
	Bytes d;
	if (serial) {
		d.u16(MxDSObject::e_serialAction);
		ActionBody(d, "Seq", 7, 500);
		d.u32(0).u32(0).u32(0); // unknown 12 bytes (bit 0 of the 2nd word: trailing pad)
		d.u32(1);               // child count
		d.u32(0).u32(0);        // per-child 8 bytes
		d.u16(MxDSObject::e_action);
		ActionBody(d, "Child", 8, 250);
	}
	else {
		d.u16(MxDSObject::e_action);
		ActionBody(d, "Act", 42, 1000);
	}
	WriteTmp(serial ? "serial.mxob" : "action.mxob", d, 0, false);
	std::vector<uint8_t> buf(d.b);
	MxU8* cursor = buf.data();
	MxDSObject* obj = DeserializeDSObjectDispatch(cursor, -1);
	CHECK(n, obj != NULL);
	CHECK(n, (size_t) (cursor - buf.data()) == buf.size());
	MxDSAction* action = (MxDSAction*) obj;
	CHECK(n, strcmp(action->GetSourceName(), "Lego") == 0);
	if (serial) {
		CHECK(n, action->GetType() == MxDSObject::e_serialAction && strcmp(action->GetObjectName(), "Seq") == 0);
		MxDSActionList* list = ((MxDSMultiAction*) action)->GetActionList();
		CHECK(n, list->GetNumElements() == 1);
		MxDSActionListCursor c(list);
		MxDSAction* child;
		CHECK(n, c.Next(child) && strcmp(child->GetObjectName(), "Child") == 0 && child->GetObjectId() == 8);
		CHECK(n, child->GetStartTime() == 100 && child->GetLoopCount() == 3);
	}
	else {
		CHECK(n, action->GetType() == MxDSObject::e_action && strcmp(action->GetObjectName(), "Act") == 0);
		CHECK(n, action->GetObjectId() == 42 && action->GetStartTime() == 100 && action->GetLoopCount() == 3);
		CHECK(n, action->GetFlags() == 0x10 && action->GetInstance() == -1);
		CHECK(n, action->GetLocation()[0] == 1.0f && action->GetUp()[2] == 9.0f);
		CHECK(n, action->GetExtraLength() == 4 && memcmp(action->GetExtraData(), "x=1", 3) == 0);
	}
	delete obj;
	Report(n, true, "");
}

static void Chunk(Bytes& d, const char* id, const Bytes& body)
{
	d.str(id, 4).u32(body.b.size());
	d.b.insert(d.b.end(), body.b.begin(), body.b.end());
	if (body.b.size() & 1) {
		d.u8(0); // RIFF pads chunk data to an even size
	}
}

// A minimal .SI file: RIFF 'OMNI' { MxHd, MxOf (one offset), MxSt { MxOb <action> } }.
static Bytes SiBytes(int16_t major)
{
	Bytes hd;
	hd.u16(major).u16(2).u32(0x10000).u32(4);
	Bytes ob;
	ob.u16(MxDSObject::e_action);
	ActionBody(ob, "Act", 42, 1000);
	Bytes obChunk;
	Chunk(obChunk, "MxOb", ob);
	// RIFF header (12) + MxHd (8+12) + MxOf (8+8) = 48: the MxSt chunk starts there.
	Bytes of;
	of.u32(1).u32(48);
	Bytes form;
	form.str("OMNI", 4);
	Chunk(form, "MxHd", hd);
	Chunk(form, "MxOf", of);
	Chunk(form, "MxSt", obChunk);
	Bytes d;
	d.str("RIFF", 4).u32(form.b.size());
	d.b.insert(d.b.end(), form.b.begin(), form.b.end());
	return d;
}

static void TestSiFile(bool badVersion)
{
	const char* n = badVersion ? "sifile_bad_version" : "sifile_open";
	std::string path = WriteTmp(badVersion ? "bad_version.si" : "minimal.si", SiBytes(badVersion ? 3 : 2), 0, false);
	MxDSFile file(path.c_str(), 0);
	if (badVersion) {
		CHECK(n, file.Open(OF_READ) != SUCCESS);
		Report(n, true, "");
		return;
	}
	CHECK(n, file.Open(OF_READ) == SUCCESS);
	CHECK(n, file.GetBufferSize() == 0x10000 && file.GetStreamBuffersNum() == 4);
	CHECK(n, file.GetLengthInDWords() == 1 && file.GetBuffer()[0] == 48);
	MxDSObject* obj = CreateStreamObject(&file, 0);
	CHECK(n, obj != NULL && obj->GetType() == MxDSObject::e_action);
	CHECK(n, strcmp(obj->GetObjectName(), "Act") == 0 && obj->GetObjectId() == 42);
	CHECK(n, ((MxDSAction*) obj)->GetLoopCount() == 3);
	delete obj;
	file.Close();
	Report(n, true, "");
}

int main(int argc, char** argv)
{
	if (argc == 3 && strcmp(argv[1], "--emit") == 0) {
		g_emit = argv[2];
	}
	const char* dir = getenv("TMPDIR");
	std::string t = std::string(dir && *dir ? dir : "/tmp") + "/isle-selftest-XXXXXX";
	std::vector<char> buf(t.begin(), t.end());
	buf.push_back(0);
	if (!mkdtemp(buf.data())) {
		perror("mkdtemp");
		return 2;
	}
	g_tmp = buf.data();

	TestModelDb();
	TestModelDbTruncated();
	TestAnim();
	TestAnimScene();
	TestTexture(false);
	TestTexture(true);
	TestMesh();
	TestFlic(false);
	TestFlic(true);
	TestDSObject(false);
	TestDSObject(true);
	TestSiFile(false);
	TestSiFile(true);

	for (size_t i = 0; i < g_created.size(); i++) {
		unlink(g_created[i].c_str());
	}
	rmdir(g_tmp.c_str());
	printf("SUMMARY passed=%d failed=%d\n", g_passed, g_failed);
	return g_failed ? 1 : 0;
}
