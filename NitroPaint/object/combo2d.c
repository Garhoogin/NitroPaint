#include <string.h>

#include "color.h"
#include "combo2d.h"
#include "format/nns.h"
#include "format/intsys.h"
#include "format/bldt.h"
#include "format/grf.h"

#include "NitroPalette.h"
#include "NitroCharacter.h"
#include "NitroCell.h"
#include "NitroScreen.h"
#include "NitroAnim.h"

extern const wchar_t *gComboFormats[] = {
	L"Invalid",
	L"Banner",
	L"NCE",
	L"AOB",
	L"BNCD",
	L"5BG",
	L"5BG OBJ",
	L"MBB",
	L"Time Ace",
	L"GRF",
	L"Data File",
	NULL
};

typedef struct BANNER_INFO_ {
	int version;
	wchar_t titleJp[128];
	wchar_t titleEn[128];
	wchar_t titleFr[128];
	wchar_t titleGe[128];
	wchar_t titleIt[128];
	wchar_t titleSp[128];
	wchar_t titleCn[128];
	wchar_t titleHn[128];
} BANNER_INFO;

typedef enum BgdtScreenFormat_ {
	BGDT_SCREENFORMAT_TEXT_16x16         = 0x00,  // Text 16x16
	BGDT_SCREENFORMAT_TEXT_256x1         = 0x01,  // Text 256x1
	BGDT_SCREENFORMAT_02                 = 0x02,
	BGDT_SCREENFORMAT_AFFINE_256x1       = 0x03,  // Affine 256x1
	BGDT_SCREENFORMAT_04                 = 0x04,
	BGDT_SCREENFORMAT_BITMAP_256x1       = 0x10,  // Bitmap 256x1
	BGDT_SCREENFORMAT_BITMAP_LARGE_256x1 = 0x11,
	BGDT_SCREENFORMAT_DIRECT             = 0x12   // Direct color 16bpp
} BgdtScreenFormat;

static int combo2dInit(ObjHeader *obj) {
	COMBO2D *combo = (COMBO2D *) obj;

	StListCreateInline(&combo->links, ObjHeader *, NULL);
	return OBJ_STATUS_SUCCESS;
}

int combo2dCount(COMBO2D *combo, int type) {
	int count = 0;
	for (unsigned int i = 0; i < combo->links.length; i++) {
		ObjHeader *header;
		StListGet(&combo->links, i, &header);
		if (header->type == type) count++;
	}
	return count;
}

ObjHeader *combo2dGet(COMBO2D *combo, int type, int index) {
	//keep track of number of objects of this type we've counted
	int nCounted = 0;
	for (unsigned int i = 0; i < combo->links.length; i++) {
		ObjHeader *object;
		StListGet(&combo->links, i, &object);
		if (object->type != type) continue;

		if (nCounted == index) return object;
		nCounted++;
	}
	return NULL;
}

void combo2dLink(COMBO2D *combo, ObjHeader *object) {
	StListAdd(&combo->links, &object);
	object->combo = (void *) combo;
}

void combo2dUnlink(COMBO2D *combo, ObjHeader *object) {
	object->combo = NULL;
	object->format = 0;
	for (unsigned int i = 0; i < combo->links.length; i++) {
		ObjHeader *objI;
		StListGet(&combo->links, i, &objI);
		if (objI != object) continue;

		//remove
		StListRemove(&combo->links, i);
		break;
	}

	//free combo if all links are freed
	if (combo->links.length == 0) {
		combo2dFree(&combo->header);
		free(combo);
	}
}

int combo2dGetObjMinCount(int comboType, int objType) {
	switch (comboType) {
		case COMBO2D_TYPE_BANNER:
			//requires exactly one palette + one character
			if (objType == FILE_TYPE_PALETTE) return 1;
			if (objType == FILE_TYPE_CHARACTER) return 1;
			return 0;
		case COMBO2D_TYPE_5BG:
			//requires exactly one palette + one character + one screen (OBJ type not supported)
			if (objType == FILE_TYPE_PALETTE) return 1;
			if (objType == FILE_TYPE_CHARACTER) return 1;
			if (objType == FILE_TYPE_SCREEN) return 0;
			return 0;
		case COMBO2D_TYPE_5BG_OBJ:
			//requires exactly one palette + one character + one cell
			if (objType == FILE_TYPE_PALETTE) return 1;
			if (objType == FILE_TYPE_CHARACTER) return 1;
			if (objType == FILE_TYPE_CELL) return 1;
			return 0;
		case COMBO2D_TYPE_MBB:
			//requires exactly one palette, one character, and 0-4 screens
			if (objType == FILE_TYPE_PALETTE) return 1;
			if (objType == FILE_TYPE_CHARACTER) return 1;
			if (objType == FILE_TYPE_SCREEN) return 0;
			return 0;
		case COMBO2D_TYPE_TIMEACE:
			//requires exactly one palette, one character, one screen
			if (objType == FILE_TYPE_PALETTE) return 1;
			if (objType == FILE_TYPE_CHARACTER) return 1;
			if (objType == FILE_TYPE_SCREEN) return 1;
			return 0;
		case COMBO2D_TYPE_BNCD:
			//requires one charcater, one cell
			if (objType == FILE_TYPE_CHARACTER) return 1;
			if (objType == FILE_TYPE_CELL) return 1;
			return 0;
		case COMBO2D_TYPE_AOB:
			if (objType == FILE_TYPE_CELL) return 1;
			if (objType == FILE_TYPE_NANR) return 1;
			return 0;
		case COMBO2D_TYPE_GRF_BG:
			if (objType == FILE_TYPE_PALETTE) return 1;
			if (objType == FILE_TYPE_CHARACTER) return 1;
			return 0;
		case COMBO2D_TYPE_DATAFILE:
			//no particular requirements
			return 0;
	}
	return 0;
}

int combo2dGetObjMaxCount(int comboType, int objType) {
	switch (comboType) {
		case COMBO2D_TYPE_BANNER:
			//requires exactly one palette + one character
			if (objType == FILE_TYPE_PALETTE) return 1;
			if (objType == FILE_TYPE_CHARACTER) return 1;
			return 0;
		case COMBO2D_TYPE_5BG:
			//requires exactly one palette + one character + one screen (OBJ type not supported)
			if (objType == FILE_TYPE_PALETTE) return 1;
			if (objType == FILE_TYPE_CHARACTER) return 1;
			if (objType == FILE_TYPE_SCREEN) return 1;
			return 0;
		case COMBO2D_TYPE_5BG_OBJ:
			//requires exactly one palette + one character + one cell
			if (objType == FILE_TYPE_PALETTE) return 1;
			if (objType == FILE_TYPE_CHARACTER) return 1;
			if (objType == FILE_TYPE_CELL) return 1;
			return 0;
		case COMBO2D_TYPE_MBB:
			//requires exactly one palette, one character, and 0-4 screens
			if (objType == FILE_TYPE_PALETTE) return 1;
			if (objType == FILE_TYPE_CHARACTER) return 1;
			if (objType == FILE_TYPE_SCREEN) return 4;
		case COMBO2D_TYPE_TIMEACE:
			//requires exactly one palette, one character, one screen
			if (objType == FILE_TYPE_PALETTE) return 1;
			if (objType == FILE_TYPE_CHARACTER) return 1;
			if (objType == FILE_TYPE_SCREEN) return 1;
			return 0;
		case COMBO2D_TYPE_BNCD:
			//requires exactly one character, one cell
			if (objType == FILE_TYPE_CHARACTER) return 1;
			if (objType == FILE_TYPE_CELL) return 1;
			return 0;
		case COMBO2D_TYPE_AOB:
			if (objType == FILE_TYPE_CELL) return 1;
			if (objType == FILE_TYPE_NANR) return 1;
			return 0;
		case COMBO2D_TYPE_GRF_BG:
			if (objType == FILE_TYPE_PALETTE) return 1;
			if (objType == FILE_TYPE_CHARACTER) return 1;
			if (objType == FILE_TYPE_SCREEN) return 1;
			if (objType == FILE_TYPE_CELL) return 1;
			if (objType == FILE_TYPE_NANR) return 1;
			return 0;
		case COMBO2D_TYPE_DATAFILE:
			//no particular requirements
			return INT_MAX;
	}
	return 0;
}

int combo2dCanSave(COMBO2D *combo) {
	//count objects
	for (int type = 0; type < FILE_TYPE_MAX; type++) {
		int count = combo2dCount(combo, type);
		if (count > combo2dGetObjMaxCount(combo->header.format, type)) return 0;
		if (count < combo2dGetObjMinCount(combo->header.format, type)) return 0;
	}
	
	//object count requirements satisfied
	return 1;
}

void combo2dFree(ObjHeader *obj) {
	COMBO2D *combo = (COMBO2D *) obj;

	//free all links
	for (unsigned int i = 0; i < combo->links.length; i++) {
		ObjHeader *object;
		StListGet(&combo->links, i, &object);
		ObjFree(object);
	}
	StListFree(&combo->links);

	if (combo->extraData != NULL) {
		if (combo->header.format == COMBO2D_TYPE_DATAFILE) {
			DATAFILECOMBO *dfc = (DATAFILECOMBO *) combo->extraData;
			if (dfc->data != NULL) free(dfc->data);
			dfc->data = NULL;
		}
		free(combo->extraData);
		combo->extraData = NULL;
	}
}

int combo2dIsValidTimeAce(const unsigned char *file, unsigned int size) {
	//file must be big enough for 12 bytes plus palette (512 bytes) and screen (2048 bytes).
	if (size < 0xA0C) return 0;

	//validate fields
	int bitness = *(int *) file;
	if (bitness != 0 && bitness != 1) return 0;
	int nChars = *(int *) (file + 0xA08);
	int charSize = bitness ? 0x40 : 0x20;
	if (0xA0C + nChars * charSize != size) return 0;

	for (int i = 0; i < 256; i++) {
		COLOR c = ((COLOR *) (file + 4))[i];
		if (c & 0x8000) return 0;
	}
	return 1;
}

int combo2dIsValidMbb(const unsigned char *file, unsigned int size) {
	if (size < 0x74) return 0;

	//check that offsets aren't out of bounds
	uint32_t palofs = *(uint32_t *) (file + 0x00);
	uint32_t chrofs = *(uint32_t *) (file + 0x04);
	uint32_t *scrofs = (uint32_t *) (file + 0x08);
	if (palofs < 0x70 || palofs >= size) return 0;
	if (chrofs < 0x70 || chrofs >= size) return 0;

	//check palette size
	if (palofs + 0x200 > size) return 0; //palette always 256 colors

	//check that at least one screen is valid
	int scrBitmap = 0;
	for (int i = 0; i < 4; i++) {
		uint32_t scrnofs = scrofs[i];
		if (scrnofs >= size) return 0;

		if (scrnofs == 0) continue;
		scrBitmap |= 1 << i;
	}
	if (scrBitmap == 0) return 0;

	//validate screen datas
	for (int i = 0; i < 4; i++) {
		if (!(scrBitmap & (1 << i))) continue;

		uint16_t scrWidth = *(uint16_t *) (file + 0x18 + i * 0x10 + 0x8);
		uint16_t scrHeight = *(uint16_t *) (file + 0x18 + i * 0x10 + 0xA);
		if ((scrWidth & 7) || (scrHeight & 7) || (scrWidth == 0) || (scrHeight == 0)) return 0;

		int screenSize = (scrWidth / 8) * (scrHeight / 8) * 2;
		if (scrofs[i] + screenSize > size) return 0;
	}

	return 1;
}

int combo2dIsValidBanner(const unsigned char *file, unsigned int size) {
	if (size < 0x840) return 0;

	int version = *(unsigned short *) file;
	int crcA = *(unsigned short *) (file + 2);
	int crcB = *(unsigned short *) (file + 4);
	int crcC = *(unsigned short *) (file + 6);
	int crcD = *(unsigned short *) (file + 8);
	if (version != 1 && version != 2 && version != 3 && version != 0x0103) return 0;
	if (crcA != ObjComputeCrc16(file + 0x20, 0x820, 0xFFFF)) return 0;

	//at 0xA, 0x16 bytes should be 0.
	for (int i = 0; i < 0x16; i++) if (file[i + 0xA] != 0) return 0;

	COLOR *palette = (COLOR *) (file + 0x220);
	for (int i = 0; i < 16; i++) if (palette[i] & 0x8000) return 0;
	
	if (version == 1 && (size != 0x840 && size != 0xA00)) return 0;
	if (version == 2 && (size != 0x940 && size != 0xA00)) return 0;
	if (version == 3 && (size != 0xA40 && size != 0xC00)) return 0;

	return 1;
}

int combo2dIsValid5bg(const unsigned char *file, unsigned int size) {
	//must be a valid G2D structured file
	if (!NnsG2dIsValid(file, size)) return 0;
	if (memcmp(file, "NTBG", 4) != 0) return 0;

	//must have PALT section
	const unsigned char *palt = NnsG2dFindBlockBySignature(file, size, "PALT", NNS_SIG_BE, NULL);
	if (palt == NULL) return 0;

	//must have BGDT section
	const unsigned char *bgdt = NnsG2dFindBlockBySignature(file, size, "BGDT", NNS_SIG_BE, NULL);
	if (bgdt == NULL) return 0;

	//may have DFPL section
	return 1;
}

int combo2dIsValid5bgObj(const unsigned char *file, unsigned int size) {
	//must be a valid G2D structured file
	if (!NnsG2dIsValid(file, size)) return 0;
	if (memcmp(file, "NTBG", 4) != 0) return 0;

	//must have PALT section
	const unsigned char *palt = NnsG2dFindBlockBySignature(file, size, "PALT", NNS_SIG_BE, NULL);
	if (palt == NULL) return 0;

	//must have BGDT section
	const unsigned char *objd = NnsG2dFindBlockBySignature(file, size, "OBJD", NNS_SIG_BE, NULL);
	if (objd == NULL) return 0;

	return 1;
}

static int combo2dBncdGetBitDepth(const unsigned char *file) {
	//count OBJ bit depths
	int depth = 4;

	uint16_t nCell = *(uint16_t *) (file + 0x06);
	uint32_t offsCell = *(uint32_t *) (file + 0x08);
	uint32_t offsObj = *(uint32_t *) (file + 0x0C);
	for (unsigned int i = 0; i < nCell; i++) {
		const unsigned char *cellInfo = file + offsCell + i * 0x6;
		uint16_t objIndex = *(uint16_t *) (cellInfo + 0x2);
		uint16_t nObj = *(uint16_t *) (cellInfo + 0x4);

		unsigned int thisCellObjOffset = offsObj + objIndex * 0xC;
		const unsigned char *cellObj = file + thisCellObjOffset;
		for (unsigned int j = 0; j < nObj; j++) {
			const unsigned char *thisObj = cellObj + j * 0xC;
			const uint16_t *attr = (const uint16_t *) thisObj;
			uint16_t attr0 = attr[0];
			
			if (attr0 & 0x2000) depth = 8;
		}
	}

	return depth;
}

static int combo2dBncdGetMappingMode(const unsigned char *file) {
	uint32_t mappingShift = *(uint32_t *) (file + 0x18);
	if (mappingShift > 3) return -1;

	const int mappings[] = {
		GX_OBJVRAMMODE_CHAR_1D_32K,
		GX_OBJVRAMMODE_CHAR_1D_64K,
		GX_OBJVRAMMODE_CHAR_1D_128K,
		GX_OBJVRAMMODE_CHAR_1D_256K
	};
	return mappings[mappingShift];
}

int combo2dIsValidBncd(const unsigned char *file, unsigned int size) {
	if (size < 0x1C) return 0; // size of header
	if (memcmp(file, "JNCD", 4) != 0) return 0;

	uint16_t ver = *(uint16_t *) (file + 0x04);
	uint16_t nCell = *(uint16_t *) (file + 0x06);
	uint32_t offsCell = *(uint32_t *) (file + 0x08);
	uint32_t offsObj = *(uint32_t *) (file + 0x0C);
	uint32_t offsChar = *(uint32_t *) (file + 0x10);
	uint32_t sizeChar = *(uint32_t *) (file + 0x14);
	uint32_t mappingShift = *(uint32_t *) (file + 0x18);

	if (offsCell > size) return 0;
	if ((offsCell + nCell * 0x6) > size) return 0;
	if (offsObj > size) return 0;
	if (offsChar > size) return 0;
	if ((offsChar + sizeChar) > size) return 0;
	if (mappingShift > 3) return 0;

	//verify cell and OBJ data
	for (unsigned i = 0; i < nCell; i++) {
		const unsigned char *cellInfo = file + offsCell + i * 0x6;
		uint16_t objIndex = *(uint16_t *) (cellInfo + 0x2);
		uint16_t nObj = *(uint16_t *) (cellInfo + 0x4);

		unsigned int thisCellObjOffset = offsObj + objIndex * 0xC;
		if ((thisCellObjOffset + nObj * 0xC) > size) return 0;
	}

	return 1;
}

static int combo2dIsValidAob(const unsigned char *file, unsigned int size) {
	if (!IscadIsValidFooter(file, size)) return 0;

	unsigned int agbSize, animSize, grpSize;
	const unsigned char *agb = IscadFindBlockBySignature(file, size, "AGB ", &agbSize);
	const unsigned char *anim = IscadFindBlockBySignature(file, size, "ANIM", &animSize);
	const unsigned char *grp = IscadFindBlockBySignature(file, size, "GRP ", &grpSize);
	if (agb == NULL || anim == NULL || grp == NULL) return 0;

	return 1;
}

static int combo2dIsValidGrf(const unsigned char *buffer, unsigned int size) {
	int type = GrfIsValid(buffer, size);
	if (type == GRF_TYPE_INVALID) return 0;

	unsigned int palSize, gfxSize, scrSize, headerSize;
	unsigned char *gfx = GrfReadBlockUncompressed(buffer, size, "GFX ", &gfxSize);
	unsigned char *pal = GrfReadBlockUncompressed(buffer, size, "PAL ", &palSize);
	unsigned char *scr = GrfReadBlockUncompressed(buffer, size, "MAP ", &scrSize);
	unsigned char *hdr = GrfGetHeader(buffer, size, &headerSize);

	int valid = 0;
	if (hdr == NULL || gfx == NULL || pal == NULL) goto Invalid;

	int gfxAttr = *(const uint16_t *) (hdr + 0x2);
	int scrType = *(const uint16_t *) (hdr + 0x4);
	if (gfxAttr != 4 && gfxAttr != 8) goto Invalid;
	if (scrType > 4 || (scrType != 0 && scr == NULL)) goto Invalid;

	valid = 1;
Invalid:
	if (gfx != NULL) free(gfx);
	if (pal != NULL) free(pal);
	if (scr != NULL) free(scr);
	return valid;
}

static int combo2dIsValidNce(const unsigned char *buffer, unsigned int size) {
	if (!NnsG2dIsValid(buffer, size)) return 0;
	if (memcmp(buffer, "NCOB", 4)) return 0;

	//must have CELL, CNUM, GRP, ANIM, ACTL, MODE
	unsigned int cellSize, cnumSize, grpSize, animSize, actlSize, modeSize;
	unsigned char *cell = NnsG2dFindBlockBySignature(buffer, size, "CELL", NNS_SIG_BE, &cellSize);
	unsigned char *cnum = NnsG2dFindBlockBySignature(buffer, size, "CNUM", NNS_SIG_BE, &cnumSize);
	unsigned char *grp  = NnsG2dFindBlockBySignature(buffer, size, "GRP ", NNS_SIG_BE, &grpSize );
	unsigned char *anim = NnsG2dFindBlockBySignature(buffer, size, "ANIM", NNS_SIG_BE, &animSize);
	unsigned char *actl = NnsG2dFindBlockBySignature(buffer, size, "ACTL", NNS_SIG_BE, &actlSize);
	unsigned char *mode = NnsG2dFindBlockBySignature(buffer, size, "MODE", NNS_SIG_BE, &modeSize);

	if (cell == NULL || cnum == NULL || grp == NULL || anim == NULL || actl == NULL || mode == NULL) return 0;

	return 1;
}

static int combo2dRead5bg(COMBO2D *combo, const unsigned char *buffer, unsigned int size);
static int combo2dRead5bgObj(COMBO2D *combo, const unsigned char *buffer, unsigned int size);
static int combo2dReadBncd(COMBO2D *combo, const unsigned char *buffer, unsigned int size);
static int combo2dReadBanner(COMBO2D *combo, const unsigned char *buffer, unsigned int size);
static int combo2dReadAob(COMBO2D *combo, const unsigned char *buffer, unsigned int size);
static int combo2dReadGrf(COMBO2D *combo, const unsigned char *buffer, unsigned int size);
static int combo2dReadMbb(COMBO2D *combo, const unsigned char *buffer, unsigned int size);
static int combo2dReadTimeAce(COMBO2D *combo, const unsigned char *buffer, unsigned int size);
static int combo2dReadNce(COMBO2D *combo, const unsigned char *buffer, unsigned int size);

static int combo2dWrite5bg(COMBO2D *combo, BSTREAM *stream);
static int combo2dWriteBncd(COMBO2D *combo, BSTREAM *stream);
static int combo2dWriteBanner(COMBO2D *combo, BSTREAM *stream);
static int combo2dWriteGrf(COMBO2D *combo, BSTREAM *stream);
static int combo2dWriteMbb(COMBO2D *combo, BSTREAM *stream);
static int combo2dWriteTimeAce(COMBO2D *combo, BSTREAM *stream);
static int combo2dWriteDataFile(COMBO2D *combo, BSTREAM *stream);

static const ObjIdEntry sFormats[] = {
	{
		FILE_TYPE_COMBO2D, COMBO2D_TYPE_5BG, "5BG",
		OBJ_ID_HEADER | OBJ_ID_SIGNATURE | OBJ_ID_CHUNKED | OBJ_ID_VALIDATED,
		combo2dIsValid5bg,
		(ObjReader) combo2dRead5bg,
		(ObjWriter) combo2dWrite5bg
	}, {
		FILE_TYPE_COMBO2D, COMBO2D_TYPE_5BG_OBJ, "5BG OBJ",
		OBJ_ID_HEADER | OBJ_ID_SIGNATURE | OBJ_ID_CHUNKED | OBJ_ID_VALIDATED,
		combo2dIsValid5bgObj,
		(ObjReader) combo2dRead5bgObj,
		NULL
	}, {
		FILE_TYPE_COMBO2D, COMBO2D_TYPE_BNCD, "BNCD",
		OBJ_ID_HEADER | OBJ_ID_SIGNATURE | OBJ_ID_VALIDATED | OBJ_ID_OFFSETS,
		combo2dIsValidBncd,
		(ObjReader) combo2dReadBncd,
		(ObjWriter) combo2dWriteBncd
	}, {
		FILE_TYPE_COMBO2D, COMBO2D_TYPE_BANNER, "Banner",
		OBJ_ID_HEADER | OBJ_ID_VALIDATED | OBJ_ID_CHECKSUM,
		combo2dIsValidBanner,
		(ObjReader) combo2dReadBanner,
		(ObjWriter) combo2dWriteBanner
	}, {
		FILE_TYPE_COMBO2D, COMBO2D_TYPE_AOB, "AOB",
		OBJ_ID_HEADER | OBJ_ID_SIGNATURE | OBJ_ID_CHUNKED | OBJ_ID_VALIDATED,
		combo2dIsValidAob,
		(ObjReader) combo2dReadAob,
		NULL
	}, {
		FILE_TYPE_COMBO2D, COMBO2D_TYPE_GRF_BG, "GRF",
		OBJ_ID_HEADER | OBJ_ID_SIGNATURE | OBJ_ID_CHUNKED | OBJ_ID_VALIDATED,
		combo2dIsValidGrf,
		(ObjReader) combo2dReadGrf,
		(ObjWriter) combo2dWriteGrf
	}, {
		FILE_TYPE_COMBO2D, COMBO2D_TYPE_MBB, "MBB",
		OBJ_ID_HEADER | OBJ_ID_VALIDATED | OBJ_ID_OFFSETS,
		combo2dIsValidMbb,
		(ObjReader) combo2dReadMbb,
		(ObjWriter) combo2dWriteMbb
	}, {
		FILE_TYPE_COMBO2D, COMBO2D_TYPE_TIMEACE, "Time Ace",
		OBJ_ID_HEADER | OBJ_ID_VALIDATED | OBJ_ID_OFFSETS,
		combo2dIsValidTimeAce,
		(ObjReader) combo2dReadTimeAce,
		(ObjWriter) combo2dWriteTimeAce
	}, {
		FILE_TYPE_COMBO2D, COMBO2D_TYPE_DATAFILE, "Data File",
		0,
		NULL,
		NULL,
		(ObjWriter) combo2dWriteDataFile
	}, {
		FILE_TYPE_COMBO2D, COMBO2D_TYPE_NCE, "NCE",
		0,
		combo2dIsValidNce,
		(ObjReader) combo2dReadNce,
		NULL  // TODO
	}
};

void combo2dRegisterFormats(void) {
	ObjRegisterType(FILE_TYPE_COMBO2D, sizeof(COMBO2D), "Combination", combo2dInit, combo2dFree);

	for (size_t i = 0; i < sizeof(sFormats) / sizeof(sFormats[0]); i++) {
		ObjRegisterFormat(&sFormats[i]);
	}
}

int combo2dIsValid(const unsigned char *file, unsigned int size) {
	int fmt = COMBO2D_TYPE_INVALID;
	ObjIdentifyExByType(file, size, FILE_TYPE_COMBO2D, &fmt);
	return fmt;
}

int combo2dReadTimeAce(COMBO2D *combo, const unsigned char *buffer, unsigned int size) {
	//add palette
	NCLR *nclr = (NCLR *) ObjAlloc(FILE_TYPE_PALETTE, 0);
	nclr->nColors = 256;
	nclr->extPalette = 0;
	nclr->nBits = 4;
	nclr->colors = (COLOR *) calloc(256, sizeof(COLOR));
	memcpy(nclr->colors, buffer + 4, 512);
	combo2dLink(combo, &nclr->header);

	//add character
	NCGR *ncgr = (NCGR *) ObjAlloc(FILE_TYPE_CHARACTER, 0);
	ncgr->nTiles = *(int *) (buffer + 0xA08);
	ncgr->mappingMode = GX_OBJVRAMMODE_CHAR_2D;
	ncgr->nBits = *(int *) buffer == 0 ? 4 : 8;
	ncgr->tilesX = ChrGuessWidth(ncgr->nTiles);
	ncgr->tilesY = ncgr->nTiles / ncgr->tilesX;
	ChrReadChars(ncgr, buffer + 0xA0C);
	combo2dLink(combo, &ncgr->header);

	//add screen
	NSCR *nscr = (NSCR *) ObjAlloc(FILE_TYPE_SCREEN, 0);
	nscr->tilesX = 256 / 8;
	nscr->tilesY = 256 / 8;
	nscr->dataSize = nscr->tilesX * nscr->tilesY * 2;
	nscr->data = (uint16_t *) calloc(nscr->dataSize, 1);
	memcpy(nscr->data, buffer + 0x208, nscr->dataSize);
	ScrComputeHighestCharacter(nscr);
	combo2dLink(combo, &nscr->header);

	return 0;
}

int combo2dReadBncd(COMBO2D *combo, const unsigned char *buffer, unsigned int size) {
	uint16_t ver = *(uint16_t *) (buffer + 0x04);
	uint16_t nCell = *(uint16_t *) (buffer + 0x06);
	uint32_t offsCell = *(uint32_t *) (buffer + 0x08);
	uint32_t offsObj = *(uint32_t *) (buffer + 0x0C);
	uint32_t offsChar = *(uint32_t *) (buffer + 0x10);
	uint32_t sizeChar = *(uint32_t *) (buffer + 0x14);

	NCGR *ncgr = (NCGR *) ObjAlloc(FILE_TYPE_CHARACTER, 0);
	NCER *ncer = (NCER *) ObjAlloc(FILE_TYPE_CELL, 0);

	int depth = combo2dBncdGetBitDepth(buffer);
	int mappingMode = combo2dBncdGetMappingMode(buffer);

	NCER_CELL *cells = (NCER_CELL *) calloc(nCell, sizeof(NCER_CELL));

	const unsigned char *objData = buffer + offsObj;

	unsigned int i;
	for (i = 0; i < nCell; i++) {
		const unsigned char *cellInfo = buffer + offsCell + i * 0x6;
		uint16_t objIndex = *(uint16_t *) (cellInfo + 0x2);
		uint16_t nObj = *(uint16_t *) (cellInfo + 0x4);
		const unsigned char *cellObj = objData + objIndex * 0xC;

		NCER_CELL *cell = cells + i;
		CellInitBankCell(ncer, cell, nObj);
		cell->maxX = cell->minX + *(uint8_t *) (cellInfo + 0x0);
		cell->maxY = cell->minY + *(uint8_t *) (cellInfo + 0x1);
		for (unsigned int j = 0; j < nObj; j++) {
			const unsigned char *thisObj = cellObj + j * 0xC;
			memcpy(cell->attr + j * 3, thisObj, 6);

			//OBJ character name must be relocated
			uint16_t attr2 = cell->attr[j * 3 + 2];
			cell->attr[j * 3 + 2] = (attr2 & ~0x3FF) | (*(uint16_t *) (thisObj + 0x8) & 0x3FF);
		}
	}

	//init graphics
	unsigned int nTiles = sizeChar / (8 * depth);
	ncgr->nBits = depth;
	ncgr->mappingMode = mappingMode;
	ncgr->nTiles = nTiles;
	ncgr->tilesX = ChrGuessWidth(nTiles);
	ncgr->tilesY = nTiles / ncgr->tilesX;
	ChrReadChars(ncgr, buffer + offsChar);

	//init cells
	ncer->nCells = 0;
	ncer->mappingMode = mappingMode;
	ncer->nCells = nCell;
	ncer->cells = cells;

	combo2dLink(combo, &ncgr->header);
	combo2dLink(combo, &ncer->header);
	return 0;
}

int combo2dRead5bg(COMBO2D *combo, const unsigned char *buffer, unsigned int size) {
	const unsigned char *palt = NnsG2dFindBlockBySignature(buffer, size, "PALT", NNS_SIG_BE, NULL);
	const unsigned char *bgdt = NnsG2dFindBlockBySignature(buffer, size, "BGDT", NNS_SIG_BE, NULL);
	const unsigned char *dfpl = NnsG2dFindBlockBySignature(buffer, size, "DFPL", NNS_SIG_BE, NULL);

	int nColors = *(uint32_t *) (palt + 0x00);

	uint32_t bgAttr = *(const uint32_t *) (bgdt + 0x00);
	unsigned int scrSize = *(const uint32_t *) (bgdt + 0x04);
	unsigned int charSize = *(const uint32_t *) (bgdt + 0x10);
	int charOffset = 0x14 + scrSize;

	BgdtScreenFormat fmt = (BgdtScreenFormat) (bgAttr & 0xFF);
	int isBitmap = 0, nBits = 4;
	int screenFormat = 0, screenColorMode = 0;
	switch (fmt) {
		case BGDT_SCREENFORMAT_TEXT_16x16:
			screenFormat = SCREENFORMAT_TEXT;
			screenColorMode = SCREENCOLORMODE_16x16;
			break;
		case BGDT_SCREENFORMAT_TEXT_256x1:
			screenFormat = SCREENFORMAT_TEXT;
			screenColorMode = SCREENCOLORMODE_256x1;
			break;
		case BGDT_SCREENFORMAT_AFFINE_256x1:
			screenFormat = SCREENFORMAT_AFFINE;
			screenColorMode = SCREENCOLORMODE_256x1;
			break;
		case BGDT_SCREENFORMAT_BITMAP_256x1:
		case BGDT_SCREENFORMAT_BITMAP_LARGE_256x1:
			isBitmap = 1;
			screenFormat = 0;
			screenColorMode = SCREENCOLORMODE_256x1;
			break;
		default:
			break;
	}

	if (screenColorMode == SCREENCOLORMODE_16x16) nBits = 4;
	else nBits = 8;

	unsigned int scrUnit = (bgAttr >> 16) & 0xFF;

	unsigned int nCharsX = *(const uint16_t *) (bgdt + 0xC);
	unsigned int nCharsY = *(const uint16_t *) (bgdt + 0xE);
	unsigned int sizeChar = 8 * nBits;
	if (!isBitmap) {
		//dimensions may overestimate real graphics space. Optpix handles this by reserving
		//space. We'll just truncate.
		unsigned int nChars = charSize / sizeChar;
		if (nCharsX * nCharsY != nChars) {
			if (nCharsX == 0 || (nChars % nCharsX) != 0) nCharsX = ChrGuessWidth(nChars);

			nCharsY = nChars / nCharsX;
		}
	}

	unsigned int scrX = *(const uint16_t *) (bgdt + 0x8);
	unsigned int scrY = *(const uint16_t *) (bgdt + 0xA);
	unsigned int scrDataSize = scrX * scrY * 2;

	//addpalette
	NCLR *nclr = (NCLR *) ObjAlloc(FILE_TYPE_PALETTE, 0);
	nclr->nColors = nColors;
	nclr->extPalette = 0;
	nclr->nBits = nBits;
	nclr->colors = (COLOR *) calloc(nclr->nColors, sizeof(COLOR));
	memcpy(nclr->colors, palt + 0x4, nColors * sizeof(COLOR));
	combo2dLink(combo, &nclr->header);

	//add character
	NCGR *ncgr = (NCGR *) ObjAlloc(FILE_TYPE_CHARACTER, 0);
	ncgr->nTiles = nCharsX * nCharsY;
	ncgr->tilesX = nCharsX;
	ncgr->tilesY = nCharsY;
	ncgr->nBits = nBits;
	ncgr->bitmap = isBitmap;
	ncgr->mappingMode = GX_OBJVRAMMODE_CHAR_1D_32K;
	ChrReadGraphics(ncgr, bgdt + charOffset);
	combo2dLink(combo, &ncgr->header);

	if (!isBitmap) {
		//add screen (only if not bitmap mode BG)
		NSCR *nscr = (NSCR *) ObjAlloc(FILE_TYPE_SCREEN, 0);
		nscr->colorMode = screenColorMode;
		nscr->fmt = screenFormat;
		nscr->tilesX = scrX;
		nscr->tilesY = scrY;
		nscr->dataSize = scrDataSize;
		nscr->data = (uint16_t *) calloc(scrX * scrY, sizeof(uint16_t));

		for (unsigned int i = 0; i < scrX * scrY; i++) {
			const unsigned char *tileSrc = bgdt + 0x14 + i * scrUnit;
			
			//decode screen data
			unsigned int charName = 0, flipMode = 0, pltt = 0;
			switch (scrUnit) {
				case 0: break;
				case 1: charName = *(const uint8_t *) (tileSrc + 0x0); break;
				case 2:
				{
					uint16_t lo = *(const uint16_t *) tileSrc;
					charName = (lo >>  0) & 0x03FF;
					flipMode = (lo >> 10) & 0x0003;
					pltt     = (lo >> 12) & 0x000F;
					break;
				}
				case 4:
				case 6:
				case 8:
				case 10:
				{
					uint32_t lo = *(const uint32_t *) tileSrc;
					charName = (lo >>  0) & 0xFFFF;
					flipMode = (lo >> 26) & 0x0003;
					pltt     = (lo >> 28) & 0x000F;
					break;
				}
			}
			nscr->data[i] = (charName & 0x03FF) | ((pltt & 0xF) << 12) | ((flipMode & 0x3) << 10);

		}

		ScrComputeHighestCharacter(nscr);
		combo2dLink(combo, &nscr->header);
	}

	return 0;
}

int combo2dRead5bgObj(COMBO2D *combo, const unsigned char *buffer, unsigned int size) {
	const unsigned char *palt = NnsG2dFindBlockBySignature(buffer, size, "PALT", NNS_SIG_BE, NULL);
	const unsigned char *objd = NnsG2dFindBlockBySignature(buffer, size, "OBJD", NNS_SIG_BE, NULL);
	const unsigned char *dfpl = NnsG2dFindBlockBySignature(buffer, size, "DFPL", NNS_SIG_BE, NULL);

	int nBits = dfpl == NULL ? 8 : 4; //8-bit if no DFPL present
	int nColors = *(uint32_t *) (palt + 0x00);

	uint32_t objParam = *(const uint32_t *) (objd + 0x00);
	uint32_t charSize = *(const uint32_t *) (objd + 0x14);
	int nObjX = *(const uint16_t *) (objd + 0x10);
	int nObjY = *(const uint16_t *) (objd + 0x12);

	int objShape = (objParam >> 10) & 0x3;
	int objSize = (objParam >> 8) & 0x3;
	int objWidth, objHeight;
	CellGetObjDimensions(objShape, objSize, &objWidth, &objHeight);
	objWidth /= 8;
	objHeight /= 8;

	int chrWidth = nObjX * objWidth;
	int chrHeight = nObjY * objHeight;
	int nObj = nObjX * nObjY;
	int charOffset = 0x18 + 4 * nObj;

	//get size of character data
	int nCharsX, nCharsY;
	if (charSize != 0) {
		//guess size
		int nChars = charSize / (nBits * 8);
		nCharsX = ChrGuessWidth(nChars);
		nCharsY = nChars / nCharsX;
	} else {
		//size is same as indicated by the image dimension
		nCharsX = chrWidth;
		nCharsY = chrHeight;
	}
	int nChars = nCharsX * nCharsY;

	const uint32_t *extAttr = (const uint32_t *) (objd + 0x18);

	//create attribute and character data. The format stores character data 1D mapped.
	uint16_t *cellAttr = (uint16_t *) calloc(nObj, 3 * sizeof(uint16_t));
	unsigned char *charAttr = (unsigned char *) calloc(nChars, 1);
	if (dfpl != NULL) {
		//write attribute data (stored per-OBJ)
		for (int i = 0; i < nChars / (objWidth * objHeight); i++) {
			int pltt = (dfpl + 4)[i];
			for (int j = 0; j < objWidth * objHeight; j++) {
				charAttr[i * objWidth * objHeight + j] = pltt;
			}
		}
	}

	for (int y = 0; y < nObjY; y++) {
		for (int x = 0; x < nObjX; x++) {
			uint32_t thisAttr = extAttr[x + y * nObjX];
			unsigned int charName = thisAttr & 0x0000FFFF;
			int mtxno  = (thisAttr >> 16) & 0x1F;
			int hFlip  = (thisAttr >> 21) & 0x01;
			int vFlip  = (thisAttr >> 22) & 0x01;
			int affine = (thisAttr >> 23) & 0x01;
			int dsize  = (thisAttr >> 24) & 0x01;
			int prio   = (thisAttr >> 25) & 0x03;
			int mosaic = (thisAttr >> 27) & 0x01;
			int plttno = (thisAttr >> 28) & 0x0F;

			int objX = x * objWidth * 8 - 256;
			int objY = y * objHeight * 8 - 128;
			if (affine && dsize) {
				//adjust position to fit into grid when double size affine is enabled
				objX -= objWidth * 8 / 2;
				objY -= objHeight * 8 / 2;
			}

			uint16_t *obj = cellAttr + 3 * (x + y * nObjX);
			obj[0] = (objY & 0x00FF) | (objShape << 14) | ((nBits == 8) << 13) | (affine << 8) | (dsize << 9) | (mosaic << 12);
			obj[1] = (objX & 0x01FF) | (objSize << 14) | (hFlip << 12) | (vFlip << 13) | (mtxno << 9);
			obj[2] = (charName & 0x03FF) | (prio << 10) | (plttno << 12);
		}
	}

	//addpalette
	NCLR *nclr = (NCLR *) ObjAlloc(FILE_TYPE_PALETTE, 0);
	nclr->nColors = nColors;
	nclr->extPalette = 0;
	nclr->nBits = 4;
	nclr->colors = (COLOR *) calloc(nclr->nColors, sizeof(COLOR));
	memcpy(nclr->colors, palt + 0x4, nColors * sizeof(COLOR));
	combo2dLink(combo, &nclr->header);

	//add character
	NCGR *ncgr = (NCGR *) ObjAlloc(FILE_TYPE_CHARACTER, 0);
	ncgr->nTiles = nChars;
	ncgr->tilesX = nCharsX;
	ncgr->tilesY = nCharsY;
	ncgr->nBits = nBits;
	ncgr->mappingMode = GX_OBJVRAMMODE_CHAR_1D_32K;
	ncgr->attr = charAttr;
	ChrReadChars(ncgr, objd + charOffset);
	combo2dLink(combo, &ncgr->header);

	NCER *ncer = (NCER *) ObjAlloc(FILE_TYPE_CELL, 0);
	ncer->cells = (NCER_CELL *) calloc(1, sizeof(NCER_CELL));
	ncer->nCells = 1;
	ncer->mappingMode = GX_OBJVRAMMODE_CHAR_1D_32K;
	ncer->cells[0].nAttribs = nObj;
	ncer->cells[0].attr = cellAttr;
	combo2dLink(combo, &ncer->header);

	return OBJ_STATUS_SUCCESS;
}

int combo2dReadBanner(COMBO2D *combo, const unsigned char *buffer, unsigned int size) {
	BANNER_INFO *info = (BANNER_INFO *) calloc(1, sizeof(BANNER_INFO));
	combo->extraData = (void *) info;
	info->version = *(unsigned short *) buffer;
	memcpy(info->titleJp, buffer + 0x240, 0x600);
	if (info->version >= 2) memcpy(info->titleCn, buffer + 0x840, 0x100);
	if (info->version >= 3) memcpy(info->titleHn, buffer + 0x940, 0x100);

	//add palette
	NCLR *nclr = (NCLR *) ObjAlloc(FILE_TYPE_PALETTE, 0);
	nclr->nColors = 16;
	nclr->extPalette = 0;
	nclr->nBits = 4;
	nclr->colors = (COLOR *) calloc(16, sizeof(COLOR));
	memcpy(nclr->colors, buffer + 0x220, 32);
	combo2dLink(combo, &nclr->header);

	//add character
	NCGR *ncgr = (NCGR *) ObjAlloc(FILE_TYPE_CHARACTER, 0);
	ncgr->nTiles = 16;
	ncgr->tilesX = 4;
	ncgr->tilesY = 4;
	ncgr->nBits = 4;
	ncgr->mappingMode = GX_OBJVRAMMODE_CHAR_1D_32K;
	ChrReadChars(ncgr, buffer + 0x20);
	combo2dLink(combo, &ncgr->header);

	return 0;
}

int combo2dReadMbb(COMBO2D *combo, const unsigned char *buffer, unsigned int size) {
	MBBCOMBO *mbbInfo = (MBBCOMBO *) calloc(1, sizeof(MBBCOMBO));
	combo->extraData = mbbInfo;
	mbbInfo->screenBitmap = 0;

	uint32_t palofs = *(uint32_t *) (buffer + 0x00);
	uint32_t chrofs = *(uint32_t *) (buffer + 0x04);
	uint32_t charSize = *(uint16_t *) (buffer + 0x60);
	uint32_t *scrofs = (uint32_t *) (buffer + 0x08);

	int nBits = (((unsigned char) buffer[0x59]) == 0x80) ? 8 : 4;
	int nChars = (charSize * 0x20) / (8 * nBits);

	//add palette
	NCLR *nclr = (NCLR *) ObjAlloc(FILE_TYPE_PALETTE, 0);
	nclr->nColors = 256;
	nclr->extPalette = 0;
	nclr->nBits = nBits;
	nclr->colors = (COLOR *) calloc(nclr->nColors, sizeof(COLOR));
	memcpy(nclr->colors, buffer + palofs, nclr->nColors * sizeof(COLOR));
	combo2dLink(combo, &nclr->header);

	//add character
	NCGR *ncgr = (NCGR *) ObjAlloc(FILE_TYPE_CHARACTER, 0);
	ncgr->nBits = nBits;
	ncgr->nTiles = nChars;
	ncgr->tilesX = ChrGuessWidth(ncgr->nTiles);
	ncgr->tilesY = ncgr->nTiles / ncgr->tilesX;
	ncgr->mappingMode = GX_OBJVRAMMODE_CHAR_1D_32K;
	ChrReadChars(ncgr, buffer + chrofs);
	combo2dLink(combo, &ncgr->header);

	//add screen
	for (int i = 0; i < 4; i++) {
		uint32_t scrnofs = scrofs[i];
		if (scrnofs == 0) continue;

		int scrWidth = *(uint16_t *) (buffer + 0x18 + i * 0x10 + 0x8);
		int scrHeight = *(uint16_t *) (buffer + 0x18 + i * 0x10 + 0xA);
		int scrDataSize = (scrWidth / 8) * (scrHeight / 8) * 2;

		//add screen
		NSCR *nscr = (NSCR *) ObjAlloc(FILE_TYPE_SCREEN, 0);
		nscr->tilesX = scrWidth / 8;
		nscr->tilesY = scrHeight / 8;
		nscr->dataSize = scrDataSize;
		nscr->data = (uint16_t *) calloc(scrDataSize, 1);
		memcpy(nscr->data, buffer + scrnofs, scrDataSize);
		ScrComputeHighestCharacter(nscr);
		combo2dLink(combo, &nscr->header);

		mbbInfo->screenBitmap |= (1 << i);
	}

	return 0;
}

static int combo2dReadAob(COMBO2D *combo, const unsigned char *buffer, unsigned int size) {
	unsigned int agbSize, animSize, achrSize, objSize, grpSize, cmntSize, anmcSize, p2dmSize, ccamSize, linkSize;
	unsigned char *agb = IscadFindBlockBySignature(buffer, size, "AGB ", &agbSize);  // read
	unsigned char *anim = IscadFindBlockBySignature(buffer, size, "ANIM", &animSize);
	unsigned char *achr = IscadFindBlockBySignature(buffer, size, "ACHR", &achrSize);
	unsigned char *obj = IscadFindBlockBySignature(buffer, size, "OBJ ", &objSize);
	unsigned char *grp = IscadFindBlockBySignature(buffer, size, "GRP ", &grpSize);
	unsigned char *cmnt = IscadFindBlockBySignature(buffer, size, "CMNT", &cmntSize); // read
	unsigned char *anmc = IscadFindBlockBySignature(buffer, size, "ANMC", &anmcSize); // read
	unsigned char *p2dm = IscadFindBlockBySignature(buffer, size, "2DM ", &p2dmSize); // read
	unsigned char *ccam = IscadFindBlockBySignature(buffer, size, "CCAM", &ccamSize);
	unsigned char *link = IscadFindBlockBySignature(buffer, size, "LINK", &linkSize); // read

	/*
	TODO: handling character compressed animation mode
		byte 0 of CCAM will be set nonzero, and an ACHR block will be present with 1D compressed character data
		OBJ block may be present
	*/

	int mappingMode = GX_OBJVRAMMODE_CHAR_1D_32K;
	if (p2dm != NULL && p2dmSize > 0 && *p2dm) mappingMode = GX_OBJVRAMMODE_CHAR_2D;

	unsigned int nObjEntry = *(const unsigned char *) (agb + 0x0);

	NCER *ncer = (NCER *) ObjAlloc(FILE_TYPE_CELL, 0);
	ncer->mappingMode = mappingMode;
	ncer->nCells = nObjEntry;
	ncer->cells = (NCER_CELL *) calloc(ncer->nCells, sizeof(NCER_CELL));
	if (cmnt != NULL) {
		unsigned int commentLength = cmnt[1];
		ncer->header.comment = calloc(commentLength + 1, 1);
		memcpy(ncer->header.comment, cmnt + 2, commentLength);
	}

	//read cell OBJ data
	const unsigned char *pCell = agb + 1;
	ANIM_DATA_SRT *trans = (ANIM_DATA_SRT *) calloc(nObjEntry, sizeof(ANIM_DATA_SRT));
	for (unsigned int i = 0; i < nObjEntry; i++) {
		trans[i].sx = trans[i].sy = 4096;
	}

	for (unsigned int curCellCount = 0; curCellCount < nObjEntry;) {
		uint16_t nObj = *(const uint16_t *) (pCell + 0);
		pCell += 2;

		if (nObj & 0x8000) {
			//msb=1: SRT data
			nObj &= ~0x8000;

			for (unsigned int j = 0; j < nObj; j++) {
				int deg = *(const int16_t *) (pCell + 0);
				int grad = (deg * 65536 + (deg >= 0 ? 180 : -180)) / 360;

				//TODO: support multiple transforms per cell?
				trans[curCellCount].rotZ = grad;
				trans[curCellCount].sx = (*(const int16_t *) (pCell + 2)) * 16; // 8-bit fraction -> 12-bit fraction
				trans[curCellCount].sy = (*(const int16_t *) (pCell + 4)) * 16; // 8-bit fraction -> 12-bit fraction
				pCell += 0x6;
			}
		} else {
			//msb=0: OBJ data
			int cellI = curCellCount;

			ncer->cells[cellI].nAttribs = nObj;
			ncer->cells[cellI].attr = (uint16_t *) calloc(nObj, 6);

			for (unsigned int j = 0; j < nObj; j++) {
				memcpy(ncer->cells[cellI].attr + j * 3, pCell, 6);

				pCell += 0x6;
			}
			curCellCount++;
		}

	}

	NANR *nanr = (NANR *) ObjAlloc(FILE_TYPE_NANR, 0);

	//read animation sequences
	unsigned int nSeq = *(anim++);
	
	nanr->nSequences = nSeq;
	nanr->sequences = (NANR_SEQUENCE *) calloc(nanr->nSequences, sizeof(NANR_SEQUENCE));

	for (unsigned int i = 0; i < nSeq; i++) {
		//sequence properties
		NANR_SEQUENCE *seq = &nanr->sequences[i];
		int offsX = *(const int16_t *) (anim + 0x0);
		int offsY = *(const int16_t *) (anim + 0x2);
		unsigned int nFrame = *(const uint8_t *) (anim + 0x4);
		anim += 0x5;

		seq->startFrameIndex = 0;
		seq->type = (NANR_SEQ_TYPE_CELL << 16) | NANR_SEQ_TYPE_INDEX_SRT;
		seq->mode = NANR_SEQ_MODE_FORWARD_LOOP;
		seq->nFrames = nFrame;
		seq->frames = (FRAME_DATA *) calloc(seq->nFrames, sizeof(FRAME_DATA));

		for (unsigned int j = 0; j < nFrame; j++) {
			unsigned int cellno = *(const uint16_t *) (anim + 0x0);
			unsigned int dur = *(const uint16_t *) (anim + 0x2);

			seq->frames[j].nFrames = dur;
			seq->frames[j].animationData = calloc(1, sizeof(ANIM_DATA_SRT));

			ANIM_DATA_SRT *pSrt = (ANIM_DATA_SRT *) seq->frames[j].animationData;
			pSrt->index = cellno;
			pSrt->px = offsX;
			pSrt->py = offsY;
			pSrt->sx = trans[cellno].sx;
			pSrt->sy = trans[cellno].sy;
			pSrt->rotZ = trans[cellno].rotZ;

			anim += 4;
		}
	}
	free(trans);

	if (anmc != NULL) {
		unsigned int commentLength = anmc[1];
		nanr->header.comment = calloc(commentLength + 1, 1);
		memcpy(nanr->header.comment, anmc + 2, commentLength);
	}

	combo2dLink(combo, &ncer->header);
	combo2dLink(combo, &nanr->header);

	if (link != NULL) {
		unsigned int linkLength = link[1];
		combo->header.fileLink = calloc(linkLength + 1, 1);
		memcpy(combo->header.fileLink, link + 2, linkLength);
	}

	return 0;
}

static int combo2dReadNce(COMBO2D *combo, const unsigned char *buffer, unsigned int size) {

	unsigned int cellSize, cnumSize, grpSize, animSize, actlSize, modeSize;
	const unsigned char *cell = NnsG2dFindBlockBySignature(buffer, size, "CELL", NNS_SIG_BE, &cellSize);
	const unsigned char *cnum = NnsG2dFindBlockBySignature(buffer, size, "CNUM", NNS_SIG_BE, &cnumSize);
	const unsigned char *grp  = NnsG2dFindBlockBySignature(buffer, size, "GRP ", NNS_SIG_BE, &grpSize );
	const unsigned char *anim = NnsG2dFindBlockBySignature(buffer, size, "ANIM", NNS_SIG_BE, &animSize);
	const unsigned char *actl = NnsG2dFindBlockBySignature(buffer, size, "ACTL", NNS_SIG_BE, &actlSize);
	const unsigned char *mode = NnsG2dFindBlockBySignature(buffer, size, "MODE", NNS_SIG_BE, &modeSize);

	//objects out: NCER, NANR
	NCER *ncer = ObjAlloc(FILE_TYPE_CELL, 0);
	NANR *nanr = ObjAlloc(FILE_TYPE_NANR, 0);

	unsigned int nCell = *(const uint32_t *) (cell + 0x0);
	const unsigned char *cellData = cell + 0x4;
	const unsigned char *cnumData = cnum + 0x4;

	ncer->nCells = nCell;
	ncer->cells = (NCER_CELL *) calloc(nCell, sizeof(NCER_CELL));
	for (unsigned int i = 0; i < nCell; i++) {
		NCER_CELL *cell = &ncer->cells[i];
		unsigned int nObj = *(const uint32_t *) cellData;

		cellData += 4;
		cnumData += 4;

		cell->nAttribs = nObj;
		cell->attr = (uint16_t *) calloc(nObj, 3 * sizeof(uint16_t));
		cell->exCharNames = (uint32_t *) calloc(nObj, sizeof(uint32_t));

		for (unsigned int j = 0; j < nObj; j++) {
			uint32_t exCharName = *(const uint32_t *) (cnumData);
			int x = *(const int16_t *) (cellData + 0x00);
			int y = *(const int16_t *) (cellData + 0x02);
			unsigned int affine = (*(const uint8_t  *) (cellData + 0x04)) & 0x01;
			unsigned int aparam = (*(const uint8_t  *) (cellData + 0x05)) & 0x1F;
			unsigned int hflip  = (*(const uint8_t  *) (cellData + 0x06)) & 0x01;
			unsigned int vflip  = (*(const uint8_t  *) (cellData + 0x07)) & 0x01;
			unsigned int dbsize = (*(const uint8_t  *) (cellData + 0x08)) & 0x01;
			unsigned int mode   = (*(const uint8_t  *) (cellData + 0x09)) & 0x03;
			unsigned int mosaic = (*(const uint8_t  *) (cellData + 0x0A)) & 0x01;
			unsigned int depth  = (*(const uint8_t  *) (cellData + 0x0B)) & 0x01;
			unsigned int shape  = (*(const uint8_t  *) (cellData + 0x0C)) & 0x03;
			unsigned int size   = (*(const uint8_t  *) (cellData + 0x0D)) & 0x03;
			unsigned int prio   = (*(const uint8_t  *) (cellData + 0x0E)) & 0x03;
			unsigned int pltt   = (*(const uint8_t  *) (cellData + 0x0F)) & 0x0F;
			unsigned int chname = (*(const uint16_t *) (cellData + 0x10));

			chname = exCharName;

			uint16_t *p = &cell->attr[j * 3];
			p[0] = (y & 0x00FF) | (affine << 8) | (dbsize << 9) | (mode << 10) | (mosaic << 12) | (depth << 13) | (shape << 14);
			p[1] = (x & 0x01FF) | (hflip << 12) | (vflip << 13) | (aparam << 9) | (size << 14);
			p[2] = (chname & 0x03FF) | (prio << 10) | (pltt << 12);
			cell->exCharNames[j] = chname;

			cellData += 0x14;
			cnumData += 0x04;
		}
	}

	nanr->nSequences = 0;

	combo2dLink(combo, &ncer->header);
	combo2dLink(combo, &nanr->header);

	return OBJ_STATUS_SUCCESS;
}

static int combo2dReadGrf(COMBO2D *combo, const unsigned char *buffer, unsigned int size) {
	//int type = GrfIsValid(buffer, size);

	unsigned int palSize, gfxSize, scrSize, objSize, anmSize, headerSize;
	unsigned char *gfx = GrfReadBlockUncompressed(buffer, size, "GFX ", &gfxSize);
	unsigned char *pal = GrfReadBlockUncompressed(buffer, size, "PAL ", &palSize);
	unsigned char *scr = GrfReadBlockUncompressed(buffer, size, "MAP ", &scrSize);
	unsigned char *obj = GrfReadBlockUncompressed(buffer, size, "CELL", &objSize);
	unsigned char *anm = GrfReadBlockUncompressed(buffer, size, "ANIM", &anmSize);
	unsigned char *hdr = GrfGetHeader(buffer, size, &headerSize);

	int gfxAttr = *(const uint16_t *) (hdr + 0x2);
	int scrType = *(const uint16_t *) (hdr + 0x4);
	uint16_t flags = *(const uint16_t *) (hdr + 0xE);
	unsigned int width = *(const uint32_t *) (hdr + 0x10);
	unsigned int height = *(const uint32_t *) (hdr + 0x14);

	unsigned int sizeChar = 8 * gfxAttr;

	NCLR *nclr = (NCLR *) ObjAlloc(FILE_TYPE_PALETTE, 0);
	nclr->nBits = gfxAttr;
	nclr->nColors = palSize / sizeof(COLOR);
	nclr->colors = (COLOR *) calloc(nclr->nColors, sizeof(COLOR));
	memcpy(nclr->colors, pal, nclr->nColors * sizeof(COLOR));

	NCGR *ncgr = (NCGR *) ObjAlloc(FILE_TYPE_CHARACTER, 0);
	ncgr->nBits = gfxAttr;
	ncgr->nTiles = gfxSize / sizeChar;
	ncgr->tilesX = ChrGuessWidth(ncgr->nTiles);
	ncgr->tilesY = ncgr->nTiles / ncgr->tilesX;
	ChrReadGraphics(ncgr, gfx);

	if (scrType != 0) {
		NSCR *nscr = (NSCR *) ObjAlloc(FILE_TYPE_SCREEN, 0);
		nscr->tilesX = width / 8;
		nscr->tilesY = height / 8;
		nscr->dataSize = nscr->tilesX * nscr->tilesY * sizeof(uint16_t);
		nscr->data = (uint16_t *) calloc(nscr->dataSize, 1);

		switch (scrType) {
			case 1: nscr->colorMode = SCREENCOLORMODE_16x16;  nscr->fmt = SCREENFORMAT_TEXT;      break; // text
			case 2: nscr->colorMode = SCREENCOLORMODE_256x1;  nscr->fmt = SCREENFORMAT_TEXT;      break; // text
			case 3: nscr->colorMode = SCREENCOLORMODE_256x1;  nscr->fmt = SCREENFORMAT_AFFINE;    break; // affine
			case 4: nscr->colorMode = SCREENCOLORMODE_256x16; nscr->fmt = SCREENFORMAT_AFFINEEXT; break; // affine extended
		}

		if (nscr->fmt == SCREENFORMAT_AFFINE) {
			//copy bytes
			for (unsigned int i = 0; i < nscr->dataSize / 2; i++) {
				nscr->data[i] = (uint16_t) scr[i];
			}
		} else {
			//copy direct
			memcpy(nscr->data, scr, nscr->dataSize);
		}
		ScrComputeHighestCharacter(nscr);

		combo2dLink(combo, &nscr->header);
	}

	//cell data?
	if ((flags >> 14) == 2 && obj != NULL) {
		NCER *ncer = (NCER *) ObjAlloc(FILE_TYPE_CELL, 0);

		int nCell = *(const uint16_t *) (obj + 0x2);
		int mapping = *(const uint16_t *) (obj + 0x0);
		const uint32_t *ofsTbl = (const uint32_t *) (obj + 0x4);

		switch (mapping) {
			case 0: ncer->mappingMode = GX_OBJVRAMMODE_CHAR_1D_32K;  break;
			case 1: ncer->mappingMode = GX_OBJVRAMMODE_CHAR_1D_64K;  break;
			case 2: ncer->mappingMode = GX_OBJVRAMMODE_CHAR_1D_128K; break;
			case 3: ncer->mappingMode = GX_OBJVRAMMODE_CHAR_1D_256K; break;
			case 4: ncer->mappingMode = GX_OBJVRAMMODE_CHAR_2D;      break;
		}
		ncer->nCells = nCell;

		ncer->cells = (NCER_CELL *) calloc(nCell, sizeof(NCER_CELL));
		for (int i = 0; i < nCell; i++) {
			NCER_CELL *cell = &ncer->cells[i];
			const unsigned char *cellData = obj + ofsTbl[i];

			cell->nAttribs = *(const uint16_t *) (cellData + 0x0);
			cell->minX = *(const int16_t *) (cellData + 0x2);
			cell->minY = *(const int16_t *) (cellData + 0x4);
			cell->maxX = (*(const uint16_t *) (cellData + 0x6)) + cell->minX;
			cell->maxY = (*(const uint16_t *) (cellData + 0x8)) + cell->minY;
			cell->attr = (uint16_t *) calloc(cell->nAttribs, 3 * sizeof(uint16_t));
			memcpy(cell->attr, cellData + 0xA, cell->nAttribs * 6);
		}

		combo2dLink(combo, &ncer->header);
	}

	if (anm != NULL) {
		NANR *nanr = (NANR *) ObjAlloc(FILE_TYPE_NANR, 0);

		unsigned int nSeq = *(const uint32_t *) (anm + 0x0);
		nanr->nSequences = nSeq;
		nanr->sequences = (NANR_SEQUENCE *) calloc(nanr->nSequences, sizeof(NANR_SEQUENCE));

		const uint32_t *tbl = (const uint32_t *) (anm + 0x4);
		for (int i = 0; i < nanr->nSequences; i++) {
			const unsigned char *seqData = anm + tbl[i];
			NANR_SEQUENCE *seq = &nanr->sequences[i];
			
			unsigned int nFrame = *(const uint16_t *) (seqData + 0x0);
			uint16_t flags = *(const uint16_t *) (seqData + 0x2);

			seq->type = NANR_SEQ_TYPE_INDEX_SRT | (NANR_SEQ_TYPE_CELL << 16);
			seq->nFrames = nFrame;
			seq->mode = 0;
			if (flags & (1 << 1)) {
				//backward
				if (flags & (1 << 0)) seq->mode = NANR_SEQ_MODE_BACKWARD_LOOP;
				else seq->mode = NANR_SEQ_MODE_FORWARD;
			} else {
				//forward
				if (flags & (1 << 0)) seq->mode = NANR_SEQ_MODE_FORWARD_LOOP;
				else seq->mode = NANR_SEQ_MODE_FORWARD;
			}

			int hasSrt = !(flags & (1 << 2));
			unsigned int frameSize = hasSrt ? 0xE : 0x4;
			
			seq->frames = (FRAME_DATA *) calloc(nFrame, sizeof(FRAME_DATA));
			for (unsigned int j = 0; j < nFrame; j++) {
				FRAME_DATA *frameInfo = &seq->frames[j];
				const unsigned char *frameData = seqData + 4 + (j * frameSize);

				frameInfo->pad_ = 0xBEEF;
				frameInfo->nFrames = *(const uint16_t *) (frameData + 0x0);
				frameInfo->animationData = calloc(1, sizeof(ANIM_DATA_SRT));

				ANIM_DATA_SRT *srt = (ANIM_DATA_SRT *) frameInfo->animationData;
				srt->index = *(const uint16_t *) (frameData + 0x2);
				srt->px = 0;
				srt->py = 0;
				srt->sx = 4096;
				srt->sy = 4096;
				srt->rotZ = 0;

				if (hasSrt) {
					srt->px = *(const int16_t *) (frameData + 0x4);
					srt->py = *(const int16_t *) (frameData + 0x6);
					srt->sx = *(const int16_t *) (frameData + 0x8);
					srt->sy = *(const int16_t *) (frameData + 0xA);
					srt->rotZ = *(const uint16_t *) (frameData + 0xC);
				}
			}
		}

		combo2dLink(combo, &nanr->header);
	}

	combo2dLink(combo, &nclr->header);
	combo2dLink(combo, &ncgr->header);

	if (gfx != NULL) free(gfx);
	if (pal != NULL) free(pal);
	if (scr != NULL) free(scr);
	if (obj != NULL) free(obj);
	if (anm != NULL) free(anm);
	return OBJ_STATUS_SUCCESS;
}

int combo2dRead(COMBO2D *combo, const unsigned char *buffer, unsigned int size) {
	int format = combo->header.format;

	switch (format) {
		case COMBO2D_TYPE_TIMEACE:
			return combo2dReadTimeAce(combo, buffer, size);
		case COMBO2D_TYPE_5BG:
			return combo2dRead5bg(combo, buffer, size);
		case COMBO2D_TYPE_5BG_OBJ:
			return combo2dRead5bgObj(combo, buffer, size);
		case COMBO2D_TYPE_BANNER:
			return combo2dReadBanner(combo, buffer, size);
		case COMBO2D_TYPE_MBB:
			return combo2dReadMbb(combo, buffer, size);
		case COMBO2D_TYPE_BNCD:
			return combo2dReadBncd(combo, buffer, size);
		case COMBO2D_TYPE_AOB:
			return combo2dReadAob(combo, buffer, size);
		case COMBO2D_TYPE_GRF_BG:
			return combo2dReadGrf(combo, buffer, size);
	}
	return 1;
}

static int combo2dWriteTimeAce(COMBO2D *combo, BSTREAM *stream) {
	NCLR *nclr = (NCLR *) combo2dGet(combo, FILE_TYPE_PALETTE, 0);
	NCGR *ncgr = (NCGR *) combo2dGet(combo, FILE_TYPE_CHARACTER, 0);
	NSCR *nscr = (NSCR *) combo2dGet(combo, FILE_TYPE_SCREEN, 0);
	int is8bpp = ncgr->nBits == 8;
	int dummy = 0;

	bstreamWrite(stream, &is8bpp, sizeof(is8bpp));
	bstreamWrite(stream, nclr->colors, 2 * nclr->nColors);
	bstreamWrite(stream, &dummy, sizeof(dummy));
	bstreamWrite(stream, nscr->data, nscr->dataSize);
	bstreamWrite(stream, &ncgr->nTiles, 4);

	ChrWriteChars(ncgr, stream);
	return 0;
}

static int combo2dWriteBanner(COMBO2D *combo, BSTREAM *stream) {
	NCLR *nclr = (NCLR *) combo2dGet(combo, FILE_TYPE_PALETTE, 0);
	NCGR *ncgr = (NCGR *) combo2dGet(combo, FILE_TYPE_CHARACTER, 0);

	BANNER_INFO *info = (BANNER_INFO *) combo->extraData;
	unsigned short header[16] = { 0 };
	bstreamWrite(stream, header, sizeof(header));
	ChrWriteChars(ncgr, stream);

	//write palette
	bstreamWrite(stream, nclr->colors, 32);

	//write titles
	bstreamWrite(stream, info->titleJp, 0x600);
	if (info->version >= 2) bstreamWrite(stream, info->titleCn, 0x100);
	if (info->version >= 3) bstreamWrite(stream, info->titleHn, 0x100);

	//go back and write the CRCs
	bstreamSeek(stream, 0, 0);
	header[0] = info->version;
	header[1] = ObjComputeCrc16(stream->buffer + 0x20, 0x820, 0xFFFF);
	if (info->version >= 2) header[2] = ObjComputeCrc16(stream->buffer + 0x20, 0x920, 0xFFFF);
	if (info->version >= 3) header[3] = ObjComputeCrc16(stream->buffer + 0x20, 0xA20, 0xFFFF);
	bstreamWrite(stream, header, sizeof(header));
	return 0;
}

static int combo2dWriteBncd(COMBO2D *combo, BSTREAM *stream) {
	NCGR *ncgr = (NCGR *) combo2dGet(combo, FILE_TYPE_CHARACTER, 0);
	NCER *ncer = (NCER *) combo2dGet(combo, FILE_TYPE_CELL, 0);

	//header
	unsigned char header[] = { 'J', 'N', 'C', 'D', 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };

	unsigned int nOam = 0;
	for (int i = 0; i < ncer->nCells; i++) nOam += ncer->cells[i].nAttribs;

	unsigned int offsCells = sizeof(header);
	unsigned int sizeCells = ncer->nCells * 6;
	unsigned int offsOam = (offsCells + sizeCells + 3) & ~3;
	unsigned int sizeOam = nOam * 0xC;
	unsigned int offsChars = (offsOam + sizeOam + 3) & ~3;
	unsigned int sizeChars = ncgr->nTiles * (8 * ncgr->nBits);

	unsigned int mappingShift = 0;
	switch (ncer->mappingMode) {
		case GX_OBJVRAMMODE_CHAR_1D_32K:
			mappingShift = 0; break;
		case GX_OBJVRAMMODE_CHAR_1D_64K:
			mappingShift = 1; break;
		case GX_OBJVRAMMODE_CHAR_1D_128K:
			mappingShift = 2; break;
		case GX_OBJVRAMMODE_CHAR_1D_256K:
			mappingShift = 3; break;
	}

	*(uint16_t *) (header + 0x04) = 0x0101;       // version 1.1
	*(uint16_t *) (header + 0x06) = ncer->nCells; // number of cells
	*(uint32_t *) (header + 0x08) = offsCells;    // offset to cell info
	*(uint32_t *) (header + 0x0C) = offsOam;      // offset to OAM attribute data
	*(uint32_t *) (header + 0x10) = offsChars;    // offset to OBJ character data
	*(uint32_t *) (header + 0x14) = sizeChars;    // OBJ character size
	*(uint32_t *) (header + 0x18) = mappingShift; // mapping mode

	bstreamWrite(stream, header, sizeof(header));

	//cell data
	unsigned int curObjIndex = 0;
	for (int i = 0; i < ncer->nCells; i++) {
		NCER_CELL *cell = ncer->cells + i;
		unsigned char cellData[6] = { 0 };

		*(uint8_t *) (cellData + 0x0) = cell->maxX - cell->minX;
		*(uint8_t *) (cellData + 0x1) = cell->maxY - cell->minY;
		*(uint16_t *) (cellData + 0x2) = curObjIndex;
		*(uint16_t *) (cellData + 0x4) = cell->nAttribs;
		bstreamWrite(stream, cellData, sizeof(cellData));

		curObjIndex += cell->nAttribs;
	}

	//OBJ data
	bstreamAlign(stream, 4);
	for (int i = 0; i < ncer->nCells; i++) {
		NCER_CELL *cell = ncer->cells + i;
		for (int j = 0; j < cell->nAttribs; j++) {
			GxOamAttrInfo info;
			CellDecodeOamAttributes(&info, cell, j);

			unsigned int nCharsSize = info.width * info.height / 64;
			unsigned int nCharUnits = nCharsSize;
			if (info.characterBits == 8) nCharUnits <<= 1;
			if (ncer->mappingMode == GX_OBJVRAMMODE_CHAR_1D_32K) nCharUnits >>= 0;
			if (ncer->mappingMode == GX_OBJVRAMMODE_CHAR_1D_64K) nCharUnits >>= 1;
			if (ncer->mappingMode == GX_OBJVRAMMODE_CHAR_1D_128K) nCharUnits >>= 2;
			if (ncer->mappingMode == GX_OBJVRAMMODE_CHAR_1D_256K) nCharUnits >>= 3;


			unsigned char objData[0xC] = { 0 };
			*(uint16_t *) (objData + 0x00) = cell->attr[j * 3 + 0];           // attr 0
			*(uint16_t *) (objData + 0x02) = cell->attr[j * 3 + 1];           // attr 1
			*(uint16_t *) (objData + 0x04) = cell->attr[j * 3 + 2] & ~0x3FF;  // attr 2 (sans character name)
			*(uint16_t *) (objData + 0x06) = 0;
			*(uint16_t *) (objData + 0x08) = cell->attr[j * 3 + 2] & 0x3FF;   // character name
			*(uint16_t *) (objData + 0x0A) = nCharUnits;                      // character name units

			bstreamWrite(stream, objData, sizeof(objData));
		}
	}

	//graphics data
	bstreamAlign(stream, 4);
	ChrWriteChars(ncgr, stream);
	
	return 0;
}

static int combo2dWriteDataFile(COMBO2D *combo, BSTREAM *stream) {
	//the original data is in combo->extraData->data, but has key replacements
	DATAFILECOMBO *dfc = (DATAFILECOMBO *) combo->extraData;
	char *copy = (char *) malloc(dfc->size);
	memcpy(copy, dfc->data, dfc->size);

	//process all contained objects
	for (unsigned int i = 0; i < combo->links.length; i++) {
		ObjHeader *object;
		StListGet(&combo->links, i, &object);
		int type = object->type;

		//write object
		switch (type) {
			case FILE_TYPE_PALETTE:
			{
				NCLR *nclr = (NCLR *) object;

				int palDataSize = nclr->nColors * 2;
				if (palDataSize > dfc->pltSize) palDataSize = dfc->pltSize;
				memcpy(copy + dfc->pltOffset, nclr->colors, 2 * nclr->nColors);
				break;
			}
			case FILE_TYPE_CHARACTER:
			{
				NCGR *ncgr = (NCGR *) object;

				BSTREAM chrStream;
				bstreamCreate(&chrStream, NULL, 0);
				ChrWriteChars(ncgr, &chrStream);

				bstreamTruncate(&chrStream, dfc->chrSize);
				memcpy(copy + dfc->chrOffset, chrStream.buffer, chrStream.size);
				bstreamFree(&chrStream);
				break;
			}
			case FILE_TYPE_SCREEN:
			{
				NSCR *nscr = (NSCR *) object;

				int scrDataSize = nscr->dataSize;
				if (scrDataSize > dfc->scrSize) scrDataSize = dfc->scrSize;
				memcpy(copy + dfc->scrOffset, nscr->data, scrDataSize);
				break;
			}
		}
	}

	bstreamWrite(stream, copy, dfc->size);
	free(copy);
	return 0;
}

static int combo2dGet5bgScreenSize(int width, int height, int fmt) {
	const struct {
		uint32_t size   :  2;
		uint32_t width  : 11;
		uint32_t height : 11;
		uint32_t fmt    :  8;
	} bgSizes[] = {
		{ 0,  256,  256, BGDT_SCREENFORMAT_TEXT_16x16 },
		{ 1,  512,  256, BGDT_SCREENFORMAT_TEXT_16x16 },
		{ 2,  256,  512, BGDT_SCREENFORMAT_TEXT_16x16 },
		{ 3,  512,  512, BGDT_SCREENFORMAT_TEXT_16x16 },

		{ 0,  256,  256, BGDT_SCREENFORMAT_TEXT_256x1 },
		{ 1,  512,  256, BGDT_SCREENFORMAT_TEXT_256x1 },
		{ 2,  256,  512, BGDT_SCREENFORMAT_TEXT_256x1 },
		{ 3,  512,  512, BGDT_SCREENFORMAT_TEXT_256x1 },

		{ 0,  128,  128, BGDT_SCREENFORMAT_AFFINE_256x1 },
		{ 1,  256,  256, BGDT_SCREENFORMAT_AFFINE_256x1 },
		{ 2,  512,  512, BGDT_SCREENFORMAT_AFFINE_256x1 },
		{ 3, 1024, 1024, BGDT_SCREENFORMAT_AFFINE_256x1 },

		{ 0,  128,  128, BGDT_SCREENFORMAT_BITMAP_256x1 },
		{ 1,  256,  256, BGDT_SCREENFORMAT_BITMAP_256x1 },
		{ 2,  512,  256, BGDT_SCREENFORMAT_BITMAP_256x1 },
		{ 3,  512,  512, BGDT_SCREENFORMAT_BITMAP_256x1 },

		{ 0,  512, 1024, BGDT_SCREENFORMAT_BITMAP_LARGE_256x1 },
		{ 1, 1024,  512, BGDT_SCREENFORMAT_BITMAP_LARGE_256x1 },
	};

	for (unsigned int i = 0; i < sizeof(bgSizes) / sizeof(bgSizes[0]); i++) {
		if (bgSizes[i].width == width && bgSizes[i].height == height && bgSizes[i].fmt == fmt) {
			//found
			return bgSizes[i].size;
		}
	}

	return 0xFF; // not found (free-size)
}

static int combo2dWrite5bg(COMBO2D *combo, BSTREAM *stream) {
	NCLR *nclr = (NCLR *) combo2dGet(combo, FILE_TYPE_PALETTE, 0);
	NCGR *ncgr = (NCGR *) combo2dGet(combo, FILE_TYPE_CHARACTER, 0);
	NSCR *nscr = (NSCR *) combo2dGet(combo, FILE_TYPE_SCREEN, 0);

	//screen size
	int scrWidth = ncgr->tilesX, scrHeight = ncgr->tilesY;
	if (!ncgr->bitmap) {
		//not bitmap, use BG screen dimensions
		scrWidth = nscr->tilesX;
		scrHeight = nscr->tilesY;
	}

	//get BG attributes
	uint32_t bgAttr = 0;
	BgdtScreenFormat screenType = BGDT_SCREENFORMAT_TEXT_16x16;
	if (ncgr->bitmap) {
		if (ncgr->tilesX > (512 / 8) || ncgr->tilesY > (512 / 8)) {
			screenType = BGDT_SCREENFORMAT_BITMAP_LARGE_256x1;
		} else {
			screenType = BGDT_SCREENFORMAT_BITMAP_256x1;
		}
	} else if (nscr != NULL) {
		switch (nscr->fmt) {
			case SCREENFORMAT_TEXT:
				bgAttr |= 2 << 16; // 2-byte BG screen unit
				if (nscr->colorMode == SCREENCOLORMODE_16x16) screenType = BGDT_SCREENFORMAT_TEXT_16x16;
				else screenType = BGDT_SCREENFORMAT_TEXT_256x1;
				break;
			case SCREENFORMAT_AFFINE:
				bgAttr |= 1 << 16; // 1-byte BG screen unit
				screenType = BGDT_SCREENFORMAT_AFFINE_256x1;
				break;
			case SCREENFORMAT_AFFINEEXT:
				//not allowed?
				bgAttr |= 2 << 16; // 2-byte BG screen unit
				screenType = BGDT_SCREENFORMAT_TEXT_256x1;
				break;
		}
	}
	bgAttr |= (uint32_t) screenType;
	bgAttr |= combo2dGet5bgScreenSize(scrWidth * 8, scrHeight * 8, screenType) << 8;

	NnsStream nns;
	NnsStreamCreate(&nns, "NTBG", 1, 0, NNS_TYPE_G2D, NNS_SIG_BE);

	//write PALT
	uint32_t paltHeader = nclr->nColors;
	NnsStreamStartBlock(&nns, "PALT");
	NnsStreamWrite(&nns, &paltHeader, sizeof(paltHeader));
	NnsStreamWrite(&nns, nclr->colors, nclr->nColors * sizeof(COLOR));
	NnsStreamEndBlock(&nns);

	//write BGDT
	unsigned char bgdtHeader[0x14] = { 0 };
	*(uint32_t *) (bgdtHeader + 0x00) = bgAttr;
	*(uint32_t *) (bgdtHeader + 0x04) = ncgr->bitmap ? 0 : (nscr->fmt == SCREENFORMAT_AFFINE ? nscr->dataSize / 2 : nscr->dataSize);
	*(uint16_t *) (bgdtHeader + 0x08) = scrWidth;
	*(uint16_t *) (bgdtHeader + 0x0A) = scrHeight;
	*(uint16_t *) (bgdtHeader + 0x0C) = ncgr->tilesX;
	*(uint16_t *) (bgdtHeader + 0x0E) = ncgr->tilesY;
	*(uint32_t *) (bgdtHeader + 0x10) = ncgr->nTiles * (8 * ncgr->nBits);
	NnsStreamStartBlock(&nns, "BGDT");
	NnsStreamWrite(&nns, bgdtHeader, sizeof(bgdtHeader));
	if (!ncgr->bitmap) {
		if (nscr->fmt == SCREENFORMAT_AFFINE) {
			for (unsigned int i = 0; i < nscr->dataSize / 2; i++) {
				unsigned char c = nscr->data[i] & 0xFF;
				NnsStreamWrite(&nns, &c, 1);
			}
		} else {
			NnsStreamWrite(&nns, nscr->data, nscr->dataSize);
		}
	}
	NnsStreamAlign(&nns, 4);

	//write graphics
	ChrWriteGraphics(ncgr, NnsStreamGetBlockStream(&nns));
	NnsStreamEndBlock(&nns);

	//write DFPL
	if (ncgr->nBits == 4) {
		uint32_t dfplHeader = ncgr->nTiles;

		//iterate the screen and set attributes
		uint8_t *attr = (uint8_t *) calloc(ncgr->nTiles, 1);
		if (ncgr->attr != NULL) memcpy(attr, ncgr->attr, ncgr->nTiles);
		NnsStreamStartBlock(&nns, "DFPL");
		NnsStreamWrite(&nns, &dfplHeader, sizeof(dfplHeader));
		NnsStreamWrite(&nns, attr, ncgr->nTiles);
		NnsStreamEndBlock(&nns);
		free(attr);
	}

	NnsStreamFinalize(&nns);
	NnsStreamFlushOut(&nns, stream);
	NnsStreamFree(&nns);
	return OBJ_STATUS_SUCCESS;
}

static int combo2dWriteMbb(COMBO2D *combo, BSTREAM *stream) {
	MBBCOMBO *mbbInfo = (MBBCOMBO *) combo->extraData;
	NCLR *nclr = (NCLR *) combo2dGet(combo, FILE_TYPE_PALETTE, 0);
	NCGR *ncgr = (NCGR *) combo2dGet(combo, FILE_TYPE_CHARACTER, 0);

	unsigned char header[0x74] = { 0 };
	*(uint32_t *) (header + 0x00) = sizeof(header);
	*(uint32_t *) (header + 0x04) = sizeof(header) + 0x200;
	*(uint16_t *) (header + 0x60) = ncgr->nTiles * (8 * ncgr->nBits) / 0x20;
	header[0x59] = (ncgr->nBits == 8) ? 0x80 : 0;

	//write screen offset infos
	int nScreensWritten = 0;
	uint32_t currentScreenOffset = sizeof(header) + 0x200 + ncgr->nTiles * (8 * ncgr->nBits);
	for (int i = 0; i < 4; i++) {
		if (!(mbbInfo->screenBitmap & (1 << i))) continue;

		NSCR *nscr = (NSCR *) combo2dGet(combo, FILE_TYPE_SCREEN, nScreensWritten);
		*(uint32_t *) (header + 0x08 + i * 4) = currentScreenOffset;
		*(uint16_t *) (header + 0x18 + i * 0x10 + 0x8) = nscr->tilesX * 8;
		*(uint16_t *) (header + 0x18 + i * 0x10 + 0xA) = nscr->tilesY * 8;
		currentScreenOffset += nscr->dataSize;
	}

	bstreamWrite(stream, header, sizeof(header));
	bstreamWrite(stream, nclr->colors, nclr->nColors * sizeof(COLOR));
	ChrWriteChars(ncgr, stream);

	//write screens
	nScreensWritten = 0;
	for (int i = 0; i < 4; i++) {
		if (!(mbbInfo->screenBitmap & (1 << i))) continue;
		NSCR *nscr = (NSCR *) combo2dGet(combo, FILE_TYPE_SCREEN, nScreensWritten);

		bstreamWrite(stream, nscr->data, nscr->dataSize);

		nScreensWritten++;
	}
	return 0;
}

static int combo2dWriteGrf(COMBO2D *combo, BSTREAM *stream) {
	NCLR *nclr = (NCLR *) combo2dGet(combo, FILE_TYPE_PALETTE, 0);
	NCGR *ncgr = (NCGR *) combo2dGet(combo, FILE_TYPE_CHARACTER, 0);
	NSCR *nscr = (NSCR *) combo2dGet(combo, FILE_TYPE_SCREEN, 0);
	NCER *ncer = (NCER *) combo2dGet(combo, FILE_TYPE_CELL, 0);
	NANR *nanr = (NANR *) combo2dGet(combo, FILE_TYPE_NANR, 0);

	int type = 2; // OBJ graphics
	if (nscr != NULL) {
		type = 1;
	}

	//image dimension
	int width = ncgr->tilesX * 8, height = ncgr->tilesY * 8, screenType = 0;
	if (nscr != NULL) {
		width = nscr->tilesX * 8;
		height = nscr->tilesY * 8;

		switch (nscr->fmt) {
			case SCREENFORMAT_TEXT:
				if (nscr->colorMode == SCREENCOLORMODE_16x16) screenType = 1;
				else screenType = 2;
				break;
			case SCREENFORMAT_AFFINE:
				screenType = 3;
				break;
			case SCREENFORMAT_AFFINEEXT:
				screenType = 4;
				break;
		}
	}

	unsigned int gfxSize;
	BSTREAM stmChars;
	bstreamCreate(&stmChars, NULL, 0);
	ChrWriteGraphics(ncgr, &stmChars);
	unsigned char *gfxData = bstreamToByteArray(&stmChars, &gfxSize);

	BSTREAM grf;
	GrfStreamCreate(&grf);

	unsigned char hdr[0x18] = { 0 };
	*(uint16_t *) (hdr + 0x00) = 2; // version 2
	*(uint16_t *) (hdr + 0x02) = ncgr->nBits;
	*(uint16_t *) (hdr + 0x04) = screenType;
	*(uint16_t *) (hdr + 0x08) = nclr->nColors;
	*(uint8_t *) (hdr + 0x0A) = 8; // character width
	*(uint8_t *) (hdr + 0x0B) = 8; // character height
	*(uint16_t *) (hdr + 0x0E) = type << 14;
	*(uint32_t *) (hdr + 0x10) = width;
	*(uint32_t *) (hdr + 0x14) = height;
	GrfStreamWriteBlock(&grf, "HDRX", hdr, sizeof(hdr));

	GrfStreamWriteBlockCompressedOptimal(&grf, "PAL ", nclr->colors, nclr->nColors * sizeof(COLOR));
	GrfStreamWriteBlockCompressedOptimal(&grf, "GFX ", gfxData, gfxSize);

	if (nscr != NULL) {
		if (screenType == 3) {
			unsigned char *scr = (unsigned char *) calloc(1, nscr->dataSize / 2);
			for (unsigned int i = 0; i < nscr->dataSize / 2; i++) scr[i] = (unsigned char) nscr->data[i];
			GrfStreamWriteBlockCompressedOptimal(&grf, "MAP ", scr, nscr->dataSize / 2);
			free(scr);
		} else {
			GrfStreamWriteBlockCompressedOptimal(&grf, "MAP ", nscr->data, nscr->dataSize);
		}
	}

	if (ncer != NULL) {
		BSTREAM stmCell;
		bstreamCreate(&stmCell, NULL, 0);

		int mapping = 0;
		switch (ncer->mappingMode) {
			case GX_OBJVRAMMODE_CHAR_1D_32K:  mapping = 0; break;
			case GX_OBJVRAMMODE_CHAR_1D_64K:  mapping = 1; break;
			case GX_OBJVRAMMODE_CHAR_1D_128K: mapping = 2; break;
			case GX_OBJVRAMMODE_CHAR_1D_256K: mapping = 3; break;
			case GX_OBJVRAMMODE_CHAR_2D:      mapping = 4; break;
		}

		//header
		unsigned char cellHdr[4] = { 0 };
		*(uint16_t *) (cellHdr + 0x0) = mapping;
		*(uint16_t *) (cellHdr + 0x2) = ncer->nCells;
		bstreamWrite(&stmCell, cellHdr, sizeof(cellHdr));

		//cell data
		uint32_t dummy = 0;
		for (int i = 0; i < ncer->nCells; i++) bstreamWrite(&stmCell, &dummy, sizeof(dummy));

		for (int i = 0; i < ncer->nCells; i++) {
			NCER_CELL *cell = &ncer->cells[i];

			//put cell data offset
			uint32_t offs = stmCell.size;
			*(uint32_t *) (stmCell.buffer + 4 + 4 * i) = offs;

			//put cell data
			unsigned char cellInfo[0xA] = { 0 };
			*(uint16_t *) (cellInfo + 0x0) = cell->nAttribs;
			*(int16_t  *) (cellInfo + 0x2) = cell->minX;
			*(int16_t  *) (cellInfo + 0x4) = cell->minY;
			*(uint16_t *) (cellInfo + 0x6) = cell->maxX - cell->minX;
			*(uint16_t *) (cellInfo + 0x8) = cell->maxY - cell->minY;
			bstreamWrite(&stmCell, cellInfo, sizeof(cellInfo));
			bstreamWrite(&stmCell, cell->attr, cell->nAttribs * 6);
		}

		GrfStreamWriteBlockCompressedOptimal(&grf, "CELL", stmCell.buffer, stmCell.size);
		bstreamFree(&stmCell);
	}

	if (nanr != NULL) {
		BSTREAM stmAnim;
		bstreamCreate(&stmAnim, NULL, 0);

		//header
		uint32_t nAnim32 = nanr->nSequences;
		bstreamWrite(&stmAnim, &nAnim32, sizeof(nAnim32));

		//dummy offsets
		uint32_t dummy = 0;
		for (int i = 0; i < nanr->nSequences; i++) bstreamWrite(&stmAnim, &dummy, sizeof(dummy));

		for (int i = 0; i < nanr->nSequences; i++) {
			NANR_SEQUENCE *seq = &nanr->sequences[i];
			int element = seq->type & 0xFFFF;

			//put animation data offset
			uint32_t offs = stmAnim.size;
			*(uint32_t *) (stmAnim.buffer + 4 + 4 * i) = offs;

			//put animation data
			uint16_t nFrames = seq->nFrames;
			uint16_t flags = 0;

			if (seq->mode == NANR_SEQ_MODE_FORWARD_LOOP || seq->mode == NANR_SEQ_MODE_BACKWARD_LOOP) flags |= 1 << 0;
			if (seq->mode == NANR_SEQ_MODE_BACKWARD || seq->mode == NANR_SEQ_MODE_BACKWARD_LOOP) flags |= 1 << 1;

			//check if any frame includes SRT
			int hasSrt = 0;
			for (int j = 0; j < seq->nFrames; j++) {
				ANIM_DATA_SRT frm;
				AnmGetAnimFrame(nanr, i, j, &frm, NULL);

				if (frm.px != 0 || frm.py != 0 || frm.rotZ != 0 || frm.sx != 4096 || frm.sy != 4096) {
					hasSrt = 1;
					break;
				}
			}
			if (!hasSrt) flags |= 1 << 2;
			
			bstreamWrite(&stmAnim, &nFrames, sizeof(nFrames));
			bstreamWrite(&stmAnim, &flags, sizeof(flags));

			//animation frames
			for (int j = 0; j < seq->nFrames; j++) {
				int dur;
				ANIM_DATA_SRT frm;
				AnmGetAnimFrame(nanr, i, j, &frm, &dur);
				
				//base fields
				unsigned char frameData[0xE] = { 0 };
				*(uint16_t *) (frameData + 0x0) = (uint16_t) dur;
				*(uint16_t *) (frameData + 0x2) = frm.index;
				*(uint16_t *) (frameData + 0x4) = frm.px;
				*(uint16_t *) (frameData + 0x6) = frm.py;
				*(uint16_t *) (frameData + 0x8) = frm.sx;
				*(uint16_t *) (frameData + 0xA) = frm.sy;
				*(uint16_t *) (frameData + 0xC) = frm.rotZ;
				bstreamWrite(&stmAnim, frameData, hasSrt ? 0xE : 0x4);
			}
		}
		
		GrfStreamWriteBlockCompressedOptimal(&grf, "ANIM", stmAnim.buffer, stmAnim.size);
		bstreamFree(&stmAnim);
	}

	GrfStreamFinalize(&grf);
	GrfStreamFlushOut(&grf, stream);
	GrfStreamFree(&grf);

	free(gfxData);
	return OBJ_STATUS_SUCCESS;
}

int combo2dWrite(COMBO2D *combo, BSTREAM *stream) {
	if (!combo2dCanSave(combo)) return 1;

	//write out 
	switch (combo->header.format) {
		case COMBO2D_TYPE_BANNER:
			return combo2dWriteBanner(combo, stream);
		case COMBO2D_TYPE_BNCD:
			return combo2dWriteBncd(combo, stream);
		case COMBO2D_TYPE_5BG:
			return combo2dWrite5bg(combo, stream);
		case COMBO2D_TYPE_TIMEACE:
			return combo2dWriteTimeAce(combo, stream);
		case COMBO2D_TYPE_DATAFILE:
			return combo2dWriteDataFile(combo, stream);
		case COMBO2D_TYPE_MBB:
			return combo2dWriteMbb(combo, stream);
		case COMBO2D_TYPE_GRF_BG:
			return combo2dWriteGrf(combo, stream);
	}

	return OBJ_STATUS_INVALID;
}
