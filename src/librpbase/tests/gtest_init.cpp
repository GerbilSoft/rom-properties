/***************************************************************************
 * ROM Properties Page shell extension. (librpbase/tests)                  *
 * gtest_init.cpp: Google Test initialization.                             *
 *                                                                         *
 * Copyright (c) 2016-2026 by David Korth.                                 *
 * SPDX-License-Identifier: GPL-2.0-or-later                               *
 ***************************************************************************/

#include "gtest_init.hpp"

#include "common.h"
#include "dll-macros.h"

// librpsecure
#include "librpsecure/os-secure.h"

#ifdef _WIN32
// GDI+ initialization.
// NOTE: Not linking to librptexture (libromdata).
#  include "libwin32common/RpWin32_sdk.h"
#  include "libwin32common/rp_versionhelpers.h"
// NOTE: Gdiplus requires min/max.
#  include <algorithm>
namespace Gdiplus {
        using std::min;
        using std::max;
}
#  include <comdef.h>
#  include <gdiplus.h>
#endif /* _WIN32 */

// libfmt
#include "rp-libfmt.h"

// C++ includes.
#include <locale>
#include <vector>
using std::locale;
using std::vector;

#ifdef _WIN32
static UINT old_console_output_cp = 0;
static void RestoreConsoleOutputCP(void)
{
	if (old_console_output_cp != 0) {
		SetConsoleOutputCP(old_console_output_cp);
	}
}
#endif /* _WIN32 */

#ifdef HAVE_SECCOMP
// Each unit test has to specify which set of syscalls are needed.
// The base set is always included.
// NOTE: This is a bitfield.

// Base syscall list for seccomp.
// These syscalls are needed for all tests.
static constexpr int16_t syscall_wl_base[] = {
	// Syscalls used by rom-properties unit tests.
	// TODO: Add more syscalls.
	// FIXME: glibc-2.31 uses 64-bit time syscalls that may not be
	// defined in earlier versions, including Ubuntu 14.04.
	SCMP_SYS(clock_gettime),
#if defined(__SNR_clock_gettime64)
	SCMP_SYS(clock_gettime64),
#elif defined(__NR_clock_gettime64)
	__NR_clock_gettime64,
#endif /* __SNR_clock_gettime64 || __NR_clock_gettime64 */
	SCMP_SYS(fcntl), SCMP_SYS(fcntl64),		// gcc profiling
	SCMP_SYS(futex),				// iconv_open()
#if defined(__SNR_futex_time64) || defined(__NR_futex_time64)
	SCMP_SYS(futex_time64),				// iconv_open()
#endif /* __SNR_futex_time64 || __NR_futex_time64 */
	SCMP_SYS(gettimeofday),	// 32-bit only? [testing::internal::GetTimeInMillis()]
	SCMP_SYS(mmap),		// iconv_open()
	SCMP_SYS(mmap2),	// iconv_open() [might only be needed on i386...]
	SCMP_SYS(mprotect),	// iconv_open()
	SCMP_SYS(munmap),	// free() [in some cases]
	SCMP_SYS(lseek), SCMP_SYS(_llseek),
	SCMP_SYS(lstat), SCMP_SYS(lstat64),		// LibRpBase::FileSystem::is_symlink(), resolve_symlink()
	SCMP_SYS(open),		// Ubuntu 16.04
	SCMP_SYS(openat),	// glibc-2.31
#if defined(__SNR_openat2)
	SCMP_SYS(openat2),	// Linux 5.6
#elif defined(__NR_openat2)
	__NR_openat2,		// Linux 5.6
#endif /* __SNR_openat2 || __NR_openat2 */

	// RomDataFormat needs this, at least on 32-bit (i386) KF5 builds.
	SCMP_SYS(clock_getres),
#if defined(__SNR_clock_getres_time64)
	SCMP_SYS(clock_getres_time64),	// needed on 32-bit armhf GTK3 builds
#elif defined(__NR_clock_getres_time64)
	__NR_clock_getres_time64,	// needed on 32-bit armhf GTK3 builds
#endif /* __SNR_clock_getres_time64 || __NR_clock_getres_time64 */

	// for ImageDecoderTest so we don't have to copy the test files to the binary directory
	SCMP_SYS(chdir),

	// Google Test
	SCMP_SYS(getcwd),	// testing::internal::FilePath::GetCurrentDir()
				// - testing::internal::UnitTestImpl::AddTestInfo()
	SCMP_SYS(ioctl),	// testing::internal::posix::IsATTY()

	// Needed for some Google Test assertion failures
	SCMP_SYS(getpid),	// also used by gcov if GCOV_LOCKED is defined when compiling gcc
	SCMP_SYS(gettid),
	SCMP_SYS(sched_getaffinity),
	SCMP_SYS(tgkill),	// ???

	// MiniZip
	SCMP_SYS(close),			// mktime() [mz_zip_dosdate_to_time_t()]

	// glibc ncsd
	// TODO: Restrict connect() to AF_UNIX.
	SCMP_SYS(connect), SCMP_SYS(recvmsg), SCMP_SYS(sendto),

	// for posix_fadvise()
	SCMP_SYS(fadvise64), SCMP_SYS(fadvise64_64),
	SCMP_SYS(arm_fadvise64_64),	// CPU-specific syscall for Linux on 32-bit ARM

#ifndef NDEBUG
	// Sometimes needed by assert().
	SCMP_SYS(writev),
#endif /* !NDEBUG */
};

// for Google Test Death Tests when spawning a new process
static constexpr int16_t syscall_wl_gtest_death_test[] = {
	SCMP_SYS(pipe), SCMP_SYS(pipe2),
	SCMP_SYS(dup), SCMP_SYS(dup2),
	SCMP_SYS(getrandom),
	SCMP_SYS(wait4),
	SCMP_SYS(unlink),	// to remove temporary files: /tmp/gtest_captured_stream.XXXXXX

	// Needed on Xubuntu 16.04.
	SCMP_SYS(execve),
	SCMP_SYS(waitpid),
};

// for Qt tests
static constexpr int16_t syscall_wl_qt[] = {
	// Qt checks for setuid root and fails if detected:
	// "FATAL: The application binary appears to be running setuid, this is a security hole."
	SCMP_SYS(geteuid), SCMP_SYS(getuid),
	// Other uid/gid functions that aren't directly related to the above error,
	// but are still needed by Qt5/Qt6.
	SCMP_SYS(getegid), SCMP_SYS(getgid),
	SCMP_SYS(getresuid), SCMP_SYS(getresgid),

	// On 32-bit systems, we need access to 32-bit UID functions.
	SCMP_SYS(geteuid32), SCMP_SYS(getuid32),
	SCMP_SYS(getegid32), SCMP_SYS(getgid32),
	SCMP_SYS(getresuid32), SCMP_SYS(getresgid32),

	// Other syscalls required by Qt
	// TODO: Only enable these syscalls for Qt tests?
	SCMP_SYS(readlink),
	SCMP_SYS(getdents), SCMP_SYS(getdents64),
	// Qt5's QStandardPaths needs mkdir(), but we probably shouldn't allow it...
	// TODO: Stubs that simply return success or failure?
	SCMP_SYS(mkdir), SCMP_SYS(mkdirat),
	SCMP_SYS(socket),
	SCMP_SYS(eventfd2),
	SCMP_SYS(prctl),
	SCMP_SYS(poll), SCMP_SYS(ppoll),
	SCMP_SYS(getsockname),
	SCMP_SYS(sendmsg),
	// Needed on Xubuntu 16.04 by both Qt4 and Qt5 for some reason
	// (Possibly the "minimal" QPA plugin wasn't that minimal?)
	SCMP_SYS(fstatfs), SCMP_SYS(fstatfs64),
	SCMP_SYS(sysinfo),	// Qt4 only
	SCMP_SYS(statfs), SCMP_SYS(statfs64),
	SCMP_SYS(getpeername),
	SCMP_SYS(writev),
	SCMP_SYS(recvfrom),
	SCMP_SYS(shutdown),
	SCMP_SYS(shmget), SCMP_SYS(shmat),
	SCMP_SYS(shmctl), SCMP_SYS(shmdt),
	SCMP_SYS(getsockopt),			// Qt4 only
	SCMP_SYS(pipe), SCMP_SYS(pipe2),	// Qt4 only [pipe() for Alpine Linux (musl libc)]

	// Needed with xvfb-run on Xubuntu 16.04.
	SCMP_SYS(uname),
	SCMP_SYS(socketcall),
	SCMP_SYS(time),

	// Needed for RomDataFormatTest_kf5 and RomDataViewTest_kf5 on Ubuntu 26.04 for armhf/arm64.
	// (...but not kf6?)
	SCMP_SYS(getrandom),

	// Seemingly needed on my Xubuntu 16.04 (64-bit) VM now for KDE4.
	// FIXME: Is this actually needed? Stub it?
	SCMP_SYS(ftruncate), SCMP_SYS(ftruncate64),
};

// for GTK tests
static constexpr int16_t syscall_wl_gtk[] = {
	/**
	 * GTK3 (probably GTK4 too, not sure about GTK2) checks for setuid root and fails if detected:
	 *
	 * This process is currently running setuid or setgid.
	 * This is not a supported use of GTK+. You must create a helper
	 * program instead. For further details, see:
	 *
	 *   http://www.gtk.org/setuid.html
	 *
	 * Refusing to initialize GTK+.
	 */

	// NOTE: Ordering here is based mostly on GTK3.
	// GTK2 and GTK4 are similar, but in a different order.
	// Not that it matters at all...
	SCMP_SYS(getresuid), SCMP_SYS(getresgid),
	SCMP_SYS(geteuid), SCMP_SYS(getuid),
	SCMP_SYS(getegid), SCMP_SYS(getgid),
	SCMP_SYS(getpeername),
	SCMP_SYS(shmget), SCMP_SYS(shmat),
	SCMP_SYS(shmctl), SCMP_SYS(shmdt),

	// On 32-bit systems, we need access to 32-bit UID functions.
	SCMP_SYS(geteuid32), SCMP_SYS(getuid32),
	SCMP_SYS(getegid32), SCMP_SYS(getgid32),
	SCMP_SYS(getresuid32), SCMP_SYS(getresgid32),

	// Additional syscalls needed for initialization.
	SCMP_SYS(socket),
	SCMP_SYS(prctl),	// for __pthread_setname_np()
	SCMP_SYS(readlink),	// GTK4 needs this
	SCMP_SYS(shutdown),	// GTK3 on Xubuntu 16.04 needs this

	SCMP_SYS(eventfd2),
	SCMP_SYS(sched_getattr),
	SCMP_SYS(sched_setattr),
	SCMP_SYS(getdents), SCMP_SYS(getdents64),

	// D-Bus initialization
	SCMP_SYS(pwrite64),
	SCMP_SYS(sendmsg), SCMP_SYS(recvfrom),
	SCMP_SYS(poll), SCMP_SYS(ppoll),

	// dconf initialization
	SCMP_SYS(mkdir), SCMP_SYS(mkdirat),	// FIXME: Is this actually needed? Stub it?
	SCMP_SYS(memfd_create),
	SCMP_SYS(fallocate),
	SCMP_SYS(getsockname),
	SCMP_SYS(mremap),

	// GTK4
	SCMP_SYS(getrandom),
	SCMP_SYS(setsockopt),
	SCMP_SYS(fstatfs), SCMP_SYS(fstatfs64),

	// GTK2
	SCMP_SYS(writev),
	SCMP_SYS(uname),	// NOTE: Only in code coverage builds?

	// GTK3 when using Xvfb-run with DISPLAY= WAYLAND_DISPLAY=
	SCMP_SYS(sched_setaffinity),
	SCMP_SYS(sysinfo),
	SCMP_SYS(ftruncate), SCMP_SYS(ftruncate64),	// FIXME: Is this actually needed? Stub it?
	SCMP_SYS(statfs), SCMP_SYS(statfs64),
	SCMP_SYS(inotify_init1), SCMP_SYS(inotify_add_watch),
	// GTK3 on AppVeyor (using Xvfb-run)
	SCMP_SYS(pipe), SCMP_SYS(pipe2),	// pipe() for Alpine Linux (musl libc)
	SCMP_SYS(wait4),
	SCMP_SYS(dup2),
	//SCMP_SYS(execve),	// only used if the above syscalls fail?
	// GTK3 on Alpine Linux with musl libc hangs if pwritev2() isn't allowed.
	// We'll allow pwritev() as well.
	SCMP_SYS(pwritev),
	// NOTE: libseccomp on Ubuntu 16.04 thinks pwritev2() is available,
	// but it isn't...
#ifdef __NR_pwritev2
#  ifdef __SNR_pwritev2
	SCMP_SYS(pwritev2),
#  else /* !__SNR_pwritev2 */
	__NR_pwritev2,
#  endif /*  __SNR_pwritev2 */
#endif /* __SNR_pwritev2 */

	// GTK4 when using Xvfb-run with DISPLAY= WAYLAND_DISPLAY=
	SCMP_SYS(kcmp),
	SCMP_SYS(sched_setscheduler),
	SCMP_SYS(setpriority),
	SCMP_SYS(flock),	// FIXME: Is this actually needed? Stub it?
	SCMP_SYS(rename),	// FIXME: Is this actually needed? Stub it?
	//SCMP_SYS(unlink),	// Not used if rename() works...

	// Needed with xvfb-run on Kubuntu 16.04.
	SCMP_SYS(uname),
	SCMP_SYS(socketcall),
	SCMP_SYS(time),

	// Needed for RomDataViewTest_gtk[234] on Ubuntu 26.04 for armhf/arm64.
	SCMP_SYS(recv),
	SCMP_SYS(send),

	// Alpine Linux (musl libc) needs fork() for RomDataViewTest_gtk3
	SCMP_SYS(fork),
};

#endif /* HAVE_SECCOMP */

extern "C" int gtest_main(int argc, TCHAR *argv[]);

int RP_C_API _tmain(int argc, TCHAR *argv[])
{
	// Set OS-specific security options.
	rp_secure_param_t param;
#if defined(_WIN32)
	param.bHighSec = FALSE;
#elif defined(HAVE_SECCOMP)
	vector<int16_t> syscall_wl;
	syscall_wl.reserve(ARRAY_SIZE(syscall_wl_base) + 64);

	// Add base syscalls.
	syscall_wl.insert(syscall_wl.end(), syscall_wl_base, &syscall_wl_base[ARRAY_SIZE(syscall_wl_base)]);

	// Default to no Unix domain sockets or AF_NETLINK sockets.
	// Unix domain sockets should be enabled if building Qt or GTK tests.
	param.socket_unix = false;
	param.socket_netlink = false;
	param.cacheflush = false;	// no cacheflush() by default

	if (rp_gtest_syscall_set & RP_GTEST_SYSCALL_SET_GTEST_DEATH_TEST) {
		// Add Google Test death test syscalls.
		syscall_wl.insert(syscall_wl.end(), syscall_wl_gtest_death_test, &syscall_wl_gtest_death_test[ARRAY_SIZE(syscall_wl_gtest_death_test)]);
	}

	if (rp_gtest_syscall_set & RP_GTEST_SYSCALL_SET_QT) {
		// Add Qt syscalls.
		syscall_wl.insert(syscall_wl.end(), syscall_wl_qt, &syscall_wl_qt[ARRAY_SIZE(syscall_wl_qt)]);
		param.socket_unix = true;
	}

	if (rp_gtest_syscall_set & RP_GTEST_SYSCALL_SET_GTK) {
		// Add GTK syscalls.
		syscall_wl.insert(syscall_wl.end(), syscall_wl_gtk, &syscall_wl_gtk[ARRAY_SIZE(syscall_wl_gtk)]);
		param.socket_unix = true;

		// Needed for RomDataViewTest_gtk4 on Ubuntu 26.04 for armhf/arm64.
		// NOTE: On armhf, the syscall number is 983042, so it doesn't fit
		// in an int16_t.
		param.cacheflush = true;
	}

	// End of syscalls.
	syscall_wl.push_back(-1);
	param.syscall_wl = syscall_wl.data();
	param.threading = true;		// FIXME: Only if OpenMP is enabled?
	param.socket_tcp_udp = false;
#elif defined(HAVE_PLEDGE)
	// Promises:
	// - stdio: General stdio functionality.
	// - rpath: Read test cases.
	// - unix: UNIX domain sockets. (only if building Qt or GTK tests)
	if (rp_gtest_syscall_set & (RP_GTEST_SYSCALL_SET_QT | RP_GTEST_SYSCALL_SET_GTK)) {
		param.promises = "stdio rpath unix";
	} else {
		param.promises = "stdio rpath";
	}
#elif defined(HAVE_TAME)
	if (rp_gtest_syscall_set & (RP_GTEST_SYSCALL_SET_QT | RP_GTEST_SYSCALL_SET_GTK)) {
		param.tame_flags = TAME_STDIO | TAME_RPATH | TAME_UNIX;
	} else {
		param.tame_flags = TAME_STDIO | TAME_RPATH;
	}
#else
	param.dummy = 0;
#endif
	rp_secure_enable(param);

#ifdef HAVE_SECCOMP
	// TODO: Check for std::vector::shrink_to_fit().
	syscall_wl.clear();
	//syscall_wl.shrink_to_fit();
#endif /* HAVE_SECCOMP */

#ifdef _WIN32
	// Initialize GDI+.
	// NOTE: Not linking to librptexture (libromdata),
	// so we have to do the initialization here.
	Gdiplus::GdiplusStartupInput gdipSI;
	gdipSI.GdiplusVersion = 1;
	gdipSI.DebugEventCallback = nullptr;
	gdipSI.SuppressBackgroundThread = FALSE;
	gdipSI.SuppressExternalCodecs = FALSE;
	ULONG_PTR gdipToken;
	Gdiplus::Status status = GdiplusStartup(&gdipToken, &gdipSI, nullptr);
	if (status != Gdiplus::Status::Ok) {
		fmt::print(stderr, FSTR("*** ERROR: GDI+ initialization failed.\n"));
		return EXIT_FAILURE;
	}

	// RpGdiplusBackend will be set up by tests that use it.
#endif /* _WIN32 */

	/** Set up the test environment. **/

	// NOTE: The environment variables need to be static char[]
	// because POSIX putenv() takes `char*` and the buffer becomes
	// part of the environment.

	// Run all test with TZ=UTC to prevent issues with files
	// that have built-in timestamps, e.g. EXE.
	static TCHAR tz_env[] = _T("TZ=UTC");
	_tputenv(tz_env);
	tzset();

	// Set the C and C++ locales.
	// NOTE: The variable needs to be static char[] because
	// POSIX putenv() takes `char*` and the buffer becomes
	// part of the environment.
#if defined(_WIN32) || defined(__APPLE__)
#  define T_C_LOCALE _T("C")
#  define C_LOCALE "C"
#else /* !_WIN32 && !__APPLE__ */
#  define T_C_LOCALE _T("C.UTF-8")
#  define C_LOCALE "C.UTF-8"
#endif /* _WIN32 || __APPLE__ */
	static TCHAR lang_env[] = _T("LANG=") T_C_LOCALE;
	static TCHAR lc_all_env[] = _T("LC_ALL=") T_C_LOCALE;
	static TCHAR lc_messages_env[] = _T("LC_MESSAGES=") T_C_LOCALE;
	_tputenv(lang_env);
	_tputenv(lc_all_env);
	_tputenv(lc_messages_env);

#ifdef __APPLE__
	// Mac OS X also requires setting LC_CTYPE="UTF-8".
	static TCHAR lc_ctype_utf8_env[] = _T("LC_CTYPE=UTF-8");
	_tputenv(lc_ctype_utf8_env);
#endif /* __APPLE__ */

	// NOTE: MinGW-w64 12.0.0 doesn't like setting the C++ locale to "".
	// Setting it to "C" works fine, though.
	locale::global(locale(C_LOCALE));

#ifdef _WIN32
	// Enable UTF-8 console output.
	// Tested on Windows XP (fails) and Windows 7 (works).
	// TODO: Does it work on Windows Vista?
	// FIXME: On Windows 7, if locale is set to Spanish (es_ES), running
	// `rpcli rpcli.exe` causes a random crash halfway through printing,
	// if we set the console output CP to UTF-8.
	// TODO: Verify if that happens on Windows 8 or 8.1.
	if (IsWindows10OrGreater() && old_console_output_cp == 0) {
		old_console_output_cp = GetConsoleOutputCP();
		if (old_console_output_cp != CP_UTF8) {
			atexit(RestoreConsoleOutputCP);
			SetConsoleOutputCP(CP_UTF8);
		}
	}
#endif /* _WIN32 */

#ifdef HAVE_SECCOMP
	// Disable Mesa's shader cache.
	// RomDataViewTest_gtk4 attempts to delete ~/.cache/mesa_shader_cache_db/mesa_cache.db,
	// which requires access to the unlink() syscall.
	static TCHAR mesa_shader_cache_disable[] =_T("MESA_SHADER_CACHE_DISABLE=true");
	_tputenv(mesa_shader_cache_disable);

	// Disable KDE Plasma 6.8's Union cache.
	// As of 6.8.3, Union's StyleCache attempts to fchmod() its cache file.
	// This is done via QSaveFile::commit(). (May be related to Qt 6.12 instead...)
	static TCHAR kde_plasma_68_disable_union_style_cache[] = _T("UNION_DISABLE_STYLE_CACHE=1");
	_tputenv(kde_plasma_68_disable_union_style_cache);
#endif /* HAVE_SECCOMP */

	// Call the actual main function.
	int ret = gtest_main(argc, argv);

#ifdef _WIN32
	// Shut down GDI+.
	Gdiplus::GdiplusShutdown(gdipToken);
#endif /* _WIN32 */

	return ret;
}
