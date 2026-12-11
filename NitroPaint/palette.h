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
// Color Reduction Core Routines
//
// This header defines structures and routines for processing color reduction operations.
// Color reduction operations are carried out in terms of a color reduction context structure,
// which keeps track of global state for a single operation. 
//
// A typical color reduction process may be broken into the following steps:
// 1. Creating the color palette
// 2. Indexing the image
//
// In some cases, it may be desirable to perform the indexing step on a pre-existing color
// palette (referred to here as a "fixed palette"), in which case the first step is omitted.
// In the cases where it is preferred to create a color palette, it may be broken down into the
// following steps:
// 1. Clearing the histogram
// 2. Adding source image data to the histogram
// 3. Finalizing the histogram
// 4. Computing the color palette
//
// Clearing the histogram is not necessary if the context was newly created. Finalizing the
// histogram is always necessary following a new context creation or clearing of the histogram.
// When the histogram is finalized, new colors may not be added. Before adding new colors, the
// histogram must first be cleared if it was already finalized. The histogram must not be
// finalized more than once without being cleared.
//
// When creating the context, color balance parameters are passed. These alter the weightings of
// color channels in internal processes. The balance parameter adjusts how much weight is given
// to lightness vs chroma information. When high emphasis is placed on lightness, then some chroma
// information may be sacrificed to achieve this, and vice versa. The color balance parameter 
// adjusts the weight assigned to red-blue and green-purple contrast. Color balance settings
// should not be changed during a color reduction operation.
//
// Color reduction operations may perform indexing of multiple images simultaneously, such that
// they share the same indexed bitmap data, using different color palettes. This feature is
// provided by the library as "layered palettes." The number of palette layers may be specified
// before adding any colors to the histogram. When creating the histogram, the input bitmaps are
// expected to be concatenated.
//
// Before adding colors to the histogram, the user may set an alpha processing mode. These
// change how transparency is handled during a color reduction operation. When the alpha mode is
// either "pixel" or "palette," the calculation of color differences is affected by the
// compositing distribution: the expected distribution of colors appearing behind the translucent
// pixels. By default, a uniform distribution in RGB is assumed. 
//
// In addition to the core routines operating on the color reduction context, a few routines are
// provided for one-off operations, where a context is created and destroyed internally.
//
// For detailed information on specific modes or functions, see the documentation for that
// function, structure or enumeration.
// -----------------------------------------------------------------------------------------------


#include "color.h"

//use of intrinsics under x86
#if defined(_M_IX86) || defined(_M_X64)
#define RX_SIMD
#ifdef _MSC_VER
#include <intrin.h>
#else // _MSC_VER
#include <x86intrin.h>
#endif
#endif

#define RX_API
#define RX_CALLBACK

#define RX_BALANCE_DEFAULT        20  // Balance default setting
#define RX_COLORBALANCE_DEFAULT   20  // Color Balance default setting
#define BALANCE_MIN                1  // Balance/Color Balance minimum setting
#define BALANCE_MAX               39  // Balance/Color Balance maximum setting

#define RECLUSTER_DEFAULT          8  // Default number of reclusters applied to the color palette

#define RX_PALETTE_MAX_SIZE      256  // Maximum created color palette size
#define RX_PALETTE_MAX_COUNT      16  // Maximum simultaneously generated palettes

#define RX_HISTOGRAM_SIZE    0x20000  // size of the histogram in slots
#define RX_HISTOGRAM_SMALL       256  // size of a "small" histogram
#define RX_TEMP_IMG_BUF_SIZE (10*10)  // buffer for holding YIQ image color data


typedef struct RxReduction_ RxReduction;

//progress update callback function
typedef void (RX_CALLBACK *RxProgressCallback) (RxReduction *reduction, unsigned int progress, unsigned int progressMax, void *data);

// -----------------------------------------------------------------------------------------------
// Name: enum RxBool
//
// Represents a boolean data type. Valid values are RX_FALSE and RX_TRUE. Where a function expects
// an RxBool, do not pass values not defined in this enumeration.
//
// Boolean values:
//   RX_FALSE                    A falsey value.
//   RX_TRUE                     A truthy value.
// -----------------------------------------------------------------------------------------------
typedef enum RxBool_ {
	RX_FALSE,
	RX_TRUE
} RxBool;

// -----------------------------------------------------------------------------------------------
// Name: enum RxStatus
//
// Represents the current operational status of a color reduction context or operation. The status
// values are returned from functions operating on a color reduction context, and stored in the
// context until cleared. When a status other than RX_STATUS_OK is set in a context, it is in an
// error state, and all subsequent operations except for those resetting the context or releasing
// resources become no-operations. No-op'ed function calls return the last set status.
//
// Status values:
//   RX_STATUS_OK                The operation was completed successfully.
//   RX_STATUS_NOMEM             The operation could not be completed because of insufficient
//                               memory.
//   RX_STATUS_INVALID           One or more of the parameters were invalid. This status code is
//                               not retained and only returned by the API that generated the
//                               error.
//   RX_STATUS_INCORRECT_STATE   An operation was requested on the reduction context while it was
//                               in an incorrect state.
// -----------------------------------------------------------------------------------------------
typedef enum RxStatus_ {
	RX_STATUS_OK,                             // The operation was successful
	RX_STATUS_NOMEM,                          // The operation failed due to insufficient memory
	RX_STATUS_INVALID,                        // The parameters were invalid
	RX_STATUS_INCORRECT_STATE                 // The state was incorrect for the request
} RxStatus;

// -----------------------------------------------------------------------------------------------
// Name: enum RxFlag
//
// Flags passed to color reduction APIs.
//
// Color palette sort flags:
//   RX_FLAG_SORT_ONLY_USED      When the color palette is produced, there is the possibility that
//                               not all of the allotted space is used. These unused slots are
//                               filled with black. This parameter controls whether to include
//                               these unused slots in the final palette sorting process.
//   RX_FLAG_SORT_ALL            The whole palette is sorted.
//   RX_FLAG_SORT_END_DIFFER     When sorting a layered palette, this flag specifies that colors
//                               that are the same across all layers are pushed to the beginning,
//                               and colors that differ are pushed to the end.
//
// Alpha operation flags:
//   RX_FLAG_ALPHA_MODE_NONE     Alpha processing does not take place.
//   RX_FLAG_ALPHA_MODE_RESRVE   The alpha channel is considered to be binary (fully opaque or
//                               fully transparent). This assumes transparency is encoded by using
//                               a color palette entry reserved for transparent pixels.
//   RX_FLAG_ALPHA_MODE_PIXEL    The alpha channel is encoded uniquely per-pixel and is not stored
//                               in the color palette. Produced color palette entries will have
//                               their entries fully opaque.
//   RX_FLAG_ALPHA_MODE_PALETTE  The alpha channel is encoded in the color palette. 
//
// Color masking flags:
//   RX_FLAG_MASK_BITS           The created color palette data entries are converted to the
//                               nearest representable color in RGBA5551. 
//   RX_FLAG_NO_MASK_BITS        The created color palette data is not converted.
//
// Color reduction flags:
//   RX_FLAG_PRESERVE_ALPHA      During color reduction, the alpha channel is not modified.
//   RX_FLAG_NO_PRESERVE_ALPHA   During color reduction, the alpha channel is modified.
//   RX_FLAG_NO_WRITEBACK        Color reduction will not write back the RGB pixel data.
//   RX_FLAG_NO_ALPHA_DITHER     The alpha channel will not be dithered (when using pixel or
//                               palette alpha mode).
//   RX_FLAG_NO_ADAPTIVE_DIFFUSE Do not use adaptive error diffusion. The adaptive error diffusion
//                               will reduce the amount of noise from dithering, but may at times
//                               be undesirable.
// -----------------------------------------------------------------------------------------------
typedef enum RxFlag_ {
	RX_FLAG_SORT_ALL            = (0x00<< 0), // sort the entire output palette
	RX_FLAG_SORT_ONLY_USED      = (0x01<< 0), // only sorts the used portion of the palette
	RX_FLAG_SORT_END_DIFFER     = (0x01<< 1), // sorts a layered palette with differing colors at the end

	RX_FLAG_ALPHA_MODE_MASK     = (0x03<< 2), // mask for alpha modes
	RX_FLAG_ALPHA_MODE_NONE     = (0x00<< 2), // no alpha awareness
	RX_FLAG_ALPHA_MODE_RESERVE  = (0x01<< 2), // alpha is binary, and transparency is represented with a palette entry
	RX_FLAG_ALPHA_MODE_PIXEL    = (0x02<< 2), // alpha is encoded per-pixel and discarded from the palette
	RX_FLAG_ALPHA_MODE_PALETTE  = (0x03<< 2), // alpha is part of the color palette

	RX_FLAG_MASK_BITS_TYPE_MASK = (0x01<< 4), // mask for mask bits types
	RX_FLAG_MASK_BITS           = (0x00<< 4), // color palette colors are masked to RGBA5551.
	RX_FLAG_NO_MASK_BITS        = (0x01<< 4), // color palette colors are not masked

	RX_FLAG_PRESERVE_ALPHA      = (0x00<< 5), // leaves the alpha channel unaffected in a color reduction operation.
	RX_FLAG_NO_PRESERVE_ALPHA   = (0x01<< 5), // modifies the alpha channel in a color reduction operation.
	RX_FLAG_NO_WRITEBACK        = (0x01<< 6), // suppresses writeback of RGB pixel data in color reduction
	RX_FLAG_NO_ALPHA_DITHER     = (0x01<< 7), // the alpha channel will not be dithered
	RX_FLAG_NO_ADAPTIVE_DIFFUSE = (0x01<< 8), // do not use the adaptive error diffusion
} RxFlag;

typedef enum RxAlphaMode_ {
	RX_ALPHA_NONE,        // alpha processing is not done.
	RX_ALPHA_RESERVE,     // alpha values are binary, and represented by a reserved color.
	RX_ALPHA_PIXEL,       // alpha values are part of the bitmap data.
	RX_ALPHA_PALETTE      // alpha values are part of the color palette.
} RxAlphaMode;

typedef enum RxMaskBitsMode_ {
	RX_MASK_INVALID, // invalid value (do not use)
	RX_MASK_8,       // 8-bit color channels mode
	RX_MASK_5        // 5-bit color channels mode
} RxMaskBitsMode;

typedef struct RxBalanceSetting_ {
	int balance;           // relative priority of lightness over color information (1-39)
	int colorBalance;      // relative priority of reds over greens                 (1-39)
	RxBool enhanceColors;  // enhance largely used colors
} RxBalanceSetting;

typedef struct RxDitherSetting_ {
	RxBool dither;        // enable dithering
	float diffuse;        // dithering amount (0-1)
} RxDitherSetting;

typedef union RxYiqColor_ {
	struct {
		float y;   // Y component
		float i;   // I component
		float q;   // Q component
		float a;   // A component
	};
	float vec[4];  // YIQA components accessed as a vector of scalars
#ifdef RX_SIMD
	__m128 yiq;    // YIQA components accessed as a single vector type
#endif
} RxYiqColor;

typedef union RxLongColor_ {
	struct {
		double y;
		double i;
		double q;
		double a;
	};
	double vec[4];
#ifdef RX_SIMD
	struct {
		__m128d yi;
		__m128d qa;
	};
#endif
} RxLongColor;

//histogram linked list entry as secondary sorting
typedef struct RxHistEntry_ {
	int entry;                    // nearest cluster index mapped to
	struct RxHistEntry_ *next;    // pointer to the next histogram entry in the bucket
	double weight;                // weight of this histogram entry
	double value;                 // used for PCA: dot product with PC1
	RxYiqColor color[];           // color of this histogram node
} RxHistEntry;

//structure for a node in the color tree
typedef struct RxColorNode_ {
	double weight;                 // weight associated with this node
	double priority;               // node-splitting priority
	RxBool canSplit;               // indicates whether this node is allowed to be split
	int pivotIndex;                // calculated pivot index for this node
	int startIndex;                // starting index in the flat histogram
	int endIndex;                  // ending index (non-inclusive) for this node
	RxYiqColor color[];            // this node's color information
} RxColorNode;

//allocator for allocating the linked lists
typedef struct RxSlab_ {
	void *allocation;
	unsigned int pos;
	struct RxSlab_ *next;
} RxSlab;

//histogram structure
typedef struct RxHistogram_ {
	RxSlab allocator;
	RxHistEntry *entries[RX_HISTOGRAM_SIZE];
	double totalWeight;
	int nEntries;
	int firstSlot;
	int nSlotsUsed;
	int slotIndices[RX_HISTOGRAM_SMALL];
} RxHistogram;

typedef struct RxPcaWork_ {
	double x[4 * RX_PALETTE_MAX_COUNT];
	double means[4 * RX_PALETTE_MAX_COUNT];
	double cov[4 * RX_PALETTE_MAX_COUNT][4 * RX_PALETTE_MAX_COUNT];
	double z[4 * RX_PALETTE_MAX_COUNT];
	double e[4 * RX_PALETTE_MAX_COUNT];
	double b[4 * RX_PALETTE_MAX_COUNT];
	double E[4 * RX_PALETTE_MAX_COUNT][4 * RX_PALETTE_MAX_COUNT];
} RxPcaWork;

//struct for totaling a bucket in reclustering
typedef struct {
	RxLongColor sum[RX_PALETTE_MAX_COUNT];
	double weight;
	double error;
	unsigned int count;
} RxTotalBuffer;

typedef struct RxPalette_ RxPalette;

//reduction workspace structure
struct RxReduction_ {
	union {
		struct {
			double yWeight;       // Y channel weight
			double iWeight;       // I channel weight
			double qWeight;       // Q channel weight
			double aWeight;       // A channel weight
			double yWeight2;      // Y channel squared weight
			double iWeight2;      // I channel squared weight
			double qWeight2;      // Q channel squared weight
			double aWeight2;      // A channel squared weight
			float pad1[4];
			double interactionY;  // Y alpha interaction coefficient
			double interactionI;  // I alpha interaction coefficient
			double interactionQ;  // Q alpha interaction coefficient
			double interactionA;  // alpha interaction coefficient
			float pad2[4];
		};
#ifdef RX_SIMD
		struct {
			__m128d yiWeight;        // Y, I channel weights
			__m128d qaWeight;        // Q, A channel weights
			__m128d yiWeight2;       // Y, I squared channel weights
			__m128d qaWeight2;       // Q, A squared channel weights
			__m128 yiqaWeight2;      // YIQA weights packed into singles
			__m128d interactionYI;   // Y, I alpha interaction coefficients
			__m128d interactionQA;   // Q, A alpha interaction coefficients
			__m128 interactionYIQA;  // YIQA alpha interaction coefficients packed into singles
		};
#endif
	};
	RxStatus status;
	RxYiqColor tempLayeredColor[RX_PALETTE_MAX_COUNT];
	union {
		double splitAxis[4 * RX_PALETTE_MAX_COUNT];
		RxLongColor splitAxisLong[RX_PALETTE_MAX_COUNT];
	};
	unsigned int nPaletteColors;
	unsigned int nUsedColors;
	unsigned int paletteLayers;
	RxBool enhanceColors;
	int nReclusters;
	int reclusterIteration;
	unsigned int nPinnedClusters;
	RxMaskBitsMode maskMode;
	COLOR32 (*maskColors) (RxReduction *reduction, COLOR32 col);
	COLOR32 (*maskColorsYiq) (RxReduction *reduction, const RxYiqColor *col);
	RxAlphaMode alphaMode;
	float fAlphaThreshold;
	RxHistogram *histogram;
	RxHistEntry **histogramFlat;
	RxPcaWork pcaWork;
	RxPalette *accel;
	RxPalette *maskAccel;
	unsigned int newCentroids[RX_PALETTE_MAX_SIZE];
	RxTotalBuffer blockTotals[RX_PALETTE_MAX_SIZE];
	RxYiqColor imgBuffer[RX_TEMP_IMG_BUF_SIZE];
	RxColorNode *colorNodes[RX_PALETTE_MAX_SIZE];
	COLOR32 paletteRgb[RX_PALETTE_MAX_SIZE][RX_PALETTE_MAX_COUNT];
	RxYiqColor paletteYiq[RX_PALETTE_MAX_SIZE][RX_PALETTE_MAX_COUNT];
	RxProgressCallback progressCallback;
	void *progressCallbackData;
	double meanY;
	double meanI;
	double meanQ;
	double meanY2;
	double meanI2;
	double meanQ2;
};


#if defined(RX_SIMD) && !defined(_M_X64)
void *RxMemAlloc(size_t size);
void *RxMemCalloc(size_t nMemb, size_t size);
void RxMemFree(void *p);
#else // RX_SIMD
#define RxMemAlloc  malloc
#define RxMemCalloc calloc
#define RxMemFree   free
#endif


//
// Comparator for use with qsort, sorts an array of colors by lightness.
//
int RxColorLightnessComparator(
	const void *d1,
	const void *d2
);

// -----------------------------------------------------------------------------------------------
// Name: RxConvertRgbToYiq
//
// Encode an RGBA color to a YIQA color.
//
// Parameters:
//   rgb           The input RGB color.
//   yiq           The output YIQ color.
// -----------------------------------------------------------------------------------------------
void RX_API RxConvertRgbToYiq(
	COLOR32     rgb,
	RxYiqColor *yiq
);

// -----------------------------------------------------------------------------------------------
// Name: RxConvertYiqToRgb
//
// Decode a YIQ color to RGB.
//
// Parameters:
//   yiq           The input YIQ color.
//
// Returns:
//   The input YIQ color converted to RGB.
// -----------------------------------------------------------------------------------------------
COLOR32 RX_API RxConvertYiqToRgb(
	const RxYiqColor *yiq
);

// -----------------------------------------------------------------------------------------------
// Name: RxMaskColorYiqToRgb
//
// Get the nearest masked color to the given YIQ color.
//
// Parameters:
//   balance       The masked color, as RGB.
// -----------------------------------------------------------------------------------------------
COLOR32 RX_API RxMaskColorYiqToRgb(
	RxReduction      *reduction,
	const RxYiqColor *yiq
);

// -----------------------------------------------------------------------------------------------
// Name: RxMaskColorToRgb
//
// Get the nearest masked color to the given RGB color.
//
// Parameters:
//   balance       The masked color, as RGB.
// -----------------------------------------------------------------------------------------------
COLOR32 RX_API RxMaskColorToRgb(
	RxReduction *reduction,
	COLOR32      c
);

// -----------------------------------------------------------------------------------------------
// Name: RxGetDefaultBalance
//
// Get the default balance parameters. Using the default parameters may be equivalently be done
// by passing NULL where an RxBalanceSetting is required.
//
// Parameters:
//   balance       The output balance information. This may not be NULL.
// -----------------------------------------------------------------------------------------------
void RX_API RxGetDefaultBalance(
	RxBalanceSetting *balance
);

// -----------------------------------------------------------------------------------------------
// Name: RxNew
//
// Allocates and initializes a RxReduction structure with palette parameters. Free the returned
// context using the RxFree function.
//
// Parameters:
//   balance       The balance settings. This may be NULL to use the default balance parameters.
//
// Returns:
//   A pointer to the allocated color reduction context, if successful, or NULL on failure.
// -----------------------------------------------------------------------------------------------
RxReduction RX_API *RxNew(
	const RxBalanceSetting *balance
);

// -----------------------------------------------------------------------------------------------
// Name: RxSetBalance
//
// Sets the color balance parameters for a color reduction context.
//
// Parameters:
//   reduction     The color reduction context
//   balance       The balance settings. This may be NULL to use the default balance parameters.
// -----------------------------------------------------------------------------------------------
void RX_API RxSetBalance(
	RxReduction            *reduction,
	const RxBalanceSetting *balance
);

// -----------------------------------------------------------------------------------------------
// Name: RxAssumeCompositingDistribution
//
// Assumes a distribution of colors for translucent pixels to be composited onto. This affects
// the treatment of transparent and semitransparent colors when creating color palettes and color
// reduction. By default, the context assumes a uniform distribution of background colors for
// compositing. Use this function only when it is known that more specific assumptions should be
// held, since otherwise it may result in incorrect palettes or color reduction. Input colors
// should be fully opaque.
//
// The cols parameter may be NULL if nCols is 0. When nCols is 0, this function assumes a uniform
// distribution of RGB colors.
//
// Parameters:
//   reduction     The color reduction context
//   cols          The input colors
//   nCols         The number of input colors
// -----------------------------------------------------------------------------------------------
void RX_API RxAssumeCompositingDistribution(
	RxReduction   *reduction,
	const COLOR32 *cols, 
	unsigned int   nCols
);

// -----------------------------------------------------------------------------------------------
// Name: RxSetPaletteLayers
//
// Sets the number of palette layers the color reduction context will process.
//
// By default, the reduction context assumes one palette layer. When set greater than 1, multiple
// layers of colors are processed jointly. The input image data is assumed to take on this many
// layers, and this many palettes are output during normal color reduction. This would be used
// to create palette-swap graphics data from a set of input bitmaps.
//
// Image data passed to RxHistAdd is now assumed to be indexed as:
//   px[layer][y][x]
//
// Color data passed to RxHistAdd color is now processed as:
//   color[layer].{y|i|q|a}
//
// Palette data is now output indexed as:
//   palette[layer][i]
// -----------------------------------------------------------------------------------------------
RxStatus RX_API RxSetPaletteLayers(
	RxReduction *reduction,
	unsigned int nLayers
);

// -----------------------------------------------------------------------------------------------
// Name: RxApplyFlags
//
// Sets the flags for a color reduction context's operations.
//
// Parameters:
//   reduction     The color reduction context
//   flag          The new flags
// -----------------------------------------------------------------------------------------------
void RX_API RxApplyFlags(
	RxReduction *reduction,
	RxFlag       flag
);

// -----------------------------------------------------------------------------------------------
// Name: RxSetProgressCallback
//
// Sets the progress update callback for the color reduction context. This callback is called
// periodically during a color reduction operation for a callee wanting progress updates. You
// may specify a pointer to user data to use for progress update logic. You may clear the
// callback by passing NULL for the callback parameter.
//
// Parameters:
//   reduction     The color reduction context
//   callback      The new progress update callback
//   userData      A user pointer passed to the callback function
// -----------------------------------------------------------------------------------------------
void RX_API RxSetProgressCallback(
	RxReduction       *reduction,
	RxProgressCallback callback,
	void              *userData
);

// -----------------------------------------------------------------------------------------------
// Name: RxHistAddColor
//
// Adds a single color to the histogram with the specified weight. If the color already exists in
// the histogram, then its weight will be increased by the specified weight.
//
// Parameters:
//   reduction     The color reduction context
//   col           The color to add to the histogram
//   weight        The weight given to the color
// -----------------------------------------------------------------------------------------------
void RX_API RxHistAddColor(
	RxReduction      *reduction,
	const RxYiqColor *col,
	double            weight
);

// -----------------------------------------------------------------------------------------------
// Name: RxHistAdd
//
// Add an image's color data to the histogram of a color reduction context.
//
// Parameters:
//   reduction     The color reduction context.
//   px            The input image pixels.
//   width         The image width.
//   height        The image height.
// -----------------------------------------------------------------------------------------------
RxStatus RX_API RxHistAdd(
	RxReduction   *reduction,
	const COLOR32 *px,
	unsigned int   width,
	unsigned int   height
);

// -----------------------------------------------------------------------------------------------
// Name: RxHistSort
//
// Runs principal component analysis on a range of colors in the histogram and sorts them by
// their position along the axis.
//
// Parameters:
//   reduction     The color reduction context.
//   startIndex    The index of the first histogram entry to sort.
//   endIndex      The index of the last (non-inclusive) entry in the histogram to sort.
// -----------------------------------------------------------------------------------------------
void RX_API RxHistSort(
	RxReduction *reduction,
	int          startIndex,
	int          endIndex
);

// -----------------------------------------------------------------------------------------------
// Name: RxHistGetTopN
//
// Gets the n most highly-weighted colors in the histogram. This internally sorts the histogram,
// so do not rely on the sorted order of the histogram after calling this function. If there are
// less than n colors in the histogram, only the number of entries in the histogram will be
// written.
//
// Parameters:
//   reduction     The color reduction context.
//   n             The maximum number of entries to return from the histogram
//   cols          Buffer to receive the top n colors, in descending weight
//   weights       Corresponding weights for each color, optional.
//
// Returns:
//   The number of colors returned. This will be equal to n if the histogram has n or more
//   entries. If the number of entries in the histogram is less than n, the return value is the
//   number of entries in the histogram.
// -----------------------------------------------------------------------------------------------
unsigned int RX_API RxHistGetTopN(
	RxReduction *reduction,
	unsigned int n,
	RxYiqColor  *cols,
	double      *weights
);

// -----------------------------------------------------------------------------------------------
// Name: RxHistClear
//
// Clears out a color reduction context's histogram. Can be used to create multiple palettes.
//
// Parameters:
//   reduction     The color reduction context.
// -----------------------------------------------------------------------------------------------
RxStatus RX_API RxHistClear(
	RxReduction *reduction
);

// -----------------------------------------------------------------------------------------------
// Name: RxHistFinalize
//
// Finalizes the histogram of a color reduction context. Call this function once all of the colors
// to be added to the histogram have been added to the histogram. Colors may not be added after
// calling this function.
//
// Parameters:
//   reduction     The color reduction context.
// -----------------------------------------------------------------------------------------------
RxStatus RX_API RxHistFinalize(
	RxReduction *reduction
);

// -----------------------------------------------------------------------------------------------
// Name: RxComputePalette
//
// Compute a color palette using the histogram held by the color reduction context. Before calling
// this function, the histogram must be finalized by a call to RxHistFinalize. 
//
// On successful return, the created palette is loaded and active. It may be used directly by
// functions like RxReduceImage without being explicitly loaded.
//
// Parameters:
//   reduction     The color reduction context.
//   nColors       The number of palette colors. This does not include the transparent slot, if
//                 RX_ALPHA_RESERVE mode is used.
// -----------------------------------------------------------------------------------------------
RxStatus RX_API RxComputePalette(
	RxReduction *reduction,
	unsigned int nColors
);

// -----------------------------------------------------------------------------------------------
// Name: RxSortPalette
//
// Sorts the palette created and held in the color reduction context. By default, the palette is
// not sorted. This applies the internal sorting rule to the palette.
//
// The sorting rule sorts palette colors that are identical across all layers before colors that
// differ. This allows a created palette swap to require only the end of the palette be swapped.
// Secondarily, the palette colors are sorted by ascending alpha value. In some indexed formats,
// the palette alpha may be optimized by omitting the last colors where the alpha values are
// fully opaque. Lastly, colors are sorted by ascending lightness.
//
// Parameters:
//   reduction     The color reduction context.
//   flag          Allows specifying how the colors should be sorted. If RX_FLAG_SORT_ONLY_USED
//                 is specified, then only the colors produced are sorted. Otherwise, the
//                 number of colors initially requested are sorted (inserting black palette colors
//                 to fill space).
// -----------------------------------------------------------------------------------------------
RxStatus RX_API RxSortPalette(
	RxReduction *reduction,
	RxFlag      flag
);

// -----------------------------------------------------------------------------------------------
// Name: RxGetPalette
//
// Retrieves the generated palette from the color reduction context. The buffer should be big
// enough to hold the number of colors passed to the last call to RxComputePalette on this
// context. When the alpha mode is "reserve", an additional color slot is needed to
// accommodate the reserved transparent color slot at the beginning of the palette.
//
// Parameters:
//   reduction     The color reduction context.
//   pltt          The output buffer to receive palette colors.
//   iPltt         The index of the palette to retrieve. This must be between 0 and the number
//                 of palette layers minus 1.
// -----------------------------------------------------------------------------------------------
RxStatus RX_API RxGetPalette(
	RxReduction *reduction,
	COLOR32     *pltt,
	unsigned int iPltt
);

// -----------------------------------------------------------------------------------------------
// Name: RxCreatePalette
//
// Creates a color palette for an image without reserving any color slots for transparency on a
// given color reduction context.
//
// Parameters:
//   reduction     The color reduction context.
//   px            The image pixels.
//   width         The image width.
//   height        The image height.
//   pal           The output palette buffer.
//   nColors       The size of the color palette to create.
//   flag          Color reduction flags for palette sorting (see enum RxFlag).
//   pOutCols      Pointer to output number of colors (may be NULL).
//
// Returns:
//   The completed operation status.
// -----------------------------------------------------------------------------------------------
RxStatus RX_API RxCreatePalette(
	RxReduction   *reduction,
	const COLOR32 *px,
	unsigned int   width,
	unsigned int   height,
	COLOR32       *pal,
	unsigned int   nColors,
	RxFlag         flag,
	unsigned int  *pOutCols
);

// -----------------------------------------------------------------------------------------------
// Name: RxComputeColorDifference
//
// Computes the squared difference between two colors. The weighting and alpha compositing
// distribution set on the color reduction context are used to calculate this difference.
//
// Parameters:
//   reduction     The color reduction context.
//   yiq1          The first color.
//   yiq2          The second color.
//
// Returns:
//   A measure of squared difference between the two colors. Difference measures from different
//   reduction contexts should not be compared directly. When two colors are identical, this
//   function will return 0.0. A pair of colors with a greater distance should appear more
//   dissimilar than a pair with a lower distance.
// -----------------------------------------------------------------------------------------------
double RX_API RxComputeColorDifference(
	RxReduction      *reduction,
	const RxYiqColor *yiq1,
	const RxYiqColor *yiq2
);

// -----------------------------------------------------------------------------------------------
// Name: RxComputePaletteError
//
// Compute palette error on a bitmap given a specified reduction context.
//
// Parameters:
//   reduction      The color reduction context.
//   px             The image pixels.
//   width          The input width
//   height         The input height
//   palette        The color palette, as RGB colors.
//   nColors        The number of palette colors.
//   maxError       The maximum error. When the error would be above maxError, it is truncated to
//                  maxError.
//
// Returns:
//   The total palette error for the color palette applied to the input image, or maxError,
//   whichever is lesser.
// -----------------------------------------------------------------------------------------------
double RX_API RxComputePaletteError(
	RxReduction   *reduction,
	const COLOR32 *px,
	unsigned int   width,
	unsigned int   height,
	const COLOR32 *palette,
	unsigned int   nColors,
	double         maxError
);

// -----------------------------------------------------------------------------------------------
// Name: RxHistComputePaletteError
//
// Compute palette error on a histogram for a YIQ palette. The histogram must be finalized before
// calling this function.
//
// Parameters:
//   reduction     The color reduction context.
//   palette       The color palette, as RGB colors.
//   nColors       The number of palette colors.
//   maxError      The maximum error to return. When the calculated error would exceed this, then
//                 maxError is returned.
//
// Returns:
//   The total palette error for the color palette applied to the input image, or maxError,
//   whichever is lesser.
// -----------------------------------------------------------------------------------------------
double RX_API RxHistComputePaletteError(
	RxReduction   *reduction,
	const COLOR32 *palette,
	unsigned int   nColors,
	double         maxError
);

// -----------------------------------------------------------------------------------------------
// Name: RxHistComputePaletteErrorYiq
//
// Compute palette error on a histogram for a YIQ palette. The histogram must be finalized before
// calling this function.
//
// Parameters:
//   reduction     The color reduction context.
//   yiqPalette    The color palette, as YIQ colors.
//   nColors       The number of palette colors.
//   maxError      The maximum error to return. When the calculated error would exceed this, then
//                 maxError is returned.
//
// Returns:
//   The total palette error for the color palette applied to the reduction context's histogram,
//   or maxError, whichever is lesser.
// -----------------------------------------------------------------------------------------------
double RX_API RxHistComputePaletteErrorYiq(
	RxReduction      *reduction,
	const RxYiqColor *palette,
	unsigned int      nColors,
	double            maxError
);

// -----------------------------------------------------------------------------------------------
// Name: RxReduceImage
//
// Reduce the colors of image according to a given color palette. This function optionally writes
// the indexed color values to an array with the same dimension as the input image.
//
// When layered palettes are used, this function expects the px parameter to point to n
// concatenated images, when n layers are used. The palette parameter is expected to point to
// a color palette subscripted as [layer][i]. The width and height parameters reflect the size
// of one individual layer.
//
// If using the output of a prior call to RxComputePalette, the palette does not need to be
// explicitly loaded before calling.
//
// Parameters:
//   reduction     The color reduction context.
//   px            The image pixels.
//   indices       The output indexed buffer (optional). This may be set to NULL.
//   width         The image width.
//   height        The image height.
//   flag          Color reduction flag.
//   diffuse       The error diffusion amount, from 0 to 1. Set to 0 to disable dithering.
// -----------------------------------------------------------------------------------------------
RxStatus RX_API RxReduceImage(
	RxReduction   *reduction,
	COLOR32       *px,
	int           *indices,
	unsigned int   width,
	unsigned int   height,
	RxFlag         flag,
	float          diffuse
);

// -----------------------------------------------------------------------------------------------
// Name: RxPaletteLoad
//
// Loads a color palette into the color reduction context. The loaded palette is used by
// functions like RxPaletteFindClosestColor. When the palette is no longer used, free it using
// the RxPaletteFree function.
//
// The first color in the palette is ignored when the alpha mode for the color reduction context
// is RX_ALPHA_RESERVE. Set the alpha mode before calling this function.
//
// When layered palettes are used, the color palette is subscripted as [layer][i]. For example,
// when the number of colors is specified as 64 and there are 3 palette layers, the input palette
// must be 192 colors in size.
//
// Parameters:
//   reduction     The color reduction context
//   pltt          The color palette to load, as RGBA colors.
//   nColors       The number of colors in the color palette to load.
// -----------------------------------------------------------------------------------------------
RxStatus RX_API RxPaletteLoad(
	RxReduction   *reduction,
	const COLOR32 *pltt,
	unsigned int   nColors
);

// -----------------------------------------------------------------------------------------------
// Name: RxPaletteFindClosestColor
//
// Finds the closest color in the loaded palette to the specified color.
//
// This function is only applicable when layered palettes are not used. When using layered
// palettes, instead of RxPaletteFindClosestColorYiq.
//
// Parameters:
//   reduction     The color reduction context
//   color         The color to search for
//   outDiff       A pointer that receives the distance to the most similar color. This may be
//                 NULL to discard the distance.
//
// Returns:
//   The index of the most similar color in the color palette.
// -----------------------------------------------------------------------------------------------
unsigned int RX_API RxPaletteFindClosestColor(
	RxReduction *reduction,
	COLOR32      color,
	double      *outDiff
);

// -----------------------------------------------------------------------------------------------
// Name: RxPaletteFindClosestColorYiq
//
// Finds the closest color in the loaded palette to the specified color in YIQ space.
//
// When layered palettes are used, the color parameter should point to an array of n colors,
// where n is the number of palette layers. 
//
// Parameters:
//   reduction     The color reduction context
//   color         The color to search for
//   outDiff       A pointer that receives the distance to the most similar color. This may be
//                 NULL to discard the distance.
//
// Returns:
//   The index of the most similar color in the color palette.
// -----------------------------------------------------------------------------------------------
unsigned int RX_API RxPaletteFindClosestColorYiq(
	RxReduction      *reduction,
	const RxYiqColor *color,
	double           *outDiff
);

// -----------------------------------------------------------------------------------------------
// Name: RxPaletteGetColor
//
// Gets the color in the palette pointed to by the given index. The iLayer parameter should be in
// the range of 0 to n-1, for n layers.
//
// Parameters:
//   reduction     The color reduction context
//   iLayer        The palette layer index
//   iColor        The palette color index
//
// Returns:
//   The color at the given index.
// -----------------------------------------------------------------------------------------------
COLOR32 RX_API RxPaletteGetColor(
	RxReduction *reduction,
	unsigned int iLayer,
	unsigned int iColor
);

// -----------------------------------------------------------------------------------------------
// Name: RxPaletteGetColorYiq
//
// Gets the color in the palette pointed to by the given index. The iLayer parameter should be in
// the range of 0 to n-1, for n layers.
//
// Parameters:
//   reduction     The color reduction context
//   iLayer        The palette layer index
//   iColor        The palette color index
//   col           A pointer to RxYiqColor receiving the color at the index
//
// Returns:
//   The color at the given index.
// -----------------------------------------------------------------------------------------------
RxStatus RX_API RxPaletteGetColorYiq(
	RxReduction *reduction,
	unsigned int iLayer,
	unsigned int iColor,
	RxYiqColor  *col
);

// -----------------------------------------------------------------------------------------------
// Name: RxPaletteFree
//
// Frees the palette loaded in the current reduction context.
//
// Parameters:
//   reduction     The color reduction context.
// -----------------------------------------------------------------------------------------------
void RX_API RxPaletteFree(
	RxReduction *reduction
);

// -----------------------------------------------------------------------------------------------
// Name: RxFree
//
// Frees all resources held by a color reduction context. Only call this function on the return
// value of RxNew.
//
// Parameters:
//   reduction     The color reduction context to be freed
// -----------------------------------------------------------------------------------------------
void RX_API RxFree(
	RxReduction *reduction
);


// -----------------------------------------------------------------------------------------------
// Color Reduction Global Functions
//
// The functions below are the "global" functions, those that do not operate on a color reduction
// context. These routines do not maintain any information across function calls and are indented
// for ease of use. For more complex functionality, use an equivalent non-global function.
//
// Each of the global functions allocates a color reduction context internally and calls to the 
// non-global routines to carry out tasks.
// -----------------------------------------------------------------------------------------------


// -----------------------------------------------------------------------------------------------
// Name: RxGlbCreatePalette
//
// Creates a color palette for an image without reserving any color slots for transparency, with
// color balance parameters.
//
// Parameters:
//   px            The image pixels.
//   width         The image width.
//   height        The image height.
//   pal           The output palette buffer.
//   nColors       The size of the color palette to create.
//   balance       Balance settings. This may be NULL to use the default settings.
//   flag          Color reduction flags (see enum RxFlag).
//   pOutCols      Pointer to output number of colors (may be NULL).
//
// Returns:
//   The completed operation status.
// -----------------------------------------------------------------------------------------------
RxStatus RX_API RxGlbCreatePalette(
	const COLOR32          *px,
	unsigned int            width,
	unsigned int            height,
	COLOR32                *pal,
	unsigned int            nColors,
	const RxBalanceSetting *balance,
	RxFlag                  flag,
	unsigned int           *pOutCols
);

// -----------------------------------------------------------------------------------------------
// Name: RxGlbReduceImage
//
// Reduce the colors of image according to a given color palette. This function optionally writes
// the indexed color values to an array with the same dimension as the input image.
//
// Parameters:
//   px            The image pixels.
//   indices       The output indexed buffer (optional). This may be set to NULL.
//   width         The image width.
//   height        The image height.
//   palette       The color palette with which to reduce the image.
//   nColors       The number of colors in the color palette.
//   flag          Color reduction flag.
//   diffuse       The error diffusion amount, from 0 to 1. Set to 0 to disable dithering.
//   balance       The balance settings. This may be NULL to use the default settings.
// -----------------------------------------------------------------------------------------------
RxStatus RX_API RxGlbReduceImage(
	COLOR32                *px,
	int                    *indices,
	unsigned int            width,
	unsigned int            height,
	const COLOR32          *palette,
	unsigned int            nColors,
	RxFlag                  flag,
	float                   diffuse,
	const RxBalanceSetting *balance
);

// -----------------------------------------------------------------------------------------------
// Name: RxCreateMultiplePalettes
//
// Creates multiple palettes for an image for character map color reduction with user-provided
// balance, color balance, and color enhancement settings.
//
// Parameters:
//   px              The image pixels.
//   tilesX          The image width, in 8-pixel units.
//   tilesY          The image height, in 8-pixel units.
//   dest            The output color palette buffer.
//   paletteBase     The index of the first palette to generate.
//   nPalettes       The number of palettes to generate. This must be between 1 and 16.
//   paletteSize     The size of a color palette in the output.
//   nColsPerPalette The number of colors to generate for each palette.
//   paletteOffset   The index into a color palette of the first usable color.
//   useColor0       Enables using color 0 of the palette as an opaque color.
//   balance         The balance settings. This may be NULL to use the default settings.
//   progress        The output progress.
// -----------------------------------------------------------------------------------------------
void RX_API RxCreateMultiplePalettes(
	const COLOR32          *px,
	unsigned int            tilesX,
	unsigned int            tilesY,
	COLOR32                *dest,
	int                     paletteBase,
	int                     nPalettes,
	int                     paletteSize,
	int                     nColsPerPalette,
	int                     paletteOffset,
	RxBool                  useColor0,
	const RxBalanceSetting *balance,
	volatile int           *progress
);
