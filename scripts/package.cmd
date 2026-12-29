@ECHO OFF
SETLOCAL ENABLEDELAYEDEXPANSION ENABLEEXTENSIONS
CD /D "%~dp0\.."

:: Packaging script for rom-properties, Windows version.
:: Requires the following:
:: - CMake 3.10.0 or later
:: - MSVC 2026 with v141_xp toolchain, i386, amd64, arm64, and arm64ec compilers
::   - MSVC 2022 [v143] arm compiler must also be installed.
:: - MSVC 2022 with v141_xp toolchain, i386, amd64, arm, arm64, and arm64ec compilers
:: - MSVC 2019 with v141_xp toolchain
:: - Windows 7 SDK
:: - Windows 10 or 11 SDK [latest preferred] for i386, amd64, arm64, and arm64ec
:: - Windows 10 SDK 10.0.19041.0 for 32-bit ARM
:: - zip.exe and unzip.exe in %PATH%
:: - Inno Setup 5 [for Windows XP/2003/Vista installation]
:: - Inno Setup 7 [for Windows 7/8.x/10/11 installation]
::
:: Windows 10 SDK is required for 32-bit ARM.
:: For ARM and ARM64 targets, MSVC 2019 is required.
:: For the ARM64EC target, MSVC 2022 and CMake 3.22.0 are required.
::
:: NOTE: The test suite is NOT run here.

ECHO.
ECHO rom-properties packaging script for Windows
ECHO.

:: Determine the 32-bit "Program Files" directory.
IF NOT "%ProgramFiles(x86)%" == "" (
	SET "PrgFiles32=%ProgramFiles(x86)%"
) ELSE (
	SET "PrgFiles32=%ProgramFiles%"
)

:: Determine the 64-bit "Program Files" directory.
IF NOT "%ProgramW6432%" == "" (
	SET "PrgFiles64=%ProgramW6432%"
) ELSE (
	SET "PrgFiles64=%ProgramFiles%"
)

SET MSVC32_DIR=
SET MSVC32_VERSION=
SET MSVC32_YEAR=
SET CMAKE32_GENERATOR=
SET CMAKE32_TOOLSET=
SET CMAKE32_ARCH=

SET MSVC64_DIR=
SET MSVC64_VERSION=
SET MSVC64_YEAR=
SET CMAKE64_GENERATOR=
SET CMAKE64_TOOLSET=
SET CMAKE64_ARCH=

SET MSVC_XP_VERSION=
SET MSVC_XP_YEAR=
SET CMAKE_XP32_GENERATOR=
SET CMAKE_XP64_GENERATOR=
SET CMAKE_XP_TOOLSET=

:: Check for supported MSVC versions.
:: MSVC 2015
FOR %%I IN (2015.14) DO (
	SET J=%%I
	SET YEAR=!J:~0,4!
	SET V=!J:~5,2!
	IF EXIST "%PrgFiles32%\Microsoft Visual Studio !V!.0\VC\bin\cl.exe" (
		SET "MSVC32_DIR=%PrgFiles32%\Microsoft Visual Studio !V!.0"
		SET MSVC32_VERSION=!V!.0
		SET MSVC32_YEAR=!YEAR!
		SET CMAKE32_TOOLSET=v!V!0
		SET CMAKE32_GENERATOR=!V! !YEAR!

		SET "MSVC64_DIR=%PrgFiles32%\Microsoft Visual Studio !V!.0"
		SET MSVC64_VERSION=!V!.0
		SET MSVC64_YEAR=!YEAR!
		SET CMAKE64_TOOLSET=v!V!0
		SET CMAKE64_GENERATOR=!V! !YEAR! Win64

		SET "MSVC_XP_DIR=%MSVC32_DIR%"
		SET MSVC_XP_VERSION=!V!.0
		SET MSVC_XP_YEAR=!YEAR!
		SET CMAKE_XP_TOOLSET=v!V!0_xp
		SET CMAKE_XP32_GENERATOR=!V! !YEAR!
		SET CMAKE_XP64_GENERATOR=!V! !YEAR! Win64
	)
)

:: MSVC 2017
FOR %%I IN (Community Professional Enterprise) DO (
	IF EXIST "%PrgFiles32%\Microsoft Visual Studio\2017\%%I\VC\Tools\MSVC\14.16.27023\bin\HostX86\x86\cl.exe" (
		SET "MSVC32_DIR=%PrgFiles32%\Microsoft Visual Studio\2017\%%I\VC\Tools\MSVC\14.16.27023"
		SET MSVC32_VERSION=14.16
		SET MSVC32_YEAR=2017
		SET CMAKE32_TOOLSET=v141
		SET CMAKE32_GENERATOR=15 2017

		SET "MSVC64_DIR=%PrgFiles32%\Microsoft Visual Studio\2017\%%I\VC\Tools\MSVC\14.16.27023"
		SET MSVC64_VERSION=14.16
		SET MSVC64_YEAR=2017
		SET CMAKE64_TOOLSET=v141
		SET CMAKE64_GENERATOR=15 2017 Win64

		SET "MSVC_XP_DIR=%MSVC32_DIR%"
		SET MSVC_XP_VERSION=14.16
		SET MSVC_XP_YEAR=2017
		SET CMAKE_XP_TOOLSET=v141_xp
		SET CMAKE_XP32_GENERATOR=15 2017
		SET CMAKE_XP64_GENERATOR=15 2017 Win64
	)
)

:: MSVC 2019: Use the 2017 (14.1x) compiler for 32-bit in order to maintain WinXP compatibilty.
FOR %%I IN (Community Professional Enterprise) DO (
	IF EXIST "%PrgFiles32%\Microsoft Visual Studio\2019\%%I\VC\Tools\MSVC\14.29.30133\bin\HostX86\x86\cl.exe" (
		SET "MSVC32_DIR=%PrgFiles32%\Microsoft Visual Studio\2019\%%I\VC\Tools\MSVC\14.29.30133"
		SET MSVC32_VERSION=14.29
		SET MSVC32_YEAR=2019
		SET CMAKE32_TOOLSET=v142
		SET CMAKE32_GENERATOR=16 2019
		SET CMAKE32_ARCH=-A Win32

		SET "MSVC64_DIR=%PrgFiles32%\Microsoft Visual Studio\2019\%%I\VC\Tools\MSVC\14.29.30133"
		SET MSVC64_VERSION=14.29
		SET MSVC64_YEAR=2019
		SET CMAKE64_TOOLSET=v142
		SET CMAKE64_GENERATOR=16 2019
		SET CMAKE64_ARCH=-A x64

		SET "MSVC_XP_DIR=%PrgFiles32%\Microsoft Visual Studio\2019\%%I\VC\Tools\MSVC\14.16.27023"
		SET MSVC_XP_VERSION=14.16
		SET MSVC_XP_YEAR=2019
		SET CMAKE_XP_TOOLSET=v141_xp
		SET CMAKE_XP32_GENERATOR=16 2019
		SET CMAKE_XP64_GENERATOR=16 2019
	)
)

:: MSVC 2022 [17.6]: Use the 2017 [14.1x] compiler for 32-bit in order to maintain WinXP compatibilty.
:: NOTE: MSVC 2022 switched to 64-bit Program Files
FOR %%I IN (Community Professional Enterprise) DO (
	IF EXIST "%PrgFiles64%\Microsoft Visual Studio\2022\%%I\VC\Tools\MSVC\14.36.32532\bin\HostX86\x86\cl.exe" (
		SET "MSVC32_DIR=%PrgFiles64%\Microsoft Visual Studio\2022\%%I\VC\Tools\MSVC\14.36.32532"
		SET MSVC32_VERSION=14.36
		SET MSVC32_YEAR=2022
		SET CMAKE32_TOOLSET=v143
		SET CMAKE32_GENERATOR=17 2022
		SET CMAKE32_ARCH=-A Win32

		SET "MSVC64_DIR=%PrgFiles64%\Microsoft Visual Studio\2022\%%I\VC\Tools\MSVC\14.36.32532"
		SET MSVC64_VERSION=14.36
		SET MSVC64_YEAR=2022
		SET CMAKE64_TOOLSET=v143
		SET CMAKE64_GENERATOR=17 2022
		SET CMAKE64_ARCH=-A x64

		SET "MSVC_XP_DIR=%PrgFiles64%\Microsoft Visual Studio\2022\%%I\VC\Tools\MSVC\14.16.27023"
		SET MSVC_XP_VERSION=14.16
		SET MSVC_XP_YEAR=2022
		SET CMAKE_XP_TOOLSET=v141_xp
		SET CMAKE_XP32_GENERATOR=17 2022
		SET CMAKE_XP64_GENERATOR=17 2022
	)
)

:: MSVC 2022 [17.11]: Use the 2017 [14.1x] compiler for 32-bit in order to maintain WinXP compatibilty.
:: NOTE: MSVC 2022 switched to 64-bit Program Files
FOR %%I IN (Community Professional Enterprise) DO (
	IF EXIST "%PrgFiles64%\Microsoft Visual Studio\2022\%%I\VC\Tools\MSVC\14.44.35207\bin\HostX86\x86\cl.exe" (
		SET "MSVC32_DIR=%PrgFiles64%\Microsoft Visual Studio\2022\%%I\VC\Tools\MSVC\14.44.35207"
		SET MSVC32_VERSION=14.44
		SET MSVC32_YEAR=2022
		SET CMAKE32_TOOLSET=v143
		SET CMAKE32_GENERATOR=17 2022
		SET CMAKE32_ARCH=-A Win32

		SET "MSVC64_DIR=%PrgFiles64%\Microsoft Visual Studio\2022\%%I\VC\Tools\MSVC\14.44.35207"
		SET MSVC64_VERSION=14.44
		SET MSVC64_YEAR=2022
		SET CMAKE64_TOOLSET=v143
		SET CMAKE64_GENERATOR=17 2022
		SET CMAKE64_ARCH=-A x64

		SET "MSVC_XP_DIR=%PrgFiles64%\Microsoft Visual Studio\2022\%%I\VC\Tools\MSVC\14.16.27023"
		SET MSVC_XP_VERSION=14.16
		SET MSVC_XP_YEAR=2022
		SET CMAKE_XP_TOOLSET=v141_xp
		SET CMAKE_XP32_GENERATOR=17 2022
		SET CMAKE_XP64_GENERATOR=17 2022
	)
)

:: MSVC 2026 [18.0]: Use the 2017 [14.1x] compiler for 32-bit in order to maintain WinXP compatibilty.
:: Use MSVC 2022 v143 for 32-bit ARM, since MSVC 2026 no longer supports it.
:: NOTE: MSVC 2022 switched to 64-bit Program Files
:: NOTE: MSVC 2026 still has v141 but *not* v141_xp, so use MSVC 2022 for v141_xp.
FOR %%I IN (Community Professional Enterprise) DO (
	IF EXIST "%PrgFiles64%\Microsoft Visual Studio\18\%%I\VC\Tools\MSVC\14.52.37025\bin\HostX86\x86\cl.exe" (
		SET "MSVC32_DIR=%PrgFiles64%\Microsoft Visual Studio\18\%%I\VC\Tools\MSVC\14.52.37025"
		SET MSVC32_VERSION=14.52
		SET MSVC32_YEAR=2026
		SET CMAKE32_TOOLSET=v145
		SET CMAKE32_GENERATOR=18 2026
		SET CMAKE32_ARCH=-A Win32

		SET "MSVC64_DIR=%PrgFiles64%\Microsoft Visual Studio\18\%%I\VC\Tools\MSVC\14.52.37025"
		SET MSVC64_VERSION=14.52
		SET MSVC64_YEAR=2026
		SET CMAKE64_TOOLSET=v145
		SET CMAKE64_GENERATOR=18 2026
		SET CMAKE64_ARCH=-A x64

		SET "MSVC_ARM32_DIR=%PrgFiles64%\Microsoft Visual Studio\2022\%%I\VC\Tools\MSVC\14.44.35207"
		SET MSVC_ARM32_VERSION=14.44
		SET MSVC_ARM32_YEAR=2022
		SET CMAKE_ARM32_GENERATOR=17 2022
		SET CMAKE_ARM32_TOOLSET=v143
		SET CMAKE_ARM32_ARCH=-A arm

		SET "MSVC_XP_DIR=%PrgFiles64%\Microsoft Visual Studio\18\%%I\VC\Tools\MSVC\14.16.27023"
		SET MSVC_XP_VERSION=14.16
		SET MSVC_XP_YEAR=2026
		SET CMAKE_XP_TOOLSET=v141_xp
		SET CMAKE_XP32_GENERATOR=17 2022
		SET CMAKE_XP64_GENERATOR=17 2022
	)
)

IF "%CMAKE64_GENERATOR%" == "" (
	ECHO *** ERROR: Supported version of MSVC was not found.
	ECHO Supported versions: 2026 [18.0], 2022 [17.11, 17.6], 2019, 2017, 2015
	PAUSE
	EXIT /B 1
)

:: If an ARM32 override isn't specified, copy from amd64.
IF "%MSVC_ARM32_DIR%" == "" (
	SET "MSVC_ARM32_DIR=%MSVC64_DIR%"
	SET "MSVC_ARM32_VERSION=%MSVC64_VERSION%"
	SET "MSVC_ARM32_YEAR=%MSVC64_YEAR%"
	SET "CMAKE_ARM32_GENERATOR=%CMAKE64_GENERATOR%"
	SET "CMAKE_ARM32_ARCH=%CMAKE64_ARCH%"

	SET "CMAKE_ARM32_TOOLSET=%CMAKE_TOOLSET%"
)

:: Check for Inno Setup.
SET "ISCC5=%PrgFiles32%\Inno Setup 5\ISCC.exe"
IF NOT EXIST "%ISCC5%" (
	ECHO *** ERROR: Inno Setup 5 was not found.
	ECHO Get it at: https://jrsoftware.org/isdlold.php#5
	PAUSE
	EXIT /B 1
)
SET "ISCC7=%PrgFiles64%\Inno Setup 7\ISCC.exe"
IF NOT EXIST "%ISCC7%" (
	ECHO *** ERROR: Inno Setup 7 was not found.
	ECHO Get it at: https://jrsoftware.org/isdl.php
	PAUSE
	EXIT /B 1
)

ECHO Using the following MSVC versions for packaging:
ECHO - i386:    MSVC %MSVC32_YEAR% (%MSVC32_VERSION%) [WinXP: MSVC %MSVC_XP_YEAR% (%MSVC_XP_VERSION%)]
ECHO - amd64:   MSVC %MSVC64_YEAR% (%MSVC64_VERSION%) [WinXP: MSVC %MSVC_XP_YEAR% (%MSVC_XP_VERSION%)]
SET MSG_ARM=not building; requires MSVC 2019 or MSVC 2022
SET MSG_ARM64EC=not building; requires MSVC 2022 or later
IF "%MSVC_ARM32_YEAR%" == "2019" SET MSG_ARM=MSVC %MSVC_ARM32_YEAR% (%MSVC_ARM32_VERSION%)
IF "%MSVC_ARM32_YEAR%" == "2022" SET MSG_ARM=MSVC %MSVC_ARM32_YEAR% (%MSVC_ARM32_VERSION%)
IF "%MSVC64_YEAR%" == "2019" SET MSG_ARM64=MSVC %MSVC64_YEAR% (%MSVC64_VERSION%)
IF "%MSVC64_YEAR%" == "2022" SET MSG_ARM64=MSVC %MSVC64_YEAR% (%MSVC64_VERSION%)
IF "%MSVC64_YEAR%" == "2026" SET MSG_ARM64=MSVC %MSVC64_YEAR% (%MSVC64_VERSION%)
IF "%MSVC64_YEAR%" == "2022" SET MSG_ARM64EC=MSVC %MSVC64_YEAR% (%MSVC64_VERSION%)
IF "%MSVC64_YEAR%" == "2026" SET MSG_ARM64EC=MSVC %MSVC64_YEAR% (%MSVC64_VERSION%)
ECHO - arm:     %MSG_ARM%
ECHO - arm64:   %MSG_ARM64%
ECHO - arm64ec: %MSG_ARM64EC%
ECHO.

:: MSVC 2017+ uses a different directory layout.
SET MSVC_CL=
FOR %%I IN (2017 2019 2022 2026) DO (
	IF "%MSVC64_YEAR%" == "%%I" (
		SET "MSVC_CL=%MSVC32_DIR%\bin\HostX86\x86\cl.exe"
		SET "MSVC_CL64_CROSS=%MSVC64_DIR%\bin\HostX86\x64\cl.exe"
		SET "MSVC_CL64_NATIVE=%MSVC64_DIR%\bin\HostX64\x64\cl.exe"
	)
)
IF "%MSVC_CL%" == "" (
	SET "MSVC_CL=%MSVC32_DIR%\VC\bin\cl.exe"
	SET "MSVC_CL64_CROSS=%MSVC64_DIR%\VC\bin\x86_amd64\cl.exe"
	SET "MSVC_CL64_NATIVE=%MSVC64_DIR%\VC\bin\amd64\cl.exe"
)

:: Check for the 32-bit compiler.
IF NOT EXIST "%MSVC_CL%" (
	ECHO *** ERROR: 32-bit cl.exe was not found.
	ECHO Please reinstall MSVC.
	PAUSE
	EXIT /B 1
)

:: Check for the 64-bit compiler.
:: [either cross-compiler and native compiler]
IF NOT EXIST "%MSVC_CL64_CROSS%" (
	IF NOT EXIST "%MSVC_CL64_NATIVE%" (
		ECHO *** ERROR: 64-bit cl.exe was not found.
		ECHO Please reinstall MSVC.
		PAUSE
		EXIT /B 1
	)
)

:: TODO: Check for the Windows XP 32-bit and 64-bit compilers.

:: Check for the Windows 7 SDK. [either v7.1A or v7.0A]
IF NOT EXIST "%PrgFiles32%\Microsoft SDKs\Windows\v7.1A\Include\Windows.h" (
	IF NOT EXIST "%PrgFiles32%\Microsoft SDKs\Windows\v7.0A\Include\Windows.h" (
		ECHO *** ERROR: Windows 7 SDK was not found.
		ECHO Please install the Windows 7 SDK.
		PAUSE
		EXIT /B 1
	)
)

:: Check for cmake.exe.
FOR %%X IN (cmake.exe) DO (SET FOUND=%%~$PATH:X)
IF NOT DEFINED FOUND (
	ECHO *** ERROR: CMake was not found in PATH.
	ECHO Please download CMake from https://cmake.org/download/
	ECHO and make sure it's added to PATH.
	PAUSE
	EXIT /B 1
)

:: Check for zip.exe and unzip.exe.
SET FOUND=
FOR %%X IN (zip.exe) DO (SET FOUND=%%~$PATH:X)
IF NOT DEFINED FOUND (
	ECHO *** ERROR: zip.exe was not found in PATH.
	ECHO Please download Info-ZIP from http://www.info-zip.org/
	ECHO and place zip.exe and unzip.exe in PATH.
	PAUSE
	EXIT /B 1
)
FOR %%X IN (unzip.exe) DO (SET FOUND=%%~$PATH:X)
IF NOT DEFINED FOUND (
	ECHO *** ERROR: unzip.exe was not found in PATH.
	ECHO Please download Info-ZIP from http://www.info-zip.org/
	ECHO and place zip.exe and unzip.exe in PATH.
	PAUSE
	EXIT /B 1
)

:: Clear ERRORLEVEL before doing anything else.
:: TODO: Show error messages.
CMD /C "EXIT /B 0"

:: PDB files
SET "PDB_DLL_FILES=fmt-12.pdb libpng16.pdb lz4.pdb minilzo.pdb minizip.pdb pugixml.pdb romdata-8.pdb rom-properties.pdb zlib1.pdb"
SET "PDB_EXE_FILES=rpcli.pdb rp-config.pdb rp-download.pdb"
SET "PDB_FILES=%PDB_DLL_FILES% %PDB_EXE_FILES%"

:: Clear the packaging prefix.
ECHO Clearing the pkg_windows directory...
MKDIR pkg_windows 2>NUL
CHDIR pkg_windows
@IF ERRORLEVEL 1 EXIT /B %ERRORLEVEL%
FOR /D %%A IN (*) DO (RMDIR /S /Q "%%A")

:: Compile the i386 version.
ECHO.
ECHO Compiling i386 (32-bit) rom-properties.dll...
MKDIR build.i386
@IF ERRORLEVEL 1 EXIT /B %ERRORLEVEL%
PUSHD build.i386
@IF ERRORLEVEL 1 EXIT /B %ERRORLEVEL%
cmake ..\.. -G "Visual Studio %CMAKE32_GENERATOR%" %CMAKE32_ARCH% ^
	-DCMAKE_GENERATOR_TOOLSET=%CMAKE32_TOOLSET% ^
	-DCMAKE_BUILD_TYPE=Release ^
	-DBUILD_TESTING=OFF ^
	-DSPLIT_DEBUG=ON ^
	-DENABLE_NLS=ON
@IF ERRORLEVEL 1 EXIT /B %ERRORLEVEL%
cmake --build . --config Release
@IF ERRORLEVEL 1 EXIT /B %ERRORLEVEL%
:: Copy the .pdb files.
MKDIR ..\pdb
MKDIR ..\pdb\i386
FOR %%A IN (%PDB_FILES%) DO (COPY /Y "bin\Release\%%A" ..\pdb\i386)
@IF ERRORLEVEL 1 EXIT /B %ERRORLEVEL%
POPD

:: Compile the i386 version for Windows XP.
ECHO.
ECHO Compiling i386 (32-bit, Windows XP) rom-properties.dll...
MKDIR build.i386_xp
@IF ERRORLEVEL 1 EXIT /B %ERRORLEVEL%
PUSHD build.i386_xp
@IF ERRORLEVEL 1 EXIT /B %ERRORLEVEL%
cmake ..\.. -G "Visual Studio %CMAKE_XP32_GENERATOR%" %CMAKE32_ARCH% ^
	-DCMAKE_GENERATOR_TOOLSET=%CMAKE_XP_TOOLSET% ^
	-DCMAKE_BUILD_TYPE=Release ^
	-DBUILD_TESTING=OFF ^
	-DSPLIT_DEBUG=ON ^
	-DENABLE_NLS=ON
@IF ERRORLEVEL 1 EXIT /B %ERRORLEVEL%
cmake --build . --config Release
@IF ERRORLEVEL 1 EXIT /B %ERRORLEVEL%
:: Copy the .pdb files.
MKDIR ..\pdb
MKDIR ..\pdb\i386_xp
FOR %%A IN (%PDB_FILES%) DO (COPY /Y "bin\Release\%%A" ..\pdb\i386_xp)
@IF ERRORLEVEL 1 EXIT /B %ERRORLEVEL%
POPD

:: Compile the amd64 version.
ECHO.
ECHO Compiling amd64 (64-bit) rom-properties.dll...
MKDIR build.amd64
@IF ERRORLEVEL 1 EXIT /B %ERRORLEVEL%
PUSHD build.amd64
@IF ERRORLEVEL 1 EXIT /B %ERRORLEVEL%
cmake ..\.. -G "Visual Studio %CMAKE64_GENERATOR%" %CMAKE64_ARCH% ^
	-DCMAKE_GENERATOR_TOOLSET=%CMAKE64_TOOLSET% ^
	-DCMAKE_SYSTEM_VERSION=10.0 ^
	-DCMAKE_BUILD_TYPE=Release ^
	-DBUILD_TESTING=OFF ^
	-DSPLIT_DEBUG=ON ^
	-DENABLE_NLS=ON
@IF ERRORLEVEL 1 EXIT /B %ERRORLEVEL%
cmake --build . --config Release
@IF ERRORLEVEL 1 EXIT /B %ERRORLEVEL%
MKDIR ..\pdb\amd64
FOR %%A IN (%PDB_FILES%) DO (COPY /Y "bin\Release\%%A" ..\pdb\amd64)
@IF ERRORLEVEL 1 EXIT /B %ERRORLEVEL%
POPD

:: Compile the amd64 version for Windows XP.
ECHO.
ECHO Compiling amd64 (64-bit, Windows XP) rom-properties.dll...
MKDIR build.amd64_xp
@IF ERRORLEVEL 1 EXIT /B %ERRORLEVEL%
PUSHD build.amd64_xp
@IF ERRORLEVEL 1 EXIT /B %ERRORLEVEL%
cmake ..\.. -G "Visual Studio %CMAKE_XP64_GENERATOR%" %CMAKE64_ARCH% ^
	-DCMAKE_GENERATOR_TOOLSET=%CMAKE_XP_TOOLSET% ^
	-DCMAKE_SYSTEM_VERSION=10.0 ^
	-DCMAKE_BUILD_TYPE=Release ^
	-DBUILD_TESTING=OFF ^
	-DSPLIT_DEBUG=ON ^
	-DENABLE_NLS=ON
@IF ERRORLEVEL 1 EXIT /B %ERRORLEVEL%
cmake --build . --config Release
@IF ERRORLEVEL 1 EXIT /B %ERRORLEVEL%
MKDIR ..\pdb\amd64_xp
FOR %%A IN (%PDB_FILES%) DO (COPY /Y "bin\Release\%%A" ..\pdb\amd64_xp)
@IF ERRORLEVEL 1 EXIT /B %ERRORLEVEL%
POPD

:: If not MSVC 2019 or later, skip ARM.
IF "%MSVC_ARM32_YEAR%" == "2019" GOTO :buildARM
IF "%MSVC_ARM32_YEAR%" == "2022" GOTO :buildARM
ECHO *** WARNING: MSVC 2019 or MSVC 2022 is required for ARM builds.
ECHO *** Skipping ARM builds.
GOTO :doPackage

:buildARM
:: NOTE: Since we're cross-compiling, the i386 build will be used for amiiboc.exe.
:: FIXME: It's not accepting "../build.i386"; using %~dp0 instead.

:: Compile the arm version.
SET BUILD_arm=1
ECHO.
ECHO Compiling arm (32-bit) rom-properties.dll...
MKDIR build.arm
@IF ERRORLEVEL 1 EXIT /B %ERRORLEVEL%
PUSHD build.arm
@IF ERRORLEVEL 1 EXIT /B %ERRORLEVEL%
cmake ..\.. -G "Visual Studio %CMAKE_ARM32_GENERATOR%" %CMAKE_ARM32_ARCH% ^
	-DCMAKE_TOOLCHAIN_FILE=../../cmake/toolchain/arm-msvc-%MSVC_ARM32_YEAR%-win10-1809.cmake ^
	-DCMAKE_SYSTEM_VERSION=10.0 ^
	-DIMPORT_EXECUTABLES=%~dp0..\pkg_windows\build.i386 ^
	-DCMAKE_BUILD_TYPE=Release ^
	-DBUILD_TESTING=OFF ^
	-DSPLIT_DEBUG=ON ^
	-DENABLE_NLS=ON
@IF ERRORLEVEL 1 EXIT /B %ERRORLEVEL%
cmake --build . --config Release
@IF ERRORLEVEL 1 EXIT /B %ERRORLEVEL%
:: Inno Setup doesn't support arm32 systems, so we'll need cpack here.
cpack -C Release
MKDIR ..\pdb\arm
FOR %%A IN (%PDB_FILES%) DO (COPY /Y "bin\Release\%%A" ..\pdb\arm)
@IF ERRORLEVEL 1 EXIT /B %ERRORLEVEL%
POPD

:: Compile the arm64 version.
SET BUILD_arm64=1
SET BUILD_AS_ARM64X=
IF "%MSVC64_YEAR%" == "2022" SET BUILD_AS_ARM64X=ARM64
IF "%MSVC64_YEAR%" == "2026" SET BUILD_AS_ARM64X=ARM64
ECHO.
ECHO Compiling arm64 (64-bit) rom-properties.dll...
MKDIR build.arm64
@IF ERRORLEVEL 1 EXIT /B %ERRORLEVEL%
PUSHD build.arm64
@IF ERRORLEVEL 1 EXIT /B %ERRORLEVEL%
cmake ..\.. -G "Visual Studio %CMAKE64_GENERATOR%" -A arm64 ^
	-DCMAKE_TOOLCHAIN_FILE=../../cmake/toolchain/arm64-msvc-%MSVC64_YEAR%-win10-1809.cmake ^
	-DCMAKE_SYSTEM_VERSION=10.0 ^
	-DIMPORT_EXECUTABLES=%~dp0..\pkg_windows\build.i386 ^
	-DCMAKE_BUILD_TYPE=Release ^
	-DBUILD_TESTING=OFF ^
	-DSPLIT_DEBUG=ON ^
	-DENABLE_NLS=ON ^
	-DBUILD_AS_ARM64X=%BUILD_AS_ARM64X%
@IF ERRORLEVEL 1 EXIT /B %ERRORLEVEL%
cmake --build . --config Release
@IF ERRORLEVEL 1 EXIT /B %ERRORLEVEL%
MKDIR ..\pdb\arm64
FOR %%A IN (%PDB_FILES%) DO (COPY /Y "bin\Release\%%A" ..\pdb\arm64)
@IF ERRORLEVEL 1 EXIT /B %ERRORLEVEL%
POPD

IF "%MSVC64_YEAR%" == "2022" GOTO :buildARM64EC
IF "%MSVC64_YEAR%" == "2026" GOTO :buildARM64EC
ECHO *** WARNING: MSVC 2022 or later is required for ARM64EC builds.
ECHO *** Skipping ARM64EC builds.
GOTO :doPackage

:buildARM64EC
:: Compile the arm64ec version.
:: FIXME: ARM64X isn't working properly, so skip this for now.
GOTO :doPackage
SET BUILD_arm64ec=1
SET BUILD_AS_ARM64X=ARM64EC
ECHO.
ECHO Compiling arm64ec (64-bit Emulation Compatible) rom-properties.dll...
MKDIR build.arm64ec
@IF ERRORLEVEL 1 EXIT /B %ERRORLEVEL%
PUSHD build.arm64ec
@IF ERRORLEVEL 1 EXIT /B %ERRORLEVEL%
cmake ..\.. -G "Visual Studio %CMAKE64_GENERATOR%" -A arm64ec ^
	-DCMAKE_TOOLCHAIN_FILE=../../cmake/toolchain/arm64-msvc-%MSVC64_YEAR%-win10-1809.cmake ^
	-DCMAKE_SYSTEM_VERSION=10.0 ^
	-DIMPORT_EXECUTABLES=%~dp0..\pkg_windows\build.i386 ^
	-DCMAKE_BUILD_TYPE=Release ^
	-DBUILD_TESTING=OFF ^
	-DSPLIT_DEBUG=ON ^
	-DENABLE_NLS=ON ^
	-DBUILD_AS_ARM64X=%BUILD_AS_ARM64X%
@IF ERRORLEVEL 1 EXIT /B %ERRORLEVEL%
cmake --build . --config Release
@IF ERRORLEVEL 1 EXIT /B %ERRORLEVEL%
:: NOTE: Only copying PDBs for DLLs, and copying to the ARM64 directory.
FOR %%A IN (%PDB_DLL_FILES%) DO (COPY /Y "bin\Release\%%A" ..\pdb\arm64)
@IF ERRORLEVEL 1 EXIT /B %ERRORLEVEL%
POPD

:doPackage
:: FIXME: setup6.iss expects the arm/arm64/arm64ec DLLs to be available.
:: Need to make them optional if not building for ARM?
CD /D "%~dp0"
"%ISCC5%" setup5.iss /O..
@IF ERRORLEVEL 1 EXIT /B %ERRORLEVEL%
"%ISCC7%" setup7.iss /O..
@IF ERRORLEVEL 1 EXIT /B %ERRORLEVEL%

:doCombine
:: Compress the debug files.
SET /P PKG_VERSION=<..\pkg_windows\build.i386\version-display.txt
SET "ZIP_PREFIX=rom-properties-%PKG_VERSION%"
PUSHD ..\pkg_windows\pdb
@IF ERRORLEVEL 1 EXIT /B %ERRORLEVEL%
DEL /Q "..\..\%ZIP_PREFIX%-windows.debug.zip" >NUL 2>&1
zip "..\..\%ZIP_PREFIX%-windows.debug.zip" */*.pdb
@IF ERRORLEVEL 1 EXIT /B %ERRORLEVEL%
POPD

:: Packages created.
ECHO.
ECHO *** Windows packages created. ***
ECHO.
ECHO The following files have been created in the top-level source directory:
ECHO - SetupRomProperties-%PKG_VERSION%.exe: Installer for Windows 7/8.x/10/11
ECHO - SetupRomPropertiesXP-%PKG_VERSION%.exe: Installer for Windows XP/2003/Vista
ECHO - %ZIP_PREFIX%-windows.debug.zip: PDB files
ECHO.
PAUSE
EXIT /B 0
