/***************************************************************************
 * ROM Properties Page shell extension. (libromdata)                       *
 * wiiu_structs.h: Nintendo Wii U data structures.                         *
 *                                                                         *
 * Copyright (c) 2016-2025 by David Korth.                                 *
 * SPDX-License-Identifier: GPL-2.0-or-later                               *
 ***************************************************************************/

#pragma once

#include <stdint.h>
#include "common.h"

#include "nintendo_system_id.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Nintendo Wii U disc header. (Retail games only!)
 * Reference: https://github.com/maki-chan/wudecrypt/blob/master/main.c
 * 
 * All fields are big-endian.
 * NOTE: Strings are NOT null-terminated!
 */
#pragma pack(1)	// NOTE: Some compilers pad this structure to a multiple of 4 bytes
#define WIIU_MAGIC 'WUP-'
typedef struct _WiiU_DiscHeader {
	union RP_PACKED {
		uint32_t magic;		// [0x000] 'WUP-'
		char id[10];		// [0x000] "WUP-P-xxxx"
		struct RP_PACKED {
			char wup[3];	// [0x000] "WUP"
			char hyphen1;	// [0x003] '-'
			char p;		// [0x004] 'P'
			char hyphen2;	// [0x005] '-'
			char id4[4];	// [0x006] "xxxx"
		};
	};
	char hyphen3;		// [0x00A]
	char version[2];	// [0x00B] Version number, in ASCII (e.g. "00")
	char hyphen4;		// [0x00D]
	union {
		struct {
			char os_version[3];	// [0x00E] Required OS version, in ASCII (e.g. "551")
			char region[3];		// [0x011] Region code, in ASCII ("USA", "EUR") (TODO: Is this the enforced region?)
			char hyphen5;		// [0x014]
			char disc_number;	// [0x015] Disc number, in ASCII (TODO: Verify?)
		};
		char os_update_full[8];		// [0x00E] Full OS update field
	};
} WiiU_DiscHeader;
ASSERT_STRUCT(WiiU_DiscHeader, 22);
#pragma pack()

// Secondary Wii U disc magic at 0x10000.
#define WIIU_SECONDARY_MAGIC 0xCC549EB9

/**
 * Wii U CMD group entry (for v1 TMD)
 *
 * All fields are big-endian.
 */
typedef struct _WUP_CMD_GroupEntry {
	uint16_t offset;		// [0x000] Offset of the CMD group
	uint16_t nbr_cont;		// [0x002] Number of CMDs in the group
	uint8_t sha256_hash[32];	// [0x004] SHA-256 hash of the CMDs in the group
} WUP_CMD_GroupEntry;
ASSERT_STRUCT(WUP_CMD_GroupEntry, 36);

/**
 * Wii U CMD group header (for v1 TMD)
 *
 * All fields are big-endian.
 */
#pragma pack(1)
typedef struct _WUP_CMD_GroupHeader {
	uint8_t sha256_hash[32];	// [0x000] SHA-256 hash of CMD groups
	WUP_CMD_GroupEntry entries[64];	// [0x020] Up to 64 CMD group entries
} WUP_CMD_GroupHeader;
ASSERT_STRUCT(WUP_CMD_GroupHeader, 2336);
#pragma pack()

/**
 * Wii U content entry (Stored after the TMD) (v1)
 * Reference: https://wiibrew.org/wiki/Title_metadata
 *
 * All fields are big-endian.
 */
typedef struct _WUP_Content_Entry {
	uint32_t content_id;		// [0x000] Content ID
	uint16_t index;			// [0x004] Index
	uint16_t type;			// [0x006] Type (see RVL_Content_Type_e)
	uint64_t size;			// [0x008] Size
	uint8_t sha1_hash[20];		// [0x010] SHA-1 hash of the content (installed) or H3 table (disc).
	uint8_t unused[12];		// [0x024] Unused. (Maybe it was going to be used for SHA-256?)
} WUP_Content_Entry;
ASSERT_STRUCT(WUP_Content_Entry, 48);

/**
 * Wii U FST: Header
 * Reference: https://wiiubrew.org/wiki/FST
 *
 * All fields are big-endian.
 */
#define WUP_FST_MAGIC 0x46535400	// 'FST\x00'
typedef struct _WUP_FST_Header {
	uint32_t magic;			// [0x000] Magic number: 'FST\x00'
	uint32_t file_offset_factor;	// [0x004] File offsets must be multiplied by this value.
					//         Usually 0x20; some titles have 0x01.
	uint32_t sec_header_count;	// [0x008] Number of secondary headers
					//         Usually one per TMD content entry
	uint16_t unknown;		// [0x00C] Unknown (0x0100?)
	uint8_t reserved[18];		// [0x00E] Zeroes
} WUP_FST_Header;
ASSERT_STRUCT(WUP_FST_Header, 32);

/**
 * Wii U FST: Secondary header
 * There's usually one per TMD content entry.
 * References:
 * - https://wiiubrew.org/wiki/FST
 * - https://github.com/ihaveamac/wiiu-things/wiki/FST
 *
 * All fields are big-endian.
 */
typedef struct _WUP_FST_SecondaryHeader {
	uint32_t offset;			// [0x000] Offset, in sectors on the current partition
	uint32_t size;				// [0x004] Size, in sectors
	Nintendo_TitleID_BE_t owner_tid;	// [0x008] Owner title ID (sometimes zero)
	uint32_t group_id;			// [0x010] Group ID (sometimes zero)
	uint16_t flags;				// [0x014] Flags (see WUP_FST_SecondaryHeader_Flags_e)
	uint8_t reserved[10];			// [0x016] Zeroes
} WUP_FST_SecondaryHeader;
ASSERT_STRUCT(WUP_FST_SecondaryHeader, 32);

/**
 * Wii U FST: Secondary header: Flags
 */
typedef enum {
	WUP_FST_SECONDARYHEADER_FLAG_FIRST_CONTENT	= 0x0000,	// (usually)
	WUP_FST_SECONDARYHEADER_FLAG_NO_HASH_TREE	= 0x0100,	// content has no hash tree
	WUP_FST_SECONDARYHEADER_FLAG_HAS_HASH_TREE	= 0x0200,	// content has a hash tree
} WUP_FST_SecondaryHeader_Flags_e;

/**
 * Wii U FST: File/directory entry
 * References:
 * - https://wiiubrew.org/wiki/FST
 * - https://github.com/ihaveamac/wiiu-things/wiki/FST
 *
 * All fields are big-endian.
 */
typedef struct _WUP_FST_Entry {
	uint32_t file_type_name_offset;		// [0x000] MSB = type; low 24 bits = name offset
	union {
		struct {
			uint32_t unused;		// Unused
			uint32_t file_count;		// File count
		} root_dir;
		struct {
			uint32_t unused;		// Unused
			uint32_t next_offset;		// Index of the next entry in the current directory.
		} dir;
		struct {
			uint32_t offset;		// File offset (multiply by file_offset_factor)
			uint32_t size;			// File size, in bytes
		} file;
	};
	uint16_t flags;				// [0x00C] Flags (see WUP_FST_Entry_Flags_e)
	uint16_t storage_cluster_index;		// [0x00E] Storage cluster index
} WUP_FST_Entry;
ASSERT_STRUCT(WUP_FST_Entry, 16);

/**
 * Wii U FST: File/directory entry: Type (high byte of file_type_name_offset)
 */
typedef enum {
	WUP_FST_ENTRY_TYPE_FILE		= 0x00,
	WUP_FST_ENTRY_TYPE_DIRECTORY	= 0x01,
	WUP_FST_ENTRY_TYPE_WII_VC	= 0x02,	// .nfs file
	WUP_FST_ENTRY_TYPE_DELETED	= 0x80,	// for title updates that remove files
} WUP_FST_Entry_Type_e;

/**
 * Wii U FST: File/directory entry: Flags
 */
typedef enum {
	// NOTE: Some documents refer to these as "permission" values,
	// using Unix-style permissions (but with hex instead of octal).
	WUP_FST_ENTRY_FLAG_OFFSET_IN_BYTES	= 0x004,	// Offset is in bytes; don't multiply by file_offset_factor.
	WUP_FST_ENTRY_FLAG_HASH_TREE_META	= 0x040,	// Content has hash tree (used for items in /meta)
	WUP_FST_ENTRY_FLAG_HASH_TREE_CONTENT	= 0x400,	// Content has hash tree (used for items in /content)
} WUP_FST_Entry_Flags_e;

/**
 * Wii U: H3 content blocks
 *
 * All fields are big-endian.
 */
typedef struct _WUP_H3_Content_Block {
	// One hash block covers a 1 MB superblock.
	// IV starts in hashes.h0[block number % 16].
	// NOTE: All hashes are SHA-1.
	struct {
		// 16 H0 hashes, each of which covers the data area (63 KB) of one 64 KB block.
		// For every megabyte of data, all 64 KB blocks have the same H0 hashes.
		uint8_t h0[16][20];
		// 16 H1 hashes, each of which covers the H0 table for a given 1 MB block.
		// For every 16 MB of data, all 64 KB blocks have the same H1 hashes.
		uint8_t h1[16][20];
		// 16 H2 hashes, each of which covers the H1 table for a given 16 MB block.
		// For every 256 MB of data, all 64 KB blocks have the same H2 hashes.
		uint8_t h2[16][20];

		// Unused
		uint8_t unused[64];
	} hashes;
	uint8_t data[0xFC00];
} WUP_H3_Content_Block;
ASSERT_STRUCT(WUP_H3_Content_Block, 65536);

#define WUP_H3_SECTOR_SIZE_ENCRYPTED 0x10000
#define WUP_H3_SECTOR_SIZE_DECRYPTED 0xFC00
#define WUP_H3_SECTOR_SIZE_DECRYPTED_OFFSET 0x400

#ifdef __cplusplus
}
#endif
