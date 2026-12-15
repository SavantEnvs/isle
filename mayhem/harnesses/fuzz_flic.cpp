// Fuzzes the FLIC (.flc) frame decoder DecodeFLCFrame (LEGO1/omni/src/video/flic.cpp): chunk walk,
// COLOR256/COLOR64 palette packets, BRUN/LC/SS2/BLACK/COPY pixel decoders and their clamps.
// Mirrors MxFlcPresenter: the stream's header chunk is a FLIC_HEADER, the bitmap is sized from its
// width/height the way MxBitmap::SetSize does (BITMAPINFOHEADER + 256-entry palette, rows aligned
// to 4 bytes), and each data chunk is a FLIC_FRAME followed by its subchunks.
// Input: FLIC_HEADER (20 bytes) followed by one frame chunk.
#include "flic.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
	if (size < sizeof(FLIC_HEADER) + sizeof(FLIC_FRAME)) {
		return -1; // DecodeFLCFrame dereferences a whole FLIC_HEADER and FLIC_FRAME unconditionally
	}
	FLIC_HEADER header;
	memcpy(&header, data, sizeof(header));

	// MxBitmap::SetSize allocation, as MxFlcPresenter::CreateBitmap requests it.
	size_t stride = ((size_t) header.width + 3) & ~(size_t) 3;
	size_t imageSize = stride * header.height;
	if (imageSize > (1u << 24)) {
		return -1; // keep the bitmap allocation within the fuzzer's memory limit (not a decoder property)
	}
	struct {
		BITMAPINFOHEADER hdr;
		RGBQUAD palette[256];
	}* info = (decltype(info)) calloc(1, sizeof(*info));
	info->hdr.biSize = sizeof(BITMAPINFOHEADER);
	info->hdr.biWidth = header.width;
	info->hdr.biHeight = header.height;
	info->hdr.biPlanes = 1;
	info->hdr.biBitCount = 8;
	info->hdr.biSizeImage = imageSize;
	BYTE* pixels = (BYTE*) malloc(imageSize ? imageSize : 1);

	// The frame chunk in its own exactly-sized buffer, so decoder over-reads are caught.
	size_t frameSize = size - sizeof(FLIC_HEADER);
	BYTE* frame = (BYTE*) malloc(frameSize);
	memcpy(frame, data + sizeof(FLIC_HEADER), frameSize);

	BYTE decodedColorMap = 0;
	DecodeFLCFrame(&info->hdr, pixels, &header, (FLIC_FRAME*) frame, &decodedColorMap);

	free(frame);
	free(pixels);
	free(info);
	return 0;
}
