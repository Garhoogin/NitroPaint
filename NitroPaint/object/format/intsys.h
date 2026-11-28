// -----------------------------------------------------------------------------------------------
// Copyright (c) 2020, Garhoogin
// All rights reserved.
// 
// Redistribution and use in source and binary forms, with or without modification, are permitted
// provided that the following conditions are met:
// 
// 1. Redistributions of source code must retain the above copyright notice, this list of
//    conditions and the following disclaimer.
// 
// 2. Redistributions in binary form must reproduce the above copyright notice, this list of
//    conditions and the following disclaimer in the documentation and/or other materials provided
//    with the distribution.
// 
// THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND ANY EXPRESS OR
// IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY
// AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR
// CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR
// CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
// SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
// THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR
// OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE
// POSSIBILITY OF SUCH DAMAGE.
// -----------------------------------------------------------------------------------------------
#pragma once

// -----------------------------------------------------------------------------------------------
// Intelligent Systems CAD file support routines
//
// These support the common files of IS's CAD software:
// - NITRO-CHARACTER
// - IS-IRIS-CHARACTER
// - IS-AGB-CHARACTER
//
// These files begin with raw data (if it exists), and is followed by a sequence of named data
// blocks, which makes them trivially usable at runtime as raw data without needing to remove the
// block data. Though this also makes locating the data blocks challenging, since there is no
// indication for where they shall appear. The file must be scanned to locate them. This is ugly
// but compatible with the CAD tools.
// -----------------------------------------------------------------------------------------------
#include "util/bstream.h"


typedef enum IscadType_ {
	ISCAD_TYPE_AGB,
	ISCAD_TYPE_IRIS
} IscadType;


// ----- File read routines

typedef struct IscadBlockSpec_ {
	char sig[4];           // data block signature
	unsigned int minSize;  // min size of data block
	unsigned int maxSize;  // max size of data block
	// TODO: data validator proc
	int (*validateProc) (const unsigned char *data, unsigned int size);
} IscadBlockSpec;

int IscadScanFooter(
	const unsigned char  *buffer,
	unsigned int          size,
	const IscadBlockSpec *requiredBlocks,
	unsigned int          nRequiredBlocks
);

int IscadIsValidFooter(
	const unsigned char *footer,
	unsigned int         size
);

unsigned char *IscadFindBlockBySignature(
	const unsigned char *buffer,
	unsigned int         size,
	const char          *signature,
	unsigned int        *pSize
);


// output routines

typedef struct IscadStream_ {
	BSTREAM stream;          // file stream
	int inFooter;            // in footer
	unsigned int blockStart; // current block starting offset
} IscadStream;

void IscadStreamCreate(IscadStream *stream);
void IscadStreamFree(IscadStream *stream);
void IscadStreamStartBlock(IscadStream *stream, const char *signature);
void IscadStreamEndBlock(IscadStream *stream);
void IscadStreamFinalize(IscadStream *stream);
void IscadStreamWrite(IscadStream *stream, const void *data, unsigned int len);
void IscadStreamWriteCountedString(IscadStream *stream, const char *str);
void IscadWriteBlock(IscadStream *stream, const char *signature, const void *data, unsigned int len);
void IscadStreamFlushOut(IscadStream *stream, BSTREAM *out);
