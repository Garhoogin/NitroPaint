#include "gdip.h"


#define TGA_CMAP_NONE             0  // TGA: no color map
#define TGA_CMAP_PRESENT          1  // TGA: uses color map

#define TGA_CTYPE_NONE         0x00  // color type: no color type
#define TGA_CTYPE_CMAP         0x01  // color type: uses color map
#define TGA_CTYPE_DIRECT       0x02  // color type: direct color
#define TGA_CTYPE_GRAYSCALE    0x03  // color type: grayscale
#define TGA_CTYPE_FMT_MASK     0x03  // color format type mask
#define TGA_CTYPE_RLE          0x08  // RLE flag
#define TGA_CTYPE_RSV_MASK     0xF4  // unrecognizned (treated as SBZ)

#define TGA_ATTR_ALPHA_MASK    0x0F  // alpha depth bits
#define TGA_ATTR_HFLIP         0x10  // H-flip control
#define TGA_ATTR_VFLIP         0x20  // V-flip control
#define TGA_ATTR_RSV_MASK      0xC0  // SBZ bits


static int ImgiTgaIsSupportedColorDepth(unsigned int bit) {
	if (bit == 15) return 1;  // 15-bit RGB555
	if (bit == 16) return 1;  // 16-bit RGB555
	if (bit == 24) return 1;  // 24-bit RGB
	if (bit == 32) return 1;  // 32-bit RGBA
	return 0;                 // other unsupported depth
}

static int ImgiTgaIsSupportedIndexBits(unsigned int bit) {
	if (bit == 8) return 1;  // support 8bit indexed
	return 0;                // other unsupported depth
}

static int ImgiTgaIsSupportedAlphaDepth(unsigned int bit) {
	if (bit == 8) return 1;  // 8-bit alpha
	if (bit == 1) return 1;  // 1-bit binary alpha
	if (bit == 0) return 1;  // no alpha
	return 0;                // other unsupported value
}

static int ImgiIsSupportedBitDepth(unsigned int bit) {
	if (ImgiTgaIsSupportedColorDepth(bit)) return 1;  // full color supported
	if (ImgiTgaIsSupportedIndexBits(bit))  return 1;  // indexed color supported
	return 0;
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

static int ImgiTgaValidateBitmapBits(
	const unsigned char *buffer,
	unsigned int         bufferSize,
	unsigned int         width,
	unsigned int         height,
	int                  depth,
	int                  rle
) {
	unsigned int nPx = width * height;

	if (!rle) {

		//direct store pixel
		unsigned int sizeBits = nPx * depth;
		if (sizeBits > bufferSize) return 0;

	} else {

		//RLE trial decode
		unsigned int nPxRead = 0, offset = 0;
		while (nPxRead < nPx) {
			if (offset >= bufferSize) return 0;

			unsigned int b = buffer[offset++];
			unsigned int num = (b & 0x7F) + 1, rlFlag = b & 0x80;
			unsigned int nColStore = rlFlag ? 1 : num;

			//check source
			if ((bufferSize - offset) < (depth * nColStore)) return 0;
			offset += depth * nColStore;

			//check dest
			if ((nPx - nPxRead) < num) return 0;
			nPxRead += num;
		}

	}
	return 1;
}

int ImgIsValidTGA(
	const unsigned char *buffer,
	unsigned int         size
) {
	if (size < 0x12) return 0;

	//header fields
	unsigned int idLength      = buffer[0x00];
	unsigned int cmapType      = buffer[0x01];
	unsigned int colorType     = buffer[0x02];
	unsigned int colorMapStart = buffer[0x03] | (buffer[0x04] << 8);
	unsigned int colorMapSize  = buffer[0x05] | (buffer[0x06] << 8);
	unsigned int colorMapDepth = buffer[0x07];
	unsigned int width         = buffer[0x0C] | (buffer[0x0D] << 8);
	unsigned int height        = buffer[0x0E] | (buffer[0x0F] << 8);
	unsigned int depth         = buffer[0x10];
	unsigned int attr          = buffer[0x11];

	//ID length must not overflow
	if (idLength > (size - 0x12)) return 0;
	unsigned int ofsBits = 0x12 + idLength;

	int rle                = colorType & TGA_CTYPE_RLE;
	unsigned int colorFmt  = colorType & TGA_CTYPE_FMT_MASK;
	unsigned int alphaBits = attr & TGA_ATTR_ALPHA_MASK;

	if (attr      &                             TGA_ATTR_RSV_MASK) return 0;  // reserved bits set
	if (colorType &                            TGA_CTYPE_RSV_MASK) return 0;  // unallowed format
	if (cmapType != TGA_CMAP_NONE && cmapType != TGA_CMAP_PRESENT) return 0;  // only valid values

	//nonzero size
	if (width == 0 || height == 0) return 0;

	//check alpha
	if (alphaBits >= depth) return 0;                                  // alpha bits must not exceed total bits
	if (!ImgiTgaIsSupportedAlphaDepth(alphaBits)) return 0;            // must be one of the supported depths

	//check the color map parameters
	unsigned int maxCmapSize = 256;  // TODO: support other sizes?
	if (colorMapStart > maxCmapSize) return 0;                         // color map must be within 8bit
	if (colorMapSize > (maxCmapSize - colorMapStart)) return 0;        // color map must be within 8bit

	//check image bit depth
	unsigned int bytesPerPixel = (depth + 7) / 8;
	if (!ImgiIsSupportedBitDepth(depth)) return 0;

	//check color map depth
	unsigned int colorMapEntrySize = (colorMapDepth + 7) / 8;
	if (cmapType == TGA_CMAP_PRESENT) {
		//when color map is present, it must not have 0 depth
		if (colorMapDepth == 0) return 0;
	} else {
		//otherwise, we allow the color map to exist, but it must have a valid depth.
		//it will not be parsed.
	}

	//check color map data
	if (colorMapDepth != 0) {
		//valid depth
		if (!ImgiTgaIsSupportedColorDepth(colorMapDepth)) return 0;

		//check color map size
		unsigned int colorMapSzBytes = colorMapSize * colorMapEntrySize;
		if ((size - ofsBits) < colorMapSzBytes) return 0;

		ofsBits += colorMapSzBytes;
	}

	buffer += ofsBits;
	unsigned int bitsSize = size - ofsBits;

	//check image format
	switch (colorFmt) {
		case TGA_CTYPE_CMAP:
			//check parameters
			if (cmapType        != TGA_CMAP_PRESENT) return 0;  // must have a color map
			if (alphaBits                      != 0) return 0;  // doesn't support color map+alpha
			if (!ImgiTgaIsSupportedIndexBits(depth)) return 0;  // supported color mapped depth
			break;

		case TGA_CTYPE_DIRECT:
			//check supported color depths
			if (!ImgiTgaIsSupportedColorDepth(depth)) return 0;
			break;

		case TGA_CTYPE_GRAYSCALE:
			//check parameters
			if (depth     != 8) return 0;  // support only 8bit channel width
			if (alphaBits != 0) return 0;  // doesn't support grayscale+alpha
			break;

		case TGA_CTYPE_NONE:
		default:
			return 0;  // invalid specification
	}

	//validate bits
	return ImgiTgaValidateBitmapBits(buffer, bitsSize, width, height, bytesPerPixel, rle);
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
		px[i] = palette[indexed[i]];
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

	COLOR32 *pixels = (COLOR32 *) calloc(width * height, sizeof(COLOR32));
	if (pixels == NULL) return NULL;  // error

	*pWidth = width;
	*pHeight = height;
	buffer += dataOffset;

	switch (colorFormat) {
		case TGA_CTYPE_DIRECT:
			ImgiReadTgaDirect(
				pixels,
				width,
				height,
				buffer,
				depthBytes,
				colorType & TGA_CTYPE_RLE,
				pIndexed
			);
			break;
		case TGA_CTYPE_CMAP:
			ImgiReadTgaMapped(
				pixels,
				width,
				height,
				buffer,
				colorTableBase,
				colorTableLength,
				colorTableDepthBytes,
				colorType & TGA_CTYPE_RLE,
				pIndexed
			);
			break;
		case TGA_CTYPE_GRAYSCALE:
			ImgiReadTgaGrayscale(
				pixels,
				width,
				height,
				buffer,
				colorType & TGA_CTYPE_RLE,
				pIndexed
			);
			break;
	}

	//perform necessary flips
	int needsVFlip =  !(attr & TGA_ATTR_VFLIP);  // flipped by default, we interpret this backwards for convenience
	int needsHFlip = !!(attr & TGA_ATTR_HFLIP);  // actual H flip
	ImgFlip(pixels, width, height, needsHFlip, needsVFlip);
	if (pIndexed != NULL && pIndexed->bits != NULL) {
		//flip the indexed bits
		ImgiFlipBits(pIndexed->bits, width, height, needsHFlip, needsVFlip, 1);
	}
	return pixels;
}
