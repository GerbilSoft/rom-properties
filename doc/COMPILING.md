# Compiling rom-properties

## Linux

### Debian (and derivatives)

On Debian/Ubuntu, you will need build-essential and the following development
packages:
* All: cmake zlib1g-dev libpng-dev libjpeg-dev nettle-dev pkg-config libpugixml-dev gettext libseccomp-dev libfmt-dev
* Optional decompression: libzstd-dev libminizip-ng-dev
* KDE 4.x: libqt4-dev kdelibs5-dev
* KDE 5.x: qtbase5-dev qttools5-dev-tools extra-cmake-modules libkf5kio-dev libkf5widgetsaddons-dev libkf5filemetadata-dev libkf5crash-dev
* KDE 6.x: qt6-base-dev qt6-tools-dev-tools extra-cmake-modules libkf6kio-dev libkf6widgetsaddons-dev libkf6filemetadata-dev libkf6crash-dev
* XFCE (GTK+ 2.x): libglib2.0-dev libgtk2.0-dev libgdk-pixbuf2.0-dev libthunarx-2-dev libcanberra-dev libgsound-dev
* XFCE (GTK+ 3.x): libglib2.0-dev libatk1.0-dev libgtk-3-dev libcairo2-dev libthunarx-3-dev libgsound-dev
* GNOME, MATE, Cinnamon: libglib2.0-dev libatk1.0-dev libgtk-3-dev libcairo2-dev libnautilus-extension-dev libgsound-dev
* GNOME 43: libglib2.0-dev libatk1.0-dev libgtk-4-dev libgdk-pixbuf2.0-dev libnautilus-extension-dev libgsound-dev

Optional runtime dependencies:
* libcurl4 liblz4-1 liblzo2-2 (libwebp5 | libwebp6 | libwebp7)

NOTE: On older versions of Ubuntu, some packages were different:
* Earlier than 18.04:
  * libkf5kio-dev: use kio-dev
  * libcurl4: use libcurl3
* Earlier than 16.04:
  * libgsound-dev: use libcanberra-dev and a GTK-specific library package:
    * libcanberra-gtk-dev
    * libcanberra-gtk3-dev

### Red Hat, Fedora, other RPM distributions

On Red Hat, Fedora, OpenSUSE, and other RPM-based distributions, you will need
to install "C Development Tools and Libraries" and the following development
packages:
* All: cmake zlib-devel libpng-devel libjpeg-turbo-devel nettle-devel pugixml-devel gettext-devel libseccomp-devel fmt-devel
* Optional decompression: libzstd-devel lz4-devel lzo-devel minizip-ng-devel
* KDE 4.x: qt-devel kdelibs-devel
* KDE 5.x: qt5-qtbase-devel qt5-qttools extra-cmake-modules kf5-kio-devel kf5-kwidgetsaddons-devel kf5-kfilemetadata-devel kf5-kcrash-devel
* KDE 6.x: qt6-qtbase-devel qt6-qttools extra-cmake-modules kf6-kio-devel kf6-kwidgetsaddons-devel kf6-kfilemetadata-devel kf6-kcrash-devel
* XFCE (GTK+ 2.x): glib2-devel gtk2-devel gdk-pixbuf2-devel Thunar-devel gsound-devel
* XFCE (GTK+ 3.x): glib2-devel atk-devel gtk3-devel cairo-devel Thunar-devel gsound-devel
* GNOME, MATE, Cinnamon: glib2-devel atk-devel gtk3-devel cairo-devel nautilus-devel gsound-devel
* GNOME 43: glib2-devel atk-devel gtk4-devel gdk-pixbuf2-devel nautilus-devel gsound-devel

Optional runtime dependencies:
* lz4 lzo libwebp

NOTE: If gsound-devel is not available, use libcanberra-devel instead.

### Arch

On Arch and Arch-based distros, you will need to install "base-devel" and the
following development packages:
* All: cmake zlib libpng libjpeg-turbo nettle pkgconf pugixml gettext libseccomp fmt
* Optional decompression: zstd minizip-ng
* KDE 5.x: qt5-base qt5-tools extra-cmake-modules kio kwidgetsaddons kfilemetadata kcrash
* KDE 6.x: qt6-base qt6-tools extra-cmake-modules kio kwidgetsaddons kfilemetadata kcrash
* XFCE (GTK+ 3.x): glib2 glib2-devel gtk3 cairo gsound
* GNOME, MATE, Cinnamon: glib2 glib2-devel gtk3 cairo libnautilus-extension gsound
* GNOME 43: glib2 glib2-devel gtk4 gdk-pixbuf2 nautilus gsound

Optional runtime dependencies:
* lz4 lzo libwebp

NOTE: If gsound is not available, use libcanberra instead.

### Alpine

On Alpine Linux, you will need to install "alpine-sdk" and the following packages:
* All: cmake zlib-dev libpng-dev jpeg-dev nettle-dev pkgconf gettext libseccomp-dev fmt-dev
  * From the community repository: pugixml-dev minizip-ng-dev
* Optional decompression: zstd-dev

For desktop support, the "community" repository must be enabled, then install these packages:
* KDE 5.x: qt5-qtbase-dev qt5-qttools extra-cmake-modules kio5-dev kwidgetsaddons5-dev kfilemetadata5-dev kcrash5-dev
  * NOTE: kfilemetadata5-dev seems to be missing...
* KDE 6.x: qt6-qtbase-dev qt6-qttools extra-cmake-modules kio-dev kwidgetsaddons-dev kfilemetadata-dev kcrash-dev
* XFCE (GTK+ 3.x): glib-dev gtk+3.0-dev cairo-dev thunar-dev gsound-dev
* GNOME, MATE, Cinnamon: glib-dev gtk+3.0-dev cairo-dev nautilus-dev gsound-dev
* GNOME 43: glib-dev gtk4.0-dev gdk-pixbuf-dev nautilus-dev gsound-dev

Optional runtime dependencies:
* lz4 lzo libwebp

### XFCE Notes

NOTE: XFCE's Thunar file browser requires the Tumbler D-Bus daemon to be
installed in order to create thumbnails.
* Debian/Ubuntu: tumbler
* Red Hat/Fedora: tumbler
* Arch: tumbler

NOTE 2: Thunar 1.8.0 switched to GTK+ 3.x. This version is not currently
available in most distribution repositories. The Fedora RPM listed above
may change by the time it hits the repositories, or it may stay the same
if they decide not to allow both ThunarX2 and ThunarX3 to be installed
side-by-side.

### Compile from source

Clone the repository, then:
```
$ cd rom-properties
$ mkdir build
$ cd build
$ cmake .. -DCMAKE_INSTALL_PREFIX=/usr -DCMAKE_BUILD_TYPE=Release
$ make
$ sudo make install
(KDE 4.x) $ kbuildsycoca4 --noincremental
(KDE 5.x) $ kbuildsycoca5 --noincremental
(KDE 6.x) $ kbuildsycoca6 --noincremental
```

NOTE: KDE will not find the rom-properties plugin if it's installed in
/usr/local/. It must be installed in /usr/.

After installing, the plugin needs to be enabled in the Dolphin file browser:
* Close all instances of Dolphin.
* Start Dolphin.
* Click Control, Configure Dolphin.
* Click the "General" section, then the "Preview" tab.
* Check the "ROM Properties Page" item, then click OK.
* Enable previews in a directory containing a supported file type.

If installed correctly, thumbnails should be generated for the supported
file type. You can also right-click a file, select Properties, then click
the "ROM Properties" tab to view more information about the ROM image.

### Building .deb Packages

You will need to install the following:
* devscripts
* debhelper

In order to build debug symbol packages, you will need:
* Debian: debhelper >= 9.20151219
* Ubuntu: pkg-create-dbgsym

In the top-level source directory, run this command:
* `debuild -i -us -uc -b`

Assuming everything builds correctly, the .deb packages should be built in
the directory above the top-level source directory.

## Windows

The Windows version requires one of the following compilers: (minimum versions)
* Microsoft Visual C++ 2017 with the Windows 7 SDK
* gcc-13 with MinGW-w64
  * The MinGW build is currently somewhat broken, so MSVC is preferred.
    (The property page icon doesn't show up sometimes for Nintendo DS
     ROMs, and XP theming doesn't work because MinGW-w64 doesn't support
     isolation awareness for COM components.)
  * Additionally, due to the use of C++11 threading functionality, the
    MinGW-w64 build now requires gcc-13 or later, which no longer supports
    Windows XP.

You will also need to install [CMake](https://cmake.org/download/), since the
project uses the CMake build system.

Clone the repository, then open an MSVC or MinGW command prompt and run the
following commands from your rom-properties repository directory:

```
mkdir build
cd build
cmake .. -G "Visual Studio 15 2017" -A x64
cmake --build . --config Release
```

Replace `15 2017` with `16 2019`, `17 2022`, or `18 2026` to match
the vesion of Visual Studio you have installed.

The `-A` parameter indicates the target CPU:
* `-A Win32` for 32-bit (i386)
* `-A x64` for 64-bit (amd64)
* `-A arm` for 32-bit ARM
* `-A arm64` for 64-bit ARM

After building, you will need to run `regsvr32 rom-properties.dll` from
the `build\bin\Release` directory as Administrator.

Caveats:
* Registering rom-properties.dll hard-codes the full path in the registry.
  Moving the file will break the registration.
* CMake does not support building for multiple architectures at once. For
  Win64, a 64-bit build will work for Windows Explorer, but will not work
  in any 32-bit programs.

See README.md for general usage information.

### Building Distribution Packages

The scripts/ directory has a Windows batch script, ```package.cmd```,
that can be used to build the two distribution packages:
* rom-properties-[version]-windows.zip: Standard distribution.
* rom-properties-[version]-windows.debug.zip: PDB files.

The script uses the installed version of MSVC (2015, 2017, 2019, or 2022)
to build both 32-bit and 64-bit versions of the ROM Properties Page shell
extension, and then it packages everything together.

You must have CMake and Info-ZIP's zip.exe and unzip.exe in your path.
* CMake: https://cmake.org/download/
* Info-ZIP: http://www.info-zip.org/
