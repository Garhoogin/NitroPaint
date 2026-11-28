#include <stdint.h>
#include <string.h>

#include "intsys.h"


// ----- ISCAD functions

static int NnsiSigNameIsValid(const signed char *sig) {
	//all 4 characters must be valid ASCII printable
	if (sig[0] < ' ') return 0;
	if (sig[1] < ' ') return 0;
	if (sig[2] < ' ') return 0;
	if (sig[3] < ' ') return 0;
	return 1;
}

static int IscadIsValidFooterBlocks(const unsigned char *footer, unsigned int size) {
	//walk the block sequence and check its validity. Must be a sequence of blocks terminated by
	//'END '.
	unsigned int pos = 0;
	while (1) {
		if ((size - pos) < 8) return 0;

		const unsigned char *hdr = footer + pos;
		unsigned int blockSize = *(const uint32_t *) (hdr + 4);
		if (!NnsiSigNameIsValid((const char *) hdr)) return 0;

		//check block size
		pos += 8;
		if ((size - pos) < blockSize) return 0;

		//find 'END ' block marking the end of the sequence
		if (memcmp(hdr, "END ", 4) == 0) return 1;

		pos += blockSize;
	}
	return 0;
}

int IscadIsValidFooter(const unsigned char *footer, unsigned int size) {
	//check the data block validity
	if (!IscadIsValidFooterBlocks(footer, size)) return 0;

	return 1;
}

unsigned char *IscadFindBlockBySignature(const unsigned char *buffer, unsigned int size, const char *signature, unsigned int *pSize) {
	//check blocks
	unsigned int pos = 0;
	while (pos < size) {
		const unsigned char *hdr = buffer + pos;
		if (memcmp(hdr, signature, 4) == 0) {
			//return block
			*pSize = *(const uint32_t *) (hdr + 4);
			return (unsigned char *) (hdr + 8);
		}

		//check block size
		pos += 8;
		unsigned int blockSize = *(const uint32_t *) (hdr + 4);
		pos += blockSize;

		//check for 'END ' signature
		if (memcmp(hdr, "END ", 4) == 0) break;
	}
	return NULL;
}

static int IscadCheckBlockRequirement(const unsigned char *buffer, unsigned int size, const IscadBlockSpec *spec) {
	unsigned int blockSize;
	const unsigned char *block = IscadFindBlockBySignature(buffer, size, spec->sig, &blockSize);
	if (block == NULL) return 0;

	//check block size
	if (blockSize < spec->minSize || blockSize > spec->maxSize) return 0;

	//check validator
	if (spec->validateProc != NULL && !spec->validateProc(block, blockSize)) return 0;

	return 1;
}

int IscadScanFooter(const unsigned char *buffer, unsigned int size, const IscadBlockSpec *requiredBlocks, unsigned int nRequiredBlocks) {
	//scan for locations, check for required blocks.
	for (unsigned int i = 0; i < size; i++) {
		//check valid footer data
		if (!IscadIsValidFooter(buffer + i, size - i)) continue;

		//check required blocks
		int foundAll = 1;
		for (unsigned int j = 0; j < nRequiredBlocks; j++) {
			//check block
			if (!IscadCheckBlockRequirement(buffer + i, size - i, &requiredBlocks[j])) {
				foundAll = 0;
				break;
			}
		}

		//buffer here
		if (foundAll) {
			return (int) i;
		}
	}

	//not found
	return -1;
}


void IscadStreamCreate(IscadStream *stream) {
	stream->inFooter = 0;
	bstreamCreate(&stream->stream, NULL, 0);
}

void IscadStreamFree(IscadStream *stream) {
	bstreamFree(&stream->stream);
}

void IscadStreamStartBlock(IscadStream *stream, const char *signature) {
	stream->inFooter = 1;
	stream->blockStart = stream->stream.pos;

	uint32_t tmpSize = 0;
	bstreamWrite(&stream->stream, (void *) signature, 4);
	bstreamWrite(&stream->stream, &tmpSize, sizeof(tmpSize));
}

void IscadStreamEndBlock(IscadStream *stream) {
	unsigned int blockSize = stream->stream.pos - stream->blockStart;
	blockSize -= 8; // block header size
	*(uint32_t *) (stream->stream.buffer + stream->blockStart + 4) = blockSize;
}

void IscadStreamFinalize(IscadStream *stream) {
	//tbd
	(void) stream;
}

void IscadStreamWrite(IscadStream *stream, const void *data, unsigned int len) {
	bstreamWrite(&stream->stream, (void *) data, len);
}

void IscadStreamWriteCountedString(IscadStream *stream, const char *str) {
	unsigned char header[2];
	unsigned int len = 0;
	if (str != NULL) len = strlen(str);
	header[0] = 1;
	header[1] = len;
	IscadStreamWrite(stream, header, sizeof(header));
	IscadStreamWrite(stream, str, len);
}

void IscadWriteBlock(IscadStream *stream, const char *signature, const void *data, unsigned int len) {
	IscadStreamStartBlock(stream, signature);
	IscadStreamWrite(stream, data, len);
	IscadStreamEndBlock(stream);
}

void IscadStreamFlushOut(IscadStream *stream, BSTREAM *out) {
	bstreamWrite(out, stream->stream.buffer, stream->stream.size);
}
