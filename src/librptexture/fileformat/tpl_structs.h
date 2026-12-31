/***************************************************************************
 * ROM Properties Page shell extension. (librptexture)                     *
 * tpl_structs.h: Nintendo TPL texture format data structures.             *
 *                                                                         *
 * Copyright (c) 2026 by David Korth.                                      *
 * SPDX-License-Identifier: GPL-2.0-or-later                               *
 ***************************************************************************/

#pragma once

#include <stdint.h>
#include "common.h"

#include "gcn_image_formats.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Reference:
 * - https://hitmen.c02.at/files/yagcd/yagcd/chap15.html#sec15.35
 */

/**
 * Nintendo TPL texture: File header
 * Reference: https://hitmen.c02.at/files/yagcd/yagcd/chap15.html#sec15.35
 *
 * All fields are in big-endian.
 */
#define TPL_MAGIC 0x0020AF30
typedef struct _TPL_FileHeader_t {
	uint32_t magic;		// [0x000] Magic (TPL_MAGIC)
	uint32_t num_textures;	// [0x004] Number of textures
	uint32_t header_size;	// [0x008] Header size (should be 12)

	// Following the header is `num_texture` instances of
	// TPL_TextureOffset_t.
} TPL_FileHeader_t;
ASSERT_STRUCT(TPL_FileHeader_t, 12);

/**
 * Nintendo TPL texture: Texture offset struct
 * Reference: https://hitmen.c02.at/files/yagcd/yagcd/chap15.html#sec15.35
 *
 * All fields are in big-endian.
 */
typedef struct _TPL_TextureOffset_t {
	uint32_t header_offset;		// [0x000] Texture header offset (absolute address)
	uint32_t palette_offset;	// [0x004] Palette offset (absolute address) (0 if none)
} TPL_TextureOffset_t;
ASSERT_STRUCT(TPL_TextureOffset_t, 8);

/**
 * Nintendo TPL texture: Texture header struct
 * Reference: https://hitmen.c02.at/files/yagcd/yagcd/chap15.html#sec15.35
 *
 * All fields are in big-endian.
 */
typedef struct _TPL_TextureHeader_t {
	uint16_t height;	// [0x000] Texture height
	uint16_t width;		// [0x002] Texture width
	uint32_t format;	// [0x004] Texture format (see GCN_PixelFormat_e)
	uint32_t data_offset;	// [0x008] Offset to texture data (absolute address)
	uint32_t wrap_s;	// [0x00C]
	uint32_t wrap_t;	// [0x010]
	uint32_t min_filter;	// [0x014]
	uint32_t mag_filter;	// [0x018]
	float lod_bias;		// [0x01C]
	uint8_t edge_lod;	// [0x020]
	uint8_t min_lod;	// [0x021]
	uint8_t max_lod;	// [0x022]
	uint8_t unpacked;	// [0x023]
} TPL_TextureHeader_t;
ASSERT_STRUCT(TPL_TextureHeader_t, 0x24);

/**
 * Nintendo TPL texture: Palette header struct
 * Reference: https://hitmen.c02.at/files/yagcd/yagcd/chap15.html#sec15.35
 *
 * All fields are in big-endian.
 */
typedef struct _TPL_PaletteHeader_t {
	uint16_t n_items;	// [0x000]
	uint8_t unpacked;	// [0x002]
	uint8_t pad;		// [0x003]
	uint32_t format;	// [0x004] Palette format (see GCN_PaletteFormat_e)
	uint32_t data_offset;	// [0x008] Offset to palette data (absolute address)
} TPL_PaletteHeader_t;
ASSERT_STRUCT(TPL_PaletteHeader_t, 12);

#ifdef __cplusplus
}
#endif
