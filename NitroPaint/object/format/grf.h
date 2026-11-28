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

#include "util/bstream.h"


// ----- Homebrew file format

#define GRF_TYPE_INVALID 0   // invalid
#define GRF_TYPE_GRF_10  1   // GRF 1.0 (devkiPro variant)
#define GRF_TYPE_GRF_20  2   // GRF 2.0 (BlocksDS variant)

int GrfIsValid(const unsigned char *buffer, unsigned int size);
unsigned char *GrfFindBlockBySignature(const unsigned char *buffer, unsigned int size, const char *signature, unsigned int *pSize);
unsigned char *GrfReadBlockUncompressed(const unsigned char *buffer, unsigned int size, const char *signature, unsigned int *pSize);
unsigned char *GrfGetHeader(const unsigned char *buffer, unsigned int size, unsigned int *pSize);

void GrfStreamCreate(BSTREAM *stream);
void GrfStreamWriteBlock(BSTREAM *stream, const char *signature, const void *data, unsigned int size);
void GrfStreamWriteBlockCompressed(BSTREAM *stream, const char *signature, const void *data, unsigned int size, int compression);
void GrfStreamWriteBlockCompressedOptimal(BSTREAM *stream, const char *signature, const void *data, unsigned int size);
void GrfStreamFinalize(BSTREAM *stream);
void GrfStreamFlushOut(BSTREAM *stream, BSTREAM *out);
void GrfStreamFree(BSTREAM *stream);


