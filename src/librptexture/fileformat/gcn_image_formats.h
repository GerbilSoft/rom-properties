/***************************************************************************
 * ROM Properties Page shell extension. (librptexture)                     *
 * gcn_image_formats.h: Nintendo GameCube image format definitions.        *
 *                                                                         *
 * Copyright (c) 2017-2026 by David Korth.                                 *
 * SPDX-License-Identifier: GPL-2.0-or-later                               *
 ***************************************************************************/

#pragma once

#include <stdint.h>
#include "common.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Nintendo GameCube: Pixel format
 *
 * NOTE: RGBA8 and CI14x2 might not be supported by some
 * image/texture file formats.
 */
typedef enum {
	GCN_PIXELFORMAT_I4	= 0,	// I4, 8x8 tiles
	GCN_PIXELFORMAT_I8	= 1,	// I8, 8x4 tiles
	GCN_PIXELFORMAT_IA4	= 2,	// IA4, 8x4 tiles
	GCN_PIXELFORMAT_IA8	= 3,	// IA8, 4x4 tiles
	GCN_PIXELFORMAT_RGB565	= 4,	// RGB565, 4x4 tiles
	GCN_PIXELFORMAT_RGB5A3	= 5,	// RGB5A3, 4x4 tiles
	GCN_PIXELFORMAT_RGBA8	= 6,	// RGBA8 (4x4 tiles in two cache lines; first is AR, second is GB)
	GCN_PIXELFORMAT_CI4	= 8,	// CI4, 8x8 tiles
	GCN_PIXELFORMAT_CI8	= 9,	// CI8, 8x4 tiles
	GCN_PIXELFORMAT_CI14x2	= 10,	// CI14x2, 4x4 tiles
	GCN_PIXELFORMAT_CMPR	= 14,	// DXT1, 2x2 blocks of 4x4 tiles
} GCN_PixelFormat_e;

/**
 * Nintendo GameCube: Palette format
 */
typedef enum {
	GCN_PALETTEFORMAT_IA8		= 0,
	GCN_PALETTEFORMAT_RGB565	= 1,
	GCN_PALETTEFORMAT_RGB5A3	= 2,
} GCN_PaletteFormat_e;

#ifdef __cplusplus
}
#endif
