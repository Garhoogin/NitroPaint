#include "gdip.h"


#define TGA_CMAP_NONE             0  // TGA: no color map
#define TGA_CMAP_PRESENT          1  // TGA: uses color map

#define TGA_CTYPE_NONE         0x00  // color type: no color type
#define TGA_CTYPE_CMAP         0x01  // color type: uses color map
#define TGA_CTYPE_DIRECT       0x02  // color type: direct color
#define TGA_CTYPE_GRAYSCALE    0x03  // color type: grayscale
#define TGA_CTYPE_FMT_MASK     0x03  // color format type mask
#define TGA_CTYPE_RLE          0x08  // RLE flag

#define TGA_ATTR_ALPHA_MASK    0x0F
#define TGA_ATTR_HFLIP         0x10
#define TGA_ATTR_VFLIP         0x20
#define TGA_ATTR_RSV_MASK      0xC0


int ImgIsValidTGA(
	const unsigned char *buffer,
	unsigned int         size
) {
	if (size < 0x12) return 0;

	unsigned int idLength      = buffer[0x00];
	unsigned int cmapType      = buffer[0x01];
	unsigned int colorType     = buffer[0x02];
	unsigned int colorMapStart = buffer[0x03] | (buffer[0x04] << 8);
	unsigned int colorMapSize  = buffer[0x05] | (buffer[0x06] << 8);
	unsigned int colorMapDepth = buffer[0x07];
	unsigned int depth         = buffer[0x10];
	unsigned int attr          = buffer[0x11];

	//ID length must not overflow
	if (idLength > (size - 0x12)) return 0;

	unsigned int colorFormat = colorType & TGA_CTYPE_FMT_MASK;
	unsigned int alphaBits = attr & TGA_ATTR_ALPHA_MASK;
	unsigned int colorFmt = colorType & TGA_CTYPE_FMT_MASK;

	if (colorType & ~(TGA_CTYPE_FMT_MASK | TGA_CTYPE_RLE)) return 0;         // unallowed format
	if (cmapType != TGA_CMAP_NONE && cmapType != TGA_CMAP_PRESENT) return 0; // only valid values
	if (attr & TGA_ATTR_RSV_MASK) return 0;

	//checking the depth
	switch (depth) {
		case 8:
			//must be indexed image
			if (colorFmt != TGA_CTYPE_CMAP) return 0;
			break;
		case 15:
			//alpha not supported
			if (alphaBits != 0) return 0;
			break;
		case 16:
			//may be 0 or 1
			if (alphaBits != 0 && alphaBits != 1) return 0;
			break;
		case 24:
			//alpha not supported
			if (alphaBits != 0) return 0;
			break;
		case 32:
			//may be 0 or 8
			if (alphaBits != 0 && alphaBits != 8) return 0;
			break;
		default:
			return 0;
	}

	if (colorMapStart >= 256) return 0;                  // color map must be within 8bit
	if (colorMapSize > (256 - colorMapStart)) return 0;  // color map must be within 8bit

	//TODO: check rigorous
	switch (colorFmt) {
		case TGA_CTYPE_NONE:
			return 0; // invalid specification
		case TGA_CTYPE_CMAP:
			if (cmapType != TGA_CMAP_PRESENT) return 0;  // needs color map present
			if (colorMapDepth == 0) return 0;            // should have nonzero color map depth (?)
			if (colorMapSize == 0) return 0;             // should have a nonzero color map size
			break;
		case TGA_CTYPE_DIRECT:
			break;
		case TGA_CTYPE_GRAYSCALE:
			break;
	}
	return 1;
}


static COLOR32 ImgiTgaReadColor(const unsigned char *p, unsigned int depth) {
	uint32_t rgb = 0;
	for (unsigned int i = 0; i < depth; i++) {
		rgb |= p[i] << (8 * i);
	}

	switch (depth) {
		case 3:
		case 4:
		{
			//3-byte color: insert alpha
			if (depth == 3) rgb |= 0xFF000000;
			return REVERSE(rgb);
		}
		case 2:
		{
			//the spec isn't very clear here. This is compatible with iMageStudio
			unsigned int b = ((rgb >>  0) & 0x1F) << 3;
			unsigned int g = ((rgb >>  5) & 0x1F) << 3;
			unsigned int r = ((rgb >> 10) & 0x1F) << 3;
			return r | (g << 8) | (b << 16) | 0xFF000000;
		}
	}
	return 0;
}

static void ImgiReadTgaDirect(
	COLOR32             *px,
	unsigned int         width,
	unsigned int         height,
	const unsigned char *buffer,
	int                  depth,
	int                  rle,
	ImgIndexedImage     *pIndexed
) {
	unsigned int nPx = width * height;
	if (!rle) {
		unsigned int offset = 0, destIndex = 0;
		for (unsigned int i = 0; i < nPx; i++) {
			//read color values
			const unsigned char *rgb = buffer + offset;

			px[destIndex++] = ImgiTgaReadColor(rgb, depth);
			offset += depth;
		}
	} else {
		unsigned int nPixelsRead = 0, offset = 0;
		while (nPixelsRead < nPx) {
			unsigned int b = buffer[offset++];
			unsigned int num = (b & 0x7F) + 1, rlFlag = b & 0x80;

			//process run of pixels
			for (unsigned int i = 0; i < num; i++) {
				//read color values
				const unsigned char *rgb = buffer + offset;
				COLOR32 col = ImgiTgaReadColor(rgb, depth);

				//write and increment
				px[nPixelsRead + i] = col;
				if (!rlFlag) offset += depth;
			}
			if (rlFlag) offset += depth;
			nPixelsRead += num;
		}
	}

	//output indexed data (does not exist)
	if (pIndexed != NULL) {
		memset(pIndexed, 0, sizeof(ImgIndexedImage));
	}
}

static void ImgiReadTgaIndexedCommon(
	COLOR32             *px,
	unsigned int         width,
	unsigned int         height,
	const unsigned char *buffer,
	const COLOR32       *palette,
	unsigned int         nColors,
	int                  rle,
	ImgIndexedImage     *pIndexed
) {
	unsigned int nPx = width * height;

	unsigned char *indexed = (unsigned char *) calloc(nPx, 1);

	if (!rle) {
		//read pixel colors from palette
		memcpy(indexed, buffer, nPx);
	} else {
		//read RLE
		unsigned int nPixelsRead = 0, offset = 0;
		while (nPixelsRead < nPx) {
			unsigned char b = buffer[offset++];
			unsigned int num = (b & 0x7F) + 1, rlFlag = b & 0x80;

			//process run of pixels
			for (unsigned int i = 0; i < num; i++) {
				//write and increment
				indexed[nPixelsRead + i] = buffer[offset];
				if (!rlFlag) offset++;
			}

			if (rlFlag) offset++;
			nPixelsRead += num;
		}
	}

	//map colors
	for (unsigned int i = 0; i < nPx; i++) {
		unsigned int index = indexed[i];
		if (index < nColors) px[i] = palette[indexed[i]];
		else                 px[i] = 0;
	}

	//output indexed image data
	if (pIndexed != NULL) {
		pIndexed->bits = indexed;
		pIndexed->width = width;
		pIndexed->height = height;
		pIndexed->nPltt = nColors;
		pIndexed->pltt = (COLOR32 *) calloc(nColors, sizeof(COLOR32));
		memcpy(pIndexed->pltt, palette, nColors * sizeof(COLOR32));
	} else {
		free(indexed);
	}
}

static void ImgiReadTgaMapped(
	COLOR32             *px,
	unsigned int         width,
	unsigned int         height,
	const unsigned char *buffer,
	unsigned int         tableBase,
	unsigned int         tableSize,
	unsigned int         tableDepth,
	int                  rle,
	ImgIndexedImage     *pIndexed
) {
	COLOR32 palette[256] = { 0 };

	//read palette
	for (unsigned int i = 0; i < tableSize; i++) {
		const unsigned char *rgb = buffer + i * tableDepth;
		palette[i + tableBase] = ImgiTgaReadColor(rgb, tableDepth);
	}

	buffer += tableSize * tableDepth;
	ImgiReadTgaIndexedCommon(px, width, height, buffer, palette, tableSize, rle, pIndexed);
}

static void ImgiReadTgaGrayscale(
	COLOR32             *px,
	unsigned int         width,
	unsigned int         height,
	const unsigned char *buffer,
	int                  rle,
	ImgIndexedImage     *pIndexed
) {
	COLOR32 palette[256];
	for (unsigned int i = 0; i < 256; i++) {
		palette[i] = 0xFF000000 | (i << 0) | (i << 8) | (i << 16);
	}

	ImgiReadTgaIndexedCommon(px, width, height, buffer, palette, 256, rle, pIndexed);
}

COLOR32 *ImgReadTga(
	const unsigned char *buffer,
	unsigned int         dwSize,
	unsigned int        *pWidth,
	unsigned int        *pHeight,
	ImgIndexedImage     *pIndexed
) {
	unsigned int dataOffset       = buffer[0x00] + 0x12;
	unsigned int colorType        = buffer[0x02];
	unsigned int colorTableBase   = buffer[0x03] | (buffer[0x04] << 8);
	unsigned int colorTableLength = buffer[0x05] | (buffer[0x06] << 8);
	unsigned int colorTableDepth  = buffer[0x07];
	unsigned int width            = buffer[0x0C] | (buffer[0x0D] << 8);
	unsigned int height           = buffer[0x0E] | (buffer[0x0F] << 8);
	unsigned int depth            = buffer[0x10];
	unsigned int attr             = buffer[0x11];

	int colorFormat = colorType & TGA_CTYPE_FMT_MASK;
	unsigned int depthBytes = (depth + 7) / 8;
	unsigned int colorTableDepthBytes = (colorTableDepth + 7) / 8;

	*pWidth = width;
	*pHeight = height;
	buffer += dataOffset;

	COLOR32 *pixels = (COLOR32 *) calloc(width * height, sizeof(COLOR32));
	switch (colorFormat) {
		case TGA_CTYPE_DIRECT:
			ImgiReadTgaDirect(pixels, width, height, buffer, depthBytes, colorType & TGA_CTYPE_RLE, pIndexed);
			break;
		case TGA_CTYPE_CMAP:
			ImgiReadTgaMapped(pixels, width, height, buffer, colorTableBase, colorTableLength, colorTableDepthBytes, colorType & TGA_CTYPE_RLE, pIndexed);
			break;
		case TGA_CTYPE_GRAYSCALE: //unsupported
			ImgiReadTgaGrayscale(pixels, width, height, buffer, colorType & TGA_CTYPE_RLE, pIndexed);
			break;
	}

	//perform necessary flips

	int needsVFlip = !(attr & 0x20);  // flipped by default, we interpret this backwards for convenience
	int needsHFlip = !!(attr & 0x10); // actual H flip
	ImgFlip(pixels, width, height, needsHFlip, needsVFlip);
	if (pIndexed != NULL && pIndexed->bits != NULL) {
		//flip the indexed bits
		ImgiFlipBits(pIndexed->bits, width, height, needsHFlip, needsVFlip, 1);
	}
	return pixels;
}
