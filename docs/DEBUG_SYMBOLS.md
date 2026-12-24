# Debug symbols of the Pi package

The Pi package carries code and function names, but no DWARF debug info. That goes to a second release file, `led-matrix-<version>-arm64-debug-symbols.tar.xz`. `cmake/split_debug_symbols.cmake` splits each binary while CPack builds the package, so CI and `build_upload.sh` (which leaves the archive in `build/`) both do it.

Binary and debug info share a GNU build ID, so gdb only uses symbols from exactly the same build. Take the archive of the version that crashed.

## Backtraces with file and line

Without the archive, `coredumpctl info led-matrix` still shows function names. For source lines, unpack it below `/usr/lib/debug` on the Pi:

```bash
version=<version>
curl -fL "https://github.com/sshcrack/led-matrix/releases/download/v$version/led-matrix-$version-arm64-debug-symbols.tar.xz" \
  | sudo tar -xJ -C /usr/lib/debug
sudo coredumpctl debug led-matrix   # then: bt full
```

On the read-only panel card, `/usr` is an overlay in RAM and the unpacked symbols are large. Analyse the core on a PC instead:

```bash
ssh ledmat 'sudo coredumpctl dump led-matrix' > led-matrix.core
mkdir -p symbols package
tar -xJf led-matrix-<version>-arm64-debug-symbols.tar.xz -C symbols
dpkg-deb -x led-matrix-<version>_arm64.deb package     # the same version's package
gdb-multiarch -iex "set debug-file-directory $PWD/symbols" -iex "set sysroot $PWD/package" \
  package/usr/bin/led-matrix led-matrix.core
```

Frames in system libraries (libc, libstdc++) stay unresolved there, because the sysroot only holds this package. A version installed by the updater runs from `/var/lib/led-matrix-app/versions/…`, so gdb does not find its libraries below the sysroot: add `-iex "set solib-search-path $PWD/package/usr/lib/led-matrix:$(printf '%s:' $PWD/package/usr/lib/led-matrix/plugins/*)"`.

A crash report in `/var/lib/led-matrix/crashes/` lists `module(+offset)`. Resolve an offset with the debug file of that module:

```bash
readelf -n package/usr/lib/led-matrix/libSharedToolsMatrix.so | grep 'Build ID'   # ab cdef…
addr2line -Cfie symbols/.build-id/ab/cdef….debug 0x<offset>
```
