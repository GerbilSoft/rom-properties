/***************************************************************************
 * ROM Properties Page shell extension. (rp-stub)                          *
 * rp-stub.c: Stub program to invoke the rom-properties library.           *
 *                                                                         *
 * Copyright (c) 2016-2026 by David Korth.                                 *
 * SPDX-License-Identifier: GPL-2.0-or-later                               *
 ***************************************************************************/

/**
 * rp-stub.c is a wrapper program for the Linux plugins.
 * It parses the command line and then searches for installed
 * rom-properties libraries. If found, it runs the requested
 * function from the library.
 */
#include "config.libc.h"
#include "config.version.h"
#include "git.h"

#include "common.h"	// for ARRAY_SIZE() and likely()

#include "libi18n/i18n.hpp"
#include "librptext/strfuncs.h"	// for strlcat()
#include "libunixcommon/dll-search.h"
#include "stdboolx.h"

// OS-specific security options
#include "rp-stub_secure.h"

// RPCT error code strings
#include "RPCT_data.h"

// C includes
#include <dlfcn.h>
#include <errno.h>
#include <getopt.h>
#include <locale.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "tcharx.h"	// for RP_DIR_SEPARATOR

// libfmt
#include "fmt/fmt-c.h"

// for __GLIBC__
#ifdef HAVE_FEATURES_H
#  include <features.h>
#endif /* HAVE_FEATURES_H */

/**
 * Program mode
 */
typedef enum {
	MODE_THUMBNAIL		= 0,
	MODE_CONFIG		= 1,
	MODE_ROMDATAVIEW	= 2,
} RpStubProgramMode;
static RpStubProgramMode mode = MODE_THUMBNAIL;

// Is debug logging enabled?
static bool is_debug = false;

/**
 * rp_create_thumbnail2() flags
 */
typedef enum ATTR_FLAG_ENUM {
	RPCT_FLAG_NO_XDG_THUMBNAIL_METADATA	= (1U << 0),	/*< Don't add XDG thumbnail metadata */
	RPCT_FLAG_NO_BAD_FS_CHECK		= (1U << 1),	/*< Don't check for bad file systems (also force-enables directories) */
} RpCreateThumbnailFlags;

/**
 * rp_create_thumbnail2() function pointer. (v2)
 * @param source_file Source file (UTF-8)
 * @param output_file Output file (UTF-8)
 * @param maximum_size Maximum size
 * @param flags Flags (see RpCreateThumbnailFlags)
 * @return 0 on success; non-zero on error.
 */
typedef int (RP_C_API *PFN_RP_CREATE_THUMBNAIL2)(const char *source_file, const char *output_file, int maximum_size, unsigned int flags);

/**
 * rp_show_config_dialog() function pointer. (Unix/Linux version)
 * @param argc
 * @param argv
 * @return 0 on success; non-zero on error.
 */
typedef int (RP_C_API *PFN_RP_SHOW_CONFIG_DIALOG)(int argc, char *argv[]);

/**
 * rp_show_RomDataView_dialog() function pointer. (Unix/Linux version)
 * TODO: Change it to just a single parameter with a filename?
 * @param argc
 * @param argv
 * @return 0 on success; non-zero on error.
 */
typedef int (RP_C_API *PFN_RP_SHOW_ROMDATAVIEW_DIALOG)(int argc, char *argv[]);

static void show_version(void)
{
	puts(RP_DESCRIPTION);
	puts(C_("rp_stub", "Shared library stub program."));
	puts(C_("rp-stub", "Copyright (c) 2016-2026 by David Korth."));
	putchar('\n');
	fmt_print(stdout, C_("rp-stub", "rom-properties version: {:s}"), RP_VERSION_STRING);
	putchar('\n');
#ifdef RP_GIT_VERSION
	puts(RP_GIT_VERSION);
#  ifdef RP_GIT_DESCRIBE
	puts(RP_GIT_DESCRIBE);
#  endif /* RP_GIT_DESCRIBE */
#endif /* RP_GIT_VERSION */
	putchar('\n');
	puts(C_("rp-stub",
		"This program is licensed under the GNU GPL v2.\n"
		"See https://www.gnu.org/licenses/old-licenses/gpl-2.0.html for more information."));
}

static void show_help(const char *argv0)
{
	// TODO: Print to stderr, similar to rpcli?
	show_version();
	putchar('\n');
	if (mode != MODE_CONFIG) {
		fmt_print(stdout, C_("rp-stub|Help", "Usage: {:s} [-s size] source_file output_file"), argv0);
		putchar('\n');
		putchar('\n');
		puts(C_("rp-stub|Help",
			"If source_file is a supported ROM image, a thumbnail is\n"
			"extracted and saved as output_file."));
		putchar('\n');

		struct opt_t {
			const char *opt;
			const char *desc;
		};
		static const struct opt_t thumb_opts[] = {
			{"  -s, --size",	NOP_C_("rp-stub|Help", "Maximum thumbnail size. (default is 256px) [0 for full image]")},
			{"  -a, --autoext",	NOP_C_("rp-stub|Help", "Generate the output filename based on the source filename.")},
			{"               ",	NOP_C_("rp-stub|Help", "(WARNING: May overwrite an existing file without prompting.)")},
			{"  -n, --noxdg",	NOP_C_("rp-stub|Help", "Don't include XDG thumbnail metadata.")},
			{"  -F, --nobadfs",	NOP_C_("rp-stub|Help", "Don't check for slow (aka \"bad\") file systems.")},
			{"               ",	NOP_C_("rp-stub|Help", "(Also force-enables directory thumbnailing.)")},
		};
		static const struct opt_t *const thumb_opts_end = &thumb_opts[ARRAY_SIZE(thumb_opts)];

		puts(C_("rp-stub|Help", "Thumbnailing options:"));
		for (const struct opt_t *p = thumb_opts; p != thumb_opts_end; p++) {
			fputs(p->opt, stdout);
			fputs("\t\t", stdout);
			puts(pgettext_expr("rp-stub|Help", p->desc));
		}
		putchar('\n');

		static const struct opt_t other_opts[] = {
			{"  -c, --config",	NOP_C_("rp-stub|Help", "Show the configuration dialog instead of thumbnailing.")},
			{"  -d, --debug",	NOP_C_("rp-stub|Help", "Show debug output when searching for rom-properties.")},
			{"  -R, --RomDataView",	NOP_C_("rp-stub|Help", "Show the RomDataView test dialog. (for debugging!)")},
			{"  -h, --help",	NOP_C_("rp-stub|Help", "Display this help and exit.")},
			{"  -V, --version",	NOP_C_("rp-stub|Help", "Output version information and exit.")},
		};
		static const struct opt_t *const other_opts_end = &other_opts[ARRAY_SIZE(other_opts)];

		puts(C_("rp-stub|Help", "Other options:"));
		for (const struct opt_t *p = other_opts; p != other_opts_end; p++) {
			fputs(p->opt, stdout);
			putchar('\t');
			if (likely(p->opt[3] != 'R')) {
				putchar('\t');
			}
			puts(pgettext_expr("rp-stub|Help", p->desc));
		}
	} else {
		fmt_print(stdout, C_("rp-stub|Help", "Usage: {:s}"), argv0);
		fputs("\n\n", stdout);
		puts(C_("rp-stub|Help",
			"When invoked as rp-config, this program will open the configuration dialog\n"
			"using an installed plugin that most closely matches the currently running\n"
			"desktop environment."));
	}
}

/**
 * Debug print function for rp_dll_search().
 * @param level Debug level
 * @param format Format string
 * @param ... Format arguments
 * @return vfprintf() return value.
 */
static int ATTR_PRINTF(2, 3) fnDebug(int level, const char *format, ...)
{
	if (level < LEVEL_ERROR && !is_debug)
		return 0;

	va_list args;
	va_start(args, format);
	int ret = vfprintf(stderr, format, args);
	fputc('\n', stderr);
	va_end(args);

	return ret;
}

/**
 * Show an option parser error message, with no format arguments.
 * @param argv0 argv[0]
 * @param msg Error message (If NULL, only prints the "more information" line)
 * @return vfprintf() return value.
 */
static int print_opt_error(const char *argv0, const char *msg)
{
	int ret = 0;

	if (msg) {
		// NOTE: Not translating the program name formatting.
		fprintf(stderr, "%s: ", argv0);
		fputs(msg, stderr);
		fputc('\n', stderr);
	}

	fmt_print(stderr, C_("rp-stub", "Try '{:s} --help' for more information."), argv0);
	fputc('\n', stderr);
	return ret;
}

/**
 * Show an option parser error message, with one string format argument.
 * @param argv0 argv[0]
 * @param format fmtlib format string (If NULL, only prints the "more information" line)
 * @param param0 Format argument 0
 * @return vfprintf() return value.
 */
static int print_opt_error_1strparam(const char *argv0, const char *format, const char *param0)
{
	int ret = 0;

	if (format) {
		// NOTE: Not translating the program name formatting.
		fprintf(stderr, "%s: ", argv0);
		fmt_print(stderr, format, param0);
		fputc('\n', stderr);
	}

	fmt_print(stderr, C_("rp-stub", "Try '{:s} --help' for more information."), argv0);
	fputc('\n', stderr);
	return ret;
}

int main(int argc, char *argv[])
{
	/**
	 * Command line syntax:
	 * - Thumbnail: rp-stub [-s size] path output
	 * - Config:    rp-stub -c
	 *
	 * If invoked as 'rp-config', the configuration dialog
	 * will be shown instead of thumbnailing.
	 *
	 * TODO: Support URIs in addition to paths?
	 */

	// glibc's OUTPUT_CHARSET functionality is not supported.
	// NOTE: Also present in libintl and GNU gettext, not just glibc.
	unsetenv("OUTPUT_CHARSET");

	if (getuid() == 0 || geteuid() == 0) {
		fprintf(stderr, "*** %s does not support running as root.\n", argv[0]);
		return EXIT_FAILURE;
	}

	// Set the C locale.
	// TODO: Stub may need to set the C++ locale.
	setlocale(LC_ALL, "");
#ifdef _WIN32
	// NOTE: Revert LC_CTYPE to "C" to fix UTF-8 output.
	// (Needed for MSVC 2022; does nothing for MinGW-w64 11.0.0)
	setlocale(LC_CTYPE, "C");
#endif /* _WIN32 */

	// Initialize i18n.
	rp_i18n_init();

	// Check if we were invoked as 'rp-config'.
	const char *argv0 = argv[0];
	const char *slash = strrchr(argv0, '/');
	if (slash) {
		// Ignore the subdirectories.
		argv0 = slash + 1;
	}
	if (!strcmp(argv0, "rp-config")) {
		// Invoked as rp-config.
		mode = MODE_CONFIG;
	}

	static const struct option long_options[] = {
		{"size",	required_argument,	NULL, 's'},
		{"autoext",	no_argument,		NULL, 'a'},
		{"noxdg",	no_argument,		NULL, 'n'},
		{"nobadfs",	no_argument,		NULL, 'F'},
		{"config",	no_argument,		NULL, 'c'},
		{"RomDataView",	no_argument,		NULL, 'R'},
		{"debug",	no_argument,		NULL, 'd'},
		{"help",	no_argument,		NULL, 'h'},
		{"version",	no_argument,		NULL, 'V'},
		// TODO: Option to scan for installed plugins.

		{NULL, 0, NULL, 0}
	};

	// Default to 256x256.
	int maximum_size = 256;
	unsigned int flags = 0;
	bool autoext = false;
	int c, option_index;
	while ((c = getopt_long(argc, argv, "s:acdnhFRV", long_options, &option_index)) != -1) {
		switch (c) {
			case 's': {
				char *endptr = NULL;
				errno = 0;
				long lTmp = (int)strtol(optarg, &endptr, 10);
				if (errno == ERANGE || *endptr != 0) {
					print_opt_error_1strparam(argv[0], C_("rp-stub", "invalid size '{:s}'"), optarg);
					return EXIT_FAILURE;
				} else if (lTmp < 0 || lTmp > 32768) {
					print_opt_error_1strparam(argv[0], C_("rp-stub", "size '{:s}' is out of range"), optarg);
					return EXIT_FAILURE;
				}
				maximum_size = (int)lTmp;
				break;
			}

			case 'a':
				// Automatic output filename creation.
				autoext = true;
				break;

			case 'c':
				// Show the configuration dialog.
				mode = MODE_CONFIG;
				break;

			case 'd':
				// Enable debug output.
				is_debug = true;
				break;

			case 'h':
				show_help(argv[0]);
				return EXIT_SUCCESS;

			case 'n':
				// Don't add XDG thumbnail metadata.
				flags |= RPCT_FLAG_NO_XDG_THUMBNAIL_METADATA;
				break;

			case 'F':
				// Don't check for bad file systems.
				flags |= RPCT_FLAG_NO_BAD_FS_CHECK;
				break;

			case 'R':
				// Show the RomDataView test dialog.
				mode = MODE_ROMDATAVIEW;
				break;

			case 'V':
				show_version();
				return EXIT_SUCCESS;

			case '?':
			default:
				// Unrecognized option.
				print_opt_error(argv[0], NULL);
				return EXIT_FAILURE;
		}
	}

	// Enable security options.
	// TODO: Check for '-c' first, then enable options and reparse?
	// TODO: Options for RomDataView mode?
	rp_stub_do_security_options(mode == MODE_CONFIG);

	if (mode == MODE_THUMBNAIL) {
		// Thumbnailing mode.
		// We must have 2 filenames specified.
		if (optind == argc) {
			print_opt_error(argv[0], C_("rp-stub", "missing source and output file parameters"));
			return EXIT_FAILURE;
		} else if (optind+1 == argc && !autoext) {
			print_opt_error(argv[0], C_("rp-stub", "missing output file parameter"));
			return EXIT_FAILURE;
		} else if (optind+2 == argc && autoext) {
			print_opt_error(argv[0], C_("rp-stub", "--autoext and output file specified"));
			return EXIT_FAILURE;
		} else if (optind+3 < argc) {
			print_opt_error(argv[0], C_("rp-stub", "too many parameters specified"));
			return EXIT_FAILURE;
		}
	}

	// Search for a usable rom-properties library.
	// TODO: Desktop override option?
	const char *symname;
	switch (mode) {
		default:
		case MODE_THUMBNAIL:
			symname = "rp_create_thumbnail2";
			break;
		case MODE_CONFIG:
			symname = "rp_show_config_dialog";
			break;
		case MODE_ROMDATAVIEW:
			symname = "rp_show_RomDataView_dialog";
			break;
	}

	void *pDll = NULL, *pfn = NULL;
	int ret = rp_dll_search(symname, &pDll, &pfn, fnDebug);
	if (ret != 0) {
		return ret;
	}

	switch (mode) {
		default:
		case MODE_THUMBNAIL: {
#ifdef __GLIBC__
			// Reduce /etc/localtime stat() calls.
			// NOTE: Only for thumbnailing mode, since the process doesn't persist.
			// References:
			// - https://lwn.net/Articles/944499/
			// - https://gitlab.com/procps-ng/procps/-/merge_requests/119
			setenv("TZ", ":/etc/localtime", 0);
#endif /* __GLIBC__ */

			// Create the thumbnail.
			const char *const source_file = argv[optind];
			char *output_file;
			if (autoext) {
				// Create the output filename based on the input filename.
				size_t output_len = strlen(source_file);
				output_file = malloc(output_len + 16);
				strcpy(output_file, source_file);

				// Find the current extension and replace it.
				char *const dotpos = strrchr(output_file, '.');
				if (!dotpos) {
					// No file extension. Add it.
					strlcat(output_file, ".png", output_len + 16);
				} else {
					// If the dot is after the last slash, we already have a file extension.
					// Otherwise, we don't have one, and need to add it.
					char *const slashpos = strrchr(output_file, RP_DIR_SEPARATOR);
					if (slashpos < dotpos) {
						// We already have a file extension.
						strcpy(dotpos, ".png");
					} else {
						// No file extension.
						strlcat(output_file, ".png", output_len + 16);
					}
				}
			} else {
				// Use the specified output filename.
				output_file = argv[optind+1];
			}

			if (is_debug) {
				// tr: NOTE: Not positional. Don't change argument positions!
				// tr: Only localize "Calling function:".
				fmt_print(stderr, C_("rp-stub", "Calling function: {:s}(\"{:s}\", \"{:s}\", {:d}, {:d});"),
					symname, source_file, output_file, maximum_size, flags);
				fputc('\n', stderr);
			}
			ret = ((PFN_RP_CREATE_THUMBNAIL2)pfn)(source_file, output_file, maximum_size, flags);

			if (autoext) {
				free(output_file);
			}
			break;
		}

		case MODE_CONFIG:
			// Show the configuration dialog.
			if (is_debug) {
				fmt_print(stderr, C_("rp-stub", "Calling function: {:s}();"), symname);
				fputc('\n', stderr);
			}
			// NOTE: argc/argv may be manipulated by getopt().
			// TODO: New argv[] with [0] == argv[0], [1] == optind
			ret = ((PFN_RP_SHOW_CONFIG_DIALOG)pfn)(argc, argv);
			break;

		case MODE_ROMDATAVIEW:
			// Show the configuration dialog.
			if (is_debug) {
				fmt_print(stderr, C_("rp-stub", "Calling function: {:s}();"), symname);
				fputc('\n', stderr);
			}
			// NOTE: argc/argv may be manipulated by getopt().
			// TODO: New argv[] with [0] == argv[0], [1] == optind
			ret = ((PFN_RP_SHOW_ROMDATAVIEW_DIALOG)pfn)(argc, argv);
			break;
	}

	dlclose(pDll);
	if (ret == 0) {
		if (is_debug) {
			// tr: {0:s} == function name, {1:d} == return value
			fmt_print(stderr, C_("rp-stub", "{0:s}() returned {1:d}."), symname, ret);
			fputc('\n', stderr);
		}
	} else {
		bool found_error_code = false;
		if (mode == MODE_THUMBNAIL) {
			// Check for a description of this error code.
			if (ret >= 0 && ret < ARRAY_SIZE_I(RPCT_Err_String_offtbl) && RPCT_Err_String_offtbl[ret].name_idx != 0) {
				// Found a description.
				found_error_code = true;

				if (RPCT_Err_String_offtbl[ret].desc_idx != 0) {
					// tr: {0:s} == function name, {1:d} == return value, {2:s} == error code name, {3:s} == error code description
					fmt_print(stderr, C_("rp-stub", "*** ERROR: {0:s}() returned {1:d}: {2:s} - {3:s}"),
						symname, ret,
						&RPCT_error_code_strtbl[RPCT_Err_String_offtbl[ret].name_idx],
						&RPCT_error_code_strtbl[RPCT_Err_String_offtbl[ret].desc_idx]);
				} else {
					// tr: {0:s} == function name, {1:d} == return value, {2:s} == error code name
					fmt_print(stderr, C_("rp-stub", "*** ERROR: {0:s}() returned {1:d}: {2:s}"),
						symname, ret,
						&RPCT_error_code_strtbl[RPCT_Err_String_offtbl[ret].name_idx]);
				}
				fputc('\n', stderr);
			}
		}

		if (!found_error_code) {
			// No error code description found.
			// tr: {0:s} == function name, {1:d} == return value
			fmt_print(stderr, C_("rp-stub", "*** ERROR: {0:s}() returned {1:d}."), symname, ret);
			fputc('\n', stderr);
		}
	}
	return ret;
}
