#include "gdip.h"


#define PLANE_MASK_R   0x80
#define PLANE_MASK_G   0x40
#define PLANE_MASK_B   0x20
#define PLANE_MASK_A   0x10

#define PLANE_FMT_DIRECT  0
#define PLANE_FMT_RLE     2


static void ImgiPicUnpackRun(
	COLOR32               *dest,
	const unsigned char  **pp,
	unsigned char          planeMask,
	unsigned int           n
) {
	const unsigned char *p = *pp;

	//unpack the RGB color and the channel mask
	COLOR32 rgb = 0, colMask = 0xFFFFFFFF;
	if (planeMask & PLANE_MASK_R) { rgb |= *(p++) <<  0; colMask &= ~0x000000FF; }
	if (planeMask & PLANE_MASK_G) { rgb |= *(p++) <<  8; colMask &= ~0x0000FF00; }
	if (planeMask & PLANE_MASK_B) { rgb |= *(p++) << 16; colMask &= ~0x00FF0000; }
	if (planeMask & PLANE_MASK_A) { rgb |= *(p++) << 24; colMask &= ~0xFF000000; }

	//unpack color values to run
	while (n--) {
		*dest = (*dest & colMask) | rgb;
		dest++;
	}

	//update the current pointer
	*pp = p;
}


int ImgIsValidPIC(
	const unsigned char *buffer,
	unsigned int         size
) {
	if (size < 0x68) return 0;

	//check file magic
	static const unsigned char signature[] = { 0x53, 0x80, 0xF6, 0x34, 0x40, 0x6C, 0xCC, 0xCD };
	if (memcmp(buffer, signature, sizeof(signature)) != 0) return 0;

	//check PICT data
	const unsigned char *pict = buffer + 0x58;
	if (memcmp(pict, "PICT", 4) != 0) return 0;

	unsigned int w = (pict[0x4] << 8) | (pict[0x5] << 0);
	unsigned int h = (pict[0x6] << 8) | (pict[0x7] << 0);
	unsigned char c = pict[0xD];

	if (w == 0 || h == 0) return 0; // zero size
	if (c > 3) return 0;            // not sure
	
	unsigned char planeMasks[4] = { 0 };
	unsigned char planeFormats[4] = { 0 };
	unsigned int nPlane = 0;

	const unsigned char *planeInfo = pict + 0x10;
	for (unsigned int i = 0; i < 4; i++) {
		//check space for plane data
		if (0x58 + 0x10 + (i + 1) * 4 > size) return 0;

		unsigned char morePlanes = planeInfo[0];  // indicates more planes follow
		unsigned char planeBits  = planeInfo[1];  // bit depth of color channels
		unsigned char planeComp  = planeInfo[2];  // color plane data format
		unsigned char planeMask  = planeInfo[3];  // color channel mask

		if (i == 3 && morePlanes) return 0;             // too many planes
		if (planeComp != 0 && planeComp != 2) return 0; // incorrect row format
		if (planeBits != 8) return 0;                   // unsupported data bits

		planeMasks[i] = planeMask;
		planeFormats[i] = planeComp;

		nPlane++;
		planeInfo += 4;

		if (!morePlanes) break; // last plane
	}

	//check bitmap data
	const unsigned char *data = planeInfo;
	unsigned int offset = 0, dataSize = size - 0x58 - 0x10 - 4 * nPlane;
	for (unsigned int y = 0; y < h; y++) {
		//decode row planes
		for (unsigned int plane = 0; plane < nPlane; plane++) {
			unsigned char planeMask = planeMasks[plane];

			unsigned int nPlaneChannel = 0;
			if (planeMask & PLANE_MASK_R) nPlaneChannel++;
			if (planeMask & PLANE_MASK_G) nPlaneChannel++;
			if (planeMask & PLANE_MASK_B) nPlaneChannel++;
			if (planeMask & PLANE_MASK_A) nPlaneChannel++;

			//decode row
			unsigned int x = 0;
			if (planeFormats[plane] == PLANE_FMT_DIRECT) {
				//format: direct.
				//check size
				if ((dataSize - offset) < (w * nPlaneChannel)) return 0;
				offset += w * nPlaneChannel;
			} else {
				//format: RLE row
				while (x < w) {
					if ((dataSize - offset) < 1) return 0;
					unsigned char flag = data[offset++];

					unsigned int nRep, nColRead = 1;
					if (flag & 0x80) {
						//repeat colors
						if ((flag & 0x7F) == 0) {
							//special case length
							if ((dataSize - offset) < 2) return 0;
							nRep  = data[offset++] << 8;
							nRep |= data[offset++] << 0;
						} else {
							//7-bit length
							nRep = (flag & 0x7F) + 1;
						}
					} else {
						//direct run
						nRep = (flag & 0x7F) + 1;
						nColRead = nRep;
					}

					//check offset of read
					if ((dataSize - offset) < (nColRead * nPlaneChannel)) return 0;
					offset += nColRead * nPlaneChannel;

					//check X position
					if ((w - x) < nRep) return 0;
					x += nRep;
				}
			}
		}
	}

	return 1;
}

COLOR32 *ImgReadPic(
	const unsigned char *buffer,
	unsigned int         size,
	unsigned int        *pWidth,
	unsigned int        *pHeight,
	ImgIndexedImage     *pIndexed
) {
	//check PICT data
	const unsigned char *pict = buffer + 0x58;

	unsigned int w = (pict[0x4] << 8) | (pict[0x5] << 0);
	unsigned int h = (pict[0x6] << 8) | (pict[0x7] << 0);
	const unsigned char *data = pict + 0x10;

	unsigned char planeMasks[4] = { 0 };
	unsigned char planeFormats[4] = { 0 };
	unsigned int nPlane = 0;

	//decode plane info
	for (unsigned int i = 0; i < 4; i++) {
		unsigned char morePlanes = data[0];  // indicates more planes follow
		unsigned char format     = data[2];  // indicates the data format
		unsigned char mask       = data[3];  // indicates the color channels present
		nPlane++;

		planeFormats[i] = format;
		planeMasks[i] = mask;

		data += 4;

		if (!morePlanes) break;
	}

	*pWidth = w;
	*pHeight = h;
	COLOR32 *px = (COLOR32 *) calloc(w * h, sizeof(COLOR32));

	//fill default pixel values
	unsigned int nPx = w * h;
	for (unsigned int i = 0; i < nPx; i++) {
		px[i] = 0xFF000000;
	}

	//decode bitmap scans
	for (unsigned int y = 0; y < h; y++) {
		COLOR32 *pRow = px + y * w;
		
		//decode row planes
		for (unsigned int plane = 0; plane < nPlane; plane++) {
			unsigned char planeMask = planeMasks[plane];

			//decode row
			unsigned int x = 0;
			while (x < w) {
				if (planeFormats[plane] == PLANE_FMT_RLE) {
					//format: RLE row
					unsigned char flag = *(data++);

					if (flag & 0x80) {
						//repeat
						unsigned int nRep;
						if ((flag & 0x7F) == 0) {
							//special case length
							nRep  = *(data++) << 8;
							nRep |= *(data++) << 0;
						} else {
							//7-bit length
							nRep = (flag & 0x7F) + 1;
						}

						//decode the channels that exist
						ImgiPicUnpackRun(&pRow[x], &data, planeMask, nRep);
						x += nRep;
					} else {
						//direct run
						unsigned int nRep = (flag & 0x7F) + 1;
						for (unsigned int i = 0; i < nRep; i++) {

							//decode the channels that exist
							ImgiPicUnpackRun(&pRow[x++], &data, planeMask, 1);
						}
					}
				} else {
					//format: direct

					//decode the channels that exist
					ImgiPicUnpackRun(&pRow[x++], &data, planeMask, 1);
				}
			}
		}
	}

	//return indexed image data (does not exist)
	if (pIndexed != NULL) {
		memset(pIndexed, 0, sizeof(ImgIndexedImage));
	}
	return px;
}
