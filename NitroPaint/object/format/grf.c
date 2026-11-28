#include <stdint.h>
#include <string.h>

#include "grf.h"
#include "texture.h"



// ----- Homebrew file format

static int GrfIsValidCommon(const unsigned char *buffer, unsigned int size) {
	//header
	if (size < 0xC) return 0;
	if (memcmp(buffer + 0x0, "RIFF", 4) != 0) return 0;
	if (memcmp(buffer + 0x8, "GRF ", 4) != 0) return 0;

	uint32_t fileSize = *(const uint32_t *) (buffer + 0x4);
	if (fileSize > size) return 0; // reported size must not exceed the buffer size
	if (fileSize < 4) return 0;    // reported file size must be big enough for 'GRF' header

	//check blocks
	unsigned int offset = 0xC;
	while ((offset + 8) <= fileSize) {
		const unsigned char *hdr = buffer + offset;
		uint32_t blockSize = *(const uint32_t *) (hdr + 0x4);

		offset += 8;
		if (blockSize & 3) return 0;                       // block size not aligned
		if (blockSize > (fileSize + 8 - offset)) return 0; // block too big

		//next block
		offset += blockSize;
	}
	return 1;
}

unsigned char *GrfFindBlockBySignature(const unsigned char *buffer, unsigned int size, const char *signature, unsigned int *pSize) {
	uint32_t fileSize = *(const uint32_t *) (buffer + 0x4);

	//check blocks
	unsigned int offset = 0xC;
	while ((offset + 8) <= fileSize) {
		const unsigned char *hdr = buffer + offset;
		uint32_t blockSize = *(const uint32_t *) (hdr + 0x4);

		offset += 8;
		if (memcmp(hdr, signature, 4) == 0) {
			*pSize = blockSize;
			return (unsigned char *) buffer + offset;
		}

		//next block
		offset += blockSize;
	}
	return NULL;
}

unsigned char *GrfReadBlockUncompressed(const unsigned char *buffer, unsigned int size, const char *signature, unsigned int *pSize) {
	unsigned int blockSize;
	const unsigned char *block = GrfFindBlockBySignature(buffer, size, signature, &blockSize);
	if (block == NULL) return NULL;

	//uncompress
	if (blockSize < 4) return NULL;

	uint32_t header = *(const uint32_t *) block;
	if ((header & 0xFF) == 0) {
		//dummy compression block
		unsigned char *out = (unsigned char *) calloc(blockSize - 4, 1);
		memcpy(out, block + 4, blockSize - 4);
		*pSize = blockSize - 4;
		return out;
	}

	unsigned char compType = block[0];
	switch (compType >> 4) {
		case 0x0:
		case 0x1:
		case 0x2:
		case 0x3:
			//decompress only the valid compression formats supported by the loader
			return CxDecompress(block, blockSize, CxGetCompressionType(block, blockSize), pSize);
	}
	return NULL;
}

static int GrfIsValid10(const unsigned char *buffer, unsigned int size) {
	if (!GrfIsValidCommon(buffer, size)) return 0;

	unsigned int hdrSize;
	const unsigned char *hdr = GrfFindBlockBySignature(buffer, size, "HDR ", &hdrSize);
	if (hdr == NULL) return 0;    // no HDR block
	if (hdrSize < 0x10) return 0; // HDR block too small

	return 1;
}

static int GrfIsValid20(const unsigned char *buffer, unsigned int size) {
	if (!GrfIsValidCommon(buffer, size)) return 0;

	unsigned int hdrSize;
	const unsigned char *hdr = GrfFindBlockBySignature(buffer, size, "HDRX", &hdrSize);
	if (hdr == NULL) return 0;
	if (hdrSize < 0x18) return 0;

	//check header
	if (*(const uint16_t *) (hdr + 0x00) != 2) return 0;

	return 1;
}

int GrfIsValid(const unsigned char *buffer, unsigned int size) {
	if (GrfIsValid10(buffer, size)) return GRF_TYPE_GRF_10;
	if (GrfIsValid20(buffer, size)) return GRF_TYPE_GRF_20;
	return GRF_TYPE_INVALID;
}

unsigned char *GrfGetHeader(const unsigned char *buffer, unsigned int size, unsigned int *pSize) {
	switch (GrfIsValid(buffer, size)) {
		case GRF_TYPE_GRF_10:
			return GrfFindBlockBySignature(buffer, size, "HDR ", pSize);
		case GRF_TYPE_GRF_20:
			return GrfFindBlockBySignature(buffer, size, "HDRX", pSize);
	}
	return NULL;
}



void GrfStreamCreate(BSTREAM *stream) {
	bstreamCreate(stream, NULL, 0);

	uint32_t dummy = 4;
	bstreamWrite(stream, "RIFF", 4);
	bstreamWrite(stream, &dummy, sizeof(dummy));
	bstreamWrite(stream, "GRF ", 4);
}

void GrfStreamWriteBlock(BSTREAM *stream, const char *signature, const void *data, unsigned int size) {
	uint32_t sizeField = (size + 3) & ~3;
	bstreamWrite(stream, signature, 4);
	bstreamWrite(stream, &sizeField, sizeof(sizeField));
	bstreamWrite(stream, data, size);
	bstreamAlign(stream, 4);
}

static unsigned char *GrfCompressDummy(const unsigned char *buffer, unsigned int size, unsigned int *pCompressedSize) {
	unsigned int outSize = (size + 4 + 3) & ~3;
	unsigned char *out = (unsigned char *) calloc(outSize, 1);

	*(uint32_t *) out = 0x00 | (size << 8);
	memcpy(out + 4, buffer, size);

	*pCompressedSize = outSize;
	return out;
}

void GrfStreamWriteBlockCompressed(BSTREAM *stream, const char *signature, const void *data, unsigned int size, int compression) {
	unsigned int compSize;
	void *comp;
	if (compression != COMPRESSION_NONE) {
		//compress
		comp = CxCompress(data, size, compression, &compSize);
	} else {
		//create dummy header
		comp = GrfCompressDummy(data, size, &compSize);
	}
	GrfStreamWriteBlock(stream, signature, comp, compSize);
	free(comp);
}

void GrfStreamWriteBlockCompressedOptimal(BSTREAM *stream, const char *signature, const void *data, unsigned int size) {
	//select the optimal compression.
	unsigned int sizes[5] = { 0 };
	unsigned char *comps[5] = { 0 };

	comps[0] = CxCompress(data, size, COMPRESSION_LZ77, &sizes[0]);
	comps[1] = CxCompress(data, size, COMPRESSION_RLE, &sizes[1]);
	comps[2] = CxCompress(data, size, COMPRESSION_HUFFMAN_4, &sizes[2]);
	comps[3] = CxCompress(data, size, COMPRESSION_HUFFMAN_8, &sizes[3]);
	comps[4] = GrfCompressDummy(data, size, &sizes[4]);

	//select the smallest
	int iBest = 0;
	unsigned int sizeBest = UINT_MAX;
	for (int i = 0; i < 5; i++) {
		if (sizes[i] < sizeBest) {
			sizeBest = sizes[i];
			iBest = i;
		}
	}

	GrfStreamWriteBlock(stream, signature, comps[iBest], sizes[iBest]);

	for (int i = 0; i < 5; i++) free(comps[i]);
}

void GrfStreamFinalize(BSTREAM *stream) {
	//put data size field
	*(uint32_t *) (stream->buffer + 4) = stream->size - 8;
}

void GrfStreamFlushOut(BSTREAM *stream, BSTREAM *out) {
	bstreamWrite(out, stream->buffer, stream->size);
}

void GrfStreamFree(BSTREAM *stream) {
	bstreamFree(stream);
}
