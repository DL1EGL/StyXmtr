# zstd

The decoder of Zstandard 1.5.7 as one file: https://github.com/facebook/zstd

License: BSD, 3 clauses (LICENSE).

- `zstddeclib.c`: unchanged as the project generates it, in `build/single_file_libs`:
  `python combine.py -r ../../lib -x legacy/zstd_legacy.h -o zstddeclib.c zstddeclib-in.c`
- `zstddec.h`: written by hand, the two functions StyXmtr calls.

The data comes from the Internet: the audio of an UberSDR. Only
`src/app/web_ubersdr.cpp` uses the decoder, with a limit for the unpacked size.
