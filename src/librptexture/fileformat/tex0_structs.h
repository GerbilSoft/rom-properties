/***************************************************************************
 * ROM Properties Page shell extension. (librptexture)                     *
 * tex0_structs.h: Nintendo TEX0 texture format data structures.           *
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
 * - https://mkwiiki.org/wiki/TEX0_(File_Format)
 */

// NOTE: TPL essentially contains multiple TEX0 images,
// though the headers are different.
// TODO: Consolidate common enums, etc?

/**
 * Nintendo TEX0 texture: File header
 * Reference: https://mkwiiki.org/wiki/TEX0_(File_Format)
 *
 * All fields are in big-endian.
 */
#define TEX0_MAGIC 'TEX0'
typedef struct _TEX0_FileHeader_t {
	uint32_t magic;			// [0x000] Magic (TEX0_MAGIC)
	uint32_t file_size;		// [0x004] Size of the TEX0 file (may be a subfile in e.g. a .brres)
	uint32_t version;		// [0x008] TEX0 version number (usually 3)
	int32_t offset_to_brres;	// [0x00C] Offset to outer .brres file (0 if none)
	uint32_t section_offset;	// [0x010] Section offsets (1 for v3 files) [TODO: v2?]
	uint32_t name_offset;		// [0x014] Offset to the name of this texture

	// Following the header is a TEX0_TextureHeader_v3.
} TEX0_FileHeader_t;
ASSERT_STRUCT(TEX0_FileHeader_t, 0x18);

/**
 * Nintendo TEX0 texture: Texture header struct (v3)
 * Reference: https://mkwiiki.org/wiki/TEX0_(File_Format)
 *
 * All fields are in big-endian.
 */
typedef struct _TEX0_TextureHeader_v3_t {
	uint32_t ci;		// [0x000] If 1, this is a CI image. (FIXME: No palette in the TEX0!)
	uint16_t width;		// [0x004] Texture width
	uint16_t height;	// [0x006] Texture height
	uint32_t format;	// [0x008] Texture format (see GCN_PixelFormat_e)
	uint32_t mipmaps;	// [0x00C] Number of mipmaps
	float min_mipmap;	// [0x010] Minimal mipmap used (always 0)
	float max_mipmap;	// [0x014] Maximum mipmap used
	uint32_t unused0;	// [0x018] "Offset to absolute path of intermediate file"???
} TEX0_TextureHeader_v3_t;
ASSERT_STRUCT(TEX0_TextureHeader_v3_t, 0x1C);

#ifdef __cplusplus
}
#endif
