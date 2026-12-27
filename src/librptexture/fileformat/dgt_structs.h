/***************************************************************************
 * ROM Properties Page shell extension. (librptexture)                     *
 * dgt_structs.h: Sega Digitizer 3 image format data structures.           *
 *                                                                         *
 * Copyright (c) 2026 by David Korth.                                      *
 * SPDX-License-Identifier: GPL-2.0-or-later                               *
 ***************************************************************************/

#pragma once

#include <stdint.h>
#include "common.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Reference:
 * - https://github.com/MorsGames/DeDigitizer
 */

/**
 * Sega Digitizer 3; File header
 * Reference: https://github.com/MorsGames/DeDigitizer
 *
 * All fields are in big-endian.
 */
#define DGT_SIGNATURE "DIGITIZER 3 Ver2"
typedef struct _DGT_FileHeader_t {
	uint32_t dataOffset;	// [0x000] Data start offset (relative to start of file)
	uint32_t imageCount;	// [0x004] 1 for single image; >1 for animated
	uint32_t dataSize;	// [0x008] Size of data
	uint32_t unknown_0;	// [0x00C]
	char signature[16];	// [0x010] Signature
} DGT_FileHeader_t;
ASSERT_STRUCT(DGT_FileHeader_t, 32);

/**
 * Sega Digitizer 3; Image header
 * Reference: https://github.com/MorsGames/DeDigitizer
 *
 * All fields are in big-endian.
 */
typedef struct _DGT_ImageHeader_t {
	uint32_t pixelOffset;	// [0x000] Pixel data start offset (relative to start of this header)
	uint16_t xpos;		// [0x004] Image X position
	uint16_t ypos;		// [0x006] Image Y position
	uint16_t width;		// [0x008] Image width, in pixels
	uint16_t height;	// [0x00A] Image height, in pixels
	uint16_t unknown_0;	// [0x00C]
	uint16_t index;		// [0x00E] Image index
	char name[16];		// [0x010] Image name (space-padded)
} DGT_ImageHeader_t;
ASSERT_STRUCT(DGT_ImageHeader_t, 32);

/**
 * Sega Digitizer 3: Palette entry
 *
 * Palette table is located after DGT_ImageHeader_t.
 * Variable size, depending on the distance between
 * DGT_ImageHeader_t and the pixel data start.
 *
 * All fields are in big-endian.
 */
typedef struct _DGT_PaletteEntry_t {
	uint16_t index;		// [0x000] Palette index
	uint16_t color;		// [0x002] Color value, in a custom 15-bit format. (Sega System C?)
} DGT_PaletteEntry_t;
ASSERT_STRUCT(DGT_PaletteEntry_t, 4);

#ifdef __cplusplus
}
#endif
